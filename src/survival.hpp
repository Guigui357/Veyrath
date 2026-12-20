#pragma once
#include "controls.hpp"
namespace voxel {
constexpr Block parts[]={Block::Wire,Block::Switch,Block::Lamp};
struct Recipe {const char* name;int wood,stone,wire,out;};
constexpr Recipe recipes[]={{"FIO",1,1,0,6},{"CHAVE",1,0,1,1},{"LAMPADA",0,2,1,1}};
struct Survival {
    bool canCraft(int i) const {
        if(i<0||i>=3)return false;
        auto r=recipes[i];
        return stock[3]>=r.wood&&stock[1]>=r.stone&&stock[6]>=r.wire&&stock[6+i]<=9999-r.out;
    }
    bool craft(int i){
        if(!enabled||!canCraft(i))return false;
        auto r=recipes[i];stock[3]-=r.wood;stock[1]-=r.stone;stock[6]-=r.wire;stock[6+i]+=r.out;return true;
    }
    std::array<int,9> stock{};
    float energy=100, food=100, health=100, clock=0;
    bool enabled=true;
    void tick(float dt,bool moving) {
        clock=std::fmod(clock+dt,600.f);
        if(!enabled)return;
        food=std::max(0.f,food-dt*(moving?.12f:.025f));
        energy=std::clamp(energy+dt*(moving?-1.f:5.f),0.f,100.f);
        if(food==0) health=std::max(0.f,health-dt*2.f);
    }
    int slot(Block b) const {
        if(b>=Block::Wire&&b<=Block::LampOn)return 6+(int(b)-int(Block::Wire))/2;
        if(level(b)) b=Block::Water;
        for(int i=0;i<6;++i) if(Palette[i]==b) return i;
        if(b==Block::Rock) return 1;
        if(b==Block::Soil) return 0;
        return -1;
    }
    bool action(World& w,const Camera& c,Action action,int selected) {
        if(selected<0||selected>=9)return false;
        Block material=selected<6?Palette[selected]:parts[selected-6];
        if(!enabled) return edit(w,c,action,material);
        auto hit=raycast(w,c.eye,c.front());
        if(!hit || health<=0 || action==Action::Shatter) return false;
        if(action==Action::Place && stock[selected]==0) return false;
        if(!edit(w,c,action,material)) return false;
        if(action==Action::Place) --stock[selected];
        else {int i=slot(hit->block); if(i>=0) stock[i]=std::min(9999,stock[i]+1); if(hit->block==Block::Honey) food=std::min(100.f,food+20);}
        return true;
    }
};
}
