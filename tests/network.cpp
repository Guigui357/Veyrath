#include "net/server.hpp"
#include "net/client.hpp"
#include <thread>
#include <cstdlib>
#include <iostream>
using namespace voxel;
using namespace voxel::net;
#define CHECK(...) do {if(!(__VA_ARGS__)) {std::cerr<<"Falha na linha "<<__LINE__<<": "<<#__VA_ARGS__<<"\n";std::exit(1);}} while(false)
static bool same(const World& a,const World& b) {
    for(int i=0;i<a.size();++i) if(a.chunk(i).cells!=b.chunk(i).cells) return false;
    return true;
}
static void codec(){
    ENetAddress address{};
    CHECK(!endpoint("10.0.0.1:65536",address) && !endpoint("127.0.0.1:0",address));
    CHECK(!endpoint("hello",address) && !endpoint("0.0.0.0",address));
    CHECK(endpoint("192.168.0.2",address) && address.port==Port);
    Cells a{},b{};
    for (Msg m:{Msg::Runs,Msg::Full,Msg::Changes}) {
        Cells base=a;
        if (m==Msg::Full) for (size_t i=0;i<a.size();++i) a[i]=Block(i%20);
        if (m==Msg::Changes) a[4095]=Block::Amber;
        auto out=chunkPacket(80,a,m==Msg::Changes?&base:nullptr);
        Reader r(out.bytes);
        CHECK(r.byte()==Byte(m) && r.word()==80);
        CHECK(decodeChunk(r,m,b) && a==b);
        out.bytes.pop_back();
        Reader shortMsg(out.bytes);shortMsg.byte();shortMsg.word();
        CHECK(!decodeChunk(shortMsg,m,b));
    }
    auto w=input(Camera{},{});
    w.real(std::numeric_limits<float>::infinity());
    Reader bad(w.bytes); bad.bytes=bad.bytes.last(4);
    bad.real(4); CHECK(!bad.good);
}
int main(){
    Runtime runtime; CHECK(runtime.ok);
    codec();
    ENetAddress localhost{}; CHECK(endpoint("127.0.0.1",localhost)); localhost.port=0;
    Server s;CHECK(s.start(localhost,true)); localhost.port=s.port();
    Client a; CHECK(a.start(localhost));
    std::unique_ptr<Client> b;
    auto run=[&](int frames){
        for(int i=0;i<frames;++i){
            CHECK(s.poll());s.tick();
            CHECK(a.poll());a.smooth(1.f/60);
            if (b) { CHECK(b->poll()); b->smooth(1.f/60); }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    run(35);CHECK(s.count()==1 && a.ready() && same(s.state(),a.state));
    CHECK(a.action(a.spawn,Action::Break,2));
    CHECK(a.state.get({71,8,88})==Block::Amber); // Sem edição preditiva.
    run(15);CHECK(s.accepted==1 && a.results==1 && a.lastResult==Result::Applied);
    CHECK(level(s.state().get({71,8,88}))>0);
    b=std::make_unique<Client>();CHECK(b->start(localhost));run(45);
    CHECK(s.count()==2 && b->ready() && a.count()==2 && b->count()==2);
    CHECK(a.me!=b->me && same(a.state,b->state) && same(a.state,s.state()));
    // O segundo comando recebido dentro do intervalo mínimo deve ser recusado.
    Camera side=a.spawn;side.yaw=std::atan2(3.f,6.6f);side.pitch=-std::atan2(2.2f,std::hypot(3.f,6.6f));
    CHECK(a.action(side,Action::Break,0)); CHECK(a.action(side,Action::Break,0));
    run(30);CHECK(a.lastResult==Result::Cooldown && s.accepted==2 && s.rejected==1);
    CHECK(s.state().get({75,5,88})==Block::Bark);
    CHECK(same(a.state,b->state) && same(a.state,s.state()));
    // A vista enviada pode girar, mas uma origem forjada não move o jogador.
    Camera distant=b->spawn;
    distant.eye={71.5f,15.5f,71.5f}; distant.pitch=-.33f; distant.yaw=0;
    CHECK(b->action(distant,Action::Shatter,0));
    run(10);CHECK(b->lastResult==Result::Stale && s.accepted==2);
    // A tecla S move no plano mesmo olhando quase diretamente para cima.
    Camera up=b->spawn;up.pitch=1.48f;up.yaw=0;
    const Vec3 startB=s.pose(b->me).eye;
    for(int i=0;i<10;++i){CHECK(b->drive(up,{0,0,-1},1.f/30));run(1);}
    CHECK(b->drive(up,{},1.f/30));run(3);
    CHECK(s.pose(b->me).eye.z>startB.z+.75f && s.pose(b->me).eye.y==startB.y);
    CHECK(b->jump());run(16);
    CHECK(s.pose(b->me).eye.y>startB.y+1.1f);
    CHECK(b->jump());run(32);
    CHECK(s.pose(b->me).eye.y==startB.y);
    auto origin=s.pose(b->me).eye;
    for(int i=0;i<30;++i) {CHECK(b->drive(up,{1,1,-1},1.f/30));run(1);}
    auto dst=s.pose(b->me).eye+origin*(-1);
    CHECK(dst.dot(dst)>6.f && dst.dot(dst)<9.01f);
    run(30);
    auto stop=s.pose(b->me).eye;
    run(8); auto change=s.pose(b->me).eye+stop*(-1);
    CHECK(change.dot(change)<.000001f);
    auto err=a.bodies[b->me].pose.eye+stop*(-1);
    CHECK(err.dot(err)<.00001f);
    b.reset();run(10);
    CHECK(s.count()==1 && a.count()==1);
    b=std::make_unique<Client>();CHECK(b->start(localhost));run(35);
    CHECK(s.count()==2 && b->ready() && same(s.state(),b->state));
    CHECK(a.action(a.spawn,Action::Shatter,1));
    run(50); CHECK(s.accepted==3 && same(s.state(),a.state) && same(a.state,b->state));
    // Uma colocação e uma disputa no mesmo alvo, verificadas pelo servidor.
    auto testView=a.spawn;
    testView.pitch=-.22f;
    auto target=raycast(a.state,testView.eye,testView.front());
    if (!target) {
        testView.yaw=-.286f; testView.pitch=-.32f;
        target=raycast(a.state,testView.eye,testView.front());
    }
    CHECK(target && a.action(testView,Action::Place,3));
    run(2);
    CHECK(a.lastResult==Result::Applied && a.state.get(target->adjacent())==Block::Bark);
    CHECK(same(a.state,b->state));
    std::cout<<"UDP loopback ok. Versão "<<s.version()<<", "<<s.accepted<<" ações aceitas e "<<s.rejected<<" recusadas.\n";
    {
        Server group;
        localhost.port=0;
        CHECK(group.start(localhost));
        localhost.port=group.port();
        std::array<Client,Players> peers;
        for (auto& c:peers) CHECK(c.start(localhost));
        auto pump=[&](int frames) {
            for (int i=0;i<frames;++i) {
                CHECK(group.poll());group.tick();
                for(auto& c:peers) {
                    CHECK(c.poll());
                    c.smooth(1.f/60);
                    if(c.ready()) CHECK(c.drive(c.spawn,{},1.f/60));
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        };
        pump(200);
        CHECK(group.count()==Players);
        unsigned mask=0;
        for (auto& c:peers) {
            CHECK(c.ready() && c.count()==Players && same(c.state,group.state()));
            mask|=1u<<c.me;
        }
        CHECK(mask==255u);
        // Duas solicitações para o mesmo bloco. Só a primeira pode removê-lo.
        for (int i=0;i<2;++i) {
            const auto& c=peers[i];
            auto h=raycast(c.state,c.spawn.eye,c.spawn.front());
            CHECK(h && h->cell==Point{71,8,88});
        }
        CHECK(peers[0].action(peers[0].spawn,Action::Break,2));
        CHECK(peers[1].action(peers[1].spawn,Action::Break,2));
        pump(120);
        CHECK(group.accepted==1 && group.rejected==1);
        for (auto& c:peers) CHECK(same(c.state,group.state()) && c.version()==group.version());
        std::cout<<"8 clientes simultâneos, revisões idênticas após disputa e fluxo de água.\n";
    }
}
