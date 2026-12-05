#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "menu_runtime.h"
#include "effects_runtime.h"
#include "gameframe.h"
#include "environment.h"
#include "challenges.h"
#include "config.h"
#include "controls.h"
#include "fileio.h"
#include "ui_draw.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <cstdio>
void CheckPointPass(tGameEntity*);void RunChallenge(tChallenge*,int);
namespace {double now=0;bool finished=false;int fixtureFrames=375+18*75;bool fixtureDQ=false;double clockNow(){return now;}
void challengeTick(){using namespace redline;now+=.016;const auto& q=menus::Pending();if(q.kind){assert(q.kind==1||q.kind==2);if(q.kind==2){menus::Acknowledge(q.id,true);return;}assert(q.laps==1&&q.opponent==-1);PortableStartVehicle(menus::Cars()[q.car].c_str(),menus::Maps()[q.track].c_str(),12345,1,nullptr,false,q.reverse,menus::Environments()[q.environment].c_str());menus::ApplyRaceOptions();assert(gGameInfo->goldTime==18&&gGameInfo->maxTime>19);menus::Acknowledge(q.id,true);return;}
 if(menus::InRace()){auto* p=static_cast<tCarPhysics*>(PortableVehicle()->physics);p->lapCount=fixtureFrames>0?2:1;p->finishTime=p->lapTimes[1]=fixtureFrames;gFrameCount=std::max(600,fixtureFrames);gDisqualified=fixtureDQ;menus::CaptureRace();PortableStopVehicle();menus::RaceEnded();finished=true;return;}
 // Confirm any original unlocked-car showcase; this is a controlled rule fixture.
 menus::Inject(kInterfaceKeyEnter,0,true);
}
}
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
 // Exercise unlimited lap bookkeeping beyond the finite-race array bound without
 // simulating dozens of laps; original checkpoint logic is called directly.
 PortableStartVehicle("mini.car","highspeed.mapinfo",12345,-1);auto* p=static_cast<tCarPhysics*>(PortableVehicle()->physics);assert(gGameInfo->numLaps==-1);p->checkPoint=0;gFrameCount=400;CheckPointPass(PortableVehicle());
 for(int lap=1;lap<60;lap++){p->checkPoint=0;gFrameCount+=750;CheckPointPass(PortableVehicle());auto r=PortableVehicleRace();assert(!r.finished&&r.target==-1&&r.completed==lap&&gLastLapTime==750);assert(PortableRecordLapFrames(lap)==750);}
 assert(gBestLapTime==750);gDisqualified=1;assert(PortableRecordLapFrames(59)==0);PortableStopVehicle();
 std::vector<std::string> cars,maps,envs;for(int i=0;i<gFileTableSize;i++){std::string ext=FileGetExtension(i);if(ext==".car")cars.push_back(FileGetName(i));if(ext==".mapinfo")maps.push_back(FileGetName(i));if(ext==".env")envs.push_back(FileGetName(i));}
 redline::menus::Catalog(cars,maps);redline::menus::EnvironmentCatalog(envs);redline::menus::Init();redline::menus::SetClock(clockNow);redline::menus::SetYield(challengeTick);auto* list=static_cast<tChallengeList*>(FileGetParsedDataPtr(FileGetReference(kChallengeListFileName),kParserTypeChallengeList,sizeof(tChallengeList)));assert(list->numChallenges==12);RunChallenge(list->challenges,0);assert(finished);auto* progress=redline::menus::Progress();assert((progress[0]&3)==3&&progress[1]==18*75);assert(HasChallengeRequirements(list->challenges[1].requirements,progress[0]));
 int saved[33];std::copy(progress,progress+33,saved);
 struct Case{int frames;bool dq;int medal,record;};
 for(auto c:{Case{375+1455,false,1,1455},Case{375+1380,false,2,1380},Case{375+1500,false,0,1500},Case{0,false,0,0},Case{1725,true,0,0}}){redline::menus::Init();fixtureFrames=c.frames;fixtureDQ=c.dq;RunChallenge(list->challenges,0);assert((redline::menus::Progress()[0]&3)==c.medal);assert(redline::menus::Progress()[1]==c.record);}
 redline::menus::Init();assert(redline::menus::RestoreProgress(saved,33));assert(redline::menus::Progress()[1]==18*75);saved[32]=-1;assert(!redline::menus::RestoreProgress(saved,33));saved[32]=0;saved[0]=1<<30;assert(!redline::menus::RestoreProgress(saved,33));PortableUnmountAssets();
 std::puts("PASS: original unlimited checkpoint bookkeeping beyond finite-lap bounds, exact local lap frames/DQ exclusion, controlled original challenge medal tiers/late/DQ/abort rules and unlock, progress roundtrip and malformed-data rejection");
}
