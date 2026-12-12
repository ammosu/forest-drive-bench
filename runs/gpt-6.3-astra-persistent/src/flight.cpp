#include "botany.hpp"
namespace {
// 雁群的身體、左右上臂及初級飛羽使用不同剛體。地方座標中 +Z 是前方。
struct Goose{
    Scene& s;
    int torso,inner[2],outer[2];
    Surface down{BIRD,{.233f,.198f,.139f}},quill{BIRD,{.041f,.037f,.035f}};
    Surface throat{BIRD,{.015f,.013f,.018f}},white{BIRD,{.73f,.713f,.632f}};
    explicit Goose(Scene& sc):s(sc){
        s.begin("wild goose");
        s.ellipsoid({0,0,0},{.113f,.113f,.308f},down,{},21,11);
        s.ellipsoid({0,.05f,-.023f},{.116f,.086f,.29f},down.vary(.62f),{},21,9);
        s.ellipsoid({0,-.016f,-.221f},{.083f,.064f,.139f},white);
        s.sweep({{0,.026f,.166f},{0,.051f,.286f},{0,.068f,.384f},{0,.071f,.509f},{0,.107f,.59f}},
                {.073f,.052f,.034f,.031f,.033f},throat,12);
        s.ellipsoid({0,.118f,.616f},{.045f,.051f,.069f},throat);
        for(float side:{-1.f,1.f}){
            s.ellipsoid({side*.035f,.099f,.613f},{.013f,.019f,.04f},white,{},14,7);
            s.rod({side*.039f,-.063f,-.146f},{side*.043f,-.054f,-.316f},.008f,quill,8);
        }
        s.cylinder({0,.114f,.661f},{0,.102f,.741f},.024f,.008f,throat,8,true);
        for(int i=-5;i<=5;i++){
            V p(.016f*i,.018f,-.229f);
            flora::leaf(s,p,{i*.006f,-.026f,-.196f+sq(i*.022f)},X*.022f,Y,quill,.07f);
        }
        torso=s.end();
        for(int j=0;j<2;j++){
            float sign=j?1.f:-1.f;
            s.begin("goose inner wing");
            auto airfoil=[&](float u,float v){
                float w=sin(v*pi);
                return V(u*sign*.486f,.039f*w+.056f*u*(1-u),.076f*u+.071f*sinf(u*pi)+(.269f+.077f*sinf(u*pi))*(v-.5f));
            };
            s.patch(14,10,down.vary(.55f),airfoil);
            for(int k=0;k<=13;k++){
                float t=k/13.f;
                V p=airfoil(t,.259f);
                flora::leaf(s,p,V(.057f*sign,-.027f,-.19f+.023f*t),X*.036f,Y,quill.vary(1.51f),.079f);
            }
            inner[j]=s.end();
            s.begin("goose primaries");
            s.patch(17,8,quill.vary(1.64f),[=](float u,float v){
                V p(sign*.475f*u,.025f*sinf(pi*v)-.061f*sq(u),-.091f*u-.114f*sq(u));
                return p+Z*((v-.5f)*.27f*(1-.96f*u*u));
            });
            for(int k=0;k<=10;k++){
                float t=k/10.f;
                V p{sign*(.72f-t*.126f)*.48f*t,.011f-.025f*t,-.087f*sq(t)};
                V d{sign*(.111f+.276f*t),-.045f-.053f*sq(t),-.255f+.135f*t*t};
                p.x*=.58f;
                V w=norm(cross(Y,d))*(.038f-.017f*t);
                flora::leaf(s,p,d,w,norm(Y+.28f*Z),quill.vary(1.42f-.53f*t),.161f);
            }
            outer[j]=s.end();
        }
    }
    void flight(int id,float back,float across,float altitude,float size){
        Rng r(3192+id*354);
        float shift=r(0,6.28f),freq=r(3.19f,3.67f);
        float onset=r(1.18f,1.86f);
        float lag=r(.094f,.246f);
        for(int part=0;part<5;part++){
            int j=(part-1)%2;
            int mesh=part==0?torso:part<=2?inner[j]:outer[j];
            s.animate(mesh,[=](float t,V& p,Mat& m){
                float a=t-38.49f;
                float coast=.5f+.5f*sinf(onset*.97f*a+shift*.58f+back*.14f);
                float power=.152f+.848f*smooth(.18f,.61f,coast);
                float beat=tau*freq*a+shift+.37f*sinf(1.1f*a+shift);
                float flap=power*(.787f*sinf(beat)+.126f*sinf(2*beat-.34f));
                float elbow=power*(.469f*sinf(beat-lag-1.19f)-.259f);
                float roll=.067f*sinf(.91f*a+shift)+.097f*sinf(a*.764f+back*.066f);
                float height=22.82f+altitude+.453f*sinf(.637f*a+shift)+.094f*cosf(beat+.43f)*power;
                height+=max(0.f,-a-4.f)*3.47f;
                V centre(-164.2f-12.64f*a,height,569.7f+10.4f*a);
                float heading0=atan2f(-12.64f,10.4f);
                Mat travel=heading(heading0+.037f*sinf(.47f*a));
                p=centre+travel*V(across+.47f*sinf(.737f*a+shift),0,-back+.234f*cosf(a+shift));
                m=travel*turn(Z,roll)*turn(X,-.071f+.037f*power*sinf(beat-.7f));
                if(part){
                    float side=j?1.f:-1.f;
                    p+=m*(size*V(side*.073f,.059f,.053f));
                    m=m*turn(Z,side*(.164f+flap))*turn(X,.072f-.179f*power*cosf(beat));
                    if(part>2){
                        p+=m*(size*V(side*.486f,0,.076f));
                        m=m*turn(Z,side*(elbow-.015f))*turn(X,-.164f*power*cosf(beat-lag));
                    }
                }
                m=m*size;
                return true;
            });
        }
    }
    void flock(){
        flight(0,0,0,.9f,1.13f);
        flight(1,3.67f,3.9f,.71f,1.01f);
        flight(2,7.03f,7.33f,-.57f,1.136f);
        flight(3,11.63f,11.57f,-1.6f,1.03f);
        flight(4,3.73f,-5.17f,.72f,1.09f);
        flight(5,7.4f,-9.49f,.32f,1.064f);
        flight(6,10.04f,-13.5f,.53f,.978f);
        flight(7,14.22f,-20.36f,.08f,1.091f);
    }
};

struct Shed{
    Scene& s;
    Rng r{7722251};
    int count=0;
    explicit Shed(Scene& sc):s(sc){}
    int blade(float width,float length,bool fiery){
        s.begin("drifting maple");
        float curve=r(.15f,.52f),warp=r(-.184f,.31f);
        V leaf=fiery?mix(V(.724f,.163f,.014f),V(.597f,.038f,.004f),r()):
                       mix(V(.727f,.477f,.043f),V(.684f,.253f,.011f),r());
        Surface mat=Surface(LEAF,leaf,.958f).seed(r.bits());
        auto vertex=[&](float w,float h,float value){
            V p=V(w*width,(curve*w*w+warp*h*h+.066f*w*h)*width,h*length);
            V n=norm(V(-2*curve*w-.066f*h,1,(-2*warp*h-.066f*w)*width/length));
            return s.vert(p,n,{.5f*(w+1),h+.426f},mat.vary(value));
        };
        // 五裂掌形，邊緣細鋸齒和主脈的彎曲分開計算。
        vector<V2> edge={{0,-.376f},{.208f,-.406f},{.132f,-.326f},{.694f,-.36f},
            {.527f,-.268f},{1.01f,-.203f},{.693f,-.121f},{.736f,-.094f},{.472f,-.093f},
            {.788f,.056f},{.653f,.073f},{.981f,.314f},{.626f,.251f},{.661f,.317f},
            {.284f,.167f},{.407f,.371f},{.24f,.331f},{0,.602f}};
        uint mid=vertex(0,-.114f,.982f);
        for(int side:{-1,1}){
            uint k=s.vcount();
            for(auto a:edge)vertex(a.x*side*r(.94f,1.04f),a.y,r(.691f,1.18f));
            for(unsigned int i=1;i<edge.size();i++)s.tri(mid,k+i-1,k+i);
        }
        V stem=s.vertices[mid+1].p;
        s.cylinder(stem-Z*(length*.27f)-Y*.003f,stem,.00061f,.00117f,Surface(TWIG,{.205f,.056f,.01f}),6);
        s.cylinder(stem+Y*.0006f,{0,0,.395f*length},.00085f,.00012f,Surface(LEAF,leaf*1.21f),4);
        return s.end();
    }
    void drop(float z,float u,float altitude,bool red,bool featured=false){
        // 以車子接近前的某一時刻作定位，把整條積分過的軌跡平移到枝下。
        float t0=z/11.61f;
        for(int i=0;i<4;i++)t0+=(z-road::coordinate(t0))/11.7f;
        constexpr int rate=180,lead=rate*4,steps=rate*10;
        float phase=r()*tau,flip=r(.52f,1.26f),frequency=r(5.1f,10.32f);
        float spin=r(.97f,3.71f)*(r.chance(.5f)?-1:1);
        bool tumbler=r.chance(.391f);
        float k=r(7.74f,12.49f);
        float wind=r(-.74f,.39f);
        auto pose=[=](float t){
            float a=t*frequency+phase+.46f*sinf(t*2.58f);
            float h=spin*t+phase+.37f*cosf(t*4.6f);
            float b=(tumbler?.497f*a:.29f)+flip*sinf(a);
            float c=.577f*cosf(a*.693f+phase)+.19f*sinf(1.67f*a);
            return heading(h)*turn(Z,b)*turn(X,c);
        };
        float epoch=t0-.231f-float(lead)/rate;
        V root{},velocity=r.unit()*.247f;
        vector<V> p(steps);
        for(int i=0;i<steps;i++){
            p[i]=root;
            float t=epoch+i/float(rate);
            V n=pose(t).y;
            V air(wind+.531f*sinf(1.791f*t+.219f*z)+.33f*n2(root.z*.41f,t*1.37f,41),
                  .24f*cosf(2.34f*t+phase)+.128f*n2(root.y*.69f,t*1.17f,694),
                  .153f+.489f*sinf(t*1.742f+phase));
            V v=air-velocity;
            float vn=dot(v,n);
            V accel=-9.8066f*Y+n*(k*vn*fabsf(vn))+v*(1.078f*len(v));
            velocity+=accel/float(rate);
            root+=velocity/float(rate);
        }
        V at=road::at(u,z)+Y*altitude;
        V shift=at-p[lead];
        int landAt=steps-1;
        V groundN=Y;
        V trail;
        for(int i=0;i<steps;i++){
            float t=epoch+float(i)/rate;
            float carZ=road::coordinate(t);
            V path=road::axis(carZ);
            V rel=heading(-atanf(road::slope(carZ)))*(p[i]+shift+trail-path);
            float nose=bell(rel.z,2.62f,2.48f)*bell(rel.x,0.f,2.12f)*bell(rel.y,.95f,1.53f);
            float wake=bell(rel.z,-2.971f,1.65f)*bell(rel.x,0,2.4f)*bell(rel.y,.55f,1.37f);
            V push=V(2.31f*tanhf(rel.x*2.11f),.53f,.83f)*nose;
            push+=wake*V(-.63f*tanhf(rel.x*1.51f),.23f*sinf(11.f*t+phase),.27f);
            trail+=heading(atanf(road::slope(carZ)))*push/float(rate);
            p[i]+=shift+trail;
            float l=road::offset(p[i].x,p[i].z);
            float hh=p[i].y-road::asphalt(l,p[i].z);
            if(hh<.163f||fabsf(l)>3.72f){
                auto surface=land::surface(l,p[i].z);
                if(p[i].y<surface.p.y+.026f){
                    p[i]=surface.p+.004f*surface.n;
                    landAt=i;groundN=surface.n;break;
                }
            }
        }
        p.resize(landAt+1);
        float size=r(.079f,.154f)*(featured?1.152f:1.f);
        int id=blade(size*r(.426f,.639f),size,red);
        float hitTime=epoch+landAt/float(rate);
        float start=epoch,fade=.316f;
        Mat floorPose=alignY(groundN,r()*tau);
        s.animate(id,[=,track=std::move(p)](float t,V& pos,Mat& transform){
            if(t<=start){pos=track[0];return false;}
            float f=min((t-epoch)*rate,float(landAt));
            int i=min(landAt,int(f));
            pos=mix(track[i],track[min(i+1,landAt)],f-i);
            float size=max(.0002f,smooth(start,start+fade,t));
            Mat axis=pose(min(t,hitTime));
            float lay=smooth(hitTime-.195f,hitTime+.067f,t);
            V up=norm(mix(axis.y,floorPose.y*(dot(pose(hitTime-.098f).y,groundN)<0?-1.f:1.f),lay));
            V fwd=norm(axis.z-up*dot(axis.z,up));
            transform=Mat{cross(up,fwd),up,fwd}*size;
            return true;
        });
        count++;
    }
    void swirl(){
        drop(44.53f,-.21f,1.13f,true,true);
        drop(48.8f,2.24f,3.29f,false,true);
        drop(51.1f,3.52f,.83f,true);
        drop(54.4f,-1.2f,2.89f,false);
        drop(162.34f,3.54f,.53f,false);
        drop(219.61f,-1.01f,1.62f,false);
        drop(239.88f,3.33f,1.87f,true);
        drop(258.24f,3.34f,2.47f,true);
        drop(262.31f,-2.56f,1.05f,true);
        drop(264.06f,.07f,1.81f,false,true);
        drop(265.49f,3.63f,.72f,true,true);
        drop(269.8f,1.19f,2.76f,true,true);
        drop(271.97f,-.51f,1.81f,false);
        drop(277.48f,2.63f,2.78f,true);
        drop(279.2f,3.38f,.58f,false);
        drop(317.44f,3.33f,1.44f,false);
        drop(332.86f,-.74f,1.09f,true,true);
        drop(343.24f,3.61f,1.86f,false);
        for(int i=0;i<18;i++){
            float z=i<5?47.6f:i<14?268.6f:331.42f;
            float u=r.chance(.41f)?r(-3.61f,.02f):r(.27f,4.6f);
            drop(z+r.g()*4.11f,u,r(2.9f,5.6f),r.chance(.6f));
        }
    }
};
}
void makeFlight(Scene& s){
    Goose(s).flock();
    Shed(s).swirl();
    s.stats("flight");
}
