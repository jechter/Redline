#pragma once
#include "gameinitexit.h"
#include <cstddef>
#include <cstdint>
// Checked original .redlog/.sredlog packet stream, with no network/SDK dependency.
const tGameInfo& PortableLoadReplay(int reference);
const tGameInfo& PortablePendingReplay();
bool PortablePrepareGhostReplay();
void PortableReplayActivate();
bool PortableReplayActive();
void PortableReplaySession();void PortableReplayStop();
void PortableReplayPackets();bool PortableReplayEnded();void PortableReplayLoop();
void PortableSceneRecordFrame();bool PortableRememberBackground();bool PortableBackgroundAvailable();bool PortablePrepareBackground();int PortableBackgroundFrames();void PortableClearBackground();
void PortableRecordFrame();void PortableGhostMotion();void PortableGhostUpdate();
tGameEntity* PortableGhost();
void PortableResetReplays();
void PortableClearGhost();
int PortableGhostGeneration();int PortableGhostFrames();
const std::uint8_t* PortableGhostBytes();std::size_t PortableGhostSize();
bool PortableImportGhost(const std::uint8_t*,std::size_t);
