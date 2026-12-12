#include "terrain.hpp"

namespace {
// 湖邊只有第一段彎道設護欄，留出第二處的開闊視野。
struct Works{
    Scene& s;
    Rng r{921052};
    Surface strap{IRON,{.154f,.148f,.133f}};
    Surface zinc{IRON,{.347f,.37f,.387f}};
    Surface black{IRON,{.028f,.026f,.022f}};
    Surface steel{IRON,{.27f,.27f,.245f}};
    Surface varnish{WOOD,{.188f,.129f,.086f}};
    explicit Works(Scene& s):s(s){}
    // 橫截面帶斜角的木料，UV 的 v 軸永遠跟著木紋。
    void beam(V a,V b,V axis,float w,float h,float bevel,Surface m){
        V z=norm(b-a),y=norm(cross(z,axis)),x=cross(y,z);
        float length=len(b-a),e=bevel;
        V2 path[]={{-w+e,-h},{w-e,-h},{w,-h+e},{w,h-e},
                   {w-e,h},{-w+e,h},{-w,h-e},{-w,-h+e}};
        V p[8];
        for(int i=0;i<8;i++)p[i]=x*path[i].x+y*path[i].y;
        for(int i=0;i<8;i++){
            int j=(i+1)%8;
            s.quad(a+p[i],a+p[j],b+p[j],b+p[i],m.seed(r.bits()),{len(p[j]-p[i]),length});
            s.face(a,a+p[j],a+p[i],m.vary(.71f));
            s.face(b,b+p[i],b+p[j],m.vary(1.16f));
        }
    }
    void bolt(V p,V normal,float rad){
        s.rod(p,p+normal*.003f,rad*1.65f,strap,20,true);
        s.rod(p+normal*.003f,p+normal*.016f,rad,steel,6,true);
        s.cylinder(p+normal*.016f,p+normal*.019f,rad*.91f,rad*.76f,zinc,6,true);
    }
    void rails(){
        s.begin("cedar rail");
        constexpr int spans=17;
        V last;
        for(int j=0;j<=spans;j++){
            float z=95.34f+j*3.788f;
            float taper=smooth(2.1f,0.f,float(min(j,spans-j)));
            V p=road::at(-4.131f-.583f*taper,z)+Y*(.588f-.616f*taper);
            V x=norm(X-Z*road::slope(z)),fwd=cross(x,Y);
            if(j>0){
                V d=norm(p-last);
                beam(last+d*.003f,p-d*.003f,x,.086f,.134f,.014f,varnish.vary(r(.77f,1.24f)));
                V p0=last-x*.095f,p1=p-x*.095f;
                beam(p0,p1,x,.008f,.103f,.003f,strap);
                for(int k:{-1,1}){
                    V q=k>0?p:last;
                    for(float height:{-.062f,.058f})
                        bolt(q-d*(.124f*k)+x*.085f+Y*height,x,.016f);
                }
            }
            last=p;
            if(j==0||j==spans)continue;
            V center=p-x*.217f;
            float u=road::offset(center.x,center.z);
            V ground=land::surface(u,center.z).p;
            V cap=center+Y*r(.097f,.149f);
            beam(ground-Y*.38f,cap,x,.116f,.121f,.012f,varnish.vary(r(.74f,1.08f)));
            s.box(p-x*.097f,{.006f,.112f,.184f},strap,{x,Y,fwd});
            for(float sign:{-1.f,1.f})bolt(center+sign*fwd*.121f,sign*fwd,.014f);
            if(j%3==0&&j<spans-1){
                s.box(p+x*.09f,{.005f,.039f,.057f},black,{x,Y,fwd});
                s.box(p+x*.096f,{.0019f,.033f,.05f},Surface(MARKER,{.83f,.407f,.033f}),{x,Y,fwd});
            }
        }
        s.finish();
    }
    void post(float u,float z){
        auto [p,n]=land::surface(u,z);
        float a=atanf(road::slope(z))+r(-.08f,.08f);
        V upward=norm(Y+r.disk()*.065f);
        V x=norm(cross(upward,dir(a))),d=cross(x,upward);
        V top=p+upward*r(.745f,.931f);
        beam(p-upward*.18f,top,x,.061f,.055f,.006f,varnish.vary(r(.87f,1.29f)));
        Mat m{x,upward,d};
        for(float sign:{-1.f,1.f}){
            V pt=top-upward*.131f+d*(.0565f*sign);
            s.box(pt,{.046f,.101f,.002f},black,m);
            V color=sign*u<0?V(.745f,.807f,.765f):V(.895f,.373f,.018f);
            s.box(pt+d*(.003f*sign),{.033f,.073f,.0019f},Surface(MARKER,color),m);
            for(float j:{-1.f,1.f})s.rod(pt+upward*(.087f*j),pt+upward*(.087f*j)+d*(.007f*sign),.005f,zinc,6,true);
        }
    }
    void markers(){
        s.begin("reflector posts");
        for(float z:{-26.f,16.3f,46.14f,73.34f,102.2f,165.37f,194.34f,225.43f,
                     248.11f,301.37f,329.93f,357.34f,387.15f,418.72f,451.f,482.14f,521.7f})
            post(r(4.124f,4.36f),z);
        for(float z:{-39.f,4.27f,32.68f,61.47f,89.42f,175.47f,203.1f,231.39f,
                     260.6f,293.48f,321.27f,349.38f,380.67f,409.33f,439.38f,470.1f,501.7f,533.91f})
            post(-r(4.134f,4.378f),z);
        s.finish();
    }
    void curveSign(float u,float z){
        s.begin("curve sign");
        auto [ground,n]=land::surface(u,z);
        float angle=atanf(road::slope(z))+.032f;
        Mat m=heading(angle)*turn(Z,-.017f)*turn(X,.013f);
        V x=m.x,y=m.y,d=m.z;
        float h=1.84f;
        V p=ground+y*h;
        // 鍍鋅槽鋼和底座
        s.box(ground+y*(h*.5f),{.038f,h*.5f+.276f,.0042f},zinc,m);
        for(float side:{-1.f,1.f})s.box(ground+y*(h*.5f)+d*.019f+x*(side*.035f),{.004f,h*.5f+.276f,.023f},strap,m);
        for(int i=0;i<32;i++){
            V root=ground+y*(.106f+.0392f*i);
            s.rod(root,root-d*.005f,.0071f,black,9,true);
        }
        // 圓角的菱形牌面與背板
        V center=p-d*.012f;
        constexpr float w=.34f,corner=.037f;
        vector<V> path;
        for(int j=0;j<4;j++){
            float b=j*pi*.5f;
            V move=(x*cosf(b)+y*sinf(b))*((w-corner)*sqrtf(2.f));
            for(int k=0;k<=8;k++){
                float a=b+(k/8.f-.5f)*.5f*pi;
                path.push_back(move+(x*cosf(a)+y*sinf(a))*corner);
            }
        }
        auto faceUV=[&](V v){return V2(dot(x,v),dot(y,v));};
        Surface ochre(SIGN,{.702f,.363f,.015f});
        for(uint i=0;i<path.size();i++){
            V a=path[i],b=path[(i+1)%path.size()];
            uint k=s.vcount();
            s.vert(center,-d,{0,0},ochre);
            s.vert(center+b,-d,faceUV(b),ochre);
            s.vert(center+a,-d,faceUV(a),ochre);
            s.tri(k,k+1,k+2);
            V back=center+d*.006f;
            s.quad(center+a,center+b,back+b,back+a,zinc);
            s.face(back,back+a,back+b,zinc);
        }
        for(float i:{1.f,-1.f}){
            V q=center+y*(i*.346f);
            bolt(q,-d,.008f);
            s.box(p+y*(i*.346f)+.028f*d,{.124f,.022f,.009f},strap,m);
            bolt(p+y*(i*.346f)+.037f*d,d,.01f);
        }
        s.finish();
    }
};
}
void makeRoadworks(Scene& s){
    Works road{s};
    road.rails();
    road.markers();
    road.curveSign(4.414f,278.28f);
}
