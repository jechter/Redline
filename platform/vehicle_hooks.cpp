// Explicitly disabled presentation-only adapters for the offline vehicle lab.
// These must be replaced when their corresponding subsystems are restored.
#include "vectors.h"
#include "particles.h"
#include "entities.h"
#include "fileio.h"
#include <cstring>
#include "effects_runtime.h"
#include "vehicle_runtime.h"
#include <cmath>
#include <algorithm>
int TracksAdd(tVector3,tVector3,tVector3,float,int,float,int){return 0;}
namespace {std::vector<SoundEvent> events;}
void PortableSoundEvent(int reference,float volume,int actor){if(reference>=0&&std::isfinite(volume)&&volume>0&&events.size()<64)events.push_back({reference,std::min(volume,4.f),actor});}
const std::vector<SoundEvent>& PortableSoundEvents(){return events;}
void PortableClearSoundEvents(){events.clear();}
void CarPlayCrashNoise(tGameEntity* e,tFileRef sound,float volume){for(int i=0;i<PortablePlayerCount();i++)if(PortableRaceCar(i)==e){PortableSoundEvent(sound,volume,i);break;}}
void FFBJolt(float,float,float){}
void TextPrintfToBufferFormatedFading(tVector2,float,int,float,float,const char*,...){}
// Online records and ghost recording remain disabled in the offline session.
int gReplayIndex=0;
void TrackerRegisterLapTime(tFileRef,tFileRef,int,int,int){}
void TrackerWaitForLapTimeRegistry(){}
void LogToGhostLog(){}
void LogReset(){}
