#include "infinite.hpp"
#include <cassert>
int main(){using namespace voxel;Infinite a;a.active=true;a.seed=123;World w{{9,2,9}};a.fill(w);Camera c;c.eye={105,26,72};w.set({72,30,72},Block::Brick);assert(a.shift(w,c));assert(w.get({56,30,72})==Block::Brick);Survival s;s.stock[0]=42;assert(a.save("/tmp/vey62-test.save",w,c,s,2,true));Infinite b;int sel=0;bool third=false;assert(b.load("/tmp/vey62-test.save",w,c,s,sel,third));assert(b.ox==16&&w.get({56,30,72})==Block::Brick&&s.stock[0]==42&&sel==2&&third);c.eye.x=30;assert(b.shift(w,c));assert(w.get({72,30,72})==Block::Brick);}
