#pragma once
#include "effects_runtime.h"
#include <algorithm>
#include <cmath>
namespace redline {
struct ParticleVertex {tVector3 pos;float u,v;};
// DrawParticleList: ordinary camera-facing sprites; ALL veloRotation particles
// (including sparks) use crossed quads, camera-relative orientation and multi.
inline void ParticleGeometry(const EffectParticle& p,tVector3 right,tVector3 up,tVector3 cameraVelocity,std::vector<ParticleVertex>& out){
 auto quad=[&](tVector3 center,tVector3 x,tVector3 z){ParticleVertex q[]={{center+x+z,1,0},{center+x-z,1,1},{center-x+z,0,0},{center-x-z,0,1}};for(int i:{0,1,2,2,1,3})out.push_back(q[i]);};
 if(p.streak){float speed=~p.velo;auto relative=p.velo-cameraVelocity;if(speed<=1e-6f||sqr(relative)<1e-12f)return;
  tMatrix3 dir;*MatrixGetZVector(dir)=relative*(1.f/speed);*MatrixGetYVector(dir)=Vector(0,1,0);if(sqr(Vector(0,1,0)%relative)<1e-12f)return;MatrixReAdjust(dir);
  auto x=*MatrixGetXVector(dir),y=*MatrixGetYVector(dir),z=*MatrixGetZVector(dir),center=p.pos;
  for(int n=0;n<std::clamp(p.multi,1,16);n++){center=center+x*(std::sin(float(n))*n)+z*(std::cos(float(n))*n);for(auto axis:{x,y})quad(center,axis*(p.width*.5f),z*(p.height*.1f*speed));}
 }else{
  // Original billboard UVs have v=1 at the top, v=0 at the bottom.
  ParticleVertex q[]={{p.pos+right*(p.width*.5f)+up*(p.height*.5f),1,1},{p.pos+right*(p.width*.5f)-up*(p.height*.5f),1,0},{p.pos-right*(p.width*.5f)+up*(p.height*.5f),0,1},{p.pos-right*(p.width*.5f)-up*(p.height*.5f),0,0}};for(int i:{0,1,2,2,1,3})out.push_back(q[i]);
 }
}
}
