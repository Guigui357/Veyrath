#pragma once
#include "camera.hpp"
#include "world.hpp"
#include <limits>
#include <optional>

namespace voxel {
constexpr float Reach=8.f;
enum class Action { Break, Place, Shatter };
struct Hit {
    Point cell, normal;
    float distance;
    Block block;
    Point adjacent() const {
        return {cell[0]+normal[0],cell[1]+normal[1],cell[2]+normal[2]};
    }
};

inline Point cellAt(Vec3 p) {
    return {int(std::floor(p.x)),int(std::floor(p.y)),int(std::floor(p.z))};
}

// DDA de Amanatides e Woo. Cada passo cruza a próxima fronteira da grade.
inline std::optional<Hit> raycast(const World& world, Vec3 origin, Vec3 direction,
                                  float reach=Reach) {
    const double length=std::hypot(double(direction.x),double(direction.y),double(direction.z));
    if (!(length>0) || !std::isfinite(length) || !(reach>=0 && reach<=Reach)) return {};
    std::array<double,3> o{origin.x,origin.y,origin.z};
    for (auto x:o) if (!std::isfinite(x) || std::abs(x)>1.e8) return {};
    std::array<double,3> v{direction.x/length,direction.y/length,direction.z/length};
    Point cell=cellAt(origin), step{}, normal{};
    std::array<double,3> next{}, delta{};
    for (int d=0;d<3;++d) {
        if (v[d]==0) {
            next[d]=delta[d]=std::numeric_limits<double>::infinity();
            continue;
        }
        step[d]=v[d]>0 ? 1 : -1;
        delta[d]=1/std::abs(v[d]);
        next[d]=(cell[d]+(step[d]>0)-o[d])/v[d];
    }
    double t=0;
    for (;;) {
        Block b=world.get(cell);
        if (solid(b)) return Hit{cell,normal,float(t),b};
        if (level(b)) {
            const double top=cell[1]+level(b)*.125;
            if (o[1]+t*v[1]<=top+1.e-10) return Hit{cell,normal,float(t),b};
            if (v[1]<0) {
                double surface=(top-o[1])/v[1];
                if (surface<=std::min({next[0],next[1],next[2],double(reach)}))
                    return Hit{cell,{0,1,0},float(surface),b};
            }
        }
        t=std::min({next[0],next[1],next[2]});
        if (t>reach) return {};
        normal={};
        bool first=true;
        // Em arestas e cantos, salte juntas as fronteiras empatadas.
        // A normal usa prioridade X, Y, Z para escolher uma única face.
        for (int d=0;d<3;++d) if (next[d]<=t+1.e-10) {
            cell[d]+=step[d];
            next[d]+=delta[d];
            if (first) normal[d]=-step[d];
            first=false;
        }
    }
}

// Fragmentação local. As células de líquido ficam disponíveis para escoar.
inline int shatter(World& world,Point center) {
    int changed=0;
    for (int y=-2;y<=2;++y) for (int z=-2;z<=2;++z) for (int x=-2;x<=2;++x) {
        if (x*x+y*y+z*z>4) continue;
        Point p{center[0]+x,center[1]+y,center[2]+z};
        if (solid(world.get(p))) {
            world.set(p,Block::Air);
            ++changed;
        }
    }
    return changed;
}

inline bool edit(World& world, const Camera& camera, Action action, Block material) {
    auto hit=raycast(world,camera.eye,camera.front());
    if (!hit) return false;
    if (action==Action::Shatter) return shatter(world,hit->cell)>0;
    if (action==Action::Break) {
        world.set(hit->cell,Block::Air);
        return true;
    }
    const auto p=hit->adjacent();
    if (material==Block::Air || !world.valid(p) || world.get(p)!=Block::Air ||
        p==cellAt(camera.eye)) return false;
    world.set(p,material);
    return true;
}
} // namespace voxel
