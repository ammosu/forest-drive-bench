// 車體的失焦區不應出現比光斑還小、僅出現一格的孤立強光。
// 相鄰影格只參與信心判斷。修整時只沿本格的近似等亮度方向內插。
// 不改寫原始 RGB48，支援分段處理，每段再讀取前後各一個參考畫格。
#include "focus.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <omp.h>

using namespace std;
namespace fs=std::filesystem;
namespace {
struct Pixel{uint16_t a[3];};
static_assert(sizeof(Pixel)==6);
float lum(Pixel c){return (.2126f*c.a[0]+.7152f*c.a[1]+.0722f*c.a[2])*(1.f/257);}
float smooth(float a,float b,float x){float t=clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
struct Frame{
    vector<Pixel> rgb;
    vector<float> y;
    void read(fs::path file,int w,int h){
        size_t n=size_t(w)*h;
        rgb.resize(n);y.resize(n);
        if(fs::file_size(file)!=n*6)throw runtime_error("incomplete "+file.string());
        FILE* f=fopen(file.c_str(),"rb");
        if(!f||fread(rgb.data(),6,n,f)!=n)throw runtime_error("read "+file.string());
        fclose(f);
        #pragma omp parallel for schedule(static)
        for(int k=0;k<w*h;k++)y[k]=lum(rgb[k]);
    }
};
struct Hole{
    int x,y;
    float weight,gap;
};
struct Pass {
    int w,h;
    vector<Pixel> restored;
    explicit Pass(int w,int h):w(w),h(h),restored(w*h){}
    static bool nearCar(const Focus& map,int x,int y){
        int i=(y/2)*map.width+x/2;
        if(map.water[i]>.02f)return false;
        if(map.cabin[i]>.22f)return true;
        for(int j=-4;j<=4;j+=2)for(int k=-4;k<=4;k+=2)
            if(map.cabin[i+j*map.width+k]>.36f)return true;
        return false;
    }
    vector<Hole> locate(const Frame& current,const Frame& prev,const Frame& next,int frame){
        auto p=current.y.data();
        auto a=prev.y.data(),b=next.y.data();
        auto map=guide(w,h,frame);
        vector<vector<Hole>> spots(h);
        constexpr int r=12;
        #pragma omp parallel for schedule(static)
        for(int y=r;y<h-r;y++)for(int x=r;x<w-r;x++){
            int i=y*w+x;
            float v=p[i];
            if(v<15||v<=p[i-1]||v<p[i+1]||v<=p[i-w]||v<p[i+w])continue;
            float ring=max({p[i-3],p[i+3],p[i-3*w],p[i+3*w]});
            if(ring>=v-6.f||!nearCar(map,x,y))continue;
            // 使用較寬的外圈判斷真正延伸的車身高光。
            float base=0,minimum=256.f;
            for(int j=-4;j<=4;j++)for(int k=-4;k<=4;k++){
                int d=j*j+k*k;
                if(d>=10&&d<=20){
                    float u=p[i+j*w+k];
                    base=max(base,u);minimum=min(minimum,u);
                }
            }
            float excess=v-base;
            // 保護跨越外圈的高光線和錶面刻線，只修整明顯突出的小點。
            float isolated=smooth(.495f,1.23f,excess/(4.f+base-minimum));
            if(excess<10.f||isolated<.005f)continue;
            float adjacent=0;
            for(int j=-r;j<=r&&adjacent<v-3.f;j++){
                int start=i+w*j-r;
                #pragma omp simd reduction(max:adjacent)
                for(int k=start;k<=start+2*r;k++)adjacent=max(adjacent,max(a[k],b[k]));
            }
            float strength=isolated*smooth(10.f,24.f,excess)*smooth(5.f,18.f,v-adjacent);
            if(strength>.005f)spots[y].push_back({x,y,strength,excess});
        }
        vector<Hole> all;
        for(auto& row:spots)all.insert(all.end(),row.begin(),row.end());
        return all;
    }
    int fill(const Frame& f,Hole hit){
        int i=hit.y*w+hit.x,changed=0;
        const auto p=f.y.data();
        // 離散弦線，兩端都不得落在偵測到的光點內。
        int chord[12]={4,4+w,4+2*w,3+3*w,2+4*w,1+4*w,4*w,4*w-1,4*w-2,3*w-3,2*w-4,w-4};
        for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){
            int q=i+x+w*y;
            float denom=0,base[3]={};
            for(int d:chord){
                int j=q-d,k=q+d;
                auto outside=[i,this](int t){
                    int u=t-i,v=(u+5*w+w/2)/w-5;
                    u-=v*w;return u*u+v*v>=10;
                };
                if(!outside(j)||!outside(k))continue;
                float s=p[j]-p[k];
                float weight=1.f/(5.f+s*s);
                denom+=weight;
                for(int c=0;c<3;c++)base[c]+=weight*(.5f*(f.rgb[j].a[c]+f.rgb[k].a[c]));
            }
            if(denom==0)continue;
            for(float& u:base)u/=denom;
            float background=(.2126f*base[0]+.7152f*base[1]+.0722f*base[2])*(1.f/257);
            float dif=p[q]-background;
            if(dif<1.75f)continue;
            float fraction=hit.weight*smooth(1.75f,8.f,dif)*smooth(10.5f,4.25f,float(x*x+y*y));
            fraction*=max(0.f,1.f-(2.1f+.049f*hit.gap)/dif);
            fraction*=min(1.f,(1.09f*hit.gap)/dif);
            if(fraction<.003f)continue;
            Pixel color;
            for(int c=0;c<3;c++){
                float initial=f.rgb[q].a[c];
                color.a[c]=uint16_t(clamp(roundf(initial+(base[c]-initial)*fraction),0.f,65535.f));
            }
            if(lum(color)<lum(restored[q])){restored[q]=color;++changed;}
        }
        return changed;
    }
    void run(const Frame& current,const Frame& prev,const Frame& next,fs::path file,int frame){
        auto spots=locate(current,prev,next,frame);
        restored=current.rgb;
        float strongest=0;
        int changed=0,x=-1,y=-1;
        for(auto p:spots){
            changed+=fill(current,p);
            if(p.gap>strongest){strongest=p.gap;x=p.x;y=p.y;}
        }
        printf("%d,%zu,%d,%.2f,%d,%d\n",frame,spots.size(),changed,strongest,x,y);
        auto tmp=file.string()+".partial";
        FILE* f=fopen(tmp.c_str(),"wb");
        if(!f||fwrite(restored.data(),6,restored.size(),f)!=restored.size()||fclose(f))
            throw runtime_error("write "+file.string());
        fs::rename(tmp,file);
    }
};
string name(int k){
    char buf[32];snprintf(buf,sizeof(buf),"f-%05d.rgb48",k);return buf;
}
}
int main(int argc,char**argv){
    try {
        if(argc!=8)throw runtime_error("repair input output width height first count total");
        fs::path source=argv[1],target=argv[2];
        int w=stoi(argv[3]),h=stoi(argv[4]),start=stoi(argv[5]),n=stoi(argv[6]),total=stoi(argv[7]);
        if(w<64||h<64||w>8192||h>4320||start<0||n<1||start+n>total||total<2)throw runtime_error("invalid range");
        fs::create_directories(target);
        if(fs::equivalent(target,source))throw runtime_error("choose a separate output directory");
        omp_set_num_threads(4);
        array<Frame,3> pool;
        Pass pass(w,h);
        auto load=[&](int i){pool[i%3].read(source/name(i),w,h);};
        if(start>0)load(start-1);
        load(start);
        puts("frame,peaks,changed,maxDelta,x,y");
        for(int k=start;k<start+n;k++){
            if(k+1<total)load(k+1);
            const auto& previous=pool[(k?k-1:k+1)%3];
            const auto& following=pool[(k+1<total?k+1:k-1)%3];
            pass.run(pool[k%3],previous,following,target/name(k),k);
        }
    }catch(const exception& e){fprintf(stderr,"Error %s\n",e.what());return 1;}
}
