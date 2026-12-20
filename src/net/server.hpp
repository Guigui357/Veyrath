#pragma once
#include "protocol.hpp"
#include "../physics.hpp"
#include "../scene.hpp"
#include <cstdio>

namespace voxel::net {
class Server {
    struct Session {
        ENetPeer* peer{};
        Camera camera{};
        Player player{};
        Vec3 movement{};
        bool jump{};
        bool joined{};
        U32 lastInput{}, nextEdit{}, ack{}, since{};
        unsigned messages{};
    };
    Host host{nullptr,enet_host_destroy};
    std::array<Session,Players> slots{};
    Physics physics;
    World world{Grid};
    // O último estado publicado também é a base da sincronização inicial.
    std::vector<Cells> published{ChunkCount};
    U32 tickNo{},revision{};
    bool verbose{};
    void drop(Session& s,U32 reason) {
        if (s.peer) enet_peer_disconnect_now(s.peer,reason);
        s={};
    }
    bool emit(Session& s,const Writer& w,Byte channel=Ordered) {
        if (send(s.peer,w,channel)) return true;
        drop(s,2);return false;
    }
    void join(ENetPeer* peer,U32 magic) {
        const int i=peer->incomingPeerID;
        auto& s=slots[i];
        s={};s.peer=peer;
        if (magic!=Version || peer->channelCount!=2) {drop(s,1);return;}
        enet_peer_timeout(peer,12,2500,8000);
        constexpr float offsets[Players]={0,-1.68f,1.68f,-3.4f,3.4f,-1.4f,1.4f,0};
        s.camera.eye.x+=offsets[i];
        if (i) {
            s.camera.eye.z-=i<5?3.45f:1.4f;

            float dz=s.camera.eye.z-88.5f;
            s.camera.yaw=std::atan2(-offsets[i],dz);
            s.camera.pitch=-std::atan2(s.camera.eye.y-8.5f,std::hypot(offsets[i],dz));
        }
        if(!s.player.recover(world,s.camera)) {drop(s,4);return;}
        s.since=tickNo; s.ack=revision;
        Writer hello(Msg::Hello);
        hello.number(Version); hello.byte(Byte(i)); hello.number(revision); hello.camera(s.camera);
        if (!emit(s,hello)) return;
        for (int k=0;k<ChunkCount;++k)
            if (!emit(s,chunkPacket(k,published[k]))) return;
        Writer end(Msg::Commit);end.number(revision);emit(s,end);
    }

    Result editRequest(Session& s,Action action,int slot,Camera view,Point cell,Block b,Point normal) {
        if (std::int32_t(tickNo-s.nextEdit)<0) return Result::Cooldown;
        s.nextEdit=tickNo+(action==Action::Shatter ? 30:6);
        // A origem vem sempre da posição simulada neste servidor.
        view.eye=s.camera.eye;
        auto hit=raycast(world,view.eye,view.front());
        if (!hit || hit->cell!=cell || hit->block!=b || hit->normal!=normal) return Result::Stale;
        if (action==Action::Place) {
            for(const auto& other:slots)
                if (other.joined && Player::occupies(other.camera.eye,hit->adjacent())) return Result::Denied;
        }
        return edit(world,view,action,Palette[slot]) ? Result::Applied : Result::Denied;
    }
    bool receive(Session& s,const ENetEvent& e) {
        if (s.peer!=e.peer || ++s.messages>180 || e.packet->dataLength>32) return false;
        Reader in(e.packet);
        const auto kind=Msg(in.byte());
        if (e.channelID==Realtime && kind==Msg::Input) {
            Camera view{};in.view(view);
            Vec3 m{(in.byte()-127)/127.f,0,(in.byte()-127)/127.f};
            if (!in.done() || m.x>1 || m.z>1) return false;
            if (!s.joined) return true; // dois canais independentes
            s.camera.yaw=view.yaw;s.camera.pitch=view.pitch;
            s.movement=m;s.lastInput=tickNo;
            return true;
        }
        if (e.channelID!=Ordered) return false;
        if (kind==Msg::Ack) {
            U32 n=in.number();
            if (!in.done() || n-s.ack>revision-s.ack) return false;
            if (verbose && !s.joined) std::printf("P%u entrou, revisão %u\n",e.peer->incomingPeerID+1u,n);
            s.ack=n;s.joined=true;
            return true;
        }
        if (kind==Msg::Jump) {
            if (!s.joined || !in.done()) return false;
            s.jump=true;
            return true;
        }
        if (kind!=Msg::Edit || !s.joined) return false;
        auto op=in.byte(), slot=in.byte();
        Camera view;in.view(view);
        Point p{in.byte(),in.byte(),in.byte()}; auto b=in.byte();
        Point n{in.byte()-1,in.byte()-1,in.byte()-1};
        if (!in.done() || op>Byte(Action::Shatter) || slot>=Palette.size() ||
            !world.valid(p) || b==0 || b>Byte(Block::Water)) return false;
        for (int x:n) if (x< -1 || x>1) return false;
        auto r=editRequest(s,Action(op),slot,view,p,Block(b),n);
        if (r==Result::Applied) ++accepted; else ++rejected;
        Writer reply(Msg::Result);reply.byte(Byte(r));
        return emit(s,reply);
    }
    void publish() {
        bool changed=false;
        world.updateDirty([&](int k) {
            const Cells& cells=world.chunk(k).cells;
            if (cells==published[k]) return;
            auto msg=chunkPacket(k,cells,&published[k]);
            published[k]=cells;changed=true;
            for (auto& s:slots) if (s.peer) emit(s,msg);
        });
        if (changed) {
            Writer end(Msg::Commit);end.number(++revision);
            for (auto& s:slots) if (s.peer) emit(s,end);
        }
    }
    void roster() {
        Writer w(Msg::Roster);w.number(tickNo);w.byte(Byte(count()));
        for (const auto& s:slots) if (s.joined) {
            w.byte(Byte(s.peer->incomingPeerID));w.camera(s.camera);
        }
        for (auto& s:slots) if (s.joined) emit(s,w,Realtime);
    }

public:
    unsigned accepted{},rejected{};
    bool start(ENetAddress bind,bool log=false) {
        verbose=log;
        host=create(&bind,Players);
        if (!host) return false;
        generate(world);physics.init(world);
        world.updateDirty([&](int k){published[k]=world.chunk(k).cells;});
        return true;
    }
    auto port() const {return host->address.port;}
    const World& state() const {return world;}
    U32 version() const {return revision;}
    int count() const {
        return int(std::count_if(slots.begin(),slots.end(),[](const Session& s){return s.joined;}));
    }
    const Camera& pose(int id) const {return slots.at(id).camera;}
    bool poll(unsigned waitMs=0) {
        ENetEvent e{};
        for (int i=0;i<256;++i) {
            int got=enet_host_service(host.get(),&e,i==0 ? waitMs : 0);
            if (got<=0) return got==0;
            const int id=e.peer->incomingPeerID;
            auto& s=slots[id];
            switch(e.type) {
                case ENET_EVENT_TYPE_CONNECT: join(e.peer,e.data);break;
                case ENET_EVENT_TYPE_RECEIVE: {
                    bool valid=receive(s,e);
                    enet_packet_destroy(e.packet);
                    if (!valid) drop(s,2);
                    break;
                }
                case ENET_EVENT_TYPE_DISCONNECT:
                    if (verbose) std::printf("P%d saiu\n",id+1);
                    s={};break;
                default: break;
            }
        }
        return true;
    }
    void tick() {
        ++tickNo;
        for (auto& s:slots) if (s.peer) {
            if (tickNo%Hz==0) s.messages=0;
            if (revision-s.ack>96 || (!s.joined && tickNo-s.since>Hz*10)) {drop(s,3);continue;}
            if (!s.joined) continue;
            if (tickNo-s.lastInput>Hz/4) s.movement={};
            s.player.step(world,s.camera,s.movement,s.jump);
            s.jump=false;
        }
        if (tickNo%5==0) {
            physics.tick(world);
            for(auto& s:slots) if (s.joined && !s.player.recover(world,s.camera)) drop(s,4);
        }
        publish();
        if (tickNo%SnapshotPeriod==0) roster();
        enet_host_flush(host.get());
    }
};
} // namespace voxel::net
