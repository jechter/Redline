#pragma once
#include "gameinitexit.h"
#include "interfaceutil.h"
#include <string>
#include <vector>
namespace redline::menus {
struct Request {int kind=0,id=0,car=0,color=0,opponent=-1,opponentColor=0,track=0,laps=3,reverse=0,environment=0,mode=0;};
// Stop cooperatively at the next scheduler boundary; no asset pointers are freed until Run returns.
void Stop();void Reset();
void Init();void Run();bool Active();bool InRace();bool Running();
const int* Grid();
const Request& Pending();void Acknowledge(int id,bool success);void RaceEnded();
void SetYield(void(*callback)());void SetClock(double(*callback)());
void Inject(int key,char character,bool down);void Blur(bool hidden);
const int* InputTrace();
void RegisterMenu(void* allocation);void DisposeMenu(void* allocation);
void ConfigureMenu(tInterfaceMenuDescribtion* menu);void ObserveMenu(tInterfaceMenuDescribtion* menu,int selection);
const std::string& Title();int Selection();
const std::vector<std::string>& Cars();const std::vector<std::string>& Maps();
void Catalog(const std::vector<std::string>& cars,const std::vector<std::string>& maps);
const std::vector<std::string>& Environments();
void EnvironmentCatalog(const std::vector<std::string>& names);bool EnvironmentAllowed(int ref);
bool CarAllowed(int ref);bool MapAllowed(int ref);int OpponentLimit();
void PreviewCar(int reference,float time,int color);
float Preference(int index);void Preference(int index,float value);void ApplyRaceOptions();
void Present();void Poll();
const int* Bindings();const char* BindingName(int action);bool SetBinding(int action,int key,const char* name,int pad);void CaptureBinding(int action,const char* code);
void PlayReplay(int reference);
void ObserveScreen(const char* title);void CaptureRace();
const int* Progress();bool RestoreProgress(const int* data,int count);
}
