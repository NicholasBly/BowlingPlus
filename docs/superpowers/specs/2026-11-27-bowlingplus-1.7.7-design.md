# BowlingPlus 1.7.7 design

Built on 1.7.6 (the `test` branch, commit `10b0a6b`). Written 2026-11-27.

## Why

- **Practice that feels like a real lane.** On TV, with the oil colored in, you can watch the track area dry up
  into a curve over 3-4 games, and the ball you throw (reactive, urethane or plastic, how fast, how many revs)
  decides how fast that happens. The game doesn't do that: every ball moves 20 % of the oil it rolls over one cell
  further down the lane, the same for every ball, so the lane gets a small worn patch near the release and some oil
  pushed down, but the thick oil never thins out.
- **Settings that stick.** Sometimes BowlingPlus's settings go back to the defaults when the app starts.
- **A codebase AI agents can work on safely.** A code map that explains how everything fits together and is
  checked on every push, and builds that only run once the checks pass.

## Goals

1. Settings never reset on their own (iOS and Android).
2. **Realistic oil** (Practice): the ball wears the lane like a real ball, depending on its cover (reactive,
   urethane, plastic), speed and revs (including BowlingPlus's RPM boost). Over 3-4 games the track area visibly
   dries into the ball's curve, oil is carried down past the pattern, and the lane plays differently because of it.
3. **Ball types from real specs**: every ball in the game gets reactive / urethane / plastic from its real
   counterpart (the game's balls are Storm, Roto Grip and 900 Global products).
4. **Don't re-oil** (Practice): a new game keeps the worn lane. Only applying a pattern, picking a different one,
   or "Re-oil now" puts fresh oil down. The worn lane survives closing the app.
5. **Oil rings on the ball** (Practice): the ball carries the oil it picked up as rings on its surface (stripes
   that follow its spin axis and flare), shown on the ball, and a ball that still has oil on it skids a little
   more until it's wiped (a Wipe button) or the oil soaks in.
6. **Custom RPM**: tap the RPM number to type the exact rev rate you want.
7. **Code map** (`CODEMAP.md`) and an agent guide (`AGENTS.md`), kept current by a check.
8. **Builds wait for the checks**: the iOS and Android builds only run after every check passes.

## Non-goals

- Anything outside offline Practice. Online play, tournaments and the tutorial stay exactly as the game makes them.
- Lab-grade oil science. The model is physically shaped (pickup, absorption, carrydown, flare) and tuned to look
  and play like real transition; its numbers are named constants that can be tuned after device testing.
- New UI frameworks or a menu redesign.

## Anti-goals (would make this a failure even if it works)

- Worn or custom oil leaking into online play (the pattern grids are shared objects; every swap must be undone when
  leaving Practice).
- A new settings store that loses anyone's existing 1.7.6 settings, custom oil patterns or pin pictures.
- Oil that looks real but makes the ball jumpy (friction that changes in big steps from one frame to the next).
- A code map that quietly goes out of date.

## Constraints

- **No hooks** (non-jailbroken phones): BowlingPlus polls once per frame, calls game code through
  `il2cpp_runtime_invoke`, and reads/writes fields and statics. The game's own oil code can't be replaced, only its
  data (the grids, the `displacement_percent` static) changed between frames.
- **Two platforms.** iOS (`src/*.mm`) and Android (`android/native/*.cpp` + Java UI). New pure logic goes in plain
  C++ headers in `src/` (Android's CMake already includes `../../src`), so both platforms compile the same file
  and the host tests compile it too. Game glue that must match goes in byte-identical shared blocks
  (`tools/tests/static_checks.py` checks them).
- **No device here.** Everything new logs to Copy debug info, and the changelog lists what wasn't seen on a phone.
- **The game's files aren't in this repo** (and can't be downloaded from this workspace). The ball list comes from
  the server's shop data at runtime and from the skin catalog in `sharedassets0.assets`.

## 1. Settings that reset on launch

**What happens today.** iOS keeps every setting in one `NSUserDefaults` key (`BowlingPlus.config.v1`), the same
store the game's Unity `PlayerPrefs` and the Facebook SDK use. `BFLoadConfig` runs when the app becomes active (or
4 s after launch), but nothing stops a save before that load, and several saves happen on their own at startup
(the privacy page watcher, invisible oil's `oilShowOrig`, the ramps best score, spare-mode masks). Android keeps
`config.json` in its own folder with an atomic rename, but without `fsync`, and a file that doesn't parse loads as
defaults and is then overwritten by the next save.

**Likely causes** (all three are closed by the design below):
1. A launch where the saved settings couldn't be read (iOS can start the app in the background, or before the
   phone's first unlock after a restart, when app data is still locked), followed by an automatic save that writes
   the defaults over the real settings.
2. The game clearing its own preferences (Unity's `PlayerPrefs.DeleteAll` on iOS clears the whole
   `NSUserDefaults` domain), which takes BowlingPlus's settings, oil patterns and pin library with it.
3. Android: a power loss or crash right after a save leaving an empty `config.json` (rename without `fsync`), then
   defaults saved over it.

**Design.**
- A settings file of BowlingPlus's own: iOS `Library/Application Support/BowlingPlus/config.json`, Android the
  existing `files/BowlingPlus/config.json`. Same JSON keys as today. Written atomically (temp file, `fsync`,
  rename), with the previous good copy kept as `config.bak.json`.
- Load order: `config.json`, then `config.bak.json`, then (iOS) the old `NSUserDefaults` keys. The first one that
  parses wins. iOS still mirrors every save into `NSUserDefaults`, so going back to 1.7.6 keeps the settings.
- **Never save before a good load.** `BFSaveConfig` does nothing until `BFLoadConfig` has either read settings or
  confirmed there are none (first launch). A save asked for too early is counted and done right after the load
  (the change is kept, merged on top of what was loaded).
- iOS starts BowlingPlus only once the app is active and its data is readable
  (`UIApplication.isProtectedDataAvailable`); a background or locked launch waits for
  `UIApplicationProtectedDataDidBecomeAvailable` / did-become-active.
- The same protection for the other `NSUserDefaults` data BowlingPlus owns (custom oil patterns, pin library):
  they get a file copy too (`oil_patterns.json`, `pin_library.json`) that's used if the defaults copy is missing.
- Copy debug info: `settings: from file|backup|defaults|none, keys N, saves N, early saves N, launch active|background, data locked 0|1`.
- Checks: a host test runs the real load/save code (the pure part, in `src/BPConfigStore.h`) against a fake disk:
  corrupt file -> backup used; locked data -> nothing saved; early save -> kept and saved after the load; old
  `NSUserDefaults` keys migrated; every key round-trips.

## 2. Realistic oil

### What the game does (from `VERIFIED_NOTES.md` section 11)

- Each pattern has a live grid `OilMatrix[board, row]` (39 boards x 240 rows, a row is 3 in) and a clean copy
  `_sourceOilMatrix`. A new game copies the clean copy back.
- `BallSoundManager.OnCollisionStay` reads the friction from the cell under the ball, then
  `redistributeOil` moves `displacement_percent` (0.2) of the previous cell's oil into the current cell, for every
  cell between the last contact and this one. Nothing is absorbed, nothing depends on the ball.

### The model (new, `src/OilWear.h`, pure C++, shared by both platforms and the tests)

The ball is a sphere with an **oil map on its surface** (32 x 16 cells, about 2 cm each, an oil track's width, in the ball's own frame). Each frame while
the ball rolls on the lane, BowlingPlus walks the lane cells between the ball's last and current contact (one row
at a time) and, for each step:

- **Which part of the ball touches.** The contact point in the ball's frame is `R^-1 * down`; between two frames
  it moves along a circle around the spin axis (`omega`), so the touched ring is traced exactly, sub-stepped every
  10 degrees (a full turn at most per frame). **Flare**: the axis also migrates a little each revolution
  (`flareDegPerRev` by cover), so new, dry rings come into contact, like real track flare. That is what leaves
  separate stripes rather than one line.
- **Pickup** (lane -> ball): `picked = pick[cover] x speedFactor x revFactor x oil(cell) x (1 - ring / capacity)`.
  - `speedFactor = clamp(sqrt(7.6 / speed), 0.6, 1.6)`: a slow ball spends longer on each cell and takes more.
  - `revFactor = clamp(sqrt(omega x R / speed), 0.55, 1.8)`: more revs drag more fresh ring over each cell.
    Uses the real spin, so BowlingPlus's RPM boost counts.
  - Saturation: an oily ring takes up less.
  - The contact patch is about a board wide: the pickup is split between the two nearest boards by position.
- **Absorption** (ball -> gone): each ring cell loses `absorb[cover]` per metre rolled into the cover. Reactive
  resin soaks oil up; urethane a little; plastic almost none. This is what really dries the track.
- **Laydown / carrydown** (ball -> lane): each touched ring cell gives back `lay[cover] x ring x dryness(cell)` per
  metre, `dryness = 1 - oil / (oil + 10)`, so the oil the ball carries comes off where the lane is drier: past the
  pattern's end (carrydown) and on the dry boards. Plastic and urethane carry more down than reactive.
- **Grip from an oily ball**: where the touching ring is oily, the friction is a little lower
  (`1 - gripLoss[cover] x min(1, ring / capacity)`), averaged over the frame and smoothed (at most 3 % change per
  frame). Applied through `InventaryData.rpmFactor`, combined with the RPM boost's grip by one owner (see the
  ownership rule below).
- **Between shots**: a share of each ring soaks in (`soak[cover]`, per throw). The Wipe button clears it.

Values as built (tuned against the targets below in `tools/tests/oil`; the first guesses, 0.06 / 0.04 / 0.02 pickup and 30 / 22 / 14 capacity, left the track at 80 % after 3 games; tune again on a device):

| | reactive | urethane | plastic |
|---|---|---|---|
| `pick` (share of a cell's oil per row step) | 0.140 | 0.090 | 0.040 |
| `absorb` (per metre) | 0.12 | 0.03 | 0.005 |
| `lay` (per contact of a ring cell) | 0.10 | 0.16 | 0.22 |
| `capacity` (oil a ring cell holds) | 50 | 35 | 20 |
| `flareDegPerRev` | 2.0 | 1.2 | 0.3 |
| `soak` (share per throw) | 0.35 | 0.10 | 0.02 |
| `gripLoss` at a full ring | 0.20 | 0.15 | 0.10 |

**Wear speed** (menu): Real (x1), Faster (x2), Fastest (x4) scales pickup and laydown, for people who want to see
the transition in one game.

**Targets the checks hold it to** (a host test throws whole games at a fresh house shot through the model):
- 30 reactive throws at 17 mph / 350 rpm along a curved line (with a +-1.5 board spread): the track area from
  10 to 35 ft loses 35-70 % of its oil; boards 6+ boards away from the track keep 95 %+; oil appears past the
  pattern end in the track (carrydown, at least 0.3 per cell even for reactive, which carries the least).
- Plastic removes less than half of what reactive removes; urethane is in between; plastic carries the most down.
- A slower ball (14 mph) removes more in the first 20 ft than a faster one (20 mph).
- More revs remove more.
- Oil is conserved: lane before = lane after + on the ball + absorbed. No cell goes negative or past 99.99.

**In the game** (`OilWearTick`, Practice only, setting `oilReal`):
- While it's on, the game's `displacement_percent` is set to 0 (restored when it's off or outside Practice), so
  only the new model moves oil. If the static can't be found, the model still runs and debug info says so.
- The ball's lane cell uses the game's own mapping: `board = round((x + W/2) / W x boards)`, `row = round(y / L x
  rows)`, with W and L read from `GameParams` (the field names are confirmed by the resolver at runtime and shown in
  debug info; fallbacks are the scene's lane, 1.054 m and 18.288 m).
- After each shot, the lane's oil drawing is refreshed (like "Show oil breakdown"), unless invisible oil is on.
- Debug info: cover and how it was decided, last throw's oil picked / absorbed / laid down, track depletion so far,
  ring oil, grip factor, `displacement_percent` found and value.

## 3. Ball types

- `src/BallCovers.h`: a table from real product names to cover type, researched from the makers' and retailers'
  spec sheets (sources listed in `tools/dev/balls/BALL_TYPES.md`). Matching is on the normalised ball name,
  longest match first, then keywords that only appear in one kind:
  - plastic: `poly`, `polyester`, `plastic`, `clear` (Clear Storm, Clear Poly), `ice` as a word (Ice, Ice Storm,
    Polar Ice), `onyx` (900 Global Onyx), `spare tire`, `squad rg`, `viz-a-ball`, `spare`.
  - urethane: `urethane`, `78/u`, `pitch` (Pitch Black, Pitch Purple, Pitch Blue, Fast Pitch, Fever Pitch), `mix`
    (Storm Mix: U1S urethane), `rubicon uc3` (Tour-ethane), `bullseye`, ` tank`, `zen u`.
  - Traps found in the research: "UC" in Roto Grip names means Ultimate Concept (Rubicon UC2 is pearl reactive,
    UC3 is urethane); "Honey Badger" is reactive but "Honey Badger Urethane" and "Honey Badger Yellow Poly" are not;
    "Match Up" is Storm's reactive line.
  - Everything else: reactive (the game's balls are mostly Storm / Roto Grip / 900 Global reactive balls).
- The full game list: `tools/dev/balls/list_balls.py` reads the skin catalog (`sharedassets0.assets`) or a game
  dump and prints every ball with the type the table gives it, flagging the ones that fell through to the default.
  The build workflow can run it when it has the game IPA. In the app, Copy debug info lists every shop ball and its
  type, so the table can be finished from one paste.
- **Override**: the menu shows the ball in your hand and its type, and lets you set it (Auto / Reactive /
  Urethane / Plastic), saved per ball name in `ball_covers.json`.

## 4. Don't re-oil

- Setting `keepOil` (Practice, off by default).
- **How**: the game's new-game reset copies `_sourceOilMatrix` over `OilMatrix`. While Don't re-oil is on, after
  every shot BowlingPlus copies the worn live grid into `_sourceOilMatrix` (keeping its own clean copy first), so
  the game's own reset puts the worn lane back. This is the same mechanism custom patterns already use
  (`sCustomBackup` / `RestoreCustom`).
- **Fresh oil only when**: you tap **Re-oil now**; a different pattern is selected; or you leave Practice (the clean grid goes back at once, so online always gets fresh oil). Turning
  Don't re-oil off puts the clean grid back for the next new game.
- **Custom patterns**: the clean copy kept is whatever was the clean grid when the wear started (the custom pattern
  if one was on), and it's restored before custom oil restores the game's own pattern, so the two never fight.
- **Invisible oil**: with Don't re-oil on it keeps its hidden pattern across games (no new random pick) until
  re-oil.
- **Closing the app**: the worn grid is saved (`kept_oil.bin`: pattern key, grid size, values) after each shot and
  put back the next time Practice opens with the same pattern.
- Ownership rule: one function owns writes to `_sourceOilMatrix` per pattern (a small stack: game's original ->
  custom -> worn). Recorded in the code map.

## 5. Oil rings on the ball

- The ring oil is the ball surface map from section 2, one per ball (by the ball's item id), so switching balls
  keeps each one's rings.
- **Visual**: a sphere slightly bigger than the ball (a Unity primitive), child of the ball you see (in your hand
  and rolling), with a see-through material and a texture drawn from the ring map (dark amber, opacity by how much
  oil). The texture is redrawn after each throw (and when wiped). Which see-through shader the game ships isn't
  known yet: BowlingPlus tries `Sprites/Default`, `UI/Default`, `Legacy Shaders/Transparent/Diffuse`,
  `Mobile/Particles/Alpha Blended` in that order and logs which one it got; with none, the rings still work, they're
  just not drawn, and debug info says so. Which object draws the rolling ball (`sphere_render`, `ballRenderer`) is
  checked the same way.
- **Feel**: the grip from section 2. **Wipe** button (menu, and a WIPE button with the LOFT panel's STATS and
  BACKUP) clears the ball in your hand. Optional "Wipe after every throw".
- Settings: `oilRings` (draw them), on by default when realistic oil is on.

## 6. Custom RPM

- Tap the RPM value next to the Ball spin slider (iOS and Android) to type a rev rate: the rpm a full-spin throw
  (600, the game's cap) becomes. Allowed 100-10,200 rpm. The multiplier is `rpm / 600`, so values under 600 slow
  the ball's spin down (a 300 rpm stroker is 0.5x). The slider still moves in 0.5x steps; a typed value sits
  between steps and the label shows it exactly ("1.25x (600 -> 750)").
- `spinMult`'s lower limit becomes `BF_MIN_SPIN` (100/600); the spin code multiplies whenever it isn't 1x.

## 7. Code map and agent guide

- `CODEMAP.md` at the top of the repo, two parts:
  1. **Written by hand** ("the brain"): what BowlingPlus is; the file layout (iOS, Android native, Android Java,
     shared headers, shared blocks); startup; the per-frame tick and the order its parts run in; each subsystem
     (purpose, entry points, its settings keys, the game objects and fields it touches, what it undoes when you
     leave Practice, its tests); patterns used everywhere (`Ref` / `Seek`, `Invoke`, field offsets by name, Practice
     gating, "safe" moments, shared blocks); **ownership rules** (who may write `rpmFactor`, `_sourceOilMatrix`,
     `OilMatrix`, the config); how to add a setting, a tick, a shared block or a check.
  2. **Generated** by `tools/codemap/gen.py`: every function on both platforms (file, name, one line from its
     comment), every per-frame tick and who calls it, every setting key with its struct field and comment.
- `python3 tools/codemap/gen.py --check` runs in the checks: it fails if the generated part is out of date, or if a
  tick or a public `BF*` function isn't mentioned in the hand-written part. That's what keeps the map updated on
  every change.
- `AGENTS.md` (and `CLAUDE.md` pointing to it): read the code map first; the rules (Practice only, no hooks, shared
  blocks identical, a setting needs four places, regenerate the map, run the checks, changelog entry, version
  everywhere); where the game facts live (`VERIFIED_NOTES.md`).

## 8. Builds wait for the checks

- `checks.yml` becomes callable (`workflow_call`) as well as running on push and pull request.
- `build.yml` and `build-android.yml` get a `checks` job (calling it) and their build jobs `needs: checks`, so a
  failing check stops the build and no IPA/APK is made or sent to Signulous.
- For merges to also be blocked: turn on branch protection for `main` and `test` with "Checks" required (GitHub
  settings; can't be done from here).

## Approaches considered

- **Oil wear: tweak the game's own model** (change `displacement_percent` by ball) vs. **replace it** (set it to 0
  and run our own). The game's rule can only move oil forward from cell to cell; it can't absorb oil or depend on
  the cover, so it can't make the drying curve. Picked: replace it, Practice only.
- **Oil wear after the throw** (from the recorded path) vs. **during the throw** (each frame). After the throw is
  simpler, but the oily-ball grip and the carrydown the ball meets on the same shot need it live. Picked: each
  frame, walking every cell in between, so it doesn't depend on the frame rate.
- **Lane wear and ball rings as two features** vs. **one model**. They're the same oil: what the ball picks up is
  what's on its rings and what it lays back down. Picked: one model (`OilWear.h`), two switches.
- **Don't re-oil by restoring the worn grid after the game resets** (detect the reset) vs. **writing the worn grid
  into the clean copy** (the game's reset then does nothing visible). Picked the second: nothing to detect, no
  frame with fresh oil, and it's the mechanism custom patterns already use safely.
- **Ball types: a guess from the game's stats** vs. **real specs by name**. The game has no cover field; the
  stats (power, hook, length) don't separate urethane from a weak reactive. Picked: real specs, keyword rules for
  the few urethane and plastic lines, a per-ball override.
- **Custom RPM: a fixed rpm for every throw** vs. **the rpm a full-spin throw becomes**. Picked the second: it
  keeps your swipe in charge (a softer swipe still spins less), and it's the same number the label already shows.
- **Code map: hand-written only** vs. **generated only** vs. **both with a check**. Hand-written drifts; generated
  can't explain why. Picked both, with the check.

## Calls I made (correct any of these)

- Realistic oil, Don't re-oil and oil rings are separate switches, all off by default except rings (on with
  realistic oil). Wear speed defaults to Real.
- The worn lane survives closing the app.
- Typed RPM is "what a full-spin throw becomes", 100-10,200.
- Re-oil happens on a pattern *change* or Re-oil now (re-applying the same pattern doesn't re-oil: the game's restart can't be told apart from a new game from outside).
- Order of work: code map + checks, settings fix, custom RPM, oil model + ball types, Don't re-oil, rings.

## Left to the builder

- The exact names of the `GameParams` lane width / length statics and the class holding `displacement_percent`
  (resolved by name at runtime, with fallbacks, and shown in debug info until confirmed from a dump).
- Which renderer draws the rolling ball, and which see-through shader exists (tried in order, logged).
- Tuning the constants on a device.
