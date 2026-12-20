#include "player.hpp"
#include "scene.hpp"
#include <iostream>
#include <cstdlib>
using namespace voxel;
#define CHECK(...) do { if(!(__VA_ARGS__)) {std::cerr<<"Linha "<<__LINE__<<" falhou: "<<#__VA_ARGS__<<"\n";std::exit(1);} } while(false)
static bool near(float a,float b) {return std::abs(a-b)<.001f;}
static Camera start() {return {{8.5f,1+Player::Eye,8.5f},0,0};}

int main() {
    World w({2,2,2});
    for(int x=0;x<32;++x) for(int z=0;z<32;++z) w.set({x,0,z},Block::Grass);
    for(float pitch:{-1.549f,-.32f,0.f,.86f,1.549f}) for(float yaw:{0.f,1.f,-2.f})
    for(int fps:{20,30,60,120,144}) {
        Player p;
        auto c=start();c.pitch=pitch;c.yaw=yaw;
        for(int i=0;i<fps;++i) p.advance(w,c,{0,0,-1},false,1./fps);
        const Vec3 expected=start().eye+c.heading()*(-Player::Speed);
        CHECK(p.grounded && near(c.eye.x,expected.x) && near(c.eye.z,expected.z));
        CHECK(c.eye.y==start().eye.y);
        for(int i=0;i<fps;++i) p.advance(w,c,{0,0,1},false,1./fps);
        CHECK(near(c.eye.x,start().eye.x) && near(c.eye.z,start().eye.z));
    }
    Player p;
    auto c=start();
    // Um toque curto entre dois passos deve produzir um único salto.
    p.advance(w,c,{},true,1./120);
    CHECK(c.eye.y==start().eye.y);
    p.advance(w,c,{},false,1./120);
    float peak=c.eye.y;
    for(int i=0;i<45;++i) {
        p.step(w,c,{},i==12);
        peak=std::max(peak,c.eye.y);
    }
    CHECK(p.grounded && peak-start().eye.y>1.f && peak-start().eye.y<1.4f);
    w.set({8,3,8},Block::Rock);
    for(int i=0;i<30;++i) {
        p.step(w,c,{},i==0);
        CHECK(c.eye.y<=3.f-Player::Head+.0001f);
    }
    w.set({8,3,8},Block::Air);
    for(int z=0;z<32;++z) w.set({16,1,z},Block::Rock);
    for(int i=0;i<130;++i) p.step(w,c,{1,0,-1},false);
    CHECK(near(c.eye.x,16.f-Player::Radius) && c.eye.z>16.f);
    for(int i=0;i<50;++i) p.step(w,c,{1,0,0},i==0);
    CHECK(c.eye.x>18.f && p.grounded && near(c.eye.y,start().eye.y));
    for(int i=0;i<150;++i) p.step(w,c,{1,0,0},false);
    CHECK(near(c.eye.x,32.f-Player::Radius));
    c=start();
    CHECK(Player::occupies(c.eye,{8,1,8}) && Player::occupies(c.eye,{8,2,8}));
    CHECK(!Player::occupies(c.eye,{8,0,8}) && !Player::occupies(c.eye,{8,3,8}));
    w.set({8,0,8},Block::Air);
    w.set({8,1,8},Block::Water);
    for(int i=0;i<25;++i) p.step(w,c,{},false);
    CHECK(near(c.eye.y,Player::Eye)); // atravessa a água, para no limite inferior
    w.set({8,1,8},Block::Brick);
    CHECK(p.recover(w,c) && near(c.eye.y,Player::Eye+2));
    c=start();
    w.set({8,1,8},Block::Air);
    CHECK(cameraView(w,c,true,Reach).showBody);
    w.set({8,2,9},Block::Brick);
    CHECK(!cameraView(w,c,true,Reach).showBody);
    World vale({9,2,9}); generate(vale);
    Camera spawn;Player walker;
    walker.step(vale,spawn,{},false);
    CHECK(walker.grounded && Player::free(vale,spawn.eye));
    auto h=raycast(vale,spawn.eye,spawn.front());
    CHECK(h && h->cell==Point{71,8,88});
    auto view=cameraView(vale,spawn,true,h->distance);
    CHECK(view.showBody);
    auto target=spawn.eye+spawn.front()*h->distance;
    auto d=target+view.camera.eye*(-1);
    CHECK(near(d.dot(view.camera.front()),std::sqrt(d.dot(d))));
    std::cout<<"Movimento no plano, gravidade, pulo, colisão e câmera verificados.\n";
}
