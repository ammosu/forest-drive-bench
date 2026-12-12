#ifndef LENS_GLSL
#define LENS_GLSL
// 徑向散射、片基紅暈和柱面鏡組的水平拉光
vec3 bloomOf(vec2 p,vec3 c){
    vec3 a=radial(p,1);
    vec3 b=glowTap(p,.0027);
    vec3 small=glowTap(p,.0053);
    vec3 near=glowTap(p,.011);
    vec3 mid=glowTap(p,.024);
    vec3 far=glowTap(p,.055);
    vec3 veil=glowTap(p,.135);
    vec3 halo=.017*a+.013*b+.009*small+.012*near+.013*mid+.009*far+.006*veil;
    vec3 emulsion=.0065*max(vec3(0),small*.55+near*.45-c)*vec3(1.,.242,.052);
    return .925*c+halo+emulsion;
}
vec3 squeeze(vec2 p){
    vec2 normP=(p-.5*dims)/dims.x;
    float dy=normP.y*normP.x*.0018*dims.x;
    vec2 offset=vec2(0.,dy);
    vec3 core=flareTap(p+offset,.023);
    vec3 mid=flareTap(p+offset,.084);
    vec3 wide=flareTap(p+offset,.227);
    vec3 edge=flareTap(p+offset,.431);
    vec3 horizontalBlue=vec3(.093,.433,1.04);
    vec3 shift=.5*(flareTap(p+vec2(0,.0041*dims.x),.178)+flareTap(p-vec2(0,.0054*dims.x),.178));
    float energy=lum(.0017*core+.0029*mid+.0033*wide+.0016*edge+.0011*shift);
    return horizontalBlue*energy+core*vec3(.0024,.00175,.0011)+wide*vec3(.001,.00034,.00022);
}
// 柱面鏡前後兩組鍍膜的反射線。從量到的日輪重心與能量計算，
// 光源在細枝後方只剩一小部分時，亮度與線寬一起變化。
float lineLobe(float y,float width){
    float footprint=sqrt(width*width+sq(.49/dims.x));
    return exp(-sq(y/footprint))*(width/footprint);
}
vec3 solarStreak(vec2 p){
    float vis=opt[0].z;
    if(vis<=.00003)return vec3(0.);
    vec2 src=(opt[0].xy-.5*dims)/dims.x;
    vec2 q=(p-opt[0].xy)/dims.x;
    float t=abs(q.x);
    float field=sat(length(src)*2.55);
    float curve=src.y*q.x*(.011-.024*q.x);
    float y=q.y+curve;
    float focus=.83+.174*field+.094*vis;
    float end=ss(.64,.174,t);
    float spread=1.-.44*ss(.051,.44,t);
    float fall=exp(-t*(4.49+t*1.37))*(.211+.789*end);
    float core=lineLobe(y,(.000414+.00036*spread)*focus);
    float blue=lineLobe(y+.00014,(.00082+.00125*spread)*focus);
    float wing=lineLobe(y+.00053,(.0016+.00314*spread)*focus);
    float broad=lineLobe(y,.0084*focus);
    float amber=lineLobe(y-.00064,.000831*focus);
    vec3 c=vec3(.047,.101,.193)*core+vec3(.009,.041,.107)*blue;
    c+=vec3(.004,.014,.039)*wing+vec3(.0032,.0045,.012)*broad;
    c+=vec3(.129,.064,.021)*amber*exp(-t*10.);
    float offset=.00244+.0035*abs(src.y);
    float prismatic=lineLobe(y+offset,.00046*focus)+.42*lineLobe(y-offset*1.34,.00057*focus);
    c+=vec3(.005,.016,.033)*prismatic*exp(-t*2.25);
    // 兩次反射的光束穿過不同的柱面，交點受日輪離軸量影響。
    float x=q.x+src.x;
    float caustic=bell(x,-src.x*.41,.038)+.73*bell(x,.51*src.x,.026);
    float tint=bell(x,-src.x*.67,.064);
    float lobe=lineLobe(y+.0011*src.x,.00074+.00155*caustic);
    vec3 fringe=(vec3(.005,.028,.081)*caustic+vec3(.039,.011,.003)*tint)*lobe;
    fringe+=vec3(.004,.012,.021)*lineLobe(y-.0056,.00104)*bell(x,-src.x*.36,.069);
    return (c*fall+fringe*ss(.73,.19,t))*vis;
}
float airyGhost(vec2 q,vec2 source,float t,float radius,float ratio,float blur,float rim){
    vec2 uv=(q-source*t)/vec2(radius*ratio,radius);
    // 光圈葉片、散焦圓和場邊貓眼形狀
    float a=atan(uv.y,uv.x);
    float r=length(uv)*(1.+.013*cos(9.*a+.8));
    float e=ss(1.+blur,1.-blur,r);
    float cut=ss(1.37,1.04,length(uv+source*1.57));
    float coating=.78+.22*cos(3.6*r+2.*a+t*7.);
    return cut*(e*(1.-rim*.78)*coating+rim*bell(r,.914,.043+blur*.54));
}
vec3 ghosts(vec2 p){
    vec2 u=(p-.5*dims)/dims.x;
    vec2 source=(opt[0].xy-.5*dims)/dims.x;
    float flux=opt[0].z;
    if(flux<=.0001)return vec3(0.);
    vec2 q=u-source;float r=length(q);
    float halo=exp(-r*15.54)+.58*exp(-r*47.);
    vec3 c=vec3(.177,.069,.017)*halo;
    c+=vec3(.0048,.0031,.0023)*exp(-length(q*vec2(2.83,4.05)));
    float angle=atan(q.y,q.x);
    float spikes=pow(abs(cos(angle*5.+.58)),min(292.,18.+r*3580.));
    spikes+=.37*pow(abs(sin(angle*7.+.93)),min(385.,27.+r*6890.));
    c+=vec3(3.07,1.76,.68)*spikes*exp(-89.*r);
    c+=vec3(.023,.011,.003)*airyGhost(u,source,.74,.076,.82,.43,.32);
    c+=vec3(.011,.007,.021)*airyGhost(u,source,.52,.032,.66,.27,.43);
    c+=vec3(.025,.012,.017)*airyGhost(u,source,.243,.022,.71,.28,.47);
    c+=vec3(.012,.018,.013)*airyGhost(u,source,-.18,.042,.82,.26,.56);
    c+=vec3(.032,.017,.011)*airyGhost(u,source,-.332,.0118,.67,.27,.35);
    c+=vec3(.006,.021,.023)*airyGhost(u,source,-.636,.031,.679,.17,.72);
    c+=vec3(.012,.005,.003)*airyGhost(u,source,-.641,.032,.695,.167,.59);
    c+=vec3(.006,.012,.024)*airyGhost(u,source,-.678,.029,.68,.16,.61);
    // 偏軸入射使後鏡組的次級像沿切線方向截去一側，紅藍邊緣分開。
    vec2 pupil=(u+.654*source)/vec2(.0187,.0299);
    float edge=length(pupil);
    float chord=ss(1.05,.28,length(pupil+source*2.73));
    float rim=bell(edge,.983,.137)*chord;
    c+=vec3(.005,.022,.028)*rim;
    c+=vec3(.019,.004,.001)*bell(edge,1.09,.08)*chord;
    c+=vec3(.003,.009,.014)*airyGhost(u,source,-.672,.071,.742,.57,.21);
    c+=vec3(.027,.011,.005)*airyGhost(u,source,-.89,.072,.81,.27,.54);
    c+=vec3(.0032,.017,.031)*airyGhost(u,source,-1.11,.006,.7,.32,.65);
    c+=vec3(.015,.009,.022)*airyGhost(u,source,-1.36,.146,.69,.31,.31);
    c+=vec3(.007,.017,.021)*airyGhost(u,source,-1.82,.097,.654,.17,.78);
    return c*flux*.88;
}
vec3 optical(vec2 p,vec3 rgb){
    return bloomOf(p,rgb)+squeeze(p)+solarStreak(p)+ghosts(p);
}
#endif
