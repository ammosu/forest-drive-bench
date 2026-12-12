#include "terrain.hpp"

namespace {
// 將高度場切成彼此接合的區塊，各區塊的加速結構可以分批建構
template<class F>void heightGrid(Scene& s,const string& name,int nx,int nz,F f,uint mask=WORLD_MASK){
    const int chunk=std::max(1,350000/nx);
    for(int row=0;row<nz;row+=chunk){
        int rows=min(chunk,nz-row);
        s.begin(name);uint first=s.vcount();
        s.vertices.resize(first+(nx+1)*(rows+1));
        #pragma omp parallel for num_threads(10) schedule(dynamic,4)
        for(int j=0;j<=rows;j++)for(int i=0;i<=nx;i++){
            auto [p,uv,surf]=f(float(i)/nx,float(j+row)/nz);
            auto& v=s.vertices[first+j*(nx+1)+i];
            v={p,0,uv,pack(surf.color,surf.ao),surf.id};
        }
        #pragma omp parallel for num_threads(10) schedule(static)
        for(int j=0;j<=rows;j++)for(int i=0;i<=nx;i++){
            uint k=first+j*(nx+1)+i;
            V v=s.vertices[k].p;
            V u=s.vertices[k+(i<nx)].p-s.vertices[k-(i>0)].p;
            V w=s.vertices[k+(nx+1)*(j<rows)].p-s.vertices[k-(nx+1)*(j>0)].p;
            V n=norm(cross(w,u));if(n.y<0)n=-n;
            s.vertices[k].normal=packN(n);
            (void)v;
        }
        s.grid(first,nx,rows,true);s.finish(mask);
    }
}
struct Point{V p;V2 uv;Surface s;};
struct Summit{float a,r,h,steep,lateral;};
constexpr Summit ridges[]={
    {-105,4600,1120,1.14,1.06},{-86,4310,1500,1.27,.91},
    {-72,4820,870,1.05,1.05},{-68,4600,951,1,.88},
    {-59,4330,906,.89,1.12},{-55,3950,990,1.1,1.06},{-51.2f,4170,878,.91,1.34},
    {-48.1f,4660,1036,1.06,1.02},{-42,4950,840,1.24,1.06},{-38,4030,512,.95,.94},
    {-34,4880,420,.95,.87},{-31.7f,4840,338,.95,.97},{-28,4530,242,1.01,1.14},
    {-24.1f,4810,320,1.14,.97},{-21.1f,4600,476,.98,.96},{-18.6f,4580,721,1.05,1.03},
    {-16.1f,4350,646,.94,1.1},{-13.05f,3790,847,1.15,1.27},{-10.55f,3900,1009,1.18,1.12},
    {-8.9f,4310,950,1.05,1.06},{-5.85f,4350,1475,1.06,.92},{-4.3f,4520,1368,1.11,1.01},
    {-1.85f,4470,1182,1.03,1.32},{1.3f,4625,1225,1.17,1.1},{4.4f,4580,1083,1.19,1.12},
    {8.7f,4260,718,.94,1.12},{12.2f,4620,910,.94,.92},{16.2f,4740,1054,1.11,1.01},
    {18.7f,4570,1105,1.02,.94},{22.1f,4050,836,1.16,.96},{27.2f,4270,1043,.87,.99},
    {36.4f,4400,1442,1.16,1.3},{40.4f,4370,1304,1.04,.97},{48,4450,1112,.94,1.27},
    {54,4300,1483,1.27,1.12},{62,4600,1210,1.21,1.2},{67,4470,945,.87,.89},
    {78,4370,1090,1.03,1.01},{91,4320,1225,1.1,1.2}
};
struct Spine{
    V a,d;
    float inv,steep,stretch;
    float height(float x,float r)const{
        V p(x-a.x,0,r-a.z);
        float t=sat((p.x*d.x+p.z*d.z)*inv);
        float u=(p.x-d.x*t)*stretch,v=p.z-d.z*t;
        return a.y+d.y*t-steep*sqrtf(sq(u)+sq(v)+.3f*abs(u*v));
    }
};
struct Range{
    std::array<vector<Spine>,210> sector;
    void add(V a,V b,float slope,float stretch=1){
        V d=b-a;Spine s{a,d,1.f/max(.1f,sq(d.x)+sq(d.z)),slope,stretch};
        float extra=max(a.y,b.y)/(slope*stretch)+140;
        for(int i=0;i<210;i++){
            float x=(i-104)*deg*4400;
            if(x>=min(a.x,b.x)-extra&&x<=max(a.x,b.x)+extra)sector[i].push_back(s);
        }
    }
    Range(){
        Rng rnd(22341);
        auto v=[](Summit s){return V(s.a*deg*4400,s.h,s.r);};
        for(size_t i=0;i<std::size(ridges);i++){
            auto p=ridges[i];V peak=v(p);
            add(peak,peak,p.steep,p.lateral);
            if(i){
                V prev=v(ridges[i-1]);
                V saddle=mix(prev,peak,rnd(.26f,.7f))+Z*rnd(-78,75);
                saddle.y-=min(min(prev.y,peak.y)*.38f,len(peak-prev)*rnd(.12f,.39f));
                add(saddle,prev,rnd(1.1f,1.47f));add(saddle,peak,rnd(1.1f,1.47f));
            }
            // 山脊分叉至谷底，讓低角度陽光在峭壁間留下層次
            for(int j=0;j<3;j++){
                V a=peak;V descent=norm(V(rnd(-.7f,.7f)+(j-1)*.46f,0,-1));
                for(int k=0;k<4;k++){
                    float length=peak.y*rnd(.21f,.42f);
                    V b=a+descent*length;
                    b.y-=length*rnd(.5f,.98f);
                    if(k==0)b.y-=.031f*peak.y;
                    add(a,b,rnd(1.16f,1.89f),rnd(.92f,1.26f));
                    if(k<3){
                        V d=rot(descent,Y,rnd.s()*1.02f);
                        add(mix(a,b,.58f),b+d*length*.72f-Y*(length*.45f),rnd(1.31f,1.97f));
                    }
                    a=b;descent=rot(descent,Y,rnd(-.5f,.5f));
                    if(b.y<150)break;
                }
            }
        }
    }
    float at(float angle,float r)const{
        float x=angle*4400;
        float dx=fbm(x*.0032f,r*.0021f,5,12,.49f);
        float dz=fbm(x*.0023f,r*.003f,5,99,.47f);
        float xx=x+41*dx+4*n2(x*.034f,r*.027f,20);
        float rr=r+47*dz+4.9f*n2(x*.028f,r*.039f,67);
        int i=std::clamp(int(xx/(4400*deg)+104.5f),0,209);
        float h=25;
        for(auto& spine:sector[i])h=max(h,spine.height(xx,rr));
        float small=0,amp=1,sum=0;
        float x1=xx*.003f+dx*.25f,z1=rr*.0023f;
        for(int j=0;j<8;j++){
            float f=n2(x1,z1,41+j);
            float b=1-fabsf(f);
            small+=amp*(b*b-.48f);sum+=amp;
            amp*=.48f*(.78f+.36f*b);
            float q=1.75f*x1+1.12f*z1;
            z1=1.75f*z1-1.12f*x1;x1=q;
        }
        float gullies=fbm(xx*.021f+dz*.42f,rr*.007f+dx*.27f,5,87,.51f);
        float fac=smooth(40,790,h)*.62f+.38f;
        float rise=(small*116+gullies*22+fbm(xx*.07f,rr*.043f,3,121,.55f)*7)*fac;
        float cut=1-.76f*bell(angle/deg,-28.f,5.f);
        return mix(-18.f,h+rise*cut,smooth(2300,2940,r));
    }
};
// 在極座標等高網格上計算坡面崩積、逕流切溝和山凹積雪。
// 雨水沿著最大坡降往下走。每個格點只讀上一輪的值，平行執行的結果一致。
struct Glacier{
    int sx,sz;
    float spacing;
    vector<float> rock,flow;
    explicit Glacier(int nx,int nz):sx(nx+1),sz(nz+1),spacing(3480.f/nz),
                                         rock(sx*sz),flow(sx*sz,1.f){
        Range source;
        #pragma omp parallel for schedule(dynamic,2) num_threads(10)
        for(int j=0;j<sz;j++)for(int i=0;i<sx;i++){
            float a=mix(-80.f,74.f,float(i)/nx)*deg,r=mix(2270.f,5750.f,float(j)/nz);
            rock[j*sx+i]=source.at(a,r);
        }
        weather(6,.85f,.011f);
        drainage();
        weather(4,1.28f,.017f);
    }
    void weather(int passes,float yield,float smoothness){
        vector<float> sink=rock;
        for(int pass=0;pass<passes;pass++){
            #pragma omp parallel for num_threads(10)
            for(int j=1;j<sz-1;j++)for(int i=1;i<sx-1;i++){
                int p=j*sx+i;
                float a=rock[p],fall=0;
                float slope=yield*spacing*(.77f+.38f*smooth(260,1100,a));
                for(int n:{p+1,p-1,p+sx,p-sx}){
                    float d=rock[n]-a;
                    fall+=smoothness*d+.207f*std::copysign(max(0.f,abs(d)-slope),d);
                }
                sink[p]=a+fall;
            }
            std::swap(rock,sink);
        }
    }
    void drainage(){
        vector<float> next=flow;
        vector<int> dest(sx*sz);
        array<int,8> offset{1,-1,sx,-sx,sx+1,sx-1,-sx+1,-sx-1};
        #pragma omp parallel for num_threads(10)
        for(int j=1;j<sz-1;j++)for(int i=1;i<sx-1;i++){
            int p=j*sx+i;
            float best=0;
            for(int k=0;k<8;k++){
                int q=p+offset[k];
                float s=(rock[p]-rock[q])*(k<4?1.f:.70710678f);
                if(s>best){best=s;dest[p]=q;}
            }
        }
        for(int n=0;n<39;n++){
            #pragma omp parallel for num_threads(10)
            for(int j=1;j<sz-1;j++)for(int i=1;i<sx-1;i++){
                int p=j*sx+i;
                float wet=0;
                for(int u:offset)if(dest[p+u]==p)wet+=flow[p+u];
                next[p]=1.f+.984f*wet;
            }
            std::swap(flow,next);
        }
        #pragma omp parallel for num_threads(10)
        for(int j=0;j<sz;j++)for(int i=0;i<sx;i++){
            int p=j*sx+i;
            float discharge=logf(flow[p]);
            float r=smooth(40,410,rock[p]);
            rock[p]-=min(22.f,1.64f*discharge+.16f*sq(discharge))*r;
            flow[p]=sat(discharge*.178f);
        }
    }
    Point point(float u,float v)const{
        float a=mix(-80.f,74.f,u)*deg,r=mix(2270.f,5750.f,v);
        int x=int(u*(sx-1)+.5f),z=int(v*(sz-1)+.5f);
        int k=z*sx+x;
        float h=rock[k];
        V p=land::basin+dir(a)*r+Y*h;
        auto sample=[&](int i,int j){return rock[std::clamp(z+j,0,sz-1)*sx+std::clamp(x+i,0,sx-1)];};
        float horizon=0,basin=0;
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)if(i||j){
            float m=-2.f;
            float w=1/(spacing*(i&&j?1.4142f:1.f));
            for(int d:{3,9,22,47,98}){
                float slope=(sample(i*d,j*d)-h)*w/d;
                m=max(m,slope);
                if(d<=22)basin+=slope;
            }
            float s=max(m,0.f);
            horizon+=s*s/(s*s+1.f);
        }
        float valley=sat(basin*(1.f/24.f)+.5f);
        float ao=1.f-.122f*horizon;
        float dx=(sample(6,0)-sample(-6,0))/(12.f*spacing);
        float dz=(sample(0,6)-sample(0,-6))/(12.f*spacing);
        V normal=heading(a)*norm(V(-dx,1.f,-dz));
        return Point{p,{valley,flow[k]},Surface(FARSTONE,normal*.5f+V(.5f),ao)};
    }
};
}
void makeMountains(Scene& s,int quality){
    int nx=quality?4112:1472,nz=quality?1150:428;
    Glacier glacier(nx,nz);
    heightGrid(s,"glacier range",nx,nz,[&](float u,float v){
        return glacier.point(u,v);
    },DIST_MASK);
    heightGrid(s,"back range",620,115,[](float u,float v){
        float a=mix(71.f,284.f,u)*deg,r=mix(2200.f,5900.f,v);
        V p=land::basin+dir(a)*r;
        float h=bell(r,4330,1120)*(898+396*fbm(p.x*.0028f,p.z*.0028f,6,7)) - 110;
        return Point{p+Y*h,{.5,0},Surface(FARSTONE,{.5,1,.5},.72)};
    },DIST_MASK);
    heightGrid(s,"far hills",quality?1840:910,quality?478:220,[](float u,float v){
        float a=mix(-90.f,88.f,u)*deg,r=mix(402.f,3830.f,v);
        float h=land::foothill(a,r);
        V p=land::basin+dir(a)*r+Y*h;
        return Point{p,{a,r},Surface(DISTANT,{.12f,.165f,.105f})};
    },DIST_MASK);
    // 透過谷口看見的第二層山脊。維持比日輪下緣更低的仰角，讓山色向遠處淡出。
    heightGrid(s,"distant pass",quality?1576:692,quality?376:174,[](float u,float v){
        float a=mix(-51.f,-7.f,u),angle=a*deg;
        float r=5930.f+2970.f*v,x=angle*7400.f;
        V q=land::basin+dir(angle)*r;
        float shift=fbm(x*.0042f,r*.0029f,6,449);
        float h=mix(417.f,515.f,.61f*bell(a,-30.56f,5.46f)+.86f*bell(a,-22.9f,4.7f));
        float ridged=1.f-fabsf(n2(x*.0061f+shift,r*.00571f,786));
        float valley=105.f*bell(a,-27.1f,1.44f);
        float topo=shift*71+45*ridged+17*fbm(x*.027f,r*.021f,5,342);
        float axis=7370.f+293.f*n2(x*.0017f,1.f,338)+109.f*shift;
        float y=(h+topo-valley)*bell(r,axis,597.f)-58.f;
        y=min(y,.0768f*r+4.f*n2(x*.053f,r*.05f));
        return Point{q+Y*y,{angle,r},Surface(DISTANT,{.168f,.16f,.144f})};
    },DIST_MASK);
    heightGrid(s,"south hills",660,178,[](float u,float v){
        float a=mix(87.f,271.f,u)*deg,r=mix(421.f,3730.f,v);
        V p=land::basin+dir(a)*r+Y*land::foothill(a,r);
        return Point{p,{a,r},Surface(DISTANT,{.12f,.165f,.105f})};
    },DIST_MASK);
    s.stats("mountains");
}
namespace land {
struct Strip{
    int nx,nz;
    vector<V> nodes;
    const V& at(int i,int j)const{return nodes[(nx+1)*j+i];}
    // 依建模時的剖分方式求三角形重心與法線，讓路面的小物件貼地
    Anchor get(float u,float z,float param)const{
        float v=sat((z+185)/1015.f)*nz;
        int j=std::clamp(int(v),0,nz-1);
        int i=std::clamp(int(sat(param)*nx),0,nx-1);
        float x=road::center(z)+u*road::width(z);
        auto across=[&](int col){return mix(at(col,j).x,at(col,j+1).x,v-j);};
        float sign=across(0)<across(nx)?1.f:-1.f;
        while(i>0&&(x-across(i))*sign<0)i--;
        while(i<nx-1&&(x-across(i+1))*sign>0)i++;
        V a=at(i,j),b=at(i+1,j),c=at(i+1,j+1),d=at(i,j+1);
        bool swap=((i+j)&1)!=0;
        if(swap){V t=a;a=b;b=c;c=d;d=t;}
        V q{x,0,z};
        V e=dot(cross(c-a,q-a),Y)*dot(cross(c-a,b-a),Y)>=0?b:d;
        V n=norm(cross(c-a,e-a));
        if(n.y<0)n=-n;
        q.y=a.y-(n.x*(q.x-a.x)+n.z*(q.z-a.z))/max(n.y,.001f);
        return {q,n};
    }
};
static Strip samples[3];
Anchor surface(float u,float z){
    float x=fabsf(u);
    if(x<=road::edge)return samples[1].get(u,z,(u/road::edge+1.f)*.5f);
    float t=sat((x-road::edge+.068f)/37.f);
    for(int j=0;j<4;j++){
        float x0=t*(12.8f+15.f*t+87.f*sq(t*t));
        t=sat(t-(road::edge-.068f+x0-x)/(12.8f+30*t+435.f*sq(t*t)));
    }
    return samples[u<0?0:2].get(u,z,t);
}
}
void makeTerrain(Scene& s,int quality){
    s.begin("lake");
    s.quad({-4400,road::waterLevel,-3700},{3700,road::waterLevel,-3700},{3700,road::waterLevel,4510},{-4400,road::waterLevel,4510},Surface(WATER,V(1)));
    s.finish();
    const int size=quality?3400:1940;
    for(int side:{-1,1}){
        int nx=quality?134:81;
        auto& tab=land::samples[side+1];
        tab.nx=nx;tab.nz=size;tab.nodes.resize((nx+1)*(size+1));
        heightGrid(s,"verge",nx,size,[&](float x,float y){
            float z=mix(-185.f,830.f,y);
            float u=side*(road::edge-.068f+x*(12.8f+15.f*x+87.f*sq(x*x)));
            V p=land::pos(u,z);
            tab.nodes[int(y*size+.5f)*(nx+1)+int(x*nx+.5f)]=p;
            return Point{p,{u,z},Surface(GROUND,{.28f,.219f,.093f})};
        });
    }
    heightGrid(s,"rising east",154,613,[](float x,float y){
        float z=mix(-185.f,830.f,y);
        float u=road::edge+114.6f+x*636;
        V p=land::pos(u,z);p.y-=2.55f*smooth(.05f,.0f,x);
        return Point{p,{u,z},Surface(GROUND,{.21f,.185f,.077f})};
    });
    auto& tab=land::samples[1];tab.nx=40;tab.nz=quality?4210:2180;tab.nodes.resize((tab.nz+1)*41);
    heightGrid(s,"road",40,tab.nz,[&](float x,float y){
        float u=(x*2-1)*road::edge,z=mix(-185.f,830.f,y);
        u+=smooth(road::edge-.21f,road::edge,fabsf(u))*.047f*n2(z*1.43f,u*.7f);
        V p=road::at(u,z);
        tab.nodes[int(y*tab.nz+.5f)*41+int(x*40+.5f)]=p;
        return Point{p,{u,z},Surface(PAVEMENT,V(.085f))};
    },ROAD_MASK);
    s.stats("terrain");
}
