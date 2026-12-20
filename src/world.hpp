#pragma once
#include <array>
#include <algorithm>
#include <limits>
#include <cstdint>
#include <vector>

namespace voxel {
constexpr int N = 16;
using Point = std::array<int,3>;
using Byte = std::uint8_t;
enum class Block : Byte { Air, Grass, Soil, Rock, Sand, Bark, Pine, Honey, Jade, Brick, Amber, Snow, Water1, Water2, Water3, Water4, Water5, Water6, Water7, Water, Wire, WireOn, Switch, SwitchOn, Lamp, LampOn };
enum class Tile : Byte { Grass, Turf, Soil, Rock, Sand, Bark, Rings, Pine, Honey, Jade, Brick, Amber, Snow, Water, Trace, Live };

constexpr int level(Block b) {
    return b>=Block::Water1 && b<=Block::Water ? int(b)-int(Block::Water1)+1 : 0;
}
constexpr Block water(int volume) {
    return volume ? Block(int(Block::Water1)+volume-1) : Block::Air;
}
constexpr bool solid(Block b) { return b!=Block::Air && !level(b); }
constexpr Point shifted(Point p,int axis,int step) { p[axis]+=step; return p; }

constexpr Tile faceTile(Block b, int axis, int sign) {
    if (level(b)) return Tile::Water;
    switch (b) {
        case Block::Wire: return Tile::Trace;
        case Block::WireOn: return Tile::Live;
        case Block::Switch: return axis==1?Tile::Trace:Tile::Jade;
        case Block::SwitchOn: return axis==1?Tile::Live:Tile::Honey;
        case Block::Lamp: return axis==1?Tile::Brick:Tile::Snow;
        case Block::LampOn: return Tile::Amber;
        case Block::Grass: return axis != 1 ? Tile::Turf : sign > 0 ? Tile::Grass : Tile::Soil;
        case Block::Bark: return axis == 1 ? Tile::Rings : Tile::Bark;
        case Block::Soil: return Tile::Soil;
        case Block::Rock: return Tile::Rock;
        case Block::Sand: return Tile::Sand;
        case Block::Pine: return Tile::Pine;
        case Block::Honey: return Tile::Honey;
        case Block::Jade: return Tile::Jade;
        case Block::Brick: return Tile::Brick;
        case Block::Amber: return Tile::Amber;
        case Block::Snow: return Tile::Snow;
        default: return Tile::Rock;
    }
}

struct Chunk {
    std::array<Block,N*N*N> cells{};
    bool dirty = true;
    Block& at(Point p) { return cells[p[0]+N*(p[2]+N*p[1])]; }
    Block at(Point p) const { return cells[p[0]+N*(p[2]+N*p[1])]; }
};

class World {
    Point dims;
    std::vector<Chunk> chunks;
    bool pending = true;
    friend class Physics;
    bool tracking=false;
    std::vector<Point> edits;
    static Point local(Point p) { return {p[0]%N,p[1]%N,p[2]%N}; }
    static Point grid(Point p) { return {p[0]/N,p[1]/N,p[2]/N}; }
public:
    bool powerDirty=true;
    bool valid(Point p) const {
        for (int d=0; d<3; ++d) if (p[d]<0 || p[d]>=dims[d]*N) return false;
        return true;
    }
    explicit World(Point size) : dims(size), chunks(size[0]*size[1]*size[2]) {}
    int size() const { return int(chunks.size()); }
    int index(Point c) const { return c[0]+dims[0]*(c[2]+dims[2]*c[1]); }
    Point origin(int i) const {
        return {N*(i%dims[0]), N*(i/dims[0]/dims[2]), N*(i/dims[0]%dims[2])};
    }
    const Chunk& chunk(int i) const { return chunks[i]; }
    void replaceChunk(int i,const Chunk& c,bool dirty) {
        chunks[i]=c; chunks[i].dirty=dirty; pending|=dirty;
    }
    int dirtyCount() const { return int(std::count_if(chunks.begin(),chunks.end(),[](const Chunk& c){return c.dirty;})); }
    // Map a new local chunk to its previous location after shifting the window.
    int previousChunk(int i,int dx,int dz) const {
        auto p=origin(i); p[0]+=dx; p[2]+=dz;
        return valid(p)?index(grid(p)):-1;
    }
    bool seamChanged(int i,int dx,int dz) const {
        auto p=origin(i),old=p;old[0]+=dx;old[2]+=dz;
        for(int d:{0,2}) for(int step:{-N,N})
            if(valid(shifted(p,d,step))!=valid(shifted(old,d,step))) return true;
        return false;
    }
    Block get(Point p) const {
        return valid(p) ? chunk(index(grid(p))).at(local(p)) : Block::Air;
    }
    Point extent() const {return {dims[0]*N,dims[1]*N,dims[2]*N};}
    void set(Point p, Block b) { write(p,b,true); }
private:
    void write(Point p, Block b, bool notify) {
        if (!valid(p)) return;
        const Point c=grid(p), l=local(p);
        auto& own=chunks[index(c)];
        auto& old=own.at(l);
        if (old==b) return;
        if (notify && tracking) edits.push_back(p);
        if(old>=Block::Wire||b>=Block::Wire)powerDirty=true;
        old=b;
        pending=own.dirty=true;
        // Só os seis vizinhos ortogonais podem compartilhar uma face.
        for (int d=0; d<3; ++d) {
            if (l[d]!=0 && l[d]!=N-1) continue;
            Point next=c;
            next[d] += l[d]==0 ? -1 : 1;
            if (next[d]>=0 && next[d]<dims[d]) chunks[index(next)].dirty=true;
        }
    }
public:
    void invalidate() { for(auto& c:chunks) c.dirty=true; pending=true; }
    template<class F> void updateDirtyNear(F&& rebuild,Point center,int budget) {
        if(!pending || budget<=0) return;
        std::vector<int> order;
        for(int i=0;i<size();++i) if(chunks[i].dirty) order.push_back(i);
        auto distance=[&](int i){auto p=origin(i);int x=p[0]+N/2-center[0],y=p[1]+N/2-center[1],z=p[2]+N/2-center[2];return x*x+y*y+z*z;};
        const int count=std::min(budget,int(order.size()));
        std::partial_sort(order.begin(),order.begin()+count,order.end(),[&](int a,int b){return distance(a)<distance(b);});
        for(int j=0;j<count;++j){int i=order[j];rebuild(i);chunks[i].dirty=false;}
        pending=count<int(order.size());
    }
    template<class F> void updateDirty(F&& rebuild) {
        if (!pending) return;
        for (int i=0; i<size(); ++i) {
            if (!chunks[i].dirty) continue;
            rebuild(i);
            chunks[i].dirty=false;
        }
        pending=false;
    }
};
} // namespace voxel
