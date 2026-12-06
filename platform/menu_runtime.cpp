// Browser service adapters for the ORIGINAL blocking menu flows. Yield is supplied
// by the host (Asyncify in browsers, a controlled scheduler in native tests).
#include "menu_runtime.h"
#include "ui_draw.h"
#include "runtime_assets.h"
#include "vehicle_runtime.h"
#include "config.h"
#include "controls.h"
#include "interface.h"
#include "carselection.h"
#include "gamesound.h"
#include "text.h"
#include "screen.h"
#include "environment.h"
#include "effects_runtime.h"
#include "writeout.h"
#include "gametime.h"
#include "gamemem.h"
#include "challenges.h"
#include "renderframe.h"
#include "screen.h"
#include "replay_runtime.h"
#include "gameframe.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <set>
#include <stdexcept>

extern int gSystemSuspended;
namespace redline::menus {
namespace {
tGameInfo raceInfo{};int raceResult=-1,raceLocalRecord=0;
tSysConfig config{};std::vector<tKeyConfig> keys;
struct Stopped {};bool stopping=false;
bool running=false,inRace=false,acknowledged=false,success=false;
void(*yieldHook)()=nullptr;Request request;int sequence=0;
std::deque<std::pair<int,char>> input;
int inputTrace[7]{}; // queued, consumed, flushes, blurs, last queued/read key, pending
std::set<std::pair<int,int>> loadedCars;std::set<void*> menuAllocations;
std::string title;int selection=0;
std::vector<std::string> cars={"500gt.car","mini.car","diablo.car"};
std::vector<std::string> maps={"city2.mapinfo","highspeed.mapinfo"};
std::vector<std::string> environments={"daylight.env"};
int indexOf(int ref,const std::vector<std::string>& names){for(size_t i=0;i<names.size();i++)if(ref==FileGetReference(const_cast<char*>(names[i].c_str())))return int(i);return -1;}
void yield(){if(!yieldHook)throw std::runtime_error("Original menu scheduler not installed");yieldHook();if(stopping)throw Stopped{};}
void unavailable(){throw std::runtime_error("Unsupported menu service reached");}
void waitRequest(){acknowledged=false;success=false;request.id=++sequence;while(!acknowledged)yield();request.kind=0;if(!success)throw std::runtime_error("Menu asset/race request failed");}
}
void Stop(){stopping=true;}
void Reset(){if(running)throw std::runtime_error("Menu reset before scheduler stopped");stopping=false;request={};sequence=0;loadedCars.clear();input.clear();ui::ClearHeld();title.clear();selection=0;config={};keys.clear();}
void SetYield(void(*callback)()){yieldHook=callback;}
void SetClock(double(*callback)()){ui::Clock(callback);}
bool Active(){return running&&!inRace;}bool InRace(){return inRace;}bool Running(){return running;}
const Request& Pending(){return request;}
void Acknowledge(int id,bool ok){if(id!=request.id||!request.kind)return;success=ok;acknowledged=true;}
void RaceEnded(){inRace=false;}
void ObserveScreen(const char* value){title=value;}
void CaptureRace(){if(!inRace||!PortableVehicle())return;auto* e=PortableVehicle();auto* p=static_cast<tCarPhysics*>(e->physics);raceResult=-1;if(!gReplay&&!gDisqualified&&e->controlType==kControlTypeUserInput){if(gGameInfo->maxTime>0&&p->finishTime>0&&p->lapCount>gGameInfo->numLaps)raceResult=p->finishTime;}}
const int* Progress(){static int out[33];out[0]=config.challengeData;std::copy(config.challengeRecords,config.challengeRecords+32,out+1);return out;}
bool RestoreProgress(const int* data,int count){if(running||!data||count!=33)return false;auto* list=static_cast<tChallengeList*>(FileGetParsedDataPtr(FileGetReference(kChallengeListFileName),kParserTypeChallengeList,sizeof(tChallengeList)));if(list->numChallenges<1||list->numChallenges>16)return false;unsigned mask=list->numChallenges==16?~0u:(1u<<(2*list->numChallenges))-1;if((unsigned(data[0])&~mask)!=0)return false;for(int i=1;i<33;i++)if(data[i]<0||data[i]>75*60*60*24)return false;config.challengeData=data[0];config.dbIndex=config.challengeData^0xdeadbeef;std::copy(data+1,data+33,config.challengeRecords);return true;}
const std::string& Title(){return title;}int Selection(){return selection;}
void ObserveMenu(tInterfaceMenuDescribtion* menu,int selected){title=menu->title;selection=selected;}
const std::vector<std::string>& Cars(){return cars;}const std::vector<std::string>& Maps(){return maps;}
void Catalog(const std::vector<std::string>& c,const std::vector<std::string>& m){if(running||c.empty()||c.size()>64||m.empty()||m.size()>128)throw std::runtime_error("Invalid or live package catalog");cars=c;maps=m;loadedCars.clear();}
const std::vector<std::string>& Environments(){return environments;}
void EnvironmentCatalog(const std::vector<std::string>& names){if(running||names.empty()||names.size()>64)throw std::runtime_error("Invalid environment catalog");environments=names;}
bool EnvironmentAllowed(int ref){return indexOf(ref,environments)>=0;}
bool CarAllowed(int ref){return indexOf(ref,cars)>=0;}
bool MapAllowed(int ref){return indexOf(ref,maps)>=0;}
static int grid[1+kMaxPlayers*2]={1};
const int* Grid(){return grid;}
int OpponentLimit(){return config.allowHugeGames?11:5;}
void PlayReplay(int reference){
    const auto& info=reference>=0?PortableLoadReplay(reference):PortablePendingReplay();
    auto* map=static_cast<tMapInfo*>(FileGetParsedDataPtr(info.map,kParserTypeMapInfoDesc,sizeof(tMapInfo)));
    request.mode=info.arcade;request.kind=3;request.car=indexOf(info.playerCars[0],cars);request.color=info.playerColors[0];request.opponent=-1;request.opponentColor=0;request.track=indexOf(info.map,maps);request.laps=info.numLaps;request.reverse=bool(info.reverse)^bool(map->reverse);request.environment=indexOf(info.environment,environments);
    if(request.car<0||request.track<0||request.environment<0)unavailable();
    waitRequest();inRace=true;ui::MenuFrame(false);while(inRace)yield();gConfig=&config;gGameInfo=&gInterfaceGInfo;FlushKeys();ui::MenuFrame(true);ui::ClearDrawing();
}
static unsigned keyHash(const char* code){if(!*code)return 0;unsigned hash=2166136261u;for(auto* p=code;*p;p++)hash=(hash^unsigned(*p))*16777619u;hash&=0x7fffffff;return hash?hash:1;}
const int* Bindings(){static int out[kInputNumControls*2];for(int i=0;i<kInputNumControls;i++){out[i*2]=keys[i].keyID;out[i*2+1]=keys[i].controllerID1==1?keys[i].elementID:-1;}return out;}
const char* BindingName(int action){return action>=0&&action<int(keys.size())?keys[action].identifier:"";}
bool SetBinding(int action,int key,const char* name,int pad){if(action<0||action>=int(keys.size())||key<0||!name||std::strlen(name)>31||pad< -1||pad>63)return false;auto& k=keys[action];k.keyID=key;if(name!=k.identifier)std::strcpy(k.identifier,name);k.controllerID1=pad>=0?1:0;k.controllerID2=0;k.elementID=pad;if(pad>=0)std::snprintf(k.controllerIdentifier,sizeof(k.controllerIdentifier),"Gamepad Button %d",pad+1);else k.controllerIdentifier[0]=0;return true;}
void CaptureBinding(int action,const char* code){if(action<0||action>=int(keys.size()))return;auto& k=keys[action];if(!std::strcmp(code,"Escape"))return;if(!std::strcmp(code,"Delete")||!std::strcmp(code,"Backspace")){SetBinding(action,0,"",-1);return;}int pad=-1;if(std::sscanf(code,"Gamepad:%d",&pad)==1){SetBinding(action,k.keyID,k.identifier,pad);return;}if(std::strlen(code)<=31)SetBinding(action,int(keyHash(code)),!std::strncmp(code,"Key",3)?code+3:!std::strncmp(code,"Digit",5)?code+5:code,k.controllerID1==1?k.elementID:-1);}
void RegisterMenu(void* allocation){menuAllocations.insert(allocation);}
void DisposeMenu(void* allocation){menuAllocations.erase(allocation);}
void ConfigureMenu(tInterfaceMenuDescribtion* menu){
    const std::string name=menu->title;
    auto disable=[&](int i){if(i>=menu->numItems)return;menu->items[i].flags|=kInterfaceMenuItemDisabled;std::strcpy(menu->items[i].describtion,"Not available in this browser port yet.");};
    if(name.empty()&&menu->numItems>=7){disable(2);if(cars.size()<19||maps.size()<19||environments.size()<4)disable(3);menu->easterEggEnable=false;}

    if(name=="Select Map"&&environments.size()==1)disable(3); // Only Daylight has renderer/race coverage.
    if(name=="Options")for(int i:{2,3})disable(i);
    if(name=="Gameplay Options")for(int i:{4,5,6})disable(i);
    if(name=="Video Options")for(int i=0;i<9;i++)disable(i);
    if(name=="Audio Options")for(int i:{2,3,4})disable(i);

}
const int* InputTrace(){inputTrace[6]=int(input.size());return inputTrace;}
void Inject(int key,char ch,bool down){ui::Held(key,down);if(down&&input.size()<64){input.emplace_back(key,ch);++inputTrace[0];inputTrace[4]=key;}}
void Blur(bool hidden){++inputTrace[3];ui::ClearHeld();input.clear();::gSystemSuspended=hidden;}
void Present(){ui::Publish();yield();ui::ClearDrawing();}
void Poll(){yield();}
void Init(){
    auto* defaults=static_cast<tSysConfig*>(FileGetParsedDataPtr(FileGetReference("default32.cfg"),kParserTypeConfigDesc,sizeof(tSysConfig)));
    config=*defaults;keys.assign(defaults->keys,defaults->keys+defaults->numKeys);keys.resize(kInputNumControls);config.keys=keys.data();config.numKeys=kInputNumControls;
    const char* codes[]={"ArrowUp","ArrowDown","ArrowLeft","ArrowRight","Space","ShiftLeft","KeyE","KeyZ","KeyL","KeyX","Backslash","KeyC","KeyP","Escape","KeyB","Digit1","Digit2","Digit3","Digit4","Digit5","KeyV","","","","Comma","Period"};
    const int pads[]={-1,-1,-1,-1,0,1,5,4,3,2,-1,8,9,-1,11,-1,-1,-1,-1,-1,10,-1,-1,-1,14,15};
    for(int i=0;i<kInputNumControls;i++)SetBinding(i,int(keyHash(codes[i])),!std::strncmp(codes[i],"Key",3)?codes[i]+3:!std::strncmp(codes[i],"Digit",5)?codes[i]+5:codes[i],pads[i]);
    config.noGhost=0;config.showReplays=1;config.registerLapTimes=0;config.automatic=1;config.arcade=0;config.numEnemies=std::clamp(config.numEnemies,0,5);config.allowHugeGames=0;
    config.lastEnv=FileGetReference("daylight.env");config.lastCar=FileGetReference("mini.car");config.lastRoad=FileGetReference("city2.mapinfo");config.lastColor=0;config.lastLaps=3;
    // Retain the authored opponent lineup/paints. Like original ConfigInit,
    // repair references absent from the supported catalog, not every AI slot.
    gConfig=&config;tFileRef available[kMaxCars];int count=0;GetAvailableCars(available,&count,false,false);if(!count)unavailable();
    for(int i=0;i<11;i++){
        if(std::find(available,available+count,config.opponentCars[i])==available+count)config.opponentCars[i]=available[0];
        auto* car=static_cast<tCarDefinition*>(FileGetParsedDataPtr(config.opponentCars[i],kParserTypeCarDesc,sizeof(tCarDefinition)));
        if(config.opponentColors[i]<0||config.opponentColors[i]>=std::max(1,car->numColors))config.opponentColors[i]=0;
    }
    InitGInfo(&gInterfaceGInfo);gGameInfo=&gInterfaceGInfo;ui::ClearHeld();input.clear();TextLoadFont(FileGetReference("test.font"));
}
void Run(){
    gConfig=&config;gGameInfo=&gInterfaceGInfo;if(running)throw std::runtime_error("Original menu is already running");running=true;inRace=false;
    auto cleanup=[](){for(void* p:menuAllocations)MemoryFreeBlock(p);menuAllocations.clear();gConfig=&config;gGameInfo=&gInterfaceGInfo;running=false;inRace=false;request={};ui::MenuFrame(false);ui::ClearDrawing();};
    ui::MenuFrame(true);ui::BeginFrame(800,600,0);
    try{if(!stopping)InterfaceMainLoop();}catch(const Stopped&){cleanup();return;}catch(...){cleanup();throw;}
    cleanup();
}
void PreviewCar(int reference,float time,int color){
    int car=indexOf(reference,cars);if(car<0)unavailable();
    if(!loadedCars.count({car,color})){request.kind=2;request.car=car;request.color=color;waitRequest();loadedCars.insert({car,color});auto* c=static_cast<tCarDefinition*>(FileGetParsedDataPtr(reference,kParserTypeCarDesc,sizeof(tCarDefinition)));c->colorLoaded[color]=true;}
    title="Select Car";ui::Preview(car,color,time);
}
float Preference(int index){switch(index){case 0:return config.metricUnits;case 1:return config.hudTransparency;case 2:return config.guideSigns;case 3:return config.soundVolume;case 4:return config.interfaceSounds;case 5:return !config.noGhost;case 6:return config.automatic;case 7:return config.cameraMode;case 8:return config.allowHugeGames;case 9:return config.arcade;case 10:return config.showReplays;default:return 0;}}
void Preference(int index,float value){if(!std::isfinite(value))return;switch(index){case 0:config.metricUnits=value!=0;break;case 1:config.hudTransparency=std::clamp(value,0.f,.8f);break;case 2:config.guideSigns=value!=0;break;case 3:config.soundVolume=std::clamp(value,0.f,1.f);break;case 4:config.interfaceSounds=value!=0;break;case 5:config.noGhost=value==0;break;case 6:config.automatic=value!=0;break;case 7:config.cameraMode=std::clamp(int(value),0,2);break;case 8:config.allowHugeGames=value!=0;break;case 9:config.arcade=std::clamp(int(value),0,3);break;case 10:config.showReplays=value!=0;break;}}
void ApplyRaceOptions(){if(!gConfig)return;gLocalRecord=raceLocalRecord;gGameInfo->maxTime=raceInfo.maxTime;gGameInfo->silverTime=raceInfo.maxTime>0?raceInfo.silverTime:0;gGameInfo->goldTime=raceInfo.maxTime>0?raceInfo.goldTime:0;gConfig->automatic=config.automatic;gConfig->cameraMode=config.cameraMode;gCameraMode=config.cameraMode;gConfig->noGhost=config.noGhost;gConfig->metricUnits=config.metricUnits;gConfig->hudTransparency=config.hudTransparency;gConfig->guideSigns=config.guideSigns;}
}
int gSystemSuspended=0,gReggieConnected=0;
char GetKeyInput(int* key){auto& q=redline::menus::input;if(q.empty()){if(key)*key=0;return 0;}auto e=q.front();q.pop_front();++redline::menus::inputTrace[1];redline::menus::inputTrace[5]=e.first;if(key)*key=e.first;return e.second;}
char PeekKeyInput(int* key){auto& q=redline::menus::input;if(q.empty()){if(key)*key=0;return 0;}if(key)*key=q.front().first;return q.front().second;}
void FlushKeys(){++redline::menus::inputTrace[2];redline::menus::input.clear();redline::ui::ClearHeld();}
tVector2 GetMousePos(){return Vector(0,0);}
void ScreenBlit(){redline::menus::Present();}
void SystemPoll(int){redline::menus::Poll();}
void SystemYieldTime(float time){while(TimeGetSeconds()<time)redline::menus::Poll();}
void PlayInterfaceSound(int sound){if(gConfig&&gConfig->interfaceSounds)PortableSoundEvent(sound,1,0);}
void SoundReInit(){} // Web Audio reads the original config volume.
void SoundSilence(){PortableClearSoundEvents();}
void SetupLighting(){} // GPU preview uses the current original environment.

int RunGame(tGameInfo* info){
    using namespace redline::menus;
    raceInfo.maxTime=info->maxTime;raceInfo.silverTime=info->maxTime>0?info->silverTime:0;raceInfo.goldTime=info->maxTime>0?info->goldTime:0;raceResult=-1;raceLocalRecord=gLocalRecord;
    request.mode=info->arcade;request.environment=indexOf(info->environment,environments);request.kind=1;request.car=indexOf(info->playerCars[0],cars);request.color=info->playerColors[0];request.track=indexOf(info->map,maps);request.laps=info->numLaps;request.reverse=info->reverse;request.opponent=info->numPlayers>1?indexOf(info->playerCars[1],cars):-1;request.opponentColor=info->numPlayers>1?info->playerColors[1]:0;
    if(request.environment<0||request.car<0||request.track<0||info->numPlayers<1||info->numPlayers>kMaxPlayers||info->arcade<kGameModeSim||info->arcade>kGameModeStrict)unavailable();
    grid[0]=info->numPlayers;for(int i=0;i<info->numPlayers;i++){grid[1+i*2]=indexOf(info->playerCars[i],cars);grid[2+i*2]=info->playerColors[i];if(grid[1+i*2]<0)unavailable();}
    waitRequest();inRace=true;redline::ui::MenuFrame(false);while(inRace)yield();
    gConfig=&config;gGameInfo=&gInterfaceGInfo;FlushKeys();redline::ui::MenuFrame(true);redline::ui::ClearDrawing();if(info->numLaps==-1&&PortablePrepareGhostReplay())PlayReplay(-1);return raceResult;
}
int WriteOutFile(int,void*,int){return 1;} // Explicit menu preference snapshot is persisted by the browser host.
void DirectJoinGame(char*){redline::menus::unavailable();}
void InterfaceMultiplayerLobby(){redline::menus::unavailable();}
int TrackerConnect(){return 0;}
tVideoMode gVideoModes[]={{600,800,60}};int gVideoNumModes=1;
int ScreenNoWindow(){return 1;}
int ScreenSupportsAnisotropicFiltering(){return 0;}
void InitGL(){redline::menus::unavailable();}
void TexturesUnloadAll(){redline::menus::unavailable();}

void InterfaceAnalogueControlOptions(){redline::menus::unavailable();}
void InterfaceTauntOptions(){redline::menus::unavailable();}
void GetInput(tKeyConfig* key){using namespace redline::menus;int action=int(key-config.keys);if(action<0||action>=kInputNumControls)unavailable();request.kind=4;request.car=action;waitRequest();FlushKeys();}
void ScreenReInit(){redline::menus::unavailable();}
int TrackerVersionCheck(char**){return 0;}
