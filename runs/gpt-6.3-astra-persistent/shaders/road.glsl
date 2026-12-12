#ifndef ROAD_GLSL
#define ROAD_GLSL
struct Paving{
    vec3 color;
    vec3 normal;
    float rough;
    float glossy;
    float chalk;
};
// 每段修補縫有自己的方向、支線和長度。瀝青補縫劑的光澤與舊路面不同。
vec3 repairs(vec2 q,float grit,float small){
    float lane=sign(q.x);
    vec2 p=vec2(abs(q.x),q.y+37.31*lane);
    float band=19.75;
    int k=int(floor(p.y/band));
    vec3 seed=hash3(h2(ivec2(k,173)));
    vec3 var=hash3(h2(ivec2(k,91)));
    vec2 base=vec2(.5+seed.x*2.9,(float(k)+.5+.34*(seed.y-.5))*band);
    vec2 local=p-base;
    float longWay=1.+seed.z*5.36;
    float extent=ss(longWay,longWay-.69-.49*var.y,abs(local.y));
    float wander=fbm(q.yx*vec2(.242,.04)+7.9,6,.52)*.28;
    float flaw=fbm(q*vec2(3.74,5.42)+2.3,5,.56);
    float x=local.x+.133*local.y*(2.*var.x-1.)+wander+.052*flaw+.016*grit+.007*small;
    float branch=x-.44*(local.y+.76)+.18*flaw;
    float fork=ss(1.1,.54,abs(local.y-.24))*.84;
    float a=ss(.033,.013,abs(x));
    a=max(a,fork*ss(.027,.009,abs(branch)))*extent;
    float y=local.y+1.47*var.x+.139*local.x+.231*fbm(p*vec2(1.37,.14)+9.89,7,.49)+.043*flaw;
    float cut=ss(.046,.021,abs(y))*ss(1.46,.83,abs(local.x))*ss(.38,.75,var.z);
    a=max(a,cut)*ss(.14,.39,p.x)*ss(3.8,3.31,p.x);
    // 局部刨鋪和邊緣冷補
    vec2 offset=vec2(.018*flaw+.012*small,.013*grit+.027*flaw);
    vec2 box=abs(local+offset)-vec2(.35+.46*var.z,1.13+1.69*var.x);
    float slab=ss(.03,-.03,max(box.x,box.y))*ss(.67,.89,var.y)*ss(.12,.28,p.x);
    float line=ss(.031,.006,abs(max(box.x,box.y)))*ss(.67,.87,var.y);
    return vec3(a,slab,line);
}
Paving asphalt(Hit h,vec3 d){
    vec2 q=h.uv;
    float u=abs(q.x);
    vec2 macro=vn(q*vec2(.47,.21)).xz-.5;
    vec3 medium=vn(q*vec2(2.8,1.13)).rgb-.5;
    vec4 fines=vn(q*vec2(84.,93.)+medium.xy*.79)-.5;
    vec4 dust=ntex(q*vec2(247.,281.))-.5;
    vec2 warp=vn(q*.317).xy-.5;
    float ripples=fbm(q*vec2(1.31,.145)+warp*.17,5,.49);
    float grain=.58*fines.x+.297*dust.x+.26*dust.y+.21*medium.x;
    vec3 fix=repairs(q,medium.z,fines.y);
    float tar=fix.x;
    float aggregateTone=fbm(q*vec2(34.41,17.34)+.61*warp,3,.51);
    float pebble=ss(.22,.45,fines.y+.36*dust.x+.13*aggregateTone);
    float pit=ss(.274,.499,fines.x+.43*dust.z-.112*aggregateTone);
    float aggregate=ss(.17,.43,fines.y+.51*fines.w+grain*.23);
    float patches=fbm(q*.637+warp,4,.53);
    float large=fbm(q*vec2(.34,.067),4,.47);
    float wheel=abs(u-1.694+.072*large+.056*macro.x);
    float wheelband=wheel-.761+.048*ripples;
    float tire=ss(.424,.087,abs(wheelband));
    float center=ss(.661,.111,wheel);
    float rubber=ss(.14,.06,abs(wheelband+.017*medium.y));
    float sand=ss(.71,.16,u)+.71*ss(2.91,3.73,u);
    float furrow=fbm(q*vec2(17.,.435)+.31*warp,4,.5);
    float flow=fbm(q*vec2(4.43,.163)+vec2(.132*ripples,.5),5,.49);
    float wear=sat(tire*(.62+.24*furrow+.211*flow)+.39*rubber+.083*grain);
    float rut=ss(.97,.17,wheel)*(.37+.46*ripples);
    float dustBand=ss(3.27,3.83,u+.13*macro.y+.08*medium.y);
    float topcoat=.76+.139*large+.117*ripples+.119*patches+.62*grain+.222*aggregate+.109*furrow;
    topcoat+=.069*flow+.13*aggregateTone+.37*pebble-.31*pit;
    topcoat+=.147*sand+.068*center-.046*wear;
    vec3 color=mix(vec3(.074,.081,.091),vec3(.115,.11,.104),sat(.36+large*.25+macro.x*.15));
    color*=max(.14,topcoat*(1.-.14*tire+.086*rut));
    color=mix(color,vec3(.051,.054,.061)*(.943+.39*grain+.229*pebble+.083*large),fix.y);
    color*=1.-.51*fix.z;
    vec2 warped=q+warp*.18+medium.xy*.074+(vn(q*9.).xy-.5)*.041+.019*fines.yz;
    float weak=ss(-.07,.53,patches+macro.y+.19*furrow);
    float splits=cellCrack(warped*vec2(.82,.55));
    float hair=ss(.015,.002,splits)*weak;
    float web=0.;
    if(h.t<100.){
        float sub=cellCrack(warped*vec2(2.91,2.33)+.036*medium.xy);
        web=ss(.025,.003,sub)*ss(.28,.66,weak*.74+large*.49-.39+.38*tire)*ss(89.,34.,h.t);
    }
    float seal=abs(q.x-.031*patches-.021*furrow-.014*medium.x-.009*fines.x);
    float seam=ss(.016,.006,seal);
    float repair=ss(.067,.042,splits)*ss(.32,.98,-large+.36*macro.y);
    float crack=max(max(hair,web*.76),seam);
    color*=1.-.66*crack;
    color=mix(color,vec3(.027,.027,.029)*(.88+.39*grain),repair);
    color=mix(color,vec3(.021,.023,.025)*(1.+.173*aggregateTone+.153*grain),.898*tar);
    // 顏料剝落、冷補材料及反光玻璃珠
    float scrape=fbm(q*vec2(6.1,13.8),4,.51);
    float shift=.0064*patches+.004*medium.x+.003*fines.x+.0049*scrape;
    float yellow=ss(.059,.053,abs(abs(q.x+shift)-.124)+.008*dust.z);
    float white=ss(.068,.063,abs(u-roadLane+shift)+.012*dust.z);
    float loss=fbm(q*vec2(14.44,4.6)+.66*warp,5,.55);
    float weather=ss(-.624,-.189,.47*scrape+.55*grain+.59*fines.z+.24*large+.34*patches+.216*loss);
    float tracks=ss(.28,.76,abs(furrow)*.518+loss*.231+.26*medium.z+.296*patches);
    float pigment=(.68+.29*weather)*(1.-.37*hair-.91*web)*(.902+.35*grain)*(1.-.38*tracks);
    float paint=max(white,yellow)*sat(pigment)*mix(.15,1.,weather);
    color=mix(color,mix(vec3(.626,.384,.038),vec3(.567,.571,.568),white),paint);
    color=mix(color,vec3(.217,.17,.121)*(.72+.74*grain+.33*fines.z),.64*dustBand*(1.-paint));
    // 微濕的輪跡、薄水膜與乾燥顆粒分別改變鏡面反射
    float filmMask=ss(-.29,.61,-.572+large*.797+.43*patches+.52*macro.y+.55*wear-.377*grain+.136*furrow+.151*flow);
    float damp=sat(.154+.461*filmMask+.207*wear+.057*furrow+.146*warp.y+.26*repair-.34*dustBand+.11*fix.y);
    damp=mix(damp,.724,.817*tar);
    damp*=1.-.61*paint;
    color*=1.-.46*damp;
    float pool=ss(.916,.998,filmMask)*ss(.27,.77,.386+macro.y+.41*patches-.51*grain);
    float rough=mix(.546,.301,damp)+.067*fines.z+.029*patches+.04*aggregateTone+.022*pebble;
    rough=mix(rough,.176,pool);
    vec2 bump=(fines.xy*.127+dust.zw*.071+(vn(q*23.).yz-.5)*.079+medium.yz*.023+warp*.012)*(1.-.86*pool);
    bump.x+=.008*furrow*(.48+tire);
    vec3 n=normalize(h.n+vec3(bump.x,0,bump.y));
    if(dot(n,-d)<.012)n=normalize(n-d*(.012+dot(n,d)));
    float gloss=.219+.492*damp+.136*pool;
    return Paving(color,n,max(.01,rough*rough),gloss,paint);
}
#endif
