#pragma once
#include "atlas.hpp"
#include <cmath>

namespace voxel {
// Vale de âmbar. O rio e o reservatório contêm água finita.
inline void generate(World& w) {
    using enum Block;
    auto stream=[](int z) { return 71.f+7.f*std::sin((z-65)*.105f); };
    auto height=[&](int x,int z) {
        const float bank=std::abs(x-stream(z));
        const float hills=4.f+2.f*std::sin(x*.14f)+1.5f*std::cos(z*.24f+x*.052f);
        const float ridge=std::max(0.f, std::max((bank-19)*.34f,(51-z)*.54f));
        const float peaks=1.0f+.25f*std::cos(x*.3f+z*.17f)+.15f*std::sin(z*.4f);
        return 5+std::clamp(int(std::min((bank-4)*.72f,hills+ridge*peaks)),0,25);
    };
    for (int z=0;z<144;++z) for (int x=0;x<144;++x) {
        int h=height(x,z);
        if (std::abs(z-65)<4 && std::abs(x-71)<11) h=std::min(h,7);
        Block top=h==5 ? Water : h==6 ? Sand : h>=24 ? Snow : h>=18 ? Rock : Grass;
        for (int y=0;y<=h;++y)
            w.set({x,y,z},y==h ? top : y<h-2 || h>=18 ? Rock : h<=6 ? Sand : Soil);
    }
    for (int z=4;z<140;z+=5) for (int x=4;x<140;x+=5) {
        auto r=noise(x,z);
        int a=x+int(r%4), b=z+int((r>>3)%4), h=height(a,b);
        if (r%100<41 || h<8 || h>=18 || (std::abs(a-71)<12 && b>55 && b<110)) continue;
        const int size=4+int((r>>9)%4);
        for (int j=1;j<size;++j) w.set({a,h+j,b},Bark);
        const Block leaf=(r>>11)%4==0 ? Honey : Pine;
        for (int y=-2;y<=2;++y) {
            int radius=y==2 ? 0 : y>=0 ? 1 : 2;
            for (int i=-radius;i<=radius;++i) for (int k=-radius;k<=radius;++k) {
                if (radius==2 && std::abs(i)+std::abs(k)==4) continue;
                if (i==0 && k==0 && y<0) continue;
                w.set({a+i,h+size+y,b+k},leaf);
            }
        }
    }
    // Ponte suspensa de pedra com dois pilares decorados.
    for (int z=63;z<=67;++z) for (int x=60;x<=82;++x) {
        int s=std::abs(x-71);
        for (int y=5;y<=15;++y) {
            if ((s>=6 && s<=8) || (s==5 && y>=11) || (s>=4 && s<=5 && y>=12)
                || (s<=8 && y>=13 && y<=14) || (y==15 && s>=5 && s<=9))
                w.set({x,y,z},Brick);
        }
        if (s==7 && (z==63 || z==67)) for (int y : {9,11,13}) w.set({x,y,z},Amber);
        if (s<=5) w.set({x,15,z},Grass);
        if (s==7 && z==65) w.set({x,16,z},Amber);
    }
    // Cais inicial ligado à margem. O centro do reservatório continua na mira.
    for (int z=91;z<=100;++z) for (int x=61;x<=76;++x) {
        if (x<66 && (z<94 || z>96)) continue;
        const bool post=(x==66 || x==76) && (z==91 || z==100);
        if (post) for(int y=4;y<8;++y) w.set({x,y,z},Bark);
        if (x<66 && solid(w.get({x,8,z}))) continue;
        bool rim=x==76 || z==91 || z==100 || (x==66 && (z<94 || z>96));
        w.set({x,8,z},post ? Amber : rim ? Brick : Bark);
    }
    // Reservatório sobre o rio. Feche todas as laterais com uma comporta
    // de âmbar no centro e uma ligação estrutural de âmbar à direita.
    for (int x=69;x<=73;++x) for (int z=82;z<=88;++z) {
        w.set({x,7,z},Brick);
        bool edge=x==69 || x==73 || z==82 || z==88;
        w.set({x,8,z},edge ? Brick : Water);
        if ((z==82 || z==88) && (x==69 || x==73))
            for (int y=4;y<7;++y) w.set({x,y,z},Brick);
    }
    w.set({71,8,88},Amber);
    w.set({74,8,88},Amber);
    // A carga cai inteira quando a ligação é rompida.
    for (int x:{75,76}) for (int z:{87,88}) {
        w.set({x,8,z},Bark);
        w.set({x,9,z},Brick);
        w.set({x,10,z},Grass);
    }
}
} // namespace voxel
