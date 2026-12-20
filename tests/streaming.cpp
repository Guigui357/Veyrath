#include "infinite.hpp"
#include "mesh.hpp"
#include "physics.hpp"
#include <cassert>
#include <iostream>
#include <chrono>
#include <cstring>
int main(){
    using namespace voxel;
    Infinite a;a.active=true;a.seed=123;World w{{9,2,9}};a.fill(w);
    w.updateDirty([](int){});
    Camera c;c.eye={105,26,72};w.set({72,30,72},Block::Brick);
    auto old=w;
    auto t=std::chrono::steady_clock::now();
    assert(a.shift(w,c));assert(a.ox==16&&w.get({56,30,72})==Block::Brick);
    int dirty=w.dirtyCount();assert(dirty>0&&dirty<81);
    auto duration=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-t).count();
    for(int i=0;i<w.size();++i){int previous=w.previousChunk(i,16,0);if(previous>=0){
        assert(w.chunk(i).cells==old.chunk(previous).cells);
        if(!w.chunk(i).dirty){Mesh before,after;greedy(old,previous,before);greedy(w,i,after);
            assert(before.faces==after.faces&&before.vertices.size()==after.vertices.size());
            if(!before.vertices.empty()) assert(std::memcmp(before.vertices.data(),after.vertices.data(),before.vertices.size()*sizeof(Vertex))==0);
        }
    }}
    int calls=0;while(w.dirtyCount()){int before=calls;w.updateDirtyNear([&](int){++calls;},{72,20,72},4);assert(calls-before<=4);}
    assert(calls==dirty);
    World regenerated{{9,2,9}};a.fill(regenerated);for(int i=0;i<w.size();++i)assert(w.chunk(i).cells==regenerated.chunk(i).cells);
    Survival s;s.stock[0]=42;auto path=(std::filesystem::temp_directory_path()/"vey621-test.save").string();
    assert(a.save(path,w,c,s,2,true));Infinite b;int sel=0;bool third=false;assert(b.load(path,w,c,s,sel,third));assert(b.ox==16&&w.get({56,30,72})==Block::Brick&&s.stock[0]==42&&sel==2&&third);
    c.eye.x=30;assert(b.shift(w,c));assert(w.get({72,30,72})==Block::Brick);
    c.eye.x=30;c.eye.z=30;assert(b.shift(w,c));assert(b.ox==-16&&b.oz==-16);b.fill(regenerated);for(int i=0;i<w.size();++i)assert(w.chunk(i).cells==regenerated.chunk(i).cells);
    Physics p;p.init(w,true);for(int i=0;i<25;++i)p.advance(w,.016);
    std::filesystem::remove(path);
    std::cout<<"Shift: "<<duration<<" us, dirty meshes "<<dirty<<"/"<<w.size()<<", max 4 per update; persistence and negative coordinates OK\n";
}
