# BowlingPlus test plan

Two parts: checks that run on a computer (on every push in GitHub Actions, or locally in a couple of minutes), and
a list to go through on a phone before a release. The first part runs the live code: the checks cut the real
functions out of the shared game code (`src/shared`, as `android/native/Game.cpp` includes it), `src/MenuButton.mm` and `ButtonSpot.java` and run them against fake
games and screens, so they test what ships, not a copy. They can't test what the game itself does (that's what
the second part is for), and every fake says which game behaviour it assumes.

## Part 1: on a computer

`sh tools/tests/run_all.sh` (needs python3 and g++; javac/java for the Android half of the menu button check).
GitHub Actions runs the same script on every push and pull request (`.github/workflows/checks.yml`); the iOS and
Android build workflows also compile both platforms for real (Theos with the iOS SDK, Gradle-free Android build
against the SDK's own android.jar).

| Check | What it catches |
|---|---|
| `tools/tests/static_checks.py` | A shared block (the code both platforms run, byte for byte) that drifted on one side; a setting saved but never read back, read but never saved, set from the Android menu but unknown to the native side, or present on one platform only; the settings struct out of step; the version not the same in `control`, both `BFShared.h`, `BF.java`, the changelog and the README; a workflow that doesn't parse or runs a file that isn't there; a Python tool that doesn't compile. |
| `tools/dev/host_check.sh` | Android native code that doesn't compile or link (stub JNI/Android headers, `-Wall -Wextra`, format strings checked), or exports more than `JNI_OnLoad`. |
| `tools/dev/ios_order_scan.py` | An iOS static function used before it's declared (broke the 1.6.1 iOS build). |
| `tools/tests/config/run.py` | Settings that reset: the live Android load/save (`Engine.cpp`) against real folders and the shared rules (`src/BPConfigStore.h`) iOS uses: first launch, a broken `config.json` (backup used, or kept aside as `config.bad.json`), settings that exist but can't be read (never saved over), a save before the load (refused), every key saved and read back. Checked against 1.7.6's code: 7 of its checks fail there. |
| `tools/tests/spin/run.py` | Typed RPM (`src/SpinInput.h`, used by both menus): "750", "300 rpm", "2x", decimal and thousands commas read right; empty, text, 0, negative, nan and trailing junk ignored; values held to 100-10,200 rpm; the label text. |
| `tools/tests/oil/run.py` | Realistic oil (`src/OilWear.h`): whole games at a fake house shot. 30 reactive throws leave the track from 10 to 35 ft with 30-65 % of its oil while boards 6+ away keep 95 %+, and carry oil past the pattern; plastic removes less than half of what reactive does and carries the most down, urethane in between; a slower ball removes more in the first 20 ft; more revs remove more; Fastest wear speed wears more; oil conserved every frame, no cell under 0 or over 99.99; 10,000 rpm at 30 Hz stays bounded; a ball in the air, the gutter, off either end or moved 3 m wears nothing; an oily ball loses grip (at most `gripLoss`, at most 0.03 a frame). `tools/dev/oilwear/render.py` draws the lane after 0-4 games. |
| `tools/tests/balls/run.py` | Ball types (`src/BallCovers.h`): the urethane and plastic lines by name, the look-alikes that are reactive (Rubicon UC2, Honey Badger, Match Up, "Icon", "Mixer"), names written differently, unknown balls reactive by default. |
| `tools/tests/keepoil/run.py` | Don't re-oil, the oil push and the grip owner: the live `KeepOilDecide`, `OwDispZero` and `OwGripWant` cut from the shared code (`src/shared/RealisticOil.inc`): the worn lane kept after every shot and across new games, fresh oil for a different pattern or Re-oil now, the clean oil back when switched off or leaving Practice; the game's push at 0 only with realistic oil in Practice; the RPM grip and the oily-ball grip multiplied, each only while active. |
| `tools/tests/rings/run.py` | Oil rings: the ring picture (`ow::RingTexture`) clear for a clean ball, an oily ring shown all the way round with no seam; the PNG writer (`src/TinyPng.h`) decoded by Python's zlib to exactly the picture. |
| `tools/tests/bptex/run.py` | The drawn Match Up BP skin (`MatchUpBPTexturePNG`, `src/shared/BPTexture.inc`): a valid 512 x 512 PNG (decoded with Python's zlib), opaque, in the icon's colours, the two halves the same as the game's ball sheets, navy bands and silver highlights both showing. |
| `tools/tests/quickbar/run.py` | The Quick bar (`src/QuickBar.h`): the default buttons for someone coming from 1.7.7, Wipe only with Realistic oil, no bar when nothing chosen can show, bits from a newer version ignored, every button named. |
| `tools/tests/ticktime/run.py` | Copy debug info's `tick:` line (`src/TickTime.h`): the average and slowest frame of BowlingPlus's own per-frame work per 600 frames, and the slowest since start. |
| `tools/tests/diffview/run.py` | The diff viewer's generator (`tools/diffview/gen.py`): the menu read from `src/Menu.mm` (rows, their settings and controls, rows placed through variables, cards of buttons), functions found in code, hunks cut at long unchanged runs, files in plain groups, renamed rows followed, a change's sentence from its commit message, and the last commit built end to end. |
| `tools/tests/traj/run.py` | The trajectory line and the replay's notch fix (`src/Trajectory.h`): each color, opacity, soft edges, fade and length in the line's picture; width 0.25x-3x of the game's 0.05; no move for an iPhone 8 (20 pt) or no inset, the notch / Dynamic Island share of the screen (never over 12 %), and the top edge coming down with the bottom staying for any pivot. |
| `tools/tests/shotkeep/run.py` | Keep board, camera stays put and replay sound (`src/ShotKeep.h`), through a throw as the game does it (each ball its own spot; shoes not showing aren't moved): the board you started from back after the walk-up drift and the game's own placement (and again, no creeping), off leaves the game's spot, your own dragging wins, the game moving the shoes again soon after is undone; the camera frozen from release to the next ball in hand, freed when switched off mid-throw, and after a throw that never ends. |
| `tools/emu/nop_hints.py --selftest` | The emulator trial's patch: `SEVL` / `WFE` made NOPs only in an ELF's executable segments and only at instruction boundaries. |
| `tools/dev/pinsim/run.py` | Pin turns and the strike count: 46 checks against a lane that racks like the game's decoded `UpdatePinPositions` and sweeps the standing pins away after the count like its pinsetter (seen in the emulator, `tools/emu/pintrace.txt`). |
| `tools/tests/rack/run.py` | Obstacles: a new layout only for a new rack. Whole games through a fake game whose `_kegsUp` behaves like the real one (written only when it racks; after a strike all ten up directly): strikes, open frames, redos (a ball off the lane), gutters, the 10th frame (strike, spare, gutter, open), a pinsetter that moves the pins late, scene changes, a kind switched off, restarts, the game's frame number moving late, and the frame fields not found. Mutation-checked: the rule up to 1.7.6's second build fails 6 of its checks. |
| `tools/tests/stools/run.py` | Barstools: 187,488 throws over every stool layout (30-144 Hz, 4-10.5 m/s, straight and hooking both ways, 31 aims across each stool) with a fake ball the engine moves by its velocity: every ball that comes within reach is bounced, never goes on into the stool, never heads back up the lane more steeply than 1 in 2 or more than 1 m, never speeds up, and ends in the gutter before the pins; a ball that stays clear is never bounced. Against the second 1.7.6 test build's code it finds 1,251 balls rolling through a stool and 132 crossing one into the gutter. |
| `tools/tests/ball/run.py` | Loft: 9,300 releases (1-16 ft, 4-11 m/s, let go 0-40 cm up) land within 1 cm of the setting or are held by the 1 m cap, never aimed down faster than 1 m/s. Landing: 1,200 landings at 30-144 Hz at any phase, every hop of 2 cm or more caught before its top; a rolling ball never touched. |
| `tools/tests/button/run.py` | The menu button's spot on six iPhones (Dynamic Island, notch, neither) and six Android screens (punch hole, notch, corner hole, status bar, content below the cutout): always on screen, never over the island or cutout, a saved spot stays put, up to the top away from the cutout, held below the top over no more than the cutout's width. |
| `tools/codemap/gen.py --check` | `CODEMAP.md` out of date (a function added, removed or renamed without rebuilding the map), or a per-frame tick or public `BF*` function that the map's hand-written half doesn't describe. |

When the game updates, also rerun the tools that read its binaries (`tools/dev/README.md`): `pinhook/check.py`,
`physrate/check.py`, `il2cpp_meta.py`, and `ramps/make_ramps.py --check-only` (needs pinlab built).

A new shared block goes in the `SHARED` list in `static_checks.py`; a new setting needs its key in both
`Engine.mm` (load and save) and `Engine.cpp` (`BFConfigJson` and `BFConfigSet`). Logic that can be tested on a
computer is easier to keep testable as a small function with plain arguments (`RoRackDecide`, `LoftVz`,
`DampBounced`, `BFButtonSpot`, `ButtonSpot.clamp`).

## Part 2: on a phone

Go through this on one iPhone and one Android phone with the build that's about to ship. For each problem: what
you did, what you saw (a screen recording helps most, slowed down for anything that lasts a frame), and **Copy
debug info** right after it.

### Ramps & obstacles (Practice, game mode Ramps & obstacles)
1. **No re-rolls.** Throw a ball off the far edge onto the next lane (the game gives the shot back): the layout
   stays. Do it three times. Throw a first ball into the gutter: the second ball gets the same layout. Debug info:
   `same rack` goes up each time, `builds` doesn't.
2. **A new layout for each new rack:** after every strike and every finished frame. In the 10th frame: a new one
   after a strike or a spare, the same one after a gutter or a redo. Debug info: `last-frame pins knocked` goes up
   after a 10th-frame strike or spare.
3. **Leave and come back mid-frame** (open the pattern screen, or go to the menu and back): the same layout comes
   back for the second ball.
4. **Barstools:** roll at both edges of each stool and straight at the middle, slow and fast, and between the two
   stools of a pair side by side (Squeeze, The gate, Back gate): it bounces off into the gutter every time (head-on:
   back a little and to the side), never through and never stuck to a stool's front (`stool passes` stays 0). The sweeper's blue banner is never drawn over a
   stool, its pin or a gate (with obstacles on the lane the banner may show the bar's frame over its ends again, as
   before 1.6.9).
5. **Gates and ramps:** a ball through the opening scores; a ball off a ramp's edge or into a gate scores 0.
6. **Replays** of each kind show the layout the shot was bowled on, and the ball never shows up away from where it
   was (watch the first frames: no ball floating behind the foul line).

### Throwing, loft and landing (Practice)
1. With loft 0 and with loft 4, 8 and 16 ft, with Ramps & obstacles on and off: the ball leaves the hand at the hand
   (record at the highest frame rate and step through the release). Debug info `damped` only goes up after a loft
   landing, not on ordinary throws.
2. A lofted ball lands about where the setting says (count boards/arrows) and doesn't hop after landing. A slow
   ball with a long loft comes down short (`capped` goes up).
3. Left-handed (Practice fun, and the Quick bar's HAND button): the bowler switches hands and the ball hooks the
   other way, the same as the game's own Settings switch, which shows the change too (and back). Debug info's 1.7.5
   line: `hand 1` is left.
4. Hide ball stats (Play tab, Arsenal; or the Quick bar's STATS while holding the ball): the stats go from the ball in
   your hand at once and from the rack's balls, **the board number on your shoes still shows**, and the Arsenal's ball
   list is unchanged. Off: they're back. Debug info's 1.7.5 line: `stats hidden=1 (the game's level N...)`.

### Menu button (Display & startup: on-screen menu button)
1. Drag it slowly along the very top edge from one side to the other: it goes up to the top on both sides of the
   Dynamic Island / notch / camera hole and slides round it under the middle, without sticking at a line lower down.
2. Leave it at the top left, close and reopen the game: it's in the same place. Same for the top right and a spot
   under the island.
3. Android: with the status bar showing and hidden (swipe down from the top, let it hide).

### High frame rate (Display & startup)
1. The FPS counter shows the screen's top rate (the line under the switch says what the phone reports). iOS needs
   the patched IPA (`plist120=1`).
2. Android: open the menu and scroll: smooth at the top rate, with High frame rate on and off.

### Sound with the ringer off (1.8.2, iPhone; Setup tab, Fixes)
1. Ringer switch on silent, Sound with the ringer off on: the game's sound plays, the volume buttons change it, music
   from another app keeps playing. Off: silent on silent, as the game does. Debug info's `ringer:` line.

### Custom balls and Real core (1.8.2; Play tab, Custom balls)
1. Tap the ready-made **Zero Mercy Solid**: "Found Zero Mercy Solid, getting its picture", then "Added Zero Mercy Solid:
   Hook 9.5, Length 6, Power 7, 2000 grit | RG 2.524, diff 0.053, asym 0.020 | reactive". It's the ball in use: the
   spinning ball under the status shows it (drag it to turn it), with what was read from Hammer's page under it. Same for
   **Zero Mercy Tour** (Hook 6.5, Length 5.5, 1000 grit). Paste `https://www.stormbowling.com/storm-ion-max-pearl-bowling-ball`:
   "getting its 360° view (6/30)..." then "Added Ion Max Pearl (from its 360° view)"; its logo and pattern all round.
2. The library lists each ball with Use / Remove; Use another and the preview changes. "In use" again: none is used.
3. Practice with a full rack: the ball goes in the arsenal, not the rack, and the menu says the rack is full. Take a ball
   off the rack in the Arsenal and put the custom one on: no restart needed. With room: it's on the rack right away.
4. No white ball any more: the ball coming back to the rack, picking it up, and the release screen (stroker / two-handed)
   all show its look at once (debug info: `skin cache sets` above 0).
5. Set it to two-handed (or change tilt / RPM), leave Practice, come back (and restart the app): still two-handed.
6. Use my own picture: a ball photo (round, plain background) becomes its look the same way; any other picture is
   wrapped round it. Website's picture puts the made one back. Both change the ball in the game without leaving Practice.
7. Leave Practice (a challenge or the main menu): it's gone from the arsenal, and the ball you hold is one of your own.
8. Real core on (Practice): debug info's `custom balls:` line shows the ball in play's real core
   (`Phaze II: RG 2.480 / 2.531 / 2.531`; a custom asymmetric ball's third number is lower, and `tensor axes set` counts
   up each shot). A ball the game made up: "no real core known". Off: `entries changed 0`.
9. Debug info's `tick:` line: `CustomBallsTick`, `StuckTick` and `DiagTick` no longer spike (no searches once the game's up).

### Keep board and camera stays put (1.8.1)
1. **Keep my board** (Play tab, Your shot; Practice). Stand on board 37 (the bubble on your shoes), throw hard to the
   right. When the next shot's set up the bubble says 37 again (before it would say 36, 35...), and the feet are already
   there when the shot's set up or the ball's picked at the rack (no slide back a moment later: debug info's `the game's
   own spot set to yours` counts throws, and `put back` stays put). Throw a few more: it
   stays on 37. Drag to 30 and throw: next shot on 30. Switch balls: still on your board. Off: the game's own creep is
   back. Online: nothing changes. Debug info's `1.8.1 keep board:` line: `throws` counts throws, `put back` goes up
   when the game had moved you, `spot kept x=` is your board. Two balls: throw ball A from 37, pick ball B at the
   rack: B goes to its own spot (not 37), with your hands, feet and ball showing, and you can throw it. Back to A:
   37 again. Debug info: `ball` is the one in your hand, `spots for N balls`, `last put back:` the last move. With
   Without throwing: pick a ball, drag to another board, back to the rack, pick it again: the feet land there at once
   (no jump; before, the game put them on its old spot and keep board moved them a moment later, every pick). Debug
   info: `your spot into the game's save` counts, `it had` is the game's spot before. Change the oil pattern and pick a
   ball: one put back at most, then none.
   Match Up BP and Fight (the balls that lost their hands, feet and ball): whenever your feet are moved back, the camera
   slides over with them, as after your own drag (debug info: `camera re-centred` counts as `put back` does).
3. **Skip the pinsetter** (Your shot). Throw: once the pins are down you're straight on to the next ball, no tap.
   The score's right (strikes, spares, the pins left). Off: the pinsetter runs as before. In the tutorial: no change.
   With the camera at the line, the end of a game: no jump to the pinsetter and ride back. Debug info's `1.8.1 skip
   the pinsetter:` counts skips, the camera line `trips back snapped`, and `1.8.1 recent:` lists what happened lately
   (if the hands, feet or ball go missing, copy debug info then: it says `MISSING at the start`).
4. **Replay sound.** In the replayer, play a replay, pause, play: the sound's there (before: silent until you
   started over). Scrub back and play: sound. Debug info's `1.8.1 replay sound:` line counts `sound back on`.
2. **Camera stays at the line.** Throw: the camera stays behind the foul line, the ball rolls away down the lane.
   Once the pins are down, tap: on to the next shot right away, like without the option. Don't tap: the next shot comes
   after the pinsetter, as usual. Turn it off mid-roll: the camera's free again. Online and in the tutorial: the same
   (looks only). Debug info's `1.8.1 camera stays put:` line: `frozen` counts throws, `taps to skip` your skips,
   `camera moved 0.00 m while frozen` (near 0 means it stayed put), and which camera the game uses (`on=1`).

### Trajectory line and replay notch (1.7.9)
1. **The game's line first.** Custom trajectory line off: the line is the game's own (purple or light blue, as picked
   in the game's settings), in Practice and online.
2. **Your line.** Turn it on (Look tab, Trajectory line), pick a color: the aim line changes right away. Drag Opacity,
   Width and Length: the line follows while you drag (it may lag a few frames). Length 50 %: the line stops about
   half way to the pins. Fade on: it gets fainter toward the pins. The whole line stays on top of the oil colors, with
   the camera still and while it follows the ball (no gaps). Debug info's `1.7.9 trajectory:` line: `queue 3100,
   width start/end, tiling yes`. Debug info's `1.7.9 trajectory:` line: `shader
   Mobile/Particles/Alpha Blended`, `holder=1`, `lines ours=1/1`. A line the game hides (changing its settings) stays hidden until it shows it again.
3. **The game putting its own back.** With it on, change the trajectory in the game's own settings (the other look),
   start a new game, go online and back: still your line. Turn it off: the game's look you picked is back, as wide as
   before.
4. **Replay scoreboard placement fix.** On a notch / Dynamic Island iPhone, watch a replay: the scoreboard and Select shot sit
   just under the notch, all of it visible; tap a frame and Select shot. Fullscreen replay: the scoreboard is below the
   notch too. Switch it off (Setup, Fixes) and open a replay: the bar is back at the very top. On an iPhone 8 / SE:
   nothing moves (debug info: `inset 20 of 667` or `inset 0`, `shift 0.0`). Android with a camera cut-out: same as a
   notch iPhone; without one: nothing moves.

### Quick bar and menu tabs (1.7.8)
1. **Tabs.** The menu opens on the tab you left it on (close it on Oil, reopen: Oil). Every card shows on exactly one
   tab: Play (Arsenal, Practice fun, Quick bar, Game modes), Oil (Oil, Realistic oil), Look (Pin physics, Pins &
   display), Setup (Fixes, Help & diagnostics, Menu button, Account & login on Android, Backup). The Arsenal search
   still works from Play.
2. **Quick bar buttons.** Coming from 1.7.7 it shows LOFT, STATS, HAND, RE-OIL and WIPE. Switch each off in the
   Quick bar card: it goes from the bar at once. Pick pins on: PINS opens the pin picker for this shot, starting
   from the pins standing. Everything off: no bar (and no grip at the edge).
3. **Re-oil / Wipe.** RE-OIL says DONE for a moment and the lane gets fresh oil. With Realistic oil on, WIPE shows a
   percentage that grows over a few throws and drops to 0 % when tapped; with Realistic oil off, WIPE isn't there.
4. **Tuck it away** works as before (swipe in, » to put it away), with the extra buttons.

### Realistic oil, Don't re-oil, oil rings (Practice; Realistic oil card)
1. **Settings stick.** Change a few settings, close the game from the app switcher, reopen: they're all there. Restart
   the phone and open the game (before and after unlocking): still there. Debug info: `settings: loaded, from file`.
2. **The lane wears.** Realistic oil on, Show oil thickness or Show oil breakdown on, Wear speed Fastest: throw 10
   balls on one line. The track dries into the ball's curve (not just a patch near the foul line), the outside
   boards don't change, and a faint line of oil appears past the end of the pattern. Debug info's `1.7.7 realistic
   oil:` line: `push: ... held at 0=1`, `last throw: picked up ...` with numbers above 0, `noGrid=0`.
3. **Ball types.** The card shows the ball in your hand and its type; check a urethane ball (Pitch Black / Purple,
   Mix), a plastic one (Ice) and a reactive one. Change one with Change; it says "set by you" and stays after a
   restart. Paste the `balls:` lines from Copy debug info into a bug report if a type looks wrong.
4. **Feel.** The same throw on a fresh lane and after 3-4 games (Real): the ball hooks earlier as the track dries.
   With an oily ball (rings on, no wipe) the ball skids a little longer than right after Wipe.
5. **Don't re-oil.** On: finish a game, start a new one: the worn track is still there. Close the app, reopen,
   Practice with the same pattern: still there (`restored=1`). Pick another pattern: fresh oil. Re-oil now: fresh
   oil. Go online: the pattern is fresh there (and comes back worn in Practice).
6. **Oil rings.** After a few throws without wiping, the ball shows darker rings that follow its spin (in your hand
   and rolling); Wipe clears them. Debug info `rings=1 (shader ...)`: if it says no shader was found, the rings
   can't be drawn on this build (the grip still works).
7. **Typed RPM.** Tap the Ball spin number, type 300, then 750, then 1.5x: the label shows each, a 300 rpm throw
   hooks less than the game's own, the scoreboard's rpm shows the typed rate for a full-spin throw.

### Pin physics (2.0.4, Practice; Play tab, Pin physics)
With Realistic pin physics on, and Double physics rate on and off:
1. Soft hits: when a pin falls slowly against another, the other one rocks or falls instead of standing like a post
   (your 4 pin against the 2). Film a few at a high frame rate. Pins nothing touches stand still, not shivering.
2. No pin falls over on its own after the count, and none is left leaning in the air.
3. Copy debug info: `soft pin hits: ready`, `fails 0`; `not as the game counted=0`; both speed checks near 1.00.
4. **Skip the pinsetter off**: after a first ball that leaves pins, the pins the pinsetter holds up, the ones it puts
   back and the ones you then throw at all show the same turn. The Pin physics menu counts that ball with the pins on
   the scoreboard (not as a strike), and a gutter ball as 0.
5. The same with Skip the pinsetter on.
6. Online modes: none of it runs (`soft pin hits` doesn't count up).
7. Realistic oil or the oil mirror fix on: a replay's oil is on the right side from its first frame.
8. iPhone: a rack named with 30 emoji: the Racks list and the dial still show every rack.

### Smoke test of everything else
Spare mode, pin physics and double rate (first-ball log lines), custom oil and the oil library, oil breakdown and
thickness, invisible oil and 9-pin no-tap modes, your own pin and background pictures, arsenal sort, back up my
data, fix connection, safe mode (force-close twice during startup), privacy page, online play untouched (BowlingPlus
stays out of online games).
