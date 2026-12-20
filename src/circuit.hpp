#pragma once
#include "world.hpp"
#include <map>
#include <deque>
namespace voxel {
inline bool togglePower(World& w,Point p){
    auto b=w.get(p);
    if(b!=Block::Switch && b!=Block::SwitchOn)return false;
    w.set(p,b==Block::Switch?Block::SwitchOn:Block::Switch);
    return true;
}
// Multi-source propagation. Lamps consume signal and never transmit it.
inline void updatePower(World& w){
    using enum Block;
    if(!w.powerDirty)return;
    std::map<Point,int> power;
    std::deque<Point> queue;
    for(int i=0;i<w.size();++i){
        auto o=w.origin(i);const auto& cells=w.chunk(i).cells;
        for(int j=0;j<int(cells.size());++j){
            if(cells[j]<Wire)continue;
            Point p{o[0]+j%N,o[1]+j/(N*N),o[2]+j/N%N};
            power[p]=cells[j]==SwitchOn?16:0;
            if(power[p])queue.push_back(p);
        }
    }
    while(!queue.empty()){
        auto p=queue.front();queue.pop_front();
        for(int d=0;d<3;++d)for(int k:{-1,1}){
            auto q=shifted(p,d,k);auto b=w.get(q);
            if(b==Lamp||b==LampOn)power[q]=1;
            if((b==Wire||b==WireOn)&&power[p]>1&&power[q]==0){
                power[q]=power[p]-1;queue.push_back(q);
            }
        }
    }
    for(auto [p,n]:power){
        auto b=w.get(p);
        if(b==Wire||b==WireOn)w.set(p,n?WireOn:Wire);
        if(b==Lamp||b==LampOn)w.set(p,n?LampOn:Lamp);
    }
    w.powerDirty=false;
}
}
