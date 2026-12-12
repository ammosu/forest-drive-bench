#ifndef LAND_GLSL
#define LAND_GLSL
#include "brdf.glsl"
#include "indirect.glsl"
#include "forest.glsl"
#include "road.glsl"
#include "roadworks.glsl"
vec3 mountains(Hit h,vec3 d,vec3 sun,float lit){
    vec3 p=h.p;
    vec3 large=normalize(h.color*2.-1.);
    vec3 n=normalize(mix(h.n,h.ng,.39));
    vec3 dip=vec3(p.x,p.y+.29*p.x+.185*p.z,p.z);
    float wash=fbm(dip*.014,4,.52);
    float noise=n3(p*.18);
    float strata=fbm((dip+vec3(0.,wash*4.,0.))*vec3(.046,.34,.036),4,.54);
    float vertical=fbm(p*vec3(.094,.026,.078),4,.55);
    vec3 perturb=vn(p*.29).xyz*2.-1.;
    vec3 N=normalize(n+perturb*.19);
    float grade=.32*large.y+.68*n.y;
    float snowline=672.+fbm(p*.0048,4,.5)*124.+vertical*33.;
    float altitude=ss(-46.,602.,p.y-snowline);
    float iceAge=ss(-140.,67.,p.y-snowline);
    float bench=(h.uv.x-.5)*.32+.113*h.uv.y;
    float snow=grade-.727+.412*altitude+bench+.027*large.x+.043*strata+.03*noise+.04*wash;
    float ice=ss(-.067,.057,snow)*iceAge;
    vec3 rock=vec3(.184,.186,.193)*clamp(.83+wash*.29+vertical*.24+.29*strata+noise*.09,.27,1.42);
    vec3 albedo=mix(rock,vec3(.82,.877,.939)*(.948+.059*wash+.038*strata),ice);
    vec3 shape=normalize(mix(n,large,.58));
    float turn=sat(dot(shape,vec3(-.95,.27,.17)));
    float side=sat(dot(large,vec3(-.95,.27,.17)));
    float facing=ss(-.55,.91,dot(shape,sun));
    float high=ss(230.,1330.,p.y);
    float airlight=.19+.62*max(0.,shape.y)+.27*high;
    float occlusion=.06+.94*sq(h.ao);
    vec3 ambient=vec3(.288,.444,.774)*airlight*occlusion;
    vec3 fill=vec3(.061,.062,.086)*(.67+.84*high)*h.ao;
    vec3 warm=vec3(1.72,.631,.193)*(.68*turn+.32*side)*(.46+.54*facing)*high*occlusion;
    // 日光掠過稜線時，露在外面的積雪從側面接受較暖的天光。
    float ridge=ss(.78,.977,h.ao-.065*h.uv.y-.08*(h.uv.x-.5));
    float west=sat(dot(normalize(mix(n,large,.68)),normalize(vec3(-.87,.29,.17))));
    float rim=ss(.231,.831,west+.14*strata+.11*wash);
    float cap=ss(682.,1267.,p.y);
    warm+=vec3(3.62,1.13,.27)*cap*rim*(.109+.891*ridge)*(.45+.55*ice);
    float nl=max(0.,dot(N,sun));
    return albedo*(ambient+fill+warm+sunlightE*lit*nl);
}
vec3 hills(Hit h,vec3 sun,float lit){
    vec3 p=h.p;
    float trees=fbm(p.xz*.031,5,.51)*.5+fbm(vec3(p.x*.31,p.y*.097,p.z*.31),3,.54)*.56;
    vec3 albedo=mix(vec3(.04,.068,.061),vec3(.139,.137,.089),sat(.4+trees*.74));
    vec3 n=normalize(h.n+(vn(p*.23).xyz-.5)*.75);
    return albedo*(skylightE*.78+sunlightE*lit*sat(dot(n,sun))*.54);
}
vec3 roughSoil(Hit h,vec3 sun,float lit,vec3 indirect){
    vec3 p=h.p;
    float a=fbm(p.xz*.26,5,.52),b=fbm(p.xz*4.25,4,.55);
    vec3 albedo=mix(vec3(.138,.167,.054),vec3(.32,.188,.069),sat(a+.28))*(.78+.31*b);
    float curb=ss(roadEdge+1.14,roadEdge,abs(h.uv.x));
    albedo=mix(albedo,vec3(.18,.158,.13)*(.8+.35*b),curb);
    vec3 n=normalize(h.n+(vn(p.xz*7.88).xyz-.5)*.8);
    return albedo*(indirect*(.83+.12*a)+sunlightE*lit*sat(dot(n,sun)));
}
vec3 stone(Hit h,vec3 sun,float lit,vec3 indirect){
    vec3 p=h.p;
    vec3 n=normalize(mix(h.n,h.ng,.59));
    float a=fbm(p*2.16,5,.49);
    float b=fbm(p*vec3(5.,14.,6.),4,.53);
    float g=n3(p*105.);
    float layer=fbm(vec3(p.x*1.27,(p.y-.41*p.x+.18*p.z+a*.13)*9.67,p.z*1.61),4,.58);
    float lichen=ss(.23,.99,a*.88+.23*b+.22*g+.59*n.y-.09);
    float band=ss(.27,.91,layer+g*.11);
    vec3 base=h.color*(.78+.24*a+.31*b+.46*g);
    base=mix(base,vec3(.32,.305,.284)*(.79+.32*g),band*.73);
    base=mix(base,vec3(.155,.151,.069)*(.67+b*.23+g*.48),lichen);
    if(h.mat==COBBLE)base=h.color*(.83+g*.36);
    base*=mix(.38,1.,ss(.012,.282,p.y-waterLevel+.049*a+.037*b));
    n=normalize(n+(vn(p*24.4).xyz-.5)*.44+(vn(p*6.).xyz-.5)*.23);
    vec3 ambient=mix(earthE,skylightE,.48+.38*n.y);
    return base*(mix(ambient,indirect,.82)*h.ao+sunlightE*lit*sat(dot(n,sun)));
}
vec3 terrainSurface(Hit h,vec3 d,vec3 sun,vec3 indirect){
    float eps=.0015+h.t*.000003;
    bool plant=h.mat==LEAF||h.mat==NEEDLE||h.mat==GRASS||h.mat==FLOWER;
    float lit=sunlight(h.p+(plant?sun:h.ng)*eps,sun,17500.);
    if(h.mat>=WOOD&&h.mat<=MARKER)return roadworks(h,d,sun,lit,indirect);
    if(h.mat==DRYLEAF)return litter(h,d,sun,lit,indirect);
    if(plant)return foliage(h,d,sun,lit,indirect);
    if(h.mat==BARK||h.mat==BIRCH)return bark(h,d,sun,lit,indirect);
    if(h.mat==FARSTONE)return mountains(h,d,sun,lit);
    if(h.mat==DISTANT)return hills(h,sun,lit);
    if(h.mat==GROUND)return roughSoil(h,sun,lit,indirect);
    if(h.mat==ROCK||h.mat==COBBLE)return stone(h,sun,lit,indirect);
    return h.color*(earthE+skylightE*sat(h.n.y*.5+.5)+sunlightE*lit*sat(dot(h.n,sun)));
}
// 水面的法線是重力波和毛細波高度的空間導數。
// k 是波數，色散式包含重力和水面張力；同一片水在不同畫格會保持相位連續。
vec2 waveSlope(vec2 p,float angle,float wavelength,float steep,float seed){
    float k=TAU/wavelength;
    vec2 axis=unit(angle);
    float omega=sqrt(k*(9.80665+.000073*k*k));
    return steep*axis*cos(k*dot(axis,p)-seconds*omega+seed);
}
float waterFresnel(float cosI){
    float n=1.333;
    float t=sqrt(sat(1.-(1.-cosI*cosI)/(n*n)));
    return .5*(sq((cosI-n*t)/(cosI+n*t))+sq((cosI*n-t)/(cosI*n+t)));
}
vec3 lake(Hit hit,vec3 d,uint key,out vec3 rd,out float factor){
    vec3 p=hit.p;
    vec2 q=p.xz;
    vec2 wind=vec2(.051,.188)*seconds;
    float calm=sat(.48+.42*n2((q-wind)*.083)+.19*n2(q*.028));
    vec2 stream=vn((q-wind)*.35).xz-.5;
    vec2 swell=q+stream*.096;
    vec2 slope=waveSlope(swell,1.27,3.641,.0041,1.43)
              +waveSlope(swell,.58,1.914,.00455,4.82)
              +waveSlope(swell,2.235,1.464,.00541,4.423)
              +waveSlope(swell,1.616,.907,.00782,2.78)
              +waveSlope(swell,2.089,.635,.00567,1.1);
    vec2 fine=q+stream*.0315+.017*slope;
    vec2 cap=waveSlope(fine,1.71,.414,.0083,5.165)
            +waveSlope(fine,.673,.349,.0072,2.12)
            +waveSlope(fine,2.413,.234,.0065,4.)
            +waveSlope(fine,.19,.205,.0047,1.6)
            +waveSlope(fine,1.31,.182,.0068,3.813)
            +waveSlope(fine,2.032,.127,.0066,3.541)
            +waveSlope(fine,1.207,.092,.006,4.157)
            +waveSlope(fine,1.638,.063,.0057,2.52);
    vec2 u=seq(key,6);
    vec2 micro=unit(TAU*u.x)*sqrt(-2.*log(max(.00001,u.y)));
    vec2 grain=vn(q*vec2(12.36,25.48)-seconds*vec2(2.,4.8)).xy-.5;
    float flow=n2(q*vec2(.028,.071)+vec2(-.029,.011)*seconds);
    float rush=ss(-.031,.697,flow+.287*n2(q*vec2(.169,.286)+.041*seconds));
    float boundary=ss(4.7,13.6,length((q-vec2(-188.4,266.7))*vec2(.68,1.1)));
    float windSpeed=(.615+.926*calm+.781*rush)*(.737+.263*boundary);
    vec2 v=slope*(.79+.31*windSpeed)+cap*(.819*windSpeed)+grain*.014+
           micro*(.0012+.0029*windSpeed);
    vec3 n=normalize(vec3(-v.x,1.,-v.y));
    rd=reflect(d,n);
    rd.y=max(.00024,abs(rd.y)*(.36+.64*ss(-.007,.007,rd.y)));
    factor=waterFresnel(sat(dot(n,-d)));
    return vec3(.012,.064,.087)*(.61+.32*calm);
}
vec3 secondary(vec3 p,vec3 d,vec3 sun){
    Hit h;
    if(!intersect(outside,sceneMask,p,d,.004,24000.,h))return skylight(d);
    if(h.mat==FARSTONE||h.mat==DISTANT)return aerial(h.color*.16,p,d,h.t);
    float nl=sat(.15+.71*dot(h.n,sun));
    vec3 color=h.color*(skylightE*(.42+.37*h.n.y)+sunlightE*nl*sunlight(h.p+sun*.003,sun,480.));
    if(h.mat==WATER)color=skylight(reflect(d,UP))*.55;
    return aerial(color,p,d,h.t);
}
layout(binding=22)uniform sampler3D roadLight;
float roadSun(Hit h,inout vec3 sun){
    float span=(h.p.z+96.)/48.;
    if(span<=0.||span>=16.)return sunlight(h.p+h.ng*.0025,sun,13800.);
    vec3 extent=vec3(textureSize(roadLight,0));
    vec3 uv=vec3(.5+.125*h.uv.x,(fract(span)*(extent.y-2.)+1.)/extent.y,(floor(span)+.5)/extent.z);
    vec3 light=textureLod(roadLight,uv,0.).xyz;
    if(light.x<.998&&light.x>.0001){
        vec3 dirMean=sunSample(light.yz/light.x);
        sun=normalize(dirMean+sqrt(light.x)*(sun-sunDir));
    }
    return light.x;
}
float pavementCoverage=0.;
vec3 roadSurface(Hit h,vec3 d,vec3 sun,vec3 indirect,uint key){
    pavementCoverage=1.;
    Paving a=asphalt(h,d);
    vec3 p=h.p+h.ng*.0025;
    vec3 v=-d,n=a.normal;
    float lit=roadSun(h,sun);
    float nl=sat(dot(n,sun));
    float nv=sat(dot(n,v));
    float direct=specularSun(n,v,sun,a.rough,.041)*a.glossy;
    vec3 color=a.color*indirect+sunlightE*lit*(a.color*nl+min(direct*.56,14.));
    vec3 halfV=visibleGGX(n,v,a.rough,seq(key,3));
    vec3 env=reflect(d,halfV);
    float ne=sat(dot(env,n));
    if(ne>0.&&dot(env,h.ng)>.001){
        float weight=schlick(.043,dot(v,halfV))*reflectAttenuation(nv,ne,a.rough);
        vec3 incident=secondary(p,env,sun);
        color+=incident*weight*a.glossy;
    }
    return color;
}
vec3 worldRadiance(vec3 p,vec3 d,vec3 sun,uint key,out float dist){
    Hit h;
    if(!intersect(outside,sceneMask,p,d,.005,24000.,h)){dist=24000.;return skyColor(d);}
    dist=h.t;
    bool water=h.mat==WATER;
    float fres=1.;
    vec3 bottom=vec3(0.),o=p,w=d;
    if(water){
        o=h.p+UP*.002;
        bottom=lake(h,d,key,w,fres);
        if(!intersect(outside,sceneMask,o,w,.005,24000.,h))
            return aerial(mix(bottom,skyColor(w),fres),p,d,dist);
    }
    vec3 indirect=water?mix(earthE,skylightE,.5+.36*h.n.y):indirectAt(h,sun,key);
    vec3 c=h.mat==PAVEMENT?roadSurface(h,w,sun,indirect,key):terrainSurface(h,w,sun,indirect);
    c=aerial(c,o,w,h.t);
    if(water)c=aerial(mix(bottom,c,fres),p,d,dist);
    return c;
}
#endif
