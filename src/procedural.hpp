#pragma once
#include "scene.hpp"
#include "player.hpp"
namespace voxel {
inline Camera generateSeeded(World& w, std::uint32_t seed) {
    using enum Block;
    const float a=float(seed&65535)*.013f,b=float(seed>>16)*.017f;
    auto height=[&](int x,int z){return std::clamp(int(12+4*std::sin(x*.075f+a)+3*std::cos(z*.09f+b)+3*std::sin((x+z)*.045f+a+b)),5,24);};
    for(int z=0;z<144;++z) for(int x=0;x<144;++x){
        int h=height(x,z);
        for(int y=0;y<=h;++y) w.set({x,y,z},y==h?(h<=7?Sand:Grass):y<h-3?Rock:Soil);
        for(int y=h+1;y<=7;++y) w.set({x,y,z},Water);
    }
    for(int z=4;z<140;z+=6) for(int x=4;x<140;x+=6){
        auto r=noise(x+int(seed&65535),z+int(seed>>16));
        int h=height(x,z); if(r%100<55 || h<=7 || (std::abs(x-72)<5 && std::abs(z-72)<5)) continue;
        for(int y=1;y<=4;++y) w.set({x,h+y,z},Bark);
        for(int y=3;y<=5;++y) for(int dx=-1;dx<=1;++dx) for(int dz=-1;dz<=1;++dz)
            if(y!=3 || dx || dz) w.set({x+dx,h+y,z+dz},r%4?Pine:Honey);
    }
    Camera c; c.eye={72.5f,float(std::max(7,height(72,72))+1)+Player::Eye,72.5f}; c.pitch=0; return c;
}
}
