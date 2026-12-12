#ifndef QUERY_GLSL
#define QUERY_GLSL
layout(binding=0)uniform accelerationStructureEXT outside;
layout(binding=1)uniform accelerationStructureEXT cabin;
uint sceneMask=STATIC_WORLD|LIVING_MASK;
struct Vertex{vec3 p;uint norm;vec2 uv;uint tint;uint type;};
layout(std430,binding=2)readonly buffer Positions{Vertex vertices[];};
layout(std430,binding=3)readonly buffer Indices{uint indices[];};
layout(std430,binding=4)readonly buffer Instances{uvec4 instanceData[];};
struct Hit{
    vec3 p,n,ng,local;
    vec2 uv;
    vec3 color;
    float ao,t;
    uint mat,key,var;
};
vec3 unpackN(uint b){
    return vec3(bitfieldExtract(int(b),0,10),bitfieldExtract(int(b),10,10),bitfieldExtract(int(b),20,10))*(1./511.);
}
bool intersect(accelerationStructureEXT tree,uint mask,vec3 p,vec3 d,float tmin,float tmax,out Hit h){
    rayQueryEXT r;
    rayQueryInitializeEXT(r,tree,gl_RayFlagsOpaqueEXT,mask,p,tmin,d,tmax);
    while(rayQueryProceedEXT(r)){}
    if(rayQueryGetIntersectionTypeEXT(r,true)==gl_RayQueryCommittedIntersectionNoneEXT)return false;
    uvec4 row=instanceData[rayQueryGetIntersectionInstanceCustomIndexEXT(r,true)];
    uint k=(row.x+uint(rayQueryGetIntersectionPrimitiveIndexEXT(r,true)))*3;
    Vertex a=vertices[indices[k]],b=vertices[indices[k+1]],c=vertices[indices[k+2]];
    vec2 bc=rayQueryGetIntersectionBarycentricsEXT(r,true);
    vec3 w=vec3(1.-bc.x-bc.y,bc);
    h.t=rayQueryGetIntersectionTEXT(r,true);
    h.p=p+d*h.t;
    h.local=a.p*w.x+b.p*w.y+c.p*w.z;
    h.uv=a.uv*w.x+b.uv*w.y+c.uv*w.z;
    vec4 tint=unpackUnorm4x8(a.tint)*w.x+unpackUnorm4x8(b.tint)*w.y+unpackUnorm4x8(c.tint)*w.z;
    h.color=tint.rgb*unpackUnorm4x8(row.z).rgb;h.ao=tint.a;
    h.mat=a.type&255u;h.key=row.y;h.var=a.type>>8;
    mat3 normals=transpose(mat3(rayQueryGetIntersectionWorldToObjectEXT(r,true)));
    vec3 ns=normals*(unpackN(a.norm)*w.x+unpackN(b.norm)*w.y+unpackN(c.norm)*w.z);
    vec3 ng=normals*cross(b.p-a.p,c.p-a.p);
    h.ng=normalize(ng*(dot(d,ng)>0.?-1.:1.));
    h.n=dot(ns,ns)<1e-14?h.ng:normalize(ns*(dot(ng,ns)*dot(ng,d)>0.?-1.:1.));
    return true;
}
bool blocker(accelerationStructureEXT tree,uint mask,vec3 p,vec3 d,float tmin,float tmax){
    rayQueryEXT r;
    rayQueryInitializeEXT(r,tree,gl_RayFlagsOpaqueEXT|gl_RayFlagsTerminateOnFirstHitEXT,mask,p,tmin,d,tmax);
    while(rayQueryProceedEXT(r)){}
    return rayQueryGetIntersectionTypeEXT(r,true)!=gl_RayQueryCommittedIntersectionNoneEXT;
}
float sunlight(vec3 p,vec3 d,float maxLen){
    return blocker(outside,sceneMask,p,d,.002,maxLen)?0.:1.;
}
#endif
