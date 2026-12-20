#include "physics.hpp"
#include "mesh.hpp"
#include "controls.hpp"
#include "scene.hpp"
#include <cstdlib>
#include <iostream>
using namespace voxel;
using enum Block;
#define CHECK(...) do {if(!(__VA_ARGS__)) {std::cerr << "Falha na linha " << __LINE__ << ": " << #__VA_ARGS__ << "\n"; std::exit(1);}} while(false)
static int mass(const World& w) {
    int n=0;
    for (int i=0;i<w.size();++i) for (auto b:w.chunk(i).cells) n+=level(b);
    return n;
}
static bool same(const World& a,const World& b) {
    for(int i=0;i<a.size();++i) if (a.chunk(i).cells!=b.chunk(i).cells) return false;
    return true;
}
static void waterFlow() {
    World w({2,2,1});
    Physics p;
    w.set({15,16,5},Water);
    p.init(w);
    w.updateDirty([](int){});
    p.tick(w);
    CHECK(w.get({15,15,5})==Water && w.get({15,16,5})==Air);
    CHECK(w.chunk(0).dirty && w.chunk(w.index({0,1,0})).dirty);
    CHECK(mass(w)==8);
    for(int i=0;i<17;++i) p.tick(w);
    CHECK(level(w.get({16,0,5}))>0 && mass(w)==8);
    for(int i=0;i<40;++i) p.tick(w);
    CHECK(!p.pendingWater());
    w.set({31,0,0},Water);
    for(int i=0;i<12;++i) p.tick(w);
    CHECK(mass(w)==16);
    // O fundo e os limites externos são impermeáveis.
    World tank({1,1,1});
    for (int i=0;i<16;++i) for (int j=0;j<16;++j)
        tank.set({i,0,j},Water);
    p.init(tank);
    p.tick(tank);
    CHECK(mass(tank)==2048 && p.pendingWater()==0);
    // Uma abertura acorda células vizinhas antes em repouso.
    tank.set({7,0,7},Air);
    p.tick(tank);
    CHECK(level(tank.get({7,0,7}))>0 && mass(tank)==2040);
}
static void structure() {
    World w({2,2,1});
    // Viga que atravessa a borda X=16 sobre dois apoios.
    for (int y=0;y<18;++y) for (int x:{14,17}) w.set({x,y,5},Brick);
    for (int x=14;x<=17;++x) w.set({x,18,5},Bark);
    Physics p;p.init(w);p.tick(w);
    w.set({14,17,5},Air);p.tick(w);
    CHECK(p.stats.fallen==0);
    w.set({17,17,5},Air);p.tick(w);
    CHECK(p.stats.fallen==4);
    for(int x=14;x<=17;++x) CHECK(w.get({x,17,5})==Bark && w.get({x,18,5})==Air);
    p.tick(w);CHECK(p.stats.fallen==4);
    // Massa isolada cai pela fronteira vertical e preserva a ordem dos materiais.
    w.set({4,17,1},Amber); w.set({4,16,1},Bark);
    w.set({4,0,1},water(5));
    for(int i=0;i<20;++i) p.tick(w);
    CHECK(w.get({4,0,1})==Bark && w.get({4,1,1})==Amber && mass(w)==5);
    // Diagonais não contam como apoio.
    w.set({9,0,8},Rock);w.set({10,1,9},Snow);
    p.tick(w);CHECK(w.get({10,0,9})==Snow);
}
static void destruction() {
    World w({2,1,1});
    for(int x=13;x<=19;++x) for(int y=0;y<=6;++y) for(int z=2;z<=8;++z)
        w.set({x,y,z},Brick);
    w.set({16,4,5},water(4));
    w.updateDirty([](int){});
    CHECK(shatter(w,{16,3,5})==32);
    CHECK(w.chunk(0).dirty && w.chunk(1).dirty && mass(w)==4);
    CHECK(w.get({16,3,5})==Air && w.get({16,6,5})==Brick);
    CHECK(shatter(w,{16,3,5})==0);
    Controls c;c.ui=Layout::fit(0,0,960,600);
    CHECK(c.press({1,0},c.ui.shatter)==Action::Shatter);
    c.lift({1,0}); c.press({1,0},c.ui.slot(5));
    CHECK(Palette[c.selected]==Water);
}
static void partial() {
    World w({1,1,1});
    w.set({3,0,4},water(3));
    w.set({4,0,4},water(5));
    auto h=raycast(w,{3.5f,2.f,4.5f},{0,-1,0});
    CHECK(h && h->distance==1.625f && h->normal==Point{0,1,0});
    auto wall=raycast(w,{2.5f,.5f,4.5f},{1,0,0});
    CHECK(wall && wall->cell==Point{4,0,4});
    Mesh m; greedy(w,0,m); CHECK(m.faces==11 && m.quads()==11);
    bool step=false;
    for (int j=0;j<m.quads();++j) {
        auto* v=&m.vertices[4*j];
        int low=8*N,high=0;
        for(int k=0;k<4;++k) {
            int y=v[k].y*8-v[k].drop;
            low=std::min(low,y);high=std::max(high,y);
            CHECK(y>=0 && y<=5);
        }
        if(low==3 && high==5) step=true;
    }
    CHECK(step);
    // O tabuleiro de líquidos parciais força mais de 65.536 vértices.
    for(int y=0;y<16;++y) for(int z=0;z<16;++z) for(int x=0;x<16;++x)
        w.set({x,y,z},water(2+(x+y+z)%2));
    greedy(w,0,m);
    CHECK(m.quads()>16384 && m.quads()<=MaxQuads);
}
static void demo() {
    World w({9,2,9});
    generate(w); Physics p;p.init(w);
    Camera start;
    int volume=mass(w);
    for (int i=0;i<3;++i) p.tick(w);
    CHECK(p.stats.fallen==0 && p.pendingWater()==0);
    CHECK(edit(w,start,Action::Break,Air));
    p.tick(w); CHECK(level(w.get({71,8,88}))>0);
    start.yaw=std::atan2(3.f,6.6f);
    start.pitch=-std::atan2(2.2f,std::hypot(3.f,6.6f));
    CHECK(edit(w,start,Action::Break,Air) && w.get({74,8,88})==Air);
    for(int i=0;i<100;++i) {
        p.tick(w);
        if(i<6) CHECK(mass(w)==volume);
    }
    CHECK(p.stats.fallen==36);
    CHECK(w.get({75,5,88})==Bark && w.get({76,7,87})==Grass);
    CHECK(mass(w)==volume);
    int pool=0;
    for(int x=70;x<=72;++x) for(int z=83;z<=87;++z) pool+=level(w.get({x,8,z}));
    CHECK(pool<120);
    std::cout<<"Volume total "<<volume<<" oitavos. Reservatório 120 -> "<<pool<<".\n";
}
static void timeStep() {
    World a({1,1,1});
    a.set({2,12,8},Water);a.set({3,7,3},Brick);
    auto b=a;
    Physics p,q;p.init(a);q.init(b);
    for(int i=0;i<60;++i) p.advance(a,1./60);
    for(int i=0;i<30;++i) q.advance(b,1./30);
    CHECK(p.stats.ticks==12 && q.stats.ticks==12 && same(a,b));
    p.advance(a,10);CHECK(p.stats.ticks==15);
    World dense({1,1,1});
    for(int x=0;x<16;++x) for(int y=0;y<16;++y) for(int z=0;z<16;++z) dense.set({x,y,z},Water);
    q.init(dense);q.tick(dense);
    CHECK(q.stats.waterVisits==Physics::Budget && q.pendingWater()==2048);
    q.tick(dense); CHECK(!q.pendingWater() && mass(dense)==32768);
}
int main() {
    waterFlow();structure();destruction();partial();demo();timeStep();
    std::cout<<"OK: fluxo, gravidade, destruição, malhas, raycast e passo fixo.\n";
}
