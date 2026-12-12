#ifndef AIR_GLSL
#define AIR_GLSL
// 數值以線性 RGB 的漫反射照度除以 π 表示
const vec3 sunlightE=vec3(5.9,2.84,1.05);
const vec3 skylightE=vec3(.39,.49,.65);
const vec3 earthE=vec3(.095,.078,.059);
vec3 sunSample(vec2 v){
    vec3 x=axisU(sunDir),y=cross(x,sunDir);
    return normalize(sunDir+sunRadius*(x*v.x+y*v.y));
}
float densityIntegral(float z){
    return abs(z)<.008?1.-z*.5:(1.-exp(-z))/z;
}
vec3 aerial(vec3 rgb,vec3 p,vec3 d,float dist){
    float am=dist*densityIntegral(d.y*dist*.0065)*exp(-max(p.y,-8.)*.0065);
    float ad=dist*densityIntegral(d.y*dist*.00048)*exp(-max(p.y,-8.)*.00048);
    vec3 beta=vec3(.000034,.000055,.000091)*ad+vec3(.000155,.000135,.000121)*am;
    vec3 tr=exp(-beta);
    float u=max(0.,dot(sunDir,d));
    float a=length(sunDir-d);
    vec3 ambient=vec3(.18,.306,.475)*(.67+.32*u*u);
    vec3 mist=vec3(.72,.304,.094)*(.37+1.02*pow(u,7.)+3.8*exp(-a*7.1));
    return rgb*tr+ambient*(1.-tr)+mist*(1.-exp(-.000185*am));
}
#endif
