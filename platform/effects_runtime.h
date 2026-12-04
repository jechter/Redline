#pragma once
#include "vectors.h"
#include <vector>
#include <cstdint>
struct EffectParticle {tVector3 pos,velo;float width,height,r,g,b,a;int sprite;bool streak;int multi;bool environmental;};
void PortableParticlesReset(std::uint32_t seed);
void PortableParticlesEnable(bool enabled);
bool PortableParticlesEnabled();
const std::vector<EffectParticle>& PortableParticles();
struct SoundEvent {int reference;float volume;int actor;};
void PortableSoundEvent(int reference,float volume,int actor);
const std::vector<SoundEvent>& PortableSoundEvents();
void PortableClearSoundEvents();

struct EffectTrack {tVector3 pos1l,pos1r,pos2l,pos2r,normal;int texture;float l1,l2,intensity1,intensity2;};
void PortableTracksEnable(bool enabled);
const std::vector<EffectTrack>& PortableTracks();

struct EffectScreenParticle{float x1,x2,y1,y2,alpha;int texture;};
const std::vector<EffectScreenParticle>& PortableScreenParticles();
