#pragma once
#include "renderer.hpp"
#include "net/client.hpp"

namespace voxel {
// Os exploradores compartilham um único lote. A câmera coincide com o visor.
class Avatars {
    struct V { Vec3 pos; Pixel paint; };
    std::vector<V> batch;
    GLuint program{},vao{},vbo{};
    GLint vp{};
    static constexpr Pixel colors[]={{241,164,37,255},{255,94,68,255},{51,207,198,255},{161,130,238,255},
        {143,204,55,255},{64,141,255,255},{247,112,159,255},{233,215,118,255}};
    static constexpr Pixel dark{28,39,57,255},slate{60,83,105,255},shell{249,241,210,255},
        glow{103,246,255,255};
    struct Motion {
        Vec3 prev{};
        bool seen{};
        float phase{},amount{},air{};
        void update(Vec3 eye,float dt) {
            const Vec3 diff=eye+prev*(-1);
            prev=eye;
            if(!seen || dt<=0 || diff.dot(diff)>2.f) {
                *this={eye,true};return;
            }
            float distance=std::hypot(diff.x,diff.z);
            phase=std::fmod(phase+distance*2.62f,6.2831853f);
            float t=std::min(1.f,dt*16);
            amount+=(std::min(1.f,distance/(dt*5.f))-amount)*t;
            air+=(std::min(1.f,std::abs(diff.y)/(dt*2.8f))-air)*t;
        }
        float swing() const {return std::sin(phase)*amount*(1-air);}
    };
    std::array<Motion,net::Players> motion{};
    void prism(Vec3 origin,Vec3 dx,Vec3 dy,Vec3 dz,Pixel color) {
        std::array<Vec3,8> v;
        for(int i=0;i<8;++i) v[i]=origin+dx*(i&1 ? .5f:-.5f)
            +dy*(i&2 ? .5f:-.5f)+dz*(i&4 ? .5f:-.5f);
        auto side=[&](int a,int b,int d,int e,int light){
            Pixel col=color;
            for(int j=0;j<3;++j) col[j]=Byte(col[j]*light/255);
            for(int k:{a,b,d,a,d,e}) batch.push_back({v[k],col});
        };
        side(4,5,7,6,219); side(1,0,2,3,240);
        side(0,4,6,2,175); side(5,1,3,7,195);
        side(2,6,7,3,255); side(0,1,5,4,132);
    }
    // Projeta uma sombra curta só sobre as faces realmente sob os pés.
    void shadow(const World& w,Vec3 eye) {
        const float feet=eye.y-Player::Eye;
        constexpr float width[]={.22f,.37f,.46f,.49f,.49f,.46f,.37f,.22f};
        for(int strip=0;strip<8;++strip) {
            float x0=eye.x-width[strip],x1=eye.x+width[strip];
            float z0=eye.z+(strip-4)*.115f, z1=z0+.115f;
            for(int z=int(std::floor(z0));z<=int(std::floor(z1));++z)
            for(int x=int(std::floor(x0));x<=int(std::floor(x1));++x) {
                float a=std::max(float(x),x0),b=std::min(x+1.f,x1);
                float l=std::max(float(z),z0),r=std::min(z+1.f,z1);
                if(a>=b || l>=r) continue;
                for (int y=int(std::floor(feet+.02f))-1;y>=0 && feet-y<4;--y) {
                    auto block=w.get({x,y,z});
                    if (block==Block::Air) continue;
                    if (!solid(block)) break;
                    float top=y+1.006f;
                    Pixel ink{16,23,39,Byte(std::clamp(84.f-28.f*(feet-top),0.f,84.f))};
                    batch.insert(batch.end(),{{{a,top,l},ink},{{a,top,r},ink},{{b,top,r},ink},
                                              {{a,top,l},ink},{{b,top,r},ink},{{b,top,l},ink}});
                    break;
                }
            }
        }
    }
    void explorer(const Camera& c,int id) {
        const auto& walk=motion[id];
        const Pixel paint=colors[id];
        const Vec3 right=c.right(),up{0,1,0},back{-right.z,0,right.x};
        Vec3 yAxis=up,zAxis=back,base=c.eye;
        auto hinge=[&](float pivot,float angle) {
            yAxis=up*std::cos(angle)+back*std::sin(angle);
            zAxis=back*std::cos(angle)+up*(-std::sin(angle));
            base=c.eye+up*pivot+yAxis*(-pivot);
        };
        auto cube=[&](float x,float y,float z,float sx,float sy,float sz,Pixel color){
            prism(base+right*x+yAxis*y+zAxis*z,right*sx,yAxis*sy,zAxis*sz,color);
        };
        cube(0,-.55f,0,.51f,.60f,.34f,paint);
        cube(0,-.84f,0,.53f,.11f,.39f,dark);
        cube(0,-.2f,0,.29f,.18f,.28f,slate);
        cube(0,-.45f,-.178f,.34f,.094f,.028f,shell);
        cube(0,-.45f,-.2f,.11f,.046f,.025f,glow);
        cube(0,-.55f,.225f,.39f,.48f,.16f,dark);
        cube(0,-.55f,.316f,.31f,.375f,.055f,slate);
        cube(0,-.62f,.35f,.22f,.10f,.02f,paint);
        for(int k:{-1,1}) {
            cube(k*.062f,-.477f,.35f,.044f,.114f,.02f,glow);
            cube(k*.18f,-.55f,.29f,.04f,.27f,.05f,shell);
        }
        hinge(-.10f,-c.pitch*.55f);
        cube(0,0,0,.56f,.43f,.47f,shell);
        cube(0,.17f,0,.59f,.11f,.49f,paint);
        cube(0,.008f,-.24f,.50f,.21f,.065f,dark);
        cube(0,-.005f,-.28f,.32f,.048f,.018f,glow);
        cube(0,.005f,.244f,.33f,.105f,.038f,dark);
        cube(0,.005f,.266f,.22f,.04f,.012f,glow);
        for(int k:{-1,1}) cube(k*.29f,0,0,.075f,.18f,.23f,slate);
        for(int k:{-1,1}) {
            hinge(-.36f,-k*walk.swing()*.58f+walk.air*.72f);
            cube(k*.35f,-.413f,0,.19f,.245f,.32f,shell);
            cube(k*.35f,-.64f,-.025f,.163f,.24f,.235f,dark);
            cube(k*.35f,-.76f,-.05f,.18f,.14f,.25f,paint);
            cube(k*.35f,-.90f,-.05f,.171f,.14f,.205f,slate);
            hinge(-.89f,k*(walk.swing()*.64f+walk.air*.42f));
            cube(k*.133f,-1.11f,0,.217f,.47f,.235f,slate);
            cube(k*.133f,-1.34f,0,.212f,.17f,.226f,paint);
            cube(k*.133f,-1.50f,-.046f,.234f,.20f,.332f,dark);
            cube(k*.133f,-1.50f,.122f,.165f,.036f,.018f,glow);
        }
    }
    void submit(const std::array<float,16>& matrix) {
        if(batch.empty())return;
        glUseProgram(program); glUniformMatrix4fv(vp,1,GL_FALSE,matrix.data());
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(batch.size()*sizeof(V)),batch.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(batch.size()));
    }
public:
    bool init() {
        program=glCreateProgram();
        if(!Renderer::attach(program,GL_VERTEX_SHADER,R"(#version 300 es
            layout(location=0) in vec3 position;
            layout(location=1) in vec4 tint;
            uniform mat4 vp;
            out lowp vec4 v;
            void main(){gl_Position=vp*vec4(position,1.);v=tint;})") ||
            !Renderer::attach(program,GL_FRAGMENT_SHADER,R"(#version 300 es
            precision mediump float;
            in lowp vec4 v;
            out vec4 result;
            void main(){result=v;})")) return false;
        glLinkProgram(program);
        GLint ok{};glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) return false;
        vp=glGetUniformLocation(program,"vp");
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(V),nullptr);
        glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(V),
                              reinterpret_cast<void*>(offsetof(V,paint)));
        return glGetError()==0;
    }
    void update(const net::Client* client,const Camera& local,float dt) {
        const int me=client?client->me:0;
        for(int i=0;i<net::Players;++i) {
            if(i==me) motion[i].update(local.eye,dt);
            else if(client && client->bodies[i].present)
                motion[i].update(client->bodies[i].pose.eye,dt);
            else motion[i]={};
        }
    }
    void draw(const World& w,const net::Client* client,const Camera& local,bool body,
              const std::array<float,16>& matrix,float aspect) {
        const int me=client?client->me:0;
        batch.clear();
        if (body) shadow(w,local.eye);
        if (client) for(int i=0;i<net::Players;++i)
            if (i!=me && client->bodies[i].present) shadow(w,client->bodies[i].pose.eye);
        if (!batch.empty()) {
            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            submit(matrix);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            batch.clear();
        }
        if (client) for(int i=0;i<net::Players;++i)
            if (i!=me && client->bodies[i].present) explorer(client->bodies[i].pose,i);
        if (body) explorer(local,me);
        submit(matrix);
        if (body) return;
        // Luva em espaço de câmera. A área de profundidade curta mantém o punho
        // à frente do cenário sem limpar o buffer nem mudar o teste entre as peças.
        batch.clear();
        Camera hand{{0,0,0},0,0};
        const Vec3 x{.832f,0,-.555f},y{.201f,.932f,.302f},z{.517f,-.363f,.776f};
        const Vec3 anchor{.253f+.012f*motion[me].swing(),-.219f+.012f*motion[me].amount*
            std::cos(2*motion[me].phase),-.58f};
        auto piece=[&](float a,float b,float d,float sx,float sy,float sz,Pixel color) {
            prism(anchor+x*a+y*b+z*d,x*sx,y*sy,z*sz,color);
        };
        piece(0,0,.18f,.167f,.156f,.25f,colors[me]);
        piece(0,0,.086f,.177f,.169f,.043f,shell);
        piece(0,0,.044f,.175f,.167f,.046f,dark);
        piece(0,.088f,.045f,.082f,.018f,.035f,glow);
        piece(0,0,-.032f,.143f,.140f,.11f,slate);
        for(int i=0;i<4;++i) piece((i-1.5f)*.035f,.015f,-.095f,.032f,.11f,.054f,dark);
        piece(-.077f,.021f,-.02f,.043f,.069f,.073f,dark);
        // Ancorar à borda direita, mantendo proporções no formato vertical.
        const float factor=std::max(1.f,std::min(aspect,1.8f));
        for(auto& v:batch) {
            v.pos.x+=(-v.pos.z)*.37f*(factor-1.f);
            if (aspect>1.8f) v.pos.x+=(-v.pos.z)*.54f*(aspect-1.8f);
            if (aspect<1) v.pos.y-=-v.pos.z*.3f*(1.f/aspect-1);
        }
        glDepthRangef(0,.015f);
        submit(hand.matrix(aspect));
        glDepthRangef(0,1);
    }
    void release() {
        glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);glDeleteProgram(program);
    }
};
} // namespace voxel
