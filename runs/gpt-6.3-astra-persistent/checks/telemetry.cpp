#include "route.hpp"
// 240 Hz 的實際行車紀錄，包含車輪加速度、車體、儀表與光軸。
int main(){
    Config config;
    puts("time,x,y,z,speed,rpm,steering,yaw,aim,roll,bank,height,grade,front,rear,bounce,gaze,curve");
    for(int i=0;i<=40*240;i++){
        float t=i/240.f;
        auto block=camera(config,t*config.fps);
        auto state=road::stateAt(t);
        Mat m{block.f[21].xyz(),block.f[22].xyz(),block.f[23].xyz()};
        Mat lens{block.f[25].xyz(),block.f[26].xyz(),block.f[27].xyz()};
        V p=block.f[20].xyz()+m*block.f[24].xyz();
        Mat dir=m*lens;
        float yaw=atan2f(dir.z.x,dir.z.z),rise=asinf(dir.z.y),roll=atan2f(dir.x.y,dir.y.y);
        printf("%.7f,%.6f,%.6f,%.6f,%.5f,%.3f,%.6f,%.8f,%.8f,%.8f,%.7f,%.6f,%.6f,%.5f,%.5f,%.6f,%.6f,%.7f\n",
               t,p.x,p.y,p.z,state.instruments.z,state.instruments.y,state.instruments.x,
               yaw,rise,roll,state.carriage.z,state.carriage.x,state.carriage.y,state.excitation.x,
               state.excitation.y,state.excitation.z,state.gaze.x,block.f[22].w);
        if(!std::isfinite(yaw+rise+roll+p.x+p.y+p.z))return 1;
    }
}
