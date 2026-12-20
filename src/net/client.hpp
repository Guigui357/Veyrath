#pragma once
#include "protocol.hpp"
#include <chrono>
#include <utility>

namespace voxel::net {
struct Body {
    bool present{};
    Camera pose{},from{},to{};
};
class Client {
    using Clock=std::chrono::steady_clock;
    struct Update {int id;Cells data;};
    Host host{nullptr,enet_host_destroy};
    ENetPeer* server{};
    Clock::time_point began{},lastPacket{};
    int initial{},lastId=-1;
    U32 revision{},lastTick{};
    std::vector<Update> pending;
    float blend{},outgoing{};
    bool receivedHello{},live{};
    void install(int id,const Cells& data) {
        const auto& old=state.chunk(id).cells;
        auto o=state.origin(id);
        for(int i=0;i<N*N*N;++i) if (old[i]!=data[i])
            state.set({o[0]+i%N,o[1]+i/N/N,o[2]+i/N%N},data[i]);
    }
    bool positions(Reader& in) {
        if (!live) return true;
        const auto tick=in.number();
        const int size=in.byte();
        if (size<1 || size>Players) return false;
        std::array<Body,Players> next{};
        for (int k=0;k<size;++k) {
            const int i=in.byte();
            if (i>=Players || next[i].present) return false;
            auto& b=next[i];
            in.camera(b.to);
            b.present=true;
            b.pose=b.from=bodies[i].present ? bodies[i].pose : b.to;
        }
        if (!in.done() || !next[me].present) return false;
        if (lastTick && std::int32_t(tick-lastTick)<=0) return true;
        bodies=next;blend=0;lastTick=tick;
        return true;
    }
    bool receive(const ENetEvent& e) {
        Reader in(e.packet);
        auto msg=Msg(in.byte());
        if (e.channelID==Realtime) return msg==Msg::Roster && positions(in);
        if (e.channelID!=Ordered) return false;
        if (msg==Msg::Hello) {
            if (receivedHello || in.number()!=Version) return false;
            me=in.byte(); revision=in.number();in.camera(spawn);
            if (!in.done() || me>=Players) return false;
            bodies[me]={true,spawn,spawn,spawn};
            receivedHello=true;
            return true;
        }
        if (!receivedHello) return false;
        if (msg==Msg::Full || msg==Msg::Runs || msg==Msg::Changes) {
            int id=int(in.word());
            if (!in.good || id>=ChunkCount || id<=lastId) return false;
            if (!live && (id!=initial || msg==Msg::Changes)) return false;
            lastId=id;
            Cells data=state.chunk(id).cells;
            if (!decodeChunk(in,msg,data)) return false;
            if (!live) {install(id,data);++initial;}
            else pending.push_back({id,data});
            return true;
        }
        if (msg==Msg::Commit) {
            U32 n=in.number();
            if (!in.done() || initial!=ChunkCount || n!=revision+U32(live)) return false;
            for (const auto& patch:pending) install(patch.id,patch.data);
            pending.clear();lastId=-1;
            revision=n;live=true;
            Writer ack(Msg::Ack);ack.number(n);
            return send(server,ack);
        }
        if (msg==Msg::Result && live) {
            auto r=in.byte();
            if (!in.done() || r>Byte(Result::Denied)) return false;
            lastResult=Result(r);++results;
            feedback=lastResult==Result::Applied ? 0.f : .7f;
            return true;
        }
        return false;
    }
public:
    World state{Grid};
    std::array<Body,Players> bodies{};
    int me=-1;
    Camera spawn{};
    Result lastResult=Result::Applied;
    unsigned results{};
    float feedback{};
    Client()=default;
    Client(const Client&)=delete;
    Client& operator=(const Client&)=delete;
    ~Client() {
        if (server && server->state==ENET_PEER_STATE_CONNECTED)
            enet_peer_disconnect_now(server,0);
    }
    bool start(ENetAddress address) {
        if (host) return false;
        host=create(nullptr,1);
        if (!host) return false;
        server=enet_host_connect(host.get(),&address,2,Version);
        if (!server) return false;
        enet_peer_timeout(server,12,2500,8000);
        began=lastPacket=Clock::now();
        enet_host_flush(host.get());
        return true;
    }
    bool ready() const {return live;}
    int progress() const {return initial*100/ChunkCount;}
    U32 version() const {return revision;}
    U32 ping() const {return server?server->roundTripTime:0;}
    int count() const {
        return int(std::count_if(bodies.begin(),bodies.end(),[](const Body& b){return b.present;}));
    }
    bool poll() {
        if (!host) return false;
        ENetEvent e{};
        for (int k=0;k<256;++k) {
            int got=enet_host_service(host.get(),&e,0);
            if (got<0) return false;
            if (!got) break;
            if (e.type==ENET_EVENT_TYPE_DISCONNECT) {server=nullptr;return false;}
            if (e.type==ENET_EVENT_TYPE_RECEIVE) {
                bool ok=receive(e);
                enet_packet_destroy(e.packet);
                if (!ok) return false;
                lastPacket=Clock::now();
            }
        }
        enet_host_flush(host.get());
        auto now=Clock::now();
        return live ? now-lastPacket<std::chrono::seconds(8) : now-began<std::chrono::seconds(10);
    }
    void smooth(float dt) {
        feedback=std::max(0.f,feedback-dt);
        // Uma janela de 50 ms entre estados. A orientação local muda imediatamente.
        blend=std::min(1.f,blend+dt*Hz/SnapshotPeriod);
        for (auto& b:bodies) if (b.present) {
            b.pose.eye=b.from.eye*(1-blend)+b.to.eye*blend;
            b.pose.yaw=b.from.yaw+std::remainder(b.to.yaw-b.from.yaw,6.28318530718f)*blend;
            b.pose.pitch=b.from.pitch+(b.to.pitch-b.from.pitch)*blend;
        }
    }
    bool jump() {
        if (!live || !send(server,Writer(Msg::Jump),Ordered)) return false;
        enet_host_flush(host.get());
        return true;
    }
    bool drive(const Camera& c,Vec3 axes,float dt) {
        if (!live) return false;
        outgoing+=dt;
        if (outgoing<1.f/30) return true;
        outgoing=std::fmod(outgoing,1.f/30);
        bool ok=send(server,input(c,axes),Realtime);
        enet_host_flush(host.get());
        return ok;
    }
    bool action(const Camera& c,Action op,int slot) {
        if (!live || slot<0 || slot>=int(Palette.size())) return false;
        auto hit=raycast(state,c.eye,c.front());
        if (!hit) return false;
        bool ok=send(server,request(c,op,slot,*hit));
        enet_host_flush(host.get());
        return ok;
    }
};
} // namespace voxel::net
