#pragma once
#include "environment.h"
#include "gameinitexit.h"
// Original SkyRender() cube positions/UVs from source/sky.cpp; GPU backend only.
// Weather effects, stencil headlights and reflection passes remain separate work.
class SkyRenderer {
    GLuint program=0,vao=0,vbo=0;GLint viewLoc=-1,projectionLoc=-1;
public:
    std::map<int,int> bindings;
    int ref(int face)const{
        if(!gEnvironment)return -1;
        int base[]={gEnvironment->sky0,gEnvironment->sky90,gEnvironment->sky180,gEnvironment->sky270,gEnvironment->skytop,gEnvironment->skybot};
        if(gMapEnv){int override[]={gMapEnv->sky0,gMapEnv->sky90,gMapEnv->sky180,gMapEnv->sky270,gMapEnv->skytop,gMapEnv->skybot};if(override[face]>0)return override[face];}
        return base[face];
    }
    void render(const float* view,float aspect,const std::vector<GLuint>& textures){
        if(!gEnvironment)return;for(int f=0;f<6;f++)if(!bindings.count(ref(f)))return;
        if(!program){
            auto v=shader(GL_VERTEX_SHADER,"#version 300 es\nprecision highp float;layout(location=0)in vec3 p;layout(location=1)in vec2 uv;uniform mat4 view,projection;out vec2 t;void main(){gl_Position=projection*view*vec4(p,1);t=uv;}");
            auto f=shader(GL_FRAGMENT_SHADER,"#version 300 es\nprecision highp float;in vec2 t;uniform sampler2D image;out vec4 color;void main(){color=vec4(texture(image,t).rgb,1);}");
            program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Sky shader failed");
            viewLoc=glGetUniformLocation(program,"view");projectionLoc=glGetUniformLocation(program,"projection");
            // Face order: front, right, back, left, top, bottom. Exact authored UV order.
            const float quads[6][12]={
                {-1,1,1, 1,1,1, 1,-1,1, -1,-1,1},
                {1,1,1, 1,1,-1, 1,-1,-1, 1,-1,1},
                {1,1,-1, -1,1,-1, -1,-1,-1, 1,-1,-1},
                {-1,1,-1, -1,1,1, -1,-1,1, -1,-1,-1},
                {-1,1,-1, 1,1,-1, 1,1,1, -1,1,1},
                {-1,-1,1, 1,-1,1, 1,-1,-1, -1,-1,-1}};
            const float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};std::vector<float> data;
            for(const auto& q:quads)for(int i:{0,1,2,0,2,3}){for(int j=0;j<3;j++)data.push_back(q[i*3+j]*7000);data.push_back(uv[i][0]);data.push_back(uv[i][1]);}
            glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,data.size()*4,data.data(),GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,20,nullptr);glEnableVertexAttribArray(1);glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,20,(void*)12);
        }
        float p[16]={};float f=1/std::tan(.7f/2);p[0]=f/aspect;p[5]=f;p[10]=-(15000.f+.1f)/(15000.f-.1f);p[11]=-1;p[14]=-2*15000.f*.1f/(15000.f-.1f);
        glUseProgram(program);glUniformMatrix4fv(viewLoc,1,GL_FALSE,view);glUniformMatrix4fv(projectionLoc,1,GL_FALSE,p);glUniform1i(glGetUniformLocation(program,"image"),0);
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glActiveTexture(GL_TEXTURE0);glBindVertexArray(vao);
        for(int face=0;face<6;face++){glBindTexture(GL_TEXTURE_2D,textures.at(bindings.at(ref(face))));glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glDrawArrays(GL_TRIANGLES,face*6,6);}
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    }
};
