#pragma once
#include <cstdint>
#include "entities.h"
#include "carphysics.h"
struct VehicleInput {bool throttle=false,brake=false,left=false,right=false,handbrake=false;};
// Offline solo/road-only simulation lab, not a race/session implementation.
void PortableStartVehicle(const char* car,const char* map="city2.mapinfo",std::uint32_t seed=12345);
void PortableStopVehicle();
void PortableSetVehicleInput(VehicleInput input);
void PortableVehicleTick();
tGameEntity* PortableVehicle();
