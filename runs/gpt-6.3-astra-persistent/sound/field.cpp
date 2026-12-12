#include "pavement.hpp"
#include "terrain.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>

// 用攝影機與方向盤所使用的力學狀態重建每個輪胎的接地位置。
// 音源調變資料有一秒前後緩衝，濾波、反射和延遲都能在第零格前建立。
namespace {
constexpr int rate=480,begin=-rate,count=42*rate+1;
struct Wheel{float z=0,altitude=0,water=0,joint=0,rough=0,patch=0;};
struct Block{
    float time{},x{},y{},z{},speed{},rpm{},slope{},bank{},look{},yaw{},steering{},front{},back{},heave{},open{};
    Wheel contact[4];
};
Block row(const audio::Texture& roadMap,int i){
    using namespace road;
    Block out;
    float t=float(i)/rate;
    float z=coordinate(t),u=lanePos(z),sl=road::slope(z),iw=1.f/width(z);
    float x=center(z)+u/iw;
    auto state=stateAt(t);
    Config cfg;
    Frame view=camera(cfg,t*cfg.fps);
    Mat m{view.f[21].xyz(),view.f[22].xyz(),view.f[23].xyz()};
    V head=view.f[20].xyz()+m*view.f[24].xyz();
    V lookAt=m*view.f[27].xyz();
    out.time=t;out.x=head.x;out.y=head.y;out.z=head.z;
    out.speed=driveSpeed(t);out.rpm=state.instruments.y;out.steering=state.instruments.x;
    out.slope=state.carriage.y;out.bank=state.carriage.z;
    out.look=state.gaze.x;out.yaw=atan2f(lookAt.x,lookAt.z);
    out.front=state.excitation.x;out.back=state.excitation.y;out.heave=state.excitation.z;
    out.open=land::clearing(z);
    for(int j=0;j<4;j++){
        float right=(j%2-.5f)*track;
        float forward=(j/2?-.5f:.5f)*wheelbase+.058f;
        float zw=z+(forward-right*sl)*iw,xw=x+(right+forward*sl)*iw;
        float uw=offset(xw,zw);
        Wheel& a=out.contact[j];a.z=zw;
        // 接地面中央較重，兩側與前後緣權重遞減。
        for(int v=-1;v<=1;v++)for(int w=-1;w<=1;w++){
            V2 uv={uw+w*.072f,zw+v*.054f};
            float weight=(w?.25f:.5f)*(v?.25f:.5f);
            auto f=roadMap.contact(uv);
            a.water+=weight*f.x;
            a.joint+=weight*f.y;
            a.rough+=weight*f.z;
            a.patch+=weight*f.w;
            a.altitude+=weight*asphalt(uv.x,uv.y);
        }
    }
    return out;
}
void surface(const string& path){
    audio::Texture map;vector<Block> table(count);
    (void)road::stateAt(0);
    #pragma omp parallel for num_threads(4) schedule(static)
    for(int i=0;i<count;++i)table[i]=row(map,i+begin);
    std::ofstream csv(path);
    csv<<"t,x,y,z,speed,rpm,grade,bank,look,yaw,steer,front,rear,body,open";
    for(auto corner:{"fl","fr","rl","rr"})
        for(auto name:{"z","height","water","joint","rough","patch"})csv<<','<<corner<<'_'<<name;
    csv<<'\n'<<std::fixed<<std::setprecision(7);
    for(auto& b:table){
        csv<<b.time<<','<<b.x<<','<<b.y<<','<<b.z<<','<<b.speed<<','<<b.rpm<<','
           <<b.slope<<','<<b.bank<<','<<b.look<<','<<b.yaw<<','<<b.steering<<','
           <<b.front<<','<<b.back<<','<<b.heave<<','<<b.open;
        for(auto& q:b.contact)
            csv<<','<<q.z<<','<<q.altitude<<','<<q.water<<','<<q.joint<<','<<q.rough<<','<<q.patch;
        csv<<'\n';
    }
    csv.close();if(!csv)fail("surface CSV");
    printf("%d field samples at %d Hz\n",count,rate);
}
// 路面聲的反射體取自本次佈景。樹木取離地約一公尺處的幹徑。
// 岩壁為多個互相重疊的石塊，由混音時的遮蔽係數控制整群的能量。
float trunk(const Scene& scene,const MeshInfo& m){
    vector<float> radius;
    for(uint k=0;k<m.size;k++){
        auto& v=scene.vertices[m.start+k];
        if((v.type&255u)!=BARK&&(v.type&255u)!=BIRCH)continue;
        if(v.p.y<.92f||v.p.y>1.82f)continue;
        float r=hypotf(v.p.x,v.p.z);
        if(r<.81f)radius.push_back(r);
    }
    if(radius.empty())return .167f;
    auto mid=radius.begin()+radius.size()/2;
    std::nth_element(radius.begin(),mid,radius.end());
    return std::clamp(*mid,.085f,.64f);
}
void reflectors(const string& path){
    Scene scene;Config c;c.quality=2;createScene(scene,c);
    std::ofstream csv(path);
    csv<<"type,x,y,z,radius,height\n"<<std::fixed<<std::setprecision(6);
    std::set<string> trees={"pine","fir","aspen","vine maple","bigleaf maple","old shore pine"};
    std::map<int,float> sizes;int n=0,b=0;
    for(auto& it:scene.world){
        V p=it.origin;
        if(p.z< -31||p.z>504||fabsf(road::offset(p.x,p.z))>22)continue;
        auto& m=scene.meshes[it.mesh];
        if(trees.contains(m.name)){
            if(!sizes.contains(it.mesh))sizes[it.mesh]=trunk(scene,m);
            float r=sizes[it.mesh]*len(it.m.x);
            p+=it.m.y*1.1f;
            csv<<"0,"<<p.x<<','<<p.y<<','<<p.z<<','<<r<<",8.0\n";n++;
        }else if(m.name=="granite ledge"||m.name=="gneiss"){
            float radius=sqrtf(len(it.m.x)*len(it.m.z)),height=len(it.m.y);
            if(radius<.69f||height<.54f)continue;
            csv<<"1,"<<p.x<<','<<p.y<<','<<p.z<<','<<radius<<','<<height<<'\n';b++;
        }
    }
    for(int j=0;j<17;j++){
        float z=95.34f+(j+.5f)*3.788f;
        V p=road::at(-4.131f,z)+Y*.588f;
        csv<<"2,"<<p.x<<','<<p.y<<','<<p.z<<",1.894,0.134\n";
    }
    auto sign=land::surface(4.414f,278.28f).p+Y*1.84f;
    csv<<"3,"<<sign.x<<','<<sign.y<<','<<sign.z<<",0.34,0.34\n";
    csv.close();if(!csv)fail("reflectors CSV");
    printf("%d trees, %d roadside rocks, 17 rail spans and one sign\n",n,b);
}
}
int main(int argc,char** argv){
    try{
        string folder=argc>1?argv[1]:"out/temp/audio";
        if(folder.empty()||folder.front()=='/'||folder.find("..")!=string::npos)fail("use relative project path");
        std::filesystem::create_directories(folder);
        surface(folder+"/road.csv");
        reflectors(folder+"/reflectors.csv");
    }catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
}
