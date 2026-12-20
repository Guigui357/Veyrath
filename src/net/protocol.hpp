#pragma once
#include <enet/enet.h>
#include "../controls.hpp"
#include "../player.hpp"
#include <bit>
#include <string>
#include <string_view>
#include <span>
#include <memory>

namespace voxel::net {
using U32=std::uint32_t;
using Bytes=std::vector<Byte>;
using Cells=decltype(Chunk::cells);
constexpr Point Grid{9,2,9};
constexpr int ChunkCount=Grid[0]*Grid[1]*Grid[2], Players=8, Port=24680;
constexpr U32 Version=0x56584C06;
constexpr int Hz=60, SnapshotPeriod=3;
enum class Msg : Byte { Hello=1, Full, Runs, Changes, Commit, Ack, Input, Roster, Edit, Result, Jump };
enum class Result : Byte { Applied, Stale, Cooldown, Denied };
constexpr Byte Ordered=0, Realtime=1;
struct Runtime {
    const bool ok=enet_initialize()==0;
    ~Runtime(){if(ok) enet_deinitialize();}
};
using Host=std::unique_ptr<ENetHost,decltype(&enet_host_destroy)>;
inline Host create(const ENetAddress* address,int count) {
    Host host(enet_host_create(address,count,2,0,0),enet_host_destroy);
    if (host) {
        host->maximumPacketSize=8192;
        host->maximumWaitingData=2*1024*1024;
    }
    return host;
}
inline bool endpoint(std::string_view s,ENetAddress& out,bool binding=false) {
    auto split=s.find(':');
    if (s.empty() || s.size()>21 || split==0) return false;
    std::string ip(s.substr(0,split));
    if (ip.size()>15 || enet_address_set_host_ip(&out,ip.c_str())<0) return false;
    if (!binding && (out.host==ENET_HOST_ANY || out.host==ENET_HOST_BROADCAST)) return false;
    int port=Port;
    if (split!=s.npos) {
        const auto suffix=s.substr(split+1);
        if (suffix.empty() || suffix.size()>5) return false;
        port=0;
        for (char c:suffix) {
            if (c<'0'||c>'9') return false;
            port=port*10+c-'0';
        }
        if (port<1 || port>65535) return false;
    }
    out.port=enet_uint16(port);
    return true;
}

// Inteiros em ordem de rede. Nenhum objeto C++ é enviado como memória bruta.
struct Writer {
    Bytes bytes;
    explicit Writer(Msg msg){bytes.reserve(40); byte(Byte(msg));}
    void byte(Byte n){bytes.push_back(n);}
    void word(U32 n){byte(Byte(n>>8));byte(Byte(n));}
    void number(U32 n){word(n>>16);word(n);}
    void real(float f){number(std::bit_cast<U32>(f));}
    void view(const Camera& c) {
        real(std::remainder(c.yaw,6.28318530718f)); real(c.pitch);
    }
    void camera(const Camera& c) { real(c.eye.x); real(c.eye.y); real(c.eye.z); view(c); }
};
struct Reader {
    std::span<const Byte> bytes;
    bool good=true;
    explicit Reader(std::span<const Byte> data):bytes(data){}
    explicit Reader(const ENetPacket* p): bytes(p->data,p->dataLength){}
    Byte byte() {
        if (bytes.empty()){good=false;return 0;}
        Byte n=bytes.front();bytes=bytes.subspan(1);return n;
    }
    U32 word(){U32 n=byte();return (n<<8)|byte();}
    U32 number(){U32 n=word();return (n<<16)|word();}
    float real(float limit) {
        float f=std::bit_cast<float>(number());
        if (!std::isfinite(f) || std::abs(f)>limit) { good=false;return 0; }
        return f;
    }
    void view(Camera& c){c.yaw=real(3.142f);c.pitch=real(1.55f);}
    void camera(Camera& c){
        c.eye={real(144),real(32),real(144)};
        if(c.eye.x<0 || c.eye.y<0 || c.eye.z<0) good=false;
        view(c);
    }
    bool done() const {return good && bytes.empty();}
};
inline bool send(ENetPeer* peer,const Writer& w,Byte channel=Ordered) {
    if (!peer || peer->state!=ENET_PEER_STATE_CONNECTED) return false;
    ENetPacket* p=enet_packet_create(w.bytes.data(),w.bytes.size(),
                                    channel==Ordered ? ENET_PACKET_FLAG_RELIABLE : 0);
    if (!p) return false;
    if (enet_peer_send(peer,channel,p)<0) {enet_packet_destroy(p);return false;}
    return true;
}

// RLE para entrada, índices esparsos para edições e bytes diretos para ruído.
inline Writer chunkPacket(int i,const Cells& cells,const Cells* base=nullptr) {
    Writer w(Msg::Runs); w.word(i);
    if (base) {
        int changed=0;
        for (size_t k=0;k<cells.size();++k) changed+=cells[k]!=(*base)[k];
        if (changed<=64) {
            w.bytes[0]=Byte(Msg::Changes);
            for (size_t k=0;k<cells.size();++k) if (cells[k]!=(*base)[k]) {
                w.word(U32(k));w.byte(Byte(cells[k]));
            }
            return w;
        }
    }
    for (size_t k=0;k<cells.size();) {
        size_t stop=k+1;
        while(stop<cells.size() && stop-k<255 && cells[k]==cells[stop]) ++stop;
        w.byte(Byte(stop-k));w.byte(Byte(cells[k])); k=stop;
        if (w.bytes.size()>=3+cells.size()) {
            w.bytes.resize(3);w.bytes[0]=Byte(Msg::Full);
            for (auto b:cells) w.byte(Byte(b));
            break;
        }
    }
    return w;
}
inline bool decodeChunk(Reader& in,Msg msg,Cells& out) {
    if(msg==Msg::Changes) {
        if (in.bytes.empty() || in.bytes.size()>64*3) return false;
        int last=-1;
        while (!in.bytes.empty()) {
            int k=int(in.word());auto b=in.byte();
            if (!in.good || k<=last || k>=int(out.size()) || b>Byte(Block::Water)) return false;
            out[k]=Block(b);last=k;
        }
        return in.done();
    }
    if (msg!=Msg::Runs && msg!=Msg::Full) return false;
    size_t k=0;
    while(!in.bytes.empty()) {
        size_t count=msg==Msg::Runs ? in.byte() : 1;
        auto b=in.byte();
        if (!in.good || !count || k+count>out.size() || b>Byte(Block::Water)) return false;
        std::fill_n(out.begin()+k,count,Block(b)); k+=count;
    }
    return k==out.size() && in.done();
}
inline Writer input(const Camera& c,Vec3 movement) {
    Writer w(Msg::Input);w.view(c);
    for(float n:{movement.x,movement.z})
        w.byte(Byte(std::lround(127*std::clamp(n,-1.f,1.f))+127));
    return w;
}
inline Writer request(const Camera& c,Action action,int slot,const Hit& expected) {
    Writer w(Msg::Edit);w.byte(Byte(action));w.byte(Byte(slot));w.view(c);
    for(int x:expected.cell)w.byte(Byte(x));
    w.byte(Byte(expected.block));
    for(int x:expected.normal)w.byte(Byte(x+1));
    return w;
}
} // namespace voxel::net
