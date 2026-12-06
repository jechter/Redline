#include "shadow_runtime.h"
#include "particle_geometry.h"
#include "runtime_assets.h"
#include "vehicle_runtime.h"
#include "gameframe.h"
#include "effects_runtime.h"
#include "particles.h"
#include "random.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <iterator>
#include <cstdio>
#include "shadow_oracle.h"
void MakeSparks(tVector3,float);
int main(int argc,char** argv){
 // DrawParticleList's crossed quads: two planes, original UVs, no eye-facing
 // shortcut; world speed sets length even when camera-relative speed differs.
 EffectParticle p{Vector(1,2,3),Vector(3,0,4),.05f,.4f,1,1,1,1,0,true,1,false};
 std::vector<redline::ParticleVertex> q;redline::ParticleGeometry(p,Vector(1,0,0),Vector(0,1,0),Vector(0,0,0),q);assert(q.size()==12);assert(std::abs(~(q[0].pos-q[1].pos)-.4f)<1e-6f);assert(std::abs(~(q[0].pos-q[2].pos)-.05f)<1e-6f);assert(q[0].u==1&&q[0].v==0&&q[1].v==1);
 p.multi=3;q.clear();redline::ParticleGeometry(p,Vector(1,0,0),Vector(0,1,0),Vector(0,0,4),q);assert(q.size()==36);assert(std::abs(~(q[0].pos-q[1].pos)-.4f)<1e-6f);
 if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
 // Same cosmetic seed makes a direct original-rate emission an exact oracle.
 PortableParticlesReset(123);MakeSparks(Vector(0,0,0),750);auto sparks=PortableParticles();assert(sparks.size()==10);
 PortableParticlesReset(123);tParticlesDef def;ParticlesInitDef(&def);def.sprite=FileGetReference("spark.pct");def.maxSpread=.1;def.maxVelo=6;def.gravity=15;def.maxLife=.4;def.xSize=.05;def.ySize=.4;def.veloRotation=true;ParticlesCreate(750*kFrameTime,Vector(0,0,0),Vector(0,0,0),&def);auto oracle=PortableParticles();assert(oracle.size()==sparks.size());for(size_t i=0;i<oracle.size();i++){assert(oracle[i].pos.x==sparks[i].pos.x&&oracle[i].velo.y==sparks[i].velo.y&&oracle[i].a==sparks[i].a);}
 PortableStartVehicle("mini.car");auto* e=PortableVehicle();auto original=*e;RandomSeed(7);float expected=RandomFl(0,1);RandomSeed(7);
 redline::ShadowGeometry g;auto eye=e->pos+Vector(4,3,7);redline::BuildShadowScene(g,eye,Vector(0,0,1),1,true);assert(g.cars==1&&g.wheels>0&&!g.vertices.empty());for(auto v:g.vertices)assert(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z));assert(RandomFl(0,1)==expected);assert(e->lastRoadIndex==original.lastRoadIndex&&e->pos.x==original.pos.x&&e->pos.y==original.pos.y&&e->pos.z==original.pos.z);
 // Compare world-space triangles directly with the actual original source,
 // including closed-model caps/silhouettes and authored flat shadow meshes.
 for(int ref=0;ref<gFileTableSize;ref++)if(!std::strcmp(FileGetExtension(ref),".car")){
  auto* car=static_cast<tCarDefinition*>(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition)));tMatrix3 dir;MatrixIdentity(dir);MatrixRotY(dir,.37f);
  for(int model:{car->model,car->shadowModel})if(model>0)for(auto camera:{Vector(0,0,0),Vector(500,500,500)})for(float zoom:{.925f,1.f})oracle::compare(model,dir,Vector(0,0,0),camera,Vector(.4f,1,.6f),8,zoom);
 }
 // Original wheel strip, both light-side signs and a rotated/suspended pose.
 for(float x:{-.7f,.7f}){tMatrix3 dir;MatrixIdentity(dir);MatrixRotY(dir,.4f);MatrixCopy(dir,oracle::gTransformDir);auto oldEnv=gEnvironment->lightDir;gEnvironment->lightDir=Vector(x,1,.4f);auto* oldMapEnv=gMapEnv;gMapEnv=nullptr;oracle::vertices.clear();oracle::CarRenderWheelShadowPass(.3f,.6f,8,false);redline::ShadowGeometry wheel;redline::AppendWheelShadow(wheel,.3f,.6f,8,Vector(1,2,3),dir,gEnvironment->lightDir);assert(wheel.vertices.size()==oracle::vertices.size());for(size_t i=0;i<wheel.vertices.size();i++)assert(~(wheel.vertices[i]-(oracle::vertices[i]*dir+Vector(1,2,3)))<.0001f);gMapEnv=oldMapEnv;gEnvironment->lightDir=oldEnv;}
 auto count=g.vertices.size();redline::BuildShadowScene(g,eye,Vector(0,0,1),1,true,0);assert(g.cars==0&&g.vertices.size()<count);PortableStopVehicle();
 for(int ref=0;ref<gFileTableSize;ref++)if(!std::strcmp(FileGetExtension(ref),".mapinfo")){PortableStartVehicle("mini.car",FileGetName(ref));redline::PrepareShadowWorld();PortableStopVehicle();}
 PortableUnmountAssets();
 std::puts("PASS: original collision spark rate/metadata, crossed-quad dimensions/UV/multi/camera velocity, authored stencil models/wheels and presentation state/RNG isolation");
}
