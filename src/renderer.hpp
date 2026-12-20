#pragma once
#include <SDL3/SDL.h>
#ifdef SDL_PLATFORM_IOS
#include <OpenGLES/ES3/gl.h>
#else
#include <GLES3/gl3.h>
#endif
#include <array>
#include <cstddef>
#include <cstdint>
#include "mesh.hpp"
#include "daylight.hpp"
#include "atlas.hpp"
#include "frustum.hpp"

namespace voxel {
struct Frame {
    int drawable{}, draws{}, quads{};
};
class Renderer {
    struct GpuChunk {
        GLuint vao{}, vbo{};
        Point origin{};
        int quads{},faces{};
    };
    std::vector<GpuChunk> chunks;
    Mesh scratch; // Reutiliza a capacidade entre edições.
    GLuint program{}, texture{}, ebo{};
    int indexCapacity{};
    GLenum indexType=GL_UNSIGNED_SHORT;
    GLuint sky{},skyVao{};
    GLint skyMatrix{},sunDir{},edge{},topColor{},stars{},mist{},tint{};
    GLint vp{}, base{}, focus{};
    GLenum depth{};

public:
    static bool attach(GLuint program, GLenum type, const char* code) {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &code, nullptr);
        glCompileShader(shader);
        GLint ok{};
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (ok) glAttachShader(program, shader);
        else {
            char log[1024]{};
            glGetShaderInfoLog(shader, sizeof log, nullptr, log);
            SDL_Log("Shader: %s", log);
        }
        glDeleteShader(shader);
        return ok != 0;
    }

private:
    // Todos os VAOs referenciam o mesmo padrão de dois triângulos por quad.
    void ensureIndices(int needed) {
        if (needed<=indexCapacity) return;
        indexCapacity=std::min(MaxQuads,std::max(needed,indexCapacity*2));
        indexType=indexCapacity<=16384 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;
        if (indexType==GL_UNSIGNED_SHORT) indicesFor<GLushort>();
        else indicesFor<GLuint>();
    }
    template<class Index> void indicesFor() {
        std::vector<Index> indices;
        indices.reserve(indexCapacity*6);
        for (int q=0;q<indexCapacity;++q)
            for (int k : {0,1,2,0,2,3}) indices.push_back(Index(4*q+k));
        glBindBuffer(GL_COPY_WRITE_BUFFER,ebo);
        glBufferData(GL_COPY_WRITE_BUFFER,GLsizeiptr(indices.size()*sizeof(Index)),
                     indices.data(),GL_STATIC_DRAW);
    }

    void upload(GpuChunk& g, const Mesh& m) {
        g.quads=m.quads();
        g.faces=m.faces;
        if (!g.quads) {
            glDeleteVertexArrays(1,&g.vao);
            glDeleteBuffers(1,&g.vbo);
            g.vao=g.vbo=0;
            return;
        }
        if (!g.vao) {
            glGenVertexArrays(1,&g.vao);
            glBindVertexArray(g.vao);
            glGenBuffers(1,&g.vbo);
            glBindBuffer(GL_ARRAY_BUFFER,g.vbo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(0,4,GL_UNSIGNED_BYTE,GL_FALSE,sizeof(Vertex),nullptr);
            glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_FALSE,sizeof(Vertex),
                                  reinterpret_cast<void*>(offsetof(Vertex,u)));
        } else glBindBuffer(GL_ARRAY_BUFFER,g.vbo);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(m.vertices.size()*sizeof(Vertex)),
                     m.vertices.data(),GL_STATIC_DRAW);
    }

public:
    bool init(World& world,bool progressive=false) {
        sky=glCreateProgram();
        if(!attach(sky,GL_VERTEX_SHADER,R"(#version 300 es
            uniform mat4 viewMatrix;
            out highp vec3 ray;
            void main(){
                vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
                mat4 m=transpose(viewMatrix);
                vec3 r=m[0].xyz,u=m[1].xyz;
                ray=m[3].xyz+r*p.x/dot(r,r)+u*p.y/dot(u,u);
                gl_Position=vec4(p,0.,1.);
            })") || !attach(sky,GL_FRAGMENT_SHADER,R"(#version 300 es
            precision highp float;
            in highp vec3 ray;
            uniform vec3 sunDir,edge,topColor;
            uniform float stars;
            out vec4 color;
            void main(){
                vec3 d=normalize(ray);
                vec3 rgb=mix(edge,topColor,smoothstep(0.,.85,d.y));
                if(stars>.01 && d.y>.05){
                    vec2 q=d.xz/(1.+d.y)*126.;
                    vec3 h=fract(floor(q).xyx*vec3(.1031,.1030,.0973));
                    h+=dot(h,h.yzx+33.33);
                    float k=fract((h.x+h.y)*h.z);
                    rgb+=stars*smoothstep(.05,.3,d.y)*step(.978,k)*(1.-smoothstep(.035,.15,length(fract(q)-.5)));
                }
                float a=dot(d,sunDir);
                rgb+=vec3(1.,.64,.25)*.45*smoothstep(.945,1.,a);
                rgb=mix(rgb,vec3(1.,.97,.78),smoothstep(.9975,.998,a));
                rgb+=vec3(.18,.26,.44)*.42*smoothstep(.96,1.,-a);
                rgb=mix(rgb,vec3(.85,.92,1.),smoothstep(.998,.9984,-a));
                color=vec4(rgb,1.);
            })"))return false;
        glLinkProgram(sky);
        GLint linked=0;glGetProgramiv(sky,GL_LINK_STATUS,&linked);
        if(!linked)return false;
        glGenVertexArrays(1,&skyVao);
        skyMatrix=glGetUniformLocation(sky,"viewMatrix");
        sunDir=glGetUniformLocation(sky,"sunDir");
        edge=glGetUniformLocation(sky,"edge");
        topColor=glGetUniformLocation(sky,"topColor");
        stars=glGetUniformLocation(sky,"stars");
        program=glCreateProgram();
        if (!attach(program,GL_VERTEX_SHADER,R"(#version 300 es
            layout(location=0) in vec4 posTile;
            layout(location=1) in vec4 uvLight;
            uniform mat4 vp;
            uniform vec3 base;
            uniform vec3 focus;
            out highp vec3 offsetToFocus;
            out highp vec2 uv;
            flat out highp vec2 cell;
            flat out mediump float light;
            out highp float distanceZ;
            void main() {
                vec3 pos=posTile.xyz+base-vec3(0.,uvLight.w*.125,0.);
                gl_Position=vp*vec4(pos,1.);
                offsetToFocus=pos-focus;
                distanceZ=gl_Position.w;
                cell=vec2(mod(posTile.w,4.),floor(posTile.w/4.));
                uv=uvLight.xy;
                light=uvLight.z/255.;
            })") ||
            !attach(program,GL_FRAGMENT_SHADER,R"(#version 300 es
            precision highp float;
            in highp vec2 uv;
            flat in highp vec2 cell;
            flat in mediump float light;
            in highp float distanceZ;
            in highp vec3 offsetToFocus;
            uniform sampler2D atlas;
            uniform vec3 mist,tint;
            out vec4 color;
            void main() {
                // Derivadas contínuas, antes do fract, evitam saltos de mip nas emendas.
                vec2 st=(cell+clamp(fract(uv),.001,.999))*.25;
                vec3 albedo=textureGrad(atlas,st,dFdx(uv)*.25,dFdy(uv)*.25).rgb;
                float haze=smoothstep(14.,110.,distanceZ);
                bool glow=(cell.x==3. && (cell.y==2. || cell.y==3.));
                color=vec4(mix(glow?albedo:albedo*light*tint,mist,haze),1.);
                vec3 a=abs(offsetToFocus);
                if (max(max(a.x,a.y),a.z)<.5001) {
                    // Segunda maior componente. Só realça a borda do voxel atingido.
                    float edge=max(min(a.x,a.y),min(max(a.x,a.y),a.z));
                    color.rgb=mix(color.rgb,vec3(1.,.91,.48),edge>.472 ? 1. : .12);
                }
            })")) return false;
        glLinkProgram(program);
        GLint ok{};
        glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if (!ok) {
            char log[1024]{};
            glGetProgramInfoLog(program,sizeof log,nullptr,log);
            SDL_Log("Link: %s",log);
            return false;
        }
        glUseProgram(program);
        mist=glGetUniformLocation(program,"mist");tint=glGetUniformLocation(program,"tint");
        focus=glGetUniformLocation(program,"focus");
        vp=glGetUniformLocation(program,"vp");
        base=glGetUniformLocation(program,"base");
        glUniform1i(glGetUniformLocation(program,"atlas"),0);
        glGenTextures(1,&texture);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexStorage2D(GL_TEXTURE_2D,5,GL_RGBA8,64,64);
        atlasLevels([](int level,int side,const Pixel* pixels){
            glTexSubImage2D(GL_TEXTURE_2D,level,0,0,side,side,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        });
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,4);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glClearColor(.65f,.84f,.94f,1.f);
        GLint fbo{};
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&fbo);
        depth=fbo ? GL_DEPTH_ATTACHMENT : GL_DEPTH;
        glGenBuffers(1,&ebo);
        chunks.resize(world.size());
        if(!progressive)sync(world);
        int faces=0,quads=0;
        for (const auto& g:chunks) { faces+=g.faces; quads+=g.quads; }
        SDL_Log("Chunks %d | faces expostas %d | quads %d | VBO %zu B | EBO %d B",
                world.size(),faces,quads,quads*4*sizeof(Vertex),indexCapacity*(indexType==GL_UNSIGNED_SHORT?12:24));
        GLenum err=glGetError();
        if (err) SDL_Log("Inicialização GL: 0x%x",err);
        return !err && vp>=0 && base>=0;
    }

    void discardMeshes() {
        for(auto& g:chunks){glDeleteVertexArrays(1,&g.vao);glDeleteBuffers(1,&g.vbo);g={};}
    }
    void shiftWindow(const World& world,int dx,int dz) {
        auto previous=std::move(chunks);
        chunks.resize(world.size());
        for(int i=0;i<world.size();++i){
            int old=world.previousChunk(i,dx,dz);
            if(old>=0){chunks[i]=previous[old];previous[old]={};}
            chunks[i].origin=world.origin(i);
        }
        for(auto& g:previous){glDeleteVertexArrays(1,&g.vao);glDeleteBuffers(1,&g.vbo);}
    }
    void sync(World& world, int budget=-1,Point center={}) {
        int required=0;
        auto rebuild=[&](int i) {
            greedy(world,i,scratch);
            auto& g=chunks[i];
            g.origin=world.origin(i);
            upload(g,scratch);
            required=std::max(required,g.quads);
        };
        if(budget<0)world.updateDirty(rebuild);
        else world.updateDirtyNear(rebuild,center,budget);
        ensureIndices(required);
    }

    Frame draw(const std::array<float,16>& matrix, bool cull, Point target={-2,-2,-2}, bool keepDepth=false,float seconds=0) const {
        auto skyState=skyAtTime(seconds);
        auto rgb=[](GLint loc,Vec3 v){glUniform3f(loc,v.x,v.y,v.z);};
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(sky);glBindVertexArray(skyVao);
        glUniformMatrix4fv(skyMatrix,1,GL_FALSE,matrix.data());
        rgb(sunDir,skyState.sun);rgb(edge,skyState.horizon);rgb(topColor,skyState.zenith);
        glUniform1f(stars,skyState.stars);
        glDrawArrays(GL_TRIANGLES,0,3);
        glEnable(GL_DEPTH_TEST);
        glUseProgram(program);
        glUniform3f(focus,target[0]+.5f,target[1]+.5f,target[2]+.5f);
        Frame stats{};
        const Frustum frustum(matrix);
        rgb(mist,skyState.horizon);rgb(tint,skyState.tint);
        glUniformMatrix4fv(vp,1,GL_FALSE,matrix.data());
        for (const auto& g:chunks) {
            if (g.quads==0) continue;
            ++stats.drawable;
            if (cull && !frustum.visible(g.origin)) continue;
            glUniform3f(base,float(g.origin[0]),float(g.origin[1]),float(g.origin[2]));
            glBindVertexArray(g.vao);
            glDrawElements(GL_TRIANGLES,6*g.quads,indexType,nullptr);
            ++stats.draws;
            stats.quads+=g.quads;
        }
        if (!keepDepth) finishDepth();
        return stats;
    }

    void finishDepth() const { glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&depth); }
    void release() {
        for (auto& g:chunks) {
            glDeleteVertexArrays(1,&g.vao);
            glDeleteBuffers(1,&g.vbo);
        }
        glDeleteBuffers(1,&ebo);
        glDeleteTextures(1,&texture);
        glDeleteVertexArrays(1,&skyVao);glDeleteProgram(sky);
        glDeleteProgram(program);
    }
};
} // namespace voxel
