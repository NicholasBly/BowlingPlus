# BowlingPlus 1.7.7 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Settings that never reset, realistic oil wear by ball type / speed / revs, ball types from real specs,
Don't re-oil, oil rings on the ball, typed RPM, a checked code map, and builds that wait for the checks.

**Architecture:** New logic is pure C++17 in headers under `src/` (`BPConfigStore.h`, `OilWear.h`,
`BallCovers.h`, `SpinInput.h`), compiled by iOS, Android and the host checks alike. Game glue goes in new
byte-identical shared blocks in `src/Game.mm` / `android/native/Game.cpp`. Menus: `src/Menu.mm` (iOS UIKit) and
`android/java/com/bowlingplus/Menu.java`.

**Tech Stack:** C++17, Objective-C++ (Theos), Java (Android, no Gradle), Python 3 checks, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-27-bowlingplus-1.7.7-design.md`

## Global Constraints

- Everything that changes play is Practice only (`gBFStatus.offline` / `InPracticeOil()`), and undone when leaving it.
- No hooks: per-frame polling, `Invoke`, field / static reads and writes only.
- Shared game logic: byte-identical blocks listed in `SHARED` in `tools/tests/static_checks.py`, or headers in `src/`.
- A new setting goes in four places: `BFShared.h` struct (both platforms, appended last), `Engine.mm` load + save,
  `Engine.cpp` `BFConfigJson` + `BFConfigSet`. Keys are the same strings on both platforms.
- Version `1.7.7` in `control`, both `BFShared.h`, `BF.java`, `CHANGELOG.md`, `README.md`.
- `sh tools/tests/run_all.sh` passes; `sh tools/dev/host_check.sh` passes; `python3 tools/codemap/gen.py --check` passes.
- Plain wording in UI text and the changelog (the project's style: short sentences, no jargon).

## Review Focus

1. A launch where the app's data is locked or the app is in the background must not overwrite saved settings
   (test: `cfg_locked_no_write` in Task 3).
2. Leaving Practice with realistic oil, Don't re-oil or custom oil on must leave every pattern's clean grid and
   `displacement_percent` as the game had them (test: `keep_leave_practice_restores` in Task 8).
3. A 17x boosted throw (about 10,000 rpm) at 30 Hz: ring sub-steps bounded, no NaN, oil conserved
   (test: `wear_extreme_spin` in Task 5).
4. A ball off the lane (gutter, the next lane, flying after a loft or a ramp) writes nothing outside the grid and
   wears nothing while airborne (test: `wear_off_lane_and_airborne` in Task 5).
5. Typed RPM that's empty, text, 0, 99999 or uses a decimal comma: ignored or clamped, never NaN
   (test: `rpm_input_garbage` in Task 4).

---

### Task 1: Code map, generator and agent guide

**Files:**
- Create: `tools/codemap/gen.py`, `CODEMAP.md`, `AGENTS.md`, `CLAUDE.md`
- Modify: `tools/tests/run_all.sh` (add the check), `README.md` (docs table row), `TEST_PLAN.md` (checks table row)

**Interfaces:**
- Produces: `python3 tools/codemap/gen.py` (rewrites the generated part of `CODEMAP.md`) and `--check` (exit 1 if
  stale or if a tick / `BF*` function isn't named in the hand-written part).

- [ ] **Step 1:** `gen.py` scans `src/*.mm`, `src/*.h` (skipping data headers over 2,000 lines of literals:
  `PinPresets.h`, `PinGuide.h`, `RampLayouts.h`, `PinMesh.h`, `PinMask.h`, `Logo.h`), `android/native/*.cpp|h`,
  `android/java/com/bowlingplus/*.java`. For each top-level function / ObjC method / Java method: file, signature
  (one line), description = the comment block right above it or the trailing `//` on its line (first sentence,
  120 chars max). Ticks: functions named `*Tick` and the tick function that calls each (`BFEngineTick`,
  `OilTick`, `Bp175Tick`...). Settings: every key from `Engine.cpp` `BFConfigSet` with its struct field and that
  field's comment in `BFShared.h`. Writes between `<!-- BEGIN GENERATED -->` and `<!-- END GENERATED -->`.
- [ ] **Step 2:** Write the hand-written part of `CODEMAP.md` (sections listed in the spec, part 7), naming every
  tick and every public `BF*` function.
- [ ] **Step 3:** Run `python3 tools/codemap/gen.py && python3 tools/codemap/gen.py --check` -> exit 0. Delete a tick's
  name from the hand-written part -> `--check` exits 1 naming it. Put it back.
- [ ] **Step 4:** `AGENTS.md` (rules from the spec, part 7) and `CLAUDE.md` (`See AGENTS.md.` plus the two commands).
- [ ] **Step 5:** Add `run "code map is current" python3 tools/codemap/gen.py --check` to `run_all.sh`; run
  `sh tools/tests/run_all.sh` -> all ok.

### Task 2: Builds wait for the checks

**Files:** Modify `.github/workflows/checks.yml`, `.github/workflows/build.yml`, `.github/workflows/build-android.yml`

- [ ] **Step 1:** `checks.yml`: add `workflow_call:` under `on:`. Keep push / pull_request / workflow_dispatch.
- [ ] **Step 2:** In both build workflows add `checks: { uses: ./.github/workflows/checks.yml }` as the first job and
  `needs: checks` on every build job.
- [ ] **Step 3:** Run `python3 tools/tests/static_checks.py` (it parses the workflows) -> ok; it also checks that
  every build job `needs` checks (add that assertion to `static_checks.py`).

### Task 3: Settings that never reset

**Files:**
- Create: `src/BPConfigStore.h`, `tools/tests/config/run.py`, `tools/tests/config/checks.inc`
- Modify: `src/Engine.mm` (`BFLoadConfig`, `BFSaveConfig`, `BFEngineStart`, `BFStart`), `android/native/Engine.cpp`
  (`BFLoadConfig`, `BFSaveConfig`), `android/native/Platform.cpp` (`WriteFile`: `fsync` before `rename`),
  `src/Game.mm` + `android/native/Game.cpp` (`BFDebugInfo`: settings line)

**Interfaces:**
- Produces (`BPConfigStore.h`):
  - `struct BPCfgState { bool loaded; int source; int saves, early, writeFails; bool pending; };` (`source`: 0 none,
    1 file, 2 backup, 3 old store)
  - `int BPCfgPick(bool fileParses, bool backupParses, bool legacyParses)` -> source to load from
  - `bool BPCfgMaySave(BPCfgState &s)` -> false before the load (sets `pending`, `early++`)
  - `bool BPCfgLoaded(BPCfgState &s, int source)` -> marks loaded; true if a pending save must run now
  - `std::string BPCfgLine(const BPCfgState &s, bool active, bool locked)` -> the debug info line
- Produces (platforms): `extern BPCfgState gBFCfg;`

- [ ] **Step 1: Write the failing tests** in `checks.inc` (compiled with `BPConfigStore.h` and the live
  `BFLoadConfig` / `BFSaveConfig` / `BFConfigJson` / `BFConfigSet` / `WriteFile` / `ReadFile` cut from
  `Engine.cpp` / `Platform.cpp` into a temp dir harness):
  - `cfg_first_launch`: no files -> loaded, source 0, a save writes `config.json`.
  - `cfg_corrupt_uses_backup`: `config.json` = `{"spe` and a good `config.bak.json` with `speed` 3 -> speed 3, source 2.
  - `cfg_early_save_kept`: `BFSaveConfig()` before `BFLoadConfig()` writes nothing, `early == 1`; after the load
    the pending save writes the loaded settings (file's `speed` 3 kept).
  - `cfg_locked_no_write`: load with the file unreadable (permissions 000) -> not loaded, no save writes, file unchanged.
  - `cfg_roundtrip_all_keys`: every key from `BFConfigJson` set to a non-default value, saved, reloaded -> equal.
- [ ] **Step 2:** `python3 tools/tests/config/run.py` -> FAIL (missing header / functions).
- [ ] **Step 3:** Implement `BPConfigStore.h`; Android: load order `config.json` -> `config.bak.json`; on a good load
  copy it to `config.bak.json`; `BFSaveConfig` returns early unless `BPCfgMaySave`; unreadable-but-present file
  -> not loaded (never treated as first launch).
- [ ] **Step 4:** iOS: same order with `Application Support/BowlingPlus/config.json`, then `.bak`, then the two old
  `NSUserDefaults` keys; mirror each save to `NSUserDefaults`; `BFEngineStart` deferred while
  `!UIApplication.sharedApplication.isProtectedDataAvailable` or the app isn't active (observe
  `UIApplicationProtectedDataDidBecomeAvailable` and did-become-active). The crash guard's write moves after the load.
- [ ] **Step 5:** iOS `OilUI.mm`: `SavePatterns` / `PinLibSave` also write `oil_patterns.json` / `pin_library.json`
  next to `config.json`; the loaders use the file when the `NSUserDefaults` copy is missing.
- [ ] **Step 6:** `python3 tools/tests/config/run.py` -> all ok; add it to `run_all.sh`.

### Task 4: Typed RPM

**Files:**
- Create: `src/SpinInput.h`, `tools/tests/spin/run.py`
- Modify: both `BFShared.h` (`BF_MIN_SPIN`), `src/Engine.mm` + `android/native/Engine.cpp` clamps,
  `src/Game.mm` + `android/native/Game.cpp` `SpinTick`, `src/Menu.mm` (tap the spin label), `Menu.java` (same)

**Interfaces:**
- Produces: `#define BF_MIN_SPIN (100.0f / 600.0f)`, `#define BF_SPIN_REF_RPM 600`;
  `bool BPSpinFromText(const char *text, float *multOut)` (accepts digits with an optional `.`/`,` decimal and an
  optional trailing `rpm`/`x`; `x` means a multiplier; else rpm / 600; clamps to [BF_MIN_SPIN, BF_MAX_SPIN]; false
  for anything else); `int BPSpinRpm(float mult)` -> `lround(600 * mult)`.

- [ ] **Step 1: Tests:** `rpm_input_basic` (`"750"` -> 1.25, `"300 rpm"` -> 0.5, `"2x"` -> 2.0, `"2,5x"` -> 2.5),
  `rpm_input_garbage` (`""`, `"abc"`, `"0"` -> false; `"99999"` -> BF_MAX_SPIN; `"50"` -> BF_MIN_SPIN; never NaN).
- [ ] **Step 2:** Run -> FAIL. **Step 3:** implement. **Step 4:** run -> ok, add to `run_all.sh`.
- [ ] **Step 5:** `SpinTick` (both): multiply whenever `fabsf(mult - 1) >= 0.01`; the grip raise stays `max(1, ...)`.
  Menu label tappable -> text field "RPM for a full-spin throw (the game's top is 600). Or a multiplier like 1.5x.";
  label shows `%.2fx (600 -> %d)` when the value isn't on a 0.5 step.

### Task 5: The oil wear model

**Files:**
- Create: `src/OilWear.h`, `tools/tests/oil/run.py`, `tools/tests/oil/checks.inc`

**Interfaces:**
- Produces (`OilWear.h`, namespace `ow`):
  - `enum Cover { REACTIVE = 0, URETHANE = 1, PLASTIC = 2 };`
  - `struct CoverParams { float pick, absorb, lay, capacity, flareDegPerRev, soak, gripLoss; };`
    `const CoverParams &Params(Cover c);` (the spec's table, verbatim)
  - `struct Lane { float *cells; int boards, rows; float width, length; };` (cell `[board * rows + row]`, the game's layout)
  - `struct BallOil { float ring[64 * 32]; float axisDrift[3]; float absorbedTotal; };` `void BallOilClear(BallOil &)`
  - `struct Frame { float pos[3], vel[3], omega[3], rot[4]; float dt, radius, laneZ; bool onLane; };`
  - `struct Totals { double picked, absorbed, laid; float grip; int steps, subSteps; };`
  - `Totals Step(Lane &lane, BallOil &ball, Cover c, float wearScale, const Frame &prev, const Frame &cur);`
  - `void BetweenThrows(BallOil &ball, Cover c);` (soak)
  - `double LaneSum(const Lane &)`, `double BallSum(const BallOil &)`

- [ ] **Step 1: Tests** (a fake house shot: 40 units on boards 10-30 from 0-38 ft tapering to 10 outside, nothing
  past 38 ft; throws simulated as frames at 60 Hz along a curved path: release board 20 at 17 mph, out to board 8
  at 40 ft, back to the pocket, ball rolling with omega from rpm):
  - `wear_reactive_three_games`: 30 throws (+-1.5 board random, fixed seed) -> track 10-35 ft keeps 30-65 %; boards
    6+ away keep >= 95 %; track cells 40-55 ft gain > 0.5 (carrydown).
  - `wear_cover_order`: removed(plastic) < 0.5 x removed(reactive); urethane between; carried past 38 ft:
    plastic > reactive.
  - `wear_speed`: 14 mph removes more in 0-20 ft than 20 mph.
  - `wear_revs`: 450 rpm removes more than 250 rpm.
  - `wear_conserved`: lane before = lane after + ball + absorbed (1e-3 relative); no cell < 0 or > 99.99.
  - `wear_mirror`: mirrored path -> mirrored lane (1e-4).
  - `wear_extreme_spin`: 10,000 rpm at 30 Hz -> `subSteps` per frame <= 36, conserved, no NaN.
  - `wear_off_lane_and_airborne`: positions with |x| > width/2, y < 0, y > length, or z > laneZ + radius + 0.02 ->
    0 steps, lane unchanged.
  - `wear_grip`: a saturated ring gives grip in [1 - gripLoss, 1); grip changes <= 0.03 per frame.
- [ ] **Step 2:** Run -> FAIL. **Step 3:** implement (algorithm: spec section 2; ring cell of a ball-frame
  direction d = equirectangular (atan2(d.y, d.x), asin(d.z))). **Step 4:** Run -> ok; add to `run_all.sh`.

### Task 6: Ball types

**Files:**
- Create: `src/BallCovers.h`, `tools/dev/balls/BALL_TYPES.md`, `tools/dev/balls/list_balls.py`, `tools/tests/balls/run.py`

**Interfaces:**
- Produces: `int BPBallCover(const char *name, int *how)` -> `ow::Cover`; `how`: 0 table, 1 keyword, 2 default.

- [ ] **Step 1: Tests:** Pitch Black / Pitch Purple / Fast Pitch / Fever Pitch / Storm Mix / Mix Blackout /
  Rubicon UC3 / Honey Badger Urethane / IQ Tour 78/U -> urethane; Ice Storm / Clear Storm / Polar Ice / Honey
  Badger Yellow Poly / Onyx Clear / Spare Tire / Squad RG Clear Polyester -> plastic; Rubicon UC2 / Honey Badger /
  Match Up Pearl / Match Up BP / Tropical Surge / Phaze II / Hy-Road / IQ Tour / Icon (must not match `ice`) ->
  reactive; case and punctuation ignored.
- [ ] **Step 2-4:** fail, implement (table + keyword rules from the spec section 3), pass; add to `run_all.sh`.
- [ ] **Step 5:** `list_balls.py <sharedassets0.assets|dump dir>`: lists ball names from the catalog's
  `fulltextures` / `obj_ball_*` paths with `BPBallCover`'s answer (calls the header through a tiny compiled helper).

### Task 7: Realistic oil in the game

**Files:**
- Modify: `src/Game.mm`, `android/native/Game.cpp` (new shared block `// ---- 1.7.7: realistic oil` ... before
  `static void OilTick() {`), both `BFShared.h` + `Engine.*` (settings `oilReal`, `oilWearX`), `src/Menu.mm`,
  `Menu.java`, `tools/tests/static_checks.py` (`SHARED` entry)

**Interfaces:**
- Consumes: `ow::Step`, `ow::BetweenThrows`, `BPBallCover`.
- Produces: `static void OilWearTick()` (called from `OilTick`), `static float GripCombine()` -> the one writer of
  `InventaryData.rpmFactor` (orig x spin grip x ring grip; `SpinTick` stores its grip in `sGrip` and calls it),
  `bool BFOilRealOn()`, `NSString/Str BFOilWearLine()` for debug info.

- [ ] **Step 1:** Resolve once: `displacement_percent` (search `BallSoundManager`, then every class in
  Assembly-CSharp with that static), lane width / length statics on `GameParams` (names tried:
  `LANE_WIDTH`, `laneWidth`, `ROAD_WIDTH`; `LANE_LENGTH`, `laneLength`, `ROAD_LENGTH`; fallback 1.054 / 18.288).
- [ ] **Step 2:** Each frame in Practice with `oilReal`: build `ow::Frame` from the ball body (position, velocity,
  angular velocity, rotation), call `ow::Step` on the current pattern's live grid, write the grip via
  `GripCombine`. Displacement static 0 while on, restored otherwise. After the shot: `BetweenThrows`, redraw
  (`OG_reloadCurrent`) unless invisible oil.
- [ ] **Step 3:** Menu (Oil card): "Realistic oil" switch, "Wear speed" choice (Real / Faster / Fastest), the ball in
  your hand with its type and an override picker.
- [ ] **Step 4:** `sh tools/dev/host_check.sh`, `python3 tools/tests/static_checks.py` -> ok.

### Task 8: Don't re-oil

**Files:** Modify both `Game.*` (shared block `// ---- 1.7.7: don't re-oil`), settings `keepOil`, menus.

**Interfaces:**
- Produces: `static int KeepOilDecide(const KeepIn &in)` (pure: inputs are pattern key now / before, pattern
  screen open at a restart, in Practice, switch on, re-oil tapped; returns KEEP_NONE / KEEP_SAVE / KEEP_REOIL /
  KEEP_RELEASE), `void BFReoilNow(void)`.

- [ ] **Step 1: Tests** (`tools/tests/keepoil/run.py`, cutting `KeepOilDecide` from `Game.cpp`): a new game keeps the
  wear; a pattern applied on the pattern screen (same or different) re-oils; a different custom pattern re-oils;
  `keep_leave_practice_restores`: leaving Practice releases (clean grid back); switch off releases.
- [ ] **Step 2-4:** fail, implement (copy live -> `_sourceOilMatrix` after each shot, own clean copy, released
  before `RestoreCustom`; `kept_oil.bin` saved after each shot, loaded once for the same pattern key), pass.
- [ ] **Step 5:** Menu: "Don't re-oil" switch and "Re-oil now" button.

### Task 9: Oil rings on the ball

**Files:** Modify both `Game.*` (inside the realistic-oil block), settings `oilRings`, `wipeAuto`, menus.

- [ ] **Step 1:** One `ow::BallOil` per ball item id (map, up to 16). `BFWipeBall()` clears the ball in hand.
- [ ] **Step 2:** Overlay: `CreatePrimitive(Sphere)` child of the visible ball, collider disabled, scale = ball
  renderer bounds x 1.01, material from the first shader found (spec section 5), texture 128 x 64 RGBA from the
  ring map, redrawn after each throw and on wipe. Log the shader and the renderer used.
- [ ] **Step 3:** Menu: "Oil rings" switch, "Wipe ball" button, "Wipe after every throw".

### Task 10: Release notes and the full check

- [ ] **Step 1:** Version 1.7.7 everywhere; `CHANGELOG.md` 1.7.7 section (Added / Changed / Fixed / Not tested on a
  device); README feature rows; `TEST_PLAN.md` checks table + phone list for the new features.
- [ ] **Step 2:** `python3 tools/codemap/gen.py`, then `sh tools/tests/run_all.sh` -> every line ok.
