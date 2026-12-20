#pragma once
#include "world.hpp"
#include <algorithm>
#include <cstdlib>

namespace voxel {
using Pixel=std::array<Byte,4>;
inline std::uint32_t noise(int x,int z) {
    std::uint32_t n=std::uint32_t(x)*374761393u+std::uint32_t(z)*668265263u;
    n=(n^(n>>13))*1274126177u;
    return n^(n>>16);
}
inline Pixel texel(Tile t, int x, int y) {
    const auto r=noise(x,y);
    int d=int(r%15)-7+int(noise(x/3,y/2)%13)-6;
    auto color=[&](int a,int b,int c)->Pixel {
        auto shade=[&](int value){return Byte(std::clamp(value+d,0,255));};
        return {shade(a),shade(b),shade(c),255};
    };
    if (t==Tile::Turf) t=(y>=12-int(noise(x/2,3)%3)) ? Tile::Grass : Tile::Soil;
    switch (t) {
        case Tile::Trace: case Tile::Live: {
            int a=std::abs(2*x-15),b=std::abs(2*y-15);
            if(std::min(a,b)>3 && a+b>10)return color(38,43,55);
            return t==Tile::Live?color(255,68,42):color(148,28,51);
        }
        case Tile::Grass: if (r%13==0) d+=17; return color(144,190,79);
        case Tile::Soil: if (r%8==0) d-=22; return color(157,99,66);
        case Tile::Rock: if (y%7==0 && r%3) d-=11; return color(135,129,130);
        case Tile::Sand: return color(248,213,147);
        case Tile::Bark: d-=int(noise(x/2,y/9)%34); return color(142,86,55);
        case Tile::Rings: d-=std::max(std::abs(x-8),std::abs(y-8))%3*14; return color(218,156,89);
        case Tile::Pine: d+=int(noise(x/2,y/2)%35)-17; return color(46,131,91);
        case Tile::Honey: d+=int(noise(x/2,y/2)%41)-20; return color(242,150,41);
        case Tile::Water:
            d=int(r%9)-4;
            if (noise(x/5,y)%17==0) return color(118,224,244);
            if (noise(x/4,y/2)%5==0) d+=12;
            return color(33,154,212);
        case Tile::Jade: if (noise(x/5,y)%17==0) d+=18; return color(42,175,178);
        case Tile::Brick:
            if (y%8==0 || (x+(y/8)*8)%16==0) d-=28;
            else if (y%8==7) d+=13;
            return color(58,90,107);
        case Tile::Amber: {
            int radius=std::abs(2*x-15)+std::abs(2*y-15);
            if (radius>20) return color(36,65,83);
            if (radius>14) return color(200,100,42);
            return radius<8 ? color(255,242,169) : color(255,174,35);
        }
        case Tile::Snow: return color(239,246,251);
        default: return color(255,0,255);
    }
}

// Os quatro níveis reduzidos terminam em 1 texel por material.
// O filtro de caixa 2x2 nunca cruza a borda entre duas células do atlas.
template<class Upload> void atlasLevels(Upload upload) {
    std::array<Pixel,64*64> pixels;
    for (int y=0;y<64;++y) for (int x=0;x<64;++x)
        pixels[x+64*y]=texel(Tile(x/16+4*(y/16)),x%16,y%16);
    int side=64;
    for (int level=0;level<5;++level) {
        upload(level,side,pixels.data());
        if (side==4) break;
        for (int y=0;y<side/2;++y) for (int x=0;x<side/2;++x) {
            const int a=2*(x+y*side);
            for (int k=0;k<4;++k)
                pixels[x+y*side/2][k]=Byte((pixels[a][k]+pixels[a+1][k]+
                    pixels[a+side][k]+pixels[a+side+1][k]+2)/4);
        }
        side/=2;
    }
}
} // namespace voxel
