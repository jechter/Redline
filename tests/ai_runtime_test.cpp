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
void HandleCarCarCollision(tGameEntity*,tGameEntity*);
int CheckBoxListCollision(tCollBox*,tCollBox*,int,int,tMatrix3,tMatrix3,tVector3,tVector3,tVector3*);
void LapCheck();
namespace {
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
int fullLap(const char* name,bool fullSimulation,int laps,bool trace,const char* map="city2.mapinfo"){
    PortableStartVehicle(name,map,12345,laps,nullptr,!fullSimulation);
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
    int finish=p.finishTime;auto pos=car->pos;int frame=gFrameCount;
    for(int i=0;i<100;i++)PortableVehicleTick();assert(frame==gFrameCount&&sqr(car->pos-pos)==0);
    if(trace)std::printf("LAP|%s-%s-%s-%d|%d|%.9g|%.9g|%.9g|%u\n",map,name,fullSimulation?"simulation":"original-ai",laps,finish,r.elapsed,r.last,largestStep,PortableRoadRecoveryCount());
    return finish;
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
void twoAIDuel(){
    PortableStartVehicle("500gt.car","city2.mapinfo",12345,1,"500gt.car",true);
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
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
        PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
        auto first=shortRun(argc>2);assert(first==shortRun(false));collisions(argc>2);
        for(auto name:{"500gt.car","mini.car","diablo.car"}){fullLap(name,false,1,argc>2);fullLap(name,true,1,argc>2);}
        int soak=fullLap("mini.car",true,3,argc>2);assert(soak==fullLap("mini.car",true,3,false));
        fullLap("500gt.car",false,1,argc>2,"highspeed.mapinfo");
        fullLap("mini.car",true,1,argc>2,"highspeed.mapinfo");
        switchingWorlds();opponentFinishesFirst();twoAIDuel();PortableUnmountAssets();assert(!gFirstEntity&&!gCarEntities[0]&&!gCarEntities[1]);
    }
    std::puts("PASS: original AI controls/physics, two-car repeatability/impacts, coincident-center separation, 3-car full physical laps, multi-minute three-lap reset soak, opponent-first finish lifecycle");
}
