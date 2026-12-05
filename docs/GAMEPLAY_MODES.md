# Original gameplay modes (milestone 23)

The original **Select Gameplay Mode** menu is enabled for both Quick Race and Time Trial:

| Mode | Original behavior retained |
| --- | --- |
| Simulation | Full human tire/suspension/drivetrain simulation. |
| Arcade | Original simplified, easier-handling human-car physics. |
| Turbo Arcade | Original Turbo acceleration, gearing and steering changes. |
| Strict | Simulation with the original modified collision response intended to encourage clean racing. |

Choose a mode after selecting the map. The original descriptions, car locks, paint selection and opponent menus remain unchanged. The last selected mode is saved locally. Browser diagnostics also have a gameplay-mode selector and `?race=1&car=1&mode=2` selects Turbo Arcade.

## Fidelity and integration

The adapter passes the selected mode into the original game/config state **before physics initialization**. Existing mode branches in `carphysics.cpp`, `controls.cpp` and `collision.cpp` remain authoritative. There is no browser-invented speed multiplier or replacement Arcade model. All modes keep fixed 75 Hz stepping, original AI and the supported multi-opponent grids. Original six-wheel/magic dispatch remains intact.

Strict is not a new blanket collision-disqualification rule. It uses the original collision response; existing protected-object and other DQ rules remain authoritative. Challenges still choose their authored setup rather than inheriting the last menu mode.

Local PBs include gameplay mode in their scope. Simulation keeps its existing keys and records; Arcade, Turbo Arcade and Strict cannot overwrite or borrow Simulation times. Non-Simulation records carry distinct ruleset tags so older clients do not mistake them for Simulation. Grid/weather/direction/car scoping and AI/DQ/playback exclusion remain in place. These are editable browser-local times, not verified leaderboard results.

Time Trial ghosts and saved best-lap replays retain the original header's mode byte. Parsing validates the supported range, native import rejects a ghost from another mode before replacing the current best, and replay creation/looping preserve the recorded mode. Existing Simulation ghost keys/files remain compatible. This does not add multiplayer or multi-car recording playback.

Renderer/audio/device limitations remain unchanged. Reusing the original mode equations is not a claim of complete original-Mac rendering parity or cross-platform lockstep determinism.

## Focused verification

- Sanitized CTest: 29/29, plus the stock-asset `gameplay_runtime_test data.redplug`.
- Native and wasm exercise all four modes with a human and multiple AI, actual original acceleration (Turbo versus Arcade), six-wheel/magic cars, invalid-mode rejection and human/AI/DQ PB eligibility.
- Per-mode moving Time Trial state is captured through the original commit hooks with a controlled lap boundary, then imported, played and looped. Mode headers and cross-mode ghost rejection are checked; this is not a claim that the short fixture physically completes a full lap.
- `tests/browser_gameplay.cjs` walks all four original Quick Race choices to the live runtime, checks retained opponents and GL, verifies preference reload and starts the original Arcade Time Trial flow.
- Profile tests verify mode-separated persistence, invalid modes and unchanged legacy Simulation keys. Existing focused menus, recordings, ghosts and authored challenge-rule checks pass.

No repeated real-time browser laps were needed for this mode-wiring change.
