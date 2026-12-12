#pragma once
#include "route.hpp"
namespace land {
constexpr V basin(-90.f,0,230.f);
// 兩段向湖面敞開的路肩
inline float clearing(float z){
    float c0=smooth(58,143,z)*(1-smooth(221,271,z));
    float c1=smooth(326,398,z)*(1-smooth(535,616,z));
    return max(c0,c1);
}
inline float shore(float z){
    float wide=52.f+13.f*sinf(z*.031f)+9.f*n2(z*.033f,12.f)+12.f*bell(z,302,46);
    return mix(wide,10.2f+1.4f*sinf(z*.103f)+.7f*n2(z*.27f,1.f),clearing(z));
}
inline float soil(float u,float z){
    float a=fabsf(u),f=max(0.f,a-road::edge),x=road::center(z)+u*road::width(z);
    float g=road::asphalt(std::clamp(u,-road::edge,road::edge),z);
    float near=smooth(.17f,4.6f,f);
    float small=.037f*fbm(x*1.1f,z*1.1f,4,391,.53f)+.103f*n2(x*.37f,z*.37f,7);
    float bumps=fbm(x*.089f,z*.089f,4,404,.525f);
    float base=fbm(x*.023f,z*.023f,4,81,.525f);
    float grit=small*smooth(.03f,1.5f,f)+.44f*near*bumps;
    if(u<0){
        float clear=clearing(z);
        float h=shore(z);
        float shoreFall=smooth(.16f,h-road::edge+2.25f,f);
        float rise=near*(.28f+base*1.13f+1.51f*bell(z,33,29)+.48f*bell(z,289,23));
        float low=g+rise*(1-clear)-.036f*f+grit-.26f*clear*smooth(0,3,f);
        return mix(low,road::waterLevel-1.9f+grit,shoreFall)-.013f;
    }
    float cut=1.3f*bell(z,78,33)+.7f*bell(z,20,30)+1.24f*bell(z,332,51)+.86f*bell(z,509,35);
    float gain=.12f+.092f*cosf(z*.036f)+.12f*cut;
    float ditch=.27f*bell(f,1.69f,.87f);
    float bench=(.9f+.43f*base)*cut*3.22f*smooth(1.8f,11.3f,f);
    float h=g-.024f-min(.11f,.035f*f)+grit-ditch+bench+max(0.f,f-3.f)*gain;
    h+=near*(base*(.68f+min(5.f,f*.041f))+.12f*bumps*min(6.f,.11f*f));
    return h+smooth(80.f,272.f,f)*(11.f+9.f*fbm(.008f*x,.008f*z,4,42));
}
inline V pos(float u,float z){return {road::center(z)+u*road::width(z),soil(u,z),z};}
inline float height(float x,float z){return soil(road::offset(x,z),z);}
inline V normal(float x,float z,float e=.13f){
    return norm(V(height(x-e,z)-height(x+e,z),2*e,height(x,z-e)-height(x,z+e)));
}
inline float foothill(float angle,float r){
    float a=angle/deg;
    float x=r*sinf(angle),z=r*cosf(angle);
    float density=1-.83f*bell(a,-29,15.f);
    density*=.8f+.29f*sinf(a*.086f+.64f);
    float base=fbm(x*.0039f,z*.0039f,5,380,.48f);
    float w=fbm(x*.0122f,z*.0122f,4,433);
    float irregular=75.f*n2(x*.0021f,z*.0021f,581)+16.f*w;
    float valley=1.f-.8f*bell(a,-32,18);
    float first=bell(r+irregular,875+127*sinf(a*.12f),315);
    float second=bell(r+irregular,1790+196*cosf(a*.097f),422);
    float third=bell(r+irregular,2430+338*sinf(a*.077f),635);
    float h=(110.f+44.f*base)*first*valley+max(second*(234.f+88.f*base),third*(355.f+104.f*base));
    h+=base*23+w*9;
    h=h*density-18.f;
    return mix(road::waterLevel-6.f,h,smooth(487.f+irregular,698.f+irregular,r));
}
}
void makeMountains(Scene& s,int quality);
void makeTerrain(Scene& s,int quality);
void makeForest(Scene& s,int quality);
void makeCabin(Scene& s,int quality);
namespace land {
struct Anchor{V p,n;};
Anchor surface(float u,float z);
}
void makeUnderstory(Scene& s,int quality);
void makeRocks(Scene& s,int quality);
void makeRoadside(Scene& s,int quality);
void makeRoadworks(Scene& s);
