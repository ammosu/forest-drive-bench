#include "botany.hpp"
namespace flora {
struct Pine{
    Scene& s;Rng& r;
    int lod;
    bool fir;
    float H,R,W,start,lean1,lean2;
    V sway,curv,offset;
    Surface bark,smallBark;
    V green;
    Pine(Scene& scene,Rng& rng,int type,int detail):
        s(scene),r(rng),lod(detail),fir(type!=0),
        H(fir?r(11.9f,20.4f):r(17.7f,28.f)),
        R(H*(fir?r(.0095f,.014f):r(.0102f,.0178f))),
        W(H*(fir?r(.124f,.183f):r(.134f,.214f))),
        start(fir?r(.047f,.19f):r(.254f,.5f)),lean1(r(1.f,3.25f)),lean2(r(2.8f,5.15f)),
        sway(r.disk()*(.044f*H)),curv(r.disk()*(R*1.8f)),offset(r.disk()*R),
        bark(Surface(BARK,(fir?V(.143f,.092f,.053f):V(.218f,.119f,.054f))*r(.67f,1.24f)).seed(r.bits())),
        smallBark(TWIG,bark.color*.66f,.82f),
        green((fir?V(.061f,.114f,.072f):V(.101f,.143f,.061f))*r(.72f,1.12f)){}
    V spine(float t)const{
        return Y*(H*t)+sway*t+curv*sinf(t*lean1)+offset*sinf(t*lean2*2.f)+
            X*(.013f*H*t*t*sinf(18.f*t+lean1))+Z*(.012f*H*t*t*cosf(13.f*t+lean2));
    }
    float radius(float t)const{
        return R*(powf(max(.00009f,1.f-t),.72f)*(1.f+.04f*sinf(32*t+lean1))+.485f*expf(-max(0.f,t*H)*2.65f));
    }
    void stem(){
        int n=lod?22:112,sides=lod?12:54;
        uint k=s.vcount();
        for(int j=0;j<=n;j++){
            float f=float(j)/n,t=j==0?-.92f/H:powf(float(j-1)/(n-1),1.43f);
            V p=spine(t),w=norm(spine(t+.005f)-spine(t-.005f)),u=norm(cross(w,Z)),v=cross(u,w);
            float rad=radius(t);
            float foot=expf(-max(0.f,t*H)*1.74f);
            for(int i=0;i<=sides;i++){
                float a=float(i)/sides*tau,ang=a+.14f*t+.054f*sinf(t*10+lean2);
                V d=u*cosf(ang)+v*sinf(ang);
                float flute=sinf(a*7.f+lean1+t*4.5f)*.115f+sinf(a*4+lean2)*.15f;
                float variation=.038f*sinf(a*5+lean1+t*1.87f)+.022f*sinf(a*12-t*5+lean2);
                float irregular=.024f*n2(i==sides?0:i,f*32.1f,43);
                float flake=lod?0.f:n2(i==sides?0:i,t*H*1.84f,bark.id);
                irregular+=.023f*flake;
                float amount=(1.f+variation+foot*flute+irregular);
                V normal=norm(d+w*(.016f+.37f*foot)+(v*cosf(ang)-u*sinf(ang))*(.079f*sinf(a*9.0f+t*7.1f)));
                Surface mat=bark.vary(.95f+.1f*variation+.78f*foot*flute+1.7f*irregular+.077f*flake);
                mat.ao=.97f-.51f*foot;
                s.vert(p+d*(rad*amount),normal,{a*R,t*H},mat);
            }
        }
        s.grid(k,sides,n);
        if(!lod)for(int i=0;i<10;i++){
            V d=dir((i+r.s()*.28f)*tau/10),p=spine(0);float b=R*r(.27f,.55f);
            V bend=r.disk()*R*1.1f;
            branch(s,{{p+Y*(R*1.67f)+d*(R*.66f),b},
                      {p+Y*(R*.52f)+d*(R*1.12f),b*1.08f},
                      {p+d*(R*1.9f)+bend*.25f,b*.74f},
                      {p+d*(R*2.8f)+bend*.63f-Y*(R*.24f),b*.46f},
                      {p+d*(R*4.15f)+bend-Y*(R*1.85f),b*.11f}},bark.vary(.68f),8);
        }
    }
    void dead(V p,V outer,float base,float reach,bool cut){
        float rise=r(-.63f,.49f);
        V v=cross(outer,Y);
        V a=p+outer*(base*.69f)+Y*base*.21f;
        V b=p+outer*(base*1.16f)+Y*(base*.45f);
        V c=b+(outer+Y*rise+v*r(-.2f,.2f))*reach*.35f;
        V d=c+(outer+Y*(rise-.17f)+v*r(-.22f,.22f))*reach*.65f;
        float rad=max(.006f,base*r(.071f,.171f));
        if(cut)rad*=1.22f;
        auto dry=bark.vary(r(.56f,.91f));
        // 風折的殘根有癒合的枝領。每根枯枝有自己的雜訊序列，避免改變整片林冠。
        Rng split(hash32(r.state^0x5e48936fu));
        V collar=mix(a,b,.64f);
        if(cut){
            V w=norm(d-a);
            V end=d+w*split(-.034f,.018f);
            branch(s,{{a,rad*1.92f},{collar,rad*1.47f},{b,rad*.94f},
                      {mix(b,end,.63f),rad*.792f},{end,rad*split(.41f,.71f)}},dry,lod?5:9,true);
            if(!lod&&rad>.021f){
                int n=split.count(2,7);
                Surface exposed(LOG,{.28f,.155f,.074f},.87f);
                for(int i=0;i<n;i++){
                    float theta=i*tau/n+split.s()*.28f;
                    V tip=end+(v*cosf(theta)+norm(cross(v,w))*sinf(theta))*(rad*.42f);
                    s.cylinder(tip-w*rad*.56f,tip+w*rad*split(.14f,.89f),rad*.23f,.0007f,exposed,4);
                }
            }
            return;
        }
        int n=lod?3:std::clamp(int(reach*5.f+3.f),5,12);
        vector<Shoot> knots={{a,rad*1.89f},{collar,rad*1.45f},{b,rad}};
        float bend=split(-.131f,.147f);
        float sag=split(-.103f,.072f);
        for(int i=1;i<=n;i++){
            float t=float(i)/n;
            V q=t<.35f?mix(b,c,t/.35f):mix(c,d,(t-.35f)/.65f);
            float k=sinf(pi*t)*reach;
            V displace=v*(bend+split.s()*.034f)+Y*(sag+split.s()*.031f);
            float thickness=rad*(1.f-.92f*t)*split(.9f,1.16f);
            knots.push_back({q+displace*k,max(.0011f,thickness)});
        }
        branch(s,knots,dry,lod?5:8);
        if(!cut&&reach>.42f){
            V axis=norm(d-b);
            int forks=r.count(2,5);
            for(int j=0;j<forks;j++){
                float t=r(.16f,.89f);
                int joint=int(t*n)+2;
                V q=mix(knots[joint].p,knots[joint+1].p,t*n-int(t*n));
                V u=norm(axis+v*r.s()*1.77f+Y*r(-1.1f,.94f));
                float l=reach*r(.08f,.4f);
                V m=q+(u+split.unit()*.26f)*(l*.57f),end=m+(u+r.unit()*.51f)*l*.43f;
                float width=min(rad*.453f,knots[joint].radius*.71f);
                branch(s,{{q,width},{m,width*.43f},{end,.001f}},smallBark,4);
                if(!lod&&r.chance(.63f))s.cylinder(m,m+r.unit()*(l*.25f),.004f,.0007f,smallBark,3);
                if(!lod&&l>.15f){
                    int stubs=split.count(2,4);
                    for(int k=0;k<stubs;k++){
                        V root=split.chance(.39f)?mix(q,m,split()):mix(m,end,split());
                        V hook=norm(u*.46f+split.unit()+Y*.27f);
                        float size=l*split(.12f,.56f);
                        V mid=root+hook*size*.61f;
                        branch(s,{{root,width*.34f},{mid,.0023f},
                                  {mid+(hook+split.unit()*.54f)*size*.39f,.00062f}},smallBark,3);
                    }
                }
            }
        }
    }
    // 一束針葉。以尖細、方向略散開的三角形組成帶透光的輪廓
    void tuft(V a,V b,float size,Surface mat,float countScale){
        V w=norm(b-a),u=perp(w),v=cross(w,u);
        int count=lod?max(5,int(9*countScale)):max(12,int((fir?21:29)*countScale));
        float len0=size*(lod?1.46f:1.f),wid=size*(lod?.264f:.117f);
        if(!lod)s.cylinder(a,b,.0065f,.0029f,smallBark,3);
        float startAngle=r()*tau;
        for(int i=0;i<count;i++){
            float theta=i*2.39996f+startAngle+r(-.39f,.39f);
            V side=u*cosf(theta)+v*sinf(theta);
            float f=r(),taper=.86f+.17f*sinf(f*pi);
            V p=mix(a,b,f);
            V axis=norm(w*r(.22f,1.73f)+side*(1.41f-.97f*f)+Y*(fir?.047f:.39f));
            V across=norm(cross(axis,side)+r.unit()*.32f);
            V n=norm(side+axis*.51f+r.unit()*.25f);
            needle(s,p,axis*(len0*r(.66f,1.46f)*taper),across*(wid*r(.64f,1.26f)),n,mat.vary(r(.76f,1.18f)),.66f);
        }
    }
    void spray(V a,V b,V tip,float vigor,float ratio,Surface mat){
        float l=len(tip-a);
        V w=norm(tip-a),u=norm(cross(w,Y));
        if(len2(u)<.1f)u=X;
        float bases=min(.019f,.009f+.009f*l);
        if(lod)s.cylinder(a,tip,bases,.003f,smallBark,3);
        else branch(s,{{a,bases},{b,bases*.6f},{tip,.002f}},smallBark,4);
        float size=std::clamp(sqrtf(vigor)*r(.095f,.159f),.061f,.19f);
        if(fir)size*=.88f;
        float den=lod?2.25f:5.7f;
        int k=max(2,int((.72f+.59f*min(1.6f,l))*den));
        for(int i=0;i<k;i++){
            float f=(float(i)+r(.35f,1.0f))/k;
            V p=f<.54f?mix(a,b,f/.54f):mix(b,tip,(f-.54f)/.46f);
            float spread=(i&1?1.f:-1.f)*r(.33f,1.2f);
            V v=norm(w*r(.35f,1.27f)+u*spread+Y*r(fir?-1.47f:-.24f,fir?.29f:1.36f));
            float length=min(l*.72f,r(.17f,.47f)*sqrtf(vigor));
            V end=p+v*(length*mix(1.f,.68f,f));
            Surface mm=mat.vary(r(.86f,1.15f));
            mm.ao=std::clamp(mat.ao+.08f*f,.05f,1.f);
            if(r.chance(.043f*(1-ratio)))mm=Surface(NEEDLE,{.238f,.108f,.032f},.64f);
            tuft(p,end,size,mm,.85f+.29f*f);
        }
        tuft(mix(b,tip,.17f),tip+norm(tip-b)*.08f,size*1.08f,mat.vary(1.14f),1.05f);
    }
    void bough(float t,float angle,float l,float rel){
        V p=spine(t);float base=radius(t);
        V d=dir(angle),u=cross(Y,d);float br=min(base*.47f,l*(fir?.0195f:.0235f));
        float slope=r(-.19f,.19f)+(fir?-.146f:-.061f)+rel*(fir?.44f:.75f);
        float up=r(.052f,.389f)*(fir?.57f:1.f),kink=r(-.19f,.19f);
        float start=base*.51f;
        auto arc=[&](float f){
            return p+d*(start+l*f)+Y*(l*(slope*f+up*f*f*f+.036f*sinf(7*f+angle)*f)+min(br*2,.095f)*sinf(f*pi))+
                u*(l*(kink*f*f+.034f*f*sinf(8.2f*f+angle)));
        };
        int count=lod?4:8;
        vector<Shoot> nodes;
        for(int i=0;i<=count;i++){
            float f=float(i)/count;
            nodes.push_back({arc(f),max(.0013f,br*(1.f-.926f*powf(f,.71f))*(i==0?1.41f:1.f))});
        }
        branch(s,nodes,bark.vary(.71f),lod?4:6);
        float empty=fir?r(.04f,.16f):r(.08f,.46f);
        int sprayCount=std::clamp(int(l*(lod?3.25f:5.18f)+r(2.f,4.8f)),4,24);
        V greenMix=green*r(.7f,1.26f);
        if(r.chance(.034f))greenMix=greenMix*V(1.65f,1.04f,.72f);
        float strength=std::clamp(l*.45f+.51f,.52f,1.62f);
        for(int j=0;j<sprayCount;j++){
            if(r.chance(fir?.052f:.147f))continue;
            float f=mix(empty,1.f,(j+r(.06f,.99f))/sprayCount);
            V a=arc(f);
            float side=(j&1?1.f:-1.f);
            float tilt=r(fir?-.71f:-.09f,fir?.18f:.89f)+rel*.31f;
            V newDir=norm(u*(side*r(.41f,.96f))+d*r(.19f,1.05f)+Y*tilt);
            float length=l*(1.11f-.69f*f)*r(.21f,.48f);
            length=std::clamp(length,.126f,1.33f);
            V b=a+newDir*(length*.54f);
            V tip=b+(newDir+Y*r(-.11f,.34f)+u*r(-.29f,.27f))*length*.46f;
            float ao=.4f+.31f*f+.17f*rel;
            auto mat=Surface(NEEDLE,greenMix*r(.87f,1.16f),ao);
            spray(a,b,tip,strength,rel,mat);
        }
        V end=arc(1.f);
        spray(arc(.86f),end,end+d*r(.13f,.25f)+Y*r(.06f,.27f),strength,rel,Surface(NEEDLE,greenMix*1.21f,.85f));
    }
    Species grow(){
        s.begin(fir?"fir":"pine");
        stem();
        int deadBranches=lod?7:r.count(12,28);
        for(int j=0;j<deadBranches;j++){
            float t=r(.034f,start+.087f),rad=radius(t);
            bool cut=r.chance(.67f)||t<.14f;
            float length=cut?r(.008f,.098f):r(.244f,1.74f);
            dead(spine(t),dir(j*2.39996f+r.s()*.39f),rad,length,cut);
        }
        float bias=r()*tau;
        float whorlAngle=r()*tau;
        int tiers=max(12,int(H*(1.f-start)*(fir?1.32f:1.11f)));
        for(int j=0;j<tiers;j++){
            float rel=(j+r(.05f,.89f))/tiers;
            float t=mix(start,.993f,rel);
            float width=powf(max(.0f,1-rel),fir?.78f:.53f);
            if(!fir)width*=mix(.72f,1.1f,smooth(.0f,.24f,rel))+.14f*sinf(rel*5.5f);
            int branchCount=r.count(fir?5:4,fir?8:7);
            whorlAngle+=r(1.4f,3.8f);
            float ring=r(.79f,1.25f);
            for(int i=0;i<branchCount;i++){
                float theta=whorlAngle+tau*(i+r(-.31f,.31f))/branchCount;
                float biasFactor=.90f+.16f*cosf(theta-bias)+.11f*cosf(3*theta+lean1);
                float l=(W*width+.15f)*r(.66f,1.2f)*ring*biasFactor;
                float h=t+r(-.33f,.33f)/H;
                if(r.chance(fir?.047f:.117f)&&rel<.81f){
                    if(!lod)dead(spine(h),dir(theta),radius(h),l*r(.23f,.8f),false);
                    continue;
                }
                bough(h,theta,l,rel);
            }
        }
        for(int k=0;k<13;k++){
            V a=spine(1-k*.0018f);
            V b=a+dir(k*2.39996f)*(.025f*k)+Y*r(.08f,.26f);
            tuft(a,b,.112f,Surface(NEEDLE,green*1.3f,.93f),1.f);
        }
        int id=s.end();
        return {id,R,H,W,fir?1:0};
    }
};
Species conifer(Scene& s,Rng& r,int family,int lod){return Pine(s,r,family,lod).grow();}
}
