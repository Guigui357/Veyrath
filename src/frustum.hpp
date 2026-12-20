#pragma once
#include "world.hpp"

namespace voxel {
struct Frustum {
    std::array<std::array<float,4>,6> planes{};
    explicit Frustum(const std::array<float,16>& m) {
        // Linhas 4 ± 1, 4 ± 2 e 4 ± 3 de P*V, armazenada por colunas.
        for (int i=0; i<6; ++i) for (int c=0; c<4; ++c)
            planes[i][c]=m[4*c+3]+(i%2 ? -1.f : 1.f)*m[4*c+i/2];
    }
    bool visible(Point base) const {
        for (const auto& plane:planes) {
            float best=plane[3];
            for (int d=0; d<3; ++d)
                best+=plane[d]*(base[d]+(plane[d]>0 ? N : 0));
            if (best < -0.0001f) return false;
        }
        return true;
    }
};
} // namespace voxel
