#pragma once
#include "controls.hpp"
#include <string>

namespace voxel {
struct LinkUI {
    enum Status {Solo, Dialing, Online, Invalid, Failed};
    Status state=Solo;
    bool open{},denied{};
    int me{},count{},percent{};
    unsigned ping{};
    std::string address;
    Pos tab{},center{};
    float scale=1;
    static constexpr char digits[]="123456789.0:";
    void layout(float x,float y,float w,float h,float s) {
        scale=s;
        tab={x+14*s,y+13*s};
        center={x+.5f*w,y+.5f*h};
    }
    float tabWidth() const {return state==Online ? 175 : 94;}
    bool onTab(Pos p) const {
        Pos r=(p-tab)*(1/scale);
        return r.x>=0 && r.x<=tabWidth() && r.y>=0 && r.y<=40;
    }
    Pos key(int i) const {return {(i%3-1)*100.f,-39.f+(i/3)*47};}
    char tap(Pos p) const {
        Pos q=(p-center)*(1/scale);
        auto inside=[q](Pos b,float w,float h){
            return std::abs(q.x-b.x)<=w*.5f && std::abs(q.y-b.y)<=h*.5f;
        };
        if (inside({131,-154},42,42) || !inside({},336,382)) return 'x';
        if (state==Online || state==Dialing) return inside({0,151},292,48) ? 'q' : 0;
        if (inside({-103,151},88,48)) return '<';
        if (inside({49,151},194,48)) return '>';
        for(int i=0;i<12;++i) if (inside(key(i),94,43)) return digits[i];
        return 0;
    }
    void type(char ch) {
        if (ch=='<') { if(!address.empty()) address.pop_back(); }
        else if (address.size()<21 && ((ch>='0' && ch<='9') || ch=='.' || ch==':'))
            address.push_back(ch);
        if (state==Invalid || state==Failed) state=Solo;
    }
};
} // namespace voxel
