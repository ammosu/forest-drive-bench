#include "botany.hpp"
namespace flora {
// 迎風的大樹保留側枝、岔幹與折斷的舊枝，樹冠由數十個各自向光彎曲的枝群形成。
struct ShorePine{
    Scene& s;
    Rng r;
    int variant;
    float H,R,start,fracture;
    V wind,crook,bend,green;
    Surface trunk{BARK},wood{BARK},twig{TWIG};
    ShorePine(Scene& scene,float height,int form):s(scene),r(3201+1954*form),variant(form),H(height){
        R=.0192f*H*r(.81f,1.08f);
        start=std::clamp(r(.23f,.405f),4.7f/H,.46f);
        if(form==1)start=.282f;
        if(form==4)start=.367f;
        fracture=r(.29f,.51f);
        wind=norm(V(r(-1.f,-.31f),0,r(-.45f,.73f)))*(H*r(.052f,.137f));
        crook=dir(r()*tau)*r(.37f,1.11f);
        bend=dir(r()*tau)*r(.26f,.884f);
        trunk=Surface(BARK,V(.209f,.129f,.083f)*r(.83f,1.17f),.95f).seed(r.bits());
        wood=trunk.vary(.687f);
        twig=Surface(TWIG,V(.143f,.075f,.041f),.76f);
        green=mix(V(.054f,.093f,.06f),V(.106f,.142f,.061f),r());
    }
    V spine(float t)const{
        float h=max(0.f,t);
        V drift=wind*(1.31f*h-.56f*h*h);
        drift+=crook*(sinf(h*6.42f)*min(.75f,h*3.1f));
        drift+=bend*(smooth(fracture-.052f,fracture+.21f,h)+.15f*sinf(h*19.4f));
        drift+=V(.16f*sinf(37*h),0,.13f*sinf(47*h))*min(.63f,h*.97f);
        return Y*(H*t)+drift;
    }
    float radius(float t)const{
        return R*powf(max(.0013f,1.f-t),.743f)*(1+.037f*sinf(38*t)+.52f*expf(-max(t,0.f)*H*1.73f));
    }
    void bole(){
        constexpr int rows=139,cols=41;
        uint id=s.vcount();
        for(int j=-1;j<=rows;j++){
            float t=j==-1?-.98f/H:powf(float(j)/rows,1.34f);
            V p=spine(t);
            V n=norm(spine(t+.003f)-spine(t-.003f));
            V u=norm(cross(n,Z)),v=cross(n,u);
            float root=expf(-max(t,0.f)*H*1.32f);
            float bulb=bell(t,fracture,.036f)*.41f;
            float size=radius(t);
            for(int i=0;i<=cols;i++){
                float f=float(i)/cols;
                float a=tau*f,b=a+.16f*sinf(t*8.f)+.084f*t;
                V d=u*cosf(b)+v*sinf(b);
                float sampleU=i==cols?0.f:f;
                float noise=fbm(sampleU*13.f,t*11.48f,4,531+variant,.52f);
                float k=1+.06f*cosf(a*5-2*t)+.024f*sinf(a*9+.47f)+.049f*noise;
                k+=root*(.18f*sinf(a*5)+.146f*cosf(a*9+1.23f));
                k+=bulb*(.44f+.32f*cosf(a*3+variant));
                V normal=norm(d+n*(.023f+.34f*root)+(v*cosf(b)-u*sinf(b))*(.125f*noise));
                Surface mat=trunk.vary(.92f+.15f*noise+.14f*k);
                mat.ao=.934f-.48f*root;
                s.vert(p+d*(size*k),normal,{a*R,t*H},mat);
            }
        }
        s.grid(id,cols,rows+1);
        for(int i=0;i<12;i++){
            float theta=(i+r.s()*.213f)*tau/12;
            V d=dir(theta),side=cross(Y,d);
            V p=spine(.014f),tilt=side*r.s()*.24f;
            float rad=R*r(.22f,.46f);
            V mid=R*(d*1.67f+tilt);
            branch(s,{{p+d*R*.56f+Y*.33f,rad},
                      {d*1.23f*R+Y*.27f,rad*1.18f},
                      {mid+Y*.079f,rad*.74f},
                      {d*2.4f*R+tilt+Y*r(-.22f,.073f),rad*.49f},
                      {d*3.24f*R+tilt*.84f-Y*.5f,.036f},
                      {d*4.1f*R+tilt*.31f-Y*1.41f,.009f}},trunk.vary(.82f),10);
        }
    }
    void dry(V p,V axis,float rad,float size,int depth){
        int seg=depth==2?7:depth==1?4:3;
        V d=axis;
        vector<Shoot> nodes;
        for(int j=0;j<=seg;j++){
            float t=float(j)/seg;
            float thickness=rad*mix(1.f,.11f,powf(t,.77f));
            if(j==seg)thickness=max(thickness,.00078f);
            nodes.push_back({p,thickness});
            d=norm(d+Y*(t-.25f)*.17f+r.unit()*.253f);
            p+=d*size/seg;
        }
        branch(s,nodes,depth?wood:twig,depth?7:4,true);
        if(!depth||size<.172f)return;
        int count=r.count(2,5);
        for(int i=0;i<count;i++){
            auto b=nodes[r.count(1,seg-1)];
            V side=norm(axis*.412f+r.unit()+Y*.076f);
            dry(b.p,side,b.radius*.49f,size*r(.153f,.448f),depth-1);
        }
    }
    // 針葉集中在當年生枝條末端，近分岔處可看見裸露的木質部分。
    void fascicle(V p,V end,float extent,V color,float shade){
        V d=norm(end-p),u=perp(d),v=cross(d,u);
        s.cylinder(p,end,.0057f,.0016f,twig,3);
        float phase=r()*tau;
        int n=r.count(21,39);
        auto m=Surface(NEEDLE,color,shade);
        for(int i=0;i<n;i++){
            float t=r(.04f,1.f),a=i*2.399963f+phase+r(-.43f,.43f);
            V side=u*cosf(a)+v*sinf(a);
            V w=norm(d*(.24f+1.1f*t+r(.1f,.56f))+side*(1.143f-.53f*t)+Y*r(-.09f,.61f));
            V crossSection=norm(cross(d,side)+r.unit()*.38f);
            V nn=norm(side*.76f+w*.53f+r.unit()*.27f);
            float length=extent*r(.078f,.204f);
            float blade=extent*r(.007f,.015f);
            needle(s,mix(p,end,t),w*length,crossSection*blade,nn,m.vary(r(.73f,1.24f)),.62f);
        }
    }
    void cluster(V p,V d,float size,float ao,V color){
        V u=norm(cross(Y,d)),v=cross(d,u);
        int count=r.count(5,9);
        V center=p+d*(.15f*size),head=p+(d*.35f+Y*.078f)*size;
        branch(s,{{p,.011f},{center,.008f},{head,.004f}},twig,4);
        for(int i=0;i<count;i++){
            float t=float(i)/count;
            V axis=norm(d*(.49f+t)+Y*r(-.26f,.931f)+u*(i%2?-1:1)*r(.3f,1.34f)+v*r.s()*.29f);
            V base=mix(center,head,t);
            V tip=base+axis*(size*r(.145f,.384f));
            V tint=color*r(.73f,1.22f);
            if(r.chance(.091f))tint=tint*V(1.84f,1.36f,.67f);
            fascicle(base,tip,size,tint,ao+.079f*t);
        }
        fascicle(head,head+norm(d+Y*.39f)*size*.31f,size,color*1.19f,min(.99f,ao+.15f));
    }
    void spray(V a,V axis,float length,float rad,float vigor,V tint){
        V side=norm(cross(axis,Y));
        V kink=side*r.s()*.24f;
        V b=a+(axis*.37f+kink*.41f-Y*r(.00f,.148f))*length;
        V c=a+(axis*.76f+kink*.62f+Y*r(.00f,.086f))*length;
        V tip=a+(axis+kink+Y*r(.076f,.284f))*length;
        branch(s,{{a,rad},{b,rad*.68f},{c,rad*.36f},{tip,.005f}},wood,6);
        int n=r.count(3,7);
        for(int j=0;j<n;j++){
            float t=r(.12f,.95f);
            V p=t<.5f?mix(b,c,t*2):mix(c,tip,t*2-1);
            V d=norm(axis*.72f+side*r(.34f,1.23f)*(j%2?1:-1)+Y*r(.24f,.76f));
            cluster(p,d,r(.69f,1.14f)*vigor,.65f+.131f*t,tint*r(.81f,1.18f));
        }
        cluster(tip,norm(axis+Y*.71f),1.09f*vigor,.86f,tint);
        if(r.chance(.17f))dry(b,norm(axis-Y*.7f-side),rad*.32f,length*.37f,1);
    }
    void limb(V origin,V axis,float length,float radius,float rise,float rel){
        V side=cross(Y,axis);
        V d=norm(axis+Y*rise);
        V p=origin;
        vector<Shoot> main;
        constexpr int seg=9;
        float hook=r(.14f,.57f),kink=r(-.48f,.48f);
        for(int j=0;j<=seg;j++){
            float t=j/float(seg);
            main.push_back({p,max(.007f,radius*(1-.954f*powf(t,.74f)))});
            float lift=rise+.87f*hook*t*t-.21f*sinf(t*pi*1.45f);
            d=norm(axis+Y*lift+side*(kink*t+.16f*sinf(t*8.11f+rel))+r.unit()*.23f);
            p+=d*length/seg;
        }
        branch(s,main,trunk.vary(.764f),9);
        int k=std::clamp(int(2.02f*length+r(.18f,2.9f)),3,12);
        float gap=r(.19f,.53f);
        V tint=green*r(.78f,1.26f);
        float shade=r(.87f,1.14f);
        for(int i=0;i<k;i++){
            float t=mix(gap,.99f,(i+r(.02f,.96f))/k);
            int j=min(int(t*seg),seg-1);
            V pt=mix(main[j].p,main[j+1].p,t*seg-j);
            float sign=(i&1)?-1.f:1.f;
            V vec=norm(side*r(.38f,1.06f)*sign+axis*r(.28f,.79f)+Y*(r(-.23f,.64f)+.26f*rel));
            float len=std::clamp(length*r(.23f,.49f)*(1.19f-.63f*t),.234f,1.82f);
            float base=min(.039f,main[j].radius*r(.37f,.71f));
            if(r.chance((1-t)*.296f))dry(pt,vec,base,len*.741f,2);
            else spray(pt,vec,len,base,shade*r(.84f,1.16f),tint);
        }
        spray(main.back().p,d,length*r(.067f,.209f),.014f,shade,tint);
        for(int i=1;i<r.count(2,5);i++)
            dry(main[i].p,norm(axis+side*r.s()*.91f-Y*r(.17f,1.24f)),.016f,r(.19f,.71f),1);
    }
    void spire(float t0,V axis,float span,float offset){
        V p=spine(t0);
        float rad=radius(t0)*r(.47f,.72f);
        V d=norm(axis+Y*.65f);
        vector<Shoot> leader;
        for(int j=0;j<=13;j++){
            float u=j/13.f;
            leader.push_back({p,rad*(1-.954f*u)});
            d=norm(mix(d,Y,.266f)+r.unit()*.204f+axis*.046f);
            p+=d*(span/13.f);
        }
        branch(s,leader,trunk,14);
        for(int j=3;j<=13;j++){
            float t=j/13.f;
            if(r.chance(.176f))continue;
            V dir0=dir(j*2.39996f+offset);
            float len=(1.28f-.827f*t)*r(1.32f,2.89f);
            limb(leader[j].p,dir0,len,min(leader[j].radius*.66f,len*.023f),.14f+.36f*t,t);
        }
    }
    int grow(){
        s.begin("old shore pine");
        bole();
        for(int i=0;i<36;i++){
            float t=r(.048f,start+.19f);
            V axis=dir(i*2.399964f+r.s()*.34f);
            V a=spine(t);
            float base=radius(t);
            if(t*H>3.49f&&r.chance(.39f)){
                float length=r(.43f,2.25f);
                dry(a, norm(axis+Y*r(-.48f,.45f)),base*r(.108f,.29f),base+length,2);
            }else{
                V end=a+axis*(base+r(.044f,.223f))+Y*r(-.056f,.21f);
                branch(s,{{a,base*.23f},{end,base*.083f}},trunk,8,true);
            }
        }
        float phi=r()*tau;
        float azimuth=r()*tau;
        int banks=r.count(11,15);
        for(int i=0;i<banks;i++){
            float t=(i+r()*.44f)/banks;
            int k=r.count(1,3)+(t>.48f?1:0);
            float span=H*r(.161f,.258f)*powf(1.03f-t,.39f);
            phi+=r(1.24f,3.76f);
            for(int j=0;j<k;j++){
                float h=mix(start,.972f,t)+r(-.033f,.033f);
                float a=phi+tau*(j+r(-.18f,.18f))/k;
                float bias=.919f+.316f*cosf(a-azimuth);
                float length=span*bias*r(.756f,1.26f);
                float strength=min(radius(h)*.62f,length*.0271f);
                if(r.chance(.13f))dry(spine(h),norm(dir(a)+Y*r(-.27f,.42f)),strength,length*.71f,2);
                else limb(spine(h),dir(a),length,strength,r(-.19f,.29f)+.28f*t,t);
            }
        }
        if(variant!=6)spire(fracture,dir(azimuth),H*r(.271f,.453f),phi);
        if(variant==1||variant==4||variant==5)spire(fracture+.113f,dir(azimuth+2.2f),H*.321f,phi+1.13f);
        for(int i=0;i<3;i++)spray(spine(.98f),norm(dir(i*2.09f)*.43f+Y),r(.41f,1.01f),.018f,1,green);
        return s.end();
    }
};
int lakeside(Scene& s,float height,int variant){
    return ShorePine(s,height,variant).grow();
}
}
