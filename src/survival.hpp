#pragma once
#include "controls.hpp"
namespace voxel {
struct Survival {
    std::array<int,6> stock{0,0,0,0,0,0};
    float energy=100, food=100, health=100, clock=0;
    bool enabled=true;
    void tick(float dt,bool moving) {
        clock=std::fmod(clock+dt,600.f);
        food=std::max(0.f,food-dt*(moving?.12f:.025f));
        energy=std::clamp(energy+dt*(moving?-1.f:5.f),0.f,100.f);
        if(food==0) health=std::max(0.f,health-dt*2.f);
    }
    int slot(Block b) const {
        if(level(b)) b=Block::Water;
        for(int i=0;i<6;++i) if(Palette[i]==b) return i;
        if(b==Block::Rock) return 1;
        if(b==Block::Soil) return 0;
        return -1;
    }
    bool action(World& w,const Camera& c,Action action,int selected) {
        if(!enabled) return edit(w,c,action,Palette[selected]);
        auto hit=raycast(w,c.eye,c.front());
        if(!hit || health<=0 || action==Action::Shatter) return false;
        if(action==Action::Place && stock[selected]==0) return false;
        if(!edit(w,c,action,Palette[selected])) return false;
        if(action==Action::Place) --stock[selected];
        else {int i=slot(hit->block); if(i>=0) stock[i]=std::min(9999,stock[i]+1); if(hit->block==Block::Honey) food=std::min(100.f,food+20);}
        return true;
    }
};
}
