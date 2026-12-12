// 檢視數位調光後的 RGB48。列出直徑數個像素、只在單格出現的亮點。
// 限定前後格的搜尋半徑，結果也可能包含穿過樹縫的日光或物理反射。
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <vector>
using namespace std;
namespace fs=std::filesystem;
struct Spot {
    int x=0,y=0;
    float delta=0,local=0;
};
struct Stats {
    int local=0,medium=0,high=0,extreme=0;
    Spot peak;
    double power=0;
    void test(Spot p){
        ++local;
        if(p.delta<9.f)return;
        ++medium;
        if(p.delta>=16.f)++high;
        if(p.delta>=32.f)++extreme;
        power+=p.delta*p.delta;
        if(p.delta>peak.delta)peak=p;
    }
    void add(const Stats& b){
        local+=b.local;medium+=b.medium;high+=b.high;extreme+=b.extreme;power+=b.power;
        if(b.peak.delta>peak.delta)peak=b.peak;
    }
};
void analyze(int frame,int w,int h,const float* before,const float* p,const float* after){
    // 先找圓周上比中心暗的局部極大值，再搜尋前後格約 0.5% 畫寬的範圍。
    vector<Stats> batches(h);
    int m=max(5,w/200);
    #pragma omp parallel for num_threads(4) schedule(static)
    for(int y=m;y<h-m;y++){
        Stats acc;
        for(int x=m;x<w-m;x++){
            int i=y*w+x;
            float value=p[i];
            if(value<16||value<=p[i-1]||value<p[i+1]||value<=p[i-w]||value<p[i+w])continue;
            float base=max(max(p[i-3],p[i+3]),max(p[i-3*w],p[i+3*w]));
            if(base>value-9)continue;
            for(int side:{-1,1}){
                int a=i+3*side,b=i+3*w*side;
                base=max({base,p[a-w],p[a+w],p[b-1],p[b+1],p[i+2*side-2*w],p[i+2*side+2*w]});
            }
            if(base>value-9)continue;
            float last=base;
            for(int j=-m;j<=m&&last<=value-9;j++){
                int start=i+w*j-m;
                #pragma omp simd reduction(max:last)
                for(int k=start;k<=start+2*m;k++)last=max(last,max(before[k],after[k]));
            }
            acc.test({x,y,value-last,value-base});
        }
        batches[y]=acc;
    }
    Stats s;
    for(auto& b:batches)s.add(b);
    printf("%d,%d,%d,%d,%d,%.2f,%.3f,%d,%d,%.3f\n",frame,s.local,s.medium,s.high,s.extreme,s.power,s.peak.delta,s.peak.x,s.peak.y,s.peak.local);
    fflush(stdout);
}
int main(int argc,char**argv){
    try{
        if(argc!=6)throw runtime_error("transients RGB48-folder width height first count");
        fs::path dir=argv[1];
        int w=stoi(argv[2]),h=stoi(argv[3]),first=stoi(argv[4]),count=stoi(argv[5]);
        if(w<64||w>8192||h<64||h>4320||count<3||first<0)throw runtime_error("time range or size");
        array<vector<float>,3> y;
        vector<uint16_t> data(w*h*3);
        for(auto& b:y)b.resize(w*h);
        puts("frame,local,d9,d16,d32,power,peak,x,y,spatial");
        for(int i=first;i<first+count;i++){
            char name[48];snprintf(name,sizeof(name),"f-%05d.rgb48",i);
            auto file=dir/name;
            if(fs::file_size(file)!=data.size()*2)throw runtime_error(file.string());
            FILE* f=fopen(file.c_str(),"rb");
            if(!f||fread(data.data(),2,data.size(),f)!=data.size())throw runtime_error("read");
            fclose(f);
            auto& z=y[i%3];
            #pragma omp parallel for num_threads(4) schedule(static)
            for(int k=0;k<w*h;k++)z[k]=(.2126f*data[3*k]+.7152f*data[3*k+1]+.0722f*data[3*k+2])*(1.f/257);
            if(i>=first+2)analyze(i-1,w,h,y[(i-2)%3].data(),y[(i-1)%3].data(),z.data());
        }
        return 0;
    }catch(const exception& e){fprintf(stderr,"Error %s\n",e.what());return 1;}
}
