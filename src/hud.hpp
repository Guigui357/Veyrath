#pragma once
#include "renderer.hpp"
#include "controls.hpp"
#include "survival.hpp"
#include "connect_ui.hpp"
#include "labels.hpp"

namespace voxel {
// Uma única lista de triângulos para todos os controles. O atlas do terreno
// permanece na unidade 0. Atributos com raio negativo indicam faces de blocos.
class Hud {
    struct V { Pos xy,uv,extent; float radius,stroke; Pixel color; };
    std::vector<V> vertices;
    GLuint program{},vao{},vbo{};
    GLint viewport{};
    GLuint font{};
    float s=1;
    static constexpr Pixel ink{13,31,43,192}, white{249,253,250,246},
        gold{255,210,101,255}, rim{230,252,255,164}, shade{7,25,34,162};
    void quad(V a,V b,V c,V d) { vertices.insert(vertices.end(),{a,b,c,a,c,d}); }
    void box(Pos center,float w,float h,float radius,Pixel color,float stroke=0,Pos dir={1,0}) {
        Pos ext{w*s*.5f,h*s*.5f};
        auto vertex=[&](int i,int j) {
            Pos q{(ext.x+1)*i,(ext.y+1)*j};
            Pos xy=center+dir*q.x+Pos{-dir.y,dir.x}*q.y;
            return V{xy,q,ext,radius*s,stroke*s,color};
        };
        quad(vertex(-1,-1),vertex(1,-1),vertex(1,1),vertex(-1,1));
    }
    void line(Pos a,Pos b,float width,Pixel color) {
        auto v=b-a;
        const float len=v.length();
        if (len>0) box((a+b)*.5f,len/s+width,width,width*.5f,color,0,v*(1/len));
    }
    void button(Pos p,float r,bool pressed) {
        box(p,2*r,2*r,r,pressed ? Pixel{25,125,119,230} : ink);
        box(p,2*r,2*r,r,pressed ? gold : rim,1.6f);
    }
    void icon(Pos center,Block block) {
        auto p=[&](float x,float y){return center+Pos{x,y}*s;};
        auto face=[&](Pos a,Pos b,Pos c,Pos d,Tile t,Byte light) {
            auto vert=[&](Pos xy,float u,float v) {
                Pos uv{(int(t)%4+u)*.25f,(int(t)/4+v)*.25f};
                return V{xy,uv,{},-1,0,{light,light,light,255}};
            };
            quad(vert(a,0,1),vert(b,1,1),vert(c,1,0),vert(d,0,0));
        };
        auto side=faceTile(block,0,1);
        face(p(-16,-8),p(0,0),p(0,18),p(-16,10),side,215);
        face(p(0,0),p(16,-8),p(16,10),p(0,18),side,166);
        face(p(0,-16),p(16,-8),p(0,0),p(-16,-8),faceTile(block,1,1),255);
    }
    void touchButtons(const Controls& c) {
        const Layout& ui=c.ui;
        const Pos center=ui.shatter;
        button(center,24,c.held(Role::Shatter));
        // Fragmentos laranja identificam a ação de destruição em área.
        for (int k=0;k<8;++k) {
            const float angle=.78539816f*k;
            Pos ray{std::cos(angle),std::sin(angle)};
            line(center+ray*(8*s),center+ray*(s*(k%2?13.f:16.f)),2.6f,{255,147,89,255});
        }
        box(center,8,8,1,white,0,{.707107f,.707107f});
        const auto pad=ui.stick;
        box(pad,134,134,67,{7,28,42,105});
        box(pad,134,134,67,rim,1.6f);
        for (Pos a : {Pos{0,-1},Pos{1,0},Pos{-1,0},Pos{0,1}}) {
            const Pos b{-a.y,a.x};
            for (float k:{-1.f,1.f}) line(pad+a*(55*s),pad+(a*49+b*(k*6))*s,2,rim);
        }
        Pos knob=pad+c.stick*(40*s);
        box(knob,52,52,26,c.held(Role::Walk)?gold:Pixel{230,249,245,184});
        box(knob,52,52,26,white,1.4f);
        button(ui.up,23,c.held(Role::Jump));
        for (float x:{-10.f,10.f})
            line(ui.up+Pos{x,1.f}*s,ui.up+Pos{0,-9.f}*s,3.f,white);
        line(ui.up+Pos{0,-8}*s,ui.up+Pos{0,8}*s,3,white);
        line(ui.up+Pos{-9,12}*s,ui.up+Pos{9,12}*s,2.3f,gold);
        button(ui.camera,23,c.held(Role::Camera));
        box(ui.camera,27,18,4,white,2.4f);
        box(ui.camera,10,10,5,gold,2.2f);
        box(ui.camera+Pos{-5,-10}*s,8,5,1,white);
        button(ui.mine,32,c.held(Role::Mine));
        button(ui.build,32,c.held(Role::Build));
        auto m=[&](float x,float y){return ui.mine+Pos{x,y}*s;};
        line(m(-12,13),m(9,-9),5,gold);
        line(m(-7,-14),m(4,-10),4,white);
        line(m(4,-10),m(11,-3),6,white);
        line(m(11,-3),m(14,7),4,white);
        auto b=[&](float x,float y){return ui.build+Pos{x,y}*s;};
        for (float k:{-1.f,1.f}) {
            line(b(0,-16),b(k*14,-8),2.4f,white);
            line(b(k*14,-8),b(0,0),2.4f,white);
            line(b(k*14,-8),b(k*14,8),2.4f,white);
            line(b(k*14,8),b(0,16),2.4f,white);
        }
        line(b(0,0),b(0,16),2.4f,white);
        line(b(12,-14),b(22,-14),3,gold);
        line(b(17,-19),b(17,-9),3,gold);
    }
    void text(Pos center,std::string_view str,float scale,Pixel inkColor) {
        float k=std::max(1.f,std::min(std::round(scale*s),std::floor(2.25f*s)));
        float x=std::round(center.x-(6*str.size()-1)*k/2);
        const float y=std::round(center.y-3.5f*k);
        for(unsigned char ch:str) {
            auto vert=[&](int i,int j) {
                return V{{x+i*k,y+j*k},{(ch%16*8+i)/128.f,(ch/16*8+j)/64.f},
                         {},-2,0,inkColor};
            };
            if(ch>32 && ch<128) quad(vert(0,0),vert(5,0),vert(5,7),vert(0,7));
            x+=6*k;
        }
    }
    void connection(int w,int h,const LinkUI& ui) {
        using L=LinkUI;
        const Pixel mint{117,246,207,255},muted{171,203,216,255},orange{255,152,95,255},
            panel{12,30,42,250},key{34,62,76,255};
        const auto pos=[&](float x,float y){return ui.center+Pos{x*s,y*s};};
        char buf[48]{};
        if (!ui.open) {
            float width=ui.tabWidth();
            auto origin=ui.tab;
            auto center=origin+Pos{width/2,20}*s;
            box(center,width,40,12,ink);
            box(center,width,40,12,rim,1);
            for(int i=0;i<3;++i)
                box(origin+Pos{14.f+i*6,26.f-i*3}*s,3.8f,6+6*i,1,ui.state==L::Online?mint:gold);
            if (ui.state==L::Online) {
                SDL_snprintf(buf,sizeof buf,"P%d %d/8 %uMS",ui.me+1,ui.count,std::min(999u,ui.ping));
                text(center+Pos{14*s,0},buf,1.61f,white);
            } else text(center+Pos{12*s,0},"REDE",2,white);
            if (ui.denied) {
                auto notice=pos(0,47);
                box(notice,152,26,7,ink);text(notice,"ACAO RECUSADA",1.5f,orange);
            }
            return;
        }
        box({w*.5f,h*.5f},w/s+2,h/s+2,0,{0,10,22,117});
        box(ui.center,336,382,20,panel);
        box(ui.center,336,382,20,{114,193,195,185},1.4f);
        text(pos(-29,-154),"MULTIPLAYER",2.65f,white);
        box(pos(131,-154),34,34,9,key);
        for(int k:{-1,1}) line(pos(125,-154-6*k),pos(137,-154+6*k),2,white);
        if (ui.state==L::Online || ui.state==L::Dialing) {
            bool online=ui.state==L::Online;
            text(pos(0,-94),online ? "CONECTADO" : "CONECTANDO",2,online?mint:gold);
            text(pos(0,-53),ui.address,1.85f,white);
            if(online) {
                SDL_snprintf(buf,sizeof buf,"JOGADOR %d",ui.me+1);
                text(pos(0,0),buf,2.4f,mint);
                SDL_snprintf(buf,sizeof buf,"%d DE 8 ONLINE",ui.count);
                text(pos(0,40),buf,1.8f,white);
                SDL_snprintf(buf,sizeof buf,"PING %u MS",ui.ping);
                text(pos(0,76),buf,1.7f,muted);
            } else {
                SDL_snprintf(buf,sizeof buf,"MAPA %d/100",ui.percent);
                text(pos(0,5),buf,1.9f,white);
                box(pos(0,43),260,8,4,key);
                if (ui.percent>0) box(pos(-130+1.3f*ui.percent,43),2.6f*ui.percent,8,3,mint);
            }
            box(pos(0,151),292,46,10,key);
            text(pos(0,151),online?"SAIR DA PARTIDA":"CANCELAR",2,orange);
            return;
        }
        bool err=ui.state==L::Invalid||ui.state==L::Failed;
        text(pos(0,-119),ui.state==L::Invalid ? "IP OU PORTA INVALIDA" :
            ui.state==L::Failed ? "SEM CONEXAO" : "IPV4 / PORTA 24680",1.7f,err?orange:muted);
        box(pos(0,-88),294,38,9,{6,18,28,255});
        box(pos(0,-88),294,38,9,err?orange:mint,1);
        text(pos(0,-88),ui.address.empty()?"IP DO SERVIDOR":ui.address,1.85f,
             ui.address.empty()?muted:white);
        for(int i=0;i<12;++i) {
            auto xy=ui.center+ui.key(i)*s;
            box(xy,94,41,9,key);
            text(xy,std::string_view(LinkUI::digits+i,1),2.3f,white);
        }
        box(pos(-103,151),88,46,10,key);text(pos(-103,151),"DEL",2,orange);
        box(pos(49,151),194,46,10,mint);text(pos(49,151),"ENTRAR",2,panel);
    }
public:
    bool init() {
        vertices.reserve(950);
        program=glCreateProgram();
        if (!Renderer::attach(program,GL_VERTEX_SHADER,R"(#version 300 es
            layout(location=0) in vec2 pos;
            layout(location=1) in vec2 uv;
            layout(location=2) in vec4 shape;
            layout(location=3) in vec4 tint;
            uniform vec2 viewport;
            out highp vec2 q;
            flat out highp vec4 sizeRS;
            flat out lowp vec4 paint;
            void main(){
                gl_Position=vec4(pos/viewport*vec2(2.,-2.)+vec2(-1.,1.),0.,1.);
                q=uv;sizeRS=shape;paint=tint;
            })") ||
            !Renderer::attach(program,GL_FRAGMENT_SHADER,R"(#version 300 es
            precision highp float;
            in highp vec2 q;
            flat in highp vec4 sizeRS;
            flat in lowp vec4 paint;
            uniform sampler2D atlas;
            uniform sampler2D font;
            out vec4 result;
            void main(){
                if(sizeRS.z< -1.5) {
                    result=vec4(paint.rgb,paint.a*textureLod(font,q,0.).r);
                } else if(sizeRS.z<0.) {
                    result=textureLod(atlas,clamp(q,vec2(.00001),vec2(.99999)),0.)*paint;
                } else {
                    vec2 v=abs(q)-sizeRS.xy+sizeRS.z;
                    float d=min(max(v.x,v.y),0.)+length(max(v,0.))-sizeRS.z;
                    if(sizeRS.w>0.) d=max(d,-d-sizeRS.w);
                    result=vec4(paint.rgb,paint.a*(1.-smoothstep(-.65,.65,d)));
                }
            })")) return false;
        glLinkProgram(program);
        GLint linked{};
        glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if (!linked) {
            char log[1024]{};
            glGetProgramInfoLog(program,sizeof log,nullptr,log);
            SDL_Log("HUD: %s",log);
            return false;
        }
        glUseProgram(program);
        viewport=glGetUniformLocation(program,"viewport");
        glUniform1i(glGetUniformLocation(program,"atlas"),0);
        glUniform1i(glGetUniformLocation(program,"font"),1);
        glGenTextures(1,&font);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,font);
        const auto letters=labelAtlas();
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,128,64,0,GL_RED,GL_UNSIGNED_BYTE,letters.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glActiveTexture(GL_TEXTURE0);
        glGenVertexArrays(1,&vao);
        glBindVertexArray(vao);
        glGenBuffers(1,&vbo);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        for (int i=0;i<4;++i) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(V),nullptr);
        glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(V),(void*)offsetof(V,uv));
        glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(V),(void*)offsetof(V,extent));
        glVertexAttribPointer(3,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(V),(void*)offsetof(V,color));
        return glGetError()==0;
    }

    void gameplay(int w,int h,const Controls& c,bool touch,bool hit) {
        if (touch) touchButtons(c);
        box(c.ui.bar,327,61,15,ink);
        for (int i=0;i<int(Palette.size());++i) {
            Pos p=c.ui.slot(i);
            const bool selected=i==c.selected;
            box(p,49,49,10,selected ? Pixel{125,90,41,232} : shade);
            box(p,49,49,10,selected?gold:Pixel{193,225,230,88},selected?3:1);
            icon(p,Palette[i]);
        }
        Pos center{w*.5f,h*.5f};
        for (Pos dir : {Pos{1,0},Pos{-1,0},Pos{0,1},Pos{0,-1}}) {
            line(center+dir*(4*s),center+dir*(10*s),4,shade);
            line(center+dir*(4*s),center+dir*(10*s),2,hit?gold:white);
        }
        box(center,2,2,1,white);
    }
    void draw(int w,int h,const Controls& c,bool touch,bool hit,const LinkUI& ui,const Survival* survival=nullptr, bool menu=false, bool started=false,bool crafting=false) {
        vertices.clear();
        s=c.ui.scale;
        if (!ui.open) gameplay(w,h,c,touch,hit);
        if(!ui.open && survival && survival->enabled) {
            const float values[]={survival->health,survival->food,survival->energy};
            const Pixel colors[]={{220,75,75,255},{230,170,65,255},{70,190,200,255}};
            const char* names[]={"VIDA","FOME","ENERGIA"};
            for(int i=0;i<3;++i) {
                Pos p{w*.5f,(20+i*19)*s};
                box(p,160,15,3,ink);
                if(values[i]>0) box(p+Pos{(values[i]-100)*.7f*s,0},values[i]*1.4f,12,2,colors[i]);
                text(p,names[i],1.2f,white);
            }
            for(int i=0;i<6;++i) {
                char count[16]; SDL_snprintf(count,sizeof count,"%d",survival->stock[i]);
                text(c.ui.slot(i)+Pos{0,-35*s},count,1.5f,white);
            }
        }
        connection(w,h,ui);
        if(!menu&&!ui.open&&survival){
            int minutes=skyAtTime(survival->clock).minutes;
            char hour[16];SDL_snprintf(hour,sizeof hour,"%02d:%02d",minutes/60,minutes%60);
            auto clockPos=c.ui.shatter+Pos{-79*s,0};
            box(clockPos,82,30,8,ink);text(clockPos,hour,1.8f,gold);
            for(int i=0;i<2;++i){
                Pos p=ui.tab+Pos{48.f,66.f+46*i}*s;
                box(p,96,40,10,ink);text(p,i?"USAR":"CRAFT",2,white);
            }
            if(c.selected>=6&&c.selected<9){
                char label[40];
                SDL_snprintf(label,sizeof label,"%s  %d",recipes[c.selected-6].name,survival->stock[c.selected]);
                Pos p=c.ui.bar+Pos{0,-62*s};
                box(p,170,28,8,ink);text(p,survival->enabled?label:recipes[c.selected-6].name,1.6f,gold);
            }
        }
        if (!menu && !ui.open) { box({w*.5f, h*.10f},110,32,7,ink); text({w*.5f,h*.10f},"MENU",1.5f,white); }
        if(crafting && survival){
            vertices.clear();
            auto at=[&](float x,float y){return ui.center+Pos{x,y}*s;};
            const Pixel panel{13,28,40,252},mint{111,241,192,255},dim{138,153,164,255};
            box({w*.5f,h*.5f},w/s+2,h/s+2,0,shade);
            box(ui.center,342,344,16,panel);
            text(at(0,-145),"OFICINA REDSTONE",2,gold);
            char buf[64];
            SDL_snprintf(buf,sizeof buf,"MADEIRA %d / PEDRA %d",survival->stock[3],survival->stock[1]);
            text(at(0,-111),survival->enabled?buf:"CRIATIVO",1.45f,white);
            const char* costs[]={"1 MADEIRA 1 PEDRA","1 MADEIRA 1 FIO","2 PEDRA 1 FIO"};
            for(int i=0;i<3;++i){
                float y=-54.f+62*i;
                bool can=survival->canCraft(i), equip=!survival->enabled||survival->stock[6+i]>0;
                box(at(-50,y),216,52,8,{28,54,67,255});
                box(at(111,y),94,52,8,equip?Pixel{21,100,89,255}:shade);
                SDL_snprintf(buf,sizeof buf,"FAZER %d %s",recipes[i].out,recipes[i].name);
                text(at(-50,y-10),survival->enabled?buf:recipes[i].name,1.5f,can||!survival->enabled?mint:dim);
                text(at(-50,y+11),survival->enabled?costs[i]:"LIVRE",1.3f,white);
                SDL_snprintf(buf,sizeof buf,"%d",survival->stock[6+i]);
                text(at(111,y-10),"EQUIPAR",1.5f,equip?white:dim);
                text(at(111,y+11),survival->enabled?buf:"LIVRE",1.4f,gold);
            }
            box(at(0,135),292,40,10,shade);text(at(0,135),"VOLTAR",2,white);
        }
        if(menu) {
            vertices.clear();
            s=std::min(w/440.f,h/300.f);
            box({w*.5f,h*.5f},w/s+2,h/s+2,0,{9,24,34,248});
            text({w*.5f,h*.14f},"VEYRATH",3,gold);
            const char* labels[]={started?"NOVO SURVIVAL (APAGA)":"NOVO SURVIVAL",started?"NOVO CRIATIVO (APAGA)":"NOVO CRIATIVO",started?"CONTINUAR":"VALE ORIGINAL","MULTIPLAYER"};
            for(int i=0;i<4;++i){Pos p{w*.5f,h*(.34f+i*.15f)};box(p,280,36,8,shade);box(p,280,36,8,rim,1);text(p,labels[i],2,white);}
        }
        glUseProgram(program);
        glUniform2f(viewport,float(w),float(h));
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(vertices.size()*sizeof(V)),vertices.data(),GL_STREAM_DRAW);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(vertices.size()));
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }
    void release() {
        glDeleteTextures(1,&font);
        glDeleteBuffers(1,&vbo);
        glDeleteVertexArrays(1,&vao);
        glDeleteProgram(program);
    }
};
} // namespace voxel
