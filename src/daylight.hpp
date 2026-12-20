#pragma once
#include "camera.hpp"
namespace voxel {
struct Daylight {
    Vec3 sun,horizon,zenith,tint;
    float stars;
    int minutes;
};
inline Daylight skyAtTime(float seconds){
    float t=std::fmod(seconds,600.f)/600.f;
    float a=t*6.283185307f,y=std::cos(a),x=std::sin(a);
    auto smooth=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3-2*v);};
    float day=smooth((y+.24f)/.56f),dusk=1-smooth(std::abs(y)/.36f);
    auto blend=[](Vec3 a,Vec3 b,float k){return a*(1-k)+b*k;};
    Vec3 edge=blend({.075f,.115f,.23f},{.69f,.86f,.97f},day);
    Vec3 warm=x>0?Vec3{1,.47f,.26f}:Vec3{1,.72f,.56f};
    return {{x,y,0},blend(edge,warm,dusk),
        blend({.009f,.016f,.075f},{.14f,.48f,.88f},day),
        blend(blend({.34f,.42f,.63f},{1,1,1},day),{.94f,.66f,.49f},dusk),
        1-day,(720+int(t*1440))%1440};
}
}
