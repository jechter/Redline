#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "gameinitexit.h"
#include "gameframe.h"
#include "collision.h"
#include "environment.h"
#include "roads.h"
#include "road_runtime.h"
#include "config.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
void LapCheck();
namespace {
tSolidEntityPhysics* solid(tGameEntity* e){return static_cast<tSolidEntityPhysics*>(FileGetParsedDataPtr(e->physicsData,kParserTypeSolidEntityDesc,sizeof(tSolidEntityPhysics)));}
void impact(bool movable,bool trace){
    PortableStartVehicle("500gt.car");
    assert(PortableSolidCount()>0);
    tGameEntity* prop=nullptr;int visible=0,solids=0;
    for(int i=0;i<gMapInfo->numObjs;i++){
        auto* e=PortableMapEntity(i);const auto& obj=gMapInfo->obj[i];
        bool expected=!obj.envFlags||(obj.envFlags&gEnvironment->envFlags);
        assert(bool(e)==expected);if(!e)continue;visible++;
        assert(sqr(e->pos-obj.pos)<1e-8f);
        tMatrix3 dir;EulerAnglesToMatrix(obj.dir*kDegreeRadians,dir);
        for(int r=0;r<3;r++)for(int c=0;c<3;c++)assert(e->dir[r][c]==dir[r][c]);
        if(e->physicsType==kPhysicsTypeSolid){auto* def=solid(e);if(def->numCollBoxes)solids++;
            if(!prop&&bool(def->movable)==movable&&def->numCollBoxes&&!def->liquid&&!def->followPath)prop=e;
        }
    }
    assert(visible>solids&&solids==PortableSolidCount()&&prop);
    assert(!PortableMapEntity(-1)&&!PortableMapEntity(gMapInfo->numObjs));
    for(int i=0;i<375;i++)PortableVehicleTick();
    auto* car=PortableVehicle();auto forward=*MatrixGetZVector(car->dir);
    auto start=car->pos;car->oldPos=start;MatrixCopy(car->dir,car->oldDir);
    car->velo=forward*12;prop->pos=start+forward;MatrixCopy(car->dir,prop->dir);prop->oldPos=prop->pos;MatrixCopy(prop->dir,prop->oldDir);
    // Use real stock boxes, mass, inertia and impulses. Move one existing prop
    // into the car's path rather than inventing replacement collision geometry.
    CollisionFrame();
    assert(std::isfinite(~car->velo)&&(~car->velo)<12);
    if(movable){
        assert((~prop->velo)>0);auto pos=prop->pos;
        prop->lastActivity=gFrameCount;
        for(int i=0;i<15;i++)PortableVehicleTick();
        assert(sqr(prop->pos-pos)>1e-5f);
    }else{
        assert(static_cast<tCarPhysics*>(car->physics)->collision==375);
        assert(sqr(car->pos-start)<1e-8f);
    }
    if(trace)std::printf("SCENERY|%s|%.9g|%.9g|%.9g|%.9g|%.9g|%.9g|%.9g|%.9g\n",movable?"movable":"fixed",car->pos.x,car->pos.y,car->pos.z,~car->velo,prop->pos.x,prop->pos.y,prop->pos.z,~prop->velo);
    // The map's protected-object rule is retained.
    prop->pos=car->pos+forward;prop->untouchable=1;car->velo=forward*12;gDisqualified=0;
    car->oldPos=car->pos;MatrixCopy(car->dir,car->oldDir);CollisionFrame();
    assert(gDisqualified);
    PortableStartVehicle("500gt.car");assert(!gDisqualified&&!PortableVehicleRace().finished);
}
void race(bool trace){
    PortableStartVehicle("500gt.car","city2.mapinfo",12345,1);
    auto* p=static_cast<tCarPhysics*>(PortableVehicle()->physics);
    assert(p->lapCount==0&&p->checkPoint==0&&!PortableVehicleRace().finished);
    assert(!PortableRecordLapFrames(0)&&!PortableRecordLapFrames(1));
    auto behind=p->position;
    gFrameCount=374;LapCheck();assert(p->checkPoint==0);
    // Original checkpoint geometry covers the road's span without integer
    // truncation, including paths shorter than the number of checkpoints.
    auto* road=PortableRoadData(gMapInfo->road);
    float step=float(road->roadSize-3)/kNumCheckPoints;
    float expected=gCheckPoints[0].index+step;
    if(expected>road->roadSize-3)expected-=road->roadSize-3;
    assert(std::abs(gCheckPoints[1].index-expected)<1e-5f);
    // A finish-line jump without traversing the checkpoints cannot finish.
    gFrameCount=400;p->position=gCheckPoints[63].index+.01f;LapCheck();assert(!p->lapCount);
    p->position=gCheckPoints[0].index+.01f;p->lap=-1;LapCheck();assert(!p->lapCount);
    p->lap=-2;LapCheck();assert(!p->lapCount); // bounded negative passTimes index
    p->lap=0;p->position=behind;LapCheck();assert(!p->lapCount);
    // Drive the original lap-rule routine with controlled road positions, not
    // claims of an automatically driven full lap. Physics is tested separately.
    p->position=gCheckPoints[0].index+.01f;LapCheck();assert(p->lapCount==1&&p->checkPoint==1);
    for(int checkpoint=1;checkpoint<kNumCheckPoints;checkpoint++){
        gFrameCount+=75;p->position=gCheckPoints[checkpoint].index+.01f;
        LapCheck();assert(p->checkPoint==(checkpoint+1)%kNumCheckPoints);
    }
    assert(p->lapCount==1&&!gRaceFinished&&!p->finishTime);
    gFrameCount+=75;p->lap=1;p->position=gCheckPoints[0].index+.01f;
    // The session ticks the original LapCheck before controls and physics.
    PortableVehicleTick();
    auto r=PortableVehicleRace();assert(r.finished&&r.completed==1&&r.lap==1&&r.target==1&&r.last==64&&r.best==64);
    assert(r.current==r.last);
    assert(PortableRecordLapFrames(1)==4800&&!PortableRecordLapFrames(2)&&!PortableRecordLapFrames(-1));
    auto startFrame=p->lapTimes[0],endFrame=p->lapTimes[1];
    p->lapTimes[0]=-1;assert(!PortableRecordLapFrames(1));p->lapTimes[0]=startFrame;
    p->lapTimes[1]=gFrameCount+1;assert(!PortableRecordLapFrames(1));p->lapTimes[1]=endFrame;
    gDisqualified=1;assert(!PortableRecordLapFrames(1));gDisqualified=0;
    auto* player=PortableVehicle();player->controlType=kControlTypeAIInput;assert(!PortableRecordLapFrames(1));player->controlType=kControlTypeUserInput;
    gGameInfo->arcade=kGameModeArcade;assert(!PortableRecordLapFrames(1));gGameInfo->arcade=kGameModeSim;
    assert(p->finishTime==5200&&std::abs(r.elapsed-float(5200-375)/75)<1e-5f);
    auto pos=PortableVehicle()->pos;int frame=gFrameCount;
    PortableSetVehicleInput({true});for(int i=0;i<100;i++)PortableVehicleTick();
    assert(gFrameCount==frame&&sqr(PortableVehicle()->pos-pos)==0&&PortableVehicleRace().elapsed==r.elapsed);
    if(trace)std::printf("RACE|one-lap|%d|%d|%d|%.9g|%.9g|%.9g\n",r.lap,r.completed,p->finishTime,r.elapsed,r.last,r.best);
    PortableStartVehicle("500gt.car");r=PortableVehicleRace();
    assert(!r.finished&&r.completed==0&&r.target==3&&gFrameCount==0&&!gRaceFinished);
    for(int i=0;i<kNumCheckPoints;i++)for(const auto& pass:gCheckPoints[i].passTimes)assert(!pass.setBy&&!pass.hit);
    bool threw=false;try{PortableStartVehicle("500gt.car","city2.mapinfo",12345,0);}catch(...){threw=true;}
    assert(threw&&!PortableVehicle()&&!gFirstEntity&&!gConfig);
}
}
int main(int argc,char** argv){
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
        PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
        impact(false,argc>2);impact(true,argc>2);race(argc>2);
        PortableUnmountAssets();assert(!gFirstEntity&&!gMapInfo&&!gMapEnv);
    }
    std::puts("PASS: original map instantiation/transforms, fixed/movable stock impacts, protected objects, ordered checkpoints, lap/finish timing, frozen results and clean reset");
}
