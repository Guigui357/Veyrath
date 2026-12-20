#include "daylight.hpp"
#include "infinite.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace voxel;
 assert(skyAtTime(0).minutes==720&&skyAtTime(150).minutes==1080);
 assert(skyAtTime(300).minutes==0&&skyAtTime(450).minutes==360);
 assert(skyAtTime(300).stars==1&&skyAtTime(0).stars==0);
 assert(skyAtTime(300).tint.x<skyAtTime(0).tint.x);
 Survival s;s.enabled=false;s.tick(300,false);assert(s.clock==300&&s.food==100);
 Infinite a;a.active=true;World w{{9,2,9}};a.fill(w);
 Camera c;c.eye={70,27,70};int sel=0;bool third=false;
 auto path=(std::filesystem::temp_directory_path()/"v64-clock.save").string();
 assert(a.save(path,w,c,s,sel,third));s={};
 assert(a.load(path,w,c,s,sel,third)&&s.clock==300&&!s.enabled);
 std::filesystem::remove(path);s.tick(300,false);assert(s.clock==0);
 std::cout<<"Clock OK\n";
}
