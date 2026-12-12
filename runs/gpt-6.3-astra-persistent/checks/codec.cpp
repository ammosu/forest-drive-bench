// 與每色 16 位元的原生畫格對照，逐格檢查編碼後的亮度與色差。
// stdin 接 FFmpeg 解碼出的 YUV420 8 或 10 位元，維持原生 TV 範圍。
// 亮度模型是轉換後的 BT.709。SSIM 取互不重疊的 8×8 區塊，量測範圍是 0～255。
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <array>
using namespace std;
struct Block{
    double y=0,uv=0,sq=0,bias=0,ssim=0,flat=0,high=0,low=0,delta=0;
    long long pixels=0,num=0,info=0,bright=0,dark=0,extreme=0,extreme2=0;
    void add(const Block& a){
        y+=a.y;uv+=a.uv;sq+=a.sq;bias+=a.bias;ssim+=a.ssim;flat+=a.flat;
        high+=a.high;low+=a.low;delta+=a.delta;pixels+=a.pixels;num+=a.num;info+=a.info;
        bright+=a.bright;dark+=a.dark;extreme+=a.extreme;extreme2+=a.extreme2;
    }
    static double db(double v,double n){
        return 10.*log10(255.*255.*n/max(v,1.e-18));
    }
    void print(int i){
        printf("%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.7f,%.7f,%.7f,%.6f,%.5f,%.5f,%.5f\n",i,
            y/pixels,bias/pixels,db(sq,pixels),db(uv,pixels/2),ssim/num,sqrt(flat/max(1ll,info)),
            sqrt(low/max(1ll,dark)),sqrt(high/max(1ll,bright)),100.*info/pixels,
            1.e6*extreme/pixels,1.e6*extreme2/pixels,delta/pixels);
    }
};

template<class Pixel>Block compare(const vector<uint16_t>& src,const vector<Pixel>& coded,
        int w,int h,vector<float>& prev,int frame){
    constexpr float scale=sizeof(Pixel)==2?.25f:1.f;
    const auto Y=coded.data();
    const auto U=Y+w*h;
    const auto V=U+w*h/4;
    vector<Block> all((h+7)/8);
    #pragma omp parallel for num_threads(4) schedule(static)
    for(int row=0;row<h;row+=8){
        Block b;
        int bh=min(h-row,8);
        for(int col=0;col<w;col+=8){
            int bw=min(w-col,8);
            double avg=0.,avgr=0.,sq=0.,sqr=0.,xy=0.;
            for(int y=row;y<row+bh;y+=2){
                for(int x=col;x<col+bw;x+=2){
                    float rmean=0.f,bmean=0.f,ym=0.f;
                    int j=y/2*(w/2)+x/2;
                    for(int k=0;k<4;k++){
                        int i=(y+k/2)*w+x+k%2;
                        float r=src[3*i]*(1.f/257.f);
                        float g=src[3*i+1]*(1.f/257.f);
                        float z=src[3*i+2]*(1.f/257.f);
                        double ref=.2126f*r+.7152f*g+.0722f*z;
                        double v=(scale*Y[i]-16.f)*(255.f/219);
                        rmean+=r;bmean+=z;ym+=ref;
                        double err=v-ref;
                        double se=err*err;
                        if(ref>180){b.high+=se;++b.bright;}
                        if(ref<32){b.low+=se;++b.dark;}
                        if(se>=36.)++b.extreme;
                        if(se>=144.)++b.extreme2;
                        b.sq+=se;
                        b.bias+=err;
                        avg+=v;avgr+=ref;sq+=v*v;sqr+=ref*ref;xy+=ref*v;
                        if(frame)b.delta+=abs(err-prev[i]);
                        prev[i]=float(err);
                    }
                    // 中心取樣 2×2 的色差均值，量測色度取樣與壓縮的合計誤差。
                    double errU=(scale*U[j]-128.f)*(255.f/224)-(bmean-ym)*(.125f/.9278f);
                    double errV=(scale*V[j]-128.f)*(255.f/224)-(rmean-ym)*(.125f/.7874f);
                    b.uv+=errU*errU+errV*errV;
                }
            }
            b.y+=avgr;
            int count=bw*bh;
            b.num++;
            b.pixels+=count;
            double x=avg/count,y=avgr/count;
            double v1=sq/count-x*x,v2=sqr/count-y*y,cov=xy/count-x*y;
            b.ssim+=(2*x*y+6.5025)/(x*x+y*y+6.5025)*(2*cov+58.5225)/(v1+v2+58.5225);
            if(v2<6.25){b.flat+=sq+sqr-2*xy;b.info+=count;}
        }
        all[row/8]=b;
    }
    Block out;
    for(auto& b:all)out.add(b);
    return out;
}
template<class Pixel>int run(string prefix,int w,int h,int first,int count){
    size_t n=size_t(w)*h;
    vector<uint16_t> src(3*n);
    vector<Pixel> coded(n*3/2);
    vector<float> prev(n);
    Block sum;
    puts("frame,Y,bias,PSNR_Y,PSNR_UV,SSIM,flat_RMS,dark_RMS,bright_RMS,flat_pct,ppm6,ppm12,deltaError");
    for(int i=0;i<count;i++){
        char name[50];snprintf(name,sizeof name,"%05d.rgb48",first+i);
        ifstream file(prefix+name,ios::binary);
        if(!file.read((char*)src.data(),6*n))throw runtime_error("raw frame: "+prefix+name);
        if(fread(coded.data(),sizeof(Pixel),coded.size(),stdin)!=coded.size())throw runtime_error("decoded stream ended early");
        Block b=compare(src,coded,w,h,prev,i);
        b.print(first+i);sum.add(b);
    }
    if(getchar()!=EOF)throw runtime_error("extra frame data");
    sum.print(-1);
    return 0;
}
int main(int argc,char** argv){
    try{
        if(argc!=7)throw runtime_error("codec path_prefix width height first count depth < decoded.yuv > stats.csv");
        int w=stoi(argv[2]),h=stoi(argv[3]),first=stoi(argv[4]),count=stoi(argv[5]),depth=stoi(argv[6]);
        if(w<=0||w>8192||h<=0||h>4320||w%2||h%2||count<1||first<0||(depth!=8&&depth!=10))throw runtime_error("invalid parameters");
        return (depth==10?run<uint16_t>:run<uint8_t>)(argv[1],w,h,first,count);
    }catch(const exception& e){fprintf(stderr,"Quality check: %s\n",e.what());return 1;}
}
