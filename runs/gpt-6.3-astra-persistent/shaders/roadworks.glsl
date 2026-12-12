#ifndef WORK_GLSL
#define WORK_GLSL
float curveMark(vec2 p){
    float edge=.34-(abs(p.x)+abs(p.y))*.707107;
    float frame=ss(.008,.01,edge)*ss(.026,.024,edge);
    float t=sat((p.y+.198)/.368);
    float u=t-sin(t*TAU)*.086;
    float x=p.x+.071*sin(u*TAU);
    float w=abs(x)*inversesqrt(1.+sq(1.212*cos(u*TAU)*(1.-.54*cos(t*TAU))));
    float winding=ss(.031,.029,w)*ss(-.262,-.259,p.y)*ss(.201,.198,p.y);
    float head=ss(.080,.077,abs(p.x)+.66*(p.y-.153))*ss(.152,.155,p.y);
    return max(frame,max(winding,head));
}
vec3 roadworks(Hit h,vec3 d,vec3 sun,float lit,vec3 indirect){
    vec3 n=h.n;
    vec3 diffuse=h.color;
    float rough=.36;
    float intensity=.83;
    float f0=.034;
    vec3 env=indirect;
    if(h.mat==WOOD){
        vec2 uv=h.uv+hash2(h.var)*21.;
        float bent=fbm(uv*vec2(8.,2.8),3,.55);
        vec2 q=uv+vec2(.009*bent,0);
        float grain=fbm(q*vec2(184.,6.3),4,.54);
        float saw=fbm(q*vec2(38.,3.6),5,.63);
        float deep=ss(.59,1.02,saw*.43+grain*.71+.36*bent);
        float moss=ss(.512,.87,bent*.43+n3(h.p*4.14)*.66+grain*.239+.16*sat(n.y));
        float grit=n3(h.p*364.);
        diffuse=mix(diffuse,vec3(.246,.228,.203),sat(.52+.21*bent+.167*saw));
        diffuse*=max(.044,(.788+.233*grain+.198*saw+.282*grit)*(1.-.752*deep));
        diffuse=mix(diffuse,vec3(.096,.104,.055)*(.964+.44*grit),moss);
        n=normalize(n+(vn(q*vec2(218.,31.)).rgb-.5)*.179);
        rough=.493;
        intensity=.47;
    }else if(h.mat==IRON){
        float a=fbm(h.p*41.,3,.59);
        float b=n3(h.p*316.);
        float oxide=ss(.68,1.18,.46*a+.34*b+.57*n3(h.p*9.11));
        diffuse=mix(diffuse*.524,vec3(.168,.077,.036),oxide);
        diffuse*=.944+.13*a+.26*b;
        n=normalize(n+.059*(vn(h.p*379.).rgb-.5));
        f0=mix(.284,.064,oxide);rough=.187+.076*b+.227*oxide;
        intensity=.714;
    }else if(h.mat==MARKER){
        vec2 p=h.uv*354.;
        p.x+=.5*floor(p.y);
        float lens=ss(.51,.37,length(fract(p)-.5));
        diffuse*=.673+.34*lens;
        rough=.15;
        env+=skylightE*.28;
        intensity=.928;
    }else if(h.mat==SIGN){
        float sign=curveMark(h.uv);
        float haze=fbm(h.uv*13.37,4,.54);
        float wear=ss(.43,.89,.66*haze+.32*n2(148.*h.uv)+.21*n2(h.uv*41.56));
        diffuse=mix(diffuse,vec3(.012,.011,.008),sign);
        diffuse=mix(diffuse,vec3(.316,.242,.147),.43*wear);
        diffuse*=.92+.077*haze+.19*n2(h.uv*633.);
        env+=skylightE*.26;
        n=normalize(n+.018*(vn(h.p*36.).xyz-.5));
        rough=.288;intensity=.561;
    }
    float nl=sat(dot(n,sun));
    float spec=specularSun(n,-d,sun,rough,f0);
    return diffuse*env+sunlightE*lit*(nl*diffuse+intensity*min(spec,2.4));
}
#endif
