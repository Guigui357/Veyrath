#include "survival.hpp"
#include <cassert>
int main(){voxel::World w({1,1,1}); Camera c; c.eye={5.5f,5.5f,5.5f};c.pitch=0;w.set({5,5,3},voxel::Block::Grass);voxel::Survival s;assert(s.action(w,c,voxel::Action::Break,0));assert(s.stock[0]==1);s.tick(1,true);assert(s.food<100 && s.energy<100);}
