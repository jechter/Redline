#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "fixed_step.h"
#include "effects_runtime.h"
#include "tracks.h"
#include "collision.h"
#include "particles.h"
#include "environment.h"
#include "gameframe.h"
#include "random.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
float CalcLongitudinalForce(float,float);
float CalcLateralForce(float,float);
namespace {
using Snapshot=std::array<float,12>;
Snapshot sample(){auto* e=PortableVehicle();auto* p=static_cast<tCarPhysics*>(e->physics);return {e->pos.x,e->pos.y,e->pos.z,e->velo.x,e->velo.y,e->velo.z,p->rpm,float(p->gear),p->wheels[0].suspension,p->wheels[2].angularVelo,p->throttle,p->brake};}
std::vector<Snapshot> run(const char* car,bool trace,bool queryRoad=false){
    PortableStartVehicle(car);assert(gEnvironment->gravity>9&&gEnvironment->airDensity>1);
    std::vector<Snapshot> result;float peak=0;
    for(int i=0;i<1125;i++){
        VehicleInput input;input.throttle=i>=375&&i<975;input.brake=i>=975;
        PortableSetVehicleInput(input);PortableVehicleTick();
        if(queryRoad){auto* actor=PortableVehicle();int original=actor->lastRoadIndex;for(float x:{-1.f,0.f,1.f})for(float z:{-2.f,0.f,2.f}){int local=original;tVector3 normal{};GetGroundOffset(actor->pos+Vector(x,0,z),&local,&normal,nullptr);}assert(actor->lastRoadIndex==original);}
        auto* e=PortableVehicle();auto* p=static_cast<tCarPhysics*>(e->physics);
        assert(p->car.numWheels==4);for(auto n:sample())assert(std::isfinite(n));
        if(i==374){assert(p->onGround);assert((~e->velo)<.1f);}
        if(i==974){peak=~e->velo;assert(peak>10);}
        if(i==1124)assert((~e->velo)<peak*.8f);
        if(i%75==74){
            auto s=sample();result.push_back(s);
            if(trace){std::printf("VEHICLE|%s|%d",car,i);for(auto v:s)std::printf("|%.9g",v);std::putchar('\n');}
        }
    }
    assert(gFrameCount==1125);return result;
}
}
int main(int argc,char** argv){
    for(int rate:{30,60,120,144}){redline::FixedStepClock clock;int ticks=0;for(int f=0;f<rate*10;f++)clock.advance(1.0/rate,[&]{++ticks;});assert(ticks==750);}
    redline::FixedStepClock clock;int ticks=0;assert(clock.advance(10,[&]{++ticks;})<=8&&ticks<=8);assert(clock.droppedSeconds()>9);
    clock.suspend();assert(clock.advance(0,[&]{++ticks;})==0);
    assert(clock.advance(NAN,[&]{++ticks;})==0&&clock.advance(-1,[&]{++ticks;})==0);
    assert(CalcLongitudinalForce(0,.1f)==0&&CalcLateralForce(0,.1f)==0);
    for(float load:{100.f,1000.f,4000.f,10000.f})for(float slip:{-1.f,-.1f,0.f,.1f,1.f})assert(std::isfinite(CalcLongitudinalForce(load,slip))&&std::isfinite(CalcLateralForce(load,slip)));
    RandomSeed(123);std::array<int,100> numbers;for(auto& n:numbers)n=RandomInt(0,10000000);
    RandomSeed(123);for(auto n:numbers)assert(RandomInt(0,10000000)==n);
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
        PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
        for(auto car:{"500gt.car","mini.car","diablo.car"}){
            auto first=run(car,argc>2);auto second=run(car,false);assert(first==second);
            PortableStartVehicle(car);VehicleInput input;input.throttle=true;
            for(int i=0;i<650;i++){input.left=i>500;PortableSetVehicleInput(input);PortableVehicleTick();}
            assert(std::abs(static_cast<tCarPhysics*>(PortableVehicle()->physics)->steering)>.1f);
        }
        // Cosmetic emission and disabling it cannot perturb gameplay state or RNG.
        PortableParticlesEnable(true);PortableTracksEnable(true);auto withEffects=run("500gt.car",false);int randomWith=RandomInt(0,10000000);
        PortableParticlesEnable(false);PortableTracksEnable(false);auto withoutEffects=run("500gt.car",false,true);assert(withEffects==withoutEffects);assert(RandomInt(0,10000000)==randomWith);
        assert(PortableParticles().empty()&&PortableTracks().empty());PortableParticlesEnable(true);PortableTracksEnable(true);
        tParticlesDef def{};ParticlesInitDef(&def);def.maxLife=1;def.maxSpread=def.maxVelo=0;def.xSize=def.ySize=1;def.a=1;
        PortableParticlesReset(123);ParticlesCreate(5,Vector(0,0,0),Vector(1,0,0),&def);auto particles=PortableParticles();assert(particles.size()==5);
        ParticlesProcess();for(const auto& p:PortableParticles())assert(p.pos.x>0&&p.a>=0&&p.a<=1);
        PortableParticlesReset(123);ParticlesCreate(5,Vector(0,0,0),Vector(1,0,0),&def);assert(PortableParticles().size()==particles.size());
        for(size_t i=0;i<particles.size();i++)assert(PortableParticles()[i].a==particles[i].a);
        for(int i=0;i<80;i++)ParticlesProcess();assert(PortableParticles().empty());
        for(int i=0;i<100;i++)ParticlesCreate(10000,Vector(0,0,0),Vector(0,0,0),&def);assert(PortableParticles().size()<=4096);
        PortableParticlesEnable(false);assert(PortableParticles().empty());PortableParticlesEnable(true);
        PortableClearSoundEvents();for(int i=0;i<100;i++)PortableSoundEvent(1,1,0);assert(PortableSoundEvents().size()<=64);PortableClearSoundEvents();assert(PortableSoundEvents().empty());
        // Presentation cadence cannot change a deterministic tick-input sequence.
        auto baseline=run("500gt.car",false).back();
        for(int rate:{30,60,120,144}){
            PortableStartVehicle("500gt.car");redline::FixedStepClock display;
            for(int f=0;f<rate*15;f++)display.advance(1.0/rate,[]{int i=gFrameCount;PortableSetVehicleInput({i>=375&&i<975,i>=975,false,false,false});PortableVehicleTick();});
            assert(gFrameCount==1125&&sample()==baseline);
        }
        PortableStopVehicle();assert(PortableTracks().empty());assert(PortableVehicle()==nullptr);PortableUnmountAssets();
    }
    std::puts("PASS: original tire/car/control/ground-collision physics, repeatable seeds, throttle/brake/steer, fixed 75 Hz cadence");
}
