# Original Time Trial, Challenges and About (milestone 18)

**Update:** [milestone 19](REPLAYS.md) enables the challenge demonstrations and Time Trial ghosts/best-lap replays listed as missing below.

The original main menu now enables **Time Trial**, **Challenges**, and **About**.
Multiplayer remains disabled. No replacement menu/layout or invented progression
has been added; the original C++ selection, credit text, challenge definitions,
requirements, scoring and medal/unlocked-car displays are used.

## Time Trial

- Original map/weather → original gameplay mode → car/paint flow, no opponent selector.
- Unlimited `numLaps=-1` session with the original 700-metre run-up on loop tracks,
  start-line lap timing, best/last lap HUD and original Escape Cancel/Exit/Retry.
- The portable finite-race safety bounds no longer stop checkpoint bookkeeping
  after the finite-race lap-array limit in this unlimited mode. The original
  Time Trial path uses its dedicated current/last/best counters, not that array.
- Eligible human, non-disqualified laps feed the existing exact-frame browser PB
  store, including its source/plug-in, direction and weather scope. Last-lap
  capture is flushed on menu exit. The original HUD gets that setup's local best
  when starting a session. No online/verified-record claims are made.
- Ghost recording/playback is **not** restored; neither are challenge replay
  demonstrations. AI/opponent Time Trial is rejected rather than advertising an
  unsupported mode. Simulation, Arcade, Turbo Arcade and Strict are supported; see [mode details and mode-qualified records/ghosts](GAMEPLAY_MODES.md).

## Challenges

- The original 12 stock challenges, fixed car/paint, track, environment, direction,
  bronze/silver/gold thresholds and prerequisite masks are active.
- Original checkpoint order, protected-object disqualification and stop-to-finish
  gates remain authoritative. There is no automatic medal for launching/aborting
  an attempt. A completed eligible human result is returned to the original
  `RunChallenge`, which updates its records/mask and original unlock displays.
- **See Demonstration** stays visibly disabled until the replay subsystem exists.
- Challenge progress is browser-local under a dataset/plug-in-qualified key,
  separate from lap PBs. Reload restores the original mask/records. Corrupt,
  unknown-version or denied storage never fabricates progress or blocks play;
  incompatible data is left untouched, with progress then session-only. This is
  editable local progress, not an authenticated or server-verified achievement.
- Existing PB/settings clearing does not silently erase challenge progression.
  The reduced generated `packages=0` control does not enable Challenges because
  its limited selection catalog cannot supply the authored challenge content.

## About

`TextScrollFile` displays the original packaged `credits.txt`. Original text, font,
scroll rate and Enter/Escape return behavior are retained. The host yields while
waiting for held keys and accepts queued browser confirmation presses so quick
keypresses are not lost between yielded credit frames.

## Checks

- Native/ASan/UBSan CTest: 23/23, plus stock mode/menu/UI integration fixtures.
- Native and Node wasm: 59 controlled unlimited lap completions past the finite
  array bound, exact local lap frames, DQ exclusion, controlled original
  bronze/silver/gold/late/DQ/aborted challenge results, unlock requirements, and
  progress roundtrip/malformed-data rejection. These are rule fixtures, not a
  claim of driving all 12 challenges to gold in a browser.
- Browser: About text/return, actual human Time Trial acceleration and exit,
  challenge launch with original car/weather/timer/HUD, abort without awards,
  explicit saved-bronze restoration/prerequisite unlocking, original menu returns
  and GL state. Existing menu/preferences and targeted UI/profile regressions
  remain covered. No real-time full-lap soak was needed for this menu milestone.

Rebuild assets and frontend together: the clock background is now registered as
an original UI texture, and the native test bootstrap includes credits text.
The existing manifest schema remains v7 (123 generated meshes / 250 textures, including the newly registered clock background).
