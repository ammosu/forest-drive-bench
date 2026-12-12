#include "terrain.hpp"

namespace {
float calibratedExposure(float time){
    static constexpr float variation[]={
#include "exposure.inc"
    };
    constexpr int n=int(std::size(variation));
    auto ev=[](int i){return variation[std::clamp(i,0,n-1)];};
    float x=std::clamp(2.f*time,0.f,float(n-1));
    int j=int(x);
    float a=ev(j-1),b=ev(j),c=ev(j+1),d=ev(j+2),u=x-j;
    float stops=b+.5f*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*(b-c)+d-a)));
    return exp2f(stops);
}
void pose(Frame& block,int offset,float t){
    using namespace road;
    float z=coordinate(t);
    auto state=stateAt(t);
    V p=axis(z);p.y=state.carriage.x;
    V tangent=axis(z+1.37f)-axis(z-1.37f);
    V fwd=pol(atan2f(tangent.x,tangent.z),state.carriage.y);
    float curve=(slope(z+1.f)-slope(z-1.f))*.5f;
    Mat m=look(fwd)*turn(Z,state.carriage.z);
    V o=eye+state.head;
    Mat lens=heading(state.gaze.x)*turn(X,-state.gaze.y)*turn(Z,state.gaze.z);
    block.f[offset]=V4(p,t);
    block.f[offset+1]=V4(m.x,z);block.f[offset+2]=V4(m.y,curve);
    block.f[offset+3]=V4(m.z,0);
    block.f[offset+4]=V4(o,0);
    block.f[offset+5]=V4(lens.x,0);block.f[offset+6]=V4(lens.y,0);block.f[offset+7]=V4(lens.z,0);
}
}
Frame camera(const Config& cfg,float frame){
    Frame b{};
    b.f[0]={float(cfg.width),float(cfg.height),frame/cfg.fps,float(cfg.spp)};
    b.f[1]={tanf(46.5f*deg),cfg.shutter,cfg.exposure,cfg.aperture};
    if(cfg.mode!=6)b.f[1].z*=calibratedExposure(frame/cfg.fps);
    b.f[2]={pol(road::azimuth,road::altitude),.0079f};
    b.f[3]={float(cfg.quality),float(cfg.mode),frame,cfg.fps};
    pose(b,4,(frame-.5f*cfg.shutter)/cfg.fps);
    pose(b,12,(frame+.5f*cfg.shutter)/cfg.fps);
    pose(b,20,frame/cfg.fps);
    if(cfg.mode==6){
        // 獨立檢查湖面、山稜和雲層的觀測點
        Mat m=heading(-23.f*deg)*turn(X,-8.9f*deg);
        for(int j:{4,12,20}){
            b.f[j]=V4(-152,4,370,0);
            b.f[j+1]=V4(m.x);b.f[j+2]=V4(m.y);b.f[j+3]=V4(m.z);
            b.f[j+4]={};b.f[j+5]=V4(X);b.f[j+6]=V4(Y);b.f[j+7]=V4(Z);
        }
    }
    b.f[28]={road::lane,road::edge,road::waterLevel,0};
    b.f[29]=V4(road::stateAt(frame/cfg.fps).instruments);
    b.f[30]={cfg.adaptive,cfg.reconstruct,0,0};
    int w=cfg.width,h=cfg.height,base=(h+1)/2;
    int glowOffset=0,streakOffset=0;
    b.f[32]={float(w),float(h),0,0};
    for(int level=1;level<=12;level++){
        w=(w+1)/2;h=(h+1)/2;
        b.f[32+level]={float(w),float(h),float(glowOffset),float(streakOffset)};
        glowOffset+=w*h;streakOffset+=w*base;
    }
    return b;
}

void createScene(Scene& s,const Config& c){
    s.vertices.reserve(c.quality?43000000:12800000);
    s.faces.reserve(c.quality?36000000:12800000);
    makeMountains(s,c.quality);
    makeTerrain(s,c.quality);
    makeForest(s,c.quality);
    makeUnderstory(s,c.quality);
    makeRocks(s,c.quality);
    makeRoadside(s,c.quality);
    makeRoadworks(s);
    makeCabin(s,c.quality);
    makeFlight(s);
}
