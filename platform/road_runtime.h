#pragma once
#include "roads.h"
// Original road routines read a host-endian working copy, never the source cache.
tRoadData* PortableRoadData(int reference);
void PortableResetRoadRuntime();
void PortableOpenRoadWorld(const char* mapName,const char* environmentName);
int PortableRoadSegmentCount();
// Small test/debug world; no vehicles, simulation, rendering or network session.
