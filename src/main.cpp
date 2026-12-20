#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "camera.hpp"
#include "renderer.hpp"
#include "scene.hpp"
#include "hud.hpp"
#include "physics.hpp"
#include <atomic>
#include <random>
#include "procedural.hpp"
#include "avatars.hpp"
#include "survival.hpp"
#include "infinite.hpp"
#include "circuit.hpp"
using voxel::LinkUI;

struct App {
    SDL_Window* window{};
    SDL_GLContext context{};
    Camera camera,solo;
    voxel::Player player;
    bool thirdPerson=false;
    voxel::Survival survival;
    bool grabbed=false;
    voxel::net::Runtime runtime;
    std::unique_ptr<voxel::net::Client> net;
    LinkUI ui;
    voxel::Avatars avatars;
    bool fromCLI=false;
    int waitPlayers=1;
    Uint64 startDial{};
    voxel::World world{{9,2,9}};
    voxel::Renderer renderer;
    voxel::Physics physics;
    bool demo=false;
    bool backgroundSaved=false;
    voxel::World* renderedWorld=nullptr;
    voxel::Infinite infinite;
    std::string savePath;
    Uint64 lastSave=0;
    bool crafting=false;
    bool menu=true, started=false;
    Uint64 lastTitle{};
    voxel::Controls input;
    voxel::Hud hud;
    voxel::Pos anchor{},pixels{},factor{};
    bool cull=true, capture=false, pressing=false, dragging=false, portrait=false;
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
    bool touch=true;
#else
    bool touch=false;
#endif
    std::atomic_bool reset{false};
    std::atomic_bool paused{false};
    Uint64 last{};
    bool test{}, limit{};
};

static void resetInput(App& a) {
    a.input.cancel();
    a.pressing=a.dragging=false;
}

static void leave(App& a,bool failed=false) {
    if (a.ui.state==LinkUI::Online) {
        a.camera=a.solo;
        a.world.invalidate();
    }
    if(a.net && a.renderedWorld==&a.net->state)a.renderedWorld=nullptr;
    a.net.reset();
    a.ui.state=failed ? LinkUI::Failed : LinkUI::Solo;
    a.ui.open=failed; a.ui.denied=false;
    resetInput(a);
}

static void saveWorld(App& a);
static void join(App& a) {
    if (a.net) return;
    saveWorld(a);
    ENetAddress address{};
    a.ui.open=true;
    resetInput(a);
    if (!voxel::net::endpoint(a.ui.address,address)) {a.ui.state=LinkUI::Invalid;return;}
    a.net=std::make_unique<voxel::net::Client>();
    if (!a.runtime.ok || !a.net->start(address)) {leave(a,true);return;}
    a.ui.state=LinkUI::Dialing;
    a.ui.percent=0;
    a.startDial=SDL_GetTicks();
}

static void toggleMenu(App& a) {
    if (a.ui.state==LinkUI::Dialing) {leave(a);return;}
    resetInput(a);
    a.ui.open=!a.ui.open;
}

// Captura exclusiva. Nenhum toque no painel pode minerar um bloco atrás dele.
static bool networkEvent(App& a,const SDL_Event& e) {
    auto& ui=a.ui;
    if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat &&
        (e.key.key==SDLK_TAB || e.key.key==SDLK_M || e.key.key==SDLK_ESCAPE)) {
        toggleMenu(a);return true;
    }
    char key=0;
    bool press=false;
    voxel::Pos p;
    if (e.type==SDL_EVENT_FINGER_DOWN) {
        p={e.tfinger.x*a.pixels.x,e.tfinger.y*a.pixels.y};
        press=true;
    } else if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which!=SDL_TOUCH_MOUSEID &&
               e.button.button==SDL_BUTTON_LEFT) {
        p={e.button.x*a.factor.x,e.button.y*a.factor.y};
        press=true;
    }
    if (!ui.open) {
        if (press && !a.grabbed && ui.onTab(p)) {toggleMenu(a);return true;}
        return false;
    }
    if (press) key=ui.tap(p);
    if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        auto k=e.key.key;
        if (k>=SDLK_0 && k<=SDLK_9) key=char(k);
        if (k>=SDLK_KP_1 && k<=SDLK_KP_9) key=char('1'+k-SDLK_KP_1);
        if (k==SDLK_KP_0) key='0';
        if (k==SDLK_PERIOD || k==SDLK_KP_PERIOD) key='.';
        if (k==SDLK_COLON || k==SDLK_SEMICOLON) key=':';
        if (k==SDLK_BACKSPACE) key='<';
        if (k==SDLK_RETURN || k==SDLK_KP_ENTER) key=a.net ? 'q' : '>';
    }
    if (key=='x') toggleMenu(a);
    else if (key=='q') leave(a);
    else if (key=='>') join(a);
    else if (key && !a.net) ui.type(key);
    return true;
}

static void service(App& a,float dt) {
    if (!a.net) return;
    if (!a.net->poll()) {SDL_Log("Conexão UDP encerrada");leave(a,true);return;}
    a.ui.percent=a.net->progress();
    if (!a.net->ready()) return;
    if (a.ui.state==LinkUI::Dialing) {
        if(a.input.selected>=6)a.input.selected=0;
        a.solo=a.camera;
        a.camera=a.net->spawn;
        a.ui.state=LinkUI::Online;
        a.ui.open=false;
        resetInput(a);
        SDL_Log("Online P%d | mapa inicial %u",a.net->me+1,a.net->version());
    }
    a.net->smooth(dt);
    a.camera.eye=a.net->bodies[a.net->me].pose.eye;
    a.ui.count=a.net->count();a.ui.ping=a.net->ping();
    a.ui.me=a.net->me;a.ui.denied=a.net->feedback>0;
}

static void layout(App& a) {
    int w{},h{},pw{},ph{};
    SDL_Rect safe{};
    if (!SDL_GetWindowSize(a.window,&w,&h) || !SDL_GetWindowSizeInPixels(a.window,&pw,&ph)
        || w<=0 || h<=0 || pw<=0 || ph<=0) return;
    if (!SDL_GetWindowSafeArea(a.window,&safe) || safe.w<=0 || safe.h<=0) safe={0,0,w,h};
    a.pixels={float(pw),float(ph)};
    a.factor={float(pw)/w,float(ph)/h};
    a.input.ui=voxel::Layout::fit(safe.x*a.factor.x,safe.y*a.factor.y,
                                  safe.w*a.factor.x,safe.h*a.factor.y);
    a.ui.layout(safe.x*a.factor.x,safe.y*a.factor.y,safe.w*a.factor.x,safe.h*a.factor.y,a.input.ui.scale);
    resetInput(a);
}

static void mouseCapture(App& a) {
    bool want=!a.crafting && !a.menu && !a.touch && !a.ui.open && !a.test && !a.capture && !a.paused &&
        (SDL_GetWindowFlags(a.window)&SDL_WINDOW_INPUT_FOCUS);
    if(want!=a.grabbed) {
        if(SDL_SetWindowRelativeMouseMode(a.window,want)) a.grabbed=want;
    }
}

static void applyLook(App& a) {
    auto& d=a.input.turn;
    if (d.x || d.y) a.camera.turn(d.x,-d.y);
    d={};
}

static void perform(App& a, voxel::Action action) {
    applyLook(a);
    if (a.net) a.net->action(a.camera,action,a.input.selected);
    else {
        if (action==voxel::Action::Place) {
            auto hit=voxel::raycast(a.world,a.camera.eye,a.camera.front());
            if(!hit || voxel::Player::occupies(a.camera.eye,hit->adjacent())) return;
        }
        a.survival.action(a.world,a.camera,action,a.input.selected);
    }
}

static void saveWorld(App& a) {
    if(a.infinite.active && !a.net && !a.infinite.save(a.savePath,a.world,a.camera,a.survival,a.input.selected,a.thirdPerson)) SDL_Log("Falha ao salvar mundo");
}
static void newWorld(App& a,bool survival) {
    leave(a); a.world=voxel::World{{9,2,9}}; a.renderer.discardMeshes(); a.renderedWorld=nullptr;
    std::random_device rd; auto seed=std::uint32_t(rd()) ^ std::uint32_t(SDL_GetTicksNS());
    a.infinite=voxel::Infinite{}; a.infinite.active=true; a.infinite.seed=seed; a.infinite.fill(a.world);
    a.camera=Camera{}; a.camera.eye={72.5f,float(std::max(7,a.infinite.height(72,72))+1)+voxel::Player::Eye,72.5f}; a.camera.pitch=0; a.player={}; a.player.recover(a.world,a.camera); a.physics.init(a.world,true);
    a.survival={}; a.survival.enabled=survival; a.input.selected=0;
    a.started=true; a.menu=false; resetInput(a); a.last=SDL_GetTicksNS(); saveWorld(a);
    SDL_Log("Seed: %u",seed);
}
static void events(App& a,const SDL_Event& e) {
    using namespace voxel;
    auto& c=a.input;
    constexpr Pointer mouse{0,0};
    if(!a.menu && !a.ui.open && !a.net){
        auto use=[&](){
            auto hit=raycast(a.world,a.camera.eye,a.camera.front());
            if(hit)togglePower(a.world,hit->cell);
        };
        if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat){
            if(e.key.key==SDLK_C||(a.crafting&&e.key.key==SDLK_ESCAPE)){
                a.crafting=!a.crafting;resetInput(a);return;
            }
            if(!a.crafting&&e.key.key==SDLK_E){use();return;}
        }
        if(e.type==SDL_EVENT_FINGER_DOWN||(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.which!=SDL_TOUCH_MOUSEID&&e.button.button==SDL_BUTTON_LEFT)){
            Pos p=e.type==SDL_EVENT_FINGER_DOWN?Pos{e.tfinger.x*a.pixels.x,e.tfinger.y*a.pixels.y}:Pos{e.button.x*a.factor.x,e.button.y*a.factor.y};
            if(a.crafting){
                auto q=(p-a.ui.center)*(1.f/c.ui.scale);
                if(std::abs(q.x)<=146 && std::abs(q.y-135)<=20)a.crafting=false;
                for(int i=0;i<3;++i)if(std::abs(q.y-(-54+62*i))<=26){
                    if(q.x>=-158&&q.x<=58&&a.survival.enabled)a.survival.craft(i);
                    if(q.x>=64&&q.x<=158&&(!a.survival.enabled||a.survival.stock[6+i])){
                        c.selected=6+i;a.crafting=false;
                    }
                }
                resetInput(a);return;
            }
            auto q=(p-a.ui.tab)*(1.f/c.ui.scale);
            if(!a.grabbed&&q.x>=0&&q.x<=96){
                if(q.y>=46&&q.y<=86){a.crafting=true;resetInput(a);return;}
                if(q.y>=92&&q.y<=132){use();return;}
            }
        }
        if(a.crafting && e.type!=SDL_EVENT_WINDOW_RESIZED && e.type!=SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && e.type!=SDL_EVENT_WINDOW_SAFE_AREA_CHANGED)return;
    }
    if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_ESCAPE && !a.ui.open) {
        if(!a.started && !a.infinite.active) return;
        a.menu=!a.menu; if(a.menu) saveWorld(a); resetInput(a); return;
    }
    if(e.type==SDL_EVENT_FINGER_DOWN || (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which!=SDL_TOUCH_MOUSEID && e.button.button==SDL_BUTTON_LEFT)) {
        Pos p=e.type==SDL_EVENT_FINGER_DOWN?Pos{e.tfinger.x*a.pixels.x,e.tfinger.y*a.pixels.y}:Pos{e.button.x*a.factor.x,e.button.y*a.factor.y};
        if(a.menu) {
            float scale=std::min(a.pixels.x/440.f,a.pixels.y/300.f);
            if(std::abs(p.x-a.pixels.x*.5f)<=140*scale) for(int i=0;i<4;++i) if(std::abs(p.y-a.pixels.y*(.34f+i*.15f))<=18*scale){
                if(i<2) newWorld(a,i==0);
                else {a.menu=false; if(i==3) a.ui.open=true; resetInput(a); }
                break;
            }
            return;
        }
        if(!a.ui.open && !a.grabbed && std::abs(p.x-a.pixels.x*.5f)<=55*c.ui.scale && std::abs(p.y-a.pixels.y*.10f)<=16*c.ui.scale){a.menu=true;saveWorld(a);resetInput(a);return;}
    }
    if(a.menu && e.type!=SDL_EVENT_WINDOW_RESIZED && e.type!=SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && e.type!=SDL_EVENT_WINDOW_SAFE_AREA_CHANGED) return;
    if (e.type!=SDL_EVENT_WINDOW_RESIZED && e.type!=SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
        e.type!=SDL_EVENT_WINDOW_SAFE_AREA_CHANGED && e.type!=SDL_EVENT_WINDOW_FOCUS_LOST &&
        e.type!=SDL_EVENT_WINDOW_MINIMIZED && networkEvent(a,e)) return;
    switch (e.type) {
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        layout(a);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
        resetInput(a);
        break;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.repeat) break;
        if (e.key.scancode>=SDL_SCANCODE_1 && e.key.scancode<=SDL_SCANCODE_6)
            c.selected=e.key.scancode-SDL_SCANCODE_1;
        if (e.key.key==SDLK_F2) { resetInput(a); a.touch=!a.touch; }
        if (e.key.key==SDLK_F6 && !a.net) a.survival.enabled=!a.survival.enabled;
        if (e.key.key==SDLK_F5) c.changeView=true;
        if (e.key.scancode==SDL_SCANCODE_SPACE) c.jumpPressed=true;
        if (e.key.key==SDLK_F3) a.cull=!a.cull;
        if (e.key.key==SDLK_R) {resetInput(a);
            if (a.net) {a.camera.yaw=a.net->spawn.yaw; a.camera.pitch=a.net->spawn.pitch;}
            else {a.camera=Camera{}; if(a.infinite.active){a.camera.eye={72.5f,float(std::max(7,a.infinite.height(a.infinite.ox+72,a.infinite.oz+72))+1)+voxel::Player::Eye,72.5f};} a.player={};a.player.recover(a.world,a.camera);}}
        if (e.key.key==SDLK_X) perform(a,Action::Shatter);
        if (e.key.key==SDLK_F) perform(a,Action::Break);
        if (e.key.key==SDLK_G) perform(a,Action::Place);
        break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED:
    case SDL_EVENT_FINGER_UP: {
        const auto& f=e.tfinger;
        const Pointer id{f.touchID,f.fingerID};
        Pos p{f.x*a.pixels.x,f.y*a.pixels.y};
        if (e.type==SDL_EVENT_FINGER_DOWN) {
            a.touch=true;
            if (auto action=c.press(id,p)) perform(a,*action);
        } else if (e.type==SDL_EVENT_FINGER_MOTION) c.move(id,p);
        else c.lift(id);
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (e.wheel.which!=SDL_TOUCH_MOUSEID && e.wheel.y!=0)
            c.selected=(c.selected+(e.wheel.y>0?5:1))%6;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.which==SDL_TOUCH_MOUSEID) break;
        Pos p{e.button.x*a.factor.x,e.button.y*a.factor.y};
        if (e.button.button==SDL_BUTTON_RIGHT) perform(a,Action::Place);
        if (e.button.button!=SDL_BUTTON_LEFT) break;
        if (a.touch) {
            if (auto action=c.press(mouse,p)) perform(a,*action);
        } else if (a.grabbed) perform(a,Action::Break);
        else if (int slot=c.slotAt(p);slot>=0) c.selected=slot;
        break;
    }
    case SDL_EVENT_MOUSE_MOTION: {
        if (e.motion.which==SDL_TOUCH_MOUSEID) break;
        Pos p{e.motion.x*a.factor.x,e.motion.y*a.factor.y};
        if (a.touch) c.move(mouse,p);
        else if (a.grabbed) c.turn=c.turn+Pos{e.motion.xrel,e.motion.yrel}*.0025f;
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which==SDL_TOUCH_MOUSEID || e.button.button!=SDL_BUTTON_LEFT) break;
        c.lift(mouse);
        if (a.pressing && !a.dragging && !a.touch) perform(a,Action::Break);
        a.pressing=a.dragging=false;
        break;
    default: break;
    }
}

static bool openGL(App& app, int minor) {
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL;
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
    flags |= SDL_WINDOW_FULLSCREEN;
#else
    flags |= SDL_WINDOW_RESIZABLE;
#endif
    app.window = SDL_CreateWindow("Veyrath | Origins 6.0", app.portrait ? 440 : 960, app.portrait ? 950 : 600, flags);
    if (app.window) app.context = SDL_GL_CreateContext(app.window);
    if (app.context) return true;

    SDL_Log("Falha ao abrir ES 3.%d: %s", minor, SDL_GetError());
    if (app.window) SDL_DestroyWindow(app.window);
    app.window = nullptr;
    return false;
}

SDL_AppResult SDL_AppInit(void** state, int argc, char** argv) {
    auto& app = *new App{};
    *state = &app;
    for (int i=1;i<argc;++i) {
        if (!SDL_strcmp(argv[i],"--connect")) {
            if (++i==argc) {SDL_Log("Use --connect IPv4[:porta]");return SDL_APP_FAILURE;}
            app.ui.address=argv[i];app.fromCLI=true;continue;
        }
        if (!SDL_strcmp(argv[i],"--wait-players")) {
            if (++i==argc || SDL_strlen(argv[i])!=1 || argv[i][0]<'1' || argv[i][0]>'8')
                return SDL_APP_FAILURE;
            app.waitPlayers=argv[i][0]-'0';continue;
        }
        if (!SDL_strcmp(argv[i],"--creative")) app.survival.enabled=false;
        if (!SDL_strcmp(argv[i],"--first-person")) app.thirdPerson=false;
        if (!SDL_strcmp(argv[i],"--menu")) app.ui.open=true;
        if (!SDL_strcmp(argv[i],"--test")) app.test=true;
        if (!SDL_strcmp(argv[i],"--capture")) app.capture=true;
        if (!SDL_strcmp(argv[i],"--demo")) app.demo=true;
        if (!SDL_strcmp(argv[i],"--touch")) app.touch=true;
        if (!SDL_strcmp(argv[i],"--portrait")) app.portrait=true;
    }
#if defined(SDL_PLATFORM_LINUX) && !defined(SDL_PLATFORM_ANDROID)
    // A variável SDL_VIDEO_FORCE_EGL=0 ainda permite optar pela seleção do SDL.
    SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL,"1");
#endif
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS,"0");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
#if defined(SDL_PLATFORM_IOS)
    if (!openGL(app, 0)) return SDL_APP_FAILURE;
#else
    if (!openGL(app, 2) && !openGL(app, 0)) return SDL_APP_FAILURE;
#endif
    SDL_Log("%s | %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
            reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    GLint major{}, bits{};
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_DEPTH_BITS, &bits);
    if (major < 3 || bits == 0) {
        SDL_Log("Requer OpenGL ES 3.0+ e buffer de profundidade.");
        return SDL_APP_FAILURE;
    }
#ifndef SDL_PLATFORM_IOS
    app.limit = !SDL_GL_SetSwapInterval(1);
#endif  // No iOS a SDL já chama SDL_AppIterate pelo CADisplayLink.
    app.menu=!(app.test || app.capture || app.demo || app.fromCLI || app.ui.open);
    voxel::generate(app.world);
    if(!app.player.recover(app.world,app.camera)) {
        SDL_Log("Não há espaço para nascer no cais.");
        return SDL_APP_FAILURE;
    }
    if(char* pref=SDL_GetPrefPath("Veyrath","Veyrath")){app.savePath=std::string(pref)+"world62.save";SDL_free(pref);}
    if(app.menu && app.infinite.load(app.savePath,app.world,app.camera,app.survival,app.input.selected,app.thirdPerson)){app.started=true;app.player.recover(app.world,app.camera);}
    app.physics.init(app.world,!(app.demo || app.test || app.capture));
    if (app.demo) {
        app.survival.enabled=false;
        voxel::edit(app.world,app.camera,voxel::Action::Break,voxel::Block::Air);
        auto side=app.camera;
        side.yaw=std::atan2(3.f,6.6f);
        side.pitch=-std::atan2(2.2f,std::hypot(3.f,6.6f));
        voxel::edit(app.world,side,voxel::Action::Break,voxel::Block::Air);
        if (app.capture || app.test) for (int i=0;i<6;++i) app.physics.tick(app.world);
    }
    if (!app.renderer.init(app.world,!(app.test || app.capture || app.demo))) return SDL_APP_FAILURE;
    if (!app.hud.init() || !app.avatars.init()) return SDL_APP_FAILURE;
    SDL_Log("Veyrath 6.4 | %s | Espaço pula, F5 muda a câmera",SDL_GetCurrentVideoDriver());
    if (app.fromCLI) {
        join(app);
        if (!app.net) {SDL_Log("Use um IPv4 válido e porta de 1 a 65535");return SDL_APP_FAILURE;}
    }
    layout(app);
    app.last = SDL_GetTicksNS();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* state, SDL_Event* e) {
    auto& app = *static_cast<App*>(state);
    if (e->type == SDL_EVENT_QUIT || e->type == SDL_EVENT_TERMINATING)
        return SDL_APP_SUCCESS;
    // Os eventos de ciclo de vida podem chegar em outra thread.
    if (e->type==SDL_EVENT_WILL_ENTER_BACKGROUND) {
        app.paused=true;
        app.reset=true;
    } else if (e->type==SDL_EVENT_DID_ENTER_FOREGROUND) app.paused=false;
    else if (!app.paused && !app.reset && e->type!=SDL_EVENT_WILL_ENTER_FOREGROUND &&
             e->type!=SDL_EVENT_DID_ENTER_BACKGROUND) events(app,*e);
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void* state) {
    auto& a = *static_cast<App*>(state);
    if(a.paused && !a.backgroundSaved) {saveWorld(a); a.backgroundSaved=true;}
    if (a.paused || (SDL_GetWindowFlags(a.window) & SDL_WINDOW_MINIMIZED)) {
        SDL_Delay(32);
        return SDL_APP_CONTINUE;
    }
    a.backgroundSaved=false;
    if (a.reset.exchange(false)) { saveWorld(a); layout(a); a.last=SDL_GetTicksNS(); }
    const Uint64 now = SDL_GetTicksNS();
    const double elapsedSeconds=(now-a.last)*1e-9;
    const float dt = std::min(.05f, float(elapsedSeconds));
    a.last = now;
    int w{}, h{};
    if (!SDL_GetWindowSizeInPixels(a.window, &w, &h)) {
        SDL_Log("Tamanho da janela: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    if (w < 1 || h < 1) { SDL_Delay(16); return SDL_APP_CONTINUE; }

    const bool* key = SDL_GetKeyboardState(nullptr);
    auto axis = [key](SDL_Scancode pos, SDL_Scancode neg) {
        return float(key[pos] - key[neg]);
    };
    if (w!=a.pixels.x || h!=a.pixels.y) layout(a);
    service(a,dt);
    mouseCapture(a);
    auto movement=a.input.movement()+Vec3{
        axis(SDL_SCANCODE_D,SDL_SCANCODE_A),0,axis(SDL_SCANCODE_W,SDL_SCANCODE_S)};
    const bool jump=std::exchange(a.input.jumpPressed,false) && !a.ui.open && !a.menu;
    if (std::exchange(a.input.changeView,false) && !a.ui.open) a.thirdPerson=!a.thirdPerson;
    if (a.ui.open || a.menu || a.crafting) movement={};
    else {
        applyLook(a);
        a.camera.turn(dt*1.7f*axis(SDL_SCANCODE_RIGHT,SDL_SCANCODE_LEFT),
                      dt*1.7f*axis(SDL_SCANCODE_UP,SDL_SCANCODE_DOWN));
    }
    if (a.net && a.net->ready() &&
        ((jump && !a.net->jump()) || !a.net->drive(a.camera,movement,dt))) leave(a,true);
    const bool online=a.ui.state==LinkUI::Online;
    if (!online && !a.crafting && !a.menu && !a.ui.open && !a.test && !a.capture) {
        a.survival.tick(float(std::min(elapsedSeconds,1.0)),movement.dot(movement)>.01f);
        if(a.survival.enabled) {
            if(a.survival.health<=0) {auto keepTime=a.survival.clock;a.survival=voxel::Survival{};a.survival.clock=keepTime;a.camera=Camera{}; if(a.infinite.active){a.camera.eye={72.5f,float(std::max(7,a.infinite.height(a.infinite.ox+72,a.infinite.oz+72))+1)+voxel::Player::Eye,72.5f};} a.player={};}
            if(a.survival.energy<10) movement=movement*.45f;
        }
        a.physics.advance(a.world,elapsedSeconds);
        a.player.advance(a.world,a.camera,movement,jump,elapsedSeconds);
        const int ox=a.infinite.ox,oz=a.infinite.oz;
        if(a.infinite.shift(a.world,a.camera)) {
            if(a.renderedWorld==&a.world)a.renderer.shiftWindow(a.world,a.infinite.ox-ox,a.infinite.oz-oz);
            else a.world.invalidate();
            a.physics.init(a.world,true);
        }
        voxel::updatePower(a.world);
        if(SDL_GetTicks()-a.lastSave>15000){saveWorld(a);a.lastSave=SDL_GetTicks();}
    }
    auto& world=online ? a.net->state : a.world;
    const auto hit=voxel::raycast(world,a.camera.eye,a.camera.front());
    const auto focus=hit ? hit->cell : voxel::Point{-2,-2,-2};
    glViewport(0,0,w,h);
    if(a.renderedWorld!=&world){
        a.renderer.discardMeshes();world.invalidate();a.renderedWorld=&world;
    }
    const bool realtime=!(a.test||a.capture);
    a.renderer.sync(world,realtime?4:-1,voxel::cellAt(a.camera.eye));
    const auto view=voxel::cameraView(world,a.camera,a.thirdPerson,hit?hit->distance:voxel::Reach);
    const auto matrix=view.camera.matrix(float(w)/h);
    const auto* client=online?a.net.get():nullptr;
    a.avatars.update(client,a.camera,dt);
    auto render=[&](bool cull) {
        auto frame=a.renderer.draw(matrix,cull,focus,true,online?0.f:a.survival.clock);
        a.avatars.draw(world,client,a.camera,view.showBody,matrix,float(w)/h);
        a.renderer.finishDepth();
        a.hud.draw(w,h,a.input,a.touch,bool(hit),a.ui,online?nullptr:&a.survival,a.menu,a.started,a.crafting);
        return frame;
    };
    const auto frame=render(a.cull);
    if (a.fromCLI && (a.capture||a.test) && (!online || a.ui.count<a.waitPlayers)) {
        if(!a.net || SDL_GetTicks()-a.startDial>12000) {
            SDL_Log("Não foi possível reunir os jogadores solicitados.");return SDL_APP_FAILURE;
        }
        SDL_Delay(5);
        return SDL_APP_CONTINUE;
    }
    if (a.test || a.capture) {
        // Leituras síncronas restritas aos modos de teste e captura.
        std::vector<voxel::Pixel> pixels(size_t(w)*h);
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        if (a.capture) {
            for (int y=0;y<h/2;++y)
                std::swap_ranges(pixels.begin()+y*w,pixels.begin()+(y+1)*w,
                                 pixels.begin()+(h-1-y)*w);
            auto* surface=SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_RGBA32,pixels.data(),w*4);
            bool saved=surface && SDL_SaveBMP(surface,"Veyrath-6.0.bmp");
            SDL_DestroySurface(surface);
            if (!saved) SDL_Log("Captura: %s",SDL_GetError());
            return saved ? SDL_APP_SUCCESS : SDL_APP_FAILURE;
        }
        const auto full=render(false);
        auto reference=pixels;
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,reference.data());
        const GLenum error=glGetError();
        const bool varied=std::any_of(pixels.begin(),pixels.end(),[&](auto p){return p!=pixels[0];});
        SDL_Log("Draws %d/%d | quads %d | imagens iguais: %s | GL 0x%x",
            frame.draws,full.draws,frame.quads,pixels==reference ? "sim" : "não",error);
        return !error && varied && pixels==reference && frame.draws>0 &&
               frame.draws<full.draws && full.draws==frame.drawable
            ? SDL_APP_SUCCESS : SDL_APP_FAILURE;
    }
    if (now-a.lastTitle>500000000) {
        char title[160];
        SDL_snprintf(title,sizeof title,"Veyrath 6.4 | Solo | F5 câmera | F3 culling %s | %d/%d draws | %d quads | fila de água %zu",
                     a.cull ? "ON" : "OFF",frame.draws,frame.drawable,frame.quads,a.physics.pendingWater());
        if (online) SDL_snprintf(title,sizeof title,"Veyrath | P%d | %d/8 online | %u ms | mapa %u | %d draws",
            a.ui.me+1,a.ui.count,a.ui.ping,a.net->version(),frame.draws);
        SDL_SetWindowTitle(a.window,title);
        a.lastTitle=now;
    }
    if (!SDL_GL_SwapWindow(a.window)) {
        SDL_Log("Swap: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    const Uint64 elapsed = SDL_GetTicksNS()-now;
    if (a.limit && elapsed < 16666667) SDL_DelayNS(16666667-elapsed);
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void* state, SDL_AppResult) {
    auto* a = static_cast<App*>(state);
    if (!a) return;
    saveWorld(*a);
    if (a->context) {
        if (!a->paused && SDL_GL_GetCurrentContext() == a->context) {
            a->avatars.release();
            a->hud.release();
            a->renderer.release();
        }
        SDL_GL_DestroyContext(a->context);
    }
    if (a->window) SDL_DestroyWindow(a->window);
    delete a;
}
