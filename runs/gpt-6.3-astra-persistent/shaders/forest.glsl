#ifndef FOREST_GLSL
#define FOREST_GLSL
float cellCrack(vec2 p){
    ivec2 ij=ivec2(floor(p));vec2 f=fract(p);
    float a=8.,b=8.;
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++){
        ivec2 u=ivec2(x,y);
        vec2 delta=vec2(u)+.18+.64*hash2(h2(ij+u))-f;
        float d=dot(delta,delta);
        b=min(b,max(a,d));a=min(a,d);
    }
    return sqrt(b)-sqrt(a);
}
vec3 bark(Hit h,vec3 d,vec3 sun,float lit,vec3 indirect){
    vec3 n=h.n;
    vec2 uv=h.uv+hash2(h.key)*43.;
    float y=h.local.y;
    vec3 c=h.color;
    float ao=h.ao;
    if(h.t<80.){
        vec3 w=h.local;
        float a=fbm(vec3(w.x*3.,w.y*1.64,w.z*3.),4,.51);
        vec2 p=uv*vec2(13.,3.7)+vec2(a*.55,a*.11);
        p+=.32*(vn(p*1.13).xy-.5)+.11*vn(p*4.5+31.).xy;
        float crack=cellCrack(p);
        float scale=fbm(uv*vec2(36.,7.)+a,4,.48);
        float patina=fbm(w*vec3(8.,2.9,8.),4,.51);
        float ridge=ss(.018,.218,crack+.067*scale);
        float k=(.28+.92*ridge)*(.87+.41*scale+.12*a);
        c=mix(c,c*vec3(1.27,1.53,1.87),sat(.45+.44*patina));
        float moss=ss(.49,1.16,patina+a*.49+scale*.16+ss(2.1,0.,y)*.86);
        c=mix(c,vec3(.166,.189,.084),moss);
        c=max(c*k,vec3(.008));
        vec3 perturb=(vn(w*vec3(31.,9.,31.)).xyz-.5)*vec3(.79,.39,.79);
        n=normalize(n+perturb+vec3(.22,.06,.22)*(vn(p).xyz-.5));
        ao*=.76+.23*ridge;
        if(h.mat==BIRCH){
            float band=fbm(uv*vec2(5.,43.)+a*vec2(.45,.25),4,.51);
            float scars=ss(.57,.85,band+.34*patina);
            float dark=max(scars,ss(.73,1.21,patina-.19*a+.69*ss(1.3,.14,y)));
            c=mix(h.color*vec3(.95,1.,1.04)*(.95+.16*band+.14*a),vec3(.06,.046,.032),dark);
        }
    }
    float cosL=sat(dot(n,sun));
    vec3 fill=mix(earthE,skylightE,.37+.34*n.y);
    fill=mix(fill,indirect,.78);
    float sheen=.17*specularSun(n,-d,sun,.54,.031);
    return c*(fill*ao+sunlightE*lit*cosL)+sunlightE*lit*min(.053,sheen);
}
vec3 litter(Hit h,vec3 d,vec3 sun,float lit,vec3 indirect){
    vec2 uv=h.uv;
    float a=fbm(uv*vec2(5.,7.)+hash2(h.var)*26.,4,.53);
    float edge=abs(2.*uv.x-1.);
    float mid=ss(.029,.012,edge);
    float b=n3(h.p*271.);
    float rib=ss(.048,.023,abs(fract((uv.y-edge*.25+.005*b)*7.)-.5));
    float fade=ss(.39,.71,edge*.25+a*.46+.18*b);
    vec3 c=mix(h.color,vec3(.071,.042,.018),fade);
    c*=.89+.31*a+.31*b+.31*mid+.13*rib;
    vec3 n=normalize(h.n+.67*(vn(h.p*193.).xyz-.5));
    float nl=.734*sat(dot(n,sun))+.173*abs(dot(n,sun))+.104*sat(dot(d,sun));
    float spec=specularSun(n,-d,sun,.311,.037);
    return c*(indirect*(.67+.29*h.ao)+sunlightE*lit*nl)+sunlightE*lit*min(.037,spec*.09);
}
vec3 foliage(Hit h,vec3 d,vec3 sun,float lit,vec3 indirect){
    vec3 n=h.n;
    float nl=dot(n,sun);
    float back=sat(dot(d,sun));
    float wrap=sat(.29+.75*nl);
    float trans=sat(-nl)*.57+.79*pow(back,6.);
    float ao=h.ao;
    vec3 fill=mix(earthE,skylightE,.42+.38*n.y);
    vec3 tint=vec3(.86,1.,.52);
    if(h.mat==NEEDLE){
        trans*=.64;
        tint=vec3(.79,1.,.76);
    }
    fill=mix(fill,indirect,.76);
    vec3 c=h.color;
    float age=hashf(h.key);
    float gain=h.mat==LEAF?.76:h.mat==GRASS?.83:1.;
    float spec=.135*specularSun(n,-d,sun,.39,.036);
    if(h.mat==LEAF){
        float red=ss(.21,.59,c.r-1.61*c.g);
        c=mix(c,vec3(lum(c)),.085+.149*red);
        c*=vec3(1.-.07*age,.959+.041*age,1.);
        spec*=1.32;
    }
    return c*(fill*mix(ao,1.,.21)+sunlightE*lit*(wrap*.73+trans*tint)*gain)
          +sunlightE*lit*min(.118,spec)*gain;
}
#endif
