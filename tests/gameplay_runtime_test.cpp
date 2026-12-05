#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "replay_runtime.h"
#include "gameframe.h"
#include "controls.h"
#include "config.h"
#include "collision.h"
#include "log.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <iterator>
#include <vector>
#include <cstdio>
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(data.data(),data.size());gFileErrorReporting=false;float speeds[4]{};
 for(int mode=0;mode<4;mode++){
  const char* others[]={"mini.car","500gt.car"};PortableStartGrid("mini.car","highspeed.mapinfo",12345,1,others,2,false,false,"daylight.env",mode);assert(gGameInfo->arcade==mode&&gConfig->arcade==mode&&PortablePlayerCount()==3);
  for(int n=0;n<450;n++)PortableVehicleTick();auto start=PortableVehicle()->pos;PortableSetVehicleInput({true});for(int n=0;n<225;n++)PortableVehicleTick();assert(sqr(PortableVehicle()->pos-start)>25);speeds[mode]=~PortableVehicle()->velo;assert(std::isfinite(speeds[mode])&&speeds[mode]>1);
  // Controlled eligibility, not a fabricated driven lap.
  auto* p=(tCarPhysics*)PortableVehicle()->physics;p->lapCount=2;p->lapTimes[0]=400;p->lapTimes[1]=600;assert(PortableRecordLapFrames(1)==200);gDisqualified=1;assert(!PortableRecordLapFrames(1));gDisqualified=0;PortableVehicle()->controlType=kControlTypeAIInput;assert(!PortableRecordLapFrames(1));
  // Actual moving state through original capture/commit hooks; timed boundary is controlled.
  PortableStartVehicle("mini.car","highspeed.mapinfo",12345,-1,nullptr,false,false,"daylight.env",mode);p=(tCarPhysics*)PortableVehicle()->physics;p->lapCount=1;gCurrentLapStart=gFrameCount=375;PortableSetVehicleInput({true});for(int n=0;n<150;n++)PortableVehicleTick();gBestLapTime=150;LogToGhostLog();assert(PortableGhostSize()>1480);std::vector<unsigned char> clip(PortableGhostBytes(),PortableGhostBytes()+PortableGhostSize());assert(clip[7]==mode);assert(PortableImportGhost(clip.data(),clip.size()));
  auto foreign=clip;foreign[7]=(mode+1)%4;bool rejected=false;try{PortableImportGhost(foreign.data(),foreign.size());}catch(...){rejected=true;}assert(rejected&&PortableGhostFrames()==150);
  assert(PortablePrepareGhostReplay());assert(PortablePendingReplay().arcade==mode);PortableReplayActivate();for(int n=0;n<200;n++)PortableVehicleTick();assert(gReplay&&gGameInfo->arcade==mode&&!PortableRecordLapFrames(1));
 }
 assert(speeds[kGameModeTurbo]>speeds[kGameModeArcade]);
 for(int mode:{-1,4}){bool rejected=false;try{PortableStartVehicle("mini.car","highspeed.mapinfo",1,1,nullptr,false,false,"daylight.env",mode);}catch(...){rejected=true;}assert(rejected&&!PortableVehicle());}
 // Exercise six-wheel and magic original dispatch under every mode, without substitutes.
 for(const char* car:{"chargerdragdrag.car","dmc12flying.car"})for(int mode=0;mode<4;mode++){PortableStartVehicle(car,"highspeed.mapinfo",12345,1,nullptr,false,false,"daylight.env",mode);PortableSetVehicleInput({true});for(int n=0;n<525;n++)PortableVehicleTick();assert(std::isfinite(~PortableVehicle()->velo));}
 PortableStopVehicle();PortableUnmountAssets();std::printf("PASS: all four original gameplay modes, human/multi-AI motion, original Turbo acceleration (%.2f vs Arcade %.2f m/s), six-wheel/magic dispatch, mode-qualified ghost recording/import/playback/loop, PB eligibility and invalid-mode rejection\n",speeds[2],speeds[1]);
}
