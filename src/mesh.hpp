#pragma once
#include "world.hpp"
#include <algorithm>

namespace voxel {
// Limite conservador. Com lâminas parciais podem existir duas faces
// horizontais separadas por ar dentro da mesma coluna.
constexpr int MaxQuads=6*N*N*N;
struct Vertex {
    Byte x,y,z,tile;
    Byte u,v,light,drop{};
};
static_assert(sizeof(Vertex)==8);
struct Mesh {
    std::vector<Vertex> vertices;
    int faces{};
    int quads() const { return int(vertices.size()/4); }
};

inline void greedy(const World& world, int id, Mesh& mesh) {
    mesh.vertices.clear();
    mesh.faces=0;
    const auto& chunk=world.chunk(id);
    const Point origin=world.origin(id);
    const auto air=Block::Air;
    if (std::all_of(chunk.cells.begin(),chunk.cells.end(),[=](Block b){return b==air;})) return;

    // As laterais mantêm a coordenada V apontada para cima.
    for (int d=0; d<3; ++d) for (int sign : {-1,1}) {
        const int u=d==0 ? 2 : 0, v=d==1 ? 2 : 1;
        const bool reverse=(d==2 ? 1 : -1)!=sign;
        constexpr Byte lights[3][2]={{178,212},{113,255},{166,226}};
        const Byte light=lights[d][sign>0];
        for (int slice=0; slice<N; ++slice) {
            // Bits 0..7 guardam o material, os demais a altura da borda inferior.
            std::array<unsigned short,N*N> mask{};
            Point p{};
            p[d]=slice;
            for (int j=0; j<N; ++j) for (int i=0; i<N; ++i) {
                p[u]=i; p[v]=j;
                const Block b=chunk.at(p);
                if (b==air) continue;
                Point n=p;
                n[d]+=sign;
                Block adjacent;
                if (n[d]>=0 && n[d]<N) adjacent=chunk.at(n);
                else {
                    for (int k=0; k<3; ++k) n[k]+=origin[k];
                    adjacent=world.get(n);
                }
                const int top=level(b) ? level(b) : 8;
                const int other=solid(adjacent) ? 8 : level(adjacent);
                bool exposed;
                int low=0;
                if (d==1) {
                    exposed=sign>0 ? (top<8 || other==0) : other<8;
                } else {
                    exposed=top>other;
                    low=other;
                }
                if (exposed) { mask[i+j*N]=int(b)+256*low; ++mesh.faces; }
            }
            for (int j=0; j<N; ++j) for (int i=0; i<N;) {
                const auto key=mask[i+j*N];
                const Block b=Block(key&255);
                const int low=key>>8;
                const int top=level(b) ? level(b) : 8;
                if (b==air) { ++i; continue; }
                int w=1,h=1;
                while (i+w<N && mask[i+w+j*N]==key) ++w;
                while ((d==1 || (low==0 && top==8)) && j+h<N) {
                    int k=0;
                    while (k<w && mask[i+k+(j+h)*N]==key) ++k;
                    if (k!=w) break;
                    ++h;
                }
                for (int k=0;k<h;++k) std::fill_n(mask.begin()+i+(j+k)*N,w,0);
                const Byte tile=Byte(faceTile(b,d,sign));
                auto emit=[&](int du, int dv) {
                    Point q{};
                    q[d]=slice+(sign>0); q[u]=i+du; q[v]=j+dv;
                    // O quarto byte de UV/luz guarda o recuo em oitavos.
                    int drop=0;
                    if (d==1) { if (sign>0) drop=8-top; }
                    else if (dv) drop=8-top;
                    else if (low) {++q[1]; drop=8-low;}
                    mesh.vertices.push_back({Byte(q[0]),Byte(q[1]),Byte(q[2]),tile,
                                             Byte(du),Byte(dv),light,Byte(drop)});
                };
                emit(0,0);
                if (reverse) { emit(0,h); emit(w,h); emit(w,0); }
                else         { emit(w,0); emit(w,h); emit(0,h); }
                i+=w;
            }
        }
    }
}
} // namespace voxel
