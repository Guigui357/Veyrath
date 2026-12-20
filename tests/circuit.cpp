#include "circuit.hpp"
#include "infinite.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace voxel;using enum Block;
 Survival s;assert(!s.craft(0));s.stock[3]=2;s.stock[1]=3;
 assert(s.craft(0)&&s.craft(1)&&s.craft(2));
 assert(s.stock[6]==4&&s.stock[7]==1&&s.stock[8]==1&&!s.craft(2));
 World w{{9,2,9}};Infinite a;a.seed=42;a.active=true;a.fill(w);
 Point src{60,28,70},lamp{75,29,70};w.set(src,Switch);
 for(int x=61;x<=76;x++)w.set({x,28,70},Wire);
 w.set(lamp,Lamp);assert(togglePower(w,src));updatePower(w);
 assert(w.get(lamp)==LampOn&&w.get({76,28,70})==Wire);
 w.set({67,28,70},Air);updatePower(w);assert(w.get(lamp)==Lamp);
 w.set({67,28,70},Wire);updatePower(w);assert(w.get(lamp)==LampOn);
 Camera c;c.eye={105,26,72};assert(a.shift(w,c));updatePower(w);
 assert(w.get({59,29,70})==LampOn);
 auto file=(std::filesystem::temp_directory_path()/"v63-test.save").string();
 assert(a.save(file,w,c,s,8,false));Infinite b;Survival t;int sel;bool view;
 assert(b.load(file,w,c,t,sel,view)&&sel==8&&s.stock==t.stock);
 assert(togglePower(w,{44,28,70}));updatePower(w);assert(w.get({59,29,70})==Lamp);
 std::ofstream(file)<<"VEYRATH62 123 0 0 72 25 72 0 0 1 100 100 100 0 2 0 1 2 3 4 5 6 0\n";
 assert(b.load(file,w,c,t,sel,view)&&t.stock[5]==6&&t.stock[6]==0);
 assert(b.save(file,w,c,t,sel,view));
 std::string header;std::ifstream(file+".62.bak")>>header;assert(header=="VEYRATH62");
 std::filesystem::remove(file+".62.bak");
 std::filesystem::remove(file);std::cout<<"Circuit OK\n";
}
