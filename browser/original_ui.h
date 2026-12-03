#pragma once
#include "ui_draw.h"
#include <functional>
// GPU playback only; layout, text, gauge selection and message logic run in source/.
class OriginalUIRenderer {
    GLuint program=0,vao=0,vbo=0;GLint sampler=-1;
public:
    std::map<int,int> bindings;
    unsigned missing=0,triangles=0;
    void render(const std::vector<GLuint>& textures,GLuint white,const std::function<void()>& carPreview={}){
        static_assert(sizeof(redline::ui::Vertex)==40,"Original UI vertex stride");
        const auto& frame=redline::ui::DrawFrame();missing=0;triangles=unsigned(frame.vertices.size()/3);if(frame.vertices.empty())return;
        if(!program){
            const char* vs="#version 300 es\nprecision highp float;layout(location=0)in vec4 position;layout(location=1)in vec2 uv;layout(location=2)in vec4 color;out vec2 t;out vec4 c;void main(){gl_Position=position;t=uv;c=color;}";
            const char* fs="#version 300 es\nprecision highp float;in vec2 t;in vec4 c;uniform sampler2D image;out vec4 color;void main(){color=texture(image,t)*c;}";
            auto v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)throw std::runtime_error("Original UI shader failed");
            program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Original UI shader link failed");
            sampler=glGetUniformLocation(program,"image");glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
            for(int i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,i==1?2:4,GL_FLOAT,GL_FALSE,sizeof(redline::ui::Vertex),reinterpret_cast<void*>(i==0?0:i==1?16:24));}
        }
        glUseProgram(program);glUniform1i(sampler,0);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,frame.vertices.size()*sizeof(redline::ui::Vertex),frame.vertices.data(),GL_STREAM_DRAW);
        glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);glEnable(GL_BLEND);glActiveTexture(GL_TEXTURE0);
        for(const auto& b:frame.batches){
            if(b.texture==-2){if(carPreview)carPreview();glUseProgram(program);glBindVertexArray(vao);glActiveTexture(GL_TEXTURE0);glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);continue;}
            if(b.blended)glEnable(GL_BLEND);else glDisable(GL_BLEND);
            auto texture=bindings.find(b.texture);if(b.texture>=0&&texture==bindings.end()){++missing;continue;}
            if(b.depth)glEnable(GL_DEPTH_TEST);else glDisable(GL_DEPTH_TEST);
            glBlendFunc(b.src,b.dst);glBlendColor(b.blendColor[0],b.blendColor[1],b.blendColor[2],b.blendColor[3]);
            glBindTexture(GL_TEXTURE_2D,b.texture<0?white:textures[texture->second]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,b.wrapS==0x2900?GL_CLAMP_TO_EDGE:b.wrapS);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,b.wrapT==0x2900?GL_CLAMP_TO_EDGE:b.wrapT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,b.minFilter);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,b.magFilter);
            glDrawArrays(GL_TRIANGLES,b.first,b.count);
        }
        glDepthMask(GL_TRUE);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
    }
};
