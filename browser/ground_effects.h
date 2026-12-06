#pragma once
#include "environment.h"
#include "gameinitexit.h"
#include "collision.h"
#include <array>

// Original skid-strip upload. Stencil shadows live in shadows.h.
// Every road query uses a LOCAL cache index; presentation never changes an actor.
class GroundEffectsRenderer {
    GLuint program=0,vao=0,vbo=0;
    GLint viewLoc=-1,projectionLoc=-1,imageLoc=-1;
    struct Vertex{tVector3 pos;float u,v,r,g,b,a;};
    struct Batch{int texture,first,count;};
    std::vector<Vertex> vertices;
    std::vector<Batch> batches;
    void triangle(const Vertex& a,const Vertex& b,const Vertex& c){vertices.push_back(a);vertices.push_back(b);vertices.push_back(c);}
    bool init(){
        if(program)return true;
        const char* vs="#version 300 es\nprecision highp float;layout(location=0)in vec3 p;layout(location=1)in vec2 uv;layout(location=2)in vec4 color;uniform mat4 view,projection;out vec2 t;out vec4 c;out float depth;void main(){vec4 point=view*vec4(p,1);gl_Position=projection*point;t=uv;c=color;depth=-point.z;}";
        const char* fs="#version 300 es\nprecision highp float;in vec2 t;in vec4 c;in float depth;uniform sampler2D image;out vec4 color;void main(){color=texture(image,t)*c;color.a*=1.-smoothstep(50.,150.,depth);if(color.a<.002)discard;}";
        auto v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return false;
        program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);
        GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok){glDeleteProgram(program);program=0;return false;}
        viewLoc=glGetUniformLocation(program,"view");projectionLoc=glGetUniformLocation(program,"projection");imageLoc=glGetUniformLocation(program,"image");
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        const int size[]={3,2,4},offset[]={0,12,20};
        for(int i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,size[i],GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offset[i]));}
        return true;
    }
public:
    unsigned trackCount=0,drawCalls=0;
    void render(const float* view,const float* projection,const std::map<int,int>& bindings,const std::vector<GLuint>& textures,GLuint white){
        vertices.clear();batches.clear();trackCount=drawCalls=0;
        if(!gEnvironment||!gMapInfo)return;
        float light=std::clamp((gEnvironment->ambient.x+gEnvironment->ambient.y+gEnvironment->ambient.z)*.33f,0.f,1.f);
        for(const auto& t:PortableTracks()){
            auto texture=bindings.find(t.texture);if(texture==bindings.end())continue;
            int start=int(vertices.size());
            Vertex a{t.pos1r,0,t.l1*.18f,light,light,light,t.intensity1},b{t.pos2r,0,t.l2*.18f,light,light,light,t.intensity2},c{t.pos1l,1,t.l1*.18f,light,light,light,t.intensity1},d{t.pos2l,1,t.l2*.18f,light,light,light,t.intensity2};
            triangle(a,b,c);triangle(c,b,d);++trackCount;
            if(!batches.empty()&&batches.back().texture==texture->second)batches.back().count+=6;else batches.push_back({texture->second,start,6});
        }
        if(vertices.empty()||!init())return;
        glUseProgram(program);glUniformMatrix4fv(viewLoc,1,GL_FALSE,view);glUniformMatrix4fv(projectionLoc,1,GL_FALSE,projection);glUniform1i(imageLoc,0);
        glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glActiveTexture(GL_TEXTURE0);
        for(const auto& b:batches){glBindTexture(GL_TEXTURE_2D,b.texture<0?white:textures[b.texture]);if(b.texture>=0){glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);}glDrawArrays(GL_TRIANGLES,b.first,b.count);++drawCalls;}
        glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    }
};
