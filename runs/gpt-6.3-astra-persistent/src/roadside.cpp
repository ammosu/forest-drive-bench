#include "terrain.hpp"
namespace {
// 落葉的中脈接近地面，葉尖和葉緣略微蜷曲。用實際路面三角形的斜率放置。
struct Litter{
    Scene& s;
    Rng r{822712};
    explicit Litter(Scene& scene):s(scene){}
    void leaf(float u,float z,bool red){
        auto [p,n]=land::surface(u,z);
        if(p.y<road::waterLevel+.021f)return;
        float angle=r()*tau;
        V d=norm(dir(angle)-n*dot(n,dir(angle)));
        V b=cross(n,d);
        float len=r(.048f,.113f)*(red?1.37f:1.f);
        float wide=len*r(.31f,.56f);
        float roll=r(.034f,.236f),bow=r(.013f,.152f);
        float crinkle=r(.38f,1.f);
        V color=red?mix(V(.371f,.041f,.007f),V(.601f,.163f,.018f),r()):
               mix(V(.431f,.189f,.016f),V(.707f,.431f,.053f),r());
        float old=r();
        color=mix(color,V(.128f,.061f,.021f),sq(old)*.92f)*r(.61f,1.08f);
        Surface m=Surface(DRYLEAF,color,r(.59f,.86f)).seed(r.bits());
        p+=n*(.0012f+max(0.f,fabsf(u)-3.51f)*.002f);
        uint base=s.vcount();
        auto v=[&](float x,float y,float gain){
            float h=len*(roll*x*x+bow*sq(2*y-1)+.038f*crinkle*fabsf(x)*r());
            V pos=p+d*((y-.44f)*len)+b*(x*wide)+n*h;
            V normal=norm(n-b*(3.5f*roll*x)-d*(3*bow*(2*y-1)));
            s.vert(pos,normal,{.5f+.5f*x,y},m.vary(gain));
        };
        v(0,0,.81f);
        v(0,.447f,1.02f);
        v(0,1,.87f);
        for(int i=0;i<2;i++){
            int a=i?1:-1;
            v(.7f*a,.093f,.89f);
            v(a*r(.86f,1.14f),.365f,.94f);
            v(.615f*a,.572f,.99f);
            v((red?.791f:.416f)*a,.76f,.91f);
            v(.25f*a,.808f,.97f);
            uint t=base+3+i*5;
            s.tri(base,t,base+1);
            s.tri(t,t+1,base+1);
            s.tri(t+1,t+2,base+1);
            s.tri(t+2,t+3,base+1);
            s.tri(t+3,t+4,base+1);
            s.tri(t+4,base+2,base+1);
        }
        if(r.chance(.28f)){
            V end=s.vertices[base].p;
            V root=p-d*len*.69f;
            s.face(end+b*.0012f,root,end-b*.0012f,m.vary(.72f));
        }
    }
    void needles(float u,float z){
        auto [p,n]=land::surface(u,z);
        V axis=norm(cross(n,dir(r()*tau)));
        float len=r(.046f,.139f);
        Surface m(TWIG,mix(V(.082f,.038f,.009f),V(.372f,.167f,.039f),r()),.71f);
        p+=n*.00185f;
        for(int k=0;k<2;k++){
            V d=rot(axis,n,r(-.32f,.32f));
            V w=cross(d,n)*.00104f;
            V mid=p+d*len*.47f+w*r.s()*2.7f+n*r(.0004f,.0042f);
            uint start=s.vcount();
            for(V v:{p,mid-w,mid+w,p+d*(len*r(.814f,1.1f))})s.vert(v,n,{},m);
            s.tri(start,start+1,start+2);s.tri(start+1,start+2,start+3);
        }
    }
    void build(){
        struct Source{float u,z;bool red;};
        vector<Source> trees;
        for(auto& item:s.world){
            auto& name=s.meshes[item.mesh].name;
            float z=item.origin.z,u=road::offset(item.origin.x,z);
            if(fabsf(u)>17.f||z<-79||z>604)continue;
            if(name=="aspen"||name=="vine maple")trees.push_back({u,z,name=="vine maple"});
        }
        for(int section=-1;section<11;section++){
            float z0=section*54.f;
            s.begin("fallen leaves");
            for(int side:{-1,1}){
                for(int i=0;i<2030;i++){
                    float z=z0+r()*54;
                    float breeze=n2(z*.22f,2.f*side,268);
                    float u=3.792f+.105f*breeze+r.g()*.307f;
                    if(r.chance(.12f))u-=.7f*sq(r());
                    if(r.chance(.019f))u=r(.08f,3.23f);
                    needles(side*u,z);
                }
                for(int i=0;i<860;i++){
                    float z=z0+r()*54;
                    float u=side*(3.851f+r.g()*.265f);
                    if(r.chance(.21f))u=side*r(2.65f,4.38f);
                    if(r.chance(.076f))u=side*(r.chance(.45f)?r(.008f,.361f):r(.22f,3.27f));
                    if(r.chance(.38f+.27f*n2(z*.13f,1.7f*side)))continue;
                    leaf(u,z,r.chance(.11f));
                }
            }
            for(auto t:trees){
                if(t.z<z0||t.z>=z0+54)continue;
                float scale=expf(-max(0.f,fabsf(t.u)-6.f)*.209f);
                int count=int(r(230,695)*scale);
                float sign=t.u>0?1.f:-1.f;
                float drift=r(-2.2f,4.6f);
                for(int k=0;k<count;k++){
                    float z=t.z+drift+3.47f*r.g();
                    float u=sign*(3.82f+.315f*r.g()+.1f*n2(z*.78f,t.u));
                    if(r.chance(.13f))u=sign*r(2.81f,3.42f);
                    if(r.chance(.074f))u=r(-3.1f,3.26f);
                    if(r.chance(.033f))u=r.g()*.144f;
                    leaf(u,z,t.red);
                }
            }
            s.finish();
        }
        s.stats("litter");
    }
};
}

void makeRoadside(Scene& s,int quality){
    if(quality)Litter(s).build();
}
