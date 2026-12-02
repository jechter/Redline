#pragma once
#include <cstdint>
#include "entities.h"
#include "carphysics.h"
struct VehicleInput {bool throttle=false,brake=false,left=false,right=false,handbrake=false;};
// Offline solo session using the original vehicle, scenery and lap routines.
void PortableStartVehicle(const char* car,const char* map="city2.mapinfo",std::uint32_t seed=12345,int laps=3);
void PortableStopVehicle();
void PortableSetVehicleInput(VehicleInput input);
void PortableVehicleTick();
tGameEntity* PortableVehicle();

struct VehicleRaceStats {
    int lap=0,target=0,completed=0,checkPoint=0;
    bool finished=false,disqualified=false;
    float elapsed=0,current=0,last=0,best=0;
};
VehicleRaceStats PortableVehicleRace();
// Indexed by original map object, including environment-filtered null slots.
tGameEntity* PortableMapEntity(int index);
int PortableSolidCount();
