// Offline adapter for log.cpp/networkphysics.cpp. Disk structs are decoded
// explicitly: no native pointers, Carbon types, SDK or host-endian struct casts.
#include "replay_runtime.h"
#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "fileio.h"
#include "gameframe.h"
#include "roads.h"
#include "environment.h"
#include "config.h"
#include "camera_runtime.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>
#include <map>
namespace {
constexpr size_t header=1480,maxBytes=20*1024*1024,maxPackets=256*1024;
struct Packet {std::array<uint8_t,108> bytes{};int frame=0,id=0,size=0;};
struct Recording {std::array<int,kMaxPlayers> controls{};tGameInfo info{};std::vector<Packet> packets;int end=0;};
std::shared_ptr<Recording> pending,best,live,scene,lastBackground;
struct Sample {int frame=-100000; tVector3 velo{},rz{},dir{};};std::map<int,Sample> sceneSamples;
std::vector<uint8_t> exported;size_t cursor=0,ghostCursor=0;int generation=0;bool playing=false,visible=false,overflow=false;
std::map<int,tGameEntity*> replayEntities;
tGameEntity ghost{};tCarPhysics ghostPhys{};
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
uint16_t u16(const uint8_t* p){return (uint16_t(p[0])<<8)|p[1];}
uint32_t u32(const uint8_t* p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
float fl(const uint8_t* p){auto n=u32(p);float f;std::memcpy(&f,&n,4);check(std::isfinite(f),"Nonfinite replay value");return f;}
void put16(uint8_t* p,int n){p[0]=unsigned(n)>>8;p[1]=n;}
void put32(uint8_t* p,uint32_t n){p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
void putfl(uint8_t* p,float f){uint32_t n;std::memcpy(&n,&f,4);put32(p,n);}
tVector3 vec(const uint8_t* p,float scale){return Vector(int16_t(u16(p))*scale,int16_t(u16(p+2))*scale,int16_t(u16(p+4))*scale);}
void rotation(const uint8_t* z,const uint8_t* y,tMatrix3 m){*MatrixGetZVector(m)=vec(z,1.f/32767);*MatrixGetYVector(m)=vec(y,1.f/32767);*MatrixGetXVector(m)=*MatrixGetYVector(m)%*MatrixGetZVector(m);}
int named(const uint8_t* p){check(std::memchr(p,0,32),"Unterminated replay asset name");int ref=FileGetReference(const_cast<char*>(reinterpret_cast<const char*>(p)));check(ref>=0,"Missing replay dependency");return ref;}
std::shared_ptr<Recording> decode(const uint8_t* b,size_t size){
 check(b&&size>=header+12&&size<=maxBytes,"Invalid replay size");auto out=std::make_shared<Recording>();auto& i=out->info;
 out->controls[0]=kControlTypeUserInput;i.numPlayers=b[2];i.reverse=b[3];i.numLaps=int8_t(b[4]);i.playerID=0;i.arcade=int8_t(b[7]);
 check(i.numPlayers==1&&i.reverse<=1&&i.arcade>=kGameModeSim&&i.arcade<=kGameModeStrict&&(i.numLaps==1||i.numLaps==-1),"Unsupported replay mode/player count");
 i.maxTime=fl(b+12);i.silverTime=fl(b+16);i.goldTime=fl(b+20);check(i.maxTime>=0&&i.maxTime<=86400,"Invalid replay timer");
 i.environment=named(b+36);i.map=named(b+68);i.playerCars[0]=named(b+328);i.playerColors[0]=b[100];auto* carExt=FileGetExtension(i.playerCars[0]);auto* mapExt=FileGetExtension(i.map);check(carExt&&mapExt&&!_stricmp(carExt,".car")&&!_stricmp(mapExt,".mapinfo"),"Invalid replay asset type");auto* car=static_cast<tCarDefinition*>(FileGetParsedDataPtr(i.playerCars[0],kParserTypeCarDesc,sizeof(tCarDefinition)));check(i.playerColors[0]<std::max(1,car->numColors),"Invalid replay paint");
 auto count=u32(b+header),bytes=u32(b+header+4);out->end=u32(b+header+8);
 check(count>0&&count<=maxPackets&&out->end>0&&out->end<=75*86400&&bytes<=maxBytes&&header+12+size_t(count)*8+bytes==size,"Invalid replay directory");
 size_t start=header+12+size_t(count)*8;int last=-1;
 for(size_t n=0;n<count;n++){auto* entry=b+header+12+n*8;auto off=u32(entry);int len=u16(entry+4),type=u16(entry+6);
  check(type==9&&(len==96||len==108)&&off<=bytes&&unsigned(len)<=bytes-off,"Unsupported/truncated replay packet");
  Packet p;p.size=len;std::copy(b+start+off,b+start+off+len,p.bytes.begin());p.frame=int32_t(u32(p.bytes.data()));p.id=int16_t(u16(p.bytes.data()+16));
  check(p.frame>=0&&p.frame>=last&&p.frame<=out->end&&p.id>=0,"Invalid replay packet order/id");last=p.frame;
  for(int k=4;k<16;k+=4)check(std::abs(fl(p.bytes.data()+k))<1000000,"Replay position out of bounds");
  auto z=vec(p.bytes.data()+32,1.f/32767),y=vec(p.bytes.data()+38,1.f/32767);check(sqr(z)>.1f&&sqr(y%z)>.1f,"Invalid replay orientation");
  out->packets.push_back(p);
 }
 return out;
}
void apply(const Packet& packet,tGameEntity* e,bool asGhost){auto* b=packet.bytes.data();e->pos=Vector(fl(b+4),fl(b+8),fl(b+12));e->velo=vec(b+20,1.f/255);e->accel=vec(b+26,1.f/255);
 rotation(b+32,b+38,asGhost?e->dir:e->netDir);if(!asGhost)rotation(b+44,b+50,e->rVelo);e->lastFrame=packet.frame;
 if(e->physicsType!=kPhysicsTypeCar&&e->physicsType!=kPhysicsTypeGhost)return;auto* p=static_cast<tCarPhysics*>(e->physics);b+=56;
 p->lightFlags=b[0];p->rpm=b[1]*(10000.f/255);p->throttle=b[2]/255.f;p->lastGearSwitch=gFrameCount*kFrameTime-b[3]/255.f;p->handbrake=b[4]/255.f;p->damage=u16(b+6);p->steering=int8_t(b[8])/127.f;
 for(int w=0;w<kMaxWheels;w++){auto* a=b+9+w*5;p->wheels[w].rotation=a[0]*(2*float(PI)/255);p->wheels[w].glow=a[1]/255.f;p->wheels[w].angularVelo=int8_t(a[2]);p->wheels[w].slipVelo=int8_t(a[3]);p->wheels[w].surfaceType=int8_t(a[4]);}
}
Packet encode(tGameEntity* e,int offset){
 tVector3 rz{};if(e->physicsType==kPhysicsTypeCar){for(int n=0;n<8;n++)rz=rz+*MatrixGetZVector(e->lastRVelos[n]);rz=!Vector(rz.x,0,rz.z);}else rz=*MatrixGetZVector(e->rVelo);
 Packet packet;packet.size=108;packet.frame=gFrameCount-offset;packet.id=e->id;auto* b=packet.bytes.data();put32(b,packet.frame);putfl(b+4,e->pos.x);putfl(b+8,e->pos.y);putfl(b+12,e->pos.z);put16(b+16,e->id);
 auto v=e->velo,a=Vector(0,0,0);v.y=0;for(int n=0;n<16;n++)v.y+=e->lastVelos[n].y;v.y/=16;for(int n=0;n<32;n++)a=a+e->lastAccel[n];a=a*(1.f/32);a.x=a.z=0;for(int n=0;n<8;n++){a.x+=e->lastAccel[n].x/8;a.z+=e->lastAccel[n].z/8;}if(sqr(e->accel)<sqr(a))a=e->accel;
 auto shortVec=[&](int offset,tVector3 vec,float scale){for(int n=0;n<3;n++)put16(b+offset+n*2,int(std::clamp((&vec.x)[n]*scale,-32767.f,32767.f)));};shortVec(20,v,255);shortVec(26,a,255);shortVec(32,*MatrixGetZVector(e->dir),32767);shortVec(38,*MatrixGetYVector(e->dir),32767);shortVec(44,rz,32767);shortVec(50,Vector(0,1,0),32767);
 if(e->physicsType==kPhysicsTypeCar){auto* p=static_cast<tCarPhysics*>(e->physics);
 b+=56;b[0]=p->lightFlags;b[1]=std::clamp(int(p->rpm*255/10000),0,255);b[2]=std::clamp(int(p->throttle*255),0,255);b[3]=std::clamp(int((gFrameCount*kFrameTime-p->lastGearSwitch)*255),0,255);b[4]=std::clamp(int(p->handbrake*255),0,255);put16(b+6,int(p->damage));b[8]=int(std::clamp(p->steering,-1.f,1.f)*127);
 for(int w=0;w<p->car.numWheels;w++){auto& wheel=p->wheels[w];auto* q=b+9+w*5;q[0]=int(std::fmod(wheel.rotation*(255/(2*PI)),256.f))&255;q[1]=std::clamp(int(wheel.glow*255),0,255);q[2]=int(std::clamp(wheel.angularVelo,-127.f,127.f));q[3]=int(std::clamp(wheel.slipVelo,-127.f,127.f));q[4]=wheel.surfaceType;}
 }
 auto* camera=PortableCamera();putfl(packet.bytes.data()+96,camera->pos.x);putfl(packet.bytes.data()+100,camera->pos.y);putfl(packet.bytes.data()+104,camera->pos.z);
 return packet;
}
void stampName(uint8_t* p,int ref){auto* n=FileGetName(ref);check(n&&std::strlen(n)<32,"Invalid ghost asset name");std::memcpy(p,n,std::strlen(n));}
void serialize(){exported.clear();if(!best)return;size_t bytes=best->packets.size()*108;exported.resize(header+12+best->packets.size()*8+bytes);auto* b=exported.data();const auto& i=best->info;
 b[2]=1;b[3]=i.reverse;b[4]=255;b[7]=i.arcade;stampName(b+36,i.environment);stampName(b+68,i.map);stampName(b+328,i.playerCars[0]);b[100]=i.playerColors[0];
 put32(b+header,best->packets.size());put32(b+header+4,bytes);put32(b+header+8,best->end);size_t start=header+12+best->packets.size()*8;
 for(size_t n=0;n<best->packets.size();n++){auto* entry=b+header+12+n*8;put32(entry,n*108);put16(entry+4,108);put16(entry+6,9);std::copy(best->packets[n].bytes.begin(),best->packets[n].bytes.end(),b+start+n*108);}
}
}
const tGameInfo& PortableLoadReplay(int ref){auto* b=static_cast<const uint8_t*>(FileGetDataPtr(ref));auto candidate=decode(b,FileGetSize(ref));FileReleaseData(ref);pending=std::move(candidate);return pending->info;}
const tGameInfo& PortablePendingReplay(){check(bool(pending),"No replay loaded");return pending->info;}
bool PortablePrepareGhostReplay(){if(!best)return false;pending=best;return true;}
void PortableReplaySession(){scene.reset();sceneSamples.clear();live.reset();best.reset();exported.clear();playing=false;visible=false;cursor=ghostCursor=0;ghost={};ghostPhys={};gGhostEntity=nullptr;++generation;}
void PortableReplayStop(){scene.reset();sceneSamples.clear();replayEntities.clear();playing=false;visible=false;live.reset();gGhostEntity=nullptr;}
bool PortableReplayActive(){return playing;}
void PortableReplayActivate(){check(bool(pending)&&PortableVehicle(),"Replay world not initialized");check(gGameInfo->arcade==pending->info.arcade&&gGameInfo->map==pending->info.map&&gGameInfo->environment==pending->info.environment&&gGameInfo->playerCars[0]==pending->info.playerCars[0]&&gGameInfo->reverse==pending->info.reverse,"Replay setup mismatch");check(gGameInfo->numPlayers==pending->info.numPlayers,"Replay grid mismatch");for(int i=0;i<gGameInfo->numPlayers;i++)check(gGameInfo->playerCars[i]==pending->info.playerCars[i],"Replay car mismatch");auto* e=PortableVehicle();bool found=false;for(auto& packet:pending->packets)if(packet.id==e->id)found=true;check(found,"Replay car/entity layout mismatch");
 replayEntities.clear();for(auto* p=static_cast<tGameEntity*>(gFirstEntity->next);p!=gFirstEntity;p=static_cast<tGameEntity*>(p->next))replayEntities[p->id]=p;
 for(auto& packet:pending->packets)check(replayEntities.count(packet.id),"Unknown recorded replay entity");
 playing=true;gReplay=1;gBackgroundReplay=0;gReplayViewedEntityID=0;cursor=0;for(int i=0;i<PortablePlayerCount();i++)PortableRaceCar(i)->controlType=pending->controls[i];gGameInfo->maxTime=pending->info.maxTime;gGameInfo->silverTime=pending->info.silverTime;gGameInfo->goldTime=pending->info.goldTime;gReplayOldFrameCount=pending->end;PortableReplayPackets();
}
void PortableReplayPackets(){if(!playing)return;while(cursor<pending->packets.size()&&pending->packets[cursor].frame<=gFrameCount){const auto& p=pending->packets[cursor++];apply(p,replayEntities.at(p.id),false);}}
bool PortableReplayEnded(){return playing&&(gFrameCount>=pending->end||cursor>=pending->packets.size());}
void PortableReplayLoop(){bool autoCamera=gReplayAutoCam;auto recording=pending;auto i=recording->info;auto* map=static_cast<tMapInfo*>(FileGetParsedDataPtr(i.map,kParserTypeMapInfoDesc,sizeof(tMapInfo)));std::vector<const char*> opponents;for(int n=1;n<i.numPlayers;n++)opponents.push_back(FileGetName(i.playerCars[n]));PortableStartGrid(FileGetName(i.playerCars[0]),FileGetName(i.map),12345,i.numLaps,opponents.data(),int(opponents.size()),false,bool(i.reverse)^bool(map->reverse),FileGetName(i.environment),i.arcade);pending=recording;for(int n=0;n<i.numPlayers;n++)static_cast<tCarPhysics*>(PortableRaceCar(n)->physics)->color=i.playerColors[n];PortableReplayActivate();if(autoCamera)PortableCameraStartReplay();}
// Original lap-boundary hooks in CheckPointPass call these before advancing the
// lap start. Only complete, eligible human laps become best ghosts.
void LogReset(){live.reset();overflow=false;ghostCursor=0;visible=false;}
void LogToGhostLog(){auto* e=PortableVehicle();if(!e||gReplay||gDisqualified||e->controlType!=kControlTypeUserInput||!live||overflow||live->packets.empty())return;live->end=gBestLapTime;if(live->end<=0)return;best=live;live.reset();serialize();++generation;ghostCursor=0;}
void PortableRecordFrame(){auto* e=PortableVehicle();if(!e||gReplay||gGameInfo->numLaps!=-1||e->controlType!=kControlTypeUserInput||gDisqualified||overflow)return;auto* p=static_cast<tCarPhysics*>(e->physics);if(p->lapCount<1)return;
 // Same SendNewPacketLog cadence/score and PreparePhysicsMessage smoothing.
 tVector3 rz{};for(int n=0;n<8;n++)rz=rz+*MatrixGetZVector(e->lastRVelos[n]);rz=!Vector(rz.x,0,rz.z);
 int delay=gFrameCount-e->lastPacketSaved;float score=(~e->velo)>1?(~(e->velo-e->lastVeloSaved))/(~e->velo):(~(e->velo-e->lastVeloSaved));score+=~(rz-e->lastRZSaved)*kFPS;score+=~(*MatrixGetZVector(e->dir)-e->lastDirZSaved);score*=delay;
 if(delay<=kFPS*.5&&(score<.4f||delay<3))return;
 if(!live){live=std::make_shared<Recording>();live->controls[0]=e->controlType;live->info=*gGameInfo;live->info.playerColors[0]=p->color;}
 if(live->packets.size()>=(maxBytes-header-12)/116){overflow=true;return;}
 auto packet=encode(e,gCurrentLapStart);
 live->packets.push_back(packet);e->lastPacketSaved=gFrameCount;e->lastVeloSaved=e->velo;e->lastRZSaved=rz;e->lastDirZSaved=*MatrixGetZVector(e->dir);
}
void CarMotionEntity(tGameEntity*);
void PortableGhostMotion(){if(visible)CarMotionEntity(&ghost);}
void PortableGhostUpdate(){visible=false;auto* e=PortableVehicle();if(!e||gReplay||gGameInfo->numLaps!=-1||!best||(gConfig&&gConfig->noGhost))return;auto* p=static_cast<tCarPhysics*>(e->physics);if(p->lapCount<1)return;
 if(!gGhostEntity){ghost=*e;ghostPhys=*p;ghost.physics=&ghostPhys;ghost.physicsType=kPhysicsTypeGhost;ghost.id=-1;ghost.pos=Vector(10000,10000,10000);MatrixIdentity(ghost.rVelo);gGhostEntity=&ghost;}
 int frame=gFrameCount-gCurrentLapStart;while(ghostCursor<best->packets.size()&&best->packets[ghostCursor].frame<=frame)apply(best->packets[ghostCursor++],&ghost,true);
 visible=ghostCursor>0&&ghostCursor<best->packets.size()&&frame<=best->end;if(!visible)ghost.pos=Vector(10000,10000,10000);
}
tGameEntity* PortableGhost(){return visible?&ghost:nullptr;}
void PortableClearGhost(){best.reset();exported.clear();visible=false;gGhostEntity=nullptr;gBestLapTime=gBestLapStart=0;if(gGameInfo&&gGameInfo->numLaps==-1&&!gReplay)gLocalRecord=0;++generation;}
int PortableGhostGeneration(){return generation;}int PortableGhostFrames(){return best?best->end:0;}
const uint8_t* PortableGhostBytes(){return exported.empty()?nullptr:exported.data();}size_t PortableGhostSize(){return exported.size();}
bool PortableImportGhost(const uint8_t* bytes,size_t size){auto candidate=decode(bytes,size);auto* e=PortableVehicle();if(!e||gReplay||gGameInfo->numLaps!=-1)return false;const auto& i=candidate->info;check(i.numLaps==-1&&i.arcade==gGameInfo->arcade&&i.map==gGameInfo->map&&i.environment==gGameInfo->environment&&i.playerCars[0]==gGameInfo->playerCars[0]&&i.reverse==gGameInfo->reverse,"Ghost setup mismatch");for(auto& packet:candidate->packets)check(packet.id==e->id,"Ghost entity mismatch");best=candidate;gBestLapTime=best->end;gBestLapStart=0;serialize();ghostCursor=0;return true;}

void PortableSceneRecordFrame(){
 if(!PortableVehicle()||playing||gReplay)return;
 if(!scene){scene=std::make_shared<Recording>();scene->info=*gGameInfo;for(int i=0;i<PortablePlayerCount();i++){scene->info.playerColors[i]=static_cast<tCarPhysics*>(PortableRaceCar(i)->physics)->color;scene->controls[i]=PortableRaceCar(i)->controlType;}}
 for(auto* e=static_cast<tGameEntity*>(gFirstEntity->next);e!=gFirstEntity;e=static_cast<tGameEntity*>(e->next)){
  if(e->id<0||(e->physicsType!=kPhysicsTypeCar&&e->physicsType!=kPhysicsTypeSolid))continue;
  if(e->physicsType==kPhysicsTypeSolid){auto* def=static_cast<tSolidEntityPhysics*>(FileGetParsedDataPtr(e->physicsData,kParserTypeSolidEntityDesc,sizeof(tSolidEntityPhysics)));if(!def->movable&&!def->followPath)continue;}
  if(scene->packets.size()>=(maxBytes-header-12)/116)return;
  auto& previous=sceneSamples[e->id];tVector3 rz{};for(int n=0;n<8;n++)rz=rz+*MatrixGetZVector(e->lastRVelos[n]);rz=!Vector(rz.x,0,rz.z);
  int delay=gFrameCount-previous.frame;float score=(~e->velo)>1?(~(e->velo-previous.velo))/(~e->velo):(~(e->velo-previous.velo));score+=~(rz-previous.rz)*kFPS;score+=~(*MatrixGetZVector(e->dir)-previous.dir);score*=delay;
  if(delay<=kFPS*.5&&(score<.4f||delay<3))continue;
  scene->packets.push_back(encode(e,0));scene->end=gFrameCount;previous={gFrameCount,e->velo,rz,*MatrixGetZVector(e->dir)};
 }
}
bool PortableRememberBackground(){if(playing)return false;auto next=gGameInfo&&gGameInfo->numLaps==-1&&best?best:scene;if(!next||next->end<10||next->packets.empty())return false;lastBackground=next;return true;}
bool PortableBackgroundAvailable(){return bool(lastBackground);}
bool PortablePrepareBackground(){if(!lastBackground)return false;pending=lastBackground;return true;}
int PortableBackgroundFrames(){return lastBackground?lastBackground->end:0;}
void PortableClearBackground(){lastBackground.reset();}
void PortableResetReplays(){PortableReplayStop();PortableClearGhost();pending.reset();lastBackground.reset();}
