#pragma once
#include <cstdint>
#include "entities.h"
#include "carphysics.h"
struct VehicleInput {bool throttle=false,brake=false,left=false,right=false,handbrake=false,lights=false;};
// Offline local race using the original vehicle, AI, scenery and lap routines.
void PortableStartVehicle(const char* car,const char* map="city2.mapinfo",std::uint32_t seed=12345,int laps=3,const char* opponent=nullptr,bool demo=false,bool reverse=false,const char* environment="daylight.env",int mode=0);
void PortableStartGrid(const char* car,const char* map,std::uint32_t seed,int laps,const char* const* opponents,int count,bool demo=false,bool reverse=false,const char* environment="daylight.env",int mode=0);
void PortableStopVehicle();
void PortableSetVehicleInput(VehicleInput input);
void PortableSetControlButtons(std::uint32_t mask);void PortableClearControlInput();
bool PortableSetControlAxes(float steer,float combined,float gas,float brake,bool separate);
void PortableSetTransmission(bool automatic);
void PortableVehicleTick();
tGameEntity* PortableVehicle();

struct VehicleRaceStats {
    int lap=0,target=0,completed=0,checkPoint=0,position=0,players=0,winner=-1;
    bool finished=false,disqualified=false;
    bool reverse=false; // requested direction relative to the stock map default
    float elapsed=0,current=0,last=0,best=0;
};
VehicleRaceStats PortableVehicleRace(int player=0);
tGameEntity* PortableRaceCar(int player);
int PortablePlayerCount();
// Indexed by original map object, including environment-filtered null slots.
tGameEntity* PortableMapEntity(int index);
int PortableSolidCount();

// Exact original lap-frame delta; zero unless eligible for a human local PB.
int PortableRecordLapFrames(int completedLap);

// Validate the same supported vehicle slice before a plug-in reaches the menu preview.
void PortableValidateVehicleDefinition(const char* name);
