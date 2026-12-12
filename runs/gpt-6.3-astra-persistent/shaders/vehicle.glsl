#ifndef VEHICLE_GLSL
#define VEHICLE_GLSL
#include "mist.glsl"
layout(binding=24)uniform sampler2D dustTex;
layout(binding=26)uniform sampler2D paneLight;
// 車艙局部座標的光線穿出窗戶後才轉到世界座標
float carSun(Camera cam,vec3 pos,vec3 sun){
    if(blocker(cabin,CABIN_MASK,pos,transpose(cam.car)*sun,.00017,4.5))return 0.;
    return sunlight(cam.p+cam.car*pos,sun,2000.);
}
vec3 interiorShade(Camera cam,Hit h,vec3 d,vec3 sun,uint key){
    vec3 p=h.p+h.ng*.00019;
    vec3 nl=transpose(cam.car)*sun;
    vec3 n=h.n,v=-d;
    vec3 albedo=h.color;
    if(h.mat==LIGHT)return albedo*.531;
    vec3 color=vec3(0.);
    float rough=.26,f0=.032;
    float energy=.73;
    if(h.mat==LEATHER||h.mat==WHEEL||h.mat==VINYL){
        vec3 g=vn(h.local*526.).xyz-.5;
        vec3 grain=g*.62+(vn(h.local*1081.).rgb-.5)*.43;
        n=normalize(n+grain*.156);
        albedo*=.97+grain.y*.38+.081*n3(h.local*98.);
        rough=.33+grain.x*.12;
        if(h.mat==WHEEL){
            float u=min(h.uv.x,1.-h.uv.x);
            float split=ss(.00855,.0081,u);
            albedo=mix(albedo,vec3(.258,.148,.054)*(.85+grain.x*.4),split);
            albedo*=1.-.56*ss(.0016,.0006,abs(u-.0092));
            rough=.255+grain.y*.064;energy=.79;
        }
        if(h.mat==VINYL){energy=.54;rough=.41;}
    }else if(h.mat==ALLOY||h.mat==CHROME){
        rough=h.mat==CHROME?.041:.195;
        f0=h.mat==CHROME?.63:.29;albedo*=.097;energy=.88;
        n=normalize(n+.038*(vn(h.p*672.).xyz-.5));
    }else if(h.mat==RIM){
        rough=.055;f0=.047;energy=1.;
    }else if(h.mat==LINER){
        float weave=n3(h.local*968.)*.61+n3(h.local*277.)*.37;
        albedo*=1.+.41*weave;
        rough=.61;f0=.019;energy=.29;
    }else if(h.mat==VENT){
        float hole=length(fract(h.p.xz*542.)-.5);
        albedo*=.16+.77*ss(.31,.44,hole);
        rough=.42;energy=.28;
    }else if(h.mat==DIAL){
        energy=.48;rough=.085;
    }else if(h.mat==THREAD){
        rough=.6;energy=.19;
    }
    vec3 omega=cosineHemisphere(n,seq(key,2));
    bool sky=!blocker(cabin,CABIN_MASK,p,omega,.00018,4.);
    float nv=max(.001,dot(n,v));
    float diffuse=sat(dot(n,nl));
    float vis=carSun(cam,p,sun);
    float up=sat(n.y*.72+.52);
    vec3 ambient=vec3(.096,.083,.074)+skylightE*(sky?.61:.059)*(.59+.41*omega.y);
    // 車內對側窗戶的反照，以及絨布、皮革掠射時的寬反射。
    float side=sat(.5+.5*n.x);
    float graze=pow(sat(1.-nv),2.38);
    vec3 cabinFill=vec3(.281,.273,.264)*(.14+.56*up+.12*side);
    ambient+=cabinFill;
    if(h.mat==LINER){
        color+=vec3(.018,.018,.019)*(.32+.79*graze)*(.47+.65*up+.27*side);
    }
    if(h.mat==WHEEL||h.mat==LEATHER||h.mat==VINYL){
        color+=vec3(.017,.022,.026)*(.12+.71*graze)*(.35+.88*up);
        ambient+=vec3(.138,.153,.166)*(.39+.61*up);
    }
    if(h.mat==THREAD)ambient+=vec3(.177,.143,.116);
    color+=albedo*(ambient+sunlightE*vis*diffuse*.8);
    color+=min(3.7,specularSun(n,v,nl,rough,f0))*sunlightE*vis*energy;
    vec3 m=visibleGGX(n,v,rough,seq(key,5));
    vec3 rd=reflect(d,m);
    if(dot(rd,h.ng)>0.){
        float weight=schlick(f0,dot(m,v))*reflectAttenuation(nv,dot(rd,n),rough)*energy;
        if(blocker(cabin,CABIN_MASK,p,rd,.0002,4.))color+=vec3(.029,.027,.025)*weight*(.67+.84*up);
        else color+=min(vec3(2.5),secondary(cam.p+cam.car*p,cam.car*rd,sun))*weight*.68;
    }
    return color;
}
vec3 dashReflection(Camera cam,Hit g,vec3 d,vec3 sun){
    vec3 ray=reflect(d,g.n);
    Hit h;
    if(intersect(cabin,CABIN_MASK,g.p,ray,.001,2.61,h)){
        if(h.mat==LIGHT)return h.color*.46;
        vec3 q=h.p+h.ng*.00024;
        vec3 l=transpose(cam.car)*sun;
        float vis=carSun(cam,q,sun);
        float ambient=.16+.44*sat(h.n.y);
        float metal=h.mat==ALLOY||h.mat==CHROME?1.:0.;
        float spec=min(1.61,specularSun(h.n,-ray,l,mix(.41,.16,metal),mix(.026,.37,metal)));
        return h.color*(skylightE*ambient+sunlightE*vis*sat(dot(l,h.n)))+
                sunlightE*spec*vis*.54+vec3(.018)*metal;
    }
    return vec3(.008,.009,.012);
}
float frit(Hit g){
    float side=min(g.uv.x,1.-g.uv.x);
    vec2 edge=vec2(side*1.55,min(g.uv.y,1.-g.uv.y)*.81);
    float dist=min(edge.x,edge.y);
    if(g.mat!=GLASS)return ss(.002,.004,dist);
    float area=ss(.002,.019,dist);
    float solid=ss(.014,.016,dist);
    vec2 xy=g.uv*vec2(477.,217.);
    xy.x+=mod(floor(xy.y),2.)*.5;
    float dots=length(fract(xy)-.5);
    float k=ss(.033,.014,dist)*.43;
    return solid*ss(k-.054,k+.033,dots)*area;
}
vec3 dustScatter(Camera cam,Hit g,vec3 d,vec3 rgb){
    vec4 spot=textureLod(dustTex,g.uv,0.);
    float light=textureLod(paneLight,g.uv,0.).x;
    vec3 look=cam.car*d;
    float a=length(look-sunDir);
    float tight=1./(1.+sq(a/.143));
    float broad=1./(1.+sq(a/.391));
    float forward=.184*broad+.816*tight;
    float wide=ss(.94,.21,a);
    vec3 scatter=vec3(1.,.659,.337);
    float film=spot.y*(.0044+.114*tight+.011*broad);
    float fine=spot.w*wide*(.0021+.085*tight+.018*broad);
    float glint=(spot.z*1.26+spot.x*.367)*forward;
    vec3 cover=skylightE*(spot.x*.022+spot.y*.0018);
    vec3 dust=cover+scatter*(film+fine+glint)*light;
    // 夾層玻璃的微弱二次像，沿法線的投影方向偏移。
    vec3 n=cam.car*g.n;
    vec3 shifted=normalize(look-.0053*(n-look*dot(look,n)));
    vec3 weak=solar(shifted)*vec3(.0019,.0023,.0018)*light;
    if(debugMode==10)return 4.*dust;
    return rgb*(1.-spot.x*.087-spot.w*.009-spot.z*.038)+dust+weak;
}
vec3 throughScreen(Camera cam,Hit g,vec3 d,vec3 sun,vec3 col,uint key){
    float co=sat(dot(-d,g.n));
    // 兩片玻璃和中間膠膜的折射率接近。保留兩個空氣界面的 s、p 分量，
    // 按反射能量選擇內外表面，讓夾層厚度與曲率決定二次像的位置。
    const float eta=1.515;
    float ct=sqrt(1.-(1.-co*co)/(eta*eta));
    float rs=sq((co-eta*ct)/(co+eta*ct));
    float rp=sq((eta*co-ct)/(eta*co+ct));
    float inner=.5*(rs+rp);
    float layer=g.mat==GLASS?.00474:.0038;
    float outer=.5*(rs*(1.-rs)/(1.+rs)+rp*(1.-rp)/(1.+rp))*.942;
    float factor=inner+outer;
    float second=float(ordinate(key,15)*factor<outer);
    vec3 drift=(d+g.n*co)*(2.*layer/(ct*eta));
    Hit face=g;
    face.p+=second*drift;
    vec3 curvature=vec3(.312*drift.x,.083*drift.y+.00024,0.);
    face.n=normalize(g.n-second*float(g.mat==GLASS)*curvature);
    vec3 reflected=dashReflection(cam,face,d,sun);
    vec3 trans=vec3(.971,.994,.983)*(1.-factor);
    vec3 rgb=col*trans+reflected*factor;
    if(debugMode==9)return reflected;
    if(g.mat==GLASS){
        float upper=ss(.851,1.,g.uv.y);
        rgb*=mix(vec3(1.),vec3(.67,.74,.8),upper);
        if(debugMode!=11)rgb=dustScatter(cam,g,d,rgb);
    }
    return mix(reflected*.069+vec3(.0019),rgb,frit(g));
}
vec3 carView(Camera cam,vec3 p,vec3 d,vec3 sun,uint key,out float dist,out float exterior){
    vec3 cameraRay=d,eye=p;
    Hit first,glass;
    bool car=debugMode!=6&&intersect(cabin,CABIN_MASK,p,d,.004,4.,first);
    float glazingLimit=car?first.t:4.;
    if(debugMode==8){
        dist=.1;exterior=0.;
        bool glazed=intersect(cabin,GLASS_MASK,p,d,.004,glazingLimit,glass);
        if(!car)return glazed?vec3(.15,.28,.41):vec3(.016);
        return first.mat==LIGHT?vec3(4.):hash3(first.mat*12151u)*(.43+.52*abs(first.n.y));
    }
    vec3 filterC=vec3(1),emission=vec3(0);
    exterior=car?0.:1.;
    if(car&&first.mat==MIRROR){
        vec3 n=first.n;
        bool wing=first.var==1u;
        if(wing){
            vec3 rel=first.p-vec3(-.978,1.024,.678);
            n=normalize(n+rel*.55);
        }
        float edge=max(abs(first.uv.x-.5),abs(first.uv.y-.5));
        float vignette=ss(.397,.503,edge);
        d=reflect(d,n);
        p=first.p+n*.00023;
        filterC=first.color*(.863-.096*vignette);
        emission=vec3(.0019,.0026,.0034)*(.82+.38*vignette);
        car=intersect(cabin,CABIN_MASK,p,d,.00024,4.5,first);
        Hit rear;
        if(!car&&!wing&&intersect(cabin,GLASS_MASK,p,d,.001,4.5,rear)&&rear.mat==REARGLASS){
            float w=abs(fract(rear.uv.y*14.+.05)-.5);
            float line=ss(.026,.006,w);
            float top=ss(.873,.987,rear.uv.y);
            filterC*=vec3(.867,.933,.947)*(1.-.42*line-.39*top);
            emission+=vec3(.0028,.0029,.0037)+line*vec3(.003,.0018,.0012);
        }
    }
    if(car&&first.mat==BONNET){
        vec3 n=first.n;
        float f=schlick(.052,dot(n,-d));
        float lit=carSun(cam,first.p+n*.00021,sun);
        vec3 local=transpose(cam.car)*sun;
        float spec=specularSun(n,-d,local,.014,.051);
        vec3 base=first.color*(skylightE+sunlightE*lit*sat(dot(n,local)))+sunlightE*lit*min(13.,spec)*.22;
        emission+=base*filterC;
        filterC*=f*.89;
        vec3 m=visibleGGX(n,-d,.008,seq(key,2));
        d=reflect(d,m);p=first.p+n*.00023;
        car=intersect(cabin,CABIN_MASK,p,d,.00037,4.,first);
    }
    vec3 c;
    if(car){c=interiorShade(cam,first,d,sun,key);dist=first.t;}
    else c=worldRadiance(cam.p+cam.car*p,normalize(cam.car*d),sun,key,dist);
    if(exterior>.5)c=hazeView(c,(vec2(pixel())+.5)/dims,dist);
    c=emission+filterC*c;
    if(debugMode!=6&&intersect(cabin,GLASS_MASK,eye,cameraRay,.004,glazingLimit,glass))
        c=throughScreen(cam,glass,cameraRay,sun,c,key);
    return c;
}
#endif
