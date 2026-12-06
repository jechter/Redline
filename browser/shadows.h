#pragma once
#include "shadow_runtime.h"
// Original stencil shadow volumes, not a projected/blurred contact decal.
class ShadowRenderer {
 GLuint program=0,vao=0,vbo=0;redline::ShadowGeometry geometry;
 void begin(const float* view,const float* projection,bool screen){
  if(!program){
   auto v=shader(GL_VERTEX_SHADER,"#version 300 es\nprecision highp float;layout(location=0)in vec3 p;uniform mat4 view,projection;uniform bool screen;void main(){gl_Position=screen?vec4(p,1):projection*view*vec4(p,1);}");
   auto f=shader(GL_FRAGMENT_SHADER,"#version 300 es\nprecision highp float;uniform vec4 tint;out vec4 color;void main(){color=tint;}");
   program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Shadow shader failed");
   glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(tVector3),nullptr);
  }
  glUseProgram(program);glUniformMatrix4fv(glGetUniformLocation(program,"view"),1,GL_FALSE,view);glUniformMatrix4fv(glGetUniformLocation(program,"projection"),1,GL_FALSE,projection);glUniform1i(glGetUniformLocation(program,"screen"),screen);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
 }
public:
 unsigned cars=0,solids=0,wheels=0,triangles=0,layers=0;
 void render(const float* view,const float* projection,tVector3 eye,bool enabled,int hiddenCar){
  cars=solids=wheels=triangles=layers=0;if(!enabled||!gEnvironment||!gEnvironment->shadowEnable)return;
  struct Restore{~Restore(){glColorMask(1,1,1,1);glStencilMask(0xff);glDisable(GL_STENCIL_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glDisable(GL_BLEND);glFrontFace(GL_CCW);glDisable(GL_CULL_FACE);}} restore;
  // Original full-quality policy: four softened near (<30 m) passes, one far.
  for(int pass=1;pass<=5;pass++){
   bool near=pass<=4;float zoom=near?.9f+.1f*pass/4:1;
   redline::BuildShadowScene(geometry,eye,Vector(view[2],view[6],view[10]),zoom,near,hiddenCar);
   if(geometry.vertices.empty())continue;
   if(pass==1||pass==5){cars+=geometry.cars;solids+=geometry.solids;wheels+=geometry.wheels;}triangles+=geometry.vertices.size()/3;++layers;
   begin(view,projection,false);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_STENCIL_TEST);glStencilMask(0xff);glClearStencil(1);glClear(GL_STENCIL_BUFFER_BIT);glStencilFunc(GL_ALWAYS,0,0xff);glColorMask(0,0,0,0);
   glBufferData(GL_ARRAY_BUFFER,geometry.vertices.size()*sizeof(tVector3),geometry.vertices.data(),GL_STREAM_DRAW);
   for(const auto& b:geometry.batches){glFrontFace(b.reverse?GL_CW:GL_CCW);
    if(b.zFail){glStencilOpSeparate(GL_FRONT,GL_KEEP,GL_DECR,GL_KEEP);glStencilOpSeparate(GL_BACK,GL_KEEP,GL_INCR,GL_KEEP);}
    else{glStencilOpSeparate(GL_FRONT,GL_KEEP,GL_KEEP,GL_INCR);glStencilOpSeparate(GL_BACK,GL_KEEP,GL_KEEP,GL_DECR);}
    glDrawArrays(GL_TRIANGLES,b.first,b.count);
   }
   begin(view,projection,true);glColorMask(1,1,1,1);glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glStencilFunc(GL_NOTEQUAL,1,0xff);glStencilOp(GL_KEEP,GL_REPLACE,GL_REPLACE);glFrontFace(GL_CCW);
   const auto c=gEnvironment->shadowColor;glUniform4f(glGetUniformLocation(program,"tint"),c.x,c.y,c.z,gEnvironment->shadowIntensity/(near?4:1));
   const tVector3 cover[]={Vector(-1,1,0),Vector(-1,-1,0),Vector(1,1,0),Vector(1,1,0),Vector(-1,-1,0),Vector(1,-1,0)};
   glBufferData(GL_ARRAY_BUFFER,sizeof(cover),cover,GL_STREAM_DRAW);glDrawArrays(GL_TRIANGLES,0,6);
  }
  glColorMask(1,1,1,1);glStencilMask(0xff);glDisable(GL_STENCIL_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glDisable(GL_BLEND);glFrontFace(GL_CCW);glDisable(GL_CULL_FACE);
 }
};
