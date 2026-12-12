#ifndef MIST_GLSL
#define MIST_GLSL
const float mistFar=263.;
float mistDepth(float u){return u*u*sqrt(u)*mistFar;}
float mistCoord(float t){return pow(clamp(t/mistFar,0.,1.),.4);}
vec3 hazeView(vec3 color,vec2 coord,float dist){
    if(debugMode==2)return color;
    vec3 extent=vec3(textureSize(fogTex,0));
    float z=(mistCoord(dist)*(extent.z-1.)+.5)/extent.z;
    vec4 v=textureLod(fogTex,vec3(coord,z),0.);
    return v.xyz+color*v.w;
}
#endif
