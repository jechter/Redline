#pragma once
#include "environment.h"
#include "gameinitexit.h"
#include "collision.h"
#include <array>

// A deliberately approximate browser contact-shadow backend, not stencil volumes.
// Every road query uses a LOCAL cache index; presentation never changes an actor.
class GroundEffectsRenderer {
    GLuint program=0,vao=0,vbo=0;
    GLint viewLoc=-1,projectionLoc=-1,imageLoc=-1;
    struct Vertex{tVector3 pos;float u,v,r,g,b,a,shadow;};
    struct Batch{int texture,first,count;};
    std::vector<Vertex> vertices;
    std::vector<Batch> batches;
    void triangle(const Vertex& a,const Vertex& b,const Vertex& c){vertices.push_back(a);vertices.push_back(b);vertices.push_back(c);}
    bool init(){
        if(program)return true;
        const char* vs="#version 300 es\nprecision highp float;layout(location=0)in vec3 p;layout(location=1)in vec2 uv;layout(location=2)in vec4 color;layout(location=3)in float shadow;uniform mat4 view,projection;out vec2 t;out vec4 c;out float s;out float depth;void main(){vec4 point=view*vec4(p,1);gl_Position=projection*point;t=uv;c=color;s=shadow;depth=-point.z;}";
        const char* fs="#version 300 es\nprecision highp float;in vec2 t;in vec4 c;in float s;in float depth;uniform sampler2D image;out vec4 color;void main(){if(s>.5){float coverage=1.-smoothstep(.55,1.,length((t*2.-1.)*vec2(1.,.85)));color=vec4(c.rgb,c.a*coverage);}else{color=texture(image,t)*c;color.a*=1.-smoothstep(50.,150.,depth);}if(color.a<.002)discard;}";
        auto v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return false;
        program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);
        GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok){glDeleteProgram(program);program=0;return false;}
        viewLoc=glGetUniformLocation(program,"view");projectionLoc=glGetUniformLocation(program,"projection");imageLoc=glGetUniformLocation(program,"image");
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        const int size[]={3,2,4,1},offset[]={0,12,20,36};
        for(int i=0;i<4;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,size[i],GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offset[i]));}
        return true;
    }
public:
    unsigned shadowCount=0,trackCount=0,drawCalls=0;
    void render(const float* view,const float* projection,bool shadows,const std::map<int,int>& bindings,const std::vector<GLuint>& textures,GLuint white){
        vertices.clear();batches.clear();shadowCount=trackCount=drawCalls=0;
        if(!gEnvironment||!gMapInfo)return;
        if(shadows&&gEnvironment->shadowEnable)for(int actor=0;actor<PortablePlayerCount();actor++){
            auto* e=PortableRaceCar(actor);const auto& p=*static_cast<tCarPhysics*>(e->physics);
            int index=e->lastRoadIndex;tVector3 normal{};float height=GetGroundOffset(e->pos,&index,&normal,nullptr);
            if(!std::isfinite(height)||height<-.5f||normal.y<.35f)continue;
            tVector3 forward=*MatrixGetZVector(e->dir);forward.y=0;if(sqr(forward)<1e-6f)continue;forward=!forward;
            tVector3 right=Vector(forward.z,0,-forward.x);
            float halfWidth=.5f,front=.5f,rear=-.5f;
            for(int i=0;i<p.car.numWheels;i++){const auto& w=p.car.wheels[i];halfWidth=std::max(halfWidth,std::abs(w.pos.x)+w.width*.5f+.4f);front=std::max(front,w.pos.z+.95f);rear=std::min(rear,w.pos.z-.95f);}
            halfWidth=std::min(halfWidth,2.f);front=std::min(front,4.f);rear=std::max(rear,-4.f);
            tVector3 light=gMapEnv&&!VectorZero(gMapEnv->lightDir)?gMapEnv->lightDir:gEnvironment->lightDir;
            tVector3 center=e->pos;if(light.y>.1f)center=center-Vector(light.x,0,light.z)*(std::clamp(height,0.f,3.f)/light.y);
            float opacity=std::clamp(gEnvironment->shadowIntensity,0.f,.7f)/(1+std::max(0.f,height-.5f)*std::max(0.f,height-.5f));
            // Subdivide the receiver to conform to road slopes instead of a floating plane.
            constexpr int nx=6,nz=10;std::array<Vertex,(nx+1)*(nz+1)> grid{};std::array<bool,(nx+1)*(nz+1)> valid{};
            for(int z=0;z<=nz;z++)for(int x=0;x<=nx;x++){
                float u=float(x)/nx,v=float(z)/nz;tVector3 point=center+right*((u*2-1)*halfWidth)+forward*(rear+v*(front-rear));
                int local=index;tVector3 n{};float offset=GetGroundOffset(point,&local,&n,nullptr);
                if(!std::isfinite(offset)||n.y<.35f||std::abs(offset-height)>1.5f)continue;
                point.y-=offset;point.y+=.012f;int i=z*(nx+1)+x;
                grid[i]={point,u,v,gEnvironment->shadowColor.x,gEnvironment->shadowColor.y,gEnvironment->shadowColor.z,opacity,1};valid[i]=true;
            }
            int start=int(vertices.size());
            for(int z=0;z<nz;z++)for(int x=0;x<nx;x++){int a=z*(nx+1)+x,b=a+1,c=a+nx+1,d=c+1;if(valid[a]&&valid[b]&&valid[c]&&valid[d]){triangle(grid[a],grid[b],grid[c]);triangle(grid[c],grid[b],grid[d]);}}
            if(int(vertices.size())>start){batches.push_back({-1,start,int(vertices.size())-start});++shadowCount;}
        }
        float light=std::clamp((gEnvironment->ambient.x+gEnvironment->ambient.y+gEnvironment->ambient.z)*.33f,0.f,1.f);
        for(const auto& t:PortableTracks()){
            auto texture=bindings.find(t.texture);if(texture==bindings.end())continue;
            int start=int(vertices.size());
            Vertex a{t.pos1r,0,t.l1*.18f,light,light,light,t.intensity1,0},b{t.pos2r,0,t.l2*.18f,light,light,light,t.intensity2,0},c{t.pos1l,1,t.l1*.18f,light,light,light,t.intensity1,0},d{t.pos2l,1,t.l2*.18f,light,light,light,t.intensity2,0};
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
