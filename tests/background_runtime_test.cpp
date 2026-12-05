#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "replay_runtime.h"
#include "camera_runtime.h"
#include "gameframe.h"
#include "controls.h"
#include "random.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include <cstdio>
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(data.data(),data.size());gFileErrorReporting=false;const char* others[]={"mini.car","500gt.car"};
 PortableStartGrid("mini.car","highspeed.mapinfo",12345,1,others,2,false,false,"daylight.env",2);assert(!PortableBackgroundAvailable());
 tVector3 poses[3];gFrameCount=100;for(int i=0;i<3;i++){poses[i]=PortableRaceCar(i)->pos;PortableRaceCar(i)->velo=Vector(0,0,10+i);}
 const auto before=*PortableVehicle();const auto physics=*(tCarPhysics*)PortableVehicle()->physics;auto rng=PortableRandomSave();float expected=RandomFl(0,1);PortableRandomRestore(rng);PortableSceneRecordFrame();assert(!std::memcmp(&before,PortableVehicle(),sizeof(before)));assert(!std::memcmp(&physics,PortableVehicle()->physics,sizeof(physics)));assert(RandomFl(0,1)==expected);
 gFrameCount=200;for(int i=0;i<3;i++)PortableRaceCar(i)->pos=poses[i]+Vector(0,0,20);PortableSceneRecordFrame();assert(PortableRememberBackground()&&PortableBackgroundAvailable()&&PortableBackgroundFrames()==200);
 PortableStopVehicle();assert(PortablePrepareBackground());assert(PortablePendingReplay().numPlayers==3&&PortablePendingReplay().arcade==2);
 PortableStartGrid("mini.car","highspeed.mapinfo",12345,1,others,2,false,false,"daylight.env",2);PortableReplayActivate();gFrameCount=100;PortableReplayPackets();for(int i=0;i<3;i++){assert(PortableRaceCar(i)->controlType==(i?kControlTypeAIInput:kControlTypeUserInput));assert(sqr(PortableRaceCar(i)->pos-poses[i])<1e-8f);}
 gFrameCount=200;PortableReplayPackets();for(int i=0;i<3;i++)assert(sqr(PortableRaceCar(i)->pos-poses[i]-Vector(0,0,20))<1e-8f);assert(!PortableRememberBackground());assert(!PortableRecordLapFrames(1));PortableCameraStartReplay();for(int n=0;n<500;n++)PortableVehicleTick();assert(PortableReplayActive()&&gGameInfo->numPlayers==3&&gGameInfo->arcade==2);assert(gFrameCount<201);
 PortableStopVehicle();assert(PortableBackgroundAvailable());PortableClearBackground();assert(!PortableBackgroundAvailable());PortableUnmountAssets();std::puts("PASS: read-only/RNG-isolated scene capture, actual recorded multi-car poses, retained last-race lifecycle, Turbo playback/loop with no AI/PB credit and background clear");
}
