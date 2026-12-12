#include "terrain.hpp"
#include <map>
#include <unordered_set>
// 用模型頂點檢查路邊物件有無侵入車道，並檢查行車路徑
int main(){
    Scene s;Config c;createScene(s,c);
    int nonfinite=0,invalid=0;
    for(auto& v:s.vertices)nonfinite+=!std::isfinite(dot(v.p,v.p));
    for(auto& m:s.meshes)for(uint i=m.first;i<m.first+m.tris;i++){
        auto t=s.faces[i];
        if(std::min({t.a,t.b,t.c})<m.start||std::max({t.a,t.b,t.c})>=m.start+m.size)invalid++;
    }
    printf("invalid coordinates %d, invalid indices %d\n",nonfinite,invalid);
    int problems=0;
    float nearest=1000,closest=1000,fastestSpin=0;
    int blades=0;
    for(auto& animation:s.motion){
        auto& obj=s.world[animation.start];
        auto& model=s.meshes[obj.mesh];
        bool blade=model.name=="drifting maple";
        Mat last{};bool active=false;
        if(blade)blades++;
        int issue=0;
        for(int i=0;i<=9600;i++){
            float t=i/240.f;
            V p;Mat m;
            if(!animation.pose(t,p,m))continue;
            float det=dot(m.x,cross(m.y,m.z));
            if(!std::isfinite(det+len2(p))||det<=0.f){invalid++;break;}
            if(!blade)continue;
            if(active){
                float angle=acosf(std::clamp(dot(norm(m.y),norm(last.y)),-1.f,1.f));
                fastestSpin=max(fastestSpin,angle/deg);
            }
            active=true;last=m;
            float z=road::coordinate(t);
            if(fabsf(p.z-z)>8)continue;
            auto b=camera(c,t*c.fps);
            Mat car{b.f[21].xyz(),b.f[22].xyz(),b.f[23].xyz()};
            V q=car.transpose()*(p-b.f[20].xyz());
            nearest=min(nearest,len(q-b.f[24].xyz()));
            float gap=max({fabsf(q.x)-.941f,q.z-2.4f,-2.36f-q.z,q.y-1.56f,.1f-q.y});
            closest=min(closest,gap);
            if(gap<.09f&&q.y>.107f&&issue++==0){
                printf("leaf %d at %.3f enters car box [%.2f, %.2f, %.2f]\n",blades,t,q.x,q.y,q.z);
                problems++;
            }
        }
    }
    printf("%d leaves, nearest to eye %.3fm, body margin %.3fm, max normal step %.2f° at 240 Hz\n",
           blades,nearest,closest,fastestSpin);
    std::map<string,float> minimum;
    std::map<string,int> hit;
    for(auto& it:s.world){
        if(it.mask!=WORLD_MASK)continue;
        bool terrainObject=(len2(it.origin)==0);
        if(!terrainObject&&(it.origin.z < -45 || it.origin.z>592 || fabsf(road::offset(it.origin.x,it.origin.z))>28))continue;
        auto& m=s.meshes[it.mesh];float low=1e4f;
        uint mat=s.vertices[m.start].type&255;
        if(mat==PAVEMENT||mat==GROUND||mat==WATER)continue;
        for(uint j=m.start;j<m.start+m.size;j++){
            V q=it.origin+it.m*s.vertices[j].p;
            if(q.y>6.f||q.z < -30 || q.z>548)continue;
            float u=fabsf(road::offset(q.x,q.z));
            if(u>5.f)continue;
            float h=q.y-road::asphalt(road::offset(q.x,q.z),q.z);
            if(h>.056f&&h<2.86f)low=min(low,u);
        }
        if(!minimum.count(m.name))minimum[m.name]=low;
        else minimum[m.name]=min(minimum[m.name],low);
        if(low<road::lane){
            if(++hit[m.name]<5)printf("%-18s z %6.2f x %6.2f  clearance %5.3f\n",m.name.c_str(),it.origin.z,it.origin.x,low);
            problems++;
        }
    }
    for(auto [m,v]:minimum)if(v<9999)printf("%-18s min %.3f  count %d\n",m.c_str(),v,hit[m]);
    float maxSpeed=0,minSpeed=1e4f,maxPitch=0;
    V p=road::axis(0);
    for(int i=1;i<=960;i++){
        float z=road::coordinate(i/24.f);
        V q=road::axis(z);
        float speed=len(q-p)*24.f;
        maxSpeed=max(maxSpeed,speed);minSpeed=min(minSpeed,speed);maxPitch=max(maxPitch,fabsf(road::pitch(z)));
        p=q;
    }
    printf("Speed %.3f..%.3f m/s, max grade %.3f%%, %d overlaps.\n",minSpeed,maxSpeed,100*maxPitch,problems);
    return problems!=0||nonfinite||invalid;
}
