#include "vehicle_runtime.h"
#include "road_runtime.h"
#include "runtime_assets.h"
#include "gameframe.h"
#include "collision.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
void ControlEntityAIInput(tGameEntity*);
float AISteering(tCarDefinition*,tGameEntity*,tVector3,float*);
float AIGetCollisionDelay(tGameEntity*,tGameEntity**);
void HandleCarCarCollision(tGameEntity*,tGameEntity*);
int CheckBoxListCollision(tCollBox*,tCollBox*,int,int,tMatrix3,tMatrix3,tVector3,tVector3,tVector3*);
void LapCheck();
namespace {
void aiUnits(){
    // These run even without the stock bundle (including ordinary CTest).
    tWheelDefinition wheels[4]{};wheels[0].maxAngle=.5f;tCarDefinition car{};car.wheels=wheels;
    tGameEntity a{},b{};MatrixIdentity(a.dir);MatrixIdentity(b.dir);float slip=0;
    assert(AISteering(&car,&a,Vector(0,0,10),&slip)==0&&slip==0);
    float left=AISteering(&car,&a,Vector(-10,0,10),&slip),right=AISteering(&car,&a,Vector(10,0,10),&slip);
    assert(left*right<0&&left==-right&&std::abs(left)<=2);
    auto* previousInfo=gGameInfo;auto* previous0=gCarEntities[0];auto* previous1=gCarEntities[1];
    tGameInfo info{};info.numPlayers=2;gGameInfo=&info;gCarEntities[0]=&a;gCarEntities[1]=&b;
    a.velo=Vector(0,0,10);b.pos=Vector(0,0,15);tGameEntity* obstacle=nullptr;
    assert(AIGetCollisionDelay(&a,&obstacle)<=5&&obstacle==&b);
    b.pos=Vector(0,0,-15);obstacle=nullptr;assert(AIGetCollisionDelay(&a,&obstacle)>5&&!obstacle);
    gGameInfo=previousInfo;gCarEntities[0]=previous0;gCarEntities[1]=previous1;
}
tCarPhysics& physics(int i=0){return *static_cast<tCarPhysics*>(PortableRaceCar(i)->physics);}
bool overlapping(){auto* a=PortableRaceCar(0);auto* b=PortableRaceCar(1);tVector3 hit{};return CheckBoxListCollision(physics(0).car.coll,physics(1).car.coll,physics(0).car.numCollBoxes,physics(1).car.numCollBoxes,a->dir,b->dir,a->pos,b->pos,&hit);}
using Sample=std::array<float,12>;
Sample sample(){auto* a=PortableRaceCar(0);auto* b=PortableRaceCar(1);return {a->pos.x,a->pos.y,a->pos.z,a->velo.x,a->velo.y,a->velo.z,b->pos.x,b->pos.y,b->pos.z,b->velo.x,b->velo.y,b->velo.z};}
std::vector<Sample> shortRun(bool trace){
    PortableStartVehicle("500gt.car","city2.mapinfo",12345,1,"mini.car");
    assert(PortablePlayerCount()==2&&PortableRaceCar(0)==PortableVehicle()&&!PortableRaceCar(-1)&&!PortableRaceCar(2));
    assert(PortableRaceCar(0)->controlType==kControlTypeUserInput&&PortableRaceCar(1)->controlType==kControlTypeAIInput);
    assert(!overlapping());std::vector<Sample> result;
    for(int tick=0;tick<1500;tick++){
        PortableSetVehicleInput({tick>=375});PortableVehicleTick();
        if(tick%75==74){auto s=sample();result.push_back(s);if(trace){std::printf("AI|field|%d",tick);for(float v:s)std::printf("|%.9g",v);std::putchar('\n');}}
    }
    assert((~PortableRaceCar(1)->velo)>5&&physics(1).checkPoint>0);
    return result;
}
void collisions(bool trace){
    PortableStartVehicle("500gt.car","city2.mapinfo",12345,1,"500gt.car");
    assert(physics(0).car.wheels!=physics(1).car.wheels&&physics(0).car.gearRatios!=physics(1).car.gearRatios&&physics(0).car.coll!=physics(1).car.coll);
    for(int i=0;i<375;i++)PortableVehicleTick();
    auto* a=PortableRaceCar(0);auto* b=PortableRaceCar(1);auto forward=*MatrixGetZVector(a->dir);
    b->pos=a->pos+forward*2;a->oldPos=a->pos;b->oldPos=b->pos;MatrixCopy(a->dir,b->dir);
    a->velo=forward*10;b->velo=forward*-3;assert(overlapping());
    CollisionFrame();assert(!overlapping()&&a->velo*forward<10&&b->velo*forward>-3);
    if(trace){std::printf("CARIMPACT|normal|0");for(float v:sample())std::printf("|%.9g",v);std::putchar('\n');}
    for(bool coincident:{true,false}){
        a->pos=Vector(1000,1,1000);b->pos=a->pos+Vector(coincident?0.f:.0001220703125f,0,0);
        MatrixIdentity(a->dir);MatrixIdentity(b->dir);a->velo=Vector(0,0,10);b->velo=Vector(0,0,-3);
        assert(overlapping());HandleCarCarCollision(a,b);assert(!overlapping());
        assert(std::isfinite(~a->velo)&&std::isfinite(~b->velo)&&sqr(a->pos-b->pos)>1);
    }
}
int fullLap(const char* name,bool fullSimulation,int laps,bool trace,const char* map="city2.mapinfo",bool reverse=false){
    PortableStartVehicle(name,map,12345,laps,nullptr,!fullSimulation,reverse);
    auto* car=PortableVehicle();auto& p=physics();if(fullSimulation)car->controlType=kControlTypeNone;
    float largestStep=0;int lastGate=p.checkPoint,passes=0;
    for(int tick=0;tick<75*180*laps&&!PortableVehicleRace().finished;tick++){
        if(fullSimulation){
            // Test-only controller: original AI generates bounded control values
            // before a tick. None bypasses user-input overwrite, NOT car physics:
            // CarPhysicsEntity selects the full simulation for this control type.
            // Conservative test-only throttle/speed limits avoid treating an AI
            // tuned for assisted physics as a human full-simulation benchmark.
            ControlEntityAIInput(car);p.throttle=std::clamp(p.throttle,0.f,.65f);
            if((~car->velo)>20){p.throttle=0;p.brake=1;}
            p.steering=std::clamp(p.steering,-1.f,1.f);p.clutch=std::clamp(p.clutch,0.f,1.f);
        }
        auto before=car->pos;PortableVehicleTick();largestStep=std::max(largestStep,~(car->pos-before));
        assert(car->pos.y>-5&&car->pos.y<65&&(~car->velo)<100);
        if(p.checkPoint!=lastGate){assert(p.checkPoint==(lastGate+1)%kNumCheckPoints);lastGate=p.checkPoint;passes++;}
    }
    auto r=PortableVehicleRace();
    if(passes!=laps*kNumCheckPoints+1||PortableRoadRecoveryCount()||largestStep>=2)std::fprintf(stderr,"Lap diagnostics %s sim%d laps%d passes%d recoveries%u largestStep%g\n",name,fullSimulation,laps,passes,PortableRoadRecoveryCount(),largestStep);
    assert(r.finished&&r.completed==laps&&r.last>0&&r.best>0&&r.winner==0);
    assert(passes==laps*kNumCheckPoints+1&&PortableRoadRecoveryCount()==0&&largestStep<2);
    assert(!PortableRecordLapFrames(1)); // AI and test-controller laps are not human PBs.
    int finish=p.finishTime;auto pos=car->pos;int frame=gFrameCount;
    for(int i=0;i<100;i++)PortableVehicleTick();assert(frame==gFrameCount&&sqr(car->pos-pos)==0);
    if(trace)std::printf("LAP|%s-%s-%s-%s-%d|%d|%.9g|%.9g|%.9g|%u\n",map,reverse?"reverse":"normal",name,fullSimulation?"simulation":"original-ai",laps,finish,r.elapsed,r.last,largestStep,PortableRoadRecoveryCount());
    return finish;
}
void directionSetupAndRules(){
    for(auto map:{"city2.mapinfo","highspeed.mapinfo"}){
        PortableStartVehicle("500gt.car",map,12345,1,"mini.car");
        auto forward=*MatrixGetZVector(PortableVehicle()->dir);auto origin=gMapInfo->startPos;
        auto normal0=PortableRaceCar(0)->pos,normal1=PortableRaceCar(1)->pos;
        assert(!gGameInfo->reverse&&!PortableVehicleRace().reverse&&!overlapping());
        PortableStartVehicle("500gt.car",map,12345,1,"mini.car",false,true);
        assert(gGameInfo->reverse&&PortableVehicleRace().reverse&&!overlapping());
        {
            auto* previousMap=gMapInfo;auto* previousCar=PortableVehicle();
            auto* target=static_cast<tMapInfo*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>(std::string(map)=="city2.mapinfo"?"highspeed.mapinfo":"city2.mapinfo")),kParserTypeMapInfoDesc,sizeof(tMapInfo)));
            auto road=target->road;target->road=FileGetReference(const_cast<char*>("500gt.car"));bool failed=false;
            try{PortableOpenRoadWorld(std::string(map)=="city2.mapinfo"?"highspeed.mapinfo":"city2.mapinfo","daylight.env");}catch(...){failed=true;}
            target->road=road;
            assert(failed&&gMapInfo==previousMap&&PortableVehicle()==previousCar&&gGameInfo->reverse&&PortableVehicleRace().reverse);
        }
        assert(forward**MatrixGetZVector(PortableVehicle()->dir)<-.9999f);
        assert(sqr(PortableRaceCar(0)->pos+normal0-origin*2)<1e-8f);
        assert(sqr(PortableRaceCar(1)->pos+normal1-origin*2)<1e-8f);
        float span=PortableRoadData(gMapInfo->road)->roadSize-3;
        float expected=gCheckPoints[0].index-span/kNumCheckPoints;if(expected<0)expected+=span;
        assert(std::abs(gCheckPoints[1].index-expected)<1e-5f);
        // Controlled reverse-rule fixture, separate from the physical laps.
        auto& p=physics();gFrameCount=400;
        p.position=gCheckPoints[10].index;LapCheck();assert(p.checkPoint==0&&!p.lapCount);
        p.position=gCheckPoints[0].index-.01f;
        for(int wrongLap:{-1,-2}){p.lap=wrongLap;LapCheck();assert(!p.lapCount&&p.checkPoint==0);}
        p.lap=0;LapCheck();assert(p.lapCount==1&&p.checkPoint==1);
        for(int gate=1;gate<kNumCheckPoints;gate++){
            gFrameCount+=75;p.lap=1;p.position=gCheckPoints[gate].index-.01f;
            LapCheck();assert(p.checkPoint==(gate+1)%kNumCheckPoints);
        }
        assert(!p.finishTime);gFrameCount+=75;p.position=gCheckPoints[0].index-.01f;LapCheck();
        assert(p.finishTime==5200&&p.lapCount==2);PortableVehicleTick();
        auto r=PortableVehicleRace();assert(r.finished&&r.reverse&&r.last==64&&r.completed==1);
        int frame=gFrameCount;for(int tick=0;tick<75;tick++)PortableVehicleTick();assert(frame==gFrameCount);
        PortableStartVehicle("500gt.car",map);assert(!gGameInfo->reverse&&!PortableVehicleRace().reverse&&gFrameCount==0);
    }
    // Requested reverse is relative to each map's stock direction. Inject only
    // a parsed test flag; restore it before returning (raw payload is untouched).
    auto* def=static_cast<tMapInfo*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>("city2.mapinfo")),kParserTypeMapInfoDesc,sizeof(tMapInfo)));
    int original=def->reverse;def->reverse=1;
    PortableStartVehicle("500gt.car");assert(gGameInfo->reverse&&!PortableVehicleRace().reverse);
    PortableStartVehicle("500gt.car","city2.mapinfo",12345,1,nullptr,false,true);
    assert(!gGameInfo->reverse&&PortableVehicleRace().reverse);def->reverse=original;
    PortableStartVehicle("500gt.car");assert(!gGameInfo->reverse&&!PortableVehicleRace().reverse);
}
void switchingWorlds(){
    std::array<float,6> baseline{};
    for(int round=0;round<6;round++){
        const char* map=round%2?"highspeed.mapinfo":"city2.mapinfo";
        PortableStartVehicle("500gt.car",map,12345,1,"mini.car");
        assert(std::string(FileGetName(gGameInfo->map))==map&&gGameInfo->numPlayers==2);
        if(round==0){
            // Mirror the browser's open-before-stop transaction: failure after
            // world globals change must restore the live, paused old session.
            auto* previousMap=gMapInfo;auto* previousCar=PortableVehicle();
            auto* target=static_cast<tMapInfo*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>("highspeed.mapinfo")),kParserTypeMapInfoDesc,sizeof(tMapInfo)));
            auto road=target->road;target->road=FileGetReference(const_cast<char*>("500gt.car"));bool failed=false;
            try{PortableOpenRoadWorld("highspeed.mapinfo","daylight.env");}catch(...){failed=true;}
            target->road=road;
            assert(failed&&gMapInfo==previousMap&&PortableVehicle()==previousCar&&gGameInfo->numPlayers==2&&std::string(FileGetName(gGameInfo->map))==map);
        }
        assert(physics().lapCount==0&&!physics().finishTime&&physics().checkPoint==0&&gFrameCount==0);
        for(const auto& cp:gCheckPoints)for(const auto& pass:cp.passTimes)assert(!pass.setBy&&!pass.hit);
        for(int tick=0;tick<600;tick++){PortableSetVehicleInput({tick>=375});PortableVehicleTick();}
        auto value=sample();
        if(round==0)std::copy(value.begin(),value.begin()+6,baseline.begin());
        else if(round%2==0)for(int i=0;i<6;i++)assert(value[i]==baseline[i]);
        assert(!PortableVehicleRace().finished&&PortablePlayerCount()==2);
    }
}
void twoAIDuel(bool reverse=false){
    PortableStartVehicle("500gt.car","city2.mapinfo",12345,1,"500gt.car",true,reverse);
    for(int tick=0;tick<75*180&&!PortableVehicleRace().finished;tick++)PortableVehicleTick();
    auto r=PortableVehicleRace();assert(r.finished&&r.players==2&&r.completed==1&&(r.position==1||r.position==2));
    assert(r.winner==0||r.winner==1);
    bool failed=false;try{PortableStartVehicle("500gt.car","city2.mapinfo",12345,1,"missing.car");}catch(...){failed=true;}
    assert(failed&&!PortableVehicle()&&!gFirstEntity&&!gCarEntities[0]&&!gCarEntities[1]);
}
void opponentFinishesFirst(){
    PortableStartVehicle("mini.car","city2.mapinfo",12345,1,"500gt.car");
    for(int tick=0;tick<75*180&&!physics(1).finishTime;tick++)PortableVehicleTick();
    assert(physics(1).finishTime&&gRaceFinished&&!PortableVehicleRace().finished&&PortableVehicleRace().winner==1);
    int frame=gFrameCount;for(int tick=0;tick<150;tick++)PortableVehicleTick();assert(gFrameCount==frame+150);
    // Controlled rule fixture: the player can still finish after the winner.
    auto& p=physics();p.lap=0;p.checkPoint=0;p.lapCount=0;
    for(int cp=0;cp<kNumCheckPoints;cp++){gFrameCount+=75;p.position=gCheckPoints[cp].index+.01f;LapCheck();assert(p.checkPoint==(cp+1)%kNumCheckPoints);}
    gFrameCount+=75;p.lap=1;p.position=gCheckPoints[0].index+.01f;LapCheck();assert(p.finishTime>physics(1).finishTime);
    PortableVehicleTick();assert(PortableVehicleRace().finished&&PortableVehicleRace().position==2&&PortableVehicleRace().winner==1);
}
}
int main(int argc,char** argv){
    aiUnits();
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
        PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
        auto first=shortRun(argc>2);assert(first==shortRun(false));collisions(argc>2);
        for(auto name:{"500gt.car","mini.car","diablo.car"}){fullLap(name,false,1,argc>2);fullLap(name,true,1,argc>2);}
        int soak=fullLap("mini.car",true,3,argc>2);assert(soak==fullLap("mini.car",true,3,false));
        fullLap("500gt.car",false,1,argc>2,"highspeed.mapinfo");
        fullLap("mini.car",true,1,argc>2,"highspeed.mapinfo");
        for(auto map:{"city2.mapinfo","highspeed.mapinfo"}){
            fullLap("500gt.car",false,1,argc>2,map,true);
            fullLap("mini.car",true,1,argc>2,map,true);
        }
        int reverseSoak=fullLap("mini.car",true,3,argc>2,"city2.mapinfo",true);
        assert(reverseSoak==fullLap("mini.car",true,3,false,"city2.mapinfo",true));
        directionSetupAndRules();switchingWorlds();opponentFinishesFirst();twoAIDuel();twoAIDuel(true);PortableUnmountAssets();assert(!gFirstEntity&&!gCarEntities[0]&&!gCarEntities[1]);
    }
    std::puts("PASS: original AI controls/physics, two-car repeatability/impacts, coincident-center separation, 3-car full physical laps, multi-minute three-lap reset soak, reverse grids/gates/default-direction composition, opponent-first finish lifecycle");
}
