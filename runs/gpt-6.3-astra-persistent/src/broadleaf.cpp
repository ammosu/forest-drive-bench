#include "botany.hpp"
namespace flora {
struct Broadleaf{
    Scene& s;Rng& r;bool maple,cheap;
    float width,height,bole,thin,leafSize,spread;
    V tilt,crook,lean,leafColor;Surface stem,twig;
    Broadleaf(Scene& scene,Rng& rng,int type,int detail):
        s(scene),r(rng),maple(type==3),cheap(detail==1),
        width(maple?r(1.8f,2.69f):r(1.38f,2.54f)),height(maple?r(4.9f,8.3f):r(9.7f,15.8f)),
        bole(height*r(.008f,.0141f)),thin(r(.044f,.17f)),
        leafSize((maple?.111f:.088f)*(cheap?1.41f:1.f)),spread(r(.62f,1.24f)),
        tilt(r.disk()*(height*(maple?.16f:.068f))),crook(r.disk()*(width*.26f)),lean(r.disk()*(bole*.841f)),
        leafColor(maple?mix(V(.53f,.042f,.009f),V(.69f,.249f,.012f),r()):mix(V(.38f,.392f,.029f),V(.745f,.35f,.011f),r())),
        stem(Surface(maple?BARK:BIRCH,maple?V(.128f,.095f,.069f):V(.64f,.59f,.5f)).seed(r.bits())),
        twig(TWIG,{.136f,.074f,.034f},.76f){}
    V center(float t)const{
        return Y*(height*t)+tilt*t+crook*(t*sinf(t*5.9f))+
            lean*(sinf(10.4f*t)*.6f)+X*(.048f*sinf(t*27.3f))+Z*(.061f*sinf(t*17.1f));
    }
    float radius(float t)const{return bole*powf(max(.002f,1-t),.89f)*(1+.48f*expf(-max(t*height,0.f)*4.3f));}
    void blade(V a,V d,float size,V color,float shade){
        V up=norm(Y*.66f+r.unit()*.85f);
        V u=norm(cross(up,d));V n=norm(cross(d,u));
        V w=u*(size*r(.29f,.44f)),v=d*size;
        Surface m(LEAF,color*r(.72f,1.11f),shade);
        if(cheap){leaf(s,a,v,w,n,m,.38f);return;}
        float tilt=r(-.33f,.37f);
        uint k=s.vcount();
        V c=a+v*.43f+n*(size*.061f);
        s.vert(a,n,{.5f,0},m.vary(.69f));
        s.vert(c-w*.97f-n*(size*.081f)-v*.1f,norm(n-u*.37f),{.04f,.33f},m);
        s.vert(c,n,{.5f,.43f},m.vary(1.07f));
        s.vert(c+w-n*(size*.099f)-v*.13f,norm(n+u*.41f),{.98f,.30f},m);
        s.vert(a+v*.69f-w*.65f+n*(tilt*size*.39f),norm(n-u*.22f),{.19f,.69f},m);
        s.vert(a+v*.7f+w*.68f+n*(tilt*size*.36f),norm(n+u*.21f),{.81f,.7f},m);
        s.vert(a+v+n*(size*tilt*.55f),norm(n+v*1.7f),{.5f,1},m);
        s.tri(k,k+1,k+2);s.tri(k,k+2,k+3);
        s.tri(k+1,k+4,k+2);s.tri(k+2,k+4,k+6);
        s.tri(k+3,k+2,k+5);s.tri(k+5,k+2,k+6);
    }
    void spray(V a,V v,V tint,float vigor){
        V d=norm(v),u=perp(d),b=cross(d,u);
        V m=a+v*.48f+r.unit()*.034f,tip=a+v;
        if(!cheap)branch(s,{{a,.0031f},{m,.0021f},{tip,.0009f}},twig,3);
        else s.cylinder(a,tip,.003f,.0009f,twig,3);
        int count=r.count(cheap?6:10,cheap?9:19);
        float phase=tau*r();
        for(int i=0;i<count;i++){
            float phi=phase+i*2.39996f+r(-.57f,.57f);
            float t=(i+r(.12f,.96f))/count;
            V pos=t<.5f?mix(a,m,2*t):mix(m,tip,t*2-1);
            V axis=norm(u*cosf(phi)+b*sinf(phi)+d*(r(.02f,1.16f)+.82f*t)-Y*r(.25f,.93f)+r.unit()*.47f);
            V color=tint*V(1,r(.71f,1.19f),r(.67f,1.4f));
            blade(pos,axis,leafSize*r(.72f,1.27f)*vigor,color,.61f+.29f*t);
        }
    }
    void limb(V origin,V axis,float length,float radius,int depth,V tint,bool alive){
        float bend=r(.046f,.19f);
        V bendAxis=r.unit();
        V u=perp(axis),v=cross(u,axis);
        vector<Shoot> nodes;int n=depth==2?7:4;
        for(int i=0;i<=n;i++){
            float f=float(i)/n;
            V p=origin+length*(axis*f+bendAxis*(sinf(f*pi)*bend)+Y*(f*f*.155f)+(i>0?r.unit()*(.036f*f+.019f):V()));
            nodes.push_back({p,radius*(1.f-.93f*powf(f,1.12f))});
        }
        Surface bark=depth==2?stem.vary(maple?.86f:.58f):twig;
        branch(s,nodes,bark,depth==2?7:4);
        float start=r()*tau;
        int k=depth==2?r.count(4,8):r.count(4,7);
        if(cheap)k=max(3,k-2);
        for(int i=0;i<k;i++){
            float a=start+i*2.39996f+r(-.29f,.29f);
            float f=(.12f+.85f*(i+r())/k);
            float x=f*n;int j=min(int(x),n-1);
            V p=mix(nodes[j].p,nodes[j+1].p,x-j);
            V b=norm(axis*(.52f+.52f*f)+(u*cosf(a)+v*sinf(a))*r(.44f,1.19f)+Y*r(.012f,.61f));
            V col=tint*V(r(.88f,1.11f),r(.81f,1.19f),1);
            float l=length*r(.24f,.68f)*mix(1.f,.66f,f);
            if(depth>0){
                limb(p,b,l,max(.0039f,radius*r(.21f,.46f)),depth-1,col,alive&&r.chance(.988f));
            }else if(alive&&r.chance(1.f-thin)){
                spray(p,b*std::clamp(l*2.f,.146f,.41f),col,r(.86f,1.13f));
            }
        }
        if(alive&&depth==0)spray(nodes[n].p,norm(axis+Y*.28f)*r(.21f,.36f),tint,1.f);
    }
    // 林緣開展的大槭樹。骨幹先往空隙生長，末梢才傳回一般枝葉生長函式。
    int oldMaple(bool late){
        s.begin("bigleaf maple");
        maple=true;
        V tree=mix(V(.49f,.19f,.014f),V(.58f,.351f,.026f),late?.24f:.84f);
        V shade=late?V(.236f,.169f,.027f):V(.201f,.216f,.043f);
        stem=Surface(BARK,{.169f,.131f,.09f},.92f).seed(r.bits());
        leafSize=late?.132f:.148f;
        thin=late?.196f:.142f;
        float crown=late?1.f:.96f;
        vector<Shoot> leader={
            {{0,-1.11f,0},.666f},{{0,.032f,0},.583f},{{.034f,.61f,.007f},.416f},
            {{-.026f,1.33f,.053f},.378f},{{-.28f,2.48f,.028f},.347f},
            {{-.54f,3.25f,-.089f},.32f},{{-.714f,3.63f,-.05f},.334f},
            {{-.76f,4.33f,.13f},.268f},{{-.671f,5.66f,.367f},.242f},
            {{-.868f,6.83f,.518f},.191f},{{-1.35f,8.13f,.73f},.139f},
            {{-1.31f,9.1f,.959f},.102f},{{-1.91f,10.4f,1.04f},.074f},
            {{-2.1f,11.46f,1.11f},.042f},{{-1.96f,12.39f,1.24f},.012f}
        };
        branch(s,leader,stem,38);
        for(int i=0;i<11;i++){
            V d=dir(i*2.4f),u=cross(d,Y)*r.s()*.48f;
            float scale=r(.64f,1.15f);
            branch(s,{{d*.155f+Y*.86f,.196f*scale},{d*.419f+Y*.329f,.213f*scale},
                {d*.642f+u*.37f+Y*.079f,.138f*scale},{d*1.21f+u-Y*.22f,.092f*scale},
                {d*1.52f+u-Y*.81f,.016f}},stem.vary(.66f),12);
        }
        struct Arm{int idx;V v,w,b,c;};
        Arm branches[]={
            {5,{-1.07f,4.02f,-.182f},{-2.26f,4.89f,-.43f},{-4.27f,5.85f,-.51f},{-6.41f,6.53f,-.16f}},
            {7,{-.48f,5.25f,-.62f},{-.37f,6.14f,-1.85f},{-.98f,7.47f,-2.59f},{-1.17f,9.8f,-3.14f}},
            {8,{-.34f,6.41f,.26f},{.63f,7.74f,-.22f},{2.07f,8.63f,-.08f},{2.58f,10.51f,-.65f}},
            {8,{-1.38f,6.22f,.32f},{-2.67f,7.49f,.56f},{-3.78f,8.72f,.32f},{-4.28f,10.12f,.94f}},
            {9,{-1.16f,7.18f,1.71f},{-2.52f,7.46f,2.91f},{-3.49f,8.47f,3.86f},{-3.34f,10.56f,4.19f}},
            {9,{-.23f,7.44f,1.38f},{.56f,7.67f,2.41f},{1.47f,8.11f,3.89f},{1.97f,9.68f,4.73f}},
            {10,{-1.68f,8.75f,-.48f},{-2.26f,9.68f,-1.13f},{-2.74f,10.45f,-2.1f},{-3.24f,12.25f,-1.44f}}
        };
        for(auto arm:branches){
            V first=leader[arm.idx].p;
            float radius=min(.245f,leader[arm.idx].radius*r(.54f,.759f));
            vector<Shoot> spine={{first,radius},{arm.v,radius*.854f},
                {arm.w,radius*.667f},{arm.b,radius*.439f},{arm.c,radius*.124f}};
            vector<Shoot> bones;
            for(int i=0;i<4;i++){
                bones.push_back(spine[i]);
                const auto& x=spine[i];const auto& y=spine[i+1];
                bones.push_back({mix(x.p,y.p,.514f)+r.unit()*r(.071f,.164f),.5f*(x.radius+y.radius)});
            }
            bones.push_back(spine.back());
            branch(s,bones,stem,15);
            V forward=norm(arm.c-first),u=norm(cross(Y,forward));
            int forks=arm.idx==5?12:r.count(6,9);
            for(int i=0;i<forks;i++){
                int j=2+int(6.f*i/forks);
                float t=r(.12f,.96f);
                V p=mix(bones[j].p,bones[j+1].p,t);
                float side=(i%2?-1.f:1.f);
                V d=norm(forward*r(.21f,.78f)+u*side*r(.47f,.95f)+Y*r(.04f,.73f));
                float reach=r(.96f,2.19f)*crown;
                if(arm.idx==5&&j<=3)reach*=.758f;
                float rad=min(.061f,bones[j].radius*.46f);
                V color=mix(shade,tree,sat((p.y-4.f)*.18f+r(-.16f,.73f)));
                color=color*V(r(.72f,1.14f),r(.63f,1.36f),r(.89f,1.41f));
                if(r.chance(.136f))color=color*V(1.27f,.61f,.512f);
                limb(p,d,reach,rad,2,color,r.chance(arm.idx==5?.96f:.888f));
            }
            limb(arm.c,norm(forward+Y*.97f),r(1.03f,1.92f),.026f,2,tree,true);
        }
        for(int i=0;i<7;i++){
            V target=leader[r.count(9,14)].p;
            limb(target,norm(dir(i*2.4f)+Y*r(.1f,1.3f)),r(1.43f,2.38f),.048f,2,tree,true);
        }
        return s.end();
    }
    Species grow(){
        s.begin(maple?"vine maple":"aspen");
        vector<Shoot> trunk;
        for(int j=-1;j<=44;j++){
            float t=j<0?-.67f/height:float(j)/44.f;
            trunk.push_back({center(t),radius(t)*(1.f+.037f*r.s())});
        }
        branch(s,trunk,stem,cheap?10:19);
        for(int j=0;j<12;j++){
            float t=r(.04f,.56f),rad=radius(t);
            V p=center(t),d=dir(r()*tau);float m=r(.036f,.31f);
            branch(s,{{p+d*(rad*.77f),rad*.31f},{p+d*(rad*1.14f)+Y*(rad*.25f),rad*.21f},
                    {p+d*(rad+m)+Y*(m*r(.28f,1.65f)),.007f}},stem.vary(.37f),5,true);
        }
        int count=maple?r.count(13,20):r.count(18,26);
        float foot=maple?r(.07f,.216f):r(.18f,.357f);
        float phase=r()*tau;
        for(int i=0;i<count;i++){
            float t=(i+r(.12f,.77f))/count;
            float f=mix(foot,.96f,t);
            float th=phase+i*2.39996f+r(-.55f,.55f);
            float angle=mix(r(-.16f,.63f),r(.87f,1.43f),t);
            V d=pol(th,angle);
            float l=width*r(.67f,1.17f)*(.65f+.57f*sinf((.06f+t*.99f)*pi))*(1.f-.4f*t);
            float radius0=min(radius(f)*.62f,l*r(.016f,.031f));
            V tint=leafColor*V(r(.71f,1.16f),r(.75f,1.25f),1);
            if(r.chance(.135f))tint=tint*V(.6f,1.08f,1.f);
            limb(center(f),d,l*spread,radius0,2,tint,r.chance(.82f+.25f*t));
        }
        return {s.end(),bole,height,width,maple?3:2};
    }
};
void makeMaples(Scene& s){
    Rng r(8711);
    for(V pair: {V(5.98f,0,47.68f),V(5.98f,1,268.64f)}){
        int tree=Broadleaf(s,r,3,0).oldMaple(pair.y>0);
        auto [p,n]=land::surface(pair.x,pair.z);
        float a=atanf(road::slope(pair.z))+(pair.y?.17f:-.34f);
        s.place(tree,p-Y*.154f,heading(a)*(pair.y?1.035f:.973f));
    }
}
Species deciduous(Scene& s,Rng& r,int type,int lod){return Broadleaf(s,r,type,lod).grow();}
}
