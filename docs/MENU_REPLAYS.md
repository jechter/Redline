# Recorded race backgrounds (milestone 24)

Yes: the original `RunGame` retains the last game and calls `StartBackgroundReplay`, and `InterfaceRenderReplay` draws replay frames behind menus when `showReplays` is on. The browser now reconnects that behavior.

**Play a race, then return to the original menus.** Its recorded motion loops behind the original menu art/text, without a racing HUD or replacement UI. Background playback is on by default. The original **Options → Video → Play Background Replays** switch is enabled and saved locally. Other unported native Video options remain visibly disabled; they do not claim to control the browser/OS.

## What is replayed

- Actual recorded car motion, including the complete supported AI grid, car/paint, direction, weather and gameplay mode—not a newly driven AI demonstration.
- Moving/follow-path solid scenery also has its motion sampled. The existing original replay-aware stepping/physics and quantized pose/wheel packets provide motion between samples.
- Human/AI roles are retained for the original replay physics dispatch and driver rendering, but replay stepping does not run fresh human/AI control decisions. Replay state cannot earn PBs or medals.
- Time Trial uses an available best-lap recording for the background, following the original best-replay flow. Otherwise the captured session is available.
- Background cameras use the original `ReplayFrame` selection probabilities/durations and original `CalcCamera` views, on isolated cosmetic RNG. This restores the camera policy, not the original Mac's exact random shot sequence.

The current race and last retained recording have bounded, approximately 20 MiB packet-budget buffers (container/index overhead is additional). On budget exhaustion, capture stops at the recorded segment rather than growing indefinitely. This is a **session-memory** background, not a new disk replay library: reload returns to the static background until another recording is available. Random packaged startup/attract replays and general multi-car disk-log import/export remain separate work.

## Menu and lifecycle isolation

A background replay temporarily installs its own world config/info/frame and RNG while rendering, then restores the blocked original menu's state. Its physics/cosmetic activity cannot advance the menu/gameplay random stream used for subsequent selections. Original menu frames are preserved, and no replay HUD is drawn over them. Background audio is suppressed while original menu sounds remain available.

Focus loss pauses playback, and disabling the preference suspends it without a catch-up burst. Starting a new race/replay stops the background before preparing another world. Setup failures fall back to the original static background, without preventing menu navigation. No network traffic or extra asset transfer is required for the just-played race; its graphics are already resident.

Visual quality remains that of the provisional browser renderer; full original reflections/shadows/environmental audio are not claimed. Replay interpolation is not a lockstep resimulation or verified leaderboard evidence.

## Focused proof

- Sanitized CTest: 30/30, with stock `background_runtime_test data.redplug` under sanitizers and wasm.
- Exact controlled multi-car pose playback, retained recording/loop lifecycle and mode, read-only capture/entity/physics/RNG checks, and replay PB exclusion.
- `tests/browser_background.cjs`: a real multi-car Turbo race returns to moving background pixels behind original menus; idle menu RNG is unchanged; focus pause, original Video toggle, preserved menu messages/no replay HUD, and a new Simulation race all work.
- Existing focused menu, input/HUD, gameplay-mode, packaged recording and personal-ghost checks pass. No repeated real-time full browser laps were needed.
