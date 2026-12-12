#include "botany.hpp"
namespace flora {
struct GroundCover{
    Scene& s;
    Rng r{32913};
    vector<int> grass[4],brush[4],fern,plumes;
    explicit GroundCover(Scene& scene):s(scene){}
    void blade(V base,V height,V offset,V side,float width,V color,int n,float droop){
        uint k=s.vcount();
        V u=side;
        for(int i=0;i<n;i++){
            float t=float(i)/n;
            V a=base+height*t+(offset-Y*droop)*(t*t);
            V norm0=norm(cross(u,height+(offset-Y*droop)*(2*t)));
            V w=u*(width*(1-.75f*t*t));
            Surface c(GRASS,color*(.52f+.48f*t),.19f+.77f*t);
            s.vert(a+w,norm0,{0,t},c);s.vert(a-w,norm0,{1,t},c);
            if(i)s.quad(k-2,k-1,k+1,k);
            k+=2;
            u=rot(u,Y,.23f);
        }
        s.vert(base+height+offset-Y*droop,norm(cross(u,height+offset*2)),{.5f,1},Surface(GRASS,color,1));
        s.tri(k-2,k-1,k);
    }
    int tuft(int kind){
        s.begin("sedge");
        bool meadow=kind==3,dry=kind==1,coarse=kind==2;
        int tufts=meadow?31:coarse?5:1;
        for(int j=0;j<tufts;j++){
            V center=r.disk()*(meadow?1.35f:coarse?.39f:.045f);
            float h=meadow?r(.18f,.54f):coarse?r(.25f,.59f):dry?r(.28f,.57f):r(.16f,.38f);
            int n=meadow?r.count(10,27):coarse?r.count(38,71):r.count(54,124);
            V baseColor=(dry?mix(V(.287f,.171f,.043f),V(.57f,.366f,.092f),r()):
                 mix(V(.067f,.134f,.035f),V(.274f,.244f,.053f),r()))*r(.79f,1.03f);
            V wind=dir(.73f)*r(.011f,.061f);
            for(int i=0;i<n;i++){
                V d=dir(i*2.39996f+.4f*r.s());
                float t=r(),height=h*r(.61f,1.32f);
                float radial=(.1f+.87f*t)*r(.69f,1.1f);
                V p=center+d*(radial*(coarse?.123f:.093f))-Y*(meadow?.103f:coarse?.059f:.031f);
                V v=Y*height+d*(radial*height*.28f);
                V bend=d*(height*radial*.69f)+wind;
                V col=baseColor*V(r(.73f,1.34f),r(.79f,1.22f),r(.77f,1.37f));
                if(r.chance(.136f))col=V(.38f,.217f,.072f)*r(.61f,1.1f);
                V side=rot(cross(Y,d),Y,r(-1.2f,1.2f));
                float w=r(.0026f,.0067f)*(meadow?2.3f:coarse?1.34f:1);
                float fall=height*(.071f+radial*radial*r(.47f,.97f));
                blade(p,v,bend,side,w,col,meadow?1:coarse?2:3,fall);
            }
        }
        return s.end();
    }
    int spikes(){
        s.begin("seed heads");
        for(int j=0;j<r.count(13,27);j++){
            V p=r.disk()*.21f-Y*.05f;
            V side=dir(tau*r()),b=side*r(.041f,.29f)+X*.052f;
            float h=r(.34f,.89f);
            V a=p+Y*(h*.51f)+b*.255f,c=p+Y*(h*.88f)+b*.77f,t=p+Y*h+b;
            V stem=V(.29f,.23f,.064f)*r(.63f,1.25f);
            branch(s,{{p,.0027f},{a,.0022f},{c,.0018f},{t,.0013f}},Surface(GRASS,stem),3);
            V axis=norm(t-c);
            for(int i=0;i<17;i++){
                float f=(i+r())/17.f;
                V q=mix(c,t,f)+Y*.016f;
                V d=dir(i*2.39996f);
                V w=cross(d,Y)*r(.0014f,.0039f);
                V col=mix(V(.33f,.173f,.044f),V(.64f,.483f,.211f),r());
                needle(s,q,(axis+d*(.88f-.5f*f))*r(.023f,.058f),w,norm(axis+d),Surface(FLOWER,col));
            }
            for(int i=0;i<3;i++){
                V q=mix(p,a,r(.06f,1.f));
                V d=dir(i*2.39f);
                blade(q,Y*.17f,d*.13f,cross(Y,d),.005f,stem,3,.154f);
            }
        }
        return s.end();
    }
    int bracken(){
        s.begin("fern");
        V base=mix(V(.074f,.145f,.039f),V(.229f,.224f,.061f),r());
        int m=r.count(9,17);
        for(int j=0;j<m;j++){
            float f=float(j)/m;
            V d=dir(j*2.39996f),u=cross(Y,d);
            V a=d*r(.01f,.085f)-Y*.035f;
            V b=Y*(r(.49f,.78f)-f*.16f);
            V v=d*r(.29f,.73f)-Y*(.08f+.39f*f);
            V leafColor=base*r(.68f,1.25f);
            vector<Shoot> nodes;
            for(int k=0;k<=6;k++){float t=k/6.f;nodes.push_back({a+b*t+v*(t*t),.004f-.0029f*t});}
            branch(s,nodes,Surface(GRASS,base),4);
            for(int i=0;i<20;i++){
                float t=.14f+.85f*i/20;
                V p=a+b*t+v*(t*t);
                V w=norm(b+v*(2*t)),n=norm(cross(w,u));
                float width=powf(sinf(t*pi),.79f)*r(.082f,.146f);
                for(int side:{-1,1}){
                    V axis=(u*float(side)+w*r(.22f,.8f)+n*r(-.2f,.09f))*width;
                    leaf(s,p,axis,w*(.006f+width*.079f),n,Surface(LEAF,leafColor*r(.79f,1.18f),.63f+.34f*t),.47f);
                    for(int k=0;k<5;k++){
                        float z=k*.16f+.11f;
                        V tip=(axis*.22f+w*((k%2?1.f:-1.f)*.025f))*(1-.39f*z);
                        needle(s,p+axis*z,tip,w*.006f,n,Surface(LEAF,leafColor,.79f));
                    }
                }
            }
        }
        return s.end();
    }
    int scrub(int type){
        s.begin("undergrowth");
        V colors[]={V(.072f,.138f,.058f),V(.274f,.212f,.042f),V(.351f,.068f,.026f),V(.189f,.21f,.097f)};
        V base=colors[type]*r(.67f,1.17f);
        int m=r.count(14,28);
        Surface wood(TWIG,{.158f,.099f,.038f},.7f);
        for(int j=0;j<m;j++){
            V d=dir(j*2.39996f),u=cross(Y,d);
            V a=d*r(.016f,.193f)-Y*.09f;
            float h=r(.35f,.91f);
            V b=a+Y*(h*.38f)+d*r(.06f,.22f);
            V c=b+Y*(h*.36f)+d*r(.11f,.36f)+r.unit()*.077f;
            V e=c+Y*(h*.26f)+r.unit()*.16f;
            branch(s,{{a,.011f},{b,.009f},{c,.0051f},{e,.0019f}},wood,4);
            V hue=base*V(r(.69f,1.28f),r(.83f,1.21f),1);
            for(int i=0;i<9;i++){
                float f=(i+r())/9;
                V q=f<.57f?mix(b,c,f/.57f):mix(c,e,(f-.57f)/.43f);
                V dir0=norm(d*r(.15f,.8f)+u*((i%2?-1.f:1.f)*r(.26f,1.f))+Y*r(.01f,.92f));
                V end=q+dir0*r(.13f,.33f);
                s.cylinder(q,end,.003f,.0007f,wood,3);
                int count=r.count(6,15);
                for(int k=0;k<count;k++){
                    V start=mix(q,end,(k+r())/count);
                    V axis=norm(dir0*.51f+r.unit()+Y*.13f);
                    float size=r(.043f,.114f);
                    V w=norm(cross(axis,Y+r.unit()*.91f));
                    V n=norm(cross(w,axis));
                    V color=mix(hue,hue*V(1.4f,1.19f,.67f),f);
                    leaf(s,start,axis*size,w*(size*r(.22f,.48f)),n,Surface(LEAF,color*r(.74f,1.14f),.42f+.51f*f),.25f);
                }
            }
        }
        return s.end();
    }
    void plant(const vector<int>& list,float u,float z,float size,float wide,float follow,V tint){
        auto [p,n]=land::surface(u,z);
        if(p.y<road::waterLevel-.07f||fabsf(u)<road::edge+.031f)return;
        auto m=alignY(norm(mix(Y,n,follow)),tau*r()).scale({size*wide,size,size*wide*r(.81f,1.19f)});
        int id=list[r.idx(list.size())];
        if(fabsf(u)<6.9f){
            auto& mesh=s.meshes[id];
            float side=std::copysign(1.f,u),limit=0;
            V toward=norm(V(-side,0,side*road::slope(z)));
            for(uint i=mesh.start;i<mesh.start+mesh.size;i++)limit=max(limit,dot(toward,m*s.vertices[i].p));
            m=m*min(1.f,(fabsf(u)-3.495f)/max(.001f,limit));
        }
        s.place(id,p,m,WORLD_MASK,tint);
    }
    void scatter(int quality){
        for(int type=0;type<4;type++){
            for(int i=0;i<8;i++)grass[type].push_back(tuft(type));
            for(int i=0;i<5;i++)brush[type].push_back(scrub(type));
        }
        for(int i=0;i<8;i++){fern.push_back(bracken());plumes.push_back(spikes());}
        r=Rng(8317);
        for(int side:{-1,1}){
            // 細葉延伸至鋪面與碎石的交界
            for(int i=0;i<(quality?33000:17500);i++){
                float z=r(-68,605),a=r(0,1);
                float u=road::edge+.075f+6.3f*a*a;
                float extent=.321f+.29f*n2(z*.37f,side*3.1f,55);
                float boundary=road::edge+extent;
                float band=smooth(boundary-.24f,boundary+.64f,u);
                float factor=fbm(z*.173f,u*.44f,3,450);
                float living=noise(z*.036f,u*.131f,37);
                if(r.chance(.43f-.37f*factor+.34f*(1.f-band))||u<boundary-.137f)continue;
                int kind=r.chance(.37f+.48f*living)?1:0;
                float scale=r(.38f,1.23f)*(.49f+.49f*band)*max(.43f,.86f+factor*.33f);
                float value=r(.62f,.94f);
                plant(grass[kind],side*u,z,scale*mix(.47f,1.f,smooth(3.98f,4.7f,u)),r(.89f,1.46f),.86f,V(value,value*r(.73f,1.06f),value));
            }
            for(int i=0;i<13800;i++){
                float z=r(-115,721),u=side*r(4.82f,21.f);
                float f=noise(z*.124f,u*.273f,45);
                if(r.chance(.84f-f))continue;
                plant(grass[2],u,z,r(.38f,1.62f)*mix(.59f,1.f,smooth(4.82f,6.31f,fabsf(u))),r(.85f,1.35f),.83f,V(r(.54f,.99f)));
            }
            for(int i=0;i<(side>0?15700:4300);i++){
                float z=r(-131,740),u=side*r(7.7f,side>0?63.f:45.f);
                if(noise(z*.081f,u*.114f,781)<.18f)continue;
                plant(grass[3],u,z,r(.76f,1.63f),r(.83f,1.43f),1.f,V(r(.5f,.97f)));
            }
            for(int i=0;i<3430;i++){
                float z=r(-42,570),u=side*r(4.34f,12.f);
                if(noise(z*.19f,u*.42f,919)<.42f)continue;
                plant(plumes,u,z,r(.46f,1.07f),r(.6f,1.21f),.52f,V(r(.66f,.99f)));
            }
            for(int i=0;i<2120;i++){
                float z=r(-59,638),u=side*r(5.08f,20.f);
                if(noise(z*.149f,u*.213f,57)<.48f)continue;
                plant(fern,u,z,r(.61f,1.42f),1,.61f,V(r(.64f,1.f)));
            }
            for(int i=0;i<(side>0?2518:1141);i++){
                float z=r(-133,698),u=side*(5.06f+sq(r())*34.6f);
                if(noise(z*.073f,u*.16f,178)<.34f)continue;
                int type=r.chance(.38f)?0:r.idx(4);
                float g=smooth(4.43f,9.f,fabsf(u));
                float h=r(.32f,1.28f)*(.65f+g*.86f);
                for(int j=0;j<r.count(1,4);j++){
                    float u1=u+r.s()*h;
                    if(fabsf(u1)<4.64f)continue;
                    plant(brush[type],u1,z+r.s()*h,h*r(.54f,1.12f),r(.8f,1.47f),.31f,V(r(.61f,.98f)));
                }
            }
        }
        s.stats("understory");
    }
};
}
void makeUnderstory(Scene& s,int quality){
    flora::GroundCover cover(s);cover.scatter(quality);
}
