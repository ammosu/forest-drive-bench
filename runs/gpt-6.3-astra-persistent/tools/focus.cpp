#include "focus.hpp"
#include "terrain.hpp"

namespace {
constexpr float clip=.048f;
struct Sample{float depth=0,mask=0;};
struct Target{
    int w,h;
    float focal;
    vector<Sample> cells;
    Target(int width,int height,float factor):w(width),h(height),focal(.5f*w/factor),cells(w*h){}
    V project(V p)const{
        float z=1/p.z;
        return {w*.5f+p.x*focal*z-.5f,h*.5f-p.y*focal*z-.5f,z};
    }
    void projected(V a,V b,V c,float weight){
        V e=b-a,d=c-a;
        float det=e.x*d.y-e.y*d.x;
        if(fabsf(det)<1.e-7f)return;
        int x0=max(0,int(ceilf(min({a.x,b.x,c.x})))),x1=min(w-1,int(floorf(max({a.x,b.x,c.x}))));
        int y0=max(0,int(ceilf(min({a.y,b.y,c.y})))),y1=min(h-1,int(floorf(max({a.y,b.y,c.y}))));
        if(x1<x0||y1<y0)return;
        float inv=1.f/det;
        for(int y=y0;y<=y1;y++){
            float r=y-a.y;
            for(int x=x0;x<=x1;x++){
                float s=x-a.x;
                float u=(s*d.y-r*d.x)*inv,v=(r*e.x-s*e.y)*inv;
                if(u<-.00004f||v<-.00004f||u+v>1.00004f)continue;
                float z=a.z+u*e.z+v*d.z;
                auto& pixel=cells[y*w+x];
                if(z>pixel.depth)pixel={z,weight};
            }
        }
    }
    void draw(V a,V b,V c,float weight){
        if(max({a.z,b.z,c.z})<=clip)return;
        if(min({a.z,b.z,c.z})>=clip){projected(project(a),project(b),project(c),weight);return;}
        // 車窗框或座椅有時橫跨攝影機的裁切面，先切去後方頂點。
        V p=c,q[4];int n=0;
        for(V x:{a,b,c}){
            if((p.z>=clip)!=(x.z>=clip))q[n++]=project(p+(x-p)*((clip-p.z)/(x.z-p.z)));
            if(x.z>=clip)q[n++]=project(x);
            p=x;
        }
        for(int j=2;j<n;j++)projected(q[0],q[j-1],q[j],weight);
    }
    void render(const Scene& scene,const Frame& t){
        Mat lens{t.f[25].xyz(),t.f[26].xyz(),t.f[27].xyz()};
        Mat view=lens.transpose();
        V eye=t.f[24].xyz();
        vector<V> coords(scene.vertices.size());
        for(auto it:scene.car){
            if((it.mask&CABIN_MASK)==0)continue;
            const auto& m=scene.meshes[it.mesh];
            float base=.53f;
            if(m.name=="steering wheel"){
                V normal=turn(X,road::wheelTilt)*Z;
                it.m=turn(normal,t.f[29].x);
                it.origin=road::wheelPivot-it.m*road::wheelPivot;
                base=.978f;
            }else if(m.name=="speed hand"||m.name=="tachometer hand"){
                float reading=m.name=="speed hand"?t.f[29].z/200.f:t.f[29].y/8000.f;
                it.m=turn(X,road::dialTilt)*turn(Z,2.36f-4.72f*reading);
                base=.12f;
            }else if(m.name=="instrument binnacle")base=.27f;
            else if(m.name=="bonnet & wipers")base=.8f;
            else if(m.name=="greenhouse")base=.44f;
            for(uint k=m.start;k<m.start+m.size;k++){
                coords[k]=view*(it.m*scene.vertices[k].p+it.origin-eye);
            }
            for(uint k=m.first;k<m.first+m.tris;k++){
                auto [a,b,c]=scene.faces[k];
                uint type=scene.vertices[a].type&255;
                float strength=base;
                if(type==MIRROR)strength=0;
                if(type==BONNET||type==CHROME||type==ALLOY)strength=1.f;
                if(type==LIGHT||type==DIAL)strength=.104f;
                draw(coords[a],coords[b],coords[c],strength);
            }
        }
    }
};
const Scene& geometry(){
    static const Scene car=[](){Scene s;makeCabin(s,2);return s;}();
    return car;
}
}
Focus guide(int width,int height,int frame){
    Config cfg;cfg.width=width;cfg.height=height;cfg.quality=2;
    Frame t=camera(cfg,frame);
    int w=(width+1)/2,h=(height+1)/2;
    Target screen(w,h,t.f[1].x);
    screen.render(geometry(),t);
    Focus output{w,h,vector<float>(w*h),vector<float>(w*h)};
    Mat car{t.f[21].xyz(),t.f[22].xyz(),t.f[23].xyz()};
    Mat view=car*Mat{t.f[25].xyz(),t.f[26].xyz(),t.f[27].xyz()};
    V origin=t.f[20].xyz()+car*t.f[24].xyz();
    V sun=t.f[2].xyz();
    #pragma omp parallel for schedule(static)
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        // 反投影與 resolve.comp 的取樣位置對齊。這裡只要中心光線與快門中央時間。
        float cx=(i+.25f-w*.5f)/screen.focal;
        float cy=(h*.5f-j-.25f)/screen.focal;
        float r=cx*cx+cy*cy;
        float sx=cx*(.974f+.018f*r),sy=cy*(.974f+.016f*r);
        int x=std::clamp(int(sx*screen.focal+w*.5f),0,w-1);
        int y=std::clamp(int(-sy*screen.focal+h*.5f),0,h-1);
        auto pixel=screen.cells[y*w+x];
        output.cabin[j*w+i]=pixel.mask;
        if(pixel.depth>0)continue;
        V d=view*V{sx,sy,1};
        // 以日輪在水面的鏡射方向預估高亮度波紋的位置。岸線後方才有湖水。
        if(d.y>-.009f||d.z<=.001f)continue;
        float lateral=fabsf(d.x*sun.z-d.z*sun.x);
        if(lateral>.142f)continue;
        V hit=origin+d*((road::waterLevel-origin.y)/d.y);
        float shore=-road::offset(hit.x,hit.z)-land::shore(hit.z);
        float pool=smooth(-4,6,shore);
        if(pool==0)continue;
        float vertical=fabsf(norm(d).y+sun.y);
        output.water[j*w+i]=pool*smooth(.009f,.042f,-d.y)*smooth(.123f,.039f,lateral)*smooth(.173f,.068f,vertical);
    }
    return output;
}
