#pragma once
#include "world.hpp"
#include <algorithm>
#include <deque>
#include <cmath>

namespace voxel {
// Simulação discreta, sem dependência de SDL, da câmera ou da GPU.
class Physics {
    using Id=std::uint32_t;
    Point size{};
    std::vector<bool> queued, seen, anchored, unsupported;
    std::deque<Id> active;
    std::vector<Id> seeds, stack, visited, grounded, falling;
    unsigned phase{};
    int scanChunk=0;
    double accumulator{};

    // A ordenação destes índices sobe de Y=0 até o teto.
    Id id(Point p) const { return Id(p[0]+size[0]*(p[2]+size[2]*p[1])); }
    Point point(Id i) const {
        return {int(i%size[0]),int(i/size[0]/size[2]),int(i/size[0]%size[2])};
    }
    void wake(const World& w,Point p) {
        if (!level(w.get(p))) return;
        auto key=id(p);
        if (!queued[key]) {queued[key]=true;active.push_back(key);}
    }
    void nearby(const World& w,Point p,bool checkStructure=false) {
        auto visit=[&](Point q) {
            Block b=w.get(q);
            if (level(b)) wake(w,q);
            if (checkStructure && solid(b) && q[1]) seeds.push_back(id(q));
        };
        visit(p);
        for (int d=0;d<3;++d) for (int s:{-1,1}) visit(shifted(p,d,s));
    }
    void transfer(World& w,Point a,Point b,int amount) {
        w.write(a,water(level(w.get(a))-amount),false);
        w.write(b,water(level(w.get(b))+amount),false);
        nearby(w,a); nearby(w,b);
    }
    void flow(World& w,Point p) {
        int n=level(w.get(p));
        if (!n) return;
        Point bottom=shifted(p,1,-1);
        Block below=w.get(bottom);
        if (p[1]>0 && !solid(below) && level(below)<8) {
            int moved=std::min(n,8-level(below));
            transfer(w,p,bottom,moved);
            n-=moved;
            if (!n) return;
        }
        // A ordem rotativa evita favorecer sempre o mesmo lado da corrente.
        for (int i=0;i<4 && n>0;++i) {
            int k=(i+phase)%4;
            Point q=shifted(p,(k&1)?2:0,k<2?1:-1);
            if (!w.valid(q) || solid(w.get(q))) continue;
            int delta=n-level(w.get(q));
            int amount=delta>1 ? delta/2 : 0;
            // A última unidade pode transpor uma borda se houver uma queda livre.
            if (n==1 && delta==1 && q[1]>0 && w.get(shifted(q,1,-1))==Block::Air)
                amount=1;
            if (amount) {transfer(w,p,q,amount); n-=amount;}
        }
    }
    // DFS iterativa. Uma rota até Y=0 basta para comprovar o apoio.
    void inspect(const World& w,Id start) {
        if (anchored[start] || unsupported[start] || !solid(w.get(point(start)))) return;
        stack.clear(); visited.clear();
        auto add=[&](Id i) {
            if (seen[i]) return;
            stack.push_back(i); visited.push_back(i); seen[i]=true;
        };
        add(start);
        bool stable=false;
        while (!stack.empty()) {
            Id i=stack.back(); stack.pop_back();
            Point p=point(i);
            if (p[1]==0 || anchored[i]) {stable=true; break;}
            // A busca em profundidade visita a direção para baixo primeiro.
            for (int d:{1,0,2}) for (int s:{1,-1}) {
                if (d==1 && s<0) continue;
                Point q=shifted(p,d,s);
                if (solid(w.get(q))) add(id(q));
            }
            Point down=shifted(p,1,-1);
            if (solid(w.get(down))) add(id(down));
        }
        for (Id i:visited) {
            seen[i]=false;
            if (stable) {
                if (!anchored[i]) {anchored[i]=true; grounded.push_back(i);}
            } else {
                unsupported[i]=true;
                falling.push_back(i);
            }
        }
    }
    void gravity(World& w) {
        if (seeds.empty()) return;
        // Descubra todos os grupos antes de mover qualquer célula.
        for (auto seed:seeds) inspect(w,seed);
        seeds.clear();
        for (Id i:grounded) anchored[i]=false;
        grounded.clear();
        std::sort(falling.begin(),falling.end());
        for (Id i:falling) {
            Point a=point(i), b=shifted(a,1,-1);
            // A ordem de baixo para cima libera cada destino da coluna.
            // Trocar, em vez de apagar, desloca inclusive a água parcial.
            Block material=w.get(a), displaced=w.get(b);
            w.write(b,material,false);
            w.write(a,displaced,false);
            nearby(w,a); nearby(w,b);
            unsupported[i]=false;
            seeds.push_back(id(b));
            ++stats.fallen;
        }
        falling.clear();
    }
public:
    static constexpr double Step=1.0/12.0;
    static constexpr unsigned Budget=2048;
    struct Stats { unsigned ticks{},fallen{},waterVisits{}; } stats;

    void scan(World& w,int budget) {
        int stop=std::min(w.size(),scanChunk+budget);
        for(;scanChunk<stop;++scanChunk){
            auto o=w.origin(scanChunk);const auto& cells=w.chunk(scanChunk).cells;
            for(int j=0;j<int(cells.size());++j){
                Block b=cells[j];if(b==Block::Air)continue;
                Point p{o[0]+j%N,o[1]+j/(N*N),o[2]+j/N%N};
                if(level(b))wake(w,p);
                if(solid(b)&&p[1]&&!solid(j>=N*N?cells[j-N*N]:w.get({p[0],p[1]-1,p[2]})))seeds.push_back(id(p));
            }
        }
    }
    void init(World& w,bool progressive=false) {
        *this=Physics{};
        size=w.extent();
        const auto count=size[0]*size[1]*size[2];
        for (auto* bits:{&queued,&seen,&anchored,&unsupported}) bits->resize(count);
        w.tracking=true; w.edits.clear();
        if(!progressive)scan(w,w.size());
    }
    void tick(World& w) {
        ++stats.ticks;
        for (Point p:w.edits) nearby(w,p,true);
        w.edits.clear();
        gravity(w);
        // Atualização assíncrona determinística. Reentradas ficam na cauda.
        const auto work=std::min<std::size_t>(active.size(),Budget);
        for (std::size_t i=0;i<work;++i) {
            auto cell=active.front(); active.pop_front();
            queued[cell]=false; flow(w,point(cell)); ++stats.waterVisits;
        }
        phase=(phase+1)%4;
    }
    void advance(World& w,double seconds) {
        if(scanChunk<w.size()){scan(w,8);return;}
        accumulator+=std::clamp(seconds,0.0,Step*3);
        while (accumulator+1.e-10>=Step) {
            tick(w);
            accumulator-=Step;
        }
    }
    std::size_t pendingWater() const { return active.size(); }
};
} // namespace voxel
