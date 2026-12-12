#pragma once
#include "route.hpp"

// 音效取樣和畫面共用的路面。重現 road.glsl 的雜訊座標、補縫輪廓與濕度。
// 對每個接地面取樣後才驅動胎噪，前後輪會先後經過同一段補丁。
namespace audio {
struct Texture {
    vector<uint> tex;
    Texture():tex(2048*2048){
        Rng gen(284503);
        for(auto& x:tex)x=gen.bits();
    }
    V4 at(int i,int j)const{
        uint v=tex[(i&2047)+2048*(j&2047)];
        return {float(v&255u),float((v>>8)&255u),float((v>>16)&255u),float(v>>24)};
    }
    V4 sample(V2 p,bool cubic=true)const{
        int i=int(floorf(p.x)),j=int(floorf(p.y));
        float u=p.x-i,v=p.y-j;
        if(cubic){u=hermite(u);v=hermite(v);}
        V4 a=at(i,j),b=at(i+1,j),c=at(i,j+1),d=at(i+1,j+1);
        auto channel=[&](float w,float x,float y,float z){
            return mix(mix(w,x,u),mix(y,z,u),v)/255.f-.5f;
        };
        return {channel(a.x,b.x,c.x,d.x),channel(a.y,b.y,c.y,d.y),
                channel(a.z,b.z,c.z,d.z),channel(a.w,b.w,c.w,d.w)};
    }
    float fractal(V2 p,int n,float decay)const{
        float a=1.f,f=0;
        for(int i=0;i<n;i++){
            f+=a*(2*sample(p).x);
            p={1.63f*p.x+1.22f*p.y+1.81f,-1.22f*p.x+1.63f*p.y+1.81f};
            a*=decay;
        }
        return f;
    }
    static V random3(int x,int y){
        uint code=hash32(uint(x)*0x5a37d8b9u+uint(y)*0x83c49821u);
        return V(u01(hash32(code+167371u)),u01(hash32(code+34623u)),u01(hash32(code+958431u)));
    }
    V repairs(V2 q,float grit,float small)const{
        V2 p{fabsf(q.x),q.y+copysignf(37.31f,q.x)};
        constexpr float band=19.75f;
        int k=int(floorf(p.y/band));
        V seed=random3(k,173),var=random3(k,91);
        V2 local=p-V2(.5f+seed.x*2.9f,(k+.5f+.34f*(seed.y-.5f))*band);
        float longWay=1.f+seed.z*5.36f;
        float extent=smooth(longWay,longWay-.69f-.49f*var.y,fabsf(local.y));
        float wander=fractal({q.y*.242f+7.9f,q.x*.04f+7.9f},6,.52f)*.28f;
        float flaw=fractal({q.x*3.74f+2.3f,q.y*5.42f+2.3f},5,.56f);
        float x=local.x+.133f*local.y*(2*var.x-1)+wander+.052f*flaw+.016f*grit+.007f*small;
        float branch=x-.44f*(local.y+.76f)+.18f*flaw;
        float fork=smooth(1.1f,.54f,fabsf(local.y-.24f))*.84f;
        float seal=max(smooth(.033f,.013f,fabsf(x)),fork*smooth(.027f,.009f,fabsf(branch)))*extent;
        float y=local.y+1.47f*var.x+.139f*local.x+.231f*fractal({p.x*1.37f+9.89f,p.y*.14f+9.89f},7,.49f)+.043f*flaw;
        float cut=smooth(.046f,.021f,fabsf(y))*smooth(1.46f,.83f,fabsf(local.x))*smooth(.38f,.75f,var.z);
        float tar=max(seal,cut)*smooth(.14f,.39f,p.x)*smooth(3.8f,3.31f,p.x);
        float edge=max(fabsf(local.x+.018f*flaw+.012f*small)-.35f-.46f*var.z,
                       fabsf(local.y+.013f*grit+.027*flaw)-1.13f-1.69f*var.x);
        float patch=smooth(.03f,-.03f,edge)*smooth(.67f,.89f,var.y)*smooth(.12f,.28f,p.x);
        float line=smooth(.031f,.006f,fabsf(edge))*smooth(.67f,.87f,var.y);
        return {tar,patch,line};
    }
    // x 水膜，y 補縫與修補邊界，z 粗糙度，w 局部重鋪面積。
    V4 contact(V2 q)const{
        float u=fabsf(q.x),z=q.y;
        V4 macro=sample({.47f*u,.21f*z});
        V4 medium=sample({2.8f*u,1.13f*z});
        V4 fines=sample({84*u+medium.x*.79f,93*z+medium.y*.79f});
        V4 dust=sample({247*u,281*z},false);
        V4 warp=sample(q*.317f);
        float ripples=fractal({1.31f*u+.17f*warp.x,.145f*z+.17f*warp.y},5,.49f);
        float grain=.58f*fines.x+.297f*dust.x+.26f*dust.y+.21f*medium.x;
        V fix=repairs(q,medium.z,fines.y);
        float patches=fractal(q*.637f+V2(warp.x,warp.y),4,.53f);
        float large=fractal({u*.34f,z*.067f},4,.47f);
        float wheel=fabsf(u-1.694f+.072f*large+.056f*macro.x);
        float wheelband=wheel-.761f+.048f*ripples;
        float tire=smooth(.424f,.087f,fabsf(wheelband));
        float rubber=smooth(.14f,.06f,fabsf(wheelband+.017f*medium.y));
        float furrow=fractal({17*u+.31f*warp.x,.435f*z+.31f*warp.y},4,.5f);
        float flow=fractal({4.43f*u+.132f*ripples,.163f*z+.5f},5,.49f);
        float wear=sat(tire*(.62f+.24f*furrow+.211f*flow)+.39f*rubber+.083f*grain);
        float film=smooth(-.29f,.61f,-.572f+large*.797f+.43f*patches+.52f*macro.z+.55f*wear-.377f*grain+.136f*furrow+.151f*flow);
        float damp=sat(.154f+.461f*film+.207f*wear+.057f*furrow+.146f*warp.y+.11f*fix.y);
        damp=mix(damp,.724f,.817f*fix.x);
        float coarse=sat(.49f+.41f*grain+.084f*furrow+.19f*ripples+.081f*patches-.14f*wear-.19f*fix.y);
        return {damp,max(fix.x,fix.z),coarse,fix.y};
    }
};
}
