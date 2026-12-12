#include "botany.hpp"

namespace flora {
Species farTree(Scene& s,Rng& r,int lod){
    float h=r(9.8f,21.f),w=h*r(.094f,.174f),rad=h*.013f;
    V green=V(.055f,.102f,.058f)*r(.7f,1.2f);
    if(r.chance(.12f))green=V(.164f,.152f,.055f);
    float fraction=r(.1f,.32f);
    V lean=r.disk()*(h*.059f);
    s.begin("spruce backdrop");
    auto at=[&](float u){return Y*(h*u)+lean*(u*u);};
    s.cylinder(-2.f*Y,at(1.f),rad*1.4f,rad*.014f,Surface(BARK,{.131f,.088f,.049f}),lod==2?5:3);
    int layers=lod==2?r.count(12,18):r.count(6,9);
    int sides=lod==2?10:6;
    float phase=0;
    for(int k=0;k<layers;k++){
        float u=float(k)/layers;
        phase+=r(.24f,2.97f);
        float t=mix(fraction,.979f,u),extent=w*powf(1-u,.81f)*r(.71f,1.29f);
        V core=at(t),cap=at(min(1.f,t+.16f));
        auto mat=Surface(NEEDLE,green*r(.68f,1.32f),.73f);
        uint base=s.vcount();
        s.vert(cap,Y,{0,1},mat.vary(1.09f));
        for(int j=0;j<sides;j++){
            V d=dir(phase+tau*(j+r.s()*.29f)/sides);
            V end=core+d*(extent*r(.49f,1.15f))+Y*(extent*r(-.47f,.13f));
            s.vert(end,norm(d+Y*.43f),{float(j)/sides,0},mat);
        }
        for(int j=0;j<sides;j++){
            uint a=base+1+j,b=base+1+(j+1)%sides;
            s.tri(base,a,b);
        }
        if(lod==2)for(int j=0;j<13;j++){
            V d=dir(phase+j*2.39996f),u=cross(Y,d);
            V a=core+d*(.34f*extent),end=core+d*(extent*r(.75f,1.33f))+Y*(extent*r(-.53f,.22f));
            V mid=mix(a,end,.51f);
            s.face(a,end,mid+(u*.27f+Y*.16f)*extent,mat);
            s.face(end,a,mid-(u*.34f+Y*.13f)*extent,mat.vary(.71f));
            for(int k=0;k<5;k++)needle(s,mix(a,end,r(.11f,.87f)),(d*.29f+u*r(-.21f,.21f)+Y*r(-.31f,.26f))*extent,u*(extent*.085f),norm(d+Y*.5f),mat);
        }
    }
    return {s.end(),rad,h,w,1};
}

struct Library{
    vector<Species> pine[2],fir[2],aspen[2],maple[2],far[2];
    void build(Scene& s,int quality){
        for(int q=0;q<2;q++){
            Rng gen(169u+9342*q);
            int count=quality? (q?9:10):4;
            for(int j=0;j<count;j++){
                pine[q].push_back(conifer(s,gen,0,q));
                fir[q].push_back(conifer(s,gen,1,q));

            }
            for(int j=0;j<10;j++)far[q].push_back(farTree(s,gen,2+q));
            Rng leaves(4122+q*7);
            for(int j=0;j<(quality?5:2);j++){
                aspen[q].push_back(deciduous(s,leaves,2,q));
                maple[q].push_back(deciduous(s,leaves,3,q));
            }
        }
    }
    Species pick(Rng& rng,int type,int lod)const{
        auto& group=lod>=2?far[lod-2]:type==0?pine[lod]:type==1?fir[lod]:type==2?aspen[lod]:maple[lod];
        return group[rng.idx(group.size())];
    }
};
struct Wood{
    Scene& s;Library lib;Rng rng{3491};
    struct Spot{V p;float exclusion;};
    vector<Spot> trunks;
    explicit Wood(Scene& scene):s(scene){}
    bool clear(V p,float radius)const{
        for(auto& t:trunks)if(sq(t.p.x-p.x)+sq(t.p.z-p.z)<sq(t.exclusion+radius))return false;
        return true;
    }
    bool plant(float u,float z,int type,float height,bool hero=false){
        V p=land::pos(u,z);
        if(p.y<road::waterLevel+.27f||fabsf(u)<4.82f)return false;
        float radius=type>=2?height*.067f:height*.094f;
        if(!hero&&!clear(p,radius))return false;
        float sep=max({0.f,-z,z-509.f,fabsf(u)});
        int lod=sep<40?0:sep<140?1:2;
        Species sp=lib.pick(rng,type,lod);
        float scale=height/sp.height;
        float fat=scale*rng(.78f,1.19f);
        if(hero&&type==0)fat*=1.14f;
        float tilt=rng(.005f,.081f);
        Mat m=turn(dir(rng()*tau),tilt)*heading(rng()*tau);
        V tint=V(1,rng(.82f,1),rng(.75f,1))*rng(.66f,1.f);
        if(rng.chance(.117f))tint=V(.78f,.87f,1);
        p.y-=min(.32f,.04f+fat*sp.radius*.39f);
        int profile=0;
        if(hero&&u<0){
            constexpr float names[]={148.1f,186.7f,393.3f,449.7f,514.4f,113.4f};
            for(int i=0;i<6;i++)if(fabsf(z-names[i])<.01f)profile=i+1;
        }
        if(profile){
            int specimen=lakeside(s,height,profile);
            s.place(specimen,p,heading(u01(rng.state)*.288f),WORLD_MASK,tint);
        }else s.place(sp.id,p,m.scale({fat,scale,fat}),WORLD_MASK,tint);
        trunks.push_back({p,radius});
        return true;
    }
    void close(){
        constexpr V hero[]={
            {-6.1f,21.5f,4.7f},{-8.24f,16.4f,12.f},{-5.83f,23.0f,26.f},
            {-9.7f,19.7f,34.f},{-6.63f,27.f,46.f},{-7.5f,17.9f,62.85f},
            {-9.83f,25.4f,70.4f},{-5.4f,20.2f,89.7f},{-7.42f,24.7f,97.4f},
            {-10.07f,20.f,113.4f},{-5.85f,21.7f,121.5f},{-6.6f,19.4f,148.1f},
            {-6.2f,24.41f,186.7f},{-6.81f,14.1f,222.5f},{-7.69f,17.8f,232.4f},
            {-8.4f,22.5f,245.8f},{-5.22f,25.6f,258.75f},{-12.87f,19.45f,269.5f},
            {-6.81f,21.4f,278.3f},{-10.58f,19.75f,287.2f},{-5.6f,25.7f,304.3f},
            {-7.3f,22.1f,313.4f},{-7.63f,18.48f,334.7f},{-6.3f,24.6f,351.9f},
            {-8.1f,16.5f,368.8f},{-5.98f,21.5f,378.8f},{-6.38f,19.3f,393.3f},
            {-6.85f,26.4f,418.4f},{-6.15f,23.14f,449.7f},{-6.1f,16.46f,514.4f},
            {6.18f,23.4f,10.7f},{9.02f,15.5f,24.7f},{6.74f,14.6f,38.6f},
            {6.83f,19.7f,55.5f},{5.38f,21.57f,66.4f},{7.2f,25.75f,88.8f},
            {5.86f,16.5f,103.6f},{7.f,20.5f,122.7f},{5.82f,17.8f,141.83f},
            {8.4f,23.1f,167.7f},{7.43f,12.79f,192.2f},{5.65f,27.6f,205.3f},
            {8.1f,19.78f,224.2f},{5.57f,19.4f,237.3f},{7.26f,16.7f,272.5f},
            {5.62f,24.7f,299.12f},{7.5f,18.2f,320.f},{6.3f,24.1f,333.6f},
            {6.9f,20.3f,362.2f},{5.9f,18.4f,389.3f},{8.6f,24.2f,402.7f},
            {6.98f,20.9f,424.8f},{5.4f,17.6f,441.5f},{6.5f,26.1f,472.5f},
            {7.2f,20.5f,487.83f},{5.9f,25.9f,516.3f}
        };
        for(auto a:hero)plant(a.x,a.z,a.y<17.4f?1:0,a.y,true);
        for(int side:{-1,1}){
            for(int j=0;j<(side<0?370:510);j++){
                float z=rng(-115,626),u=side*rng(7.52f,48);
                if(side<0&&land::clearing(z)>.41f)continue;
                float f=noise(z*.043f,u*.059f,830);
                if(rng.chance(.64f-.76f*f))continue;
                int fam=rng.chance(.49f)?1:0;
                float h=fam?rng(6.9f,18.6f):rng(14.2f,29.f);
                plant(u,z,fam,h);
            }
            for(int j=0;j<(side<0?35:83);j++){
                float z=rng(-70,615),u=side*rng(5.4f,27);
                if(side<0&&land::clearing(z)>.26f)continue;
                plant(u,z,1,rng(1.75f,8.1f));
            }
        }
    }
    void autumn(){
        rng=Rng(145441);
        constexpr V groups[]={
            {9,9.3f,19},{-10.2f,13.f,21.1f},{14.f,5.2f,53.1f},{-8.2f,8.1f,58.f},
            {7.98f,13.f,73.8f},{-13.1f,11.f,87.8f},{9.3f,5.f,102.1f},{-7.3f,8.2f,109.6f},
            {11.5f,12.4f,131.f},{15.2f,7.2f,148.8f},{7.89f,9.81f,175.f},{9.87f,5.89f,198.7f},
            {12.f,14.4f,231.25f},{-8.22f,10.22f,241.f},{8.1f,8.52f,258.f},
            {-7.34f,6.2f,266.1f},{-18.78f,13.4f,280.7f},{8.43f,13.56f,285.f},
            {-7.4f,11.86f,294.7f},{9.71f,4.54f,308.7f},{8.81f,10.7f,344.7f},
            {-8.1f,11.4f,341.1f},{-8.95f,5.21f,359.4f},{8.37f,13.45f,373.f},
            {7.21f,9.78f,412.f},{10.33f,6.17f,430.f},{7.9f,11.5f,460.4f},
            {8.2f,8.1f,496.1f},{-7.6f,12.59f,524.1f}
        };
        for(auto g:groups){
            bool red=g.y<7.9f;
            int n=red?rng.count(2,4):rng.count(3,6);
            for(int j=0;j<n;j++){
                V p=g+rng.disk()*rng(1.3f,4.8f);
                plant(p.x,p.z,red?3:2,g.y*rng(.58f,1.19f));
            }
        }
        for(int i=0;i<160;i++){
            float z=rng(-72.f,611.f),u=rng(16.f,72.f)*(rng.chance(.4f)?-1:1);
            if(u<0&&land::clearing(z)>.18f)continue;
            plant(u,z,2,rng(5.1f,15.7f));
        }
    }
    void background(){
        Rng r(61171);
        for(int i=0;i<7900;i++){
            float u=r(46.f,344.f),z=r(-155.f,800.f);
            float v=noise(u*.022f,z*.029f,143);
            if(r.chance(.85f-v))continue;
            V p=land::pos(u,z);
            int lod=(u<91&&z>-80&&z<620)?1:2;
            auto sp=lib.pick(r,r.idx(2),lod);
            float a=r(.54f,1.42f);
            s.place(sp.id,p-Y*.44f,heading(r()*tau)*a,WORLD_MASK,V(r(.58f,1.f)));
        }
        for(int i=0;i<4300;i++){
            float z=r(-181,796),u=r(5.8f,56.f)*(r.chance(.6f)?1:-1);
            if(z>-99&&z<612)continue;
            V p=land::pos(u,z);
            if(p.y<road::waterLevel+.34f)continue;
            auto sp=lib.pick(r,1,2);s.place(sp.id,p-Y*.45f,heading(r()*tau)*r(.47f,1.56f));
        }
        // 遠岸在山稜上保留能辨識的樹線
        for(int i=0;i<102400;i++){
            float a=r(-82.f,73.f)*deg;
            float radius=512+powf(r(),1.24f)*1270.f;
            V p=land::basin+dir(a)*radius;
            float q=noise(p.x*.0091f,p.z*.0091f,347)+.29f*n2(p.x*.033f,p.z*.033f);
            if(q<.16f||r.chance(.45f-q))continue;
            float h=land::foothill(a,radius);
            if(h<road::waterLevel+1.f)continue;
            p.y=h-(radius<1000?.9f:1.8f);
            auto sp=lib.pick(r,1,(radius<804&&r.chance(.29f))?2:3);
            float k=r(.54f,1.24f)*(.71f+q*.46f);
            s.place(sp.id,p,heading(r()*tau)*k,DIST_MASK,V(r(.61f,.99f)));
        }
    }
};
}
void makeForest(Scene& s,int quality){
    flora::Wood forest(s);
    forest.lib.build(s,quality);
    forest.close();forest.autumn();
    if(quality)flora::makeMaples(s);
    s.stats("wood");
    forest.background();s.stats("distant");
}
