#include "shadow_runtime.h"
#include "vehicle_runtime.h"
#include "fileio.h"
#include "environment.h"
#include "collision.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
namespace redline {
namespace {
struct Face {std::array<int,3> vertex,neighbor;unsigned material;};
struct Model {std::vector<tVector3> vertices;std::vector<Face> faces;std::vector<unsigned> materials;unsigned flags;float radius;};
std::map<int,Model> models;size_t modelBytes=0;
void check(bool b){if(!b)throw std::runtime_error("Invalid shadow model");}
const Model& load(int ref){
 auto found=models.find(ref);if(found!=models.end())return found->second;
 check(ref>=0&&ref<gFileTableSize);const auto size=FileGetSize(ref);check(size>=28);const auto* b=static_cast<const uint8_t*>(FileGetDataPtr(ref));
 struct Release{int ref;~Release(){FileReleaseData(ref);}} release{ref};
 auto u=[&](size_t p){check(p+4<=size_t(size));return uint32_t(b[p])<<24|uint32_t(b[p+1])<<16|uint32_t(b[p+2])<<8|b[p+3];};
 auto f=[&](size_t p){auto n=u(p);float v;std::memcpy(&v,&n,4);check(std::isfinite(v));return v;};
 size_t nv=u(0),nn=u(4),nt=u(8),nf=u(12),nm=u(16);Model m;m.flags=u(20);m.radius=f(24);
 size_t stride=m.flags&2?64:52,faces=28+nv*12+nn*12+nt*8,materials=faces+nf*stride;
 check(nv<=1000000&&nn<=1000000&&nt<=1000000&&nf<=100000&&nm<=4096&&materials+nm*80<=size_t(size)&&m.radius>=0);
 // DrawModelShadow explicitly excludes multitexture models.
 if(!(m.flags&2)){
  m.vertices.reserve(nv);for(size_t i=0;i<nv;i++)m.vertices.push_back(Vector(f(28+i*12),f(32+i*12),f(36+i*12)));
  for(size_t i=0;i<nm;i++)m.materials.push_back(u(materials+i*80+36));
  for(size_t i=0;i<nf;i++){Face face{};face.material=u(faces+i*stride)&0x7fffffff;check(face.material<=nm);
   for(int j=0;j<3;j++){size_t p=faces+i*stride+4+j*16;face.vertex[j]=int(u(p))-1;face.neighbor[j]=int(u(p+12));check(face.vertex[j]>=0&&size_t(face.vertex[j])<nv);check(face.neighbor[j]>=-1||bool(m.flags&1));check(face.neighbor[j]<int(nf));}
   m.faces.push_back(face);
  }
 }
 size_t bytes=m.vertices.capacity()*sizeof(tVector3)+m.faces.capacity()*sizeof(Face)+m.materials.capacity()*sizeof(unsigned);check(bytes<=64*1024*1024-modelBytes);auto entry=models.emplace(ref,std::move(m));modelBytes+=bytes;
 return entry.first->second;
}
void tri(ShadowGeometry& g,tVector3 a,tVector3 b,tVector3 c){if(g.vertices.size()+3>4000000)throw std::runtime_error("Shadow geometry budget exceeded");g.vertices.insert(g.vertices.end(),{a,b,c});}
void strip(ShadowGeometry& g,tVector3 a,tVector3 b,tVector3 c,tVector3 d){tri(g,a,b,c);tri(g,c,b,d);}
}
void ClearShadowModels(){models.clear();modelBytes=0;}
void PrepareShadowWorld(){
 auto prepare=[](int ref){load(ref);};
 for(int actor=0;actor<PortablePlayerCount();actor++){const auto& p=*static_cast<tCarPhysics*>(PortableRaceCar(actor)->physics);const auto& c=p.car;prepare(c.shadowModel?c.shadowModel:c.model);for(int i=0;i<c.numAddOns;i++)if(((p.addOns|c.initialAddOns)>>i&1)&&c.addOns[i].hasGraphic)prepare(c.addOns[i].model);}
 if(gMapInfo)for(int i=0;i<gMapInfo->numObjs;i++){auto* e=PortableMapEntity(i);if(e&&e->renderType==kRenderTypeModel&&e->physicsType==kPhysicsTypeSolid){auto* p=static_cast<tSolidEntityPhysics*>(FileGetParsedDataPtr(e->physicsData,kParserTypeSolidEntityDesc,sizeof(tSolidEntityPhysics)));if(p->shadowModel!=kFileErr)prepare(p->shadowModel);}}
}
void AppendModelShadow(ShadowGeometry& g,int ref,tVector3 pos,tMatrix3 dir,tVector3 eye,tVector3 light,float length,float zoom){
 if(length<=0||!std::isfinite(length))return;const auto& m=load(ref);if(m.flags&2)return;
 tMatrix3 transpose;MatrixTranspose(dir,transpose);light=light*transpose;auto shadow=light*length;if(sqr(shadow)<1e-12f)return;
 std::vector<char> side(m.faces.size());for(size_t i=0;i<m.faces.size();i++){auto& f=m.faces[i];auto a=m.vertices[f.vertex[0]],b=m.vertices[f.vertex[1]],c=m.vertices[f.vertex[2]];side[i]=((b-a)%(c-a))*light>0;}
 // Preserve the original ModelCastShadow choice, including its local light dir.
 auto normal=(pos-eye)%light;normal=sqr(normal)>1e-12f?!normal:Vector(0,0,0);auto normal2=normal%light;
 bool zFail=-normal2*(pos-eye)<m.radius+length;unsigned first=g.vertices.size();auto sw=.05f*!shadow;
 auto world=[&](tVector3 p){return p*dir+pos;};
 for(size_t i=0;i<m.faces.size();i++){
  const auto& f=m.faces[i];if(!f.material||(m.materials[f.material-1]&32))continue;
  bool flat=m.flags&1;auto vertex=[&](int j,bool far){auto p=m.vertices[f.vertex[j]]*(zoom*(flat?1.f:.99f));return world(p-(far?shadow:(flat?sw:Vector(0,0,0))));};
  for(int n=0;n<3;n++){
   bool edge=flat?(zFail?f.neighbor[n]<=-1:f.neighbor[n]==-1):(side[i]&&f.neighbor[n]!=-1&&side[f.neighbor[n]]!=side[i]);
   if(edge)strip(g,vertex(n,false),vertex((n+1)%3,false),vertex(n,true),vertex((n+1)%3,true));
  }
  if(zFail){if(flat){tri(g,vertex(2,false),vertex(1,false),vertex(0,false));tri(g,vertex(0,true),vertex(1,true),vertex(2,true));}
   else tri(g,vertex(2,!side[i]),vertex(1,!side[i]),vertex(0,!side[i]));}
 }
 if(g.vertices.size()>first)g.batches.push_back({first,unsigned(g.vertices.size()-first),zFail});
}
void AppendWheelShadow(ShadowGeometry& g,float width,float radius,float length,tVector3 pos,tMatrix3 dir,tVector3 light){
 tMatrix3 transpose;MatrixTranspose(dir,transpose);light=light*transpose;if(light.x==0)return;auto shadow=light*length,flat=light;flat.x=0;if(sqr(flat)<1e-12f)return;flat=!flat;auto normal=flat%Vector(1,0,0);flat=flat*radius;normal=normal*radius;
 float x=-sign(light.x)*width/2;std::vector<tVector3> stripVertices;
 auto pair=[&](float x,float a){auto p=Vector(x,std::cos(a)*normal.y+std::sin(a)*flat.y,std::cos(a)*normal.z+std::sin(a)*flat.z);stripVertices.push_back(p*dir+pos);stripVertices.push_back((p-shadow)*dir+pos);};
 for(int i=0;i<=6;i++)pair(x,float(i)/12*2*float(PI));for(int i=6;i<=12;i++)pair(-x,float(i)/12*2*float(PI));pair(x,0);
 unsigned first=g.vertices.size();for(size_t i=2;i<stripVertices.size();i++)if(i&1)tri(g,stripVertices[i-1],stripVertices[i-2],stripVertices[i]);else tri(g,stripVertices[i-2],stripVertices[i-1],stripVertices[i]);
 g.batches.push_back({first,unsigned(g.vertices.size()-first),false,light.x>=0});++g.wheels;
}
void BuildShadowScene(ShadowGeometry& g,tVector3 eye,tVector3 back,float zoom,bool nearPass,int hiddenCar){
 g.vertices.clear();g.batches.clear();g.cars=g.solids=g.wheels=0;if(!gEnvironment||!gMapInfo)return;
 auto light=gMapEnv&&!VectorZero(gMapEnv->lightDir)?gMapEnv->lightDir:gEnvironment->lightDir;
 if(gEnvironment->lightDir.y<=0||!std::isfinite(gEnvironment->lightDir.y))return;
 auto visible=[&](tGameEntity* e){return e&&((sqr(e->pos-eye)<30*30)==nearPass)&&(e->pos-eye)*back>-200;};
 auto length=[&](tGameEntity* e,float min){int local=e->lastRoadIndex;return (GetGroundOffset(e->pos,&local,nullptr,nullptr)+min)/gEnvironment->lightDir.y;};
 for(int actor=0;actor<PortablePlayerCount();actor++){
  auto* e=PortableRaceCar(actor);if(actor==hiddenCar||!visible(e))continue;const auto& p=*static_cast<tCarPhysics*>(e->physics);const auto& car=p.car;float len=length(e,3);if(len<=0)continue;
  AppendModelShadow(g,car.shadowModel?car.shadowModel:car.model,e->pos,e->dir,eye,light,len,zoom);
  for(int i=0;i<car.numAddOns;i++)if(((p.addOns|car.initialAddOns)>>i&1)&&car.addOns[i].hasGraphic)AppendModelShadow(g,car.addOns[i].model,e->pos,e->dir,eye,light,len,zoom);
  const int null=FileGetReference("null.mdl");
  for(int i=0;i<car.numWheels;i++)if(car.wheels[i].model!=null&&!car.wheels[i].noShadow){const auto& w=car.wheels[i];const auto& s=p.wheels[i];tMatrix3 wheel;MatrixIdentity(wheel);MatrixRotX(wheel,sign(w.pos.x)*s.rotation);MatrixRotY(wheel,float(PI)+s.angle);MatrixRotZ(wheel,-sign(w.pos.x)*w.tilt);MatrixMult(wheel,e->dir,wheel);auto pos=w.pos;pos.y-=s.suspension;
   AppendWheelShadow(g,w.width*zoom*zoom,w.radius*zoom*zoom,len,pos*e->dir+e->pos,wheel,light);}
  ++g.cars;
 }
 for(int i=0;i<gMapInfo->numObjs;i++){auto* e=PortableMapEntity(i);if(!visible(e)||e->renderType!=kRenderTypeModel||e->physicsType!=kPhysicsTypeSolid)continue;const auto* p=static_cast<tSolidEntityPhysics*>(FileGetParsedDataPtr(e->physicsData,kParserTypeSolidEntityDesc,sizeof(tSolidEntityPhysics)));if(p->shadowModel==kFileErr)continue;
  // The original extended-volume/frustum test is ultimately clipped by WebGL.
  // Bound distant scenery before decoding; local road indices never touch physics.
  if(sqr(e->pos-eye)>1000*1000)continue;AppendModelShadow(g,p->shadowModel,e->pos,e->dir,eye,light,length(e,6),zoom);++g.solids;}
}
}
