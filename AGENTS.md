# Working on BowlingPlus (for AI agents and people)

Read `CODEMAP.md` first: how the code fits together, the per-frame tick, who owns what, and an index of every
function. Facts about the game (classes, fields, what was seen on a device) are in `VERIFIED_NOTES.md`.

## Rules

1. **Practice only.** Anything that changes how the game plays runs only in offline Practice and is undone when
   you leave it (or turn it off). Online play, tournaments and the tutorial stay exactly as the game makes them.
2. **No hooks.** The phones aren't jailbroken: poll once per frame, find names at runtime, call game code through
   `Invoke`, read and write fields. No hard-coded addresses; a missing name must turn the feature off, not crash.
3. **Both platforms.** Every feature ships on iOS (`src/`) and Android (`android/`). Game logic goes in a plain
   header in `src/` or in shared code under `src/shared/` (`*.inc`, plain C++, included by both `src/Game.mm` and
   `android/native/Game.cpp` at the same place; `tools/tests/static_checks.py` checks both include each once). The
   Game files hold only what one platform does differently, through helpers declared at the top of
   `src/shared/Core.inc`.
4. **A setting lives in four places**: the `BFConfig` struct in both `BFShared.h` (new fields last), `Engine.mm`
   (load and save) and `Engine.cpp` (`BFConfigJson` and `BFConfigSet`), with the same key string.
5. **One writer** for each thing in the ownership table (`CODEMAP.md` section 7). Add a row when you add one.
6. **Test what can be tested on a computer**: write the logic as a small function with plain arguments, add a
   check under `tools/tests/` that runs the live code, and watch it fail before you make it pass.
7. **Keep the map current**: give every new function a one-line comment above it, describe new ticks and `BF*`
   functions in the hand-written half of `CODEMAP.md`, then run `python3 tools/codemap/gen.py`.
8. **Before you finish**: `sh tools/tests/run_all.sh` must end with every line `ok`.
9. **Release notes**: every change gets a line in `CHANGELOG.md` (plain words, what the player notices), and
   whatever wasn't seen on a phone goes under "Not tested on a device". The version is the same in `control`,
   both `BFShared.h`, `android/java/com/bowlingplus/BF.java`, `CHANGELOG.md` and `README.md`.
10. **Debug info**: anything that runs per throw gets a counter or a line in `BFDebugInfo` (Copy debug info), so a
    device test can show whether it ran.
11. **The game replaces its own data**: coming back from the background it reconnects and rebuilds its store and
    inventory from its server, and leaving Practice reloads the lane. Anything BowlingPlus puts into the game's data
    (a store entry, an inventory ball, a skin, a setting the game also writes) must be checked while it's needed and
    put back if it's gone, with a count in debug info (`CbKeepInGame` is the pattern: 2.0.1's custom ball froze at
    the line when the store was rebuilt without it). The emulator trial is offline, so it can't see the server's
    rebuild: give it a test command that does what the game does (`ballTestStoreRebuild`) and a scenario step that
    uses it, then a `nolog` / `expect` check that the thing still works afterwards, and a check first that what it
    needs happened (a ball in the hand before a throw), so a check can't pass for nothing. The trial's new guest
    account has no ball in the hand (`ball -1`) until the game reconnects; after its `background` step it does (the
    custom ball, thrown): put throw checks after that.

## Commands

```
python3 tools/codemap/gen.py         # rebuild the generated half of CODEMAP.md
sh tools/tests/run_all.sh            # every check (GitHub Actions runs the same; builds wait for it)
sh tools/dev/host_check.sh           # Android native compile + link on the host
```
