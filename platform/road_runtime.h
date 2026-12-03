#pragma once
#include "roads.h"
// Original road routines read a host-endian working copy, never the source cache.
tRoadData* PortableRoadData(int reference);
void PortableResetRoadRuntime();
void PortableOpenRoadWorld(const char* mapName,const char* environmentName);
int PortableRoadSegmentCount();
// Road-world setup for diagnostics and the solo vehicle lab; no race/network session.

// Count successful original RoadCenterCar calls for acceptance/telemetry.
unsigned PortableRoadRecoveryCount();
void PortableResetRoadRecoveries();
void PortableRecordRoadRecovery();
