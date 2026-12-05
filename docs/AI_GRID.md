# Multiple AI opponents (milestone 22)

**Quick Race → Select Opponents → Number of Opponents** now supports the original normal limit of **five AI drivers**. Each active opponent row retains the original car/paint selection and progression/hidden-car restrictions.

For **eleven AI drivers (twelve cars total)**, first enable **Options → Gameplay Options → Allow big races**. That original preference is saved locally, then the original opponent menu expands to all eleven slots. This is the original game's twelve-player capacity, not an unlimited-grid mode.

Browser diagnostics also have an AI count selector; it repeats the selected AI car. For a quick diagnostic start: `?race=1&car=1&opponents=3`. Original-menu races preserve the entire ordered, individually selected car/paint grid instead of reducing it to one opponent.

## Implementation and scope

- Bounded twelve-car state, original staggered grid/side rules and independent original human/AI entities. Existing one-opponent APIs remain wrappers around the same initializer.
- Original AI, collision, road contacts, checkpoints, lap timing and per-car drivetrain remain authoritative at fixed 75 Hz. No simplified traffic controller or replacement force equations.
- All actors get their proper meshes/paint, driver arms, headlights, shadows and audio slots. The Time Trial ghost has a separate reserved actor identity, so AI number two is no longer mistaken for an additive ghost.
- A finished player no longer freezes a multi-car field. Remaining AI continue to their actual finish; original results/rank calculations see the whole field. A solo finished session retains its existing stopped behavior.
- Local PBs distinguish the full ordered opponent-car list from solo, one-AI and other grid counts/orders. Legacy solo/one-AI keys remain intact. Multi-AI records carry a distinct ruleset tag so older clients do not misread them as one-opponent times. Paint does not change physics or the timing scope.
- Time Trial remains one human plus a non-colliding ghost, not a grid race. Playback/AI/DQ runs still cannot earn PBs or medals. Multiplayer remains unavailable; multi-car recording/playback is not added here.

Larger grids cost CPU/GPU/audio resources; actual browser throughput depends on the device. Physics remains fixed-step, but this is not a promise of real-time performance on every device or lockstep determinism across platforms. Rendering/audio fidelity limitations remain unchanged.

## Focused proof

- Sanitized CTest: 28/28, plus stock `grid_runtime_test data.redplug`.
- Native/wasm: 3-, 6- and 12-car mixed grids, forward/reverse placement, actual AI motion, all-slot controlled finish ordering, bounds and invalid Time Trial rejection, and the legacy two-car entry point.
- A full twelve-car mixed AI field physically completes a real High Speed lap: native 6,555 ticks and wasm 7,283 ticks to the final finisher in the checked fixture. This is a bounded regression, not a lockstep claim. No teleports, scripted speed caps or substituted AI.
- Browser: original big-race preference and eleven-slot selection, twelve real car/driver/arm instances, distinct grid positions, twelve finite audio slots and GL; existing original menus, input, HUD and ghost tests.
- Profile tests verify persistence, full-grid count/order separation, legacy-key compatibility and invalid-grid rejection.

No repeated real-time browser laps were required for this change.

## Opponent paint/defaults correction (milestone 25)

The original does **not** reroll every opponent's paint each race: `SelectNextCar`/`SelectPrevCar` choose a random valid palette when changing the opponent car, while the opponent screen retains its selected car/paint for subsequent races in the session.

The browser initializer incorrectly replaced all eleven authored opponent slots with Mini/color 0. That override is removed. Stock `default32.cfg` includes, for example, GTI/color 2, Mini/color 1 and Corvette/color 1 alongside other authored opponents. A separate legacy parser typo read `opponentColors` with `TestForFile`, silently ignoring its unquoted numeric values; it now uses `TestForInt`, matching the config data and original `WriteOutInt` writer. Unsupported/missing catalog references use the original available-car fallback, with valid palette bounds, rather than resetting every slot.

Sanitized/native and wasm tests compare all eleven authored slots, check original car-cycle random palettes and catalog fallback, and confirm initialization consumes no RNG. A browser check verifies the actual first AI is GTI/color 2 with that paint uploaded; the original-menu and full twelve-car grid checks pass. No physics equations or original random-selection algorithm were changed. Diagnostic repeated-car grids remain separate test tooling, not the original opponent-selection UI.
