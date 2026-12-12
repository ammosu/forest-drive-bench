#pragma once
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <array>
#include <string>
#include <stdexcept>
#include <chrono>
#include <utility>
#include <functional>
#include <limits>

using uint = uint32_t;
using std::min;
using std::max;
using std::vector;
using std::array;
using std::string;
constexpr float pi = 3.14159265358979323846f;
constexpr float tau = 2*pi;
constexpr float deg = pi/180;
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float sq(float x){return x*x;}
inline float frac(float x){return x-std::floor(x);}
inline float hermite(float x){return x*x*(3-2*x);}
inline float smooth(float a,float b,float x){return hermite(sat((x-a)/(b-a)));}
inline float bell(float x,float center,float width){return std::exp(-sq((x-center)/width));}
template<class T> T mix(T a,T b,float x){return a+(b-a)*x;}

struct V2{
    float x=0,y=0;
    constexpr V2()=default;
    constexpr V2(float a,float b):x(a),y(b){}
    V2 operator+(V2 b)const{return {x+b.x,y+b.y};}
    V2 operator-(V2 b)const{return {x-b.x,y-b.y};}
    V2 operator*(float k)const{return {x*k,y*k};}
};
struct V{
    float x=0,y=0,z=0;
    constexpr V()=default;
    constexpr V(float a,float b,float c):x(a),y(b),z(c){}
    constexpr explicit V(float v):x(v),y(v),z(v){}
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator-()const{return {-x,-y,-z};}
    V operator*(float k)const{return {x*k,y*k,z*k};}
    V operator/(float k)const{return *this*(1.f/k);}
    V operator*(V b)const{return {x*b.x,y*b.y,z*b.z};}
    void operator+=(V b){*this=*this+b;}
    void operator-=(V b){*this=*this-b;}
    void operator*=(float k){*this=*this*k;}
    float& operator[](int i){return (&x)[i];}
};
constexpr V X(1,0,0), Y(0,1,0), Z(0,0,1);
inline V operator*(float s,V v){return v*s;}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len2(V a){return dot(a,a);}
inline float len(V a){return sqrtf(len2(a));}
inline V norm(V a){return a* (1.f/sqrtf(max(len2(a),1.e-22f)));}
inline V perp(V a){return norm(cross(a,fabsf(a.y)<.95f?Y:Z));}
inline V dir(float a){return {sinf(a),0,cosf(a)};}
inline V pol(float a,float rise){return dir(a)*cosf(rise)+Y*sinf(rise);}
inline V rot(V v,V ax,float a){return v*cosf(a)+cross(ax,v)*sinf(a)+ax*(dot(ax,v)*(1-cosf(a)));}
struct V4{
    float x,y,z,w;
    constexpr V4():x(0),y(0),z(0),w(0){}
    constexpr V4(float a,float b,float c,float d):x(a),y(b),z(c),w(d){}
    constexpr V4(V v,float a=0):x(v.x),y(v.y),z(v.z),w(a){}
    V xyz()const{return {x,y,z};}
};
struct Mat{
    V x=X,y=Y,z=Z;
    V operator*(V b)const{return x*b.x+y*b.y+z*b.z;}
    Mat operator*(Mat b)const{return {*this*b.x,*this*b.y,*this*b.z};}
    Mat operator*(float s)const{return {x*s,y*s,z*s};}
    Mat scale(V s)const{return {x*s.x,y*s.y,z*s.z};}
    Mat transpose()const{return {{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}};}
};
inline Mat heading(float a){return {dir(a+pi/2),Y,dir(a)};}
inline Mat turn(V ax,float a){return {rot(X,ax,a),rot(Y,ax,a),rot(Z,ax,a)};}
inline Mat alignY(V up,float a=0){V w=norm(up),u=perp(w);return Mat{u,w,cross(u,w)}*heading(a);}
inline Mat look(V fwd,V up=Y){V w=norm(fwd),u=norm(cross(up,w));return {u,cross(w,u),w};}

inline uint hash32(uint x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
inline uint hash3(int x,int y,int z=0){return hash32(x*0x5a37d8b9u+y*0x83c49821u+z*0xdc1b36a9u);}
inline float u01(uint x){return (x>>8)*(1.f/16777216.f);}
struct Rng{
    uint state;
    explicit Rng(uint seed=1):state(seed){}
    uint bits(){state=state*747796405u+2891336453u;uint s=((state>>((state>>28u)+4u))^state)*277803737u;return (s>>22u)^s;}
    float operator()(){return u01(bits());}
    float operator()(float lo,float hi){return mix(lo,hi,(*this)());}
    float s(){return (*this)(-1,1);}
    float g(){return ((*this)()+(*this)()+(*this)()+(*this)()-2)*1.73205f;}
    bool chance(float p){return (*this)()<p;}
    int idx(int n){return int(bits()%uint(n));}
    int count(int lo,int hi){return lo+idx(hi-lo+1);}
    V unit(){float h=s();return Y*h+dir((*this)()*tau)*sqrtf(1-h*h);}
    V disk(){return dir((*this)()*tau)*sqrtf((*this)());}
};
inline float noise(float x,float z,uint key=17){
    int i=int(floorf(x)),j=int(floorf(z));
    float u=hermite(x-i),v=hermite(z-j);
    auto h=[key](int a,int b){return u01(hash3(a,b,key));};
    return mix(mix(h(i,j),h(i+1,j),u),mix(h(i,j+1),h(i+1,j+1),u),v);
}
inline float n2(float x,float z,uint key=17){return (noise(x,z,key)-.5f)*2;}
inline float fbm(float x,float z,int n=5,uint key=17,float gain=.5f){
    float a=1,f=0;
    for(int i=0;i<n;i++){f+=n2(x,z,key+i)*a;a*=gain;float p=x*1.623f+z*1.223f;z=z*1.623f-x*1.223f;x=p;}
    return f;
}
inline uint pack(V c,float w=1){
    auto b=[](float t){return uint(sat(t)*255+.5f);};
    return b(c.x)|(b(c.y)<<8)|(b(c.z)<<16)|(b(w)<<24);
}
inline uint packN(V n){
    auto b=[](float t){return uint(int(std::round(std::clamp(t,-1.f,1.f)*511)))&1023;};
    return b(n.x)|(b(n.y)<<10)|(b(n.z)<<20);
}
inline double now(){using namespace std::chrono;return duration<double>(steady_clock::now().time_since_epoch()).count();}
inline void fail(const string& s){throw std::runtime_error(s);}
