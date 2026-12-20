#include <cstdio>
#include "renderer.hpp"
#include "avatars.hpp"
#include "scene.hpp"
#include "camera.hpp"
#include "physics.hpp"
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"Erro GL na linha %d\n",__LINE__); std::exit(1); } } while(false)
int main(){
 SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL,"1");
 CHECK(SDL_Init(SDL_INIT_VIDEO));
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
 SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto w=SDL_CreateWindow("check",960,960,SDL_WINDOW_OPENGL);
 CHECK(w);auto ctx=SDL_GL_CreateContext(w);CHECK(ctx);
 using namespace voxel;
 World world({9,2,9});generate(world); Renderer renderer;CHECK(renderer.init(world));
 Camera cam;
 for(auto [x,y]:{std::pair{440,950},std::pair{512,512},std::pair{960,540}}){
    glViewport(0,0,x,y);
    for(int i=0;i<6;++i) {
       cam.yaw=i*1.1f-.09f;cam.pitch=-.31f-i*.09f;
       auto m=cam.matrix(float(x)/y);
       std::vector<Pixel> a(x*y),b(x*y);
       auto f=renderer.draw(m,true);
       glReadPixels(0,0,x,y,GL_RGBA,GL_UNSIGNED_BYTE,a.data());
       auto full=renderer.draw(m,false);
       glReadPixels(0,0,x,y,GL_RGBA,GL_UNSIGNED_BYTE,b.data());
       CHECK(a==b && f.draws<=full.draws && glGetError()==0);
    }
 }
 // Regressão de altura da sombra, nos dois modos de câmera.
 Avatars avatars;CHECK(avatars.init());
 Player player;
 cam=Camera{};
 for(int i=0;i<48;++i) {
     player.step(world,cam,{0,0,-.32f},i==0);
     const auto view=cameraView(world,cam,i<36,Reach);
     auto matrix=view.camera.matrix(960.f/540);
     renderer.draw(matrix,true,{-2,-2,-2},true);
     avatars.update(nullptr,cam,1.f/60);
     avatars.draw(world,nullptr,cam,view.showBody,matrix,960.f/540);
     renderer.finishDepth();
     CHECK(glGetError()==0);
 }
 CHECK(player.grounded);
 avatars.release();
 Physics phys;
 phys.init(world);
 world.set({71,8,88},Block::Air);
 world.set({74,8,88},Block::Air);
 for (int tick=0;tick<16;++tick) {
    phys.tick(world);
    renderer.sync(world);
    auto step=renderer.draw(Camera{}.matrix(1),true);
    CHECK(step.draws>0 && step.draws<=step.drawable && !glGetError());
 }
 CHECK(phys.stats.fallen==36);
 renderer.release();
 World single({1,1,1});
 Renderer r; CHECK(r.init(single));
 Camera front; front.eye={8,8,16};front.yaw=front.pitch=0;
 glViewport(0,0,512,512);
 auto matrix=front.matrix(1.f);
 CHECK(r.draw(matrix,true).draws==0);
 for(int y=0;y<16;++y) for (int x=0;x<16;++x) single.set({x,y,0},Block::Brick);
 r.sync(single);auto f=r.draw(matrix,true);
 CHECK(f.draws==1 && f.quads==6);
 for(int y=0;y<16;++y) for(int x=0;x<16;++x) single.set({x,y,0},Block::Air);
 r.sync(single);CHECK(r.draw(matrix,true).draws==0);
 // O mesmo buffer compartilhado precisa migrar para índices de 32 bits.
 for (int y=0;y<N;++y) for(int z=0;z<N;++z) for(int x=0;x<N;++x)
     single.set({x,y,z},water(2+(x+y+z)%2));
 r.sync(single); auto complex=r.draw(matrix,true);
 CHECK(complex.draws==1 && complex.quads>16384);
 CHECK(!glGetError()); r.release();
 SDL_GL_DestroyContext(ctx);SDL_DestroyWindow(w); SDL_Quit();
 std::puts("18 vistas e atualização de malha verificadas.");
}
