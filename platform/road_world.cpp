#include "gameinitexit.h"
// Shared game-state seams for the standalone road/vehicle target. Do not link
// alongside gameinitexit.cpp when that module is ported; use its definitions then.
tMapInfo* gMapInfo=nullptr;
tGameInfo* gGameInfo=nullptr;
tGameEntity* gCarEntities[kMaxPlayers]={};
tCheckPoint gCheckPoints[kNumCheckPoints]={};
int gNumCornerSigns=0;
tCornerSign gCornerSigns[kMaxCornerSigns]={};
