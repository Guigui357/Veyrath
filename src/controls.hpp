#pragma once
#include "raycast.hpp"

namespace voxel {
constexpr std::array<Block,6> Palette{Block::Grass,Block::Brick,Block::Amber,Block::Bark,Block::Jade,Block::Water};
struct Pos {
    float x{},y{};
    Pos operator+(Pos b) const {return {x+b.x,y+b.y};}
    Pos operator-(Pos b) const {return {x-b.x,y-b.y};}
    Pos operator*(float k) const {return {x*k,y*k};}
    float length() const {return std::hypot(x,y);}
};
struct Layout {
    float scale=1;
    Pos stick{},up{},camera{},mine{},build{},bar{},shatter{};
    Pos slot(int i) const { return bar+Pos{(i-2.5f)*53.f*scale,0}; }
    static Layout fit(float x,float y,float w,float h) {
        bool compact=w<h*1.48f;
        const float s=compact ? std::min(w/390,h/530) : std::min(w/730,h/420);
        const float bottom=y+h-(compact ? 156 : 90)*s;
        const float right=x+w;
        return {s,{x+85*s,bottom},{right-50*s,bottom-116*s},
                {right-50*s,bottom-60*s},{right-124*s,bottom-5*s},
                {right-50*s,bottom+8*s},{x+.5f*w,y+h-39*s},{right-49*s,y+42*s}};
    }
};
enum class Role { None, Walk, Look, Jump, Camera, Mine, Build, Shatter };
struct Pointer {
    std::uint64_t device{},finger{};
    bool operator==(const Pointer&) const=default;
};
struct Contact { Pointer id{}; Role role{}; Pos last{}; };
struct Controls {
    Layout ui{};
    int selected=2;
    bool jumpPressed{},changeView{};
    std::array<Contact,7> active{};
    Pos stick{},turn{};
    bool held(Role r) const {
        for (const auto& c:active) if (c.role==r) return true;
        return false;
    }
    int slotAt(Pos p) const {
        for (int i=0;i<int(Palette.size());++i) {
            auto a=p-ui.slot(i);
            if (std::abs(a.x)<=25*ui.scale && std::abs(a.y)<=26*ui.scale) return i;
        }
        return -1;
    }
    void cancel() { active={}; stick=turn={}; jumpPressed=changeView=false; }
    void lift(Pointer id) {
        for (auto& c:active) if (c.role!=Role::None && c.id==id) {
            if (c.role==Role::Walk) stick={};
            c={};
        }
    }
    void move(Pointer id, Pos p) {
        for (auto& c:active) if (c.role!=Role::None && c.id==id) {
            if (c.role==Role::Walk) {
                auto v=(p-ui.stick)*(1.f/(48*ui.scale));
                float r=v.length();
                stick=r<=.12f ? Pos{} : v*(std::min(1.f,(r-.12f)/.88f)/r);
            }
            if (c.role==Role::Look) turn=turn+(p-c.last)*(.005f/ui.scale);
            c.last=p;
        }
    }
    std::optional<Action> press(Pointer id, Pos p) {
        for (const auto& c:active) if (c.role!=Role::None && c.id==id) return {};
        int slot=slotAt(p);
        if (slot>=0) {selected=slot; return {};}
        auto near=[&](Pos center,float r){return (p-center).length()<=r*ui.scale;};
        Role role=near(ui.shatter,27) ? Role::Shatter : near(ui.stick,74) ? Role::Walk : near(ui.up,27) ? Role::Jump :
            near(ui.camera,27) ? Role::Camera : near(ui.mine,36) ? Role::Mine :
            near(ui.build,36) ? Role::Build : Role::Look;
        if (held(role)) return {};
        for (auto& c:active) if (c.role==Role::None) {
            c={id,role,p};
            move(id,p);
            if (role==Role::Jump) jumpPressed=true;
            if (role==Role::Camera) changeView=true;
            if (role==Role::Shatter) return Action::Shatter;
            if (role==Role::Mine) return Action::Break;
            if (role==Role::Build) return Action::Place;
            break;
        }
        return {};
    }
    Vec3 movement() const {
        return {stick.x,0,-stick.y};
    }
};
} // namespace voxel
