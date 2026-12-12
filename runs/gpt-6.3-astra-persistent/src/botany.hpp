#pragma once
#include "terrain.hpp"
namespace flora {
struct Shoot{
    V p;
    float radius;
};
inline void branch(Scene& s,const vector<Shoot>& nodes,Surface bark,int sides=6,bool cut=false){
    int k=s.vcount(),n=int(nodes.size());V u;float arc=0,phase=0;
    for(int j=0;j<n;j++){
        const auto& a=nodes[j];
        int j0=max(0,j-1),j1=min(n-1,j+1);
        V t=nodes[j1].p-nodes[j0].p;float delta=max(len(t),.00001f);
        float slope=(nodes[j0].radius-nodes[j1].radius)/delta;t=t/delta;
        u=j?norm(u-t*dot(t,u)):perp(t);
        V v=cross(t,u);if(j)arc+=len(a.p-nodes[j-1].p);
        for(int i=0;i<=sides;i++){
            float f=float(i)/sides,phi=tau*f+phase;
            V d=u*cosf(phi)+v*sinf(phi);
            s.vert(a.p+d*a.radius,norm(d+t*slope),{f*tau*nodes[0].radius,arc},bark);
        }
        phase+=.025f;
    }
    s.grid(k,sides,n-1);
    if(cut){
        int j=k+(n-1)*(sides+1);V axis=norm(nodes.back().p-nodes[n-2].p);
        Surface wood(LOG,{.47f,.288f,.132f},bark.ao);
        uint mid=s.vert(nodes.back().p,axis,{.5f,.5f},wood);
        for(int i=0;i<sides;i++)s.tri(mid,j+i,j+i+1);
    }
}
inline void needle(Scene& s,V p,V axis,V halfWidth,V normal,Surface c,float shade=1){
    uint k=s.vcount();
    s.vert(p-halfWidth,normal,{0,0},c.vary(shade));
    s.vert(p+halfWidth,normal,{1,0},c.vary(shade));
    s.vert(p+axis,normal,{.5f,1},c);
    s.tri(k,k+1,k+2);
}
inline void leaf(Scene& s,V p,V axis,V w,V n,Surface c,float fold=0){
    uint k=s.vcount();V drift=n*(fold*len(w));
    s.vert(p,n,{.5f,0},c.vary(.86f));
    s.vert(p+axis*.49f+w+drift,norm(n-norm(w)*fold),{1,.52f},c);
    s.vert(p+axis,n,{.5f,1},c);
    s.vert(p+axis*.46f-w+drift,norm(n+norm(w)*fold),{0,.51f},c);
    s.quad(k,k+1,k+2,k+3);
}
struct Species{
    int id;
    float radius,height,width;
    int family;
};
void makeMaples(Scene& s);
int lakeside(Scene& scene,float height,int variant);
Species conifer(Scene& s,Rng& rng,int family,int lod);
Species deciduous(Scene& s,Rng& rng,int type,int lod);
Species farTree(Scene& s,Rng& rng,int lod);
}
