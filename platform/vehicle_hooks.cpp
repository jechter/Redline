// Explicitly disabled presentation-only adapters for the offline vehicle lab.
// These must be replaced when their corresponding subsystems are restored.
#include "vectors.h"
#include "particles.h"
#include "entities.h"
#include "fileio.h"
#include <cstring>
void ParticlesInitDef(tParticlesDef* def){std::memset(def,0,sizeof(*def));}
void ParticlesCreate(float,tVector3,tVector3,tParticlesDef*){}
int TracksAdd(tVector3,tVector3,tVector3,float,int,float,int){return 0;}
void CarPlayCrashNoise(tGameEntity*,tFileRef,float){}
void FFBJolt(float,float,float){}
void TextPrintfToBufferFormatedFading(tVector2,float,int,float,float,const char*,...){}
// Online records and ghost recording remain disabled in the offline session.
int gReplayIndex=0;
void TrackerRegisterLapTime(tFileRef,tFileRef,int,int,int){}
void TrackerWaitForLapTimeRegistry(){}
void LogToGhostLog(){}
void LogReset(){}
