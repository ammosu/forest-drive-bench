#ifndef INDIRECT_GLSL
#define INDIRECT_GLSL
bool thinSurface(uint m){return m==LEAF||m==NEEDLE||m==GRASS||m==FLOWER;}
// 下一個交點的估計出射光。太陽以單獨的陰影光線積分，天空查表不含太陽盤。
vec3 bounceMaterial(Hit h,vec3 d,vec3 l){
    vec3 p=h.p;
    vec3 c=h.color;
    vec3 n=h.n;
    float nl=sat(dot(n,l));
    bool thin=thinSurface(h.mat);
    if(thin)nl=.18+.61*abs(dot(n,l))+.12*sat(dot(d,l));
    vec3 fill=skylightE*(.33+.29*n.y)+earthE*(.57-.49*n.y);
    if(h.mat==PAVEMENT){
        c=vec3(.078,.077,.075);
        float u=abs(h.uv.x);
        if(abs(u-roadLane)<.062)c=vec3(.43);
        if(abs(u-.124)<.053)c=vec3(.51,.32,.037);
        fill+=skylightE*.19;
    }
    if(h.mat==GROUND)c=vec3(.136,.118,.057)*(.9+.32*n2(p.xz*.97));
    if(h.mat==BIRCH)c*=.75;
    if(h.mat==BARK)c*=.86;
    if(h.mat==DISTANT)c*=.68;
    if(h.mat==FARSTONE)c=vec3(.224);
    if(h.mat==WATER)return min(skylight(reflect(d,UP)),vec3(1.5))*.52+vec3(.035,.068,.074);
    float vis=nl>.003?sunlight(p+(thin?l:h.ng)*(.0016+h.t*.000003),l,1600.):0.;
    vec3 radiance=c*(fill*mix(.74,1.,h.ao)+sunlightE*nl*vis);
    return radiance;
}
vec3 environment(vec3 p,vec3 n,vec3 sun,uint key,bool thin){
    vec2 q=seq(key,2);
    if(thin){
        bool opposite=q.y<.29;
        q.y=opposite?q.y/.29:(q.y-.29)/.71;
        n=opposite?-n:n;
    }
    vec3 d=cosineHemisphere(n,q);
    vec3 base=mix(earthE,skylightE,.5+.39*n.y);
    Hit h;
    vec3 L;
    if(!intersect(outside,sceneMask,p,d,.0026,5800.,h)){
        L=skylight(d);
        L=mix(skylightE*vec3(.87,.97,1.14),min(L,vec3(2.1,1.48,1.34)),.48);
    }else{
        L=bounceMaterial(h,d,sun);
        if(h.t>65.)L=aerial(L,p,d,h.t);
        L*=.31+.69*ss(0.,.23,h.t);
        L=min(L,vec3(1.46,1.26,1.19));
    }
    // 以低頻的多重反射補足其餘路徑，避免葉叢內部失去層次
    return .19*base+L*.92+vec3(.012,.012,.014);
}
vec3 indirectAt(Hit h,vec3 sun,uint key){
    bool thin=thinSurface(h.mat);
    vec3 n=normalize(mix(h.n,h.ng,.06));
    vec3 p=h.p+(thin?vec3(0.):h.ng*.00143);
    if(h.t>167.||debugMode==4)return mix(earthE,skylightE,.47+.38*n.y);
    return environment(p,n,sun,key,thin);
}
#endif
