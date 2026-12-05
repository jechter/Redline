#include "replay_runtime.h"
#include "runtime_assets.h"
#include "vehicle_runtime.h"
#include "gameframe.h"
#include "challenges.h"
#include "fileio.h"
#include "log.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
#include <cstdio>
#include <cstring>
#include "config.h"
#include "random.h"
#include <array>
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
 auto* list=static_cast<tChallengeList*>(FileGetParsedDataPtr(FileGetReference(kChallengeListFileName),kParserTypeChallengeList,sizeof(tChallengeList)));
 for(int i=0;i<list->numChallenges;i++){auto info=PortableLoadReplay(list->challenges[i].replay);auto* map=static_cast<tMapInfo*>(FileGetParsedDataPtr(info.map,kParserTypeMapInfoDesc,sizeof(tMapInfo)));PortableStartVehicle(FileGetName(info.playerCars[0]),FileGetName(info.map),12345,info.numLaps,nullptr,false,bool(info.reverse)^bool(map->reverse),FileGetName(info.environment));PortableReplayActivate();for(int tick=0;tick<450;tick++)PortableVehicleTick();assert(gReplay&&PortableReplayActive());assert(PortableRecordLapFrames(1)==0);auto* e=PortableVehicle();std::printf("Demo %d id%d frame%d pos %.3f %.3f %.3f\n",i,e->id,gFrameCount,e->pos.x,e->pos.y,e->pos.z);int end=gReplayOldFrameCount;bool looped=false;for(int tick=450;tick<end+3;tick++){int previous=gFrameCount;PortableVehicleTick();if(gFrameCount<previous){looped=true;break;}}assert(PortableReplayActive()&&looped);PortableStopVehicle();}
 // Controlled lap boundary fixture: capture actual moving human state, commit it
 // through the original best-lap hook, then roundtrip the original packet format.
 PortableStartVehicle("mini.car","highspeed.mapinfo",12345,-1);auto* p=static_cast<tCarPhysics*>(PortableVehicle()->physics);p->lapCount=1;gCurrentLapStart=375;gFrameCount=375;PortableSetVehicleInput({true});for(int n=0;n<600;n++)PortableVehicleTick();gBestLapTime=600;LogToGhostLog();assert(PortableGhostSize()>1480&&PortableGhostFrames()==600);std::vector<uint8_t> clip(PortableGhostBytes(),PortableGhostBytes()+PortableGhostSize());assert(PortableImportGhost(clip.data(),clip.size()));p->lapCount=2;gCurrentLapStart=gFrameCount;LogReset();for(int n=0;n<30;n++)PortableVehicleTick();assert(PortableGhost());assert(PortableGhost()->id==-1);assert(PortablePlayerCount()==1);
 if(argc>2){std::ofstream out(argv[2],std::ios::binary);assert(out.good());out.write(reinterpret_cast<const char*>(clip.data()),clip.size());}
 auto run=[&](bool enabled){PortableStartVehicle("mini.car","highspeed.mapinfo",12345,-1);assert(PortableImportGhost(clip.data(),clip.size()));gConfig->noGhost=!enabled;auto* human=PortableVehicle();auto* phys=static_cast<tCarPhysics*>(human->physics);phys->lapCount=1;gCurrentLapStart=375;gFrameCount=375;PortableSetVehicleInput({true});for(int n=0;n<150;n++)PortableVehicleTick();return std::array<float,7>{human->pos.x,human->pos.y,human->pos.z,human->velo.x,human->velo.y,human->velo.z,RandomFl(0,1)};};
 auto without=run(false),with=run(true);assert(without==with);assert(PortableGhost());
 auto bad=clip;bad.resize(1400);bool rejected=false;try{PortableImportGhost(bad.data(),bad.size());}catch(...){rejected=true;}assert(rejected);assert(PortableGhostFrames()==600);
 for(int kind=0;kind<5;kind++){auto broken=clip;switch(kind){case 0:broken[2]=2;break;case 1:std::fill(broken.begin()+328,broken.begin()+360,'x');break;case 2:broken[1480]=255;break;case 3:broken[1492]=127;break;case 4:{unsigned count=(unsigned(broken[1480])<<24)|(unsigned(broken[1481])<<16)|(unsigned(broken[1482])<<8)|broken[1483];auto pos=1492+count*8+4;broken[pos]=127;broken[pos+1]=192;broken[pos+2]=broken[pos+3]=0;}break;}rejected=false;try{PortableImportGhost(broken.data(),broken.size());}catch(...){rejected=true;}assert(rejected&&PortableGhostFrames()==600);}
PortableStopVehicle();PortableUnmountAssets();std::puts("PASS: all 12 original demonstration headers/packets, original replay stepping, PB exclusion, bounded personal ghost recording/roundtrip/appearance and malformed-file preservation");
}
