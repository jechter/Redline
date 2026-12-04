#pragma once
#include "weather_runtime.h"
#include "environment.h"
#include "gameinitexit.h"
#include "collision.h"
// GPU backend of source/lights.cpp and stencil.cpp: authored light flags, 16
// sections, 6.5*size volumes, six original quality layers, destination modulation.
class WeatherLightsRenderer {
    struct Vertex{tVector3 p;float u,v,r,g,b,a;};
    GLuint program=0,vao=0,vbo=0;std::vector<Vertex> vertices;
    void triangle(tVector3 a,tVector3 b,tVector3 c){for(auto p:{a,b,c})vertices.push_back({p,0,0,1,1,1,1});}
    void quad(tVector3 a,tVector3 b,tVector3 c,tVector3 d,tVector3 rgb,float alpha){
        Vertex q[]={{a,1,1,rgb.x,rgb.y,rgb.z,alpha},{b,1,0,rgb.x,rgb.y,rgb.z,alpha},{c,0,1,rgb.x,rgb.y,rgb.z,alpha},{d,0,0,rgb.x,rgb.y,rgb.z,alpha}};
        for(int i:{0,1,2,2,1,3})vertices.push_back(q[i]);
    }
    void begin(const float* view,const float* projection,bool screen=false){
        if(!program){
            auto v=shader(GL_VERTEX_SHADER,"#version 300 es\nprecision highp float;layout(location=0)in vec3 p;layout(location=1)in vec2 uv;layout(location=2)in vec4 color;uniform mat4 view,projection;uniform bool screen;out vec2 t;out vec4 c;void main(){gl_Position=screen?vec4(p,1):projection*view*vec4(p,1);t=uv;c=color;}");
            auto f=shader(GL_FRAGMENT_SHADER,"#version 300 es\nprecision highp float;in vec2 t;in vec4 c;uniform sampler2D image;uniform bool textured;out vec4 color;void main(){color=c;if(textured)color*=texture(image,t);}");
            program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Weather/light shader failed");
            glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
            for(int i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,i==0?3:i==1?2:4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(i==0?0:i==1?12:20));}
        }
        glUseProgram(program);glUniformMatrix4fv(glGetUniformLocation(program,"view"),1,GL_FALSE,view);glUniformMatrix4fv(glGetUniformLocation(program,"projection"),1,GL_FALSE,projection);glUniform1i(glGetUniformLocation(program,"screen"),screen);glUniform1i(glGetUniformLocation(program,"image"),0);glUniform1i(glGetUniformLocation(program,"textured"),0);glActiveTexture(GL_TEXTURE0);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    }
    void submit(){glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);glDrawArrays(GL_TRIANGLES,0,vertices.size());vertices.clear();}
    struct Light{tGameEntity* e;const tLightDefinition* def;float echo;};
    std::vector<Light> lights;
    void collect(){lights.clear();
        auto add=[&](tGameEntity* e,int count,tLightDefinition* defs,int flags,float echo){if(!defs)return;for(int i=0;i<std::clamp(count,0,256);i++)if((flags&defs[i].onFlags)&&!(flags&defs[i].offFlags))lights.push_back({e,defs+i,echo});};
        for(int i=0;i<PortablePlayerCount();i++){auto* e=PortableRaceCar(i);auto* p=static_cast<tCarPhysics*>(e->physics);add(e,p->car.numLights,p->car.lights,p->lightFlags,p->echo);}
        if(gMapInfo)for(int i=0;i<gMapInfo->numObjs;i++){auto* e=PortableMapEntity(i);if(!e||e->physicsType!=kPhysicsTypeSolid)continue;auto* p=static_cast<tSolidEntityPhysics*>(gFileTable[e->physicsData].parsedData);if(!p)continue;
            int frame=gFrameCount+10*((e->id*31)%17);bool all=gEnvironment->spotLightEnable||(gMapEnv&&gMapEnv->lightEnable);
            int flags=1|((int(frame/(2*kFPS))%2)?2:0)|((int(frame/kFPS)%2)?4:0)|((int(frame/(.5*kFPS))%2)?8:0)|((int(frame/(.3*kFPS))%4)?0:16)|(all?32:0);
            add(e,p->numLights,p->lights,flags,0);
        }
    }
    void restore(){glColorMask(1,1,1,1);glStencilMask(0xff);glDisable(GL_STENCIL_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glDisable(GL_BLEND);glFrontFace(GL_CCW);glDisable(GL_CULL_FACE);}
public:
    unsigned cones=0,dots=0,reflections=0,screenDrops=0;
    bool enabled=true;
    void volumes(const float* view,const float* projection,tVector3 eye){
        cones=0;collect();if(!enabled||!gEnvironment||!gEnvironment->spotLightEnable)return;
        for(int layer=1;layer<=6;layer++){
            begin(view,projection);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_STENCIL_TEST);glStencilMask(0xff);glClearStencil(128);glClear(GL_STENCIL_BUFFER_BIT);glStencilFunc(GL_ALWAYS,128,0xff);glColorMask(0,0,0,0);
            glStencilOpSeparate(GL_FRONT,GL_KEEP,GL_DECR,GL_KEEP);glStencilOpSeparate(GL_BACK,GL_KEEP,GL_INCR,GL_KEEP);
            float zoom=.75f+.25f*layer/6;
            for(auto& light:lights){const auto& d=*light.def;auto* e=light.e;
                // The original cone pass only includes the viewed car; dot lights include all cars.
                if(d.type!=kLightTypeSpot||(e->renderType==kRenderTypeCar&&e!=gViewedEntity)||d.size<=0||!std::isfinite(d.size)||sqr(e->pos-eye)>200*200)continue;
                tVector3 z=d.dir;if(sqr(z)<1e-8f)continue;auto x=z%Vector(0,1,0);if(sqr(x)<1e-8f)continue;x=!x;auto y=z%x;
                tVector3 pos=d.pos*e->dir+e->pos;auto world=[&](tVector3 p){return (x*p.x+y*p.y+z*p.z)*e->dir+pos;};
                float scale=d.size*zoom;auto a=world(Vector(0,0,(1-zoom)*10)),tip=world(Vector(0,0,6.5f*scale));
                for(int i=0;i<16;i++){float t=2*float(PI)*i/16,u=2*float(PI)*(i+1)/16;auto b=world(Vector(std::cos(t)*zoom,std::sin(t)*zoom,4)*scale*zoom),c=world(Vector(std::cos(u)*zoom,std::sin(u)*zoom,4)*scale*zoom);triangle(a,b,c);triangle(c,b,tip);}
                if(layer==1)++cones;
            }
            submit();glColorMask(1,1,1,1);begin(view,projection,true);glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_DST_COLOR,GL_ONE);glStencilFunc(GL_NOTEQUAL,128,0xff);glStencilOp(GL_KEEP,GL_REPLACE,GL_REPLACE);
            auto rgb=gEnvironment->spotLightColor*(1.f/6);quad(Vector(1,1,0),Vector(1,-1,0),Vector(-1,1,0),Vector(-1,-1,0),rgb,1);submit();
        }
        restore();
    }
    void sprites(const float* view,const float* projection,tVector3 eye,const std::map<int,int>& bindings,const std::vector<GLuint>& textures){
        dots=reflections=0;if(!enabled||!gEnvironment)return;begin(view,projection);glUniform1i(glGetUniformLocation(program,"textured"),1);glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
        auto right=Vector(view[0],view[4],view[8]),up=Vector(view[1],view[5],view[9]),forward=-Vector(view[2],view[6],view[10]);
        auto billboard=[&](const char* name,tVector3 center,float size,tVector3 rgb,float alpha,float lower=1){int ref=FileGetReference(const_cast<char*>(name));auto it=bindings.find(ref);if(it==bindings.end())return false;glBindTexture(GL_TEXTURE_2D,textures.at(it->second));quad(center+right*size+up*size,center+right*size-up*(size*lower),center-right*size+up*size,center-right*size-up*(size*lower),rgb,alpha);submit();return true;};
        for(auto& l:lights){const auto& d=*l.def;if(d.type==kLightTypeSpot||d.size<=0)continue;auto pos=d.pos*l.e->dir+l.e->pos;float visibility=-(d.dir*l.e->dir*forward);
            if(d.type==kLightTypeDirectionlessDot||d.type==kLightTypeDirectionlessDotReflective)visibility=1;
            else if(d.type==kLightTypeSpecularDot){auto v=pos-eye;if(sqr(v)<1e-8f)continue;visibility=sign(visibility)*std::pow(visibility*(!v*forward),100);}
            if(visibility<=0)continue;visibility=std::min(visibility,1.f);auto delta=pos-eye;float dist=~delta;if(dist<=.6f)continue;
            if(billboard("Particle.pct",pos-delta*(.6f/dist),d.size*(dist-.6f)/dist,d.rgb,visibility))++dots;
            if(d.type==kLightTypeDotRefelective||d.type==kLightTypeDirectionlessDotReflective){int index=l.e->lastRoadIndex,surface=-1;pos.y-=GetGroundOffset(pos,&index,nullptr,&surface);if(surface<0||surface>=gSurfaceTypes->numTypes||!gSurfaceTypes->types[surface].reflectionEnable)continue;delta=pos-eye;dist=~delta;float size=d.size;if(dist>30){pos=pos-delta*(15/dist);size*=(dist-15)/dist;}else glDisable(GL_DEPTH_TEST);
                if(billboard("lightreflection.pct",pos,size,d.rgb,visibility*(1-l.echo*.6f),5))++reflections;glEnable(GL_DEPTH_TEST);
            }
        }
        restore();
    }
    void overlays(const float* view,const float* projection,const std::map<int,int>& bindings,const std::vector<GLuint>& textures){
        screenDrops=0;begin(view,projection);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glUniform1i(glGetUniformLocation(program,"textured"),1);
        for(auto& p:PortableScreenParticles()){auto it=bindings.find(p.texture);if(it==bindings.end())continue;glBindTexture(GL_TEXTURE_2D,textures.at(it->second));quad(Vector(p.x2,p.y2,-1),Vector(p.x2,p.y1,-1),Vector(p.x1,p.y2,-1),Vector(p.x1,p.y1,-1),Vector(1,1,1),p.alpha);submit();++screenDrops;}
        restore();
    }
    void lightning(const float* view,const float* projection){if(!PortableLightning())return;begin(view,projection);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_DST_ALPHA,GL_ONE);
        // Original sky flash plane is in camera space at z=-1, before the world.
        tVector3 p[]={Vector(-1,1,-1),Vector(-1,-1,-1),Vector(1,1,-1),Vector(1,-1,-1)};for(int i:{0,1,2,2,1,3}){auto c=PortableLightningCorner(i);vertices.push_back({p[i],0,0,c.x,c.y,c.z,1});}submit();restore();
    }
};
