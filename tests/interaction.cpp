#include "controls.hpp"
#include "scene.hpp"
#include <cstdlib>
#include <iostream>
using namespace voxel;
#define CHECK(...) do { if (!(__VA_ARGS__)) {std::cerr<<"Falha na linha "<<__LINE__<<": "<<#__VA_ARGS__<<"\n"; std::exit(1);} } while(false)

static void rays() {
    World w({2,2,2});
    Point p{16,16,16};
    w.set(p,Block::Rock);
    for (int axis=0;axis<3;++axis) for (int s:{-1,1}) {
        Vec3 start{16.5f,16.5f,16.5f}, d{};
        Point n{}; n[axis]=-s;
        if (axis==0) d.x=float(s);
        if (axis==1) d.y=float(s);
        if (axis==2) d.z=float(s);
        start=start+d*(-6.5f);
        auto h=raycast(w,start,d*7.f,6);
        CHECK(h && h->cell==p && h->normal==n && h->distance==6);
        CHECK(!raycast(w,start,d,5.99f));
    }
    CHECK(!raycast(w,{16.5f,16.5f,7.9f},{0,0,1}));
    CHECK(raycast(w,{16.5f,16.5f,8},{0,0,1})->distance==8);
    CHECK(!raycast(w,{16.5f,16.5f,16.5f},{}));
    auto h=raycast(w,{17,16.5f,16.5f},{-1,0,0});
    CHECK(h && h->distance==0 && h->normal==Point{1,0,0});
    w.set({16,15,15},Block::Pine);
    auto corner=raycast(w,{15.5f,15.5f,15.5f},{1,1,1});
    CHECK(corner && corner->cell==p && corner->normal==Point{-1,0,0});
    w.set({0,0,0},Block::Brick);
    auto outside=raycast(w,{-2.25f,.5f,.5f},{1,0,0});
    CHECK(outside && outside->distance==2.25f);
}

static void editing() {
    World w({1,1,2});
    Camera cam;
    cam.pitch=cam.yaw=0;
    cam.eye={.5f,.5f,20.5f};
    CHECK(!edit(w,cam,Action::Break,Block::Rock));
    w.set({0,0,15},Block::Rock);
    w.updateDirty([](int){});
    CHECK(edit(w,cam,Action::Place,Block::Amber));
    CHECK(w.get({0,0,16})==Block::Amber);
    CHECK(w.chunk(0).dirty && w.chunk(1).dirty);
    w.updateDirty([](int){});
    CHECK(edit(w,cam,Action::Break,Block::Amber));
    CHECK(w.chunk(0).dirty && w.chunk(1).dirty);
    CHECK(w.get({0,0,16})==Block::Air && w.get({0,0,15})==Block::Rock);
    cam.eye.z=16.5f;
    CHECK(!edit(w,cam,Action::Place,Block::Amber));
    cam.eye.z=15.5f;
    CHECK(!edit(w,cam,Action::Place,Block::Amber));
    cam.eye.z=33.5f;
    w.set({0,0,31},Block::Pine);
    CHECK(!edit(w,cam,Action::Place,Block::Amber));

    World demo({9,2,9});
    generate(demo);
    Camera spawn;
    auto first=raycast(demo,spawn.eye,spawn.front());
    CHECK(first && first->block==Block::Amber && first->cell==Point{71,8,88});
    CHECK(edit(demo,spawn,Action::Break,Block::Air));
    CHECK(edit(demo,spawn,Action::Place,Block::Grass));
    CHECK(demo.get(first->cell)==Block::Grass);
}

static void gestures() {
    for (auto screen:{Pos{440,950},Pos{960,600},Pos{1920,1080},Pos{800,800},Pos{320,480}}) {
        Controls c;
        c.ui=Layout::fit(12,18,screen.x-24,screen.y-44);
        auto ui=c.ui;
        constexpr Pointer walking{1,0}, looking{2,0}, button{1,2}, other{1,3};
        CHECK(!c.press(walking,ui.stick));
        c.move(walking,ui.stick+Pos{0,-100}*ui.scale);
        CHECK(std::abs(c.movement().z-1)<.001f);
        Pos center=screen*.5f;
        CHECK(!c.press(looking,center));
        c.move(looking,center+Pos{20,10}*ui.scale);
        CHECK(std::abs(c.turn.x-.10f)<.001f && std::abs(c.turn.y-.05f)<.001f);
        c.press(other,ui.up);
        CHECK(c.held(Role::Jump) && c.jumpPressed && c.movement().y==0 && c.movement().z>.99f);
        CHECK(c.press(button,ui.mine)==Action::Break);
        CHECK(!c.press(button,ui.mine));
        c.lift(button);
        CHECK(c.press(button,ui.build)==Action::Place);
        c.lift(button); c.lift(looking); c.lift(other);
        CHECK(c.movement().z>.99f && c.movement().y==0);
        c.press(button,ui.camera);
        CHECK(c.changeView && c.movement().y==0);
        c.cancel();
        CHECK(c.movement().z==0 && c.movement().y==0 && c.turn.x==0);
        for (int i=0;i<int(Palette.size());++i) {
            CHECK(!c.press(button,ui.slot(i)));
            CHECK(c.selected==i);
        }
    }
}
int main() {
    rays(); editing(); gestures();
    std::cout<<"Raycast, edição e gestos simultâneos verificados.\n";
}
