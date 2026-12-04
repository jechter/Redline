#pragma once
#include "vectors.h"
#include <cstdint>
// Presentation-only state. Never reads or advances the gameplay random stream.
void PortableWeatherReset(std::uint32_t seed);
void PortableWeatherTick();
bool PortableLightning();
tVector3 PortableLightningCorner(int corner);
void PortableEffectsCamera(tVector3 pos,tVector3 velo,const tMatrix3 dir);
