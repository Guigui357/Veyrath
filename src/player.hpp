#pragma once
#include "raycast.hpp"

namespace voxel {
// A origem da simulação e do raycast é sempre o olho, mesmo em terceira pessoa.
struct Player {
    static constexpr float Radius=.34f, Eye=1.60f, Head=.25f, Speed=6.f;
    static constexpr float Step=1.f/60, Gravity=24.f, JumpSpeed=8.2f;
    static constexpr float Eps=.0001f;
    static constexpr Vec3 lower{Radius,Eye,Radius}, upper{Radius,Head,Radius};

    float vy{};
    bool grounded{};
    double accumulator{};
    bool queued{};

    static Point begin(Vec3 p) { return cellAt(p+lower*(-1)+Vec3{Eps,Eps,Eps}); }
    static Point end(Vec3 p) { return cellAt(p+upper+Vec3{-Eps,-Eps,-Eps}); }

    static bool occupies(Vec3 eye,Point cell) {
        const Point lo=begin(eye),hi=end(eye);
        for(int i=0;i<3;++i) if(cell[i]<lo[i] || cell[i]>hi[i]) return false;
        return true;
    }
    static bool blocked(const World& w,Point b) { return !w.valid(b) || solid(w.get(b)); }

    static bool free(const World& w,Vec3 p) {
        const auto lo=begin(p), hi=end(p);
        for(int y=lo[1];y<=hi[1];++y) for(int z=lo[2];z<=hi[2];++z)
            for(int x=lo[0];x<=hi[0];++x) if(blocked(w,{x,y,z})) return false;
        return true;
    }
    // Só usada ao nascer ou quando uma estrutura móvel invade o corpo.
    bool recover(const World& w,Camera& c) {
        if (free(w,c.eye)) return true;
        const auto size=w.extent();
        const auto center=cellAt(c.eye);
        for (int r=0;r<=5;++r) for(int z=-r;z<=r;++z) for(int x=-r;x<=r;++x) {
            if (std::max(std::abs(x),std::abs(z))!=r) continue;
            for(int y=size[1]-2;y>=0;--y) {
                Vec3 p{center[0]+x+.5f,y+Eye,center[2]+z+.5f};
                if (!free(w,p) || free(w,p+Vec3{0,-.002f,0})) continue;
                c.eye=p; vy=0; grounded=true;
                return true;
            }
        }
        return false;
    }
    // Um deslocamento por eixo nunca chega a uma célula inteira em 1/60 s.
    // Só a face de avanço pode tocar um bloco novo. Preserva os outros dois eixos.
    static bool slide(const World& w,Vec3& p,int axis,float delta) {
        if (!delta) return false;
        float& coord=axis==0?p.x:axis==1?p.y:p.z;
        coord+=delta;
        Point lo=begin(p), hi=end(p);
        const int face=delta>0?hi[axis]:lo[axis];
        lo[axis]=hi[axis]=face;
        for(int y=lo[1];y<=hi[1];++y) for(int z=lo[2];z<=hi[2];++z)
            for(int x=lo[0];x<=hi[0];++x) if(blocked(w,{x,y,z})) {
                const float extent=axis==1?(delta>0?Head:Eye):Radius;
                coord=delta>0 ? face-extent : face+1+extent;
                return true;
            }
        return false;
    }
    void step(const World& w,Camera& c,Vec3 axes,bool jump) {
        if (!recover(w,c)) return;
        auto& p=c.eye;
        const auto v=c.right()*axes.x+c.heading()*axes.z;
        const float stride=Speed*Step/std::sqrt(std::max(1.f,v.dot(v)));
        grounded=!free(w,p+Vec3{0,-.002f,0});
        if (jump && grounded) vy=JumpSpeed;
        slide(w,p,0,v.x*stride);
        slide(w,p,2,v.z*stride);
        vy=std::max(-26.f,vy-Gravity*Step);
        const bool hit=slide(w,p,1,vy*Step);
        grounded=hit && vy<0;
        if(hit) vy=0;
    }
    void advance(const World& w,Camera& c,Vec3 axes,bool jump,double seconds) {
        queued|=jump;
        accumulator+=std::clamp(seconds,0.,.1);
        while(accumulator+1e-10>=1./60) {
            step(w,c,axes,queued);
            queued=false;
            accumulator-=1./60;
        }
    }
};

struct View { Camera camera; bool showBody; };
inline View cameraView(const World& w,const Camera& eyes,bool third,float range) {
    if (!third) return {eyes,false};
    const auto dir=eyes.front();
    const auto delta=dir*(-4.53f)+eyes.right()*1.42f+Vec3{0,.73f,0};
    Camera view=eyes;
    // Volume de segurança ao redor da lente, inclusive nos cantos das paredes.
    for (int i=1;i<=48;++i) {
        const auto p=eyes.eye+delta*(i/48.f);
        auto lo=cellAt(p+Vec3{-.16f,-.16f,-.16f}),hi=cellAt(p+Vec3{.16f,.16f,.16f});
        bool clear=true;
        for (int y=lo[1];y<=hi[1];++y) for (int z=lo[2];z<=hi[2];++z)
            for(int x=lo[0];x<=hi[0];++x) if(Player::blocked(w,{x,y,z})) clear=false;
        if (!clear) break;
        view.eye=p;
    }
    const auto offset=view.eye+eyes.eye*(-1);
    if (offset.dot(offset)<1.15f*1.15f) return {eyes,false};
    // A mira em tela continua no ponto que o raycast do servidor selecionou.
    Vec3 aim=dir*range+offset*(-1);
    view.yaw=std::atan2(aim.x,-aim.z);
    view.pitch=std::atan2(aim.y,std::hypot(aim.x,aim.z));
    return {view,true};
}
} // namespace voxel
