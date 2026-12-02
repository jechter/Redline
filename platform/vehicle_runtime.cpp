#include "vehicle_runtime.h"
#include "road_runtime.h"
#include "runtime_assets.h"
#include "memory.h"
#include "config.h"
#include "environment.h"
#include "gameframe.h"
#include "gameinitexit.h"
#include "controls.h"
#include "collision.h"
#include "random.h"
#include <cmath>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>
#include <algorithm>

void ProcessMapInfo();
void MotionFrame();
void PhysicsFrame();
void LapCheck();
extern int gEntityID;

void ControlEntityUserInput(tGameEntity* entity);
void ResetTireState();
extern int gGearUpPress,gGearDownPress,gLightPress;
extern float gSteerAxis,gThrottleAxis;
extern int gAxisSteering,gAxisThrottleBrake;
// Standalone config/render globals until their original modules are restored.
int gCameraMode=0;
tSysConfig* gConfig=nullptr;
namespace {
struct State {
    redline::AllocationGroup allocations;
    tGameEntity sentinel{},entity{};
    tCarPhysics physics{};
    tSysConfig config{};
    VehicleInput input{};
    std::vector<tGameEntity*> mapEntities;
    int solids=0;
    bool finished=false;
};
std::unique_ptr<State> state;
void check(bool valid,const char* why){if(!valid)throw std::runtime_error(why);}
template<class T>T* clone(T* source,size_t count){
    if(!count)return nullptr;check(source,"Missing car definition array");
    auto* out=static_cast<T*>(redline::allocate(count*sizeof(T)));std::memcpy(out,source,count*sizeof(T));return out;
}
void validate(const tCarDefinition& c){
    check(c.numWheels==4&&c.numGears>=3&&c.numGears<=32,"Vehicle lab currently supports four-wheel stock cars only");
    check(!c.magic,"Flying vehicle mode is not enabled in the vehicle lab");
    check(c.mass>0&&c.engineInertia>0&&c.inertia.x>0&&c.inertia.y>0&&c.inertia.z>0&&c.powerRPM>c.torqueRPM&&c.torqueRPM>0,"Invalid vehicle inertial/engine parameters");
    check(c.numCollBoxes>0&&c.coll&&c.wheels&&c.gearRatios,"Incomplete vehicle definition");
    float powered=0;
    for(int i=0;i<c.numWheels;i++){const auto& w=c.wheels[i];check(w.radius>0&&w.width>0&&w.inertia>0&&w.maxSuspension>0,"Invalid wheel parameters");powered+=w.powered;}
    check(powered>0&&c.wheels[0].maxAngle>0,"Missing drive or steering wheels");
}
void finiteState(){
    const auto& e=state->entity;const auto& p=state->physics;
    for(float v:{e.pos.x,e.pos.y,e.pos.z,e.velo.x,e.velo.y,e.velo.z,p.rpm,p.engineAngularVelo,p.clutchTorque,p.steering,p.throttle,p.brake})check(std::isfinite(v),"Nonfinite vehicle state");
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)check(std::isfinite(e.dir[i][j])&&std::isfinite(e.rVelo[i][j]),"Nonfinite vehicle rotation");
    for(auto* obj:state->mapEntities)if(obj){
        for(float v:{obj->pos.x,obj->pos.y,obj->pos.z,obj->velo.x,obj->velo.y,obj->velo.z})check(std::isfinite(v),"Nonfinite map entity state");
        for(int i=0;i<3;i++)for(int j=0;j<3;j++)check(std::isfinite(obj->dir[i][j])&&std::isfinite(obj->rVelo[i][j]),"Nonfinite map entity rotation");
    }
    for(int i=0;i<p.car.numWheels;i++)check(std::isfinite(p.wheels[i].angularVelo)&&std::isfinite(p.wheels[i].suspension),"Nonfinite wheel state");
}
}
void PortableStopVehicle(){
    state.reset();gConfig=nullptr;gFirstEntity=nullptr;gViewedEntity=nullptr;gCameraEntity=nullptr;gMapEnv=nullptr;
    std::memset(gCheckPoints,0,sizeof(gCheckPoints));gNumCornerSigns=0;gRaceFinished=false;
    for(auto& c:gCarEntities)c=nullptr;if(gGameInfo)gGameInfo->numPlayers=0;
}
void PortableStartVehicle(const char* carName,const char* mapName,std::uint32_t seed,int laps){
    PortableStopVehicle();
    try{
    check(laps>=1&&laps<=kMaxLaps,"Invalid solo race lap count");
    PortableOpenRoadWorld(mapName,"daylight.env");
    int ref=FileGetReference(const_cast<char*>(carName));check(ref>=0,"Missing vehicle definition");
    auto* definition=static_cast<tCarDefinition*>(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition)));validate(*definition);
    auto candidate=std::make_unique<State>();
    redline::AllocationScope owned(&candidate->allocations);
    auto& p=candidate->physics;p.car=*definition;
    p.car.wheels=clone(definition->wheels,definition->numWheels);
    p.car.gearRatios=clone(definition->gearRatios,definition->numGears);
    p.car.colors=clone(definition->colors,definition->numColors);
    p.car.colorLoaded=clone(definition->colorLoaded,definition->numColors);
    p.car.coll=clone(definition->coll,definition->numCollBoxes);
    p.car.lights=clone(definition->lights,definition->numLights);
    p.car.addOns=clone(definition->addOns,definition->numAddOns);
    // Configuration defaults without OS identity, preferences I/O or services.
    candidate->config.automatic=true;
    auto& e=candidate->entity;auto& sentinel=candidate->sentinel;
    e.physics=&p;e.physicsType=kPhysicsTypeCar;e.physicsMachine=kPhysicsLocal;e.controlType=kControlTypeUserInput;e.id=0;e.physicsData=ref;
    sentinel.next=sentinel.prev=&sentinel;
    gFirstEntity=&sentinel;gConfig=&candidate->config;EntityResetCount();RandomSeed(seed);
    gGameInfo->numLaps=laps;gGameInfo->reverse=false;
    ProcessMapInfo(); // Original visibility, definitions, transforms, checkpoints.
    std::vector<int> visible;
    candidate->mapEntities.resize(gMapInfo->numObjs,nullptr);
    for(int i=0;i<gMapInfo->numObjs;i++)if(!gMapInfo->obj[i].envFlags||(gMapInfo->obj[i].envFlags&gEnvironment->envFlags))visible.push_back(i);
    for(auto* obj=static_cast<tGameEntity*>(sentinel.next);obj!=&sentinel;obj=static_cast<tGameEntity*>(obj->next)){
        check(obj->id>=0&&size_t(obj->id)<visible.size(),"Invalid map entity identity");
        candidate->mapEntities[visible[obj->id]]=obj;
        if(obj->physicsType==kPhysicsTypeSolid){
            auto* def=static_cast<tSolidEntityPhysics*>(FileGetParsedDataPtr(obj->physicsData,kParserTypeSolidEntityDesc,sizeof(tSolidEntityPhysics)));
            check(def->numCollBoxes>=0&&(!def->numCollBoxes||def->coll),"Invalid scenery collision boxes");
            if(def->movable)check(def->mass>0&&def->inertia>0,"Invalid movable scenery inertia");
            if(def->numCollBoxes)candidate->solids++;
        }
    }
    e.id=gEntityID++;e.next=sentinel.next;e.prev=&sentinel;
    static_cast<tGameEntity*>(sentinel.next)->prev=&e;sentinel.next=&e;
    MatrixIdentity(e.dir);MatrixIdentity(e.rVelo);MatrixIdentity(e.oldDir);MatrixIdentity(e.netDir);MatrixIdentity(e.netRVelo);
    for(int i=0;i<kNumAvgRVelos;i++)MatrixIdentity(e.lastRVelos[i]);
    int index=RoadGetRoadSegment(gMapInfo->startPos,0);check(index>=0,"Vehicle start is outside the road");
    tVector3 forward=RoadGetDir(index);
    *MatrixGetZVector(e.dir)=forward;*MatrixGetYVector(e.dir)=Vector(0,1,0);MatrixReAdjust(e.dir);
    e.pos=gMapInfo->startPos-forward*gMapInfo->startLineOffset+!(forward%Vector(0,1,0))*gMapInfo->startCenterOffset;
    e.oldPos=e.netPos=e.pos;MatrixCopy(e.dir,e.oldDir);e.lastRoadIndex=index;
    p.position=RoadGetPosition(e.pos,index,nullptr);p.addOns=definition->initialAddOns;
    InstallCarAddOns(&p);
    state=std::move(candidate);gFirstEntity=&state->sentinel;gViewedEntity=gCameraEntity=&state->entity;gCarEntities[0]=&state->entity;gConfig=&state->config;
    gGameInfo->numPlayers=1;gGameInfo->playerID=0;gGameInfo->arcade=kGameModeSim;gGameInfo->network=0;
    gGameInfo->playerCars[0]=ref;
    gFrameCount=0;gReplay=0;gDisqualified=0;gAccelSignDisplayIntensity=gAccelSignDisplayCorner=0;gQuickRoadCollision=gRoadRestrictedBorders=false;gGearUpPress=gGearDownPress=gLightPress=0;gAxisSteering=gAxisThrottleBrake=0;gSteerAxis=gThrottleAxis=0;
    gRaceFinished=gGameEnd=gDisabledRestart=0;gCurrentLapStart=gBestLapStart=gLastLapTime=gBestLapTime=0;gLocalRecord=gWorldRecord=0;
    ResetTireState();finiteState();
    }catch(...){PortableStopVehicle();throw;}
}
void PortableSetVehicleInput(VehicleInput input){if(state)state->input=input;}
tGameEntity* PortableVehicle(){return state?&state->entity:nullptr;}
int GetButtonInput(int id){
    if(!state)return 0;const auto& input=state->input;
    switch(id){case kInputGasButton:return input.throttle;case kInputBrakeButton:return input.brake;
    case kInputSteerLeftButton:return input.left;case kInputSteerRightButton:return input.right;
    case kInputHandbrakeButton:return input.handbrake;default:return 0;}
}
float GetAxisInput(int){return 0;}
void PortableVehicleTick(){
    check(bool(state)&&gMapInfo&&gEnvironment&&gConfig,"Vehicle world not initialized");finiteState();
    if(state->finished)return;
    // Same ordering as GameFrame; original dispatch includes solid scenery.
    MotionFrame();CollisionFrame();LapCheck();ControlEntityUserInput(&state->entity);PhysicsFrame();
    finiteState();++gFrameCount;
    state->finished=gRaceFinished;
    if(state->finished)state->input={};
}

tGameEntity* PortableMapEntity(int index){return state&&index>=0&&size_t(index)<state->mapEntities.size()?state->mapEntities[index]:nullptr;}
int PortableSolidCount(){return state?state->solids:0;}
VehicleRaceStats PortableVehicleRace(){
    VehicleRaceStats r{};if(!state)return r;
    const auto& p=state->physics;
    r.target=gGameInfo->numLaps;r.lap=std::min(r.target,std::max(1,p.lapCount));
    r.completed=std::max(0,p.lapCount-1);r.checkPoint=p.checkPoint;
    r.finished=state->finished;r.disqualified=gDisqualified;
    r.elapsed=std::max(0.f,float(((r.finished?p.finishTime:gFrameCount)-kStartGameDelaySeconds*kFPS)/kFPS));
    if(p.lapCount>0&&!r.finished)r.current=float(gFrameCount-p.lapTimes[p.lapCount-1])/kFPS;
    for(int i=1;i<=r.completed&&i<=r.target;i++){
        float time=float(p.lapTimes[i]-p.lapTimes[i-1])/kFPS;
        r.last=time;if(!r.best||time<r.best)r.best=time;
    }
    if(r.finished)r.current=r.last;
    return r;
}
