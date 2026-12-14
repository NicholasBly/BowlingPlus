# Rack presets Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Up to 10 rack presets switched instantly at the rack with a dial (Practice only), several custom balls in
the arsenal at once, and Drill / RG / diff for a custom ball inside the game's "Set up release" window.

**Architecture:** Pure logic (presets, the switch plan, what to put back) in `src/RackPresets.h` with host tests. The
game side is shared code: `CustomBalls.inc` turns its one live ball into a list; a new `src/shared/RackPresets.inc`
records the game's own rack on entering Practice, applies presets by `isEquip` and a re-rack, and puts the game's back;
a new `src/shared/ReleaseButtons.inc` copies the release window's button. Each platform adds the menu's Racks section,
the overlay with the dial, and touch areas over the release window's copies.

**Tech Stack:** C++17 shared code over IL2CPP (`Core.inc` helpers), Objective-C UIKit (iOS, Theos), Java (Android,
minSdk 23) with a JNI bridge (`android/native/Jni.cpp`).

**Spec:** `docs/superpowers/specs/2026-12-13-rack-presets-design.md` (approved 2026-12-13).

## Global Constraints

- Practice only; leaving Practice puts the game's own rack back; no server requests: never `ItemManager.EquipItem` /
  `PullOffItem`.
- Shared code in `src/shared/*.inc`; every feature ships on iOS and Android.
- Pure logic gets a failing test first (`tools/tests/<suite>/run.py`, added to `tools/tests/run_all.sh`).
- A one-line comment above each new function; new `BF*` functions get a line in CODEMAP.md's hand-written part.
- Android: minSdk 23 (no `java.util.function`).
- AGENTS.md rule 11: the game replaces its own data; anything put in is re-checked and put back.
- CHANGELOG entries say "Not tested on a device".
- After any change: `python3 tools/codemap/gen.py`, then `THEOS=/home/claude/iostc/theos sh tools/tests/run_all.sh`
  (every line ok), Android `javac` as in the session notes.
- Limits: 10 presets, 10 balls each, 10 live custom balls (`CB_LIVE_MAX = 10`).

## Review Focus

1. The game reconnects (rebuilds store and inventory) with a preset on: every live custom ball is put back and the
   preset's flags are applied again (Task 3 test: re-apply plan after a rebuild; emulator background step).
2. The app is killed in Practice with a preset on: at the next start the game's own flags come back from
   `racks.json`'s saved "restore" list (Task 1 test: restore list round trip; Task 3 start-up step).
3. You change the rack in the game's Arsenal while a preset is on: "Your rack (changed)", no fighting, and leaving
   Practice doesn't undo your change (Task 1 test: `BPRackRestorePlan` skips balls you changed).
4. A preset names a ball you no longer own, or a deleted custom ball: skipped, the bar says how many (Task 1 test).
5. More balls than unlocked slots: filled in preset order, the rest left off and counted (Task 1 test).

---

### Task 1: Preset logic (pure)

**Files:**
- Create: `src/RackPresets.h`
- Test: `tools/tests/rackpresets/checks.cpp`, `tools/tests/rackpresets/run.py`; add a line to `tools/tests/run_all.sh`

**Interfaces:**
- Produces:
  - `struct BPRackBall { int kind; int id; };` (kind `BP_RACK_GAME` 0: owned `base_ide`; `BP_RACK_CUSTOM` 1: library id)
  - `struct BPRack { Str name; std::vector<BPRackBall> balls; };`
  - `struct BPRackOwned { int id; bool equip; };` (an owned game ball and its `isEquip`)
  - `struct BPRacks { std::vector<BPRack> racks; int active = 0; std::vector<BPRackOwned> restore; };`
    (`active` 0 = Your rack, n = `racks[n - 1]`; `restore`: the game's flags to put back, saved for a crash)
  - `Json BPRacksJson(const BPRacks &)`, `BPRacks BPRacksFrom(const Json &)` (caps: 10 racks, 10 balls, name 24 chars)
  - `struct BPRackPlan { std::vector<BPRackOwned> set; std::vector<int> custom; int missing = 0, over = 0; };`
  - `BPRackPlan BPRackPlanFor(const BPRack &r, const std::vector<BPRackOwned> &owned, const std::vector<int> &library, int slots)`
  - `std::vector<BPRackOwned> BPRackRestorePlan(const std::vector<BPRackOwned> &original, const std::vector<BPRackOwned> &now, const std::vector<BPRackOwned> &weSet)`
  - `bool BPRackChanged(const std::vector<BPRackOwned> &now, const std::vector<BPRackOwned> &weSet)`
  - `BPRack BPRackFromCurrent(const Str &name, const std::vector<BPRackOwned> &owned, const std::vector<int> &liveCustom)`

- [ ] **Step 1: Write the failing tests** in `checks.cpp` (style of `tools/tests/balltex/checks.cpp`: `ok(cond, what)`):
  - JSON round trip of 2 racks (one game + custom mix), `active` 2 and a 3-ball `restore`; 12 racks and 14 balls read
    back as 10 and 10; a 40-character name read back as 24.
  - `BPRackPlanFor`: owned {1 on, 2 off, 3 on, 4 off}, rack {game 2, custom 7, game 9 (not owned), custom 8 (not in
    library), game 4}, library {7}, slots 10 → `set` = {1 off, 2 on, 3 off, 4 on} (every owned ball, its new flag),
    `custom` = {7}, `missing` = 2, `over` = 0.
  - Same rack with slots 2 → `set` has 2 on and 4 off, `custom` = {7}, `over` = 1 (game 4 didn't fit; custom 7 counts
    towards the slots in preset order).
  - `BPRackRestorePlan`: original {1 on, 2 off}, weSet {1 off, 2 on}, now {1 off, 2 off} → {1 on} only (you changed 2).
  - `BPRackChanged` true for that `now`, false when `now` == `weSet`.
  - `BPRackFromCurrent("A", {1 on, 2 off, 3 on}, {5})` → balls game 1, game 3, custom 5.
- [ ] **Step 2:** `python3 tools/tests/rackpresets/run.py` → compile error (no `RackPresets.h`).
- [ ] **Step 3:** Implement `src/RackPresets.h` (inline functions, `Platform.h`'s `Json`; game balls first in preset
  order, customs counted in preset order; `missing` counts entries not owned / not in the library).
- [ ] **Step 4:** run.py → `rack presets: N/N passed`; add `run "rack presets (the switch, what goes back)" python3 tools/tests/rackpresets/run.py` to run_all.sh.
- [ ] **Step 5:** Commit.

### Task 2: Several custom balls live at once

**Files:**
- Modify: `src/shared/CustomBalls.inc` (the `CbLive` section, `CustomBallsTick`, `CbRemoveAll`, `CbKeepInGame`,
  `CbCoreTick`, `CbCoverFor`, `CbProbeTick`, the grip tick, `CustomBallsLine`)
- Test: host compile (`tools/dev/host_check.sh`), iOS build in run_all, emulator (Task 7)

**Interfaces:**
- Consumes: nothing new.
- Produces:
  - `static std::vector<CbLive> sCbLives;` (replaces `sCbLive`; at most `CB_LIVE_MAX` 10)
  - `static std::vector<int> CbWantedIdsLocked();` (the library ids that should be live: `{ sCbActive }` here; Task 3
    makes it the active preset's customs when one is on) — called with `sCbMx` held.
  - `static CbLive *CbLiveById(int id)`, `static CbLive *CbLiveByTex(void *tex)`, `static CbLive *CbLiveByShopId(int sid)`.
  - `static void CbSetEquip(void *item, bool on)` (writes `isEquip`).

- [ ] **Step 1:** Replace `sCbLive` with `sCbLives`: on a library change, rebuild the list from `CbWantedIdsLocked()`
  (keeping the game objects of ids still wanted, removing the others' items and store entries), each with its spec,
  game numbers, release, pin / pinMoved / noThumb as today.
- [ ] **Step 2:** In Practice, add each wanted ball not yet in the game (`CbAdd` per ball, cached look first as today);
  the keep-alive (`CbKeepInGame`), Real core (`mine` = any live ball's shop id), release keeping, look checks and the
  rack-full check go over the list. `CbCoverFor` looks the name up in the list.
- [ ] **Step 3:** `CbGripShow(go, tex)` takes the live ball whose `tex` the sphere wears (`CbLiveByTex`) and uses its
  pin and thumb; `CbGripTick` runs when any live ball has a moved pin or no thumb.
- [ ] **Step 4:** Debug info: `custom balls: live N (ids a, b...) in the arsenal, M on the rack | ...`; the drill part
  stays for the ball in use. Update the two emulator patterns that read `in use N (...)`:
  `custom.balls:.in.use.[1-9]` → `custom.balls:.live.[1-9]`.
- [ ] **Step 5:** host_check, codemap, run_all → all ok. Commit.

### Task 3: The preset engine in the game

**Files:**
- Create: `src/shared/RackPresets.inc` (included right after `CustomBalls.inc` in `src/Game.mm` and
  `android/native/Game.cpp`; `RackPresetsTick()` called from `CustomBallsTick` each frame)
- Modify: `src/shared/CustomBalls.inc` (`CbWantedIdsLocked` asks `RkWantedCustomLocked`), `src/BFShared.h`,
  `android/native/BFShared.h`, `android/native/Jni.cpp`, `src/shared/DebugInfo.inc` (a `rack presets:` line)

**Interfaces:**
- Consumes: Task 1's `BPRacks`, `BPRackPlanFor`, `BPRackRestorePlan`, `BPRackChanged`, `BPRackFromCurrent`; Task 2's
  `sCbLives`, `CbSetEquip`, `CbHolder`, `CbInventory`, `CbInventoryChanged`.
- Produces (all JSON strings, thread-safe, the game work done in the tick):
  - `Str BFRackStateJson()` → `{ "show": bool, "active": n, "names": ["Your rack", ...], "note": "..." }` (`show`: in
    Practice at the rack, at least one preset, menu and pop-ups closed — the platforms add their own menu check)
  - `Str BFRackSelect(int pos)`, `Str BFRackStep(int dir)` (state JSON back)
  - `Str BFRackListJson()` → the presets with their balls' names
  - `Str BFRackChoicesJson()` → `{ "game": [{id, name, on}], "custom": [{id, name}], "slots": n }` (a snapshot the tick
    refreshes every 2 s in Practice)
  - `Str BFRackSaveCurrent(const Str &name)`, `Str BFRackSet(int index, const Str &json)` (index -1: new),
    `Str BFRackRename(int index, const Str &name)`, `Str BFRackDelete(int index)` (list JSON back)
  - `static bool RkWantedCustomLocked(std::vector<int> &ids)` (true with a preset on)
- Behaviour:
  - Entering Practice: record every owned game ball's `isEquip` into `restore` and save `racks.json`.
  - Applying (a dial turn, a rebuild of the inventory, entering Practice with a preset on): `BPRackPlanFor` with the
    owned balls, the library, `InventoryHelper.GetAvailableRackspotSlotCount()`; write `isEquip` per `set`, the
    customs become the wanted live balls (the version bump makes Task 2 add them, each with `isEquip` on), then
    `sNeedRackRefresh = true`. Remember `weSet`.
  - Every 2 s: `BPRackChanged(now, weSet)` → note "Your rack (changed)" and stop enforcing until the next turn.
  - Leaving Practice and at start-up when `restore` is non-empty: `BPRackRestorePlan` → write the flags, clear
    `restore`, save, `CbInventoryChanged(holder, true)`.
  - A position-0 turn ("Your rack") puts the restore plan back without leaving Practice.
- [ ] **Step 1:** Write `RackPresets.inc` with the BF functions over `BFDataDir()/balls/racks.json`, the tick, the
  owned-ball reader (inventory `_items`, `mdl_Item_Ball`, not ours, `base_ide` + `isEquip`) and the debug line
  `rack presets: N saved, on: <name|your rack>, slots S, balls on B, left off O, missing M, applied A, put back P, changed: yes|no`.
- [ ] **Step 2:** Declarations in both `BFShared.h`; JNI commands `rackState`, `rackSelect`, `rackStep`, `rackList`,
  `rackChoices`, `rackSaveCurrent`, `rackSet` (arg `index json`), `rackRename` (arg `index name`), `rackDelete`.
- [ ] **Step 3:** TestBridge / scenario hooks: `bp rackSaveCurrent <name>`, `bp rackStep 1` (Android test bridge
  through the same JNI calls).
- [ ] **Step 4:** CODEMAP descriptions for every new BF function; host_check, codemap, run_all, javac → ok. Commit.

### Task 4: The menu's Racks section, and every custom ball's Drill / RG / diff

**Files:**
- Modify: `src/Menu.mm`, `src/OilUI.mm` (a multi-pick panel `BFShowPick`), `android/java/com/bowlingplus/Menu.java`,
  `android/java/com/bowlingplus/UiKit.java` (`UiKit.pick`)

**Interfaces:**
- Consumes: Task 3's BF functions / JNI commands; `BFShowDrill(id)` and the RG panel (`BFAskNumbers`) for any id.
- Produces: `void BFShowPick(NSString *title, NSArray<NSDictionary *> *items, NSInteger max, void (^done)(NSArray<NSNumber *> *picked))`
  (iOS; items `{ "title", "sub", "on" }`), `UiKit.pick(Activity, String title, JSONArray items, int max, Picked done)`
  with `interface Picked { void done(int[] picked); }`.
- [ ] **Step 1:** Play tab, a "Racks" card under Custom balls: one row per preset (name, ball count, Edit, Rename,
  Delete), "Save this rack as..." (BFAskText for the name, then `BFRackSaveCurrent`), "New rack" (the picker).
  Practice-only note when the snapshot is empty ("Open Practice once to list your balls").
- [ ] **Step 2:** The picker: game balls then custom balls, ticked rows, at most the slot count; Save → `BFRackSet`.
- [ ] **Step 3:** Your balls list: Drill and RG / diff on every custom ball (ids passed through). With a preset on,
  Use reads "Add to <preset>" and adds the ball to it (`BFRackSet`).
- [ ] **Step 4:** javac, run_all (iOS build) → ok. Commit.

### Task 5: The overlay at the rack with the dial

**Files:**
- Create: `src/RackDial.mm` (iOS: `BFRackOverlayTick()` from the menu's timer), `android/java/com/bowlingplus/RackDial.java`
- Modify: `Makefile` (the new .mm), `android/java/com/bowlingplus/BP.java` (its tick), `src/BFShared.h` (iOS declaration)

**Interfaces:**
- Consumes: `BFRackStateJson`, `BFRackStep`, `BFRackSelect`; `BFMenuVisible()`, `BFMenuPickerVisible()` (iOS),
  `Menu.visible()` (Android).
- Produces: the overlay. The name bar: a pill across the rack, 44 pt high, text "<name>" plus "n of N" and the note,
  arrows at its ends; swipe left / right on it steps. The dial: 96 pt at the bottom right (16 pt margins): a dark
  ball (#1b1033) with a cyan ring, three finger holes and a red pin dot on a grip that turns to the current position,
  ten pin-shaped notches round it from -150 to +150 degrees (current cyan, saved white, unused faint); tap: next;
  drag round it: the nearest notch on release.
- [ ] **Step 1:** iOS view (CoreGraphics drawing), shown when the state's `show` is true and the menu is closed,
  refreshed every 0.5 s and after each step.
- [ ] **Step 2:** Android view (Canvas drawing), same rules.
- [ ] **Step 3:** Emulator shot step `shot rack-dial` after two presets exist (Task 7). javac, run_all → ok. Commit.

### Task 6: Drill and RG / diff inside the game's release window

**Files:**
- Create: `src/shared/ReleaseButtons.inc` (included after `RackPresets.inc`)
- Modify: `src/RackDial.mm` and `RackDial.java` (touch areas over the copies), `src/shared/CustomBalls.inc` (the
  window's 3D ball in the grip tick's trees), BFShared.h both, Jni.cpp
- Research first: a research run with `dump_classes '^(RectTransform|Canvas|Camera|RectTransformUtility|Text)$'` to
  confirm `GetWorldCorners`, `Canvas.get_renderMode` / `get_worldCamera`, `Camera.WorldToScreenPoint`,
  `Text.set_text` are kept; record in VERIFIED_NOTES.

**Interfaces:**
- Produces: `Str BFReleaseButtonsJson()` → `[ { "what": "drill" | "rg", "id": libraryId, "x", "y", "w", "h" } ]` in
  screen pixels from the top left (empty when the window isn't up or its ball isn't ours).
- Behaviour: find `ReleaseManager` once (`FindAll`, cached in a Ref, again if dead); when `_isWindowShow` and its
  `ballItem` is a live custom ball: `Object.Instantiate(applyBtn)` twice under its parent, labels "Drill" and
  "RG / diff" (`UIButton._label` → `Text.set_text`), placed in a row above `applyBtn` (y + its height + 12); the copies'
  `UnityEngine.UI.Button` set non-interactable; destroyed when the window hides or shows another ball. The window's
  `Ball` (0x130) joins the grip tick's trees. Platforms poll it every 0.25 s while the menu is closed and put a clear
  touch area on each rect; a tap opens `BFShowDrill(id)` / the RG panel.
- [ ] **Step 1:** The research run; record what's kept.
- [ ] **Step 2:** `ReleaseButtons.inc` + debug line `release window: shown yes|no, ours id|-, copies made C, removed R, last: why`.
- [ ] **Step 3:** Touch areas on both platforms.
- [ ] **Step 4:** Emulator: open the release window for the custom ball (the scenario's `bp releaseWindow` step if the
  bridge can open it, else a shot after `tap` on the rack's style arc) and photograph it. Commit.

### Task 7: Docs, emulator scenario, release

**Files:**
- Modify: `CHANGELOG.md`, `README.md`, `docs/BALL_LIBRARY.md` (a Racks section), `CODEMAP.md`, `VERIFIED_NOTES.md`,
  `tools/emu/scenario.txt`
- [ ] **Step 1:** Scenario: after the second drill, `bp rackSaveCurrent Game balls`, select two custom balls with
  `bp rackSet -1 {...}` ("Custom balls"), `bp rackStep 1`, `expectbp rack.presets:.2.saved.*on:.Custom.balls 60`,
  `expectbp custom.balls:.live.2 120`, `shot rack-dial 640`, `bp rackSelect 0`, `expectbp on:.your.rack 60`.
- [ ] **Step 2:** CHANGELOG [2.0.1] entries (Rack presets, several custom balls, release window buttons; "Not tested
  on a device"), README line, BALL_LIBRARY Racks section, VERIFIED_NOTES (what was kept, what the emulator showed).
- [ ] **Step 3:** codemap, run_all, javac; push to test; cancel the push's short emulator run and dispatch
  `minutes=40`; read the checks and pictures.
- [ ] **Step 4:** Self-review of the whole branch against the spec (no subagents in this project); ledger the findings.
