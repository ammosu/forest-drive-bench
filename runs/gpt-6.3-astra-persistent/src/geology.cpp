#include "botany.hpp"
namespace {
struct Stonework{
    Scene& s;
    Rng r{812052};
    vector<int> boulders,shale,grit,drift;
    explicit Stonework(Scene& scene):s(scene){}
    int stone(int detail){
        s.begin(detail==0?"scree":detail==1?"gneiss":"granite ledge");
        struct Plane{V n;float d;};
        vector<Plane> planes;
        float sharp=r(.0f,1.f);
        for(int i=0;i<18;i++){
            V n=i<7?pol(i*.896f,r(-.42f,.47f)):r.unit();
            planes.push_back({n,r(.64f,1.f)});
        }
        planes.push_back({norm(Y+r.disk()*.24f),r(.54f,.83f)});
        float phase=r(1,45),angle=r(-.69f,.66f);
        V hue=mix(V(.217f,.194f,.161f),V(.162f,.188f,.21f),r());
        if(detail==0)hue=hue*r(.42f,1.54f);
        int nx=detail==0?7:detail==1?27:61,ny=detail==0?4:detail==1?15:34;
        uint k=s.vcount();
        float power=detail>0?r(.64f,.91f):1.f;
        auto signPow=[&](float x){return std::copysign(powf(fabsf(x),power),x);};
        for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
            float u=float(i)/nx,t=float(j)/ny;
            V d=pol(u*tau,(t-.5f)*pi);
            V xyz=V(signPow(d.x),signPow(d.y),signPow(d.z));
            float amount=1.f;
            V normal=norm(xyz);
            for(auto p:planes){
                float f=dot(xyz,p.n);
                if(f*amount>p.d){amount=p.d/f;normal=p.n;}
            }
            V p=xyz*amount;
            float x=p.x+p.y*.7f+phase,z=p.z-p.y*.37f;
            float a=fbm(x*1.6f,z*1.6f,4,581);
            float layer=p.y+angle*p.z+p.x*.39f+a*.09f;
            float fine=fbm(x*5.3f,layer*13.6f,3,446);
            float slit=powf(sat(.5f+.5f*sinf(layer*18+phase+1.3f*n2(x*2,z*2))),7.f);
            p*=1+.136f*a+.067f*fine-.043f*slit;
            p.x+=p.y*.143f;
            V n=norm(mix(d,normal,.38f+.51f*sharp));
            auto m=Surface(detail?ROCK:COBBLE,hue*(.97f+.18f*a+.13f*fine-.16f*slit),.49f+.5f*smooth(-.31f,.32f,p.y));
            s.vert(p,n,{x,layer},m);
        }
        s.grid(k,nx,ny,true);
        return s.end();
    }
    void piece(int detail,float u,float z,V extent,float sink,float phi,float tilt=0){
        if(fabsf(u)<road::edge+.027f&&extent.x>.13f)return;
        auto [p,n]=land::surface(u,z);
        if(p.y+extent.y<road::waterLevel-.04f)return;
        p.y+=sink*extent.y;
        Mat m=turn(Z,tilt)*alignY(norm(mix(Y,n,r(.09f,.76f))),phi);
        auto& row=detail==0?grit:detail==1?shale:boulders;
        s.place(row[r.idx(row.size())],p,m.scale(extent),WORLD_MASK,V(r(.64f,1)));
    }
    void cliff(float z,float minU,float w,float span,float height,float tilt){
        float phi=r(-.4f,.28f);
        float scale=r(.89f,1.12f);
        for(int j=0;j<32;j++){
            float t=r(-1.f,1.f),f=powf(1.f-fabsf(t),.56f);
            float a=(j<8?r(.33f,.84f):r(.05f,.51f))*(.4f+.82f*f);
            V extent=V(w*r(.65f,1.3f),height*scale*r(.53f,1.24f),w*r(.8f,2.37f))*a;
            float u=minU+extent.x*.89f+r(0,1.4f)*w;
            piece(j<12?2:1,u,z+t*span,extent,r(-.27f,.21f),phi+r(-.25f,.28f),tilt+r(-.21f,.21f));
        }
        for(int j=0;j<93;j++){
            float q=r(-1.f,1.f),a=r(.15f,.93f);
            float u=r(4.79f,minU+w*.73f);
            piece(1,u,z+q*span,V(.67f,.54f,.79f)*a,r(-.18f,.18f),r()*tau);
        }
    }
    int snag(){
        s.begin("windfall");
        float l=r(1.43f,4.8f),radius=r(.082f,.25f);
        vector<flora::Shoot> pts;
        for(int i=0;i<=7;i++){
            float t=i/7.f;
            pts.push_back({V(r.s()*.04f,t*l,sinf(t*pi)*.07f),radius*(1-.34f*t)});
        }
        Surface bark(BARK,{.166f,.093f,.048f},.79f);
        flora::branch(s,pts,bark,16,true);
        std::reverse(pts.begin(),pts.end());
        flora::branch(s,{pts[6],pts[7]},bark,16,true);
        for(int j=0;j<6;j++){
            V n=dir(j*2.4f);
            V a=n*(radius*.55f)+Y*(r(.15f,.93f)*l);
            s.cylinder(a,a+n*r(.12f,.45f)+Y*r(.02f,.21f),radius*.17f,.016f,bark,6,true);
        }
        for(int i=0;i<11;i++){
            V a=dir(r()*tau)*r(.02f,radius);
            s.cylinder(a+Y*.03f,a-Y*r(.035f,.29f),.023f,.001f,Surface(LOG,{.32f,.167f,.069f}),4);
        }
        return s.end();
    }
    // 冰蝕過的狹長礁石。峰頂靠上風側，水線旁留下幾塊零散的碎岩。
    void islet(){
        V mid(-188.4f,road::waterLevel,266.7f);
        V a=norm(V(.91f,0,.46f)),b=cross(Y,a);
        auto rock=[&](float x,float z,float y,V stretch,float twist,float angle){
            V p=mid+a*x+b*z+Y*y;
            auto m=turn(b,angle)*heading(1.102f+twist);
            int id=boulders[r.idx(boulders.size())];
            s.place(id,p,m.scale(stretch),WORLD_MASK,V(r(.51f,.85f)),r.bits());
        };
        rock(-.57f,0,.0f,{6.3f,2.72f,10.56f},0,-.132f);
        rock(-4.42f,.19f,.41f,{3.47f,3.29f,4.16f},.06f,.05f);
        rock(6.5f,.1f,.21f,{3.2f,1.24f,6.4f},-.14f,-.19f);
        for(int j=0;j<143;j++){
            float x=r(-12.97f,15.1f);
            float w=.16f+.84f*bell(x,-2.1f,7.83f);
            float z=r(-1.f,1.f)*w*6.72f;
            float reach=(1.7f-.173f*fabsf(x+1.6f))*.74f-std::max(.0f,.25f*fabsf(z)-.27f);
            float h=r(.33f,1.66f)*(.53f+.51f*w);
            rock(x,z,std::max(-.33f,reach)-.24f*h,V(r(.6f,1.25f),r(.54f,1.f),r(.85f,1.68f))*h,
                 r(-.42f,.52f),r(-.393f,.051f));
        }
        rock(19.6f,1.24f,-.31f,{1.41f,1.13f,2.61f},.16f,-.09f);
        rock(16.91f,1.17f,-.23f,{.95f,.716f,1.34f},-.12f,-.23f);
        rock(-15.46f,-1.19f,-.72f,{1.41f,1.64f,3.68f},.38f,.07f);
        vector<int> pines,firs,shrubs;
        for(int i=0;i<int(s.meshes.size());i++){
            auto& m=s.meshes[i];
            if(m.name=="old shore pine")pines.push_back(i);
            if(m.name=="fir")firs.push_back(i);
            if(m.name=="undergrowth")shrubs.push_back(i);
        }
        auto tree=[&](int id,float x,float z,float y,float height,float girth,float tilt,float twist){
            auto& model=s.meshes[id];
            float h=.01f;
            for(uint i=0;i<model.size;i++)h=max(h,s.vertices[model.start+i].p.y);
            Mat m=turn(b,tilt)*heading(twist);
            V size=V(girth,1,girth)*(height/h);
            s.place(id,mid+x*a+z*b+Y*y,m.scale(size),WORLD_MASK,V(r(.57f,.89f)),r.bits());
        };
        if(pines.size()>=3){
            tree(pines[2],-3.15f,.1f,1.33f,11.83f,1.116f,-.109f,.18f);
            tree(pines[0],1.71f,-1.21f,1.02f,7.14f,1.05f,.083f,-.86f);
            tree(pines[1],-5.21f,.06f,1.14f,5.71f,1.24f,-.274f,.62f);
        }
        if(!firs.empty()){
            tree(firs[0],4.65f,.51f,.48f,4.05f,1.23f,-.04f,2.6f);
            tree(firs.back(),-1.1f,.16f,.81f,4.99f,1.46f,.096f,-1.6f);
        }
        for(int i=0;i<32&&!shrubs.empty();i++){
            float x=r(-6.82f,6.84f);
            tree(shrubs[r.idx(shrubs.size())],x,r(-1.5f,1.5f),.74f+.59f*bell(x,0.f,3.2f),
                 r(1.06f,2.07f),r(.83f,1.57f),r(-.12f,.09f),r()*tau);
        }
        s.place(drift[1],mid+a*7.21f+b*.35f+Y*.56f,alignY(norm(a+.11f*Y),.89f)*1.38f,WORLD_MASK,V(.79f),r.bits());
    }
    void scatter(){
        for(int i=0;i<17;i++)boulders.push_back(stone(2));
        for(int i=0;i<21;i++)shale.push_back(stone(1));
        for(int i=0;i<16;i++)grit.push_back(stone(0));
        for(int i=0;i<6;i++)drift.push_back(snag());
        cliff(12,7.3f,2.34f,14.f,2.78f,-.18f);
        cliff(67,6.31f,3.47f,24.7f,4.14f,-.35f);
        cliff(117,9.41f,2.4f,11.4f,2.37f,-.18f);
        cliff(173,8.35f,3.8f,12.1f,3.73f,-.21f);
        cliff(253,7.38f,2.4f,13.7f,2.36f,-.08f);
        cliff(315,7.31f,4.1f,19.74f,5.13f,-.38f);
        cliff(350,5.83f,2.8f,13.7f,3.76f,-.42f);
        cliff(411,8.3f,2.78f,12.4f,3.18f,-.24f);
        cliff(483,6.28f,4.41f,27.9f,5.53f,-.35f);
        for(int side:{-1,1}){
            for(int j=0;j<690;j++){
                float z=r(-98,642),u=side*r(5.4f,38.f),h=r(.12f,1.61f);
                if(noise(z*.074f,u*.19f,14)>.67f)continue;
                piece(1,u,z,V(r(.43f,1.29f),r(.4f,.9f),r(.49f,1.3f))*h,r(-.42f,.17f),r()*tau);
            }
            for(int i=0;i<88;i++){
                float u=side*r(6.33f,21.f),z=r(-46,592);
                auto [p,n]=land::surface(u,z);
                if(p.y<road::waterLevel+.27f)continue;
                V d=dir(r(-.83f,.83f)+(r.chance(.5f)?pi:0));
                if(fabsf(u+d.x*4)<4.83f)continue;
                V axis=norm(d-n*dot(n,d));
                s.place(drift[r.idx(drift.size())],p+Y*.07f,alignY(axis,r()*tau)*r(.65f,1.3f));
            }
            for(int i=0;i<18000;i++){
                float u=side*(road::edge-.23f+sq(r())*2.16f),z=r(-75,585);
                float h=r(.006f,.071f)*(fabsf(u)<road::edge?.44f:1.f);
                if(fabsf(u)<road::edge-.019f&&r.chance(.72f))continue;
                piece(0,u,z,V(r(.58f,1.04f),r(.31f,.9f),r(.73f,1.29f))*h,r(-.36f,.23f),r()*tau);
            }
        }
        for(int i=0;i<3720;i++){
            float z=r(-120,695),u=-land::shore(z)+r(-1.05f,1.93f);
            float h=r(.19f,1.21f);
            if(r.chance(.1f))h*=1.93f;
            piece(1,u,z,V(r(.71f,1.37f),r(.44f,1.31f),r(.58f,1.83f))*h,r(-.13f,.28f),r()*tau);
        }
        islet();
        s.stats("stone");
    }
};
}
void makeRocks(Scene& s,int){Stonework stones(s);stones.scatter();}
