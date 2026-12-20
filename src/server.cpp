#include "net/server.hpp"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <string_view>

static volatile std::sig_atomic_t stopping=0;
static void stop(int) {stopping=1;}

int main(int argc,char** argv) {
    using namespace voxel::net;
    using namespace std::chrono;
    Runtime runtime;
    if (!runtime.ok) {std::fprintf(stderr,"Não foi possível iniciar ENet.\n");return 1;}
    std::string_view bind="127.0.0.1";
    if (argc==3 && std::string_view(argv[1])=="--bind") bind=argv[2];
    else if (argc!=1) {
        std::puts("Uso: VeyrathServer [--bind IPv4[:porta]]  (padrão 127.0.0.1:24680)");
        return argc==2 && std::string_view(argv[1])=="--help" ? 0:2;
    }
    ENetAddress address{};
    if (!endpoint(bind,address,true)) {std::fprintf(stderr,"IPv4 ou porta inválida.\n");return 2;}
    Server server;
    if (!server.start(address,true)) {
        std::fprintf(stderr,"Não foi possível escutar em %s. Confira o IP local e a porta UDP.\n",bind.data());
        return 1;
    }
    char ip[32]{};
    enet_address_get_host_ip(&address,ip,sizeof ip);
    std::setvbuf(stdout,nullptr,_IOLBF,0);
    std::printf("Veyrath 6.0 | %s:%u UDP | %d jogadores | 60 Hz | física 12 Hz\n",ip,unsigned(server.port()),Players);
    std::signal(SIGINT,stop); std::signal(SIGTERM,stop);
    constexpr auto step=nanoseconds(1000000000/Hz);
    auto next=steady_clock::now()+step;
    while (!stopping) {
        auto now=steady_clock::now();
        if (now>=next) {
            server.tick();
            next+=step;
            if (now-next>step*3) next=now+step;
        }
        auto wait=ceil<milliseconds>(next-steady_clock::now()).count();
        if (!server.poll(unsigned(std::clamp<long long>(wait,0,17)))) {
            std::fprintf(stderr,"Erro de transporte UDP.\n");return 1;
        }
    }
    std::printf("Servidor encerrado. Edições aceitas %u, recusadas %u.\n",server.accepted,server.rejected);
}
