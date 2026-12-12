#pragma once
#include "scene.hpp"

namespace road {
constexpr float lane=3.37f,edge=3.78f,waterLevel=-5.8f;
constexpr float azimuth=-28.2f*deg, altitude=5.7f*deg;
constexpr V wheelPivot(-.378f,.905f,.529f);
constexpr float wheelTilt=.367f;
constexpr V eye(-.355f,1.233f,.0f);
constexpr float wheelbase=2.642f,track=1.517f;
constexpr float dialTilt=.269f;
constexpr V panelBase(-.386f,.901f,.741f);
inline V dialCenter(int id){
    return panelBase+turn(X,dialTilt)*V(id?.083f:-.082f,.017f,.046f);
}
struct Knot {float z,d;};
// 將路線斜率做平滑插值再積分。曲率連續，車頭會在彎道內自然轉向
constexpr Knot points[]={
    {-420,.0f},{-180,-.36f},{-69,-.208f},{55,.135f},{162,-.219f},
    {206,-.20f},{289,.148f},{323,.146f},{421,-.168f},{488,.012f},
    {571,.304f},{710,-.35f},{880,-.52f},{1300,-.1f}
};
inline float slope(float z){
    for(size_t i=1;i<std::size(points);i++){
        auto [a,k]=points[i-1];auto [b,l]=points[i];
        if(z<=b)return mix(k,l,smooth(a,b,z));
    }
    return points[std::size(points)-1].d;
}
inline float center(float z){
    float x=0;
    if(z<points[0].z)return (z-points[0].z)*points[0].d;
    for(size_t i=1;i<std::size(points);i++){
        auto [a,k]=points[i-1];auto [b,l]=points[i];
        if(z<=b){
            float t=sat((z-a)/(b-a));
            return x+(b-a)*(k*t+(l-k)*(t*t*t*(1.f-.5f*t)));
        }
        x+=(b-a)*(l+k)*.5f;
    }
    return x+points[std::size(points)-1].d*(z-points[std::size(points)-1].z);
}
inline float grade(float z){return 2.12f*cosf((z-12)*.0128f)+.46f*sinf((z-46)*.0415f)+.11f*sinf(z*.078f);}
inline float pitch(float z){return (grade(z+.7f)-grade(z-.7f))/1.4f;}
inline float width(float z){return sqrtf(1+sq(slope(z)));}
inline float offset(float x,float z){return (x-center(z))/width(z);}
inline float bank(float z){return std::clamp((slope(z+4)-slope(z-4))*(-.92f),-.036f,.036f);}
inline float asphalt(float u,float z){
    return grade(z)-.014f*sqrtf(u*u+.18f)+u*bank(z)+.006f*n2(z*.5f,u*.7f,134)+.0035f*n2(z*1.6f,u*1.4f);
}
inline V at(float u,float z){return {center(z)+u*width(z),asphalt(u,z),z};}
inline float lanePos(float z){return lane*.51f+.08f*sinf(.052f*z)+.035f*sinf(.112f*z+4.4f)-bank(z)*2.85f;}
inline V axis(float z){return at(lanePos(z),z);}
inline float driveSpeed(float t){
    return 11.86f+.34f*cosf(.33f*t)-.52f*bell(t,14,3.2f)-.7f*bell(t,34,4.f);
}
inline float coordinate(float t){
    static const auto table=[](){
        array<float,4601> a{};float z=0;
        for(int j=0;j<(int)a.size();j++){
            float t=j*.01f;
            float speed=driveSpeed(t);
            a[j]=z;z+=speed*.01f/width(z);
        }
        return a;
    }();
    float f=t*100;
    int i=std::clamp(int(f),0,int(table.size())-2);
    return mix(table[i],table[i+1],f-i);
}
// 行車資料同時供攝影機、方向盤、儀表和聲音使用。
struct State{
    V carriage;             // 車身高度、仰角、側傾角
    V head;                 // 座椅上方的相對位移
    V gaze;                 // 視線的水平、垂直和側傾角
    V instruments;          // 方向盤角度、轉速、時速
    V excitation;           // 前輪、後輪與車身的垂直加速度
};
State stateAt(float time);
}
