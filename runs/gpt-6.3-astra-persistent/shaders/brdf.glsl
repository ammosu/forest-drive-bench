#ifndef BRDF_GLSL
#define BRDF_GLSL
float fifth(float s){return s*s*s*s*s;}
float schlick(float k,float v){return mix(k,1.,fifth(1.-sat(v)));}
vec3 fresnel(vec3 f0,float v){return mix(f0,vec3(1.),fifth(1.-sat(v)));}
mat3 basis(vec3 n){vec3 u=axisU(n);return mat3(u,cross(n,u),n);}
vec3 cosineHemisphere(vec3 n,vec2 q){return basis(n)*vec3(disk(q),sqrt(1.-q.y));}
// GGX 的可見微表面分布，從局部視線取樣可見的半向量
vec3 visibleGGX(vec3 n,vec3 v,float alpha,vec2 q){
    mat3 t=basis(n);
    vec3 V=transpose(t)*v;
    vec3 v1=normalize(vec3(alpha*V.xy,max(.001,V.z)));
    vec2 p=disk(q);
    float z=mix(-v1.z,1.,q.y);
    float k=sqrt(max(0.,1.-z*z));
    vec3 cap=vec3(unit(TAU*q.x)*k,z);
    vec3 m=cap+v1;
    return normalize(t*vec3(m.xy*alpha,max(m.z,.00001)));
}
float Dvis(float nv,float nl,float nh,float alpha){
    float a2=alpha*alpha;
    float dn=1.+nh*nh*(a2-1.);
    float D=a2/max(1.e-12,dn*dn);
    float S=nl*sqrt(nv*nv*(1.-a2)+a2)+nv*sqrt(nl*nl*(1.-a2)+a2);
    return D*.5/max(1.e-6,S);
}
float specularSun(vec3 n,vec3 v,vec3 l,float alpha,float f0){
    vec3 h=normalize(v+l);
    float nv=max(.001,dot(n,v)),nl=sat(dot(n,l)),nh=sat(dot(n,h));
    float F=schlick(f0,dot(h,v));
    return Dvis(nv,nl,nh,alpha)*F*nl;
}
float reflectAttenuation(float nv,float nl,float alpha){
    if(nl<=0.)return 0.;
    float a2=alpha*alpha;
    float lv=sqrt(nv*nv*(1.-a2)+a2),ll=sqrt(nl*nl*(1.-a2)+a2);
    return nl*(lv+nv)/max(.00001,nl*lv+nv*ll);
}
layout(std430,binding=17)readonly buffer Samples{uint ordinates[];};
// 三角形置換，同一維度的前 2^k 次取樣始終各占一個區間。
uint nested(uint v,uint seed){
    v+=seed;
    v^=v*0x6e624eb6u;
    v*=((seed>>14u)|1u);
    v^=v*0x53a22864u;
    v^=v*0xd1b54a32u;
    return v;
}
float ordinate(uint key,int dim){
    uint seed=hash32(key^(uint(dim+1)*0x9e3779b9u));
    uint q=nested(ordinates[pc.samp*16+dim],seed);
    q^=hash32(uint(frameId)+seed+0x2e494e99u)<<5;
    return u01(bitfieldReverse(q));
}
vec2 seq(uint key,int dim){
    int index=dim==0?1:dim==1?3:dim==2?7:dim==3?9:dim==4?5:dim==5?11:13;
    return vec2(ordinate(key,index),ordinate(key,index+1));
}
float shutterTime(uint key){
    uint bits=ordinates[pc.samp*16]^(hash32(key+uint(frameId)*0x2482b347u)<<4);
    return u01(bitfieldReverse(bits^SHUTTER_SHIFT));
}
#endif
