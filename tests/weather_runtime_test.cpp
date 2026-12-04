#include "runtime_assets.h"
#include "vehicle_runtime.h"
#include "weather_runtime.h"
#include "effects_runtime.h"
#include "environment.h"
#include "gameframe.h"
#include "roads.h"
#include "collision.h"
#include "particles.h"
#include "random.h"
#include <cassert>
#include <array>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <algorithm>
extern float gCameraTunnel;
using Sample=std::array<float,7>;
Sample run(bool enabled){PortableStartVehicle("mini.car","city2.mapinfo",12345,1,nullptr,false,false,"rain.env");PortableParticlesEnable(enabled);PortableSetVehicleInput({true});for(int i=0;i<900;i++)PortableVehicleTick();auto* e=PortableVehicle();auto* p=static_cast<tCarPhysics*>(e->physics);if(enabled){assert(!PortableParticles().empty());assert(PortableParticles().size()<=4096);assert(p->lightFlags&kLightFlagDriveLight);}return {e->pos.x,e->pos.y,e->pos.z,e->velo.x,e->velo.y,e->velo.z,RandomFl(0,1)};}
int main(int argc,char** argv){
 // The flash envelope/corner colors must be deterministic and read-only.
 tEnvironment env{};auto* old=gEnvironment;gEnvironment=&env;env.flashIntensity=75;env.flashColor=Vector(.85,.9,1);gFrameCount=0;RandomSeed(7);float expected=RandomFl(0,1);RandomSeed(7);PortableWeatherReset(123);PortableWeatherTick();assert(PortableLightning());auto a=PortableLightningCorner(0),b=PortableLightningCorner(0);assert(a.x==b.x&&a.x>=0&&a.x<=.85f);assert(RandomFl(0,1)==expected);gFrameCount=11;assert(!PortableLightning());gEnvironment=old;
 if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
 auto without=run(false),with=run(true);assert(without==with); // exact physics AND gameplay RNG, not tolerance
 PortableStartVehicle("mini.car","snow.mapinfo",12345,1,nullptr,false,false,"rain.env");for(int i=0;i<600;i++)PortableVehicleTick();auto snow=PortableParticles();assert(std::count_if(snow.begin(),snow.end(),[](auto& p){return p.environmental&&!p.streak;})>200);assert(PortableScreenParticles().empty());
 PortableStartVehicle("mini.car","city2.mapinfo",12345,1,nullptr,false,false,"rain.env");auto* e=PortableVehicle();int index=e->lastRoadIndex,surface=-1;GetGroundOffset(e->pos,&index,nullptr,&surface);assert(surface>=0);int saved=gSurfaceTypes->types[surface].soundEcho;gSurfaceTypes->types[surface].soundEcho=1;for(int i=0;i<30;i++)ParticlesProcess();assert(gCameraTunnel==1);for(auto& p:PortableParticles())if(p.environmental)assert(p.a==0);gSurfaceTypes->types[surface].soundEcho=saved;
 // A controlled high-rate screen rain fixture exercises the original cap/cleanup.
 auto copy=*gEnvironment;copy.particlesAmount=75000;copy.screenParticlesEnable=1;gEnvironment=&copy;for(int i=0;i<100;i++)ParticlesProcess();assert(PortableParticles().size()<=4096);assert(PortableScreenParticles().size()==25);PortableParticlesEnable(false);assert(PortableParticles().empty()&&PortableScreenParticles().empty());PortableStopVehicle();PortableUnmountAssets();PortableParticlesEnable(true);
 std::puts("PASS: original rain/snow emission, crossed-quad metadata, tunnel fade, bounded screen drops/cleanup, deterministic 10-tick lightning, unchanged physics and gameplay RNG");
}
