#pragma once
#include "math.hpp"
#include "materials.h"

struct Vertex{
    V p; uint normal;
    V2 uv; uint tint, type;
};
struct Tr{uint a,b,c;};
struct MeshInfo{
    string name;
    uint start, first, size, tris;
};
struct Instance{
    Mat m;
    V origin;
    int mesh;
    uint key;
    uint mask;
    uint tint;
};
// 快門期間各個時刻共用幾何和材質，只替換動態物件的變換矩陣。
struct Moving{
    uint start;
    std::function<bool(float,V&,Mat&)> pose;
    void update(vector<Instance>& items,float time)const{
        auto& it=items[start];
        it.mask=pose(time,it.origin,it.m)?LIVING_MASK:0;
    }
};
struct Surface{
    uint id;
    V color;
    float ao;
    Surface(uint m,V c=V(1.f),float a=1.f):id(m),color(c),ao(a){}
    Surface vary(float f)const{return {id,color*f,ao};}
    Surface seed(uint r)const{return {(id&255u)|(r<<8),color,ao};}
};
struct Scene{
    vector<Vertex> vertices;
    vector<Tr> faces;
    vector<MeshInfo> meshes;
    vector<Instance> world,car;
    vector<Moving> motion;
    uint64_t triSum=0;
    uint seed=0;
    uint vcount()const{return (uint)vertices.size();}
    uint tcount()const{return (uint)faces.size();}
    int begin(const string& name){
        meshes.push_back({name,vcount(),tcount(),0,0});
        return int(meshes.size()-1);
    }
    int end(){
        int id=int(meshes.size()-1);
        auto& m=meshes[id];
        m.size=vcount()-m.start;m.tris=tcount()-m.first;
        if(!m.tris||!m.size)fail(m.name+" is empty");
        return id;
    }
    void place(int mesh,V pos={},Mat m={},uint mask=WORLD_MASK,V tint=V(1),uint key=0){
        if(mesh<0||mesh>=(int)meshes.size())fail("invalid mesh");
        if(!key)key=hash32(++seed);
        auto& list=(mask&(CABIN_MASK|GLASS_MASK))?car:world;
        list.push_back({m,pos,mesh,key,mask,pack(tint)});
        triSum+=meshes[mesh].tris;
    }
    int finish(uint mask=WORLD_MASK,V pos={},Mat m={}){
        int mesh=end();place(mesh,pos,m,mask);return mesh;
    }
    void animate(int mesh,std::function<bool(float,V&,Mat&)> pose,V tint=V(1)){
        uint key=hash32(++seed);
        motion.push_back({uint(world.size()),std::move(pose)});
        world.push_back({{},V{},mesh,key,0,pack(tint)});
        motion.back().update(world,0.f);
        triSum+=meshes[mesh].tris;
    }
    uint vert(V p,V normal,V2 uv,Surface s){
        vertices.push_back({p,packN(normal),uv,pack(s.color,s.ao),s.id});return vcount()-1;
    }
    void tri(uint a,uint b,uint c){faces.push_back({a,b,c});}
    void quad(uint a,uint b,uint c,uint d){tri(a,b,c);tri(a,c,d);}
    void face(V a,V b,V c,Surface s){
        V n=norm(cross(b-a,c-a));uint k=vcount();
        vert(a,n,{0,0},s);vert(b,n,{1,0},s);vert(c,n,{.5f,1},s);tri(k,k+1,k+2);
    }
    void quad(V a,V b,V c,V d,Surface s,V2 uvScale={1,1}){
        V n=norm(cross(c-a,d-b));uint k=vcount();
        vert(a,n,{0,0},s);vert(b,n,{uvScale.x,0},s);vert(c,n,uvScale,s);vert(d,n,{0,uvScale.y},s);
        quad(k,k+1,k+2,k+3);
    }
    void box(V c,V h,Surface s,Mat m={}){
        V a=m.x*h.x,b=m.y*h.y,d=m.z*h.z;
        for(int i=0;i<3;i++){
            quad(c+d-a-b,c+d+a-b,c+d+a+b,c+d-a+b,s,{2*len(a),2*len(b)});
            quad(c-d+a-b,c-d-a-b,c-d-a+b,c-d+a+b,s,{2*len(a),2*len(b)});
            std::swap(a,b);std::swap(b,d);
        }
    }
    void grid(uint k,int nx,int ny,bool alternate=false){
        for(int y=0;y<ny;y++,k+=nx+1)
            for(int x=0;x<nx;x++){
                uint a=k+x,b=a+1,c=b+nx+1,d=c-1;
                if(alternate&&((x+y)&1))quad(b,c,d,a);else quad(a,b,c,d);
            }
    }
    template<class F>
    void patch(int nx,int ny,Surface s,F point,bool alternate=false){
        uint k=vcount();
        for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
            float a=float(i)/nx,b=float(j)/ny;
            V p=point(a,b);
            float dx=.08f/nx,dy=.08f/ny;
            V u=point(min(a+dx,1.f),b)-point(max(0.f,a-dx),b);
            V v=point(a,min(b+dy,1.f))-point(a,max(0.f,b-dy));
            vert(p,norm(cross(u,v)),{a,b},s);
        }
        grid(k,nx,ny,alternate);
    }
    void ellipsoid(V c,V radii,Surface s,Mat m={},int nx=24,int ny=12){
        uint k=vcount();
        for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
            float u=float(i)/nx,v=float(j)/ny;
            V d=pol(u*tau,(v-.5f)*pi);
            V n=norm(V(d.x/radii.x,d.y/radii.y,d.z/radii.z));
            vert(c+m*(d*radii),m*n,{u,v},s);
        }
        grid(k,nx,ny);
    }
    void cylinder(V a,V b,float r0,float r1,Surface s,int sides=8,bool caps=false){
        V w=norm(b-a),u=perp(w),v=cross(w,u);uint k=vcount();
        float l=len(b-a),slope=(r0-r1)/max(l,.000001f);
        for(int i=0;i<sides;i++){
            float f=float(i)/sides,angle=f*tau;
            V d=u*cosf(angle)+v*sinf(angle),n=norm(d+w*slope);
            vert(a+d*r0,n,{f,0},s);vert(b+d*r1,n,{f,l},s);
        }
        for(int i=0;i<sides;i++){
            uint j=k+i*2,h=k+(i+1)%sides*2;
            quad(j,h,h+1,j+1);
            if(caps&&i&&i<sides-1){tri(k,h,j);tri(k+1,j+1,h+1);}
        }
    }
    void rod(V a,V b,float r,Surface s,int sides=8,bool caps=false){cylinder(a,b,r,r,s,sides,caps);}
    // 任意折線的平行移動標架，避免彎曲時截面翻面
    void sweep(const vector<V>& p,const vector<float>& radii,Surface s,int sides,bool closed=false,float us=1){
        int n=int(p.size());if(n<2)return;
        uint k=vcount();V u;float arc=0;
        for(int j=0;j<n;j++){
            int ja=j?j-1:(closed?n-2:0),jb=j+1<n?j+1:(closed?1:j);
            V w=norm(p[jb]-p[ja]);
            u=j?norm(u-w*dot(u,w)):perp(w);V v=cross(w,u);
            if(j)arc+=len(p[j]-p[j-1]);
            for(int i=0;i<=sides;i++){
                float f=float(i)/sides;V d=u*cosf(tau*f)+v*sinf(tau*f);
                vert(p[j]+d*radii[j],d,{f*us,arc},s);
            }
        }
        grid(k,sides,n-1);
    }
    void wire(const vector<V>& p,float r,Surface s,int sides=8,bool closed=false){sweep(p,vector<float>(p.size(),r),s,sides,closed);}
    template<class F>
    void strand(F curve,int segments,float rad,Surface mat,int sides=8,bool closed=false){
        vector<V> p;
        for(int i=0;i<=segments;i++)p.push_back(curve(float(i)/segments));
        wire(p,rad,mat,sides,closed);
    }
    void stats(const string& label){
        fprintf(stderr,"%-15s  %7.3f Mv %7.3f Mt   %5zu meshes  %8zu instances  %9.2f Mtris  %.2f GiB input\n",
            label.c_str(),vcount()*1e-6,tcount()*1e-6,meshes.size(),world.size()+car.size(),triSum*1e-6,
            (32.*vcount()+12.*tcount())/(1ll<<30));
    }
};
static_assert(sizeof(Vertex)==32);
struct Config{
    int width=1280,height=536,first=0,count=1,step=1,spp=4;
    float fps=24,shutter=.48f,exposure=1.f,aperture=1.f,adaptive=0,reconstruct=0;
    int mode=0,quality=1;
    int tile=256,initial=0;
    string output="out/temp/render",stats,caps;
    vector<int> picked;
    int frameAt(int j)const{return picked.empty()?first+j*step:picked.at(j);}
    double until=0;
    bool verbose=false,geomOnly=false,raw=false,resume=false;
};
struct Frame{
    V4 f[PARAM_N]{};
};
void createScene(Scene& scene,const Config& cfg);
void makeFlight(Scene& scene);
Frame camera(const Config& cfg,float frame);
