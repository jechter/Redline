#include "menu_runtime.h"
#include "runtime_assets.h"
#include "ui_draw.h"
#include "controls.h"
#include "config.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <stdexcept>
namespace {
double now=0,nextInput=0;int stage=0,yields=0;bool raced=false,rejectRace=false;int cancelAt=0;
double clockNow(){return now;}
void key(int k){nextInput=now+.8;redline::menus::Inject(k,0,true);redline::menus::Inject(k,0,false);}
void tick(){
 using namespace redline;now+=.016;if(++yields>=6000){std::fprintf(stderr,"stage %d title %s sel %d\n",stage,menus::Title().c_str(),menus::Selection());assert(false);}const auto& q=menus::Pending();if((cancelAt==1&&menus::Title()=="Select Map")||(cancelAt==2&&q.kind==2)||(cancelAt==3&&menus::InRace())){menus::Stop();return;}if(q.kind){assert(q.kind==2||q.kind==1);if(q.kind==1){assert(q.car==1&&q.track==0&&q.laps==3&&q.opponent>=0&&FileGetReference(const_cast<char*>(menus::Cars()[q.opponent].c_str()))==gConfig->opponentCars[0]);}menus::Acknowledge(q.id,!(rejectRace&&q.kind==1));return;}
 if(menus::InRace()){raced=true;menus::RaceEnded();return;}
 if(now<nextInput)return;
 const auto t=menus::Title();int sel=menus::Selection();
 switch(stage){
 case 0:if(t.empty()){if(sel!=4)key(kInterfaceKeyDown);else{key(kInterfaceKeyEnter);stage++;}}break;
 case 1:if(t=="Options"){key(kInterfaceKeyEnter);stage++;}break;
 case 2:if(t=="Gameplay Options"){key(kInterfaceKeyRight);stage++;}break;
 case 3:if(menus::Preference(0)==1){key(kInterfaceKeyEsc);stage++;}break;
 case 4:if(t=="Options"){key(kInterfaceKeyEsc);stage++;}break;
 case 5:if(t.empty()){if(sel!=0)key(kInterfaceKeyUp);else{key(kInterfaceKeyEnter);stage++;}}break;
 case 6:if(t=="Select Map"){if(sel!=4)key(kInterfaceKeyDown);else{key(kInterfaceKeyEnter);stage++;}}break;
 case 7:if(t=="Select Gameplay Mode"){key(kInterfaceKeyEnter);stage++;}break;
 case 8:if(t=="Select Car"){key(kInterfaceKeyEnter);stage++;}break;
 case 9:if(t=="Select Opponents"){if(sel!=6)key(kInterfaceKeyDown);else{key(kInterfaceKeyEnter);stage++;}}break;
 case 10:if(raced&&t.empty()){if(sel!=6)key(kInterfaceKeyDown);else{key(kInterfaceKeyEnter);stage++;}}break;
 case 11:if(t=="Do you really want to quit?"){key(kInterfaceKeyEnter);stage++;}break;
 }
}
}
int main(int argc,char** argv){
 if(argc>1){std::ifstream in(argv[1],std::ios::binary);assert(in.good());std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)),{});PortableMountAssets(b.data(),b.size());gFileErrorReporting=false;
 redline::menus::Init();redline::menus::SetClock(clockNow);redline::menus::SetYield(tick);redline::menus::Run();assert(stage==12&&raced&&!redline::menus::Running());assert(redline::menus::Preference(0)==1);
 stage=0;yields=0;raced=false;rejectRace=true;nextInput=now+1;redline::menus::Init();bool failed=false;try{redline::menus::Run();}catch(const std::runtime_error&){failed=true;}assert(failed&&!redline::menus::Running());
 for(cancelAt=1;cancelAt<=3;cancelAt++){
  stage=0;yields=0;raced=false;rejectRace=false;nextInput=now+1;redline::menus::Reset();redline::menus::Init();redline::menus::Run();
  assert(!redline::menus::Running()&&!redline::menus::InRace()&&redline::menus::Pending().kind==0);
 }
 redline::menus::Reset();PortableUnmountAssets();}
 std::puts("PASS: original blocking main/options/map/mode/car/opponent flows via yielding scheduler, preference edit, race handoff/return, quit and cooperative cancellation at map, preview-request and race boundaries");
}
