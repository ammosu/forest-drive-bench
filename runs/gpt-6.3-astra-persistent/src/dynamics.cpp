#include "route.hpp"

namespace road {
namespace {
constexpr int rate=240;
constexpr float dt=1.f/rate;
constexpr int preroll=4*rate, count=preroll+46*rate+1;
// 路面的四個接觸點擬合出車身瞬時基平面，再分別處理垂直、俯仰和側傾。
struct Spring{
    float w,damping,feed;
    float x=0,v=0,prev=0,accel=0;
    Spring(float frequency,float ratio,float coupling=1):w(frequency*tau),damping(2*ratio*w),feed(coupling){}
    float tick(float target,bool first=false){
        if(first){x=prev=target;v=0;}
        float baseVelocity=(target-prev)*rate;
        accel=w*w*(target-x)+damping*(feed*baseVelocity-v);
        v+=accel*dt;x+=dt*v;prev=target;return x;
    }
};
struct Contact{
    float y=0,prev=0,v=0,accel=0;
    float ride(float z,float u,bool first){
        // 縱向胎印的三個高度樣本
        y=.25f*(asphalt(u,z-.086f)+2*asphalt(u,z)+asphalt(u,z+.086f));
        float dv=(y-prev)*rate;
        accel=first?0:(dv-v)*rate;
        v=first?0:dv;prev=y;return y;
    }
};
std::vector<State> bake(){
    Contact wheels[4];
    Spring heave(1.41f,.386f),pitchSpring(1.66f,.43f,.86f),rollSpring(1.48f,.415f);
    Spring neck(2.29f,.69f,.12f),eyes(1.7f,.69f,.0f),upright(1.03f,.79f,.0f);
    Spring steering(2.07f,.8f,.02f),lookX(.936f,.916f,0),lookY(.917f,.81f,0),lean(1.335f,.8f,0);
    vector<State> table(count);
    for(int i=0;i<count;i++){
        bool init=i==0;
        float t=(i-preroll)*dt,z=coordinate(t),speed=driveSpeed(t);
        float u=lanePos(z),sl=slope(z),iw=1.f/width(z);
        float x=center(z)+u/iw;
        float h[4];
        for(int j=0;j<4;j++){
            float right=(j%2-.5f)*track;
            float forward=(j/2?-.5f:.5f)*wheelbase+.058f;
            float zw=z+(forward-right*sl)*iw;
            float xw=x+(right+forward*sl)*iw;
            h[j]=wheels[j].ride(zw,offset(xw,zw),init);
        }
        float front=.5f*(h[0]+h[1]),rear=.5f*(h[2]+h[3]);
        float gradeAngle=atanf((front-rear)/wheelbase);
        float roadRoll=atanf((h[1]-h[0]+h[3]-h[2])*.5f/track);
        float curve=(slope(z+4.23f)-slope(z-2.52f))*(iw*iw*iw/6.75f);
        float lateral=speed*speed*curve;
        float accel=(driveSpeed(t+.02f)-driveSpeed(t-.02f))*25.f;
        auto& r=table[i];
        float y=heave.tick(.5f*(front+rear)-.058f*gradeAngle,init);
        float rise=pitchSpring.tick(gradeAngle+.0043f*accel,init);
        float bankAngle=rollSpring.tick(roadRoll+.0112f*lateral,init);
        r.carriage=V(y,rise,bankAngle);
        r.excitation=V(.5f*(wheels[0].accel+wheels[1].accel),.5f*(wheels[2].accel+wheels[3].accel),heave.accel);
        float leanOut=lean.tick(-.023f*lateral,init);
        float eyeHeight=y+eye.x*bankAngle;
        float bump=neck.tick(eyeHeight,init)-eyeHeight;
        float steady=eyes.tick(rise,init)-rise;
        float level=upright.tick(bankAngle,init);
        // 循著彎道稍微領先車頭，兩個臨水開口有不完全相同的轉頭時機。
        float lake1=smooth(7.22f,10.21f,t)*(1-smooth(12.78f,16.11f,t));
        float lake2=smooth(30.48f,34.6f,t)*(1-.47f*smooth(37.36f,40.83f,t));
        float glance=lake1*.066f+lake2*.084f;
        float follow=atan2f(center(z+14.f)-center(z),14.f)-atanf(sl);
        float aim=.011f+.811f*follow-glance+.0054f*n2(t*.78f,1.1f,412)+.0066f*sinf(.97f*t);
        float ry=lookX.tick(aim,init)+.0014f*sinf(t*3.42f);
        float up=.015f+.0081f*lake1+.011f*lake2+.0037f*n2(t*.63f,.3f,624)+.0026f*sinf(1.83f*t);
        float rx=lookY.tick(up,init)+.68f*steady+.00052f*sinf(6.74f*t+.88f);
        float roll=.32f*level-bankAngle+.0021f*sinf(1.17f*t)+.0018f*n2(t*.75f,0,136);
        r.gaze=V(ry,rx,roll);
        r.head=V(leanOut+.011f*sinf(1.28f*t)+.006f*n2(t*.85f,0,153)-glance*.147f,
                 bump*.63f+.0047f*sinf(1.91f*t)+.0028f*n2(t*1.27f,.3f,496),
                 .0047f*cosf(1.33f*t)+.81f*.007f*n2(t*.593f,.21f,764)+glance*.156f);
        float wheel=-atanf(wheelbase*curve)*15.7f+.0083f*sinf(.372f*z)+.014f*n2(.136f*z,.82f,369);
        float omega=steering.tick(wheel,init);
        float kmh=speed*3.6f;
        float rpm=speed*60/(tau*.326f)*4.854f+19.f*accel+9.8f*n2(t*.83f,.47f,356);
        r.instruments=V(omega,rpm,kmh);
    }
    return table;
}
}
State stateAt(float time){
    static const auto table=bake();
    float f=std::clamp(time*rate+preroll,0.f,float(table.size()-1));
    int k=min(int(f),int(table.size())-2);
    auto& a=table[k];auto& b=table[k+1];
    float w=f-k;
    return {mix(a.carriage,b.carriage,w),mix(a.head,b.head,w),mix(a.gaze,b.gaze,w),
            mix(a.instruments,b.instruments,w),mix(a.excitation,b.excitation,w)};
}
}
