# Challenge demonstrations and Time Trial ghosts (milestone 19)

## Using them

- **Challenges → select a challenge → See Demonstration** now plays its original
  packaged recording. This is recorded physics, **not an AI substitute**. Playback
  loops at the recorded end. **Esc** returns directly; **P** pauses, **R** restarts,
  and the existing drag camera remains usable.
- **Time Trial** records eligible human laps. Completing a new best creates the
  live ghost for subsequent laps. A saved matching ghost can also appear on the
  first timed lap after a later reload (once the start line is crossed).
- **Options → Gameplay Options → Show ghost car** is now enabled and persisted.
  Hiding the live ghost does not discard its recording.
- Exiting Time Trial with an available best recording enters the original
  best-lap replay flow; **Esc again** returns to the menus. Ghosts save locally in
  IndexedDB, qualified by data/plug-in hash, physics ruleset, car, track, direction
  and weather. Clear local saves also clears those saved ghosts; challenge
  progression remains separate.

## Original data and stepping

`platform/replay_runtime.cpp` is a bounded offline adapter for `log.cpp` and
`networkphysics.cpp`, not a network implementation. It reads the original 1,480-byte
GameInfo disk layout explicitly, resolves original asset **names**, validates the
packet directory and decodes big-endian recorded positions, velocity, acceleration,
rotation, wheel state, lights, RPM and controls. It never casts disk bytes into
host pointer-bearing structures.

All 12 stock `.sredlog` demonstrations use 96-byte packets: the six-wheel car-state
layout **before** the later camera-position tail was added. Both that layout and
108-byte camera-tail packets are supported. Player/mode, dependency, paint, size,
index, frame ordering, finite position and orientation checks fail explicitly.
Current scope is single-player Simulation recordings, not arbitrary multiplayer,
old-protocol or multi-car historical replay compatibility.

Playback keeps the original fixed 75 Hz order: collision/lap checks, particle
processing, motion, due recorded packets, then original replay-aware car physics.
Recorded correction/suspension behavior stays in the original car routines. At
loop end the world is reinitialized without duplicating GPU geometry. Playback is
excluded in both native and JS PB/progression paths.

Live capture uses the original logging cadence/score and smoothed/quantized packet
fields. Original `CheckPointPass` best-lap and lap-reset hooks choose complete,
non-disqualified human recordings. The old unsafe fixed-size ghost-copy truncation
is not reproduced: recordings are bounded complete clips instead. Extremely large
clips stop capture rather than publishing a partial replacement. Packet values
are bounded to their representable range.

The ghost actor is separate from the gameplay entity list: no collisions, controls,
opponent ranking or sound source. Its own original car-motion path and recorded
updates do not advance gameplay RNG or alter human state. GPU instances reuse the
existing paint/body/wheel geometry and original wheel transforms. Ghost polygons
participate in global transparent sorting, with the original additive
`GL_ONE, GL_ONE` material and no depth writes.

## Storage and safety

Clips use an original-format packet container with normalized lap timestamps.
Browser storage has a 20 MiB per-clip cap and a 64-clip / 64 MiB total cache cap.
Compare-best, eviction and replacement are one serialized IndexedDB transaction,
including across tabs. Older saved clips are evicted when needed. Denied/quota or
incompatible storage leaves the game playable with session-only ghosts; failed
imports do not replace the current valid ghost. Clearing saves removes the current
profile namespace's saved clips. These are editable local recordings, **not**
authenticated leaderboard evidence or anti-cheat records.

## Verification and remaining fidelity work

- Native/ASan/UBSan CTest: 24/24, plus full stock replay integration.
- All 12 packaged demonstrations decode, step through a complete recording and
  loop in native and Node wasm fixtures. No real-time full-race soak is needed.
- Controlled moving-human fixtures exercise best-clip capture, format roundtrip,
  live ghost appearance, malformed data, and **exactly unchanged human pose and
  gameplay RNG** with ghost motion enabled/disabled.
- Browser checks exercise packaged recorded motion, original Replay HUD,
  pause/resume/Escape, stored-ghost roundtrip/setup restore, the exit-to-personal
  replay path, GL state, and exclusion from medal/PB credit. The personal recording
  fixture is explicitly controlled test data, not a claimed human full lap.

The broader browser renderer/audio backend is still provisional. Original automatic
replay camera choreography, camera switching and background main-menu replay
integration are **not** restored; playback currently uses the existing chase/orbit
camera. Recorded camera tails are accepted but not used to invent camera behavior.
Original-format export has not been roundtrip-validated in the Mac executable.
Multiplayer remains deferred. No proprietary SDK code, headers or binaries are used.


**Milestone 24 update:** Actual last-race recordings now play behind original menus, including multiple cars and original automatic background-camera policy. This is bounded in-memory capture, not general multi-car disk-log import/export. See [MENU_REPLAYS.md](MENU_REPLAYS.md).
