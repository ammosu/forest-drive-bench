#ifndef OPTICS_GLSL
#define OPTICS_GLSL
ivec2 levelSize(int k){return ivec2(par[32+k].xy);}
int levelStart(int k){return int(par[32+k].z);}
int anamStart(int k){return int(par[32+k].w);}
vec4 filmAt(ivec2 p){
    ivec2 i=clamp(p,ivec2(0),ivec2(dims)-1);return film[i.x+i.y*int(dims.x)]/float(spp);
}
vec4 rawAt(vec2 p){
    vec2 q=p-.5;
    ivec2 a=ivec2(floor(q));vec2 f=fract(q);
    return mix(mix(filmAt(a),filmAt(a+ivec2(1,0)),f.x),mix(filmAt(a+ivec2(0,1)),filmAt(a+ivec2(1)),f.x),f.y);
}
vec4 radialAt(ivec2 p,int k){
    ivec2 size=levelSize(k);
    ivec2 a=clamp(p,ivec2(0),size-1);
    return bloom[levelStart(k)+a.x+size.x*a.y];
}
vec4 linearAt(ivec2 p,int k){
    ivec2 size=ivec2(levelSize(k).x,levelSize(1).y);
    ivec2 a=clamp(p,ivec2(0),size-1);
    return aux[anamStart(k)+a.x+a.y*size.x];
}
vec3 radial(vec2 p,int k){
    vec2 q=p*exp2(-float(k))-.5;
    ivec2 a=ivec2(floor(q));vec2 f=fract(q);
    return mix(mix(radialAt(a,k),radialAt(a+ivec2(1,0),k),f.x),mix(radialAt(a+ivec2(0,1),k),radialAt(a+ivec2(1,1),k),f.x),f.y).rgb;
}
vec3 horizontal(vec2 p,int k){
    vec2 q=p*vec2(exp2(-float(k)),.5)-.5;
    ivec2 a=ivec2(floor(q));vec2 f=fract(q);
    return mix(mix(linearAt(a,k),linearAt(a+ivec2(1,0),k),f.x),mix(linearAt(a+ivec2(0,1),k),linearAt(a+ivec2(1,1),k),f.x),f.y).rgb;
}
vec3 flareTap(vec2 p,float w){
    float v=clamp(log2(w*dims.x),1.,11.999);
    int k=int(v);
    return mix(horizontal(p,k),horizontal(p,k+1),fract(v));
}
vec3 glowTap(vec2 p,float w){
    float v=clamp(log2(w*dims.x),1.,11.999);
    int k=int(v);
    return mix(radial(p,k),radial(p,k+1),fract(v));
}
#endif
