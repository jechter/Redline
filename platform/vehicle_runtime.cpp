#include "vehicle_runtime.h"
#include "weather_runtime.h"
#include "camera_runtime.h"
#include "replay_runtime.h"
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
#include "particles.h"
#include "tracks.h"
#include "effects_runtime.h"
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
    tGameEntity sentinel{};
    tGameEntity* drivers[kMaxPlayers]={};
    int numPlayers=1;
    tSysConfig config{};
    VehicleInput input{};std::uint32_t buttons=0,pulses=0;float axes[4]{};
    std::vector<tGameEntity*> mapEntities;
    int solids=0;
    bool finished=false,reverse=false;
};
std::unique_ptr<State> state;
void check(bool valid,const char* why){if(!valid)throw std::runtime_error(why);}
template<class T>T* clone(T* source,size_t count){
    if(!count)return nullptr;check(source,"Missing car definition array");
    auto* out=static_cast<T*>(redline::allocate(count*sizeof(T)));std::memcpy(out,source,count*sizeof(T));return out;
}
void validate(const tCarDefinition& c){
    check(c.numWheels>=4&&c.numWheels<=kMaxWheels&&c.numGears>=3&&c.numGears<=32,"Unsupported vehicle wheel/gear count");
    check(c.mass>0&&c.inertia.x>0&&c.inertia.y>0&&c.inertia.z>0&&(c.magic||(c.engineInertia>0&&c.powerRPM>c.torqueRPM&&c.torqueRPM>0)),"Invalid vehicle inertial/engine parameters");
    check(c.numCollBoxes>0&&c.coll&&c.wheels&&c.gearRatios,"Incomplete vehicle definition");
    float powered=0;
    for(int i=0;i<c.numWheels;i++){const auto& w=c.wheels[i];check(w.radius>0&&w.width>0&&w.inertia>0&&w.maxSuspension>0,"Invalid wheel parameters");powered+=w.powered;}
    check((c.magic||powered>0)&&c.wheels[0].maxAngle>0,"Missing drive or steering wheels");
}
void finitePose(const tGameEntity& e){
    for(float v:{e.pos.x,e.pos.y,e.pos.z,e.velo.x,e.velo.y,e.velo.z})check(std::isfinite(v),"Nonfinite entity state");
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)check(std::isfinite(e.dir[i][j])&&std::isfinite(e.rVelo[i][j]),"Nonfinite entity rotation");
}
void finiteState(){
    for(int n=0;n<state->numPlayers;n++){
        const auto& e=*state->drivers[n];const auto& p=*static_cast<tCarPhysics*>(e.physics);finitePose(e);
        for(float v:{p.rpm,p.engineAngularVelo,p.clutchTorque,p.steering,p.throttle,p.brake})check(std::isfinite(v),"Nonfinite vehicle state");
        for(int i=0;i<p.car.numWheels;i++)check(std::isfinite(p.wheels[i].angularVelo)&&std::isfinite(p.wheels[i].suspension),"Nonfinite wheel state");
    }
    for(auto* obj:state->mapEntities)if(obj)finitePose(*obj);
}
tGameEntity* createDriver(const char* name,int slot,bool ai){
    check(name&&*name,"Missing vehicle definition");
    int ref=FileGetReference(const_cast<char*>(name));check(ref>=0,"Missing vehicle definition");
    auto* def=static_cast<tCarDefinition*>(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition)));validate(*def);
    auto* e=EntityNew(gFirstEntity);
    auto* physics=static_cast<tCarPhysics*>(redline::allocate(sizeof(tCarPhysics),true));e->physics=physics;auto& p=*physics;
    p.car=*def;
    p.car.wheels=clone(def->wheels,def->numWheels);p.car.gearRatios=clone(def->gearRatios,def->numGears);
    p.car.colors=clone(def->colors,def->numColors);p.car.colorLoaded=clone(def->colorLoaded,def->numColors);
    p.car.coll=clone(def->coll,def->numCollBoxes);p.car.lights=clone(def->lights,def->numLights);p.car.addOns=clone(def->addOns,def->numAddOns);
    e->physicsType=kPhysicsTypeCar;e->physicsMachine=kPhysicsLocal;e->controlType=ai?kControlTypeAIInput:kControlTypeUserInput;
    e->physicsData=ref;e->renderType=kRenderTypeCar;e->renderData=def->model;
    MatrixIdentity(e->oldDir);MatrixIdentity(e->netDir);MatrixIdentity(e->netRVelo);
    for(auto& m:e->lastRVelos)MatrixIdentity(m);
    // Same grid/stagger/direction rules as the original InitCars().
    bool startAtEnd=gGameInfo->reverse&&!gMapInfo->loop;
    tVector3 start=startAtEnd?gMapInfo->finishPos:gMapInfo->startPos;
    if(gGameInfo->numLaps==-1&&gMapInfo->loop){int roadIndex=0;float side=0,speed=0;start=RoadGetNextWaypoint(start,&roadIndex,&side,&speed,-700);}
    int index=RoadGetRoadSegment(start,0);check(index>=0,"Vehicle start is outside the road");
    tVector3 forward=RoadGetDir(index);
    *MatrixGetZVector(e->dir)=forward;*MatrixGetYVector(e->dir)=Vector(0,1,0);MatrixReAdjust(e->dir);
    e->pos=start-forward*((slot/2)*10+gMapInfo->startLineOffset+(slot%2?gMapInfo->carOffset:0))
        +!(forward%Vector(0,1,0))*(slot%2?-1:1)*gMapInfo->startCenterOffset;
    e->oldPos=e->netPos=e->pos;MatrixCopy(e->dir,e->oldDir);e->lastRoadIndex=index;
    p.position=RoadGetPosition(e->pos,index,nullptr);p.addOns=def->initialAddOns;
    if(startAtEnd)p.checkPoint=kNumCheckPoints-1;
    if(ai){p.aiPowerCycle=RandomFl(0,2*PI);p.aiRouteCycle=RandomFl(0,2*PI);}
    if(slot){
        auto& first=*static_cast<tCarPhysics*>(gCarEntities[0]->physics);
        if((!gGameInfo->reverse&&p.position>first.position)||(gGameInfo->reverse&&p.position<first.position))p.lap=-1;
        if(slot%2){p.overtaking=gCarEntities[0];p.overtakeSide=-1;}
    }
    InstallCarAddOns(&p);gCarEntities[slot]=e;gGameInfo->playerCars[slot]=ref;
    return e;
}
}
void PortableValidateVehicleDefinition(const char* name){int ref=FileGetReference(const_cast<char*>(name));check(ref>=0,"Missing plug-in vehicle");validate(*static_cast<tCarDefinition*>(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition))));}
void PortableStopVehicle(){
    PortableReplayStop();gReplay=gPaused=0;ParticlesClear();TracksClear();PortableClearSoundEvents();PortableWeatherReset(0);
    state.reset();gConfig=nullptr;gFirstEntity=nullptr;gViewedEntity=nullptr;gCameraEntity=nullptr;gMapEnv=nullptr;
    std::memset(gCheckPoints,0,sizeof(gCheckPoints));gNumCornerSigns=0;gRaceFinished=false;
    for(auto& c:gCarEntities)c=nullptr;if(gGameInfo)gGameInfo->numPlayers=0;
}
void PortableStartVehicle(const char* carName,const char* mapName,std::uint32_t seed,int laps,const char* opponentName,bool demo,bool reverse,const char* environment,int mode){
 PortableStartGrid(carName,mapName,seed,laps,opponentName?&opponentName:nullptr,opponentName?1:0,demo,reverse,environment,mode);
}
void PortableStartGrid(const char* carName,const char* mapName,std::uint32_t seed,int laps,const char* const* opponents,int count,bool demo,bool reverse,const char* environment,int mode){
    PortableStopVehicle();
    try{
    check(mode>=kGameModeSim&&mode<=kGameModeStrict,"Invalid gameplay mode");
    check(count>=0&&count<kMaxPlayers&&(!count||opponents),"Invalid opponent grid");
    check(laps==-1||(laps>=1&&laps<=kMaxLaps),"Invalid race lap count");
    PortableOpenRoadWorld(mapName,environment);
    check(laps!=-1||(gMapInfo->loop&&!demo&&!count),"Time Trial requires a loop track and one human driver");
    auto candidate=std::make_unique<State>();
    redline::AllocationScope owned(&candidate->allocations);
    candidate->config.automatic=true;candidate->config.arcade=mode;candidate->reverse=reverse;
    candidate->numPlayers=count+1;
    auto& sentinel=candidate->sentinel;
    sentinel.next=sentinel.prev=&sentinel;
    gFirstEntity=&sentinel;gConfig=&candidate->config;EntityResetCount();RandomSeed(seed);
    gGameInfo->arcade=mode;gGameInfo->numLaps=gMapInfo->loop?laps:1;gGameInfo->reverse=reverse;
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
    gGameInfo->numPlayers=candidate->numPlayers;gGameInfo->playerID=0;gGameInfo->arcade=mode;gGameInfo->network=0;
    candidate->drivers[0]=createDriver(carName,0,demo);
    for(int i=0;i<count;i++)candidate->drivers[i+1]=createDriver(opponents[i],i+1,true);
    state=std::move(candidate);gViewedEntity=gCameraEntity=state->drivers[0];
    gFrameCount=0;gReplay=0;gReplayViewedEntityID=0;gDisqualified=0;gAccelSignDisplayIntensity=gAccelSignDisplayCorner=0;gQuickRoadCollision=gRoadRestrictedBorders=false;gGearUpPress=gGearDownPress=gLightPress=0;gAxisSteering=gAxisThrottleBrake=0;gSteerAxis=gThrottleAxis=0;
    gPaused=gRaceFinished=gGameEnd=gDisabledRestart=0;gCurrentLapStart=gBestLapStart=gLastLapTime=gBestLapTime=0;gLocalRecord=gWorldRecord=0;
    PortableCameraReset();PortableReplaySession();PortableParticlesReset(seed);PortableWeatherReset(seed);PortableResetRoadRecoveries();ResetTireState();finiteState();
    }catch(...){PortableStopVehicle();throw;}
}
void PortableSetControlButtons(std::uint32_t mask){if(!state)return;mask&=(1u<<kInputNumControls)-1;constexpr unsigned edge=(1u<<kInputGearUp)|(1u<<kInputGearDown)|(1u<<kInputLightButton)|(1u<<kInputCamera)|(1u<<kInputCameraChangeCar);state->pulses|=(mask&~state->buttons)&edge;state->buttons=mask;}
void PortableSetVehicleInput(VehicleInput input){if(!state)return;state->input=input;PortableSetControlButtons((input.throttle?1u<<kInputGasButton:0)|(input.brake?1u<<kInputBrakeButton:0)|(input.left?1u<<kInputSteerLeftButton:0)|(input.right?1u<<kInputSteerRightButton:0)|(input.handbrake?1u<<kInputHandbrakeButton:0)|(input.lights?1u<<kInputLightButton:0));}
void PortableClearControlInput(){if(!state)return;PortableCameraClearInput();state->buttons=state->pulses=0;state->input={};std::fill(state->axes,state->axes+4,0);gAxisSteering=gAxisThrottleBrake=0;gSteerAxis=gThrottleAxis=0;gGearUpPress=gGearDownPress=gLightPress=0;}
bool PortableSetControlAxes(float steer,float combined,float gas,float brake,bool separate){if(!state)return false;for(float v:{steer,combined,gas,brake})if(!std::isfinite(v))return false;if(separate&&(gas!=state->axes[kInputThrottleAxis]||brake!=state->axes[kInputBrakeAxis]))gAxisThrottleBrake=true;state->axes[kInputSteerAxis]=std::clamp(steer,-1.f,1.f);state->axes[kInputThrottleBrakeAxis]=std::clamp(combined,-1.f,1.f);state->axes[kInputThrottleAxis]=std::clamp(gas,0.f,1.f);state->axes[kInputBrakeAxis]=std::clamp(brake,0.f,1.f);state->config.seperateGasBrake=separate;state->config.reverseGas=separate;return true;}
void PortableSetTransmission(bool automatic){if(gConfig)gConfig->automatic=automatic;gGearUpPress=gGearDownPress=0;}
tGameEntity* PortableRaceCar(int index){return state&&index>=0&&index<state->numPlayers?state->drivers[index]:nullptr;}
int PortablePlayerCount(){return state?state->numPlayers:0;}
tGameEntity* PortableVehicle(){return PortableRaceCar(0);}
int GetButtonInput(int id){return state&&id>=0&&id<kInputNumControls&&((state->buttons|state->pulses)&(1u<<id))!=0;}
float GetAxisInput(int id){return state&&id>=0&&id<kInputNumAxis?state->axes[id]:0;}
void PortableVehicleTick(){
    check(bool(state)&&gMapInfo&&gEnvironment&&gConfig,"Vehicle world not initialized");finiteState();
    if(PortableReplayActive()){
        if(PortableReplayEnded()){PortableReplayLoop();return;}
        CollisionFrame();LapCheck();ParticlesProcess();MotionFrame();PortableReplayPackets();PhysicsFrame();PortableCameraTick();state->pulses=0;finiteState();++gFrameCount;return;
    }
    if(state->finished&&state->numPlayers==1)return;
    // Same ordering as GameFrame; original dispatch includes solid scenery.
    PortableGhostMotion();MotionFrame();CollisionFrame();LapCheck();PortableRecordFrame();PortableSceneRecordFrame();ControlEntities();PhysicsFrame();ParticlesProcess();PortableGhostUpdate();PortableCameraTick();state->pulses=0;
    finiteState();++gFrameCount;PortableWeatherTick();
    const bool finished=static_cast<tCarPhysics*>(state->drivers[0]->physics)->finishTime>0;
    if(finished&&!state->finished){PortableClearControlInput();PortableWeatherReset(0);}
    state->finished=finished;
}

tGameEntity* PortableMapEntity(int index){return state&&index>=0&&size_t(index)<state->mapEntities.size()?state->mapEntities[index]:nullptr;}
int PortableSolidCount(){return state?state->solids:0;}
VehicleRaceStats PortableVehicleRace(int player){
    VehicleRaceStats r{};auto* entity=PortableRaceCar(player);if(!entity)return r;
    const auto& p=*static_cast<tCarPhysics*>(entity->physics);
    r.target=gGameInfo->numLaps;r.lap=r.target==-1?std::max(1,p.lapCount):std::min(r.target,std::max(1,p.lapCount));
    r.completed=std::max(0,p.lapCount-1);r.checkPoint=p.checkPoint;
    r.finished=p.finishTime>0;r.disqualified=gDisqualified;r.reverse=state->reverse;r.players=state->numPlayers;r.position=1;
    int firstTime=0;
    for(int i=0;i<state->numPlayers;i++){
        const auto& other=*static_cast<tCarPhysics*>(state->drivers[i]->physics);
        if(other.finishTime&&(!firstTime||other.finishTime<firstTime)){firstTime=other.finishTime;r.winner=i;}
        if(i==player)continue;
        bool ahead=other.lap>p.lap||(other.lap==p.lap&&(gGameInfo->reverse?other.position<p.position:other.position>p.position));
        if(other.finishTime)ahead=!p.finishTime||other.finishTime<p.finishTime||(other.finishTime==p.finishTime&&i<player);
        else if(p.finishTime)ahead=false;
        if(ahead)r.position++;
    }
    r.elapsed=std::max(0.f,float(((r.finished?p.finishTime:gFrameCount)-kStartGameDelaySeconds*kFPS)/kFPS));
    if(r.target==-1){r.current=float(gFrameCount-gCurrentLapStart)/kFPS;r.last=float(gLastLapTime)/kFPS;r.best=float(gBestLapTime)/kFPS;return r;}
    if(p.lapCount>0&&!r.finished)r.current=float(gFrameCount-p.lapTimes[p.lapCount-1])/kFPS;
    for(int i=1;i<=r.completed&&i<=r.target;i++){
        float time=float(p.lapTimes[i]-p.lapTimes[i-1])/kFPS;
        r.last=time;if(!r.best||time<r.best)r.best=time;
    }
    if(r.finished)r.current=r.last;
    return r;
}

int PortableRecordLapFrames(int lap){
    auto* e=PortableVehicle();
    if(!e||!gGameInfo||gReplay||PortableReplayActive()||gDisqualified||e->controlType!=kControlTypeUserInput)return 0;
    auto& p=*static_cast<tCarPhysics*>(e->physics);
    if(gGameInfo->numLaps==-1)return lap==p.lapCount-1?gLastLapTime:0;
    if(gGameInfo->maxTime>0)return 0;
    if(lap<1||lap>kMaxLaps||lap>gGameInfo->numLaps||lap>=p.lapCount)return 0;
    int start=p.lapTimes[lap-1],end=p.lapTimes[lap];
    return start>=0&&end>start&&end<=gFrameCount?end-start:0;
}
