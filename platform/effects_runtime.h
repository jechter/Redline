#pragma once
#include "vectors.h"
#include <vector>
#include <cstdint>
struct EffectParticle {tVector3 pos,velo;float width,height,r,g,b,a;int sprite;bool streak;};
void PortableParticlesReset(std::uint32_t seed);
void PortableParticlesEnable(bool enabled);
bool PortableParticlesEnabled();
const std::vector<EffectParticle>& PortableParticles();
struct SoundEvent {int reference;float volume;int actor;};
void PortableSoundEvent(int reference,float volume,int actor);
const std::vector<SoundEvent>& PortableSoundEvents();
void PortableClearSoundEvents();
