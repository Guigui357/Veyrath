#include "atlas.hpp"
#include "camera.hpp"
#include "frustum.hpp"
#include "mesh.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
using namespace voxel;

#define CHECK(x) do { if (!(x)) { std::cerr<<"Erro na linha "<<__LINE__<<": "<<#x<<"\n"; std::exit(1); } } while(false)

static void fill(World& w,int id,Block b) {
    const Point o=w.origin(id);
    for (int i=0;i<N*N*N;++i) w.set({o[0]+i%N,o[1]+i/N/N,o[2]+i/N%N},b);
}

// Compara a cobertura exata dos retângulos com uma enumeração independente
// das faces unitárias. A normal vem do produto vetorial dos lados emitidos.
static int verify(const World& world,int id) {
    using Key=std::array<int,6>;
    std::set<Key> expected;
    const auto o=world.origin(id);
    for (int x=0;x<N;++x) for (int y=0;y<N;++y) for (int z=0;z<N;++z) {
        Point p{x+o[0],y+o[1],z+o[2]};
        Block b=world.get(p);
        if (b==Block::Air) continue;
        for (int d=0;d<3;++d) for (int s : {-1,1}) {
            auto q=p; q[d]+=s;
            if (world.get(q)==Block::Air) expected.insert({x,y,z,d,s,int(faceTile(b,d,s))});
        }
    }
    Mesh m;
    greedy(world,id,m);
    CHECK(int(expected.size())==m.faces);
    CHECK(m.quads()<=MaxQuads);
    for (int i=0;i<m.quads();++i) {
        const Vertex* v=m.vertices.data()+4*i;
        auto pos=[](Vertex a)->Point {return {a.x,a.y,a.z};};
        Point p=pos(v[0]),a=pos(v[1]),b=pos(v[3]),q=pos(v[2]);
        for (int k=0;k<3;++k) {
            a[k]-=p[k]; b[k]-=p[k];
            CHECK(p[k]+a[k]+b[k]==q[k]);
            CHECK(p[k]>=0 && q[k]<=N);
        }
        Point n{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
        int d=n[0] ? 0 : n[1] ? 1 : 2;
        int sign=n[d]>0 ? 1 : -1;
        CHECK(n[d]!=0);
        CHECK(v[0].u==0 && v[0].v==0 && v[2].u*v[2].v==std::abs(n[d]));
        CHECK(v[2].u==q[d==0?2:0]-p[d==0?2:0]);
        CHECK(v[2].v==q[d==1?2:1]-p[d==1?2:1]);
        if (sign>0) --p[d]; else ++q[d];
        for (int x=p[0];x<q[0];++x) for (int y=p[1];y<q[1];++y) for (int z=p[2];z<q[2];++z)
            CHECK(expected.erase({x,y,z,d,sign,v->tile})==1);
    }
    CHECK(expected.empty());
    return m.quads();
}

static void meshes() {
    World w({1,1,1});
    CHECK(verify(w,0)==0);
    w.set({0,0,0},Block::Grass);
    CHECK(verify(w,0)==6);
    w.set({1,0,0},Block::Rock);
    CHECK(verify(w,0)==10);
    fill(w,0,Block::Grass);
    CHECK(verify(w,0)==6);
    for (int x=0;x<N;++x) for (int y=0;y<N;++y) for (int z=0;z<N;++z)
        if ((x+y+z)%2) w.set({x,y,z},Block::Air);
    CHECK(verify(w,0)==3*N*N*N);
    for (int d=0;d<3;++d) {
        Point dims{1,1,1}; ++dims[d];
        World pair(dims);
        fill(pair,0,Block::Rock); fill(pair,1,Block::Grass);
        CHECK(verify(pair,0)==5 && verify(pair,1)==5);
        Point p{4,4,4}; p[d]=16; pair.set(p,Block::Air);
        verify(pair,0); verify(pair,1);
    }
    World random({2,2,2});
    for (int x=0;x<32;++x) for (int z=0;z<32;++z) for (int y=0;y<32;++y) {
        auto r=noise(x+32*y,z);
        if (r%3!=0) random.set({x,y,z},Block(1+(r/3)%11));
    }
    for (int i=0;i<8;++i) verify(random,i);
    auto count=[&](){ int result=0; random.updateDirty([&](int){++result;}); return result; };
    CHECK(count()==8 && count()==0);
    random.set({16,16,16},Block::Air); random.set({16,16,16},Block::Rock);
    CHECK(count()==4);
    random.set({16,16,16},Block::Rock);
    CHECK(count()==0);
    random.set({2,2,2},Block::Air); random.set({2,2,2},Block::Rock);
    CHECK(count()==1);
}

static void frusta() {
    Camera cam;
    cam.eye={8.f,8.f,8.f}; cam.yaw=cam.pitch=0;
    Frustum f(cam.matrix(1));
    CHECK(f.visible({0,0,0}) && f.visible({0,0,-32}));
    CHECK(!f.visible({0,0,16}) && !f.visible({0,0,-144}));
    CHECK(!f.visible({64,0,-16}) && !f.visible({0,64,-16}));
    // Comparação contra os oito cantos transformados para o espaço de recorte.
    for (float aspect : {.5f,1.f,1.6f}) for (int step=1;step<=13;++step) {
        cam.yaw=.42f*step; cam.pitch=.079f*step-.46f;
        auto m=cam.matrix(aspect);
        Frustum check(m);
        for (int i=0;i<350;++i) {
            Point p{int(noise(i,7)%240)-120,int(noise(i,19)%160)-80,int(noise(i,3)%240)-120};
            unsigned mask=63;
            for (int corner=0;corner<8;++corner) {
                float v[4]{};
                for (int k=0;k<4;++k) {
                    v[k]=m[12+k];
                    for (int d=0;d<3;++d) v[k]+=m[4*d+k]*(p[d]+((corner>>d)&1)*N);
                }
                unsigned outside=0;
                for (int k=0;k<3;++k) {
                    if (v[k]<-v[3]-.0001f) outside|=1u<<(2*k);
                    if (v[k]> v[3]+.0001f) outside|=2u<<(2*k);
                }
                mask&=outside;
            }
            CHECK(check.visible(p)==(mask==0));
        }
    }
}
static void atlas() {
    int levels=0;
    atlasLevels([&](int level,int side,const Pixel* pixels){
        CHECK(level==levels++ && side==(64>>level));
        for (int i=0;i<14;++i) {
            int cell=side/4;
            auto p=pixels[(i/4*cell)*side+i%4*cell];
            CHECK(p[3]==255);
            if (level==4) for (int c=0;c<3;++c) {
                int sum=0;
                for (int j=0;j<256;++j) sum+=texel(Tile(i),j%16,j/16)[c];
                CHECK(std::abs(int(p[c])-sum/256.f)<2.f);
            }
        }
    });
    CHECK(levels==5);
}
int main() {
    meshes(); frusta(); atlas();
    std::cout<<"OK: malhas, bordas, invalidação, frustum e atlas.\n";
}
