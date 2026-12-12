#include "route.hpp"
namespace {
const Surface black(CAR_MATTE,V(.014f)),rubber(VINYL,{.019f,.021f,.023f}),trim(ALLOY,{.267f,.271f,.276f});
const Surface hide(LEATHER,{.038f,.032f,.028f}),dash(VINYL,{.027f,.03f,.031f}),bright(CHROME,{.66f,.66f,.646f});
const Surface linen(LINER,{.091f,.082f,.071f}),body(BONNET,{.023f,.047f,.055f}),window(GLASS,V(1));
const Surface thread(THREAD,{.248f,.154f,.081f}),piano(RIM,{.012f,.012f,.013f});
const Surface litWhite(LIGHT,{.78f,.832f,.79f}),litAmber(LIGHT,{.99f,.237f,.026f});
struct Coach{
    Scene& s;
    explicit Coach(Scene& scene):s(scene){}
    // 帶圓角及倒角的框體，局部 -Z 為正面
    void plate(V o,Mat m,float ww,float hh,float radius,float depth,float edge,Surface front,Surface side,int steps=10){
        float w=ww*.5f,h=hh*.5f,r=std::min({w,h,radius});
        edge=std::min({r*.99f,edge,depth});
        struct Ring{float inset,z,axis;};
        vector<Ring> rings={{edge,0,0}};
        if(edge>.000005f)for(int k=1;k<=4;k++){
            float a=pi*.125f*k;
            rings.push_back({edge*(1.f-sinf(a)),edge*(1.f-cosf(a)),a});
        }
        if(depth>edge+.000001f)rings.push_back({0,depth,.5f*pi});
        uint first=s.vcount();
        int n=(steps+1)*4;
        for(auto ring:rings)for(int j=0;j<4;j++){
            V c={(j==1||j==2?-1.f:1.f)*(w-r),(j>1?-1.f:1.f)*(h-r),0};
            for(int i=0;i<=steps;i++){
                float a=(j+float(i)/steps)*.5f*pi;
                V d=V(cosf(a),sinf(a),0);
                V p=c+d*(r-ring.inset)+Z*ring.z;
                V normal=m*(d*sinf(ring.axis)-Z*cosf(ring.axis));
                s.vert(o+m*p,normal,{p.x/ww+.5f,p.y/hh+.5f},side);
            }
        }
        auto rim=[&](int i,int j){return first+(i%n)+n*j;};
        for(int j=1;j<(int)rings.size();j++)for(int i=0;i<n;i++)
            s.quad(rim(i,j-1),rim(i+1,j-1),rim(i+1,j),rim(i,j));
        for(int j=0;j<=1;j++){
            uint mid=s.vert(o+m.z*(depth*j),m.z*(j?1.f:-1.f),{.5f,.5f},j?side:front);
            for(int i=0;i<n;i++){
                auto v=s.vertices[rim(i,j?int(rings.size()-1):0)];
                s.vert(v.p,m.z*(j?1.f:-1.f),v.uv,j?side:front);
            }
            for(int i=0;i<n;i++)s.tri(mid,mid+1+i,mid+1+(i+1)%n);
        }
    }
    void rounded(V p,Mat m,float w,float h,float r,float thick,Surface mat){
        plate(p,m,w,h,r,thick,min(r*.57f,thick*.52f),mat,mat);
    }
    void ring(V c,V u,V v,float radius,float thickness,Surface mat,int n=96){
        s.strand([&](float t){return c+(u*cosf(t*tau)+v*sinf(t*tau))*radius;},n,thickness,mat,10,true);
    }
    static V glass(float a,float b){
        float x=(a*2-1);
        return {x*(.873f-.122f*b),.865f+.636f*b+.019f*(1-x*x)+.011f*sinf(pi*b),
            1.091f-.548f*b-x*x*(.286f-.055f*b)+.021f*sinf(b*pi)};
    }
    void glazing(){
        s.begin("windscreen");
        s.patch(84,32,window,glass);
        s.finish(GLASS_MASK);
        s.begin("side lights");
        for(int j=0;j<2;j++)s.patch(32,20,Surface(SIDEGLASS,V(1)),[j](float a,float t){
            V b=glass(float(j),t)+Z*.005f;
            V back={(j?1.f:-1.f)*(.862f-.128f*t),b.y,-.693f};
            return mix(back,b,a);
        });
        s.finish(GLASS_MASK);
        s.begin("heated backlight");
        s.patch(46,17,Surface(REARGLASS,V(1)),[](float u,float t){
            float x=u*2-1;
            return V(x*(.754f-.059f*t),.969f+t*.532f,-2.264f+t*.56f+x*x*.114f);
        });
        s.finish(GLASS_MASK);
    }
    void structure(){
        s.begin("greenhouse");
        for(int i=0;i<2;i++){
            float a=float(i),sign=i?1.f:-1.f;
            auto edge=[&](float t){return glass(a,t);};
            // A 柱的織物包覆、擋風玻璃膠條與側窗封條
            auto pillar=[&](float u,float t){
                V c=edge(t)+V(-sign*.003f,0,-.018f);
                V width=norm(V(sign*.89f,.4f,.41f));
                V radial=norm(V(-sign*.52f,.62f,.64f));
                float radius=.031f+.0134f*powf(1-t,4.f)+.009f*powf(t,7.f);
                return c+width*(radius*cosf(u*tau))+radial*((.029f+.005f*t)*sinf(u*tau));
            };
            s.patch(44,40,linen,pillar);
            s.strand([&](float t){return edge(t)-V(sign*.026f,-.007f,.003f);},48,.0067f,rubber,12);
            s.strand([&](float t){return edge(t)+V(sign*.009f,-.008f,-.043f);},48,.014f,rubber,14);
            s.strand([&](float t){return edge(t)+V(sign*.016f,-.011f,-.055f);},48,.0061f,piano,12);
            s.strand([&](float t){return edge(t)+V(.016f*sign,-.011f,-.061f);},48,.0023f,trim,8);
            s.strand([&](float t){return pillar(.39f,t);},58,.00115f,black,8);
            s.strand([&](float t){return pillar(.414f,t);},58,.00099f,dash,7);
            s.rod(edge(0)+V(-sign*.024f,-.11f,-.025f),edge(.095f)-Z*.02f,.069f,black,16);
            V door={sign*.836f,.731f,-.09f};
            s.box(door,{.055f,.168f,.94f},hide);
            s.rod({sign*.807f,.882f,-.94f},{sign*.807f,.882f,.754f},.032f,dash,20);
            s.rod({sign*.84f,.903f,-1.03f},{sign*.84f,.903f,.804f},.009f,rubber,12);
            s.rod({sign*.851f,.912f,-1.03f},{sign*.851f,.912f,.82f},.0036f,trim,9);
            s.box({sign*.782f,1.18f,-.687f},{.083f,.359f,.071f},black);
            s.box({sign*.756f,1.17f,-1.5f},{.113f,.37f,.113f},linen);
            s.box({sign*.77f,.68f,-1.24f},{.091f,.247f,.634f},hide);
        }
        s.strand([&](float t){return glass(t,1.f)-Y*.016f-Z*.028f;},64,.036f,linen,16);
        s.strand([&](float t){return glass(t,.954f)-Z*.008f;},64,.008f,rubber,10);
        s.box({0,1.548f,-.69f},{.786f,.051f,1.08f},linen);
        for(int j=0;j<2;j++){
            float x=j?.405f:-.405f;
            rounded({x,1.482f,.155f},turn(X,-pi*.5f),.423f,.172f,.028f,.02f,linen);
        }
        // 後擋、行李架、座椅和頭枕都會出現在車內鏡的反射中
        s.box({0,.84f,-1.68f},{.86f,.104f,.22f},black);
        s.box({0,.933f,-1.61f},{.74f,.041f,.237f},dash);
        s.box({0,1.515f,-1.703f},{.783f,.042f,.149f},linen);
        for(int side:{-1,1}){
            float x=.418f*side;
            rounded({x,.773f,-.376f},turn(X,-.164f),.485f,.797f,.098f,.164f,hide);
            rounded({x,1.216f,-.249f},Mat{},.253f,.209f,.053f,.135f,hide);
            rounded({x,.826f,-1.457f},Mat{},.531f,.367f,.043f,.162f,hide);
            rounded({x,1.038f,-1.413f},Mat{},.244f,.167f,.045f,.118f,hide);
            s.cylinder({x,1.07f,-.21f},{x,1.235f,-.21f},.012f,.012f,trim,12);
        }
        s.box({0,.32f,.014f},{.84f,.11f,1.62f},black);
        s.finish(CABIN_MASK);
    }
    void mirrors(){
        s.begin("interior mirror");
        V mid(.025f,1.44f,.533f);
        V d=norm(mid-road::eye);
        V target(-.014f,1.305f,-3.21f);
        V n=norm(norm(target-mid)-d);
        Mat m=look(-n);
        plate(mid+m.z*.003f,m,.243f,.074f,.017f,.036f,.0061f,black,rubber);
        plate(mid,m,.231f,.064f,.0134f,.006f,.0016f,piano,piano);
        plate(mid-m.z*.0006f,m,.221f,.055f,.011f,.0018f,.00076f,Surface(MIRROR,{.76f,.84f,.86f}),trim);
        s.ellipsoid(mid+m.z*.039f,{.068f,.031f,.019f},rubber,m);
        rounded(mid-m.y*.0414f+m.z*.006f,m,.047f,.012f,.004f,.028f,rubber);
        s.rod(mid+m.z*.038f,mid+V(.004f,.053f,.018f),.0136f,black,16);
        s.ellipsoid(mid+V(.004f,.053f,.018f),{.041f,.013f,.053f},rubber);
        s.ellipsoid(mid-m.y*.032f+m.x*.077f-m.z*.001f,{.00175f,.0014f,.0012f},Surface(LIGHT,{.19f,.368f,.187f}),m,12,6);
        s.finish(CABIN_MASK);
        s.begin("wing mirror");
        V side(-.978f,1.024f,.678f);
        d=norm(side-road::eye);
        n=norm(norm(V(-1.66f,-.46f,-5.8f))-d);
        m=look(-n);
        s.ellipsoid(side+m.z*.074f,{.121f,.072f,.068f},body,m,52,24);
        plate(side+m.z*.011f,m,.224f,.131f,.049f,.069f,.012f,body,body);
        plate(side,m,.221f,.128f,.042f,.033f,.008f,rubber,rubber);
        plate(side-m.z*.001f,m,.2f,.111f,.037f,.005f,.002f,Surface(MIRROR,{.67f,.797f,.835f}).seed(1),piano,18);
        s.rod({-.849f,.926f,.676f},side+m.z*.042f-m.y*.023f,.027f,black,16);
        s.ellipsoid({-.851f,.92f,.692f},{.049f,.073f,.108f},black);
        s.finish(CABIN_MASK);
    }
    static V bonnet(float u,float t){
        float x=u*2.f-1.f;
        float w=.855f+.047f*sinf(pi*t)-.093f*powf(t,8.f);
        float z=1.027f+t*1.345f-.156f*x*x*(1.f-.41f*t);
        float y=.837f-.122f*t-.034f*powf(t,8.f)-.028f*x*x;
        y+=.043f*bell(fabsf(x),.754f+.052f*t,.131f)*sinf(pi*(t*.81f+.018f));
        y-=.081f*powf(fabsf(x),12.f);
        return {w*x,y,z};
    }
    void hood(){
        s.begin("bonnet & wipers");
        s.patch(142,68,body,bonnet);
        for(int j=0;j<2;j++){
            float a=j?.941f:.059f;
            s.strand([a](float t){return bonnet(a,t);},80,.0028f,black,9);
            s.strand([j](float t){return bonnet(j?.822f:.178f,t);},80,.0009f,body,7);
        }
        s.patch(95,12,dash,[](float u,float t){V a=glass(u,0);return mix(a-Y*.03f,bonnet(u,.087f),t);});
        for(int i=0;i<2;i++){
            float a=i?.53f:.136f,b=i?.929f:.504f;
            auto contact=[&](float t){return glass(mix(a,b,t),.014f+.009f*t)+Y*.0035f+Z*.004f;};
            s.strand(contact,56,.0065f,rubber,9);
            s.strand([&](float t){return contact(t)+Y*(.0041f+sinf(pi*t)*.0113f)+Z*.004f;},56,.0053f,black,11);
            V hinge=glass(i?.868f:.472f,.027f)+Z*.051f;
            V joint=contact(.53f)+Y*.018f;
            s.ellipsoid(hinge,{.025f,.017f,.018f},piano);
            s.rod(hinge,joint,.0064f,dash,8,true);
            s.ellipsoid(joint,{.028f,.009f,.011f},black,{},16,8);
        }
        s.finish(CABIN_MASK);
    }
    static V cowl(float u,float t){
        float x=(u-.5f)*1.676f;
        V b=glass(u,0)+V(0,.012f,.002f);
        V a=V(x,.869f+.029f*cosf(x*1.74f)-.018f*x*x,.683f+.098f*bell(x,0,.31f)-.028f*x*x);
        V p=mix(a,b,t)+Y*(.037f*sinf(pi*t)-.014f*t*t);
        // 為整組儀表預留凹槽，避免儀表台上緣切進指針和面盤。
        float ease=1-smooth(.211f,.245f,fabsf(p.x-road::panelBase.x));
        p.y-=.137f*ease*(1-smooth(.8f,.865f,p.z));
        return p;
    }
    void dashTop(){
        s.begin("instrument panel");
        s.patch(224,60,dash,cowl);
        s.patch(96,18,hide,[](float u,float t){
            V b=cowl(u,0);
            return b+V(0,-.257f*t*t,-.047f*sinf(1.96f*t));
        });
        for(float k:{.065f,.079f}){
            s.strand([&](float u){return cowl(u,k);},185,.00089f,black,6);
            for(int i=0;i<244;i++){
                float t=(i+.14f)/244;
                s.rod(cowl(t,k)+Y*.00074f,cowl(t+.00286f,k)+Y*.00074f,.00049f,thread,5);
            }
        }
        for(int j=0;j<2;j++){
            float a=j?.562f:.078f,b=j?.927f:.431f;
            s.patch(74,7,rubber,[&](float u,float t){
                return cowl(mix(a,b,u),mix(.627f,.744f,t))+Y*(.002f+.0017f*sinf(t*pi));
            });
            for(int i=0;i<48;i++){
                float x=mix(a,b,(i+.5f)/48.f);
                V p=cowl(x,.648f),q=cowl(x,.718f);
                s.rod(p+Y*.0038f,q+Y*.0038f,.0033f,Surface(VENT,V(.004f)),6);
            }
            s.strand([&](float u){return cowl(mix(a,b,u),.622f)+Y*.0022f;},58,.0021f,dash,8);
        }
        for(int side:{-1,1}){
            V center=cowl(side>0?.928f:.072f,.226f);
            Mat frame=turn(X,-pi*.491f);
            rounded(center,frame,.145f,.081f,.019f,.008f,piano);
            for(int k=0;k<10;k++){
                float x=(k-4.5f)*.012f;
                s.rod(center+X*x+Y*.006f-Z*.026f,center+X*x+Y*.006f+Z*.026f,.0026f,dash,7);
            }
        }
        // 中控台上方小型揚聲器
        V base=cowl(.53f,.438f);
        s.ellipsoid(base,{.107f,.0063f,.061f},Surface(VENT,V(.018f)),{},54,14);
        for(int i=0;i<36;i++){
            float a=tau*i/36;
            V p=base+X*(.091f*cosf(a))+Z*(.049f*sinf(a));
            s.rod(p+Y*.0035f,base+Y*.0055f,.00101f,rubber,5);
        }
        ring(base+Y*.005f,X,Z*.552f,.098f,.00113f,trim.vary(.69f));
        s.finish(CABIN_MASK);
    }
    void gauge(V p,Mat m,float radius,int purpose){
        V x=m.x,y=m.y,z=m.z;
        s.cylinder(p-z*.001f,p+z*.023f,radius,radius,black,86,true);
        s.cylinder(p-z*.004f,p-z*.001f,radius*.885f,radius*.918f,Surface(DIAL,{.014f,.02f,.023f}).seed(purpose+1),88,true);
        ring(p-z*.0046f,x,y,radius*.985f,.0033f,trim);
        ring(p-z*.0054f,x,y,radius*.934f,.00125f,bright);
        ring(p-z*.0051f,x,y,radius*.886f,.0017f,black);
        ring(p-z*.0049f,x,y,radius*.724f,.00035f,Surface(LIGHT,{.057f,.063f,.058f}));
        ring(p-z*.0051f,x,y,radius*.874f,.00045f,Surface(LIGHT,{.082f,.089f,.091f}));
        int count=purpose==0?80:purpose==1?100:30;
        for(int i=0;i<=count;i++){
            float a=mix(-2.36f,2.36f,float(i)/count);
            V u=x*sinf(a)+y*cosf(a);
            float f=i%10==0?.139f:i%5==0?.1f:.049f;
            Surface c=(purpose==0&&i>=65)?litAmber:litWhite;
            float r=i%10==0?.00103f:i%5==0?.00072f:.00039f;
            s.rod(p+u*(radius*.849f)-z*.0061f,p+u*(radius*(.849f-f))-z*.0061f,
                  r,c.vary(i%5?.72f:.94f),6);
            if(i%10==0&&purpose<2){
                V center=p+u*radius*(purpose?.571f:.574f)-z*.0059f;
                legend(center,m,purpose==0?i/10:i*2,purpose?.00749f:.00992f,c.vary(.87f));
            }
        }
        if(purpose<2){
            s.cylinder(p-z*.0054f,p-z*.0041f,.0272f,.03f,Surface(DIAL,V(.012f)),72,true);
            ring(p-z*.0057f,x,y,.0262f,.00043f,Surface(ALLOY,V(.152f)));
            // 放射狀金屬邊緣和淡色短線，讓暗處維持讀值層次。
            for(int i=-2;i<=2;i++){
                V a=p-y*.033f+x*(i*.005f)-z*.0053f;
                s.rod(a-x*.0016f,a+x*.0016f,.00036f,Surface(LIGHT,{.25f,.258f,.232f}),5);
            }
        }
        s.cylinder(p-z*.013f,p-z*.007f,.007f,.0092f,trim,36,true);
        s.cylinder(p-z*.0136f,p-z*.012f,.0062f,.0067f,piano,36,true);
        if(purpose>=2)pointer(p,m,radius,purpose==2?.137f:-.31f);
    }
    // 在面盤平面上用圓端筆畫刻字，沿用錶盤的實際景深與遮擋。
    void legend(V center,Mat m,int number,float size,Surface ink){
        auto digits=std::to_string(number);
        for(int j=0;j<int(digits.size());j++){
            V p=center+m.x*(.842f*size*(j-.5f*(digits.size()-1)));
            auto plot=[&](float x,float y){return p+(m.x*x+m.y*y)*size;};
            auto draw=[&](std::initializer_list<V2> knots){
                vector<V> points;
                for(auto q:knots)points.push_back(plot(q.x,q.y));
                s.wire(points,size*.071f,ink,6);
            };
            auto arc=[&](float x,float y,float rx,float ry,float from,float to){
                s.strand([&](float w){float a=mix(from,to,w)*deg;
                    return plot(x+rx*cosf(a),y+ry*sinf(a));},16,.071f*size,ink,6);
            };
            switch(digits[j]){
            case '0':
                arc(0,.238f,.273f,.259f,0,180);arc(0,-.238f,.273f,.259f,180,360);
                for(float x:{-.273f,.273f})draw({{x,-.238f},{x,.238f}});
                break;
            case '1':draw({{-.191f,.34f},{.029f,.5f},{.03f,-.504f}});break;
            case '2':
                arc(0,.232f,.279f,.26f,168,-38);
                draw({{.22f,.072f},{-.276f,-.449f},{-.276f,-.493f},{.307f,-.493f}});break;
            case '3':arc(-.026f,.251f,.278f,.245f,157,-94);arc(-.026f,-.244f,.294f,.255f,96,-159);break;
            case '4':
                draw({{.131f,-.506f},{.131f,.49f},{.086f,.49f},{-.31f,-.18f},{.3f,-.18f}});break;
            case '5':
                draw({{.264f,.487f},{-.198f,.487f},{-.238f,.031f}});
                arc(0,-.187f,.28f,.301f,144,-153);break;
            case '6':arc(0,-.2f,.273f,.296f,0,360);draw({{-.269f,-.182f},{-.216f,.029f},{.077f,.505f}});break;
            case '7':draw({{-.288f,.49f},{.286f,.49f},{-.096f,-.515f}});break;
            case '8':arc(0,.25f,.25f,.24f,0,360);arc(0,-.247f,.281f,.252f,0,360);break;
            case '9':arc(0,.211f,.27f,.288f,0,360);draw({{.268f,.183f},{.196f,-.036f},{-.095f,-.517f}});break;
            }
        }
    }
    void pointer(V p,Mat m,float radius,float phi){
        V x=m.x,y=m.y,z=m.z;
        V d=x*sinf(phi)+y*cosf(phi),u=x*cosf(phi)-y*sinf(phi);
        V a=p-z*.009f;
        s.quad(a+u*.0022f-d*.011f,a+u*.00071f+d*radius*.789f,a-u*.00071f+d*radius*.789f,a-u*.0022f-d*.011f,
               Surface(LIGHT,{1.f,.131f,.018f}));
        s.cylinder(a-z*.0002f,a-z*.0002f+d*radius*.796f,.00089f,.00033f,Surface(LIGHT,{1.f,.526f,.162f}),6);
    }
    void cluster(){
        s.begin("instrument binnacle");
        V o=road::panelBase;
        Mat m=turn(X,road::dialTilt);
        auto lip=[&](float u,float t){
            float phi=(u-.5f)*pi*1.122f;
            float w=.253f-.033f*t;
            float x=w*sinf(phi);
            float y=.149f*cosf(phi)*(1.f-.29f*t*t);
            float z=-.034f+.302f*t-.031f*cosf(phi)*cosf(phi);
            return o+m*V(x,y,z)+V(0,-.082f*t*t,0);
        };
        s.patch(103,48,hide,lip);
        s.patch(103,14,black,[&](float u,float t){
            V x=lip(u,.018f+.52f*t);
            return x+V(0,-.009f,.004f);
        });
        s.strand([&](float u){return lip(u,0);},118,.0062f,hide,12);
        s.strand([&](float u){return lip(u,0)-m.y*.0064f;},118,.0012f,trim,9);
        for(int j=0;j<95;j++){
            float x=j/95.f;
            s.rod(lip(x,.063f)+Y*.0006f,lip(x+.0073f,.063f)+Y*.0006f,.00059f,thread,6);
        }
        V mid=o+m.z*.046f;
        rounded(mid,m,.457f,.192f,.077f,.027f,black);
        for(int i=0;i<2;i++)gauge(road::dialCenter(i),m,.077f,i);
        gauge(mid-m.x*.187f,m,.039f,2);gauge(mid+m.x*.187f,m,.039f,3);
        s.finish(CABIN_MASK);
        for(int i=0;i<2;i++){
            s.begin(i?"speed hand":"tachometer hand");
            pointer({},Mat{},.077f,0);
            s.finish(CABIN_MASK,road::dialCenter(i),m);
        }
    }
    void steering(){
        s.begin("steering wheel");
        V center=road::wheelPivot;
        Mat m=turn(X,road::wheelTilt);
        float radius=.181f;
        auto grip=[&](float a,float b){
            float t=a*tau,phi=b*tau;
            float rad=.0192f+.0041f*bell(fabsf(cosf(t)),.94f,.086f);
            V v=m.x*sinf(t)+m.y*cosf(t);
            return center+v*(radius+cosf(phi)*rad)+m.z*(sinf(phi)*rad*1.12f);
        };
        s.patch(228,42,Surface(WHEEL,{.029f,.023f,.018f}),grip);
        for(float b:{.567f,.592f}){
            s.strand([&](float u){return grip(u,b);},234,.00084f,black,6,true);
        }
        for(int j=0;j<169;j++){
            float a=j/169.f;
            V x=grip(a,.556f),y=grip(a+.0028f,.605f),z=grip(a+.0057f,.556f);
            s.rod(x,y,.00062f,thread,5);s.rod(y,z,.00062f,thread,5);
        }
        // 輪圈內的金屬鑲邊
        s.strand([&](float u){return grip(u,.633f);},250,.00119f,Surface(ALLOY,{.14f,.109f,.063f}),8,true);
        for(int side:{-1,1}){
            V p=center+m.x*(radius*.59f*side)-m.y*.025f;
            Mat q=m*turn(Z,-side*.084f);
            rounded(p,q,.132f,.048f,.018f,.036f,dash);
            rounded(p-m.z*.002f,q,.119f,.034f,.01f,.014f,trim);
        }
        rounded(center-m.z*.018f,m,.166f,.122f,.055f,.077f,hide);
        s.cylinder(center+m.z*.02f,center+m.z*.291f,.041f,.073f,rubber,22,true);
        s.finish(CABIN_MASK);
    }
    void create(){
        glazing();structure();mirrors();hood();dashTop();cluster();steering();
        s.stats("car");
    }
};
}
void makeCabin(Scene& s,int){Coach car(s);car.create();}
