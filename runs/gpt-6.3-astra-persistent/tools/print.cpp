// Larch 的數位調光。在完整光學成像之後調整色調與局部對比。
// 逐格處理，每色 16 位元。所有係數整段共用，不做逐格自動對比。
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <stdexcept>
#include <vector>
#include <omp.h>
#include "focus.hpp"
using namespace std;
namespace fs=std::filesystem;
namespace {
constexpr int RES=16384;
float clamp01(float x){return clamp(x,0.f,1.f);}
float smooth(float a,float b,float x){float y=clamp01((x-a)/(b-a));return y*y*(3-2*y);}
float limited(float x,float cap){return x*cap/(cap+abs(x));}
struct Pixel{uint16_t r,g,b;};
static_assert(sizeof(Pixel)==6);
struct Color{float r,g,b;};
Color operator+(Color a,Color b){return {a.r+b.r,a.g+b.g,a.b+b.b};}
Color operator-(Color a,Color b){return {a.r-b.r,a.g-b.g,a.b-b.b};}
Color operator*(Color a,float b){return {a.r*b,a.g*b,a.b*b};}
Color luma(float v){return {v,v,v};}
float lum(Color c){return .2126f*c.r+.7152f*c.g+.0722f*c.b;}
Color decode(Pixel c){return Color{float(c.r),float(c.g),float(c.b)}*(1.f/65535);}
uint16_t quant(float c){return uint16_t(clamp01(c)*65535.f+.5f);}
Pixel encode(Color c){return {quant(c.r),quant(c.g),quant(c.b)};}
struct Plane{
    int w,h;
    vector<float> p;
    Plane(int width,int height):w(width),h(height),p(w*h){}
    float sample(int x,int y)const{return p[clamp(y,0,h-1)*w+clamp(x,0,w-1)];}
    float tap(int i)const{return p[i];}

    // 對稱的低通濾波後才降頻，像素中心固定，鏡頭移動時不會有交錯的明暗紋。
    Plane coarse()const{
        Plane q((w+1)/2,(h+1)/2);
        Plane r(q.w,h);
        #pragma omp parallel for schedule(static)
        for(int y=0;y<h;y++)for(int i=0;i<q.w;i++){
            int x=i*2;
            r.p[y*q.w+i]=(sample(x-2,y)+4*sample(x-1,y)+6*sample(x,y)+4*sample(x+1,y)+sample(x+2,y))*(1.f/16);
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<q.h;j++)for(int i=0;i<q.w;i++){
            int y=j*2;
            q.p[j*q.w+i]=(r.sample(i,y-2)+4*r.sample(i,y-1)+6*r.sample(i,y)+4*r.sample(i,y+1)+r.sample(i,y+2))*(1.f/16);
        }
        return q;
    }
    Plane expand(int width,int height)const{
        Plane q(width,height),t(width,h);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            float c=sample(i,j),l=sample(i-1,j),r=sample(i+1,j);
            t.p[j*width+2*i]=.125f*(l+6*c+r);
            if(2*i+1<width)t.p[j*width+2*i+1]=.5f*(c+r);
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;j++)for(int i=0;i<width;i++){
            float c=t.sample(i,j),u=t.sample(i,j-1),v=t.sample(i,j+1);
            q.p[(2*j)*width+i]=.125f*(u+6*c+v);
            if(2*j+1<height)q.p[(2*j+1)*width+i]=.5f*(c+v);
        }
        return q;
    }
};

// 底片顆粒由著色器逐像素產生。光學影像重建時暫時反轉這一段，
// 避免把真正的顆粒和光線取樣的估計誤差混在一起。
uint32_t hash32(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
float noise(uint32_t value){
    return float(hash32(value)>>8)*5.96046447754e-8f-.5f;
}
float grain(int x,int y,int frame){
    uint32_t h=hash32(uint32_t(x)*0x5a37d8b9u+uint32_t(y)*0x83c49821u)^(uint32_t(frame)*0xa8f3945du);
    return (.74f+.25f*.2126f)*noise(h+167371u)+(.85f+.25f*.7152f)*noise(h+34623u)+(.64f+.25f*.0722f)*noise(h+958431u);
}
float inverse(float y,float n){
    float x=y;
    for(int i=0;i<2;i++)x=clamp01(y-n*(.0038f+.007f*sqrt(max(0.f,4*x*(1-x)))));
    return 255.f*x;
}
// 沿四種方向估計局部曲率。第二圈取樣消去沿線的一次和二次變化。
// 平坦部位權重較大，在樹枝剪影和水面亮點處保護主要結構。
void refine(Plane& p,int frame,float amount){
    int w=p.w,h=p.h;
    Plane base(w,h);
    #pragma omp parallel for schedule(static)
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int i=y*w+x;
        base.p[i]=inverse(p.p[i],grain(x,y,frame));
    }
    int dirs[]={1,w,w+1,w-1};
    #pragma omp parallel for schedule(static)
    for(int j=2;j<h-2;j++)for(int i=j*w+2;i<(j+1)*w-2;i++){
        const float* u=&base.p[i];
        float y=u[0];
        float q[4],r[4],d[4],gradient2=0,curvature2=0;
        for(int k=0;k<4;k++){
            int s=dirs[k];
            float a=u[s],b=u[-s],c=u[2*s],e=u[-2*s];
            float scale=k<2?.5f:.35355339f;
            float g=(a-b)*scale,t=(c-e)*scale*.5f;
            q[k]=.5f*(a+b)-y;
            r[k]=.5f*(c+e)-y;
            d[k]=g*g+.54f*t*t+.23f*q[k]*q[k];
            gradient2+=g*g;
            curvature2+=q[k]*q[k];
        }
        float slope=sqrt(.5f*gradient2);
        float width=.68f+.18f*slope;
        float den=0,num=0;
        for(int k=0;k<4;k++){
            float weight=(k<2?1.f:.70710678f)/(width*width+d[k]);
            num+=weight*(q[k]-.25f*r[k]);
            den+=weight;
        }
        float strength=(.094f+.468f/(1.f+.336f*slope+.193f*sqrt(curvature2)))*(1.f+.117f*clamp01((35-y)/23));
        float change=strength*num/den;
        p.p[i]=clamp01(p.p[i]+amount*(change/255.f)/sqrt(1.f+change*change/(3.2f*3.2f)));
    }
}

#include "glints.inc"
struct Stock{
    array<float,11> lift;
    array<float,5> edge;
    float shadow,body,sun;
    Color tint1,tint2,tint3;
};
Stock choose(const string& name){
    if(name=="valley")return{
        {0.f,-.64f,-.61f,.55f,2.48f,4.22f,5.65f,3.96f,.45f,-1.11f,0},
        {.028f,.121f,.159f,.132f,.083f},
        .958f,1.012f,.986f, {-.49f,.37f,.36f},{-.89f,.41f,.69f},{2.52f,-.78f,-.67f}};
    if(name=="neutral"||name=="matte")return{{},{},1,1,1,{},{},{}};
    throw runtime_error("unknown print");
}
// 三次 Hermite 曲線，以亮度為索引以免色相偏移。
float tone(const Stock& s,float y){
    const float x[]={0,12,23,39,60,88,126,165,204,238,255};
    y=clamp01(y)*255;
    int j=0;while(j<9&&y>x[j+1])j++;
    float dx=x[j+1]-x[j];
    float t=(y-x[j])/dx;
    auto value=[&](int i){return s.lift[i];};
    auto slope=[&](int i){
        int a=max(0,i-1),b=min(10,i+1);
        return (value(b)-value(a))/(x[b]-x[a]);
    };
    float u=t*t*(3-2*t);
    return (y+value(j)*(1-u)+value(j+1)*u+
        dx*t*(1-t)*((1-t)*slope(j)-t*slope(j+1)))*(1.f/255);
}
struct Row{float out,sat,contrast;Color shift;};
struct Print{
    int w,h;
    Stock stock;
    array<Row,RES+1> table;
    Print(int width,int height,Stock s):w(width),h(height),stock(s){
        for(int i=0;i<=RES;i++){
            float y=float(i)/RES;
            float mid=smooth(.068f,.32f,y),hot=smooth(.43f,.83f,y);
            float protect=smooth(.021f,.106f,y)*smooth(1.f,.764f,y);
            float curve=tone(s,y);
            float sat=(s.shadow*(1-mid)+s.body*mid)*(1-hot)+hot*s.sun;
            Color tint=(s.tint1*(1-mid)+s.tint2*mid)*(1-hot)+s.tint3*hot;
            tint=(tint-luma(lum(tint)))*(protect/255.f);
            table[i]={curve,sat*(1+.39f*(curve-y)/(.06f+y)),protect,tint};
        }
    }
    void process(vector<Pixel>& pixels,int frame,float restore){
        vector<Plane> layer;
        layer.emplace_back(w,h);
        #pragma omp parallel for schedule(static)
        for(int i=0;i<w*h;i++)layer[0].p[i]=lum(decode(pixels[i]));
        if(restore>0)refine(layer[0],frame,restore);
        for(int k=0;k<5;k++)layer.push_back(layer.back().coarse());
        for(int k=5;k>0;k--){
            Plane p=std::move(layer[k]);
            for(int i=k;i>0;i--)p=p.expand(layer[i-1].w,layer[i-1].h);
            layer[k]=std::move(p);
        }
        #pragma omp parallel for schedule(static)
        for(int i=0;i<w*h;i++){
            Color rgb=decode(pixels[i]);
            float y=layer[0].tap(i);
            float index=clamp01(y)*RES;
            int pos=min(RES-1,int(index));
            Row a=table[pos],b=table[pos+1];
            float v=a.out+(b.out-a.out)*(index-pos);
            float delta=0;
            for(int k=0;k<5;k++){
                float d=layer[k].tap(i)-layer[k+1].tap(i);
                float scale=.015f+.114f*y;
                float mask=(k==0?smooth(.0032f,.013f,abs(d)):1.f)*smooth(3.6f,.48f,abs(d)/scale);
                delta+=stock.edge[k]*mask*limited(d,scale);
            }
            v+=a.contrast*delta;
            // 各頻段只改亮度，電壓最高端的顏色逐漸向白點壓縮以保留色相。
            Color chroma=(rgb-luma(lum(rgb)))*a.sat+a.shift;
            float top=max({chroma.r,chroma.g,chroma.b});
            float bottom=-min({chroma.r,chroma.g,chroma.b});
            float amount=min({1.f,(1.f-v)/max(.00001f,top),v/max(.00001f,bottom)});
            pixels[i]=encode(luma(v)+chroma*amount);
        }
    }
};
}
int main(int argc,char** argv){
    try{
        if(argc<6)throw runtime_error("print width height valley|neutral|matte folder input1.rgb48 [...]");
        int w=stoi(argv[1]),h=stoi(argv[2]);
        if(w<64||h<64||w>8192||h>4320)throw runtime_error("size");
        omp_set_num_threads(4);
        Print film(w,h,choose(argv[3]));
        // 以放映尺寸為準調整重建半徑，避免把相同像素數的模糊用於低解析度。
        float size=min(1.f,w/4096.f);
        Gloss gloss(w,h,.423f*powf(size,.17f),2.11f*powf(size,.515f));
        float treatment=.951f*powf(size,.634f),water=.671f*powf(size,.286f);
        vector<Pixel> pixels(w*h);
        fs::path folder=argv[4];
        fs::create_directories(folder);
        for(int j=5;j<argc;j++){
            fs::path f=argv[j],out=folder/f.filename();
            if(fs::canonical(f)==fs::weakly_canonical(out))throw runtime_error("use a separate folder");
            if(fs::file_size(f)!=pixels.size()*6)throw runtime_error(f.string());
            FILE* r=fopen(f.c_str(),"rb");
            if(!r||fread(pixels.data(),6,pixels.size(),r)!=pixels.size())throw runtime_error("read");
            fclose(r);
            string name=f.stem().string();
            int frame=stoi(name.substr(name.find_last_not_of("0123456789")+1));
            constexpr float restore=1.02f;
            if(string(argv[3])=="matte"){
                Focus map=guide(w,h,frame);
                for(int j=0;j<h;j++)for(int i=0;i<w;i++){
                    int k=(j/2)*map.width+i/2;
                    float y=lum(decode(pixels[j*w+i]));
                    pixels[j*w+i]=encode(luma(y)*.65f+Color{map.cabin[k]*.7f,map.water[k]*.88f,0});
                }
            }else{
                gloss.apply(pixels,frame,treatment,water);
                film.process(pixels,frame,restore);
            }
            fs::path tmp=out.string()+".tmp";
            FILE* g=fopen(tmp.c_str(),"wb");
            if(!g||fwrite(pixels.data(),6,pixels.size(),g)!=pixels.size()||fclose(g))throw runtime_error("write");
            fs::rename(tmp,out);
            if((j-4)%24==0||j==argc-1)fprintf(stderr,"print %d/%d (%s)\n",j-4,argc-5,out.c_str());
        }
    }catch(const exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
}
