#ifndef COMMON_GLSL
#define COMMON_GLSL
#include "materials.h"
#define PI 3.14159265358979323846
#define TAU 6.2831853071795864769
#define UP vec3(0,1,0)
#define RIGHT vec3(1,0,0)
#define FWD vec3(0,0,1)
layout(local_size_x=8,local_size_y=8,local_size_z=1)in;
layout(push_constant)uniform Dispatch{ivec2 origin;int samp;int pass;ivec2 size;int slice;int extra;} pc;
layout(binding=5,std430)readonly buffer Parameters{vec4 par[];};
layout(binding=6,std430)buffer Film{vec4 film[];};
layout(binding=7,std430)writeonly buffer OutputPixels{uvec2 outputPix[];};
layout(binding=8,std430)buffer Glow{vec4 bloom[];};
layout(binding=9,std430)buffer Auxiliary{vec4 aux[];};
layout(binding=10)uniform sampler2D rng2;
layout(binding=11)uniform sampler3D rng3;
layout(binding=12,rgba16f)uniform writeonly image2D skyImg;
layout(binding=13)uniform sampler2D skyTex;
layout(binding=14,rgba16f)uniform writeonly image3D fogImg;
layout(binding=15)uniform sampler3D fogTex;
layout(binding=16,std430)buffer Optics{vec4 opt[];};
layout(binding=20)uniform sampler3D vaporTex;
#define dims par[0].xy
#define seconds par[0].z
#define spp int(par[0].w)
#define focal par[1].x
#define exposure par[1].z
#define sunDir par[2].xyz
#define sunRadius par[2].w
#define quality int(par[3].x)
#define debugMode int(par[3].y)
#define frameId int(par[3].z)
#define noiseTarget par[30].x
int budgetIndex(ivec2 p){return p.x/8+(p.y/8)*((int(dims.x)+7)/8);}
#define roadLane par[28].x
#define roadEdge par[28].y
#define waterLevel par[28].z
ivec2 pixel(){return pc.origin+ivec2(gl_GlobalInvocationID.xy);}
#define START_PIXEL ivec2 pix=pixel();if(any(greaterThanEqual(pix,pc.size)))return;int id=pix.y*pc.size.x+pix.x
float sq(float x){return x*x;}
float sat(float x){return clamp(x,0.,1.);}
vec2 sat(vec2 x){return clamp(x,0.,1.);}
vec3 sat(vec3 x){return clamp(x,0.,1.);}
float ss(float a,float b,float x){float u=sat((x-a)/(b-a));return u*u*(3.-2.*u);}
float bell(float x,float c,float w){return exp(-sq((x-c)/w));}
float max3(vec3 c){return max(c.r,max(c.g,c.b));}
float lum(vec3 v){return dot(v,vec3(.2126,.7152,.0722));}
vec2 unit(float a){return vec2(cos(a),sin(a));}
vec3 axisU(vec3 d){return normalize(cross(d,abs(d.y)>.96?FWD:UP));}
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
uint hash32(uint x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
uint h2(ivec2 p){return hash32(uint(p.x)*0x5a37d8b9u+uint(p.y)*0x83c49821u);}
uint h3(ivec3 p){return hash32(uint(p.x)*0x5a37d8b9u+uint(p.y)*0x83c49821u+uint(p.z)*0xdc1b36a9u);}
float u01(uint x){return float(x>>8)*5.96046447754e-8;}
float hashf(uint x){return u01(hash32(x));}
vec2 hash2(uint x){return vec2(hashf(x+167371u),hashf(x+34623u));}
vec3 hash3(uint x){return vec3(hash2(x),hashf(x+958431u));}
vec2 disk(vec2 r){return unit(TAU*r.x)*sqrt(r.y);}
float rand(inout uint s){s=s*747796405u+2891336453u;return hashf(s);}
vec4 ntex(vec2 p){return textureLod(rng2,(p+.5)/2048.,0.);}
vec4 ntex(vec3 p){return textureLod(rng3,(p+.5)/128.,0.);}
vec4 vn(vec2 p){vec2 f=fract(p);return ntex(p+f*f*(3.-2.*f)-f);}
vec4 vn(vec3 p){vec3 f=fract(p);return ntex(p+f*f*(3.-2.*f)-f);}
float n2(vec2 p){return vn(p).r*2.-1.;}
float n3(vec3 p){return vn(p).r*2.-1.;}
float fbm(vec2 p,int n,float k){float a=1.,r=0.;for(int i=0;i<n;i++){r+=n2(p)*a;a*=k;p=mat2(1.63,-1.22,1.22,1.63)*p+vec2(3.12,32.475);}return r;}
float fbm(vec3 p,int n,float k){float a=1.,r=0.;for(int i=0;i<n;i++){r+=n3(p)*a;a*=k;p=mat3(0,1.6,1.2,-1.6,.72,-.96,-1.2,-.96,1.28)*p+1.81;}return r;}
// 將天空取樣密度集中在前方地平線附近
vec2 skyUV(vec3 d){
    float a=atan(d.x,d.z),b=asin(clamp(d.y,-1.,1.));
    float u=abs(a)<1.16?abs(a)*(.335/1.16):.335+(abs(a)-1.16)*(.165/(PI-1.16));
    float v=b<-.08?.89+(-.08-b)*(.11/(PI*.5-.08)):b>.72?.16-(b-.72)*(.16/(PI*.5-.72)):.89-(b+.08)*(.73/.80);
    return vec2(.5+sign(a)*u,v);
}
vec3 skyDir(vec2 uv){
    float u=abs(uv.x-.5),v=uv.y;
    float a=(u<.335?u*(1.16/.335):1.16+(u-.335)*((PI-1.16)/.165))*sign(uv.x-.5);
    float b=v>.89?-.08-(v-.89)*((PI*.5-.08)/.11):v<.16?.72+(.16-v)*((PI*.5-.72)/.16):(.89-v)*(.80/.73)-.08;
    return vec3(sin(a)*cos(b),sin(b),cos(a)*cos(b));
}
vec3 skylight(vec3 d){
    vec2 relative=par[20].xz-vec2(-76.,0.)-vec2(4.27,5.66)*seconds;
    vec3 v=normalize(d+vec3(relative.x,0,relative.y)*(max(0.,d.y)*ss(.058,.19,d.y)/3520.));
    return textureLod(skyTex,skyUV(v),0.).rgb;
}
vec3 solar(vec3 d){
    float r=length(d-sunDir)/sunRadius;
    return vec3(1110.,668.,243.)*ss(1.023,.973,r)*(.68+.32*sqrt(sat(1.-r*r)));
}
vec3 skyColor(vec3 d){return skylight(d)+solar(d);}
vec2 screen(vec2 coord){return (coord*2.-dims)*vec2(1,-1)*(focal/dims.x);}
vec2 project(vec3 d){return (dims+d.xy*vec2(1,-1)*(dims.x/(focal*d.z)))*.5;}
struct Camera{vec3 p;mat3 car;vec3 eye;mat3 lens;};
Camera cameraAt(float t){
    Camera a;
    a.p=mix(par[4].xyz,par[12].xyz,t);
    a.car=mat3(mix(par[5].xyz,par[13].xyz,t),mix(par[6].xyz,par[14].xyz,t),mix(par[7].xyz,par[15].xyz,t));
    a.eye=mix(par[8].xyz,par[16].xyz,t);
    a.lens=mat3(mix(par[9].xyz,par[17].xyz,t),mix(par[10].xyz,par[18].xyz,t),mix(par[11].xyz,par[19].xyz,t));
    return a;
}
Camera currentCamera(){return Camera(par[20].xyz,mat3(par[21].xyz,par[22].xyz,par[23].xyz),par[24].xyz,mat3(par[25].xyz,par[26].xyz,par[27].xyz));}
#endif
