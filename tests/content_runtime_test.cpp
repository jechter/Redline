#include "runtime_assets.h"
#include "vehicle_runtime.h"
#include "fileio.h"
#include "gameinitexit.h"
#include "environment.h"
#include "roads.h"
#include "gameframe.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <cstdio>
void LapCheck();
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
 std::vector<std::string> cars,maps,envs;for(int i=0;i<gFileTableSize;i++){std::string ext=FileGetExtension(i);if(ext==".car")cars.push_back(FileGetName(i));if(ext==".mapinfo")maps.push_back(FileGetName(i));if(ext==".env")envs.push_back(FileGetName(i));}
 assert(cars.size()==19&&maps.size()==19&&envs.size()==4);
 for(const auto& car:cars){PortableValidateVehicleDefinition(car.c_str());PortableStartVehicle(car.c_str());PortableSetVehicleInput({true});for(int i=0;i<750;i++)PortableVehicleTick();auto* p=static_cast<tCarPhysics*>(PortableVehicle()->physics);assert(p->car.numWheels>=4&&p->car.numWheels<=6);assert(gFrameCount==750);PortableStopVehicle();}
 for(const auto& map:maps)for(const auto& env:envs)for(bool reverse:{false,true}){PortableStartVehicle("mini.car",map.c_str(),12345,3,nullptr,false,reverse,env.c_str());assert(gGameInfo->numLaps==(gMapInfo->loop?3:1));assert(gEnvironment&&gSurfaceTypes);PortableSetVehicleInput({true});for(int i=0;i<525;i++)PortableVehicleTick();assert(gFrameCount==525);PortableStopVehicle();}
 // Full physical acceptance on the six visible original race courses (no teleports).
 for(const auto& map:maps){auto* info=static_cast<tMapInfo*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>(map.c_str())),kParserTypeMapInfoDesc,sizeof(tMapInfo)));if(info->hideMap)continue;
  PortableStartVehicle("mini.car",map.c_str(),12345,1,nullptr,true);
  for(int tick=0;tick<75*360&&!PortableVehicleRace().finished;tick++)PortableVehicleTick();
  auto race=PortableVehicleRace();std::fprintf(stderr,"Course %s: finished=%d elapsed=%g\n",map.c_str(),race.finished,race.elapsed);assert(race.finished&&race.completed==1);PortableStopVehicle();
 }
 for(bool reverse:{false,true}){PortableStartVehicle("mini.car","quarter.mapinfo",12345,1,nullptr,true,reverse);for(int i=0;i<75*180&&!PortableVehicleRace().finished;i++)PortableVehicleTick();auto r=PortableVehicleRace();std::fprintf(stderr,"Quarter reverse%d finished%d elapsed%g\n",reverse,r.finished,r.elapsed);assert(r.finished&&r.completed==1);PortableStopVehicle();}
 // Controlled rule fixture, not a physical driving/finish benchmark.
 PortableStartVehicle("mini.car","accelbrake.mapinfo",12345,1);auto* entity=PortableVehicle();auto* phys=static_cast<tCarPhysics*>(entity->physics);assert(gMapInfo->needsToStop);gFrameCount=1000;phys->lapCount=1;phys->checkPoint=kNumCheckPoints-1;phys->position=gCheckPoints[kNumCheckPoints-1].index+.01f;phys->lapTimes[0]=375;entity->velo=Vector(0,0,2);LapCheck();assert(phys->checkPoint==kNumCheckPoints-1&&!phys->finishTime);entity->velo=Vector(0,0,0);LapCheck();assert(phys->finishTime==1000);PortableStopVehicle();
 PortableStartVehicle("mini.car","snow.mapinfo",12345,1,nullptr,false,false,"rain.env");auto* snow=static_cast<tEnvironment*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>("snow.senv")),kParserTypeEnvironmentDesc,sizeof(tEnvironment)));assert(gEnvironment==snow);PortableStopVehicle();PortableUnmountAssets();assert(!gEnvironment&&!gMapEnv&&!gMapInfo);
 std::puts("PASS: all 19 original cars (6-wheel and original magic physics), 19 maps x 4 environments x both directions, non-loop single-stage target, snow alternate environment and fixed 75 Hz finite-state runs");
}
