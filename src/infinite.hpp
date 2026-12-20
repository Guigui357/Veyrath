#pragma once
#include "procedural.hpp"
#include "survival.hpp"
#include <map>
#include <fstream>
#include <filesystem>
namespace voxel {
struct Infinite {
    bool active=false;
    int ox=0, oz=0;
    uint32_t seed=0;
    std::map<Point,Block> changes;
    World baseline{{9,2,9}};
    int height(int x,int z) const {
        double a=(seed&65535)*.013,b=(seed>>16)*.017;
        return std::clamp(int(12+4*std::sin(x*.075+a)+3*std::cos(z*.09+b)+3*std::sin((double(x)+z)*.045+a+b)),5,24);
    }
    uint32_t hash(int x,int z) const { uint32_t h=uint32_t(x)*0x9e3779b9u ^ uint32_t(z)*0x85ebca6bu ^ seed; h^=h>>16;h*=0x7feb352du;return h^(h>>15); }
    void fill(World& w) {
        using enum Block;
        baseline=World{{9,2,9}};
        for(int z=0;z<144;++z) for(int x=0;x<144;++x){
            int h=height(x+ox,z+oz);
            for(int y=0;y<=h;++y) baseline.set({x,y,z},y==h?(h<=7?Sand:h>=20?Snow:Grass):y<h-3?Rock:Soil);
            for(int y=h+1;y<=7;++y) baseline.set({x,y,z},Water);
        }
        for(int z=-1;z<=144;++z) for(int x=-1;x<=144;++x){
            int gx=x+ox,gz=z+oz; if(gx%6||gz%6) continue;
            auto r=hash(gx,gz); int h=height(gx,gz); if(r%100<60||h<=7||h>=20) continue;
            for(int y=1;y<=4;++y) baseline.set({x,h+y,z},Bark);
            for(int y=3;y<=5;++y) for(int dx=-1;dx<=1;++dx) for(int dz=-1;dz<=1;++dz) if(y==5||dx||dz) baseline.set({x+dx,h+y,z+dz},r%4?Pine:Honey);
        }
        w=baseline;
        for(auto& [p,b]:changes) w.set({p[0]-ox,p[1],p[2]-oz},b);
        w.invalidate();
    }
    void collect(const World& w) {
        for(int i=0;i<w.size();++i){auto o=w.origin(i);auto& a=w.chunk(i).cells;auto& b=baseline.chunk(i).cells;
            for(int j=0;j<int(a.size());++j){Point p{o[0]+j%16+ox,o[1]+j/256,o[2]+j/16%16+oz};if(a[j]!=b[j]) changes[p]=a[j];else changes.erase(p);}
        }
    }
    bool shift(World& w,Camera& c){
        int dx=c.eye.x<40?-48:c.eye.x>104?48:0,dz=c.eye.z<40?-48:c.eye.z>104?48:0;
        if(!active||(!dx&&!dz)||std::abs(double(ox)+dx)>999999000||std::abs(double(oz)+dz)>999999000)return false;
        collect(w);ox+=dx;oz+=dz;c.eye.x-=dx;c.eye.z-=dz;fill(w);return true;
    }
    bool save(const std::string& path,const World& w,const Camera& c,const Survival& s,int selected,bool third){
        if(!active||path.empty())return false;collect(w);
        std::ofstream f(path+".tmp",std::ios::binary|std::ios::trunc);
        f<<"VEYRATH62 "<<seed<<' '<<ox<<' '<<oz<<' '<<c.eye.x<<' '<<c.eye.y<<' '<<c.eye.z<<' '<<c.yaw<<' '<<c.pitch<<' '<<s.enabled<<' '<<s.energy<<' '<<s.food<<' '<<s.health<<' '<<s.clock<<' '<<selected<<' '<<third<<' ';
        for(int n:s.stock)f<<n<<' '; f<<changes.size()<<'\n';
        for(auto& [p,b]:changes)f<<p[0]<<' '<<p[1]<<' '<<p[2]<<' '<<int(b)<<'\n';
        f.close();if(!f)return false;std::error_code ec;std::filesystem::rename(path+".tmp",path,ec);return !ec;
    }
    bool load(const std::string& path,World& w,Camera& c,Survival& s,int& selected,bool& third){
        std::ifstream f(path); Infinite next; Camera cam; Survival sv; int sel;bool view;std::string magic;size_t count;
        if(!(f>>magic>>next.seed>>next.ox>>next.oz>>cam.eye.x>>cam.eye.y>>cam.eye.z>>cam.yaw>>cam.pitch>>sv.enabled>>sv.energy>>sv.food>>sv.health>>sv.clock>>sel>>view)||magic!="VEYRATH62")return false;
        for(int& n:sv.stock)if(!(f>>n)||n<0||n>9999)return false;
        if(!(f>>count)||count>2000000||sel<0||sel>=6||!std::isfinite(cam.eye.x)||!std::isfinite(cam.eye.y)||!std::isfinite(cam.eye.z)||cam.eye.x<0||cam.eye.x>=144||cam.eye.z<0||cam.eye.z>=144||cam.eye.y<0||cam.eye.y>=32||std::abs(double(next.ox))>1000000000||std::abs(double(next.oz))>1000000000)return false;
        for(size_t i=0;i<count;++i){Point p;int b;if(!(f>>p[0]>>p[1]>>p[2]>>b)||p[1]<0||p[1]>=32||b<0||b>int(Block::Water)||std::abs(double(p[0]))>1000000000||std::abs(double(p[2]))>1000000000)return false;next.changes[p]=Block(b);}
        next.active=true;next.fill(w);*this=std::move(next);c=cam;s=sv;selected=sel;third=view;return true;
    }
};
}
