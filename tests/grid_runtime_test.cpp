#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "gameinitexit.h"
#include "controls.h"
#include "config.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <iterator>
#include <vector>
#include <cstdio>
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(data.data(),data.size());gFileErrorReporting=false;
 const char* opponents[]={"mini.car","500gt.car","diablo.car","mini.car","mini.car","mini.car","mini.car","mini.car","mini.car","mini.car","mini.car"};
 for(int count:{2,5,11})for(bool reverse:{false,true}){
  PortableStartGrid("mini.car","highspeed.mapinfo",12345,1,opponents,count,false,reverse);assert(PortablePlayerCount()==count+1);assert(!PortableRaceCar(count+1));std::vector<tVector3> starts;
  for(int i=0;i<=count;i++){auto* car=PortableRaceCar(i);assert(car);assert(car->controlType==(i?kControlTypeAIInput:kControlTypeUserInput));for(auto p:starts)assert(sqr(p-car->pos)>1);starts.push_back(car->pos);}
  for(int frame=0;frame<1125;frame++)PortableVehicleTick();
  for(int i=1;i<=count;i++){auto* car=PortableRaceCar(i);assert(sqr(car->pos-starts[i])>25);assert(std::isfinite(car->pos.x)&&std::isfinite(car->pos.z));auto race=PortableVehicleRace(i);assert(race.players==count+1&&race.position>=1&&race.position<=count+1);}
  // Controlled finished ordering exercises every slot, including the last AI.
  for(int i=0;i<=count;i++)static_cast<tCarPhysics*>(PortableRaceCar(i)->physics)->finishTime=1000+i;
  for(int i=0;i<=count;i++){auto race=PortableVehicleRace(i);assert(race.finished&&race.position==i+1&&race.winner==0);}
  assert(PortableRecordLapFrames(1)==0);PortableStopVehicle();assert(PortablePlayerCount()==0);
 }
 PortableStartGrid("mini.car","highspeed.mapinfo",12345,1,opponents,11,true,false);
 int frames=0;bool all=false;for(;frames<75*180;frames++){PortableVehicleTick();all=true;for(int i=0;i<12;i++)all&=PortableVehicleRace(i).finished;if(all)break;}if(!all)for(int i=0;i<12;i++){auto r=PortableVehicleRace(i);auto* p=(tCarPhysics*)PortableRaceCar(i)->physics;std::fprintf(stderr,"AI %d lap %d count%d cp%d pos%.1f speed%.1f fin%d\n",i,p->lap,p->lapCount,r.checkPoint,p->position,(~PortableRaceCar(i)->velo)*3.6f,int(r.finished));}assert(all);std::printf("12-car AI field completed a real original-physics lap in %d ticks\n",frames);PortableStopVehicle();
 bool rejected=false;try{PortableStartGrid("mini.car","highspeed.mapinfo",1,1,opponents,12);}catch(...){rejected=true;}assert(rejected&&!PortableVehicle());
 rejected=false;try{PortableStartGrid("mini.car","highspeed.mapinfo",1,-1,opponents,2);}catch(...){rejected=true;}assert(rejected&&!PortableVehicle());
 PortableStartVehicle("mini.car","highspeed.mapinfo",12345,1,"mini.car");assert(PortablePlayerCount()==2);PortableStopVehicle();PortableUnmountAssets();std::puts("PASS: original 3/6/12-car grids, mixed AI cars, forward/reverse placement and live motion, full-field results ordering, bounds/Time Trial rejection and legacy two-car start");
}
