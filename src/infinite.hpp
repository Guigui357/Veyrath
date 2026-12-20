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
    // Same terrain and tree rules as 6.2, restricted to the requested chunk.
    Chunk generateChunk(Point o) const {
        using enum Block;
        Chunk chunk;
        for(int z=0;z<N;++z) for(int x=0;x<N;++x){
            int gx=ox+o[0]+x,gz=oz+o[2]+z,h=height(gx,gz);
            int tx=gx, tz=gz;
            auto nearest=[](int v){int r=(v%6+6)%6;return r<=3?v-r:v+6-r;};
            tx=nearest(gx);tz=nearest(gz);
            int th=height(tx,tz);auto r=hash(tx,tz);
            bool tree=std::abs(gx-tx)<=1 && std::abs(gz-tz)<=1 && r%100>=60 && th>7 && th<20;
            for(int y=0;y<N;++y){
                int gy=o[1]+y;Block b=gy<=h?(gy==h?(h<=7?Sand:h>=20?Snow:Grass):gy<h-3?Rock:Soil):gy<=7?Water:Air;
                if(tree){
                    int dy=gy-th;bool center=tx==gx&&tz==gz;
                    if(center && dy>=1&&dy<=4)b=Bark;
                    if(dy>=3&&dy<=5&&(dy==5||!center))b=r%4?Pine:Honey;
                }
                chunk.at({x,y,z})=b;
            }
        }
        return chunk;
    }
    void applyChanges(World& w,int dx=0,int dz=0,bool onlyNew=false) const {
        for(auto it=changes.lower_bound({ox,-2147483647,-2147483647});it!=changes.end() && it->first[0]<ox+144;++it){
            auto p=it->first;p[0]-=ox;p[2]-=oz;
            if(!w.valid(p))continue;
            if(onlyNew && w.valid({p[0]+dx,p[1],p[2]+dz}))continue;
            w.set(p,it->second);
        }
    }
    void fill(World& w) {
        baseline=World{{9,2,9}};
        for(int i=0;i<baseline.size();++i)baseline.replaceChunk(i,generateChunk(baseline.origin(i)),true);
        w=baseline;applyChanges(w);w.invalidate();
    }
    void collect(const World& w) {
        // Remove old records for the active window once, not one tree lookup per voxel.
        for(auto it=changes.lower_bound({ox,-2147483647,-2147483647});it!=changes.end() && it->first[0]<ox+144;){
            if(it->first[2]>=oz&&it->first[2]<oz+144)it=changes.erase(it);else ++it;
        }
        for(int i=0;i<w.size();++i){auto o=w.origin(i);auto& a=w.chunk(i).cells;auto& b=baseline.chunk(i).cells;
            if(a==b)continue;
            for(int j=0;j<int(a.size());++j)if(a[j]!=b[j]){
                Point p{o[0]+j%16+ox,o[1]+j/256,o[2]+j/16%16+oz};changes[p]=a[j];
            }
        }
    }
    bool shift(World& w,Camera& c){
        int dx=c.eye.x<40?-16:c.eye.x>104?16:0,dz=c.eye.z<40?-16:c.eye.z>104?16:0;
        if(!active||(!dx&&!dz)||std::abs(double(ox)+dx)>999999000||std::abs(double(oz)+dz)>999999000)return false;
        collect(w);ox+=dx;oz+=dz;c.eye.x-=dx;c.eye.z-=dz;
        World next{{9,2,9}}, nextBase{{9,2,9}};
        for(int i=0;i<next.size();++i){
            int previous=next.previousChunk(i,dx,dz);
            if(previous>=0){
                nextBase.replaceChunk(i,baseline.chunk(previous),true);
                next.replaceChunk(i,w.chunk(previous),w.chunk(previous).dirty||next.seamChanged(i,dx,dz));
            }else{
                auto generated=generateChunk(next.origin(i));
                nextBase.replaceChunk(i,generated,true);next.replaceChunk(i,generated,true);
            }
        }
        baseline=std::move(nextBase); w=std::move(next);applyChanges(w,dx,dz,true);return true;
    }
    bool save(const std::string& path,const World& w,const Camera& c,const Survival& s,int selected,bool third){
        if(!active||path.empty())return false;collect(w);
        {
            std::ifstream previous(path);
            std::string header;
            if(previous>>header && header=="VEYRATH62"){
                std::error_code error;
                std::filesystem::copy_file(path,path+".62.bak",std::filesystem::copy_options::skip_existing,error);
                if(error)return false;
            }
        }
        std::ofstream f(path+".tmp",std::ios::binary|std::ios::trunc);
        f<<"VEYRATH63 "<<seed<<' '<<ox<<' '<<oz<<' '<<c.eye.x<<' '<<c.eye.y<<' '<<c.eye.z<<' '<<c.yaw<<' '<<c.pitch<<' '<<s.enabled<<' '<<s.energy<<' '<<s.food<<' '<<s.health<<' '<<s.clock<<' '<<selected<<' '<<third<<' ';
        for(int n:s.stock)f<<n<<' '; f<<changes.size()<<'\n';
        for(auto& [p,b]:changes)f<<p[0]<<' '<<p[1]<<' '<<p[2]<<' '<<int(b)<<'\n';
        f.close();if(!f)return false;std::error_code ec;std::filesystem::rename(path+".tmp",path,ec);return !ec;
    }
    bool load(const std::string& path,World& w,Camera& c,Survival& s,int& selected,bool& third){
        std::ifstream f(path); Infinite next; Camera cam; Survival sv; int sel;bool view;std::string magic;size_t count;
        if(!(f>>magic>>next.seed>>next.ox>>next.oz>>cam.eye.x>>cam.eye.y>>cam.eye.z>>cam.yaw>>cam.pitch>>sv.enabled>>sv.energy>>sv.food>>sv.health>>sv.clock>>sel>>view)||(magic!="VEYRATH62"&&magic!="VEYRATH63"))return false;
        for(int i=0;i<(magic=="VEYRATH62"?6:9);++i){int& n=sv.stock[i];if(!(f>>n)||n<0||n>9999)return false;}
        if(!(f>>count)||count>2000000||sel<0||sel>=9||!std::isfinite(cam.eye.x)||!std::isfinite(cam.eye.y)||!std::isfinite(cam.eye.z)||cam.eye.x<0||cam.eye.x>=144||cam.eye.z<0||cam.eye.z>=144||cam.eye.y<0||cam.eye.y>=32||std::abs(double(next.ox))>1000000000||std::abs(double(next.oz))>1000000000)return false;
        for(size_t i=0;i<count;++i){Point p;int b;if(!(f>>p[0]>>p[1]>>p[2]>>b)||p[1]<0||p[1]>=32||b<0||b>int(Block::LampOn)||std::abs(double(p[0]))>1000000000||std::abs(double(p[2]))>1000000000)return false;next.changes[p]=Block(b);}
        next.active=true;next.fill(w);*this=std::move(next);c=cam;s=sv;selected=sel;third=view;return true;
    }
};
}
