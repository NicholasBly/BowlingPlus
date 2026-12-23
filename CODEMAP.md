# BowlingPlus code map

How BowlingPlus works, for people and AI agents. Read this before changing code. The first half is written by
hand and explains how the parts fit together; the second half is generated from the code (every function, tick
and setting). `python3 tools/codemap/gen.py` rebuilds the generated half and `--check` (run by
`tools/tests/run_all.sh` and GitHub Actions) fails if it's out of date **or** if a per-frame tick or a public
`BF*` function isn't named in this hand-written half. So: add a function, describe it here.

Facts about the game itself (classes, fields, offsets, what was checked on a device) are in `VERIFIED_NOTES.md`.
The pin picture system has its own guide (`PIN_TEXTURE_SYSTEM.md`). The rules for changing code are in
`AGENTS.md`. Tests and the phone checklist are in `TEST_PLAN.md`.

## 1. What BowlingPlus is

A tweak for *Bowling by Jason Belmonte* (Unity 6, IL2CPP), for non-jailbroken iPhones (a dylib injected into the
IPA) and Android (a patched APK). It can't hook or patch game code. Everything works by:

1. **Finding** game classes, methods and fields **by name** at runtime (IL2CPP's API: `il2cpp_class_from_name`,
   `il2cpp_class_get_method_from_name`, field offsets) - no hard-coded addresses.
2. **Polling once per frame** on the game's own thread, between its frames (`BFEngineTick`).
3. **Calling game methods** through `il2cpp_runtime_invoke` (`Invoke`), which also catches C# exceptions.
4. **Reading and writing fields and statics** (`At<T>(obj, offset)`, `StaticRead` / `StaticWrite`), and in one
   place swapping a function pointer in the game's data (pin turns, `Random.Range`).

Anything that changes how the game plays runs in **offline Practice only** (`gBFStatus.offline`, and the oil
features through `InPracticeOil()`), and is **undone when you leave it**, so online play is never affected.
Looks-only features (skins, pin pictures, the background, oil display fixes) run everywhere.

## 2. Files and platforms

| Where | What |
|---|---|
| `Tweak.xm` | iOS entry: a Logos `%ctor` calls `BFStart`; a UIWindow `motionEnded` swizzle calls `BFHandleShake`. |
| `src/Engine.mm` | iOS start-up (`BFStart`, `BFEngineStart`), the per-frame timer (CADisplayLink -> `BFEngineTick`), settings load/save (`BFLoadConfig`, `BFSaveConfig`), the crash guard (`BFMarkHealthy`, `BFExitSafeMode`), `BFLog`. |
| `src/shared/` | **All the game logic, one copy both platforms run** (`*.inc`, plain C++), each file one feature area, in this order: `Core` (names looked up in the game, helpers, game state, tick timing), `PinTurn`, `PinImage`, `SpeedSpinSpare`, `Skins` (Match Up skins), `EngineMethods` (alley background), `Banner`, `PinPhysics`, `GameModes` (9-pin no-tap), `BPTexture` (the drawn Match Up BP skin), `SkinInHand`, `Startup` (skip tutorial, stuck connecting, spinner, diagnostics), `HighFps`, `ArsenalOrder`, `ArsenalSearch`, `OilLane`, `OilMirror`, `OilInvisible`, `OilCustom` (custom patterns, the Kegel drawing), `OilColors`, `PlayTools` 1.7.5, `RealisticOil` 1.7.7, `Trajectory` 1.7.9, `YourShot` 1.8.1, `OilLibrary` (for the oil UI), `PinTap`, `MainLoop` (`BFEngineTick`, the status lines), `DebugInfo`. |
| `src/Game.mm` | iOS: includes every `src/shared/*.inc` in order, then defines what the shared code asks each platform for (the pictures folder, the screen's safe area and refresh rate, the Info.plist 120 Hz switch, the app bundle's asset list, the device line) and the iOS-only `BFGamePinPNG` and `BFOilColors`. `android/native/Game.cpp` is the same for Android (plus the emulator trial's menu tools). |
| `src/Bridge.mm` | iOS: Foundation <-> the shared code's C++ values (`NSOfJson`, `JsonOfNS`; strings: `NS()`, `StrOf()` in `BFShared.h`). |
| `src/Il2Cpp.mm` / `.h` | The IL2CPP API wrapper: finding classes / methods / fields, `Invoke`, strings, arrays, GC handles. |
| `src/Platform.h` / `.cpp` | The plain C++ both platforms' game code is written in: `Str` (std::string), `Fmt` (printf that takes `Str`), `BFNow` (a monotonic clock), string helpers, files, a small `Json`. Compiled into both builds. On iOS, `BFLog("...")` with C text (a template in `BFShared.h`) works as on Android, and `Text()` gives a game string as `Str` (`NSStr()` as `NSString` for the menu). |
| `src/Menu.mm` | The shake menu (UIKit cards, switches, sliders), the pin picker. |
| `src/RingerSound.mm` | iPhone: the game's sound with the ringer (silent) switch off: the audio session in Playback, mixing with other apps, checked every 2 s; the game's own category back when off (`BFRingerStart`, `BFRingerApply`, `BFRingerLine` for Copy debug info). Setting `ringerOff` (iOS only). |
| `src/SavedDataWatch.mm` | iOS: counts the game's own `NSUserDefaults` keys (all / Facebook / login-like) when you leave and at process start, and logs when they were emptied (the Facebook sign-outs); read only. Copy debug info's `saved data:` line (`BFSavedDataEarly` at process start from `BFStart`, `BFSavedDataCheck` once started, `BFSavedDataLine`). |
| `src/Theme.h` / `.mm` | The menu's look on iOS ("frosted glass": cyan `#00aced`, dark glass, glow) and the Poppins font (`BPFont`), from `src/PoppinsFont.h` (Latin-only Poppins, OFL: `src/POPPINS-OFL.txt`). Android: the same values in `UiKit.java`, the font from `N.bytes("poppins400")`. |
| `src/OilUI.mm` | The oil pattern library, editor, Kegel import, QR, oil colour, pin library and 3D preview, alley background sheet, the game mode picker, `BFShowChoices`. |
| `src/OilCollection.mm` | Built-in real Kegel patterns (Baton Rouge, PBA Regional 37). |
| `src/MenuButton.mm` | The optional draggable on-screen menu button. |
| `src/Shake.mm` | A CoreMotion shake detector (Unity doesn't always pass shakes to UIKit). |
| `src/Privacy.mm` | The My.Games privacy page: remembered once, then pressed for you out of sight. |
| `src/Dns.mm` | The IPv4-only DNS filter for the game's servers (patches `getaddrinfo` in UnityFramework's import table). |
| `src/Log.mm` | The event log, console capture, network monitor and connection test ("Copy log"). |
| `src/Backup.mm` | Zips the game's sandbox for the user's own records. |
| `src/*.h` (plain C/C++) | Shared with Android and the host tests: `KegelParse.h` (pattern files), `PinWrap.h` / `PinPreview.h` / `PinMesh.h` / `PinMask.h` / `PinGuide.h` / `PinPresets.h` (pin pictures), `RampLayouts.h` (obstacle layouts and their textures), `Logo.h`, `Trajectory.h` (the trajectory line's look, the replay's notch shift), `ShotKeep.h` (keep board, camera stays put), `TickTime.h` (how long BowlingPlus's own per-frame work takes). |
| `android/native/` | The Android port of the native side: `Jni.cpp` (start-up, the command bridge `N.call`, running menu actions on Unity's thread), `Engine.cpp`, `Game.cpp`, `Il2Cpp.cpp`, `Log.cpp`, `Dns.cpp` (the plain C++ layer is `src/Platform.cpp`). |
| `android/java/com/bowlingplus/` | The Android UI: `BP.java` (start-up, tick scheduling, shake, taps), `Menu.java`, `Oil.java` / `OilTab.java` / `Editor.java` / `Kegel.java` (oil), `Pins.java`, `Bg.java`, `MenuButton.java` / `ButtonSpot.java`, `Privacy.java`, `FbLogin.java`, `Backup.java`, `Pickers.java`, `Qr.java`, `UiKit.java`, `Config.java` (a UI-side mirror of the native settings), `N.java` (the JNI bridge), `BF.java` (shared constants). |
| `tools/` | `inject_ipa.py` (makes the IPA), `signulous_upload.py`, `oil_verify/`, `dev/` (game-binary checks, the PhysX pin lab, generators), `tests/` (the checks), `codemap/` (this map). |

**Shared code.** Logic both platforms run lives either in a plain header under `src/` (Android's CMake includes
`../../src`) or in **`src/shared/*.inc`**: plain C++ that `Game.mm` and `Game.cpp` both `#include` at the same place,
so it sees the same names around it (one copy; `static_checks.py` checks each is included once by both, in the
same order, with no Objective-C in it). All of the game logic is there now; the Game files hold only what differs.
What the shared code needs from a platform is declared at the top of `src/shared/Core.inc` (`PictureDir`,
`StreamingAssetsDir`, `NtTopInset`, `FpsBlocked`, `AppState`, `RunGuarded`) or in both `BFShared.h` (`BFDataDir`,
`BFAppAssetList`, `BFDeviceLine`, `BFScreenMaxHz`, `BFOverlayVisible`...), and each Game file defines it. The game
API the menus call (`BFStatusLine`, `BFDebugInfo`, `BFOilCompute`...) takes and returns `Str` and `Json` on both
platforms; the iOS menus convert with `NS()` / `StrOf()` / `NSOfJson()`. The checks in `tools/tests` read the Game
files with the shared code put back in place (`common.read`).

## 3. Start-up

**iOS.** `%ctor` -> `BFStart` (once): starts the console capture (`BFLogCaptureStart`) and the DNS filter
(`BFDnsHookStart`) right away, then waits for the app to become active (or 4 s) -> `BFEngineStart`: loads the
settings, runs the crash guard (two launches in a row that didn't finish starting -> safe mode, nothing touches
the game), starts the CADisplayLink, the shake detector (`BFShakeStart`), the menu button (`BFMenuButtonStart`),
and outside safe mode the privacy watcher (`BFPrivacyStart`), the pin-layout tap listener (`BFPinTapInstall`),
the oil UI (`BFOilUIStart`) and the network monitor (`BFNetMonitorStart`; the connection test `BFNetTest` runs
only from the menu's Run connection test, as on Android).

**Android.** `JNI_OnLoad` (Jni.cpp) loads the game's own `libmain_orig.so`, starts the DNS filter and BowlingPlus's
Java side. `BP.onActivity` (the game's UnityPlayerActivity) -> `N.call("start")` -> `BFSetDataDir`,
`BFEngineStart` (settings + crash guard) -> `Config.load`, then the Java parts start. `BP.startTick` posts
`N.tick()` onto Unity's thread once per screen refresh -> `BFEngineTick`. `BFEngineGuardTick` clears the crash
guard after 60 s. Menu actions that touch the game are queued and run on Unity's thread (`N.drain`).

**Settling.** `BFEngineTick` does nothing for 5 s, then resolves every name once (`Resolve`, the `N` table at the
top of `src/shared/Core.inc`). `UpdateState` finds the lane controller (`RunPsycsTest`) and waits until the main menu is up (or
4 s): only then is `sSettled` true and the features run. `BFMarkHealthy` resets the crash guard once the lane is
reached.

## 4. The per-frame tick

`BFEngineTick` (`src/shared/MainLoop.inc`: `TickAll`, run through `RunGuarded`), in this order every frame (each tick decides for itself whether it has
work this frame, most check every few frames):

1. `UpdateState` - game mode (`GameParams.gameMode`: Practice = FUN), player location (`_playerLocation`:
   `LOC_START_POS`, `LOC_THROWING`, `LOC_BALL_RETURNER`...), `gBFStatus`.
2. `TutorialTick` (Skip tutorial button), `StuckTick` (Don't get stuck connecting), `SpinnerTick` (loading
   circle watchdog), `DiagTick` (the startup / connection log, with `GameLoggerTick`).
3. `OilTick` -> `OilBreakdownTick` (redraw after each shot), `OilMirrorTick` (fix the mirrored oil drawing, with
   `ReplayOilTick` for the replayer), and every 30 frames `OilThicknessTick`, `OilInvisibleTick`, `OilCustomTick`.
4. `FpsTick` (high frame rate), `PinTurnTick` (pins keep their turn, with `PinsetterTurnTick` and
   `SweeperBannerTick`), `PinPhysTick` (realistic pin physics), `PinToppleTick` (the emulator trial's topple
   test), `PinWakeTick` (soft pin hits), `RateTick` (double physics rate), `NoTapTick`
   (9-pin no-tap), `BgTick` (alley background), `BannerTopTick` (sweeper banner in front), `PinImageTick` (pin
   pictures).
5. Throw tools: `BallCCDTick` (continuous collision for the ball), `SpeedTick` (speed boost), `SpinTick` (RPM
   boost and its grip), then `Bp175Tick` -> `LaneRefTick` (where the lane is), `BallStatsTick`, `LoftTick`,
   `HandTick` (the game's left / right hand), `RampsTick` (obstacles: `RoRackTick`, `RoMoveTick`, `RoThrowTick` with `RoStoolsTick`,
   `RoPinsTick`, `RoFallTick`, `RoSnapKeyTick`, `RoReplayTick`), `DampTick` (landing damper), `GameModeTick`
   (mode restarts, `RampsScoreTick`), then `Bp177Tick` (1.7.7) -> `OwDispTick` (the game's oil push held at 0
   for realistic oil), `OwWearTick` (realistic oil: the ball wears the live grid every frame of a throw),
   `KeepOilTick` (Don't re-oil), `OwGripTick` (the one writer of `rpmFactor`), `OwRingsTick` (the oil rings drawn on
   the ball), `OwTextTick` (menu and debug text), then `Bp179Tick` (1.7.9) -> `TrajTick` (custom trajectory line),
   `NotchTick` (replay below the notch), then `Bp181Tick` (1.8.1) -> `ShotKeepTick` (keep board, camera stays put), `ReplaySoundTick` (replay sound).
6. `SpareTick` (spare mode), `CurrentBallTick`, `SkinDataTick`, `SkinRefreshTick`, `InHandFallbackTick` (Match Up
   skins), `CustomBallsTick` (1.8.2 custom balls and Real core: `CbCoreTick`), `ArsenalTick` (search and order).

**Keeping frames even** (2.0.3): a search of the scene (`FindAll`) costs ~1 ms on a phone and ~4 ms on the emulator,
so windows the game opens on a tap (the home screen, the oil pattern screen, the release window) are looked for only
in the 2 s after a tap and every few seconds besides: `WindowLookDue(last)` (Startup.inc; each caller keeps its own last
look, and the rule itself is `BPLookDue` in `src/LookDue.h`, tested in tools/tests/lookdue against callers of any
cadence; `BFReleaseTapAt` counts every tap in `sTapSeq` / `sTapAt`), and a window once seen is kept (`sLobbyWnd`,
`MainLobbyUp`). Copy debug info's tick line lists the slowest single frames and, since 2.0.3, the parts that take the
most time a frame on average (`BPTickParts`, src/TickTime.h). The every-half-second jobs
sit on different frames of the half second (oil passes on 0, `PinImageTick`'s full pass on 10, custom balls going in
on 20, `DiagTick` on 15 and every 5 s once healthy), and each custom ball's own checks on its own frames, so their
costs don't stack into one long frame.

Android also has `OverlayFpsTick` (asks the window for its top refresh rate while a BowlingPlus panel is open).
iOS has `PrivacyTick` on its own timer.

## 5. Subsystems

Each: what it does, where, the settings keys (section 9 of the generated half has them all), what it touches in
the game, what it undoes.

- **Settings** (`Engine.mm` / `Engine.cpp`, rules in `src/BPConfigStore.h`): the `BFConfig gBF` struct
  (`BFShared.h`), saved as JSON with the same keys on both platforms in BowlingPlus's own folder: `config.json`,
  plus `config.bak.json` (the last copy that loaded fine). iOS's folder is `BFFilesDir()` (Library/Application
  Support/BowlingPlus); it also mirrors every save into the `NSUserDefaults` key 1.7.6 used, and reads that key if
  there's no file yet. `BFLoadConfig` picks the first good copy (`BPCfgPick`) and clamps values; **nothing is saved
  until a load has finished** (`BPCfgMaySave`), and settings that exist but can't be read are never saved over
  (iOS only starts once the app is in front and its data is readable). `gBFCfg` records where they came from
  (debug info's `settings:` line). `BFWriteJsonFile` / `BFReadJsonFile` keep file copies of the oil pattern and pin
  libraries too (`oil_patterns.json`, `pin_library.json`), used if `NSUserDefaults` loses them. Android adds
  `BFConfigJson` / `BFConfigSet` (the menu sets values by key through `N.call("set")`, saved 300 ms after a burst;
  files are written with `fsync` before the rename). New fields go last in the struct (the initialisers are
  positional).
- **Skins** (Match Up Pearl / BP): re-links the store entries' skin ids in memory (`SkinDataTick`), refreshes the
  rack and the ball in hand (`SkinRefreshTick`, `CurrentBallTick`), last resort `InHandFallbackTick` with
  `MatchUpBPTexturePNG` (`src/shared/BPTexture.inc`, a drawn look-alike). Off puts the game's data back.
- **Pins**: `PinTurnTick` swaps the engine's `Random.Range` pointer so a standing pin keeps its turn; the
  pinsetter's copies follow (`PinsetterTurnTick`). `TurnCountTick` notes how each pin leans the moment the game counts
  (location 4 to 5): the sweeper knocks the real pins off the deck after it, the standing ones too. `PinPhysTick` sets the lane pins' collider friction and the
  ball's continuous collision (`BFPinPhysStatus` counts strikes on and off). `PinWakeTick` (2.0.4, part of realistic
  pin physics) keeps pins awake for soft hits: the game racks every pin asleep, and PhysX puts a touched pin back to
  sleep, its speed thrown away, in any step where it moves slowly. From the ball getting near the pins until the game
  counts them (`LOC_ON_PINDECK`), `src/PinWake.h` (plain C++, also run by `tools/dev/pinlab` and `tools/tests/pinwake`) picks the pins about to be
  touched or rocking, and they get their own velocity back, which restarts PhysX's wake counter; the others sleep on (an
  awake pin shivers at the game's 7.5 ms step). `PinToppleTick` / `BFPinToppleTest` is the emulator trial's test of it on
  the real pins (`tools/emu/pinwake.txt`); `PinTraceTick` (tests only, `tools/emu/pintrace.txt`) logs what each pin does
  from the ball reaching the pins to the next rack. `RateTick` halves the physics step
  (experimental, undone on any doubt). Pin pictures: `PinImageTick` watches `pin_image.png`
  (`BFPinImagePath`, `BFPinImageStatus`, `BFGamePinPNG` / `BFGamePinToFile` for the game's own picture); the
  library UI is `BFPinShowLibrary`, `BFPinActiveName`, `BFPinUseLast`, `BFPinImagePick`, `BFPinImageShareGuide`.
- **Throws**: `SpeedTick` multiplies the ball's speed once after release; `SpinTick` multiplies its spin (by
  `spinMult`, 1/6x to 17x: typed RPM in both menus goes through `src/SpinInput.h`, `BPSpinFromText` /
  `BPSpinLabel`, Android through `N.call("spinText")` / `"spinLabel"`) and
  raises `InventaryData.rpmFactor` for the grip the game's formula would cut off (restored after the throw);
  `LoftTick` gives the ball upward speed; `DampTick` stops the bounce when it lands; left or right hand is the game's own setting `G_LEFT_HAND` (12;
  `HandTick` caches it, `BFLeftHand`, and applies `BFRequestLeftHand` through `GameSettingSet(12, v, save)`, the
  one call the game's Settings switch `SettingsManager.LeftRightLogic` makes; 1.8.0's backup ball mirrored the spin);
  `BallCCDTick` keeps the ball on continuous collision while boosted.
- **Spare mode and pin taps**: `SpareTick` edits `RunPsycsTest._kegsUp` and re-racks
  (`BFApplySpareSelection`, `BFApplySpareSelectionNow` for one shot, `BFSpareDismissed`); `BFPinTapAt` opens the
  picker from a tap on the pin layout (`BFPinTapInstall` listens); the picker UI is `BFMenuShowPinPicker`,
  `BFMenuShowPinPickerOneShot`, `BFMenuHidePinPicker`, `BFMenuPickerVisible`, `BFMenuPickerOneShot`;
  `BFPinsText` names a pin set ("7-10").
- **Game modes** (`BFGameModeNow`, `BFGameModeSelect`): normal, invisible oil, 9-pin no-tap (`NoTapTick`), ramps &
  obstacles (`RampsTick` and its parts; layouts from `RampLayouts.h`, made by `tools/dev/ramps/make_ramps.py`;
  `BFRampsLastScore`). Picking one restarts the game at frame 1 (`GameModeTick`). `BFLoftHudVisible` tells the UI
  when to show the LOFT panel.
- **Oil** (Practice; `src/shared/OilLane.inc` and the oil files after it): the game keeps each pattern as a live grid `OilMatrix` and
  a clean copy `_sourceOilMatrix` (`OilDescription`); a new game copies the clean one back. `OilMirrorTick` fixes
  the drawing's left/right mirror (looks only, everywhere); `OilBreakdownTick` redraws after each shot;
  `OilInvisibleTick` hides the oil and picks a random unlocked pattern each game; `OilCustomTick` draws a custom
  pattern with BowlingPlus's Kegel engine and writes it into **both** grids (keeping the original in
  `sCustomBackup`, put back by `RestoreCustom`); `OilThicknessTick` colours by thickness. UI-side entry points:
  `BFOilReady`, `BFOilBuiltins`, `BFOilBuiltinSpec`, `BFOilCompute` (the editor's preview), `BFOilSetCustom`,
  `BFOilCollection`, `BFOilColors`, `BFOilApplyHue`, `BFOilShowColorPicker`, `BFOilShowLibrary`,
  `BFOilStatusLine`, `BFPracticeLobbyOpen` (the practice pattern screen is open).
- **Realistic oil, ball types, Don't re-oil, oil rings** (1.7.7; `src/shared/RealisticOil.inc`; the pure parts
  are headers): the model is `src/OilWear.h` (`ow::Step` walks the ball's contact
  across the live grid each frame: pickup by cover, speed and revs, absorption, laydown/carrydown, the oily-ball grip;
  `ow::BetweenThrows` soaks oil in; `ow::RingTexture` draws the ball's oil), the ball types `src/BallCovers.h`
  (`BPBallCover`: real spec sheets, `tools/dev/balls/BALL_TYPES.md`), the PNG writer `src/TinyPng.h`. In the game:
  `OwDispTick` holds `displacement_percent` (the game's own 20 % push) at 0 while realistic oil runs in Practice and
  puts it back; `OwWearTick` feeds `ow::Step` the ball's position, velocity, spin and rotation relative to the lane
  (`sLaneX` / `sFoulY` / `sLaneZ`) on the current pattern's `OilMatrix`, one `ow::BallOil` per ball item id (each
  ball keeps its oil), refreshes the lane's drawing after a shot; `OwGripTick` writes `rpmFactor` = the game's x the
  RPM boost's grip (`sSpinGripNow`, from `SpinTick`) x the oily-ball grip; `KeepOilTick` (decisions in
  `KeepOilDecide`) copies the worn live grid into the pattern's `_sourceOilMatrix` after each shot (clean copy kept
  in `sKeepClean`, put back on a different pattern, Re-oil now, switch off or leaving Practice; saved in
  `kept_oil.bin` and restored next time); custom oil calls `KeepOilReleaseFor` before it touches a pattern, and
  invisible oil doesn't re-pick its pattern while Don't re-oil is on; `OwRingsTick` puts a see-through sphere
  (Unity primitive, a found transparent shader) under the ball you see with the ring picture. Menu entry points:
  `BFOilBallText` (the ball in your hand and its type), `BFOilBallCoverSet` (your override, `ball_covers.txt`),
  `BFReoilNow`, `BFWipeBall`; `BFOilWearText` is Copy debug info's "1.7.7" lines, followed by every store ball and
  its type ("balls:", for `tools/dev/balls/list_balls.py`). Settings: `oilReal`, `oilWearX`, `keepOil`, `oilRings`,
  `wipeAuto`. `tools/dev/oilwear/render.py` draws the model's lane after 0-4 games.
- **Quick bar** (1.7.8; the LOFT panel up to 1.7.7): the panel on the right edge while you hold the ball in Practice
  (`BFLoftHudVisible`), drawn by `BFLoftHud` in `src/OilUI.mm` and `updateLoft` in `OilTab.java`. Its buttons are
  chosen in the menu (`quickItems`, `src/QuickBar.h` `BP_QB_*`); `BPQuickShown` says which can show now (Wipe only with
  Realistic oil; none: no bar). Buttons: the LOFT slider, STATS (`hideBallStats`), HAND (the game's left / right hand, `BFLeftHand`; the bit `BP_QB_BACKUP`), RE-OIL
  (`BFReoilNow`, "DONE" for a moment), WIPE (`BFWipeBall`, shows `BFOilBallLevel`: the oiliest stripe on the ball in
  your hand), PINS (the one-shot pin picker from `BFStandingMask`). `loftHud` is its on/off and `loftSwipe` its
  tuck-away (keys kept from 1.7.7). Android asks the native side through `N.call("quickShown")`, `"ballLevel"` and
  `"standing"` (the last on the game's thread).
- **Trajectory line** (1.7.9, looks only, everywhere): `TrajTick` in `src/shared/Trajectory.inc` ("1.7.9: custom trajectory
  line, replay below the notch". The game aims with two LineRenderers under `TrajectoryHolder` (`_ballThrow`:
  release to pins, `_ballRunUp`), wearing one of its two looks from `_data` (TrajectoryData[]: the purple "Simple"
  material, Mobile/Particles/Multiply, 0.02 wide; the light blue "Star", Mobile/Particles/Alpha Blended, 0.05). From
  its code (decompiled with the build's "game report": `tools/dev/disasm_report.py`): `SetupNormalTrajectory` sets a
  look (`set_material`, `set_startWidth` / `set_endWidth`) on both lines, `ClearNormalTrajectory` hides them with
  `set_material(null)`, `ShowTrajectory` only sets points (the ball's recorded path per ball, redrawn by
  `BallSoundManager.OnCollisionEnter` during a throw); the game has no line getters (width, points, texture mode),
  tiles the picture once per meter, and its line materials draw at queue 3100, after the oil overlay. With `trajCustom`
  on, `TjApply` asks `BPTrajDecide` (src/Trajectory.h) per line: the game's look -> ours on (`TjMakeLook`: queue
  `BP_TRAJ_QUEUE`, a `BPTrajPixels` picture; on the throw line `trajFade` / `trajLength`, tiled `BPTrajTileX` through
  `_MainTex_ST` so it spans the lane) plus our width (`TjWidth`, start and end); hidden by the game -> stays hidden;
  off: `TjRestore` puts the game's material back with its width from `_data` (`TjGameWidth`). Android's menu gets the
  palette from `N.call("trajColors")`. Debug info line: `BFTrajText`.
- **Replay scoreboard placement fix** (1.7.9, `replayNotch`, on by default): `NotchTick`, only in the replayer
  (`LOC_REPLAYER`). The top bar is `GUI/Replayer/Canvas/Panel/Main/Canvas` (scoreboard `Table_main` and the Select
  shot row `Scene/Select`, both anchored to the top) and `Panel/Fullscreen/Table_main` (the fullscreen scoreboard);
  their top edge comes down by `BPNotchShift(BPNotchFraction(top inset, screen height), the panel's height)`,
  `BPNotchApply` keeping the bottom edge. `BPNotchFraction` is 0 for a top inset of 24 or less (an iPhone 8: 20 pt or
  none). The inset comes from `NtTopInset`: iOS the key window's `safeAreaInsets.top` in points; Android the camera
  cut-out's safe top in dp, sent by `BP.reportInsets` (once a second, on change) through `N.call("insets")` to
  `BFSetTopInset`. The game's own values are kept per spot (re-read if the game sets them again) and put back when it's
  switched off.
- **Keep board and camera stays put** (1.8.1): `ShotKeepTick` in `src/shared/YourShot.inc` ("1.8.1: keep board, camera stays
  put", feeding `BPShotStep` (src/ShotKeep.h, tools/tests/shotkeep) each frame: the location (`sLoc`), the ball in hand
  (its Rigidbody kinematic), and for keep board the shoes (`DragManager` from `RunPsycsTest._dragManager`,
  `get_Position`) and the static `DragManager.dragging`. From the game's code: `dragging` is on from your finger going
  down on the ball or the shoes (`OnBeginDrag`) until it lifts (`OnEndDrag` -> `ReleaseBall`, only at START_POS),
  which for a throw is when the location turns THROWING; the swipe (`OnDrag` -> `UpdateWithRange`) and the walk-up
  move the shoes; `RunPsycsTest.ResetDragger` sets the next shot at `positionStart.x` (saved through `PositionSave`),
  which `DragManager.updateDragger` keeps where the swipe line crosses the start line, so the next shot starts a board
  or more over. Keep board (`keepBoard`, Practice only): each ball (`SkBallId`, the game's cached
  `InventoryHelper._currentBall`) has its own spot, like the game's own per-ball `PositionSave`: where the shoes were
  on the last frame before your finger went down; back at START_POS, once the game's done placing them (at the start line, still) they go back
  on it (`checkPositionX` then `set_Position`, as `ResetDragger` does, then `moveCamera1.centerOnBall()`, what
  `DragManager.ReleaseBall` does after you move your shoes yourself, so the camera follows), and for a while the game moving them again is
  undone too; the shoes are only moved while their GameObject shows. Seamless: `RunPsycsTest.endThrought` saves
  `positionStart` as the ball's spot (`PositionSave.AddSavedPosition(positionStart, player, ball, ballData)`) and the
  game sets the shoes on that saved spot itself next time (`ResetDragger`, `ChooseBall`), so from the ball leaving your
  hand until the pins `ShotKeepTick` writes your spot into `positionStart.x` (`writeStart`): the game saves your board
  and the put back finds nothing to move; the shoes moving under your finger makes them
  yours. The game's save is one spot per ball (key `InventoryHelper._currentBallId`; in its list, per oil pattern
  `GameParams` 0xA8 and the ball's `mdl_Item_Ball.spinType`), saved only after a throw; keep board also learns your
  spot when you move and go back to the rack, and puts the shoes back after a pick, so settled at the start (not
  waiting to put you back, no finger, still) the spot goes into the game's save too (`BPShotOut.save`,
  `SkSaveForGame`: `PositionSave.AddSavedPosition(v, 0, _currentBallId, get_CurrentBall())`, v the game's saved
  Vector3 for the ball with x yours, in memory only, like the game's own call): otherwise the game put you on its old
  spot at every pick and keep board moved you a moment later (a jump of the shoes and camera, seen on a device). (The first two device builds kept the spot from the walk-up, which never showed, then from your finger
  lifting, after the swipe had moved the shoes; the third had one spot for every ball, and a ball picked at the rack,
  `RunPsycsTest.ChooseBall`, ended up with no hands, feet or ball.) Camera stays
  put (`camStill`, everywhere): the follow camera is one of two (the game turns one on, the other off):
  `RunPsycsTest.moveCamera1` (`MoveWithBallAnimated`, its `UpdateCall` from `RunPsycsTest.Update_4` follows once the
  ball's y passes `yStart`) or `RunPsycsTest.practiceCamera` (`MoveWithBall`, its `Update` leaves the camera put while
  the ball's y is at most `goToNormal` and `dontMove`). From the ball leaving your hand until the shot's over (any
  location but THROWING / ON_PINDECK) those gates are 1e9 (`SkGateOut`), then their own again (`SkUnfreeze`). Tap to
  skip the pinsetter: `RunPsycsTest.endThrought` turns the location ON_PINDECK and starts `curTime2ShowMenu`, which
  `Update_2` counts down there before the next shot; the game's tap (UI) runs `tapToSkipPinspotterAnim` (the countdown
  to 0.01 s) and doesn't reach it with the camera at the line, so `BFShotKeepTap` (first thing in `BFPinTapAt`, from
  both tap listeners, any thread) flags the tap and `ShotKeepTick` calls it while frozen at ON_PINDECK. The shot over,
  `Update_2` plays the camera clip "toScreenBackwards" on `RunPsycsTest._animation` (from the pin view back up the
  lane) and goes to the top screen; after a frozen shot that's a jump to the pins and a trip back. Just before the
  countdown ends (`BPHoldTripBack`) `SkHoldEnd` starts that clip at its end, so the game's `Play` (which doesn't start
  a playing clip over) finishes it there; then `SkSnapBack` stops it the way `RunPsycsTest.ChangeBall` does (on,
  weight 1, time 1, `Sample`, off, time 0). Snapping only after the game's `Play` still showed a frame or two at the
  pins on a device. Skip the
  pinsetter (`autoAdvance`, everywhere but the tutorial): `endThrought` has counted the pins by ON_PINDECK, so once
  `curTime2ShowMenu` runs, `ShotKeepTick` calls `tapToSkipPinspotterAnim` (the same as a tap). Recent events
  (`SkEvent`: locations, the ball, the shoes and ball showing, put backs, skips, "MISSING at the start") go into debug
  info. Replay sound
  (a fix for the game, always on): pausing a replay (`ReplayerInterfaceManager.play_pause`) turns its
  `ReplayManager.playSound` off and only `switchReplay` (a replay from the start) turns it on, so `ReplaySoundTick`
  turns it back on for a replay playing in the replayer (`_isPlayed`; `BPReplaySoundBack`). Debug info lines:
  `BFShotKeepText` (with how far `Camera.main` moved while frozen, `SkCamPos`).
- **Menu tabs** (1.7.8): Play, Oil, Look, Setup over the existing cards (`card:tab:in:` in `Menu.mm`, `card(tab, view)`
  in `Menu.java`); the last tab is `menuTab`.
- **Looks**: `BgTick` (alley background: `BFBgImagePath`, `BFBgShowSheet`, `BFBgStatus`), `BannerTopTick` /
  `SweeperBannerTick` (the sweeper's banner), `BallStatsTick` (hide ball stats: the game's own
  `Constants.BALL_INFO_SHOW_LEVEL` out of reach while on, so the game hides them itself; the ball in hand refreshed through
  `Ball_Description.HandlelocationChange`), `FpsTick` (`BFFpsLine`,
  `BFScreenMaxHz` on Android).
- **Pin sounds** (taken out before 1.8.2's release, to come back to later): the whole feature is kept on the branch
  `research-pin-sounds`, and what was learned is in `docs/PIN_SOUNDS.md` and `VERIFIED_NOTES.md` section 5j.
- **Custom balls and Real core** (1.8.2, `src/shared/CustomBalls.inc`; research `docs/BALL_IMPORT.md`, `VERIFIED_NOTES.md`
  11c; design `docs/superpowers/specs/2026-12-07-custom-ball-import-design.md`): the menu imports a ball from its maker's
  page on its own thread (the platform fetches the page, Storm's 360-degree frames and the photo: `importBallTapped` in
  `Menu.mm`, `importBall` in `Menu.java`; the ready-made balls come from `BFBallPresetsJson`; "Find a ball" lists the
  built-in catalog by brand and searches it, `BFBallBrandsJson` / `BFBallFindJson` over `BPCatalogFind` and
  `src/BallCatalog.h`, generated from `tools/dev/balls/ball_list.csv` by `make_catalog.py`, shown with
  `BFShowFilterList` (`OilUI.mm`) / `showBalls` (`Menu.java`); a name typed in the box is searched the same way; `BFBallSetRg` takes your RG / differential for a ball whose page had
  none, `BFAskNumbers` in `OilUI.mm` / `askRg` in `Menu.java`); `BFBallFetchUrl` (a Shopify
  product is read as `.json`), `BFBallParse` (`src/BallImport.h`: the page into a spec sheet, and `BPBallMap`, the fit of the
  game's own Hook / Length on 107 real balls; a ball the game already has is refused, `BPBallInGame` against
  `src/BallStoreNames.h` (generated by `tools/dev/balls/make_store_names.py`) and the live store's names, `CbInGameLocked`), `BFBallWeights` (a Storm-family page shows one weight's RG: the phone POSTs BFBallParse's `weightsUrl` / `weightsBody`, the store's product search, and the 15 lb ball's RG / differential / PSA replace the page's, `BPStormWeightsApply`), `BFBallReadyMade` (a ready-made ball with its own numbers, `src/BallReadyMade.h`: what BFBallParse gives without a page, and its side photos' links as `frameUrls`; the menu's Ready-made list shows `kBPReadyMade` through `BFBallPresetsJson`), `BFBallAddFrame` (a turntable frame, or a ready-made ball's side photo), `BFBallBuild` (the frames, the side photos (`BPBallSheetFromViews`: put round the ball, light evened, reflections let go, blended) or the photo
  into the game's 512 sheet and an icon, `src/BallTexture.h`: light evened, the logo found and shown once (thin strokes, or
  a bold mark: a colour far round the wheel from the cover's, gathered in the middle), one colour or a pattern
  (`BPReadyMadePattern` keeps a checked ball's faint pattern: `BPBallLookFaint` makes it the cover's colour with the photo's fine detail, the logo's place and the studio's light filled with matched pieces of the pattern round them, and `BPBallPatternAround` wraps it all round the ball; with photos of its front and back, `BPReadyMadeViewsInto` hands them to the phone after the page is read and `BPBallLookFrontBack` gives each half its own photo and logos); Motiv's own pages are read by `BPParseMotiv`; for Storm's frames `BPTurntableFit` finds the camera (close, perspective) and `BPBallSheetFromTurntable` takes the
  studio's light out with each pixel's median; `BPSheetSetShine` puts `BPBallShine`, from the finish, in the alpha the
  game's Reflective/Diffuse shader reflects by; the texture pipeline that runs the same code on a computer is
  `tools/dev/balls/ballkit.cpp` + `fetch_ball.py` + `.github/workflows/balls.yml`, `docs/BALL_LIBRARY.md`), the library in `BFDataDir()/balls` (`BFBallListJson`, `BFBallRemove`,
  `BFBallSelect` picks the one ball in use, `BFBallUsePicture` / `BFBallUseSitePicture` your own picture or the website's,
  through iOS's `BFPictureImagePick`; `BFBallPreview` draws the menu's spinning ball, `BPBallPreviewRender`; `BFBallStatus`
  the menu's line, e.g. rack full). `CustomBallsTick`: in Practice the ball in use is a device-only ball in the arsenal (a
  copy of a store entry under id 900000 + n, owned through the game's own `CloneShopBall` + `AddItem`, with its kept release
  settings, `CbKeepRelease`), taken out when you leave Practice and at the next start if a crash left one; its sheet and
  picture are in the game's catalog (`CbCatalogEnsure`, ids 991000+) and texture cache (`CbCacheSet`, `DLCMemoryCash`) and its
  store entry's skin list names them, so every renderer loads ours (`CbLookEnsure`); `CbOnRack` checks it made the rack
  (otherwise it's unequipped and the menu says the rack is full); `CbKeepInGame` (every 15 frames): when the game rebuilds its store (`ItemHolder.SetShopItems`, a new list from its server on a reconnect, e.g. back from the background) or inventory, our entry and ball are put back, or `RunPsycsTest.setBallPhysParams` finds no store entry for the ball in your hand and `BallDescription.getCenterMass` throws every physics step (the ball stops at the line); `CbTestRebuildTick` / `BFBallTestStoreRebuild` (emulator trial only) does the game's rebuild without ours; `CbCoreTick` (Real core, `realCore`): the ball in play gets
  its real RG / differential in the store entry (`src/BallCores.h`, generated from `tools/dev/balls/real_balls.csv`) and an
  asymmetric core its intermediate axis in the inertia tensor. `CbProbeTick` (every 5 s with our ball in the arsenal) puts
  what the game draws it with in Copy debug info's custom balls line: the sheet's alpha as the game loaded it against the
  finish's shine, and for the ball in your hand and our rack slot whether they show our sheet and with which shader. Realistic oil asks `CbCoverFor` for a custom ball's cover.
  **Rack presets** (2.0.1, `src/shared/RackPresets.inc`; pure logic `src/RackPresets.h`): `RackPresetsTick` records the
  game's own `isEquip` flags on entering Practice (saved in `racks.json`, for a crash), applies the active preset
  (`RkApply`: `BPRackPlanFor` over your owned balls, the library and your slots; its custom balls become the live ones
  through `RkWantedCustomLocked`), sees a rebuilt inventory (new item objects: applied again) or your own change in the
  Arsenal (stops enforcing), and puts the game's flags back leaving Practice or at Your rack (`BPRackRestorePlan`).
  The overlay (iOS `src/RackDial.mm`, started by `BFRackDialStart` with the oil tab; Android `RackDial.java`): the dial
  at the right, well above the game's replay button (a ball from the grip side, its grip turned to the rack that's on,
  ten pin-shaped notches; tap: next, drag round: pick) with a plain "Rack 2/3" label over it. It's off until the Quick
  bar's RACKS button (at the rack only: `BFRackBarVisible`, which the game's tick works out every tenth of a second in
  `RkBarCheck`, not on the oil pattern screen nor the home screen: `MainLobbyUp` in Startup.inc, which keeps the window types the windows scan sees, `KeepWindowType`; the release window's type comes the same way on iOS) or the Racks card's switch turns it on (`BFRackDialToggle`, saved as
  `rackDial`); it shows on `BFRackStateJson`'s `show`, polled four times a second, and a finger down anywhere else
  hides it at once (`BFRackDialTouch` / `BFRackDialTouchUp` from the Quick bar's touch watcher; Android
  `RackDial.touchDown` from BP's touch spy). The dial turns with `BFRackStep` (next / previous) and
  `BFRackSelect` (a position: 0 your rack). The menu: `BFRackListJson` (the presets with their balls' names),
  `BFRackChoicesJson` (the picker: your owned game balls from Practice's snapshot, your custom balls, your slots),
  `BFRackSaveCurrent` (the rack as it is as a new preset), `BFRackSet` (a preset's name and balls; -1 new),
  `BFRackRename`, `BFRackDelete` (the one on: back to your rack), `BFRackAddCustom` (Use with a preset on: the
  custom ball joins it).
  **In the game's release window** (2.0.1, `src/shared/ReleaseButtons.inc`): `ReleaseButtonsTick` finds the "Set up
  release" window (`ReleaseManager`), and while it shows a live custom ball copies its own Apply button once under the
  same parent ("Ball mods"; its `Button` off so it can't Apply), keeping its place on screen; the platforms' tap
  listeners ask `BFReleaseTapAt` ("mods <id>") and open the Ball mods screen (iOS `openReleaseTap:` /
  `BFMenuOpenRelease`, Android `Menu.openReleaseTap`). 2.0.3: `RbFit` moves the copy into the middle of the gap between
  the window's Axis rotation slider and its Power dots (`RbGapCentre`, measured with `RbRectOf`), and hides it while the
  game's Apply shows (Apply appears in that gap once a setting changes). The window is looked for after taps
  (`WindowLookDue`, below) anywhere in Practice (it opens from the Arsenal's ball card). When the copy can't be made,
  `BFReleaseStateJson` tells the platforms to put their own "Ball mods" button in that gap (iOS `BFReleaseOverlay` in
  RackDial.mm, Android `RackDial.release`). The window's 3D ball gets the drill through `RbWindowBall`.
  **Several at once** (2.0.1): the custom balls in the game are a list (`sCbLives`, at most 10: `CbWantedIdsLocked`,
  the ball in use or a rack preset's), each with its own store entry, owned ball, sheet and icon (`CbLiveFrom`,
  `CbLiveById` / `CbLiveByShopId` / `CbLiveByTex`); a library change keeps the game objects of the balls that stay and
  takes the others out (`CbRemove`); the keep-alive (`CbKeepOneInGame`), Real core, the looks and the grip go over it.
  The menu's Add to / Remove from rack follows each ball's `onRack` (`BFRackHasCustom`: in the rack preset that's on, or with none on the ball in use) and takes it off with `BFRackRemoveCustom`; each ball's Ball mods opens the drill screen, which holds drilling, surface, RG / diff and Delete. `sCbHeld` is the custom ball that's your current ball (`InventoryHelper._currentBall`); the menu's ball list marks it
  ("in your hand") and shows it first, and `BFBallPreview` spins it (`CbShownIdLocked`).
  **Drilling** (`src/BallDrill.h`, pure): the game draws its finger holes and pin as meshes of their own, pin down at
  (0, 0, 1) (`BPGripPin`, `BPGripFinger`, `BPGripThumb`); a ball's `base.rgba` is its sheet with the photo's front at
  (0, 0, -1), and its game sheet is that turned by its drill (`BPBallDrill`: where the photo's front and up go, where
  the pin is, and whether there's a thumb hole; `BPDrillSheet`, `BPDrillToBase`), every ball starting with its logo just
  above the finger holes (`BPDrillDefault`; balls imported before get it once, `CbDrillCheckLocked`). The pin can go
  anywhere: how far past the fingers it sits (`BPDrillPinPast`) sets the core's differential by Storm's layout model,
  from pin down's (the game's) to pin up's (x 0.057 / 0.051; `BPBallLayoutSpec`), so Hook follows (`CbGameOf`); Real
  core gets the same spec. The drill screen keeps its work natively: `BFBallDrillOpen` (the drill and the base),
  `BFBallDrillRender` (a side: 0 the grip, fingers at the top, 1 the other; `BPDrillRender` draws the holes and the pin
  over the turned design, `BFBallDrillRadius` its size), `BFBallDrillDrag` (the design, or the pin, goes with the
  finger: `BPDrillDrag`, `BPDrillDragPin`), `BFBallDrillMovePin` (which of them drags move), `BFBallDrillTwist` (round
  the pin), `BFBallDrillLayout` (the pin to pin down's or pin up's spot), `BFBallDrillThumb` (no thumb hole, for
  two-handed bowlers), `BFBallDrillState` (the screen's buttons and line after a drag), `BFBallDrillReset`,
  `BFBallDrillSave` (the sheet, the numbers; the game reloads the look) and `BFBallDrillClose`; `BFBallDrillSurface`
  (2.0.1, its surface: the box finish, 500 to 4000 grit, or polished, `BPBallDrill::surface`): `BPBallDrillSpec` is the
  spec with that finish, so Length (`BPBallMap`'s grit term), the game's friction column (`BPGritColumn`), the look's
  shine (`BPBallShine`) and Realistic oil's pickup and grip (`BPBallSmooth` into `ow::ParamsFor`) all follow it; iOS `BFShowDrill`
  (OilUI.mm, the menu's look), Android `Menu.drill`. `CbGripTick` (twice a second, `CbGripShow` on each ball the game draws: in
  your hand, rolling, its mirror, `InventaryData`'s renderers, the rack, a replay's ghost copies): on each wearing our
  sheet, the game's pin meshes (`ball_pin1` / `ball_pin2`) turned to our pin, and
  with no thumb hole a plug over the thumb (`CbPlugShow`: our own mesh, `CbPlugMesh` from `BPThumbPlug`, with a copy of
  the ball's material drawn before the game's hole mask) and the thumb's insert (`ball_holes_thumbs_one`) off, only
  with the plug there; all put back on one that shows another ball. Both plugs and cores are made by `CbChildMake` (a
  child renderer of the sphere with a copy of its material; `CbChild` resolves its methods once) from `CbMeshMake`.
- **A clear ball** (2.0.3, `src/BallClear.h`; Lane #1's Buzzsaw Crystal Bomb in `kBPReadyMade`): the spec's `clear` and
  `pin` (where its pin is on its photo; `BPDrillDefaultFor` starts its drill there, `BPDrillDefaultPin`). Its sheet's
  alpha is the shell's opacity, not its shine (`BPClearShell` at the import, `CbSheetAlpha` skips the shine; the shine
  check skips it). In `CbGripShow`, on each sphere wearing a clear ball's sheet: `CbCoreShow` (the core: `BPClearGem`'s
  gem and pin rod as two children, `CbCoreLook` colours their material copies, `CbArcTo` turns them to the pin; a
  replay copy's core is taken over) and `CbClearShell` (the material on the game's see-through shader from
  `CbClearShader`: Shader.Find, retried every 10 s; `CbClearM` its methods; queue 3000, `_Color` alpha 1).
  `CbClearKeep` (every frame, `CustomBallsTick`) puts a material back (`CbClearBack`) the frame it wears a sheet that
  isn't a live clear ball's, its core hidden. The menu's and the drill screen's pictures: `BPClearDrillRender`
  (`BPClearSeen` traces into the core). Debug info: the custom balls line's "clear balls" part.
- **Arsenal**: `ArsenalTick` filters and orders the Arsenal list (`BFSetArsenalQuery`, `BFArsenalLine`).
- **Startup and network**: `TutorialTick` (`BFRequestSkipTutorial`, `BFMenuSetSkipTutorialVisible`),
  `StuckTick`, `SpinnerTick`, `DiagTick`; `BFDnsHookStart` / `BFDnsHookSlots`; `BFNetMonitorStart`, `BFNetTest`;
  privacy: `BFPrivacyStart`, `BFPrivacyAcceptCount`, `BFPrivacyDebug`, `BFPrivacyPageVisible`.
- **Menu and UI glue**: `BFMenuToggle` (shake -> `BFHandleShake`), `BFMenuVisible`, `BFOverlayVisible` (Android:
  a panel is open), `BFMenuButtonRefresh`, `BFStatusLine`, `BFBallLine`. The menu's pop-ups are BowlingPlus's own
  panels in the menu's look (frosted glass, cyan pills; `OSheetLook` / `OChooseLook` with menu set, in `OilUI.mm`;
  Android: `UiKit.choices` / `confirm` / `ask`), not the system's: `BFShowChoices` (a list, the current one filled),
  `BFConfirm` (a question and its one action, or a message and OK: Skip the tutorial?, Backup failed), `BFAskText`
  (one line to type: Ball spin), `BFAskNumbers`, `BFShowPick` (pick up to a number of a list: a rack's balls;
  Android `UiKit.pick`) and `BFShowFilterList`. The oil editor's own panels keep its look.
- **Diagnostics**: `BFDebugInfo` (Copy debug info: one line per feature, the place to check anything after a
  device test; its `tick:` line is BowlingPlus's own time per frame, `BFEngineTick` timed into `src/TickTime.h`, and the
  `tick slowest parts` line names the slowest ticks: `TIMED(...)` wraps every call in `BFEngineTick` and its groups), `BFLog` / `BFLogLine` / `BFLogEvent` / `BFLogText` (Copy log), `BFDeviceLine`, `BFAppAssetList`,
  `BFWriteBackup`, `BFDataDir`.

## 6. Patterns used everywhere

- **Names, not addresses.** `Resolve()` fills the `N` table (classes, methods, field offsets) once. A name that
  isn't found leaves its entry null or -1, and every use checks it, so a game update turns a feature off instead
  of crashing.
- **`Ref`** holds a Unity object between frames through a GC handle and checks it still exists; **`ObjRef`** for
  plain C# objects. GC handles are pointer-sized (a `uint32_t` froze the game in 1.0.0).
- **`Seek` / `SeekFirst`**: a scene search that backs off (twice as long after each miss) so missing objects
  aren't searched for every frame.
- **Safe moments**: things that re-rack, redraw or swap grids wait for `LOC_START_POS`, `LOC_BALL_RETURNER` or
  `LOC_UPPER_SCREEN` (the ball isn't rolling).
- **Undo on leave**: every feature that changes the game keeps the original value (`s...Orig`) and puts it back
  when the switch goes off or you leave Practice.
- **Small pure functions for tests**: logic that can be checked on a computer is written as a function with
  plain arguments (`RoRackDecide`, `LoftVz`, `DampBounced`, `BFButtonSpot`, `ButtonSpot.clamp`); the checks cut it
  out of the live source (`tools/tests/common.py: function()`) and run it against fakes.
- **Logging**: `BFLog` for one-off events; counters shown in `BFDebugInfo` for anything per throw.

## 7. Ownership rules (one writer each)

| Thing | Who may write it |
|---|---|
| `gBF` / the settings file | Menu actions and the few automatic saves, always through `BFSaveConfig` (which refuses until `BFLoadConfig` has finished). |
| `InventaryData.rpmFactor` | `OwGripTick` only (the RPM boost's grip from `SpinTick` x the oily-ball grip; keeps `sRpmFactorOrig`, restores it after the throw). |
| A pattern's `_sourceOilMatrix` | `OilCustomTick` / `RestoreCustom` (keeps `sCustomBackup`) and `KeepOilTick` (keeps `sKeepClean`); custom oil calls `KeepOilReleaseFor` first, so Don't re-oil's clean copy always goes back before custom oil reads or writes a pattern. |
| A pattern's live `OilMatrix` | The game; `OilCustomTick` when it applies a pattern; `OwWearTick` (realistic oil, during a throw); `KeepOilTick` (Re-oil now, restoring `kept_oil.bin`). |
| `displacement_percent` (the game's oil push) | `OwDispTick` only (0 while realistic oil runs in Practice, the game's value otherwise). |
| `GameParams.OIL_SELECTED` | The game; `OilInvisibleTick` (random pattern) and puts yours back. |
| `RunPsycsTest._kegsUp` | The game; `SpareTick` / `ApplyPinMask`. (`PinToppleTick` only in the emulator trial.) |
| A lane pin's `linearVelocity` | The game's physics; `NoTapTick` (one push that tips the last pin); `PinWakeTick` only gives a pin its own velocity back (that keeps it awake). |
| The engine's `Random.Range` pointer | `PinTurnTick` only. |
| The trajectory LineRenderers' material, width and texture mode | The game; `TrajTick` (`TjApply` / `TjRestore`) only while `trajCustom` is on or being undone. |
| The replayer top bar's `anchoredPosition` / `sizeDelta` (`Main/Canvas`, `Fullscreen/Table_main`) | The game; `NotchTick` only. |
| `DragManager`'s position (your shoes) | The game; `ShotKeepTick` (keep board) only right after a throw, through `checkPositionX` + `set_Position`. |
| `MoveWithBallAnimated.yStart`, `MoveWithBall.dontMove` / `goToNormal` (the follow cameras) | The game; `ShotKeepTick` (camera stays put) from release to the next ball in hand, then put back. |
| `RunPsycsTest.positionStart.x` (the spot the game saves after a shot) | The game (`DragManager.ReleaseBall`); `ShotKeepTick` (keep board) from the ball leaving your hand until the pins. |
| `ReplayManager.playSound` (a replay's sound) | The game; `ReplaySoundTick` turns it back on for a replay playing in the replayer. |
| `RunPsycsTest._animation`'s "toScreenBackwards" state | The game; `ShotKeepTick` (camera stays put) puts it at its end once after a frozen shot. |
| `RunPsycsTest.curTime2ShowMenu` (through `tapToSkipPinspotterAnim`) | The game; `ShotKeepTick` (tap to skip with the camera frozen, skip the pinsetter). |
| The inventory's custom balls (items with store ids 900001+) and their store entries | `CustomBallsTick` only (added in Practice, taken out when you leave, leftovers at the start). |
| `ItemsVisualData._itemDatas` records and `DLCMemoryCash.loadedTextures` / `loadedVersions` entries with ids 991000+ | `CustomBallsTick` only (`CbLookEnsure`; the game's own ids are never touched). |
| A store ball's `RGmin` / `RGmax` / `RGmax1`, and the ball's inertia tensor's intermediate axis | The game; `CbCoreTick` while Real core is on in Practice (keeps `sCbCoreOrig`, puts them back). |

## 8. How to...

- **Add a setting**: a field at the end of `BFConfig` in both `BFShared.h`, its default in `BFLoadConfig` if it
  isn't false/0, the key in `Engine.mm` (load and save) and `Engine.cpp` (`BFConfigJson` and `BFConfigSet`), the
  menu row on both platforms (`Menu.mm`, `Menu.java` via `Config.set`). `static_checks.py` fails if a key is
  missing anywhere.
- **Add a tick**: a `static void SomethingTick()` in the `src/shared/` file of its feature, called from `TickAll`
  (`MainLoop.inc`) or a parent tick; name it in section 4 above; give it a debug info line.
- **Add shared code**: a `src/shared/Name.inc` (plain C++, the header comment says what it is), then
  `#include "shared/Name.inc"` at the same place in `src/Game.mm` and `android/native/Game.cpp`. Something only one
  platform can do (a folder, the screen) is a helper declared at the top of `Core.inc` and defined in both Game files.
- **Add a check**: a folder under `tools/tests/` with `run.py` (cut the live function with `function()`, compile
  with `build_and_run`), then a `run` line in `tools/tests/run_all.sh` and a row in `TEST_PLAN.md`.
- **Android build notification** (2.0.3, `.github/workflows/build-android.yml`): each push build also uploads the
  APK alone, unzipped (`archive: false`, named like the IPA: `BowlingPlus-<ver>_<MM_DD_YY_HHMM>.apk`, New York time),
  and with the secret `NTFY_TOPIC` posts to ntfy (`NTFY_SERVER`, default ntfy.sh): the download link (the upload's
  `artifact-url`) on success, the run's page on failure, nothing when cancelled or for a release.
- **Emulator trial** (`.github/workflows/emulator.yml`, by hand or when `tools/emu/` changes; the game download is
  kept between runs, `game_cache` to fetch it again): builds the patched
  Android game, runs it in an Android 11 emulator (x86_64, ARM translation) and prints screenshots and logs into the
  job log (`tools/emu/run.sh`, playing the steps in `tools/emu/scenario.txt`: waits, taps, swipes, screenshots,
  BowlingPlus commands, and with the emulator's root the game's saved data: `prefs` prints it, `seed` writes
  PlayerPrefs before `launch`, e.g. `TutorialComplete=1`, what the game's own skip saves; `waitui` waits for a button,
  `when` / `unless` run a step only if the last answer has a text, so one scenario copes with the seed taking or not); `tools/emu/shots.py` turns a saved log back into pictures. BowlingPlus answers the trial
  through `TestBridge` (Java, emulator only, senders with `android.permission.DUMP` only): `adb shell am broadcast -a
  com.bowlingplus.TEST --es cmd debug` (or `log`, `set` with `--es arg key=value`, `skipTutorial`, and the
  Android-only test tools `ui`, the buttons on screen, `click <name or label>`, and `tutorial state|popup|close|skip`,
  the game's `TutorialManager` through its own methods, and `storeBalls`, every store ball with every field the game keeps for
  it (its trajectories too) plus its friction tables, `Client.Core.Constants`, the power-to-weight table
  (`Parser.StatsParser`) and the player's strength, for the custom ball import (`docs/BALL_IMPORT.md`, `VERIFIED_NOTES.md` 11c), and `importBall <link>`, the custom ball import as the menu's Import button does it (`Menu.importBallNow`): `BFTestUi` / `BFTestClick` / `BFTestTutorial` /
  `BFTestStoreBalls`) runs
  `N.call` and prints the answer to logcat (tag `BowlingPlusTest`). The translator stops on the game's `SEVL` (spin-wait hint, "Undefined instruction
  0xd50320bf"), so the emulator's copy has `SEVL` / `WFE` made NOPs in the arm64 libraries' code
  (`tools/emu/nop_hints.py`, never for the APK people install).
- **Read the game's code** for a class: the iOS build workflow's "game report" (by hand) runs Il2CppDumper, and
  `tools/dev/disasm_report.py` (CLASSES: classes or `Class$$Method`, with their callers) and `tools/dev/dump_classes.py`
  (DUMP_CLASSES: a regex of class names, full declarations) print into the log.
- **Look up the game's own names** (classes, fields, scene objects and their UI layout, line materials):
  `tools/dev/game_report.py` on the game IPA, or run the iOS build workflow by hand with "game report" ticked and
  read the report from the log (`gh run view <id> --log`, between the GAME REPORT lines).
- **See what a push changed** (the diff viewer, for anyone, no code reading needed): `.github/workflows/diffview.yml`
  runs `tools/diffview/gen.py` on every push to test or main and publishes `tools/diffview/site/index.html` to GitHub
  Pages. The page looks like the iOS menu (read from `src/Menu.mm` each push): a red bubble on each feature, card and
  tab a push changed; a feature shows its changes (what changed, why: the commit's sentence about it, the code's own
  comment, the diff) and the code that runs it (functions that read its `gBF` field or call its `BF*` functions, and
  those only they reach), opened from raw.githubusercontent.com at that commit. Changes outside the features are on
  the Other tab in plain-named groups of files. The entries live on the branch `diffview-data` (one JSON per push).
  A repository secret `ANTHROPIC_API_KEY` (optional) adds a one-line description per change.
- **After any change**: `python3 tools/codemap/gen.py`, then `sh tools/tests/run_all.sh`.

<!-- BEGIN GENERATED (tools/codemap/gen.py) -->

## Generated index

Rebuilt by `python3 tools/codemap/gen.py`; `--check` (in `tools/tests/run_all.sh`) fails when it is out of date. A function with no comment shows "-": give new functions a one-line comment above them.

### Settings (key -> `BFConfig` field)

| Key | Field | What it is |
|---|---|---|
| `tex` | `textureFix` | Match Up BP / Pearl skin fix (looks only, works everywhere) |
| `speed` | `speedMult` | ball speed multiplier 1...5 (Practice only) |
| `spin` | `spinMult` | ball spin (RPM) multiplier 1...17 (Practice only) |
| `menuHelp` | `menuHelp` | show every description in the shake menu (off: they stay hidden) |
| `spare` | `spareMode` | pick pins at the start of each frame (Practice only) |
| `mask` | `lastPinMask` | bit i set = pin (i+1) standing |
| `auto` | `spareAuto` | rack lastPinMask every frame without asking |
| `fps120` | `fps120` | 120 FPS mode (needs CADisableMinimumFrameDurationOnPhone in Info.plist) |
| `privacyOK` | `privacyOK` | you accepted the My.Games privacy page once: it's pressed for you, out of sight, from now on |
| `unstick` | `unstick` | time limits for loading waits / spinners that can hang forever |
| `ipv4` | `gameIPv4` | resolve the game's servers to IPv4 only (their IPv6 doesn't answer) |
| `oilMirror` | `oilMirrorFix` | draw the oil on the side the physics uses (fixes mirrored carrydown) |
| `oilBreak` | `oilBreakdown` | redraw the lane oil after every shot (practice) |
| `oilInvis` | `oilInvisible` | hide the oil + random unlocked built-in pattern every game (practice) |
| `oilThick2` | `oilThickness` | lane oil colors show thickness (display only) |
| `oilHue` | `oilHue` | oil color hue 0-1 for the lane, -1 = the game's own |
| `pinImage` | `pinImage` | pins use the player's own image (looks only) |
| `bgImage` | `bgImage` | the alley background uses the player's own picture (looks only) |
| `bgTitle` | `bgTitle` | ...and the room's name stays on it |
| `pinPhys` | `pinPhys` | realistic pin physics (Practice): pin collider friction, ball continuous collision |
| `pinFric` | `pinFric` | ...the pins' friction (0 = recommended: 0.40, or 0.25 with pinRate2x; see Game PinFriction) |
| `pinRate2x` | `pinRate2x` | ...and physics twice as often (experimental: writes the engine's fixed step) |
| `oilShowOrig` | `oilShowOrig` | the game's SHOW_OIL_PATTERN while invisible oil keeps it at 0 in memory (0: not changed) |
| `noTap9` | `noTap9` | game mode: 9-pin no-tap (9 or more on a full rack is a strike; Practice) |
| `logHosts` | `logHosts` | log every server hostname the game looks up (diagnostics; off by default) |
| `menuButton` | `menuButton` | show a draggable on-screen button to open the menu, as well as shake |
| `fbWebLogin` | `fbWebLogin` | Facebook login through the browser instead of the Facebook app (on by default) |
| `hideBallStats` | `hideBallStats` | hide the ball stats, in your hand and on the ball rack (looks only, everywhere) |
| `loftHud` | `loftHud` | Practice: the loft slider while you hold the ball (on by default, set in BFLoadConfig) |
| `loftFt` | `loftFt` | ...loft in feet, 0 = the game's own release (0...BF_MAX_LOFT) |
| `arsSort` | `arsSort` | Arsenal order: 0 the game's, 1 name, 2 power, 3 hook, 4 length, 5 RPM, 6 condition |
| `arsDesc` | `arsDesc` | ...high to low (Z to A for names) |
| `rampsMode` | `rampsMode` | game mode: ramps & obstacles (Practice) |
| `rampsBest` | `rampsBest` | ...the best game played in it |
| `roRamps` | `roRamps` | ...which obstacles it uses (all on by default, set in BFLoadConfig) |
| `roStools` | `roStools` | ...which obstacles it uses (all on by default, set in BFLoadConfig) |
| `roGates` | `roGates` | ...which obstacles it uses (all on by default, set in BFLoadConfig) |
| `loftSwipe` | `loftSwipe` | ...the LOFT slider hides at the right edge until swiped in |
| `rackDial` | `rackDial` | 2.0.1: the rack presets' dial at the rack (the Quick bar's RACKS toggle; off by default) |
| `oilReal` | `oilReal` | Practice: realistic oil (src/OilWear.h): the ball wears the lane by its cover, speed and revs |
| `oilWearX` | `oilWearX` | ...wear speed: 0 Real (x1), 1 Faster (x2), 2 Fastest (x4) |
| `keepOil` | `keepOil` | Practice: don't re-oil: a new game keeps the worn lane until you change patterns or re-oil |
| `oilRings` | `oilRings` | ...the oil the ball picks up shows as rings on it (on by default, set in BFLoadConfig) |
| `wipeAuto` | `wipeAuto` | ...the ball is wiped after every throw |
| `quickItems` | `quickItems` | the Quick bar's buttons (src/QuickBar.h BP_QB_*; BP_QB_DEFAULT, set in BFLoadConfig) |
| `menuTab` | `menuTab` | the menu's last tab: 0 Play, 1 Oil, 2 Look, 3 Setup |
| `trajCustom` | `trajCustom` | custom trajectory line (src/Trajectory.h; looks only, everywhere) |
| `trajColor` | `trajColor` | ...its color (BP_TRAJ_*) |
| `trajAlpha` | `trajAlpha` | ...opacity 0.1-1 (0.85, set in BFLoadConfig) |
| `trajWidth` | `trajWidth` | ...width, times the game's 0.05 (0.1-3; 0.25, set in BFLoadConfig) |
| `trajFade` | `trajFade` | ...fades toward the pins |
| `trajLength` | `trajLength` | ...how much of the line shows, 0.25-1 (1, set in BFLoadConfig) |
| `replayNotch` | `replayNotch` | the replay's scoreboard and Select shot below a notch / Dynamic Island (on, set in BFLoadConfig) |
| `keepBoard` | `keepBoard` | 1.8.1: the next shot starts on the board you started this one from (Practice; src/ShotKeep.h) |
| `camStill` | `camStill` | 1.8.1: the camera stays where it was when the ball left your hand (looks only, everywhere) |
| `autoAdvance` | `autoAdvance` | 1.8.1: skip the pinsetter after each shot (the game's own tap to skip; not in the tutorial) |
| `realCore` | `realCore` | 1.8.2: every ball with known specs rolls with its real RG, differential and asymmetry (Practice; src/BallCores.h) |
| `pinFricV2` | `(marker)` | - |

### Per-frame ticks (who calls each)

| Tick | File | Called from |
|---|---|---|
| `BFEngineGuardTick` | `android/native/Engine.cpp` | `N_tick` |
| `PrivacyTick` | `src/Privacy.mm` | `BFPrivacyStart` |
| `ArsenalTick` | `src/shared/ArsenalSearch.inc` | `TickAll` |
| `BannerTopTick` | `src/shared/Banner.inc` | `TickAll` |
| `CbCoreTick` | `src/shared/CustomBalls.inc` | `CustomBallsTick` |
| `CbGripTick` | `src/shared/CustomBalls.inc` | `CustomBallsTick` |
| `CbProbeTick` | `src/shared/CustomBalls.inc` | `CustomBallsTick` |
| `CbTestRebuildTick` | `src/shared/CustomBalls.inc` | `CustomBallsTick` |
| `CustomBallsTick` | `src/shared/CustomBalls.inc` | `TickAll` |
| `BgTick` | `src/shared/EngineMethods.inc` | `TickAll` |
| `NoTapTick` | `src/shared/GameModes.inc` | `TickAll` |
| `FpsTick` | `src/shared/HighFps.inc` | `TickAll` |
| `OverlayFpsTick` | `src/shared/HighFps.inc` | `FpsTick` |
| `BFEngineTick` | `src/shared/MainLoop.inc` | `tick:` |
| `OilTick` | `src/shared/MainLoop.inc` | `TickAll` |
| `OilThicknessTick` | `src/shared/OilColors.inc` | `OilTick` |
| `OilCustomTick` | `src/shared/OilCustom.inc` | `OilTick` |
| `OilInvisibleTick` | `src/shared/OilInvisible.inc` | `OilTick` |
| `OilBreakdownTick` | `src/shared/OilMirror.inc` | `OilTick` |
| `OilMirrorTick` | `src/shared/OilMirror.inc` | `OilTick` |
| `ReplayOilTick` | `src/shared/OilMirror.inc` | `OilMirrorTick` |
| `PinImageTick` | `src/shared/PinImage.inc` | `TickAll` |
| `PinPhysTick` | `src/shared/PinPhysics.inc` | `TickAll` |
| `PinToppleTick` | `src/shared/PinPhysics.inc` | `TickAll` |
| `PinTraceTick` | `src/shared/PinPhysics.inc` | `TickAll` |
| `PinWakeTick` | `src/shared/PinPhysics.inc` | `TickAll` |
| `RateTick` | `src/shared/PinPhysics.inc` | `TickAll` |
| `PinTurnTick` | `src/shared/PinTurn.inc` | `TickAll` |
| `PinsetterTurnTick` | `src/shared/PinTurn.inc` | `PinTurnTick` |
| `SweeperBannerTick` | `src/shared/PinTurn.inc` | `PinTurnTick` |
| `TurnCountTick` | `src/shared/PinTurn.inc` | `PinTurnTick` |
| `BallStatsTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `Bp175Tick` | `src/shared/PlayTools.inc` | `TickAll` |
| `DampTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `GameModeTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `HandTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `LaneRefTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `LoftTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `RampsScoreTick` | `src/shared/PlayTools.inc` | `GameModeTick` |
| `RampsTick` | `src/shared/PlayTools.inc` | `Bp175Tick` |
| `RoFallTick` | `src/shared/PlayTools.inc` | `RampsTick` |
| `RoMoveTick` | `src/shared/PlayTools.inc` | `RampsTick`, `RoReplayTick` |
| `RoPinsTick` | `src/shared/PlayTools.inc` | `RampsTick` |
| `RoRackTick` | `src/shared/PlayTools.inc` | `RampsTick` |
| `RoReplayTick` | `src/shared/PlayTools.inc` | `RampsTick` |
| `RoSnapKeyTick` | `src/shared/PlayTools.inc` | `RampsTick` |
| `RoStoolsTick` | `src/shared/PlayTools.inc` | `RoThrowTick` |
| `RoThrowTick` | `src/shared/PlayTools.inc` | `RampsTick` |
| `RackPresetsTick` | `src/shared/RackPresets.inc` | `TickAll` |
| `Bp177Tick` | `src/shared/RealisticOil.inc` | `TickAll` |
| `KeepOilTick` | `src/shared/RealisticOil.inc` | `Bp177Tick` |
| `OwDispTick` | `src/shared/RealisticOil.inc` | `Bp177Tick` |
| `OwGripTick` | `src/shared/RealisticOil.inc` | `Bp177Tick`, `SpinTick` |
| `OwRingsTick` | `src/shared/RealisticOil.inc` | `Bp177Tick` |
| `OwTextTick` | `src/shared/RealisticOil.inc` | `Bp177Tick` |
| `OwWearTick` | `src/shared/RealisticOil.inc` | `Bp177Tick` |
| `ReleaseButtonsTick` | `src/shared/ReleaseButtons.inc` | `TickAll` |
| `InHandFallbackTick` | `src/shared/SkinInHand.inc` | `TickAll` |
| `CurrentBallTick` | `src/shared/Skins.inc` | `TickAll` |
| `SkinDataTick` | `src/shared/Skins.inc` | `TickAll` |
| `SkinRefreshTick` | `src/shared/Skins.inc` | `TickAll` |
| `BallCCDTick` | `src/shared/SpeedSpinSpare.inc` | `TickAll` |
| `SpareTick` | `src/shared/SpeedSpinSpare.inc` | `TickAll` |
| `SpeedTick` | `src/shared/SpeedSpinSpare.inc` | `TickAll` |
| `SpinTick` | `src/shared/SpeedSpinSpare.inc` | `TickAll` |
| `DiagTick` | `src/shared/Startup.inc` | `TickAll` |
| `GameLoggerTick` | `src/shared/Startup.inc` | `DiagTick` |
| `SpinnerTick` | `src/shared/Startup.inc` | `TickAll` |
| `StuckTick` | `src/shared/Startup.inc` | `TickAll` |
| `TutorialTick` | `src/shared/Startup.inc` | `TickAll` |
| `Bp179Tick` | `src/shared/Trajectory.inc` | `TickAll` |
| `NotchTick` | `src/shared/Trajectory.inc` | `Bp179Tick` |
| `TrajTick` | `src/shared/Trajectory.inc` | `Bp179Tick` |
| `Bp181Tick` | `src/shared/YourShot.inc` | `TickAll` |
| `ReplaySoundTick` | `src/shared/YourShot.inc` | `Bp181Tick` |
| `ShotKeepTick` | `src/shared/YourShot.inc` | `Bp181Tick` |

### Shared by both platforms (`src/shared/`)

#### `src/shared/ArsenalOrder.inc` (7)

| Function | What it does |
|---|---|
| `static void ArsNameC(void *item, char *buf, size_t size)` | (for the shared Arsenal order block below) |
| **Arsenal order (1.7.5)** | |
| `static void ArsResolve(void *it)` | - |
| `static float ArsField(void *it, int i)` | - |
| `static float ArsValue(void *it, int key)` | - |
| `static int ArsSortWanted()` | key \| 0x100 for high to low (Z to A); 0 = the game's order |
| `static void ArsSortItems(void **items, int n, int sort)` | - |
| `static void ArsSortDebug(char *buf, size_t size)` | - |

#### `src/shared/ArsenalSearch.inc` (3)

| Function | What it does |
|---|---|
| `void BFSetArsenalQuery(const Str &q)` | - |
| `static void ResetArsenalScroll(void *ars)` | The game itself calls ResetScroll() after building the list: it re-counts the items and resizes the scroll area. |
| `static void ArsenalTick()` | - |

#### `src/shared/BPTexture.inc` (7)

| Function | What it does |
|---|---|
| `inline float Hash(int x, int y)` | - |
| `inline float Fade(float t)` | - |
| `inline float Noise(float x, float y)` | - |
| `inline float Fbm(float x, float y)` | - |
| `inline float Mix(float a, float b, float t)` | - |
| `inline float Step(float e0, float e1, float x)` | - |
| `static std::vector<uint8_t> MatchUpBPTexturePNG(int size)` | - |

#### `src/shared/Banner.inc` (2)

| Function | What it does |
|---|---|
| **the sweeper's banner stays in front of the bar (everywhere, looks only)** | |
| `static void BannerTopFind(void *logo, void *bar)` | - |
| `static void BannerTopTick()` | - |

#### `src/shared/Core.inc` (24)

| Function | What it does |
|---|---|
| **what each platform's Game file supplies (defined there, after the shared code)** | |
| `static int BallCDM()` | Sweep-based CCD (ContinuousDynamic) only follows straight-line motion. |
| **Names we look up once the game has loaded** | |
| `static int Off(Il2CppClass *k, const char *name)` | - |
| `static const MethodInfo *Meth(Il2CppClass *k, const char *name, int argc, const char *p0 = nullptr, const c...` | - |
| `static bool Resolve()` | - |
| `static void *ReadStaticObj(FieldInfo *&f, Il2CppClass *k, const char *name)` | Reads a static object field directly - no game getters, so no side effects (e.g. ItemHolder.Instance CREATES the item database if it does... |
| **Helpers** | |
| `static void *Elem(Il2CppArray *a, size_t i)` | - |
| `static Il2CppArray *FindAll(Il2CppObject *type)` | active scene objects |
| `static Il2CppArray *FindAllLoaded(Il2CppObject *type)` | everything in memory, incl. assets |
| `static void *FirstAlive(Il2CppArray *a)` | - |
| `static void *GameObjectOf(void *component)` | - |
| `static void *GetComp(void *go, Il2CppObject *type)` | - |
| `static void *GetCompInChildren(void *go, Il2CppObject *type)` | - |
| `static Str NameOf(void *unityObject)` | - |
| `static void DontUnload(void *unityObject)` | HideFlags.DontUnloadUnusedAsset |
| `static Str Squash(const Str &s)` | "Match-Up BP" -> "matchupbp" |
| `static const std::vector<Json> &Items(const Json *j)` | - |
| `static bool ReadList(void *list, ListView &lv)` | System.Collections.Generic.List<T> |
| **Game state** | |
| `static double TickNowUs()` | - |
| `static void NotReady()` | - |
| `static void *SeekFirst(Seek &k, Il2CppObject *type, int base, int cap)` | - |
| `static bool AtMainMenu()` | The game's own main menu is up, so its startup (scene, data, login) is done. |
| `static void UpdateState()` | - |
| **Pin physics fix** | |
| `static void SetCDM(void *rb, int mode)` | - |
| `static void *BallBody()` | - |

#### `src/shared/CustomBalls.inc` (104)

| Function | What it does |
|---|---|
| `static BPBallSpec CbSpecOf(const CbEntry &e)` | The spec a ball rolls with: its pin's layout (the core's differential, BallDrill.h) and its surface (2.0.1's grit, in place of the box fi... |
| `static BPBallGame CbGameOf(const CbEntry &e)` | A ball's game numbers: from that spec. |
| `static Str CbInGameLocked(const BPBallSpec &s)` | The store's name for the ball when the game already has it (else ""): such a ball isn't imported or used, since the player might not have... |
| `static Str CbInGameText(const BPBallSpec &s, const Str &match)` | What the menu says when a ball is refused for being in the game. |
| `static Str CbDir()` | - |
| `static Str CbFile(int id, const char *what)` | - |
| `static void CbReadLocked()` | balls.json -> sCbList (once) |
| `static bool CbWriteLocked()` | - |
| `static CbEntry *CbFindLocked(int id)` | - |
| `static const char *CbGrit(int polishing)` | - |
| `static Json CbSummary(const BPBallSpec &s, const BPBallGame &g)` | what the menu shows for a ball |
| `Str BFBallPresetsJson()` | Ready-made: balls run through the texture pipeline and found good (src/BallReadyMade.h: links, and for a ball whose page can't be read it... |
| `Str BFBallSetRg(int id, float rg, float diff)` | RG and differential you type in for a library ball (the page had none, or you have better numbers): its game numbers follow, and the game... |
| `Str BFBallBrandsJson()` | "Find a ball" in the menu (no browser needed): the brands in the built-in list (src/BallCatalog.h), as [{brand, count, turntables}], and... |
| `Str BFBallFindJson(const Str &brand, const Str &query)` | - |
| `Str BFBallFetchUrl(const Str &link)` | The address to fetch for a product link (a Shopify store's product: its .json). |
| `Str BFBallParse(const Str &url, const Str &body)` | Reads a fetched page; on success it waits for its photo (BFBallBuild), and its turntable frames if it has one (BFBallAddFrame first). |
| `Str BFBallReadyMade(const Str &url)` | A ready-made ball that carries its own numbers (src/BallReadyMade.h: its page can't be read): what BFBallParse would give, without the pa... |
| `Str BFBallWeights(const Str &reply)` | The store's product search reply for the page read last (its weightsUrl): the 15 lb ball's RG / differential replace the page's. |
| `bool BFBallAddFrame(int index, int count, const uint8_t *rgba, int w, int h)` | A turntable frame (index of count) of the page read last. |
| `static bool CbShineCheckLocked(int id)` | - |
| `static bool CbSaveSheetLocked(int id, const BPImage &sheet, const char *base)` | <id>_<base>.png and .rgba |
| `static void CbSheetAlpha(BPImage &sheet, const BPBallSpec &s)` | A game sheet's alpha: its surface's shine (the game's ball shader reads alpha as the reflection), except a clear ball's (2.0.3), whose al... |
| `static bool CbSetBaseLocked(CbEntry &e, const BPImage &base)` | A new undrilled sheet for a ball (its import, your own picture, back to the website's): kept as its base, and the game's sheet made from... |
| `static bool CbDrillCheckLocked(int id)` | - |
| `Str BFBallBuild(const uint8_t *rgba, int w, int h)` | The photo of the page read last (RGBA, rows top to bottom): builds the ball's sheet (from its turntable when all its frames came, else fr... |
| `Str BFBallUsePicture(int id, const uint8_t *rgba, int w, int h)` | Your own picture for a library ball: a ball photo (a round ball on a plain or see-through background) goes through the same look as a web... |
| `void BFBallUseSitePicture(int id)` | Back to the sheet made from the website. |
| `Str BFBallListJson()` | The library for the menu: [{id, active, custom, turntable, name, brand, line, details, ...}]. |
| `void BFBallSelect(int id)` | - |
| `void BFBallRemove(int id)` | - |
| `Str BFBallStatus()` | - |
| `static int CbShownIdLocked()` | The ball the menu shows first: the custom ball in your hand (Practice), else the one in use; 0 none. |
| `bool BFBallPreview(float angle, uint8_t *out, int w, int h)` | One frame of the menu's spinning ball (the one in your hand, else the one in use; RGBA, w x h). |
| `static Str CbDrillStateLocked(const CbEntry &e, const BPBallDrill &d)` | - |
| `Str BFBallDrillOpen(int id)` | Opens the work on a library ball: its drill as saved and its undrilled sheet. |
| `bool BFBallDrillRender(int side, uint8_t *out, int w, int h)` | One picture of the work (RGBA, w x h): side 0 the grip (fingers at the top), 1 the other side. |
| `float BFBallDrillRadius(int w, int h)` | - |
| `void BFBallDrillDrag(int side, float dx, float dy, float R)` | A drag on a picture (dx right, dy down, pixels; R |
| `Str BFBallDrillMovePin(bool pin)` | What drags move: the pin (true) or the design. |
| `Str BFBallDrillThumb(bool none)` | No thumb hole (two-handed) or the game's. |
| `Str BFBallDrillSurface(int surface)` | The state as it is (after drags: the line follows the pin). |
| `Str BFBallDrillState()` | - |
| `void BFBallDrillTwist(float degrees)` | The design turned round the pin (degrees). |
| `Str BFBallDrillLayout(int layout)` | The pin put at pin down's spot (0: the game's own) or pin up's (1). |
| `Str BFBallDrillReset()` | The design back to where every ball starts (the logo just above the finger holes), the pin and thumb kept. |
| `Str BFBallDrillSave()` | Keeps the work: the ball's drill, its game sheet turned to it, its numbers for the layout; the game reloads its look (and, if the layout... |
| `void BFBallDrillClose()` | Leaves the work without keeping it. |
| `static CbLive *CbLiveById(int id)` | The live ball with this library id, store id or sheet (or null). |
| `static CbLive *CbLiveByShopId(int sid)` | - |
| `static CbLive *CbLiveByTex(void *tex)` | - |
| `static CbLive *CbLiveInUse()` | The ball in use's live entry, or the first live one (debug info, the look probe). |
| `static void CbSetStatus(const Str &s)` | - |
| `static void *CbHolder()` | - |
| `static void *CbInventory(void *holder)` | ItemHolder._inventory (InventoryItemHolder) |
| `static int CbOff(void *obj, const char *name)` | A field's offset by name, looked up once per class (these classes don't change while the game runs). |
| `static void CbSetF(void *obj, const char *name, float v)` | - |
| `static void CbSetI(void *obj, const char *name, int v)` | - |
| `static void *CbItemByShop(void *holder, int shopId)` | the item the game holds for a store id (or null) |
| `static void CbInventoryChanged(void *holder, bool save)` | the rack and arsenal refresh; the local copy saved |
| `static bool CbIsOursId(int sid)` | - |
| `static void CbLeaveCurrent(void *holder)` | The ball in your hand isn't ours any more: the game's current ball becomes another owned ball. |
| `static std::vector<void *> CbOurItems(void *holder)` | Every ball of ours in the game's inventory (ids 900001..900999), from its own list. |
| `static void CbRemove(bool leftovers, CbLive *only)` | Takes live balls out (one, or all: leaving Practice) or any left over from an earlier run. |
| `static void CbRemoveAll(bool leftovers)` | - |
| `static void *CbTemplate()` | A store ball to copy |
| `static void CbApplyNumbers(CbLive &l, void *shop)` | our store entry's numbers (Real core decides the RG) |
| `static void *CbLoadPng(const Str &path)` | a PNG file as a Texture2D (the game's own LoadImage) |
| `static int CbTexDlc(int id)` | - |
| `static bool CbCatalogEnsure(int dlc, int type, int sub)` | The game's catalog record for one of our skin ids (ItemsVisualData |
| `static bool CbCacheDicts(void *&texD, void *&verD)` | DLCMemoryCash's two dictionaries (static; null until the game first loads a skin). |
| `static bool CbCacheSet(int dlc, void *tex)` | DLCMemoryCash: the loaded texture and its version for a skin id, so the game finds it already loaded. |
| `static bool CbCacheHas(int dlc)` | still in the cache (the game can clear it) |
| `static bool CbLookEnsure(CbLive &l, bool force)` | Our sheet and picture loaded and in the catalog and cache (again if the game freed them). |
| `static bool CbAdd(CbLive &l, void *tmpl)` | - |
| `static bool CbOnRack(void *item)` | Is our ball on the rack? |
| `static void CbKeepRelease(CbLive &l)` | Its release settings, kept when you change them (the release screen writes them on the owned ball). |
| `static int CbCoverFor(const Str &name)` | The realistic-oil cover of a live custom ball by its name, or -1 (RealisticOil.inc asks this first). |
| `static void CbCoreRestore()` | - |
| `static void CbCoreTick(bool practice)` | - |
| `static bool CbKeepOneInGame(CbLive &L)` | - |
| `static bool CbKeepInGame()` | every live ball |
| `static void CbTestRebuildTick()` | - |
| `Str BFBallTestStoreRebuild(int holdSeconds)` | - |
| `static std::vector<int> CbWantedIdsLocked()` | - |
| `static void CbLiveFrom(CbLive &l, const CbEntry &e)` | A library entry's numbers and drill into a live ball (the game objects it has stay). |
| `static void CustomBallsTick()` | Every frame: the live custom balls into the game in Practice, out of it otherwise; their looks; Real core. |
| `static void CbProbeTick()` | - |
| `static void *CbMeshMake(const BPPlugMesh &pm, const char **why)` | A new Mesh from a BPPlugMesh (its vertices, normals, UVs and triangles), kept loaded; null with why. |
| `static void *CbPlugMesh()` | The plug's mesh, made once |
| `static CbChildApi &CbChild()` | - |
| `static void *CbChildMake(void *sphere, const char *name, void *mesh, void *src, int queue, void **matOut, c...` | A new child of a sphere renderer's transform (its frame: centred, turned and sized as it is) drawing mesh with a new material copied from... |
| `static bool CbPlugShow(void *sphere, bool on)` | The plug under a sphere renderer, made if it isn't there, shown or hidden; its material kept a copy of the sphere's (our sheet, its offse... |
| `static Quat CbArcTo(const float pin[3])` | The turn from the game's pin spot (0, 0, 1) to a pin (OBJ frame), in Unity's frame (the OBJ frame with x flipped): about (0, 0, 1) x pin. |
| `static CbClearApi &CbClearM()` | - |
| `static void *CbClearShader()` | The see-through shader for a clear shell: the game's glass ("Steklo 1": a reflection cubemap as the balls' own shader has, so the ball's... |
| `static void CbClearBack(CbClearMat &m)` | A see-through material back as it was (its shader, colour and the shader's own queue). |
| `static void CbClearShell(void *sphere, void *mat, bool on)` | The shell: a sphere's material see-through while it wears a clear ball's sheet (on), else back as it was. |
| `static void CbClearKeep()` | Each frame: a see-through material that wears another sheet now (the game put the next ball in your hand), or whose ball isn't in the gam... |
| `static void CbCoreLook(void *mat, void *src, const float rgb[3])` | A core child's material: the ball's own (its reflection) on the shader it had, no sheet (white), the part's colour. |
| `static void CbCoreShow(void *sphere, const CbLive *L, void *copiedGem, void *copiedPin)` | A clear ball's core under a sphere renderer (L: the clear ball it wears, or null to hide it): made if it isn't there (or taken over from... |
| `static void CbGripShow(void *go)` | - |
| `static void CbGripTick()` | Every ball the game draws, twice a second: in your hand (RunPsycsTest.sphere_render, which the replay plays too), rolling (sphere), Inven... |
| `static Str CustomBallsLine()` | Copy debug info's line. |

#### `src/shared/DebugInfo.inc` (3)

| Function | What it does |
|---|---|
| **the game's two-lane system (read-only, for Copy debug info)** | |
| `static void FieldText(void *obj, Il2CppClass *k, const char *name, char *out, size_t n)` | - |
| `static void LaneDebug(char *buf, size_t size)` | - |
| `Str BFDebugInfo(void)` | - |

#### `src/shared/EngineMethods.inc` (13)

| Function | What it does |
|---|---|
| `Str BFBgImagePath(void)` | Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same names around it). |
| **engine methods for the two parts below, found by full signature on first use** | |
| `static const MethodInfo *XM(Il2CppClass *k, const char *name, int argc, const char *t0 = nullptr, const cha...` | - |
| `static void ExtraResolve()` | - |
| `static bool NameStarts(void *obj, const char *prefix)` | - |
| **the game's own pin picture, for the pin library's "Off" preview (looks only)** | |
| `static bool GamePinPNG(std::vector<uint8_t> &png)` | - |
| **your own alley background (looks only)** | |
| `static bool BgFileStamp(const std::string &path, double &stamp)` | - |
| `static void BgDropTexture()` | - |
| `static bool BgLoad()` | bg_image.png -> texture + 3 sprites (when it changed) |
| `static void BgFindPanels()` | The panels (OBJ_BG_banner_<n>_940x850 Images) and their TitleSubcanvas, found once and kept. |
| `static void BgShowTitles(bool show)` | - |
| `static void BgApply(bool on)` | - |
| `static void BgTick()` | - |
| `static void BgDebug(char *buf, size_t size)` | - |

#### `src/shared/GameModes.inc` (6)

| Function | What it does |
|---|---|
| **the game's own settings, for the game modes** | |
| `static void *GameSettingsNow()` | - |
| `static int GameSettingGet(int type)` | - |
| `static bool GameSettingSet(int type, int value, bool save)` | save: through GameParams (as the game's own menu does) |
| **game mode: 9-pin no-tap (Practice)** | |
| `static bool NtPinStanding(int i, void *go)` | - |
| `static void NoTapTick()` | - |
| `static void NoTapDebug(char *buf, size_t size)` | - |

#### `src/shared/HighFps.inc` (5)

| Function | What it does |
|---|---|
| **120 FPS mode** | |
| `static void SetTargetFps(int v)` | - |
| `static int HighFps()` | High frame rate mode's target: the screen's top refresh rate at its resolution (BP.java: 120, 144 Hz...), or 120 if that isn't known or t... |
| `static void OverlayFpsTick()` | - |
| `static void FpsTick()` | - |
| `Str BFFpsLine(void)` | - |

#### `src/shared/MainLoop.inc` (8)

| Function | What it does |
|---|---|
| `static void OilTick()` | Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same names around it). |
| **Every feature's per-frame work, in order.** | |
| `static void TickAll()` | - |
| `void BFEngineTick(void)` | - |
| `Str BFStatusLine(void)` | - |
| `Str BFBallLine(void)` | - |
| `Str BFArsenalLine(void)` | - |
| `static float InvokeFloat(const MethodInfo *m, void *obj, float fallback)` | - |
| `static Str PathInfo(int id)` | "123 Text_X_Y.png" for the debug info |

#### `src/shared/OilColors.inc` (6)

| Function | What it does |
|---|---|
| **5) show oil thickness (display only)** | |
| `static void HsvToRgb(float h, float s, float v, float out[3])` | - |
| `static bool ThickApply(bool on)` | - |
| `static void ThickRedrawIndex(int idx)` | redraw one pattern's cached picture with the current colors |
| `static void OilThicknessTick()` | every 30 frames |
| `static Str OilReport(bool live)` | "Copy debug info" oil report: what the engine computed for the custom pattern next to what is on the lane right now, sampled every 5 ft o... |
| `void BFOilApplyHue(void)` | called by the color picker: the next frame shows it |

#### `src/shared/OilCustom.inc` (17)

| Function | What it does |
|---|---|
| **4) custom patterns through the game's Kegel engine** | |
| `static void *TemplateAsset(int index)` | a real pattern file, for the machine settings |
| `static bool KegelSteps(void *pattern, const Json *fwd, const Json *rev)` | - |
| `static Json KegelReadSteps(void *list)` | [[start, stop, loads, speed, endFeet], ...] |
| `static Json KegelRun(int templateIndex, const Json *fwd, const Json *rev, int drop)` | Runs the game's Kegel engine. |
| **BowlingPlus's copy of the game's Kegel drawing (Kegel.Drawer.Graph3DForward / Graph3DRever** | |
| `static int NetRound(double x)` | .NET Math.Round: halves go to the even number |
| `static void KegelEnds(const Json *fwdIn, const Json *revIn, bool exact, std::vector<KStep> &fwd, std::vecto...` | Step ends: exact = the sheet's "End" column; otherwise LoadScreen.get_EndFootage's new math. |
| `static void KegelDraw(const std::vector<KStep> &fwd, const std::vector<KStep> &rev, int travel, float U[41]...` | fillGaps (BowlingPlus improvement, custom patterns only): the game only carries oil past a board's LAST oiled foot. |
| **Kegel-accurate oil, v2 (custom patterns, "Kegel-accurate oil" on)** | |
| `static float KegelDensity(const KStep &k)` | - |
| `static void KegelExactChainV(const std::vector<KStep> &fwdIn, const std::vector<KStep> &revIn, int drop, bo...` | Step ends from the sheet's loads and speeds. precise: the given ends are exact (Kegel's .Pattern file, the collection): use them as they... |
| `static std::vector<KStep> KegelParseSteps(const Json *in)` | - |
| `static void KegelDrawExactK(const std::vector<KStep> &fwd, const std::vector<KStep> &rev, int drop, int fee...` | - |
| `static Json KegelDrawPattern(const Json *fwdIn, const Json *revIn, int drop, bool exact, bool custom, int f...` | - |
| `static Str KegelSelfCheck(int index)` | Engine self-check for the oil report: draw one of the game's own patterns with our copy (its steps and brush drop as the game reads them)... |
| `static void RestoreCustom()` | - |
| `static void OilCustomTick()` | - |
| **4b) the game's own patterns as Kegel steps (the editor's "Start from")** | |
| `static const Json *BuiltinSpec(int idx, void *desc)` | - |
| `Json BFOilBuiltinSpec(int idx)` | for the editor's "Start from" |

#### `src/shared/OilInvisible.inc` (2)

| Function | What it does |
|---|---|
| **3) invisible oil: hidden drawing + a random unlocked built-in pattern every game** | |
| `static int RandomUnlockedOil(int avoid)` | returns OIL_SELECTED value (1 + list index), or -1 |
| `static void OilInvisibleTick()` | - |

#### `src/shared/OilLane.inc` (11)

| Function | What it does |
|---|---|
| **Oil (practice)** | |
| `static bool GridOf(void *arr, OilGrid &g)` | float[,]: bounds at +0x10, data at +0x20 |
| `static void *OilGenerator()` | - |
| `static bool OilList(ListView &lv)` | - |
| `static void OilDescOffsets(void *desc)` | - |
| `static int OilSelected()` | - |
| `static void SetOilSelected(int v)` | - |
| `static void *OilDescAt(int index)` | - |
| `static void *CurrentOilDesc()` | - |
| `static bool LiveIsClean(void *desc)` | live grid == clean grid (fresh oil, e.g. a new game) |
| `static bool InPractice()` | - |
| `static bool InPracticeOil()` | For the oil features a shot replay is still part of the practice game. |

#### `src/shared/OilLibrary.inc` (6)

| Function | What it does |
|---|---|
| **for the pattern library UI** | |
| `bool BFOilReady(void)` | - |
| `Json BFOilBuiltins(void)` | - |
| `Json BFOilCompute(int templateIndex, const Json *fwd, const Json *rev, int drop, bool exact, int feet, bool...` | fwd and rev null: the game's own pattern at templateIndex (its steps, as the game reads them, and its drop). |
| `void BFOilSetCustom(const Json *pattern)` | - |
| `bool BFPracticeLobbyOpen(void)` | - |
| `Str BFOilStatusLine(void)` | - |

#### `src/shared/OilMirror.inc` (8)

| Function | What it does |
|---|---|
| **1) mirror fix** | |
| `static void SetOilWrap(void *tex)` | The flip needs the oil texture on Repeat, but the game makes each pattern's texture on Clamp when it first shows it (GenerateRG16Texture;... |
| `static void OilPrewarmStep()` | - |
| `static void ReplayOilTick()` | - |
| `static void ReloadOilIndex(int idx)` | redraw one pattern's cached picture (carousel previews and the lane use these) |
| `static void ApplyHueTo(void *mat)` | Oil color: the lane shader only takes a hue (_OilHue; it uses full saturation and brightness). |
| `static void LaneLengthFix(void *mat, void *tex)` | - |
| `static void OilMirrorTick()` | - |
| **2) show breakdown after every shot** | |
| `static void OilBreakdownTick()` | - |

#### `src/shared/PinImage.inc` (7)

| Function | What it does |
|---|---|
| **your own pin image (looks only)** | |
| `Str BFPinImagePath(void)` | - |
| `static void *PinImageTexture()` | - |
| `static int PinMatIndex(void *mat)` | - |
| `static void PinImageOn(void *mat, void *tex)` | - |
| `static void PinImageRestore()` | - |
| `static void PinImageTick()` | - |
| `Str BFPinImageStatus(void)` | - |

#### `src/shared/PinPhysics.inc` (31)

| Function | What it does |
|---|---|
| **realistic pin physics (Practice)** | |
| `static float PinFricRecommended()` | - |
| `static float PinFriction()` | - |
| `static bool PPResolve()` | - |
| `static float PPFloat(const MethodInfo *m, void *obj, float def)` | - |
| `static void PPCollect(void *tr, int depth)` | Every collider under the lane pins (the pin GameObject and two levels of children), and its material. |
| `static void PPSet(int i, float sf, float df)` | - |
| `static void PPRestore()` | - |
| `static void PinPhysTick()` | - |
| `static void PinPhysRack(int knocked, bool fullRack, unsigned leave)` | - |
| **soft hits on sleeping pins (Practice, part of Realistic pin physics; 2.0.4)** | |
| `static bool PWResolve()` | The methods this needs, looked up once. |
| `static bool PWVec3Of(const MethodInfo *m, void *obj, PWVec &out)` | A Vector3 getter's answer. |
| `static bool PWFind()` | The lane pins' bodies (the game makes new ones at every rack) and transforms. |
| `static PWPin PWRead(int i)` | Pin i as PinWake.h wants it: where it is, how it leans, asleep or how it moves. ok = false when it's off the deck. |
| `static void PinWakeTick()` | Every frame from the ball getting near the pins until the game counts them (endThrought |
| `static void PinWakeDebug(char *buf, size_t size)` | Copy debug info's line: whether it ran, how many pins were asleep when the ball got there, how many it woke. |
| **the topple test (the emulator trial's: tools/emu/pinwake.txt; nothing asks for it on a pho** | |
| `static bool PTRack(bool all)` | the lane with only the 2 and 4 pins, or the pins it had again |
| `static void PTSetPose(int i, const BFVec3 *pos, const Quat &q)` | Kegel i's transform put somewhere (pos may be null) and turned. |
| `static void PinToppleTick()` | One step of the test a frame: the case's rack, the 2 pin to sleep as the game leaves it, the 4 pin on its way, the result. |
| `static void PinTraceTick()` | What each pin does from the ball reaching the pins to the next rack, one log line a throw (tests only |
| `Str BFPinToppleTest(const Str &ask)` | The emulator trial asks for a topple test (any thread; PinToppleTick runs it). |
| **double physics rate (Practice, experimental)** | |
| `static float RateManagedStep()` | - |
| `static const uint8_t *RateFindGetter(const uint32_t *code, const char **why)` | In the native step getter's code: the first BL (the TimeManager getter), if the step is read right after it (ldr x?, [x0, #0x50] and ldr... |
| `static uint8_t *RateTimeManager()` | - |
| `static double RateStepAt(const uint8_t *tm, int off)` | a rational at tm+off, in seconds |
| `static bool RateApply(bool on)` | - |
| `static void RateSpeedCheck()` | - |
| `static void RateTick()` | - |
| `static void RateDebug(char *buf, size_t size)` | - |
| `static void PinPhysStatus(char *buf, size_t size)` | - |
| `static void PinPhysDebug(char *buf, size_t size)` | - |
| `Str BFPinPhysStatus(void)` | for the menu |

#### `src/shared/PinTap.inc` (9)

| Function | What it does |
|---|---|
| **tap the game's pin layouts to pick pins (Practice)** | |
| `static uint16_t StandingMask()` | - |
| `uint16_t BFStandingMask(void)` | - |
| `static bool ScreenWH(float &w, float &h)` | - |
| `static bool ProjectPoint(void *cam, Vec3 p, float &x, float &y)` | world -> screen pixels (y up); false when behind the camera |
| `static void *WorldCameraFor(int layer)` | the enabled camera that draws this layer to the screen, highest depth |
| `static bool UiRectOnScreen(void *go, float r[4])` | a UI object's rectangle on screen, as 0..1 of the screen with y up: {minU, minV, maxU, maxV} |
| `static bool ColliderRectOnScreen(void *col, float r[4])` | a collider's box on screen (the little screen under the ball return) |
| `static bool Inside(const float r[4], float u, float v)` | with a little extra room for a fingertip |
| `bool BFPinTapAt(float u, float v)` | u, v: the tap as 0..1 of the screen, v up. |

#### `src/shared/PinTurn.inc` (22)

| Function | What it does |
|---|---|
| **pins keep their turn (Practice)** | |
| `static double PinNow()` | - |
| `static Il2CppArray *TurnKegels()` | The kegels array (and its length) from the static InventaryData._instance: no object pointer kept around. |
| `static int TurnPinUp(int i)` | Is kegel i up for this rack? 1 up, 0 down, -1 unknown. |
| `static float TurnPinLean(int i)` | How far kegel i leans right now, in degrees (-1 if it can't be read). |
| `static void TurnCountTick()` | Every frame: the moment the game goes from the throw to the pin deck is right after it counted (endThrought). |
| `static float TurnLeftLean(int i)` | How far kegel i leaned when the game counted, or leans now if there was no count since the last rack (a ball picked up, or Skip the pinse... |
| `static int32_t TurnRandom16()` | xorshift32, seeded from the clock |
| `static int32_t TurnPending(int i)` | - |
| `static int32_t TurnPredict(int i)` | The turn kegel i will get at the next rack if it's up then: the same rule as TurnPick, decided now. |
| `static int RackCount(unsigned was, unsigned up, int *knocked, unsigned *leave)` | A rack for your second ball (some pins that were up aren't any more) IS the game's count of the first: the pins it left up are the ones s... |
| `static int32_t TurnPick(int32_t r)` | Kegel i's turn for this rack. r is the game's own random draw. |
| **the pinsetter's pins show the same turns (Practice)** | |
| `static Quat QMul(Quat a, Quat b)` | - |
| `static Quat QTurnZ(float deg)` | - |
| `static int SetterTwist(void *go, void **seen, Quat *base, float deg, bool restore)` | Sets one model root to its own rotation turned `deg` about its long axis (or back to its own rotation). |
| `static void PinsetterTurnTick()` | - |
| **the sweeper's banner (everywhere, looks only)** | |
| `static int BannerPlace(void *tr, float h)` | h: the layer's own rect height (canvas units) |
| `static void SweeperBannerTick()` | - |
| `static void *RandSlotIn(const uint32_t *code)` | The data pointer a Random.Range(int, int) / RandomRangeInt body loads the engine's function from: adrp xN, page ... ldr x2, [xN, #off] ..... |
| `static int FindTurnSites(const uint32_t *code, void *slot, uintptr_t *out, int max)` | Return addresses of the Random.Range(0, 16) calls in UpdatePinPositions (the first 4 KB of it): a BL whose target loads the engine functi... |
| `static void TurnHookInstall()` | - |
| `static void PinTurnTick()` | - |
| `static void TurnDebug(char *buf, size_t size)` | - |

#### `src/shared/PlayTools.inc` (74)

| Function | What it does |
|---|---|
| **1.7.5: ball stats off, loft, game modes, ramps & obstacles** | |
| `static void Bp175Log(const char *fmt, ...)` | - |
| `static bool BpPractice()` | - |
| `static bool BpBallPos(BFVec3 &p)` | - |
| `static bool BpBallVel(void *rb, BFVec3 &v)` | - |
| **hide the ball stats (looks only, everywhere): the game's own switch for them** | |
| `static void BallStatsTick()` | - |
| **loft (Practice)** | |
| `static void LaneRefTick()` | where this lane is (the head pin, standing on its spot) |
| `static void DampStart(double seconds)` | - |
| `static float LoftVz(float ft, float vh, float h0, bool &capped)` | The upward speed for a loft of ft feet, the ball let go at vh m/s (along the lane) h0 m above where it rolls (its centre's height on the... |
| `static void LoftTick()` | - |
| `bool BFLoftHudVisible(void)` | the loft slider: holding the ball in Practice |
| **game modes (Practice)** | |
| `int BFGameModeNow(void)` | - |
| `void BFGameModeSelect(int m)` | from the UI; the restart happens on the next frames, on Unity's thread |
| `static void *GmField(void *obj, const char *name)` | - |
| `static void *GmSession()` | InfoScreenManager.SessionP1 (the session Practice plays in) |
| `static void *GmGame()` | the game being played |
| `static bool GmGameInfo(void *g, int &cur, int &count, bool &end)` | - |
| `static bool GmRestartGame()` | - |
| **ramps & obstacles (Practice)** | |
| `static uint32_t RoRand()` | xorshift, seeded from the clock |
| `static bool RoResolve()` | - |
| `static void *RoTexture(int i)` | - |
| `static void *RoMaterial(int i)` | a copy of the pins' material with our texture |
| `static void RoClear(const char *why)` | - |
| `static void *RoPiece(int type, BFVec3 pos, BPQuat q, BFVec3 scale, int mat, int layer, int collider, const ...` | one piece: a primitive (3 cube, 2 cylinder) at a world position, turned, scaled, with a material and a layer |
| `static int RoLayer()` | The lane's own layer: lane_2 and pindeck are on Default (0), which every lane camera draws and the ball and the pins collide with (level1... |
| `static void RoRampPose(const BPRamp &r, float x, BFVec3 &pos, BPQuat &q, BFVec3 &scale)` | a ramp's box: front top edge 2 mm under the lane at y0, back top edge h up, deep enough to reach under the lane |
| **the barstool: a Brunswick-style pin stool** | |
| `static BPQuat QMul(BPQuat a, BPQuat b)` | - |
| `static BPQuat QAxis(float ax, float ay, float az, float rad)` | - |
| `static void RoFindPinModel()` | - |
| `static void *RoStoolPin(float x, float y, float z, int layer)` | the post: a clone of the game's pin, 1.15 x |
| `static void RoStool(float x, float y, int layer)` | - |
| **gates: barriers across part of the lane (as in Wii bowling)** | |
| `static void RoGates(const BPGateLayout &G, int layer)` | - |
| `static bool RoBuildShot(const RoShot &sh, bool log)` | - |
| `static bool RoBuild(bool lastFrame)` | a new random layout for a new rack |
| `static float RoRampX(int i)` | a ramp's x now (lane-relative), sliding in the last frame |
| `static void RoMoveTick()` | - |
| `static void RoToGutter(const BFVec3 &p, const char *why, float speed = 0)` | speed: down the gutter (0: the ball's own) |
| `static float SegDist2(float ax, float ay, float bx, float by, float px, float py)` | point to segment, squared |
| `static bool RoOnRamp(const BFVec3 &p)` | over a ramp's footprint (or just before it) |
| `static bool RoStoolBounce(const BFVec3 &p, int i)` | the ball meets a barstool (it has no collider of its own): it bounces off the legs like off a heavy steel stand. |
| `static void RoStoolsTick(const BFVec3 &p, float lx, float ly, float lz)` | the throw among barstools, each frame (p: the ball; lx, ly, lz: the same against the lane's centre, foul line and surface). |
| `static bool RoGateBounce(const BFVec3 &p, float cx, float face, int i)` | the ball meets a gate's panel: it's put against the face, bounces back a little and runs along the face toward the nearer gutter, spin mo... |
| `static void RoThrowTick()` | - |
| **replays: show the layout each shot was bowled on** | |
| `static int RoTypedOff(Il2CppClass *k, const char *name, const char *type)` | - |
| `static bool RoReplayResolve()` | - |
| `static bool RoZero(const BFVec3 &a)` | - |
| `static bool RoVecOf(const MethodInfo *m, void *obj, BFVec3 &out)` | - |
| `static bool RoReplayKey(void *mgr, void *&data, int &frame, int &thr, BFVec3 &foul, BFVec3 &brk)` | the shot's key, from a ReplayManager holding its data |
| `static void RoSnapStart()` | a throw on a layout begins |
| `static void RoSnapSample(const BFVec3 &p)` | a sliding ramp's x against the ball's distance down the lane |
| `static void RoSnapKeyTick()` | after the throw: read the recording's key (kept up to date until |
| `static void *RoReplayPlayer()` | the ReplayManager the replayer is playing |
| `static void RoReplayTick()` | - |
| `static void RoReplayDone()` | out of the replayer: the rack's own layout again |
| `static bool DampBounced(bool air, float vz, float prevVz, float h)` | A ball that was in the air came down and bounced since the last look: going up now and coming down then (a bounce at 60 looks a second ca... |
| `static void DampTick()` | - |
| `static bool RoOnLane()` | - |
| `static bool RoFullRack()` | - |
| `static uint16_t RoPinsUp()` | the pins up for this rack (_kegsUp), bit i for pin i + 1 |
| `static bool RoPinState(int i, BFVec3 &pos, float &lean)` | where kegel i is now, and how far it leans (degrees) |
| `static bool RoKindOn(int kind)` | - |
| `static int RoRackDecide(bool parts, bool full, bool threw, bool info, bool same, bool reset, bool restore, ...` | - |
| `static void RoPinsStart()` | the ball is let go |
| `static void RoPinsTick()` | during the throw, every 5 frames |
| `static void RoFallTick()` | every 5 frames outside the replayer |
| `static void RoRackTick()` | - |
| `static void RampsTick()` | - |
| `static void RampsScoreTick()` | the best game in this mode, frame 1 to the end |
| `int BFRampsLastScore(void)` | - |
| `static void GameModeTick()` | - |
| **left or right hand (1.8.1; was "backup ball", which mirrored the spin at release): the gam** | |
| `int BFLeftHand(void)` | - |
| `void BFRequestLeftHand(int left)` | - |
| `static void HandTick()` | - |
| `static void Bp175Tick()` | after SpeedTick and SpinTick |
| `static void Bp175Debug(char *buf, size_t size)` | - |

#### `src/shared/RackPresets.inc` (30)

| Function | What it does |
|---|---|
| `static Str RkFile()` | - |
| `static void RkLoadLocked()` | racks.json into sRk once (with sRkMx held). |
| `static void RkSaveLocked()` | sRk to racks.json (with sRkMx held). |
| `static void RkNote(const Str &n)` | The bar's note (shared with the menu's threads). |
| `static bool CbPresetOn()` | Is a preset on (not your rack)? |
| `static bool RkWantedCustomLocked(std::vector<int> &ids)` | The active preset's custom balls (with sCbMx held by the caller; true when a preset is on). |
| `static std::vector<BPRackOwned> RkOwned(std::vector<void *> *items = nullptr, std::vector<Str> *names = nul...` | Your owned game balls (not ours) with their isEquip, and their item objects. |
| `static bool RkWrite(const std::vector<BPRackOwned> &flags)` | Writes isEquip on owned balls by id (true when any changed). |
| `static int RkSlots()` | Your unlocked rack slots (InventoryHelper.GetAvailableRackspotSlotCount; 10 if it can't be asked). |
| `static void RkApply()` | The active preset on the rack now: owned balls' flags, its custom balls on (the rest of ours off), a re-rack. |
| `static void RkSnapshot()` | The snapshot the menu reads: your owned balls with names, the live custom balls on the rack, the slots. |
| `static void RackPresetsTick()` | Every frame |
| `static bool RkBarCheck()` | The Quick bar's RACKS moment, worked out (the game's thread: the pattern screen check reads the game) |
| `bool BFRackBarVisible(void)` | The Quick bar's RACKS moment (any thread: the game's tick keeps it up to date, every tenth of a second). |
| `void BFRackDialToggle(void)` | The RACKS toggle: the dial at the rack on or off (saved with the settings). |
| `Str BFRackStateJson()` | The overlay's state: shown or not (the RACKS moment and the toggle on), the position, the names (Your rack first), the note; bar: the RAC... |
| `Str BFRackSelect(int pos)` | Puts a position on the rack (0: your rack; n: preset n); the game applies it at its next frame. |
| `Str BFRackStep(int dir)` | The next (dir 1) or previous (-1) position, round the dial. |
| `static Str RkNameLocked(const BPRackBall &b, const std::vector<std::pair<int, Str>> &custom)` | A ball's name for the menu: a game ball from the snapshot, a custom ball from the library (sRkMx held). |
| `static std::vector<std::pair<int, Str>> RkCustomNames()` | - |
| `Str BFRackListJson()` | The presets for the menu: index, name, balls with their names, which is on. |
| `Str BFRackChoicesJson()` | What the picker offers: your owned game balls (from Practice's snapshot), your custom balls, your slots. |
| `Str BFRackSaveCurrent(const Str &name)` | The rack as it is now (from Practice's snapshot) as a new preset. |
| `Str BFRackSet(int index, const Str &json)` | A preset's name and balls from the picker ({ "name", "balls": [ { "kind", "id" } ] }); index -1: a new one. |
| `Str BFRackRename(int index, const Str &name)` | A preset's new name. |
| `Str BFRackDelete(int index)` | A preset deleted (the one on: back to your rack). |
| `Str BFRackAddCustom(int id)` | The menu's Use with a preset on: the custom ball joins that preset (if there's room). |
| `int BFRackHasCustom(int id)` | Whether a custom ball is on the rack: in the rack preset that's on, or (no preset on) the ball in use. 0 no, 1 yes; -1 no preset is on (t... |
| `Str BFRackRemoveCustom(int id)` | A custom ball off the rack preset that's on (the menu's "Remove from rack"); its name, or "" with none on. |
| `static Str RackPresetsLine()` | Copy debug info's line. |

#### `src/shared/RealisticOil.inc` (42)

| Function | What it does |
|---|---|
| **1.7.7: realistic oil, don't re-oil, oil rings** | |
| `static std::string OwFilePath(const char *name)` | - |
| `static void OwLog(const char *fmt, ...)` | - |
| `static int KeepOilDecide(const KeepIn &k)` | What Don't re-oil does this frame: keep the worn lane (SAVE), fresh oil (REOIL), or put the clean grid back (RELEASE). |
| `static bool OwDispZero(bool oilReal, bool practice)` | The game's own oil push (displacement_percent) is 0 only while realistic oil runs in Practice (its replays included). |
| `static float OwGripWant(bool spinActive, float spinGrip, bool ringActive, float ringGrip)` | InventaryData.rpmFactor's one writer multiplies these: the RPM boost's grip and the oily-ball grip, each while active. |
| `static FieldInfo *OwStaticFloat(Il2CppClass *k, const char *const *names, float lo, float hi, float *out, c...` | A static float field of k by one of `names`, if it holds a value in [lo, hi]. |
| `static void OwResolve()` | - |
| `static void OwDispTick()` | Holds the game's oil push at 0 while realistic oil runs, and puts its value back the moment it doesn't. |
| `static bool OwLiveGrid(OilGrid &g)` | The current pattern's live grid. |
| `static void OwYoursLoad()` | - |
| `static void OwYoursSave()` | - |
| `static OwBall *OwCurrentBall()` | - |
| `static void OwAsks(OwBall *b)` | Menu requests, done here on the game's thread. |
| `static bool OwBallFrame(ow::Frame &f)` | ---- the ball, as the model needs it (relative to the lane: x from its centre, y from the foul line, z above it) |
| `static void OwWearTick()` | - |
| `static void OwGripTick()` | The one writer of InventaryData.rpmFactor: the RPM boost's grip (SpinTick's sSpinGripNow) times the oily-ball grip. |
| `static bool RgResolve()` | - |
| `static void *RgTransform(void *go)` | - |
| `static void *RgBallGo()` | The ball you see: the one in your hand (sphere_render) when it's showing, else the rolling ball. |
| `static void RgDestroy()` | - |
| `static void *RgTexture(const OwBall &b)` | - |
| `static void *RgEnsure(void *ballGo)` | The overlay sphere under ballGo: made once per ball object, centred on it and a hair bigger. |
| `static void OwRingsTick()` | - |
| `static std::string KeepKeyNow()` | - |
| `static bool KeepGrids(void *d, OilGrid &src, OilGrid &live)` | - |
| `static void KeepRedraw()` | - |
| `static void KeepRelease(bool fresh, bool forgetFile)` | The clean grid back into its pattern's _sourceOilMatrix (and the live grid too with fresh). |
| `static void KeepOilReleaseFor(void *desc)` | Custom oil calls this before it changes a pattern's grids, so it never takes the worn grid for the original. |
| `static void KeepWriteFile(const std::string &key, const OilGrid &g)` | kept_oil.bin |
| `static bool KeepReadFile(std::string &key, std::vector<float> &grid, int &w, int &h)` | - |
| `static void KeepSave(void *d, const std::string &key)` | After a shot: the worn grid becomes the pattern's clean grid (the game's new-game reset then puts it back). |
| `static void KeepTryFile(void *d, const std::string &key)` | Practice opened with the same pattern as last time: the worn lane comes back from kept_oil.bin. |
| `static void KeepOilTick()` | - |
| `static void OwTextTick()` | - |
| `static void Bp177Tick()` | after SpinTick and Bp175Tick |
| `static std::string OwBallsList()` | Every ball in the store with its type (Copy debug info's "balls:" lines; paste them into a file for tools/dev/balls/list_balls.py). |
| `void BFOilBallText(char *out, size_t n)` | ---- for the menus (any thread) |
| `void BFOilWearText(char *out, size_t n)` | - |
| `void BFOilBallCoverSet(int cover)` | - |
| `void BFReoilNow(void)` | - |
| `void BFWipeBall(void)` | - |
| `float BFOilBallLevel(void)` | - |

#### `src/shared/ReleaseButtons.inc` (13)

| Function | What it does |
|---|---|
| `static void *RbField(void *obj, const char *name)` | A field of an object by name (null when it isn't there). |
| `static void *RbWindowBall()` | The window's own 3D ball (CbGripTick gives it our drill). |
| `static void RbRemove()` | The copies taken away (the window hid, or shows another ball). |
| `static bool RbMake(void *wnd)` | Two copies of the window's Apply button above it, side by side, "Drill" and "RG / diff". |
| `static void RbShownNone()` | What the platforms' overlay shows: none (the window hidden or not ours). |
| `static bool RbRectOf(void *obj, float r[4])` | A component's or GameObject's rectangle on screen (0..1, v up). |
| `static bool RbSaneBox(const float r[4])` | Where the button belongs: the middle of the gap between the Axis rotation slider and the Power dots (0..1, v up). |
| `static bool RbGapCentre(void *wnd, float at[2])` | - |
| `static void RbFit(void *wnd, bool applyUp, const float at[2], bool atHas)` | The copy into the middle of the gap (its anchored y moved by what's measured; a few tries a showing, as the window settles), and hidden w... |
| `static void ReleaseButtonsTick()` | Four times a second: the window found (after taps in Practice until it is |
| `Str BFReleaseStateJson()` | The release window for the platforms' overlay (any thread): {show, id, name, at [u, v] (v up) when known}. show: the window shows one of... |
| `Str BFReleaseTapAt(float u, float v)` | A tap (0..1 of the screen, v up) on the copy |
| `static Str ReleaseButtonsLine()` | Copy debug info's line. |

#### `src/shared/SkinInHand.inc` (7)

| Function | What it does |
|---|---|
| **last resort, ball in your hand only** | |
| `static void *LoadPearlFrom(void *bundle)` | - |
| `static void *LoadPearlTexture()` | - |
| `static void *PearlTexture()` | - |
| `static void *BPTexture()` | - |
| `static void *MaterialOf(void *go)` | - |
| `static void ApplySkinIfNeeded(void *comp, void *tex, int switchId)` | Hands a texture to the ball's own LoadDLCContentTexture.textureLoaded(), the code the game runs when a skin finishes loading. switchId (0... |
| `static void InHandFallbackTick()` | every frame, so a wrong skin never flashes |

#### `src/shared/Skins.inc` (20)

| Function | What it does |
|---|---|
| **Match Up skins (v1.1.1)** | |
| `static Skin SkinForName(const Str &name)` | - |
| `static void *FindShopItem(int shopId)` | - |
| `static void *ShopItemOf(void *item)` | inventory item -> store entry (item_id, then base_ide) |
| `static Str ItemName(void *item)` | - |
| `static int SkinDlcOf(void *shopItem)` | the skin file the game would load, -1 = none |
| `static int TexcOff(void *shopBall)` | mdl_Shop_Item_Ball.texc: which half of the file |
| `static int TexcOf(void *shopBall)` | - |
| `static void *ShopItemsList()` | ItemHolder._instance._shop._shopItems |
| `static void *VisualData()` | - |
| `static Str DlcPath(int id)` | the skin file's path inside the game's asset bundles |
| `static const std::set<Str> &AppAssetNames()` | file names of every asset shipped in the app's bundles |
| `static int Shipped(int id)` | 1 = its skin file ships with the app, 0 = it doesn't, -1 = can't tell |
| `static int HalfOf(const Str &path, const Str &key)` | Two-ball files are named after both balls, first ball = left half = texc 0 (checked on device |
| `static bool PathHas(const Str &path, const Str &key)` | - |
| `static bool SetLink(void *item, int want, int texc, Link &L)` | Make getDLC(TEXTURE) on this store entry return `want`, showing half `texc`. |
| `static void UndoLink(void *item, Link &L)` | - |
| `static void SkinDataTick()` | - |
| `static void CurrentBallTick()` | - |
| `static void ReloadInHand(void *shopItem)` | same call the game makes when you pick up a ball |
| `static void SkinRefreshTick()` | - |

#### `src/shared/SpeedSpinSpare.inc` (10)

| Function | What it does |
|---|---|
| `static void BallCCDTick()` | continuous collision for the ball, while realistic pin physics or a speed boost is on |
| **Ball speed (Practice only)** | |
| `static void SpeedTick()` | - |
| **Spin (RPM) boost (Practice only)** | |
| `static void *SpinInventary()` | - |
| `static void SpinGripRestore()` | - |
| `static void SpinTick()` | - |
| **Spare shooting mode (Practice only)** | |
| `static bool ApplyPinMask(uint16_t mask)` | - |
| `static void SpareTick()` | - |
| `void BFApplySpareSelection(uint16_t mask)` | - |
| `void BFSpareDismissed(void)` | Closed the picker with the X: no changes. |
| `void BFApplySpareSelectionNow(uint16_t mask)` | Tapped a pin layout: re-rack exactly these pins right now (even all ten), and keep them if the game re-racks before you throw (switching... |

#### `src/shared/Startup.inc` (16)

| Function | What it does |
|---|---|
| **Skip tutorial** | |
| `void BFRequestSkipTutorial(void)` | - |
| `static void ClearTutorialStage(void *tm)` | SkipTutorial() leaves its active stage behind. |
| `static void TutorialTick()` | - |
| **Don't get stuck connecting** | |
| `static bool GOActive(void *go)` | - |
| `static bool SectionActive(void *lw, int off)` | - |
| `static void StuckTick()` | - |
| **Spinner watchdog** | |
| `static void SpinnerTick()` | - |
| **Diagnostics: write the loading/connection state to the log whenever it changes** | |
| `static void KeepWindowType(void *w)` | The scan's window types worth keeping (by class name: the windows are all FloatinMenuWnd). |
| `static bool WindowLookDue(int &last)` | Worth searching the scene for a game window now (2.0.3: each search costs ~1 ms on a phone, ~4 ms on the emulator, and they ran on half-s... |
| `static bool MainLobbyUp()` | The game's home screen (its main lobby window) is up: the window kept from the windows scan, asked directly; a search for it only when it... |
| `static int SInt(Il2CppClass *k, FieldInfo *&f, const char *name)` | - |
| `static int SBool(Il2CppClass *k, FieldInfo *&f, const char *name)` | - |
| `static Str SStr(Il2CppClass *k, FieldInfo *&f, const char *name)` | - |
| `static Str QueueStrings(void *q)` | System.Collections.Generic.Queue<string>, read by field names |
| `static void GameLoggerTick()` | more game output for the first 2 minutes |
| `static void DiagTick()` | - |

#### `src/shared/Trajectory.inc` (14)

| Function | What it does |
|---|---|
| **1.7.9: custom trajectory line, replay below the notch** | |
| `static bool TjResolve()` | The Unity pieces the game still has (it has no line getters at all; Renderer.set_sharedMaterial is gone too). |
| `static int TjLook()` | What the textures show: the settings that change the picture, in one number. |
| `static void *TjTexture(const unsigned char *px, int w, int h)` | A texture from RGBA pixels (as a PNG through the game's own LoadImage), clamped at its ends. |
| `static bool TjMakeLook()` | Our two materials (made once: queue 3100; the throw line's picture spans the lane) wearing the current look. |
| `static void TjWidth(void *lr, float w)` | A line's width: start and end (the game's own way; it has no multiplier setter). |
| `static float TjGameWidth(void *holder, void *mat)` | The game's width for one of its materials, from TrajectoryHolder._data; -1 if it isn't there. |
| `static void TjApply(int i, void *lr)` | One line while it's on |
| `static void TjRestore(int i, void *lr, void *holder)` | Switching off: the game's material and its width back on a line wearing ours (a hidden line stays hidden). |
| `static void TrajTick()` | Custom trajectory line: our look on the game's two aim lines while it's on, the game's back when it's switched off. |
| `static bool NtResolve()` | GameObject.Find and the RectTransform accessors. |
| `static bool NtFloats(const MethodInfo *m, void *o, float *out, int n)` | n floats from a getter that returns a struct (Vector2: 2, Rect: 4). |
| `static void NotchTick()` | Replay scoreboard placement fix: brings the replayer's top bar down below a notch / Dynamic Island, and back when it's off. |
| `static void Bp179Tick()` | after Bp177Tick |
| `void BFTrajText(char *out, size_t n)` | Copy debug info's 1.7.9 line (the game's thread). |

#### `src/shared/YourShot.inc` (14)

| Function | What it does |
|---|---|
| **1.8.1: keep board, camera stays put** | |
| `static void SkEvent(const char *fmt, ...)` | - |
| `static void SkResolve()` | - |
| `static void SkGateOut(void *obj, int off)` | Move one camera's follow gate out of reach, remembering its own value. |
| `static void SkUnfreeze()` | The cameras back to following (their own values, unless the game has set new ones meanwhile). |
| `static int SkBallId()` | The ball in your hand (its item id, the game's cached InventoryHelper._currentBall; -1 not known). |
| `static bool SkSnapBack(void *rpt)` | The game's camera trip back after a shot ("toScreenBackwards" on RunPsycsTest._animation) at its end, the way RunPsycsTest.ChangeBall put... |
| `static bool SkHoldEnd(void *rpt)` | Start the game's camera trip back already at its end (on, weight 1, time 1), so its own Play finishes it there. |
| `static bool SkCamPos(BFVec3 &p)` | Where the main camera is (for debug info: did it stay put?). |
| `void BFShotKeepTap(void)` | A tap on the screen (the tap listeners, before BFPinTapAt; any thread): the frame after, ShotKeepTick passes it to the game's tap to skip... |
| `static void SkSaveForGame(BFVec3 pos, float x, int ball)` | Each frame on the lane: what the game shows into BPShotStep, and what it says done. |
| `static void ShotKeepTick()` | - |
| `static void ReplaySoundTick()` | - |
| `static void Bp181Tick()` | after Bp179Tick |
| `void BFShotKeepText(char *out, size_t n)` | Copy debug info's 1.8.1 lines (the game's thread). |

### iOS (`src/`)

#### `src/BFShared.h` (3)

| Function | What it does |
|---|---|
| `inline NSString *NS(const Str &s)` | Objective-C <-> the C++ types the shared game code uses (Bridge.mm) (a text with a byte that isn't UTF-8 is nil to iOS: then without that... |
| `inline Str StrOf(NSString *s)` | - |
| `inline void BFLogEvent(const Str &source, const Str &msg)` | - |

#### `src/BPConfigStore.h` (3)

| Function | What it does |
|---|---|
| `inline int BPCfgPick(int file, int backup, int old, bool *loaded)` | Which candidate to load (BPCFG_*), and whether that counts as loaded (saving allowed). |
| `inline bool BPCfgMaySave(BPCfgState &s)` | Called at the top of every save: false (and counted) until a load has finished. |
| `inline std::string BPCfgLine(const BPCfgState &s, bool active, bool dataLocked)` | The "settings:" line for Copy debug info. |

#### `src/Backup.mm` (1)

| Function | What it does |
|---|---|
| `NSString *BFWriteBackup(void)` | - |

#### `src/BallClear.h` (8)

| Function | What it does |
|---|---|
| `inline BPClearLook BPClearLookFor(const BPBallSpec &s)` | The look for a spec (its pin from the spec; the rest the Crystal Bomb's). |
| `inline void BPClearGem(BPPlugMesh &gem, BPPlugMesh &pin, float R)` | The core's mesh and its pin's (radius R: the ball mesh's, 0.108), round +z, a vertex per triangle corner (cut facets), every triangle fac... |
| `inline const BPClearPlanes &BPClearPlanesOnce()` | The gem's and the rod's faces as planes (ball radius 1), made once (the menu's picture and the drill screen may ask from different thread... |
| `inline int BPClearSeen(const float o[3], const float dir[3], const float axis[3], float rgb[3], float n[3],...` | A ray (from o, along dir; the OBJ frame, the ball radius 1) through a clear ball whose core turns round axis (the pin): what it meets fir... |
| `inline float BPClearKey(float R, float G, float B, float coverGB, float coverRB)` | How much a colour is the maker's logo (0..1), against the cover's (its green and red over its blue): warmer than the cover and coloured,... |
| `inline void BPClearShell(BPImage &sheet, const BPClearLook &look)` | A clear ball's shell from its base sheet (the photo's front at (0, 0, -1)): the maker's logo kept and opaque, the rest glass. |
| `inline BPImage BPClearSheetFromPhoto(const BPImage &photo, const BPClearLook &look, int size = 512)` | A clear ball's shell straight from its photo (the ball seen from its front: the base frame's (0, 0, -1), the photo's left the base's +x,... |
| `inline void BPClearDrillRender(const uint8_t *sheet, int size, const BPBallDrill *turn, const BPBallDrill &...` | The drill screen's and the menu's picture of a clear ball (BPDrillRender's, for a see-through shell): through the shell (the sheet: its a... |

#### `src/BallCores.h` (1)

| Function | What it does |
|---|---|
| `inline const BPBallCore *BPBallCoreFor(const char *name)` | The real core of a store ball by its in-game name (exact), or null. |

#### `src/BallCovers.h` (4)

| Function | What it does |
|---|---|
| `inline std::string BPBallKey(const char *name)` | " pitch black " for "PITCH-BLACK": lower case, anything but letters, digits and '/' is a space, padded. |
| `inline int BPBallCover(const char *name, int *how)` | The cover for a ball name (BP_REACTIVE / BP_URETHANE / BP_PLASTIC); *how says why (BP_HOW_*). |
| `inline const char *BPCoverName(int cover)` | - |
| `inline const char *BPCoverHow(int how)` | - |

#### `src/BallDrill.h` (30)

| Function | What it does |
|---|---|
| `inline void BPV3Norm(float v[3])` | - |
| `inline void BPV3Cross(const float a[3], const float b[3], float o[3])` | - |
| `inline float BPV3Dot(const float a[3], const float b[3])` | - |
| `inline void BPGripFinger(int i, float o[3])` | The grip as the game draws it (the meshes' parts, measured): the two finger holes, their middle, the thumb hole, and the pin for a layout. |
| `inline void BPGripFingersMid(float o[3])` | - |
| `inline void BPGripThumb(float o[3])` | - |
| `inline void BPBallUVOn(const float d[3], int side, float &u, float &v)` | Where a direction (OBJ frame, unit) is on one chosen disc of the sheet (side 0: x < 0's, 1: x > 0's; a direction just past the equator la... |
| `inline void BPThumbPlug(BPPlugMesh &m)` | The plug: rings out to 15 degrees round the thumb (its mask is within 11) at radius 0.1082 (the ball's surface is 0.108, the thumb insert... |
| `inline void BPGripPin(int layout, float o[3])` | pin down: the game's own pin, (0, 0, 1), about 11 degrees from the fingers' middle on the thumb's side; pin up: as far the other way, 24... |
| `inline void BPDrillDefault(BPBallDrill &d)` | Every custom ball's starting place: its photo's front (the logo) just above the finger holes, away from the thumb (50 degrees from the pi... |
| `inline void BPDrillDefaultPin(BPBallDrill &d, const float basePin[3])` | 2.0.3: a ball whose own pin is known on its photo (BPBallSpec.pin, the base frame) starts with that pin on the game's pin (pin down), the... |
| `inline void BPDrillDefaultFor(BPBallDrill &d, const BPBallSpec &s)` | Where a ball starts: at its own pin when its spec knows it, else where every ball does. |
| `inline void BPDrillPinPreset(BPBallDrill &d, int layout)` | The pin put at a layout's spot (pin down: the game's own; pin up: past the fingers). |
| `inline float BPDrillPinPast(const float pin[3])` | How far the pin is past the finger holes' middle, away from the thumb (degrees; the game's spot about -11, pin up's +13): its distance fr... |
| `inline int BPDrillLayout(const BPBallDrill &d)` | A drill's layout, for its name: pin up once the pin is past the fingers' middle, pin down otherwise. |
| `inline void BPDrillToBase(const BPBallDrill &d, const float dir[3], float o[3])` | A ball direction (OBJ frame) to the direction on the base sheet (the photo's own turn) that shows there. |
| `inline void BPDrillTurn(BPBallDrill &d, const float axis[3], float angle)` | Turns the design (its front and up) about an axis (unit) by an angle (radians), keeping them at right angles. |
| `inline void BPDrillView(int side, float fwd[3], float up[3])` | The drill screen's two views: 0 looks straight at the grip (between the fingers and the thumb), the fingers at the top as a layout is dra... |
| `inline void BPDrillDrag(BPBallDrill &d, int side, float dx, float dy, float R)` | A drag on a view (dx right, dy down, in pixels; R the ball's radius there): the design under the grip goes with the finger. |
| `inline void BPDrillTwist(BPBallDrill &d, float degrees)` | A twist (degrees): the design turned round the pin. |
| `inline void BPDrillDragPin(BPBallDrill &d, int side, float dx, float dy, float R)` | A drag on a view moving the pin instead of the design: it goes with the finger, the design stays. |
| `inline void BPBallSheetSampleDir(const BPImage &sheet, const float d[3], float o[4])` | The sheet's colour (RGBA, blended) in a ball direction: its right half, as the game shows a ball. |
| `inline BPImage BPDrillSheet(const BPImage &base, const BPBallDrill &d)` | The base sheet turned by a drill: each texel the base's colour where the drill puts it, alpha (the shine) kept. |
| `inline float BPDrillGripAt(const float d[3], const BPBallDrill &grip, float rgb[3])` | What the grip draws over a ball direction: the holes dark with a lighter rim (no thumb hole if the drill has none), the pin red where the... |
| `inline void BPDrillRender(const uint8_t *sheet, int size, const BPBallDrill *turn, const BPBallDrill &grip,...` | The drill screen's picture: the sheet (RGBA, size x size) on a lit ball seen from fwd (up: the picture's up), turned by the drill when on... |
| `inline BPBallSpec BPBallLayoutSpec(const BPBallSpec &s, const float pin[3])` | The spec the game's numbers come from with the pin there: pin up raises the core's differential by Storm's model (0.057 / 0.051, docs/BAL... |
| `inline BPBallSpec BPBallDrillSpec(const BPBallSpec &spec, const BPBallDrill &d)` | Kept with each ball in balls.json: {"front": [x, y, z], "up": [...], "pin": [...], "layout" |
| `inline Str BPSurfaceName(int surface, const Str &boxFinish)` | The drill screen's name for a surface ("Box (3000-grit Abralon)", "1000 grit", "Polished"). |
| `inline Json BPDrillJson(const BPBallDrill &d)` | - |
| `inline BPBallDrill BPDrillFrom(const Json &j)` | - |

#### `src/BallImport.h` (32)

| Function | What it does |
|---|---|
| `inline Str BPHtmlUnescape(const Str &s)` | "&ndash;" etc. in page text: the few entities product pages use; numeric ones become UTF-8. |
| `inline std::vector<Str> BPHtmlLines(const Str &h)` | A page's visible text, one line per paragraph / row / break (table cells joined by a space), scripts dropped. |
| `inline Str BPMetaProp(const Str &h, const char *key)` | content="..." of the first <meta itemprop="key" ...>. |
| `inline Str BPTitleCase(const Str &s)` | "PITCH BLACK" -> "Pitch Black" (words in capitals only; "!Q" and "A.I." stay). |
| `inline float BPNumAfter(const Str &l, const char *key)` | The number after "(" in "RG (2.524)". |
| `inline bool BPHasWordAsym(const Str &low)` | "asymmetric", "asymmetrical", "asym" as a word |
| `inline void BPReadWeightLine(const Str &l, BPBallSpec &s, bool &have15)` | "15 lb - RG (2.524) DIFF (0.053) ASY (0.020)" |
| `inline bool BPParseShopify(const Str &body, BPBallSpec &s)` | - |
| `inline bool BPParseCommercebuild(const Str &h, BPBallSpec &s)` | - |
| `inline Str BPBallFetchUrl(const Str &link)` | The address to fetch for a product link: a Shopify product (/products/<name>) is read as .json. |
| `inline bool BPParseMotiv(const Str &h, BPBallSpec &s)` | Motiv's own site (motivbowling.com: product pages of its own, December 2026): the name in the page's <h1>, the item number, a spec table... |
| `inline bool BPParseBallPage(const Str &body, const Str &url, BPBallSpec &s)` | Reads a fetched page (HTML or a Shopify .json) into s. |
| `inline int BPGritColumn(float grit, bool polished)` | The friction table's column for a finish: polished -> 4000; otherwise the nearest of 500..4000 grit (log scale). |
| `inline float BPHalfStep(float v)` | - |
| `inline void BPFinishTerms(const Str &finish, float &grit, bool &polished, bool &sheen)` | The finish as grit (the last step of "500, 1500 Siaair"; "4K" is 4000) and whether it's polished or a sheen. |
| `inline int BPBallCoverOf(const BPBallSpec &s)` | Reactive, urethane or plastic: what the page's cover says (urethane, polyester or plastic, or reactive / resin / hybrid), else the ball's... |
| `inline BPBallGame BPBallMap(const BPBallSpec &s)` | - |
| `inline bool BPBallSetRg(BPBallSpec &s, float rg, float diff)` | RG and differential you type in (from the box or a review) for a ball: false for numbers no ball has (RG 2.3..2.9, differential 0..0.08). |
| `inline bool BPBallAskRg(const BPBallSpec &s)` | Whether to ask for the ball's 15 lb RG / differential: the page had none, or gave a light ball's (12 lb: a higher RG, which reads as more... |
| `inline Str BPStormWeightsUrl(const BPBallSpec &s)` | Storm-family pages (Storm, Roto Grip, 900 Global) show one weight's RG / differential; the store's product search (what the page's weight... |
| `inline Str BPStormWeightsBody(const BPBallSpec &s)` | The product search's JSON body for the page's item (as the carousel sends it, first page). |
| `inline bool BPStormWeightsApply(BPBallSpec &s, const Str &reply)` | The product search's reply: the 15 lb ball's RG / differential (else the nearest weight, heavier first) and its PSA (Storm's intermediate... |
| `inline float BPBallShine(const BPBallSpec &s)` | How shiny the ball is, 0..1, from its finish: the game's 3D ball draws with Legacy Reflective/Diffuse (material cmyk_2_cubemaped, _Reflec... |
| `inline float BPBallSmooth(const BPBallSpec &s)` | How smooth the ball's surface is, 0..1: 0 a 500-grit sanding (or rougher), 1 polished, by grit on a log scale (1000: 0.3, 2000: 0.6, 4000... |
| `inline Str BPBallMatchKey(const Str &name)` | A ball's name reduced for matching: lower case, letters and digits only, "!Q" as "iq", a Roman numeral word as a number (Phaze II = Phaze... |
| `inline Str BPBallInGame(const BPBallSpec &s, const std::vector<Str> &store)` | The store's name of the ball the page is about when the game has it (else ""). |
| `inline int BPNextBallId(const std::vector<int> &used, int next)` | A new library ball's id (1..999): never one handed out before while ids are left (the game and BowlingPlus remember a ball by its id: its... |
| `inline Str BPCatalogUrl(const BPCatalogBall &b)` | A listed ball's page link. |
| `inline std::vector<BPCatalogBrand> BPCatalogBrands()` | The brands in the list (Storm first, as the list has them), with how many balls and how many with a 360 view. |
| `inline std::vector<BPFoundBall> BPCatalogFind(const Str &brand, const Str &query, size_t max = 2000)` | The balls of a brand ("" = every brand) whose name matches the search ("" = all), best first: the name itself, then names starting with i... |
| `inline Json BPBallSpecJson(const BPBallSpec &s)` | - |
| `inline BPBallSpec BPBallSpecFrom(const Json &j)` | - |

#### `src/BallReadyMade.h` (6)

| Function | What it does |
|---|---|
| `inline Str BPReadyMadeKey(const Str &url)` | A link as compared: no scheme, no "www.", no trailing slash, lower case. |
| `inline const BPReadyMade *BPReadyMadeFor(const Str &url)` | The ready-made ball with this link, or null. |
| `inline bool BPReadyMadePattern(const Str &url)` | Whether a ball's cover pattern is kept though it reads as one colour (a ready-made ball checked so). |
| `inline bool BPReadyMadeSpec(const BPReadyMade &r, BPBallSpec &s)` | A ready-made ball's own numbers (false for a link the import reads). |
| `inline std::vector<BPBallView> BPReadyMadeViews(const BPReadyMade &r, std::vector<Str> &urls)` | A ready-made ball's photos of its sides (without their pictures, which the phone fetches: urls, in order). |
| `inline int BPReadyMadeViewsInto(const Str &url, Json &j, std::vector<BPBallView> &out)` | A ready-made ball's photos for a link (any ready-made, its page read or not): its views set in out, their links into j as the phone fetch... |

#### `src/BallStoreNames.h` (1)

| Function | What it does |
|---|---|
| `inline std::vector<Str> BPStoreBallNames()` | The names in the game's store (id order). |

#### `src/BallTexture.h` (29)

| Function | What it does |
|---|---|
| `inline bool BPFindBallDisc(const BPImage &im, float &cx, float &cy, float &r)` | Where the ball is in the photo: from its cut-out (alpha), else from the colour that differs from the corners. |
| `inline void BPSample(const BPImage &im, float x, float y, float out[4])` | Bilinear RGBA sample (x, y in pixels, clamped). |
| `inline void BPBoxBlur(std::vector<float> &v, std::vector<float> &wt, int W, int H, int rad)` | A box blur of a float plane, of radius rad (three passes approximate a Gaussian); weights let masked pixels out. |
| `inline bool BPBallDiscEven(const BPImage &photo, int n, BPImage &w, std::vector<uint8_t> &inside, bool even...` | The photo's ball as an n x n picture (inside = on the ball), its studio light evened out (even = false: as it is). |
| `inline bool BPBallLookFrom(const BPImage &photo, BPBallLook &L, int n = 384)` | The photo's ball, light evened and the logo found (work size n). |
| `inline void BPBallPatternAround(const BPBallLook &L, float f, float u, float rt, float s[3])` | The ball's colour in a direction (unit; f = towards the photo's front, u = its up, rt = its right): the photo on the front half, the same... |
| `inline void BPBallLookAt(const BPBallLook &L, float f, float u, float rt, uint8_t out[4])` | - |
| `inline bool BPBallDirAt(float uMesh, float v, float d[3])` | The direction (in the measuring tool's OBJ frame) a texel of one ball half shows, or false off both discs. uMesh, v: the mesh's UV (u in... |
| `inline BPImage BPBallSheet(const BPBallLook &L, const float front[3], const float up[3], bool mirror, int s...` | The game's 512 sheet for the look, both halves the same ball. front / up: where the photo's front and up go on the ball (OBJ frame, unit,... |
| `inline BPImage BPBallIconAt(const BPImage &photo, float cx, float cy, float r, int size = 256)` | The arsenal's picture from a photo whose ball is at (cx, cy), radius r (pixels): square, size x size, off the ball see-through (a seller'... |
| `inline BPImage BPBallIcon(const BPImage &photo, int size = 256)` | The arsenal's picture: the photo's ball, square, size x size, with its cut-out kept. |
| `template <typename F> inline BPImage BPBallSheetBy(F fn, const uint8_t fill[3], int size = 512)` | The game's 512 sheet painted by fn(direction d (OBJ frame, unit), out RGBA): both halves the same ball. |
| `inline bool BPTurntableAdd(BPBallTurntable &T, const BPImage &frame, int index, int count, int n = 320)` | Frame `index` of `count` (frame 0 faces you). |
| `inline bool BPTurntablePlace(const BPTurntableCam &cam, float u, float v, float &lonw, float &lat, float &c...` | Where a place in a frame (u, v: -1..1 across the ball's outline, v up) is on the ball, before the ball's turn: lonw (radians: what faces... |
| `inline bool BPTurntableSpot(const BPTurntableCam &cam, float X, float Y, float Z, float &u, float &v, float...` | Where a point (the camera's height undone: up = Y, unit) shows in a frame (u, v as in BPTurntablePlace), and how squarely the camera sees... |
| `inline float BPTurntableFit(BPBallTurntable &T)` | The camera of this turntable (Storm's rigs differ a little from ball to ball): the distance, height and outline size that make the frames... |
| `inline BPImage BPBallSheetFromTurntable(const BPBallTurntable &T, const float front[3], const float up[3], ...` | The sheet from the frames. |
| `inline BPImage BPBallSheetFromWrap(const BPImage &img, const float front[3], const float up[3])` | A flat design wrapped round the ball (your own picture that isn't a ball photo): longitude across, latitude down. |
| `inline void BPBlurMasked(std::vector<float> &v, int ch, const std::vector<float> &wt, int W, int H, int rad)` | A float plane (or several, interleaved) blurred where wt says (BPBoxBlur), divided back: the weighted mean round each place. |
| `inline void BPBallLookFaint(const BPImage &photo, BPBallLook &L)` | A nearly one-colour ball whose faint pattern is kept (a ready-made ball checked so |
| `inline bool BPBallLookSetBack(BPBallLook &L, const BPBallLook &B)` | A photo of the ball's back too (B from BPBallLookFrom, and BPBallLookFaint if L had it): each half of the ball then shows its own photo a... |
| `inline bool BPBallLookFrontBack(const std::vector<BPBallView> &views, BPBallLook &L)` | A ball kept for its faint pattern, from a ready-made ball's photos of its front and back (the views turned 0 and 180 |
| `inline bool BPBallViewPrep(const BPBallView &v, int n, std::vector<float> &lo, std::vector<float> &hi, std:...` | A photo's ball as an n x n picture of the cover's own colours (0..1), split into its broad colour (lo) and its fine pattern (hi), and how... |
| `inline BPImage BPBallSheetFromViews(const std::vector<BPBallView> &views, const float front[3], const float...` | The game's 512 sheet from photos of the ball's sides (BPBallView). |
| `inline void BPBallUVAt(const float d[3], float &u, float &v)` | Where a direction (OBJ frame, unit) is on one ball half of the sheet (u in 0.5..1, v up) |
| `inline void BPSheetSetShine(BPImage &sheet, float shine)` | How shiny the ball is (0..1, BPBallShine) into the sheet's alpha: the game's ball shader multiplies its reflection by it (Legacy Reflecti... |
| `inline void BPSampleRaw(const uint8_t *img, int size, float x, float y, float out[4])` | Bilinear RGBA sample of a square RGBA picture (size x size; x, y in pixels, clamped). |
| `inline void BPBallRenderView(const uint8_t *sheet, int size, const float fwd[3], const float up[3], float R...` | The sheet (RGBA, size x size) on a sphere of radius R pixels in the middle of out (RGBA, w x h, see-through around it), seen with the bal... |
| `inline void BPBallPreviewRender(const uint8_t *sheet, int size, float angle, uint8_t *out, int w, int h)` | One frame of the menu's spinning ball: the sheet (RGBA, size x size) on a lit sphere turned by angle (radians) round its up axis, the pho... |

#### `src/Bridge.mm` (2)

| Function | What it does |
|---|---|
| `id NSOfJson(const Json &j)` | Json -> Foundation: objects -> NSDictionary, arrays -> NSArray, float grids -> NSData of floats, null -> nil. |
| `Json JsonOfNS(id obj)` | Foundation -> Json (NSNumber booleans stay booleans; NSData is read as floats; anything else is null) |

#### `src/Dns.mm` (7)

| Function | What it does |
|---|---|
| **Photon (the game's network library) resolves the server name and, in** | |
| `static bool IsGameHost(const char *node)` | - |
| `static void LogOnce(const char *node, NSString *what)` | - |
| `static int BF_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints, struct addri...` | - |
| `static int Rebind(const struct mach_header_64 *mh, intptr_t slide, const char *symbol, void *replacement)` | Point every import slot for `symbol` in one loaded image at `replacement`. |
| `static void BFDnsImageAdded(const struct mach_header *mh, intptr_t slide)` | Unity's app loads UnityFramework on demand (NSBundle load from main), after BowlingPlus starts, so the filter is attached when that image... |
| `void BFDnsHookStart(void)` | - |
| `int BFDnsHookSlots(void)` | - |

#### `src/Engine.mm` (13)

| Function | What it does |
|---|---|
| `void BFMarkHealthy(void)` | - |
| `void BFExitSafeMode(void)` | - |
| `void BFLog(NSString *fmt, ...)` | - |
| `NSString *BFFilesDir(void)` | Library/Application Support/BowlingPlus |
| `Str BFDataDir(void)` | - |
| `bool BFWriteJsonFile(NSString *name, id obj)` | Writes a plist-type object (dictionary / array) as JSON, atomically, readable after the first unlock. |
| `id BFReadJsonFile(NSString *name)` | - |
| `static int CfgCandidate(NSString *path, NSDictionary **out, NSData **raw)` | One place the settings might be |
| `void BFLoadConfig(void)` | Loads the settings (BPConfigStore.h has the rules): config.json, else config.bak.json (the last file that loaded fine), else the NSUserDe... |
| `void BFSaveConfig(void)` | - |
| `- (void)tick:(CADisplayLink *)link` | - |
| `static void BFEngineStart(void)` | - |
| `void BFStart(void)` | - |

#### `src/Game.mm` (13)

| Function | What it does |
|---|---|
| **iOS only: what the shared code asks each platform for (declared at the top of src/shared/C** | |
| `static Str PictureDir()` | Documents/BowlingPlus (the Files app can see it) |
| `static Str StreamingAssetsDir()` | Unity's streamingAssetsPath on iOS: <app>/Data/Raw |
| `static bool NtTopInset(float *top, float *height)` | The top safe area and the screen's height, in points (read every 2 s; on an iPhone 8 the top is 20 or 0, on a notch / Dynamic Island iPho... |
| `static bool PlistAllows120()` | Above 60 Hz needs CADisableMinimumFrameDurationOnPhone in the app's Info.plist (the patched IPA has it) |
| `static const char *FpsBlocked()` | - |
| `static void AppState(bool *foreground, bool *dataLocked)` | In front, and whether the phone is locked with its files protected (Copy debug info's settings line; main thread) |
| `static void RunGuarded(void (*body)())` | One frame's work; an Objective-C exception (UIKit, Foundation) is logged instead of taking the game down |
| `Str BFAppAssetList(void)` | Every asset bundle's .manifest in the app ("- Assets/..." lines), read once |
| `Str BFDeviceLine(void)` | "iOS 17.2 \| iPhone14,2" (Copy debug info's first line) |
| `int BFScreenMaxHz(void)` | The screen's top refresh rate (120 on ProMotion) |
| `bool BFOverlayVisible(void)` | Android caps the game to 30 FPS while one of its panels is open; on iOS the game keeps its rate |
| **iOS only: for the pin library and the oil colors** | |
| `NSData *BFGamePinPNG(void)` | the game's current pin picture (for the pin library), main thread |
| `NSArray<UIColor *> *BFOilColors(int n, float *maxHeight)` | - |

#### `src/Il2Cpp.mm` (28)

| Function | What it does |
|---|---|
| `static bool LoadApi()` | - |
| `void *IL::Api(const char *name)` | - |
| `bool IL::Ready()` | - |
| `Il2CppClass *IL::FindClass(const char *ns, const char *name)` | - |
| `static bool ParamIs(const MethodInfo *m, uint32_t idx, const char *want)` | - |
| `const MethodInfo *IL::FindMethod(Il2CppClass *k, const char *name, int argc, const char *p0, const char *p1)` | - |
| `int IL::FieldOffset(Il2CppClass *k, const char *name)` | - |
| `bool IL::FieldTypeName(Il2CppClass *k, const char *name, char *out, size_t size)` | The C# type of an instance or static field, e.g. "System.Int32" (empty if unknown). |
| `FieldInfo *IL::StaticField(Il2CppClass *k, const char *name)` | - |
| `void IL::StaticRead(FieldInfo *f, void *out)` | - |
| `const char *IL::ClassName(Il2CppClass *k)` | - |
| `void IL::StaticWrite(FieldInfo *f, void *value)` | value types only (no GC write barrier needed) |
| `Il2CppObject *IL::TypeOf(Il2CppClass *k)` | - |
| `Il2CppClass *IL::ClassOf(void *obj)` | - |
| `Il2CppObject *IL::Invoke(const MethodInfo *m, void *obj, void **args, bool *ok)` | - |
| `bool IL::InvokeBool(const MethodInfo *m, void *obj, void **args, bool fallback)` | - |
| `int IL::InvokeInt(const MethodInfo *m, void *obj, void **args, int fallback)` | - |
| `void *IL::Unbox(Il2CppObject *boxed)` | - |
| `Il2CppString *IL::NewString(const char *utf8)` | - |
| `Str IL::Text(void *s)` | - |
| `NSString *IL::NSStr(void *s)` | - |
| `Il2CppArray *IL::NewArray(Il2CppClass *elementClass, size_t length)` | - |
| `Il2CppObject *IL::NewObject(Il2CppClass *k)` | - |
| `IL::GCHandle IL::Keep(void *obj)` | - |
| `void IL::Release(GCHandle h)` | - |
| `void *IL::Target(GCHandle h)` | - |
| `bool IL::Alive(void *o)` | - |
| `const MethodInfo *IL::FindMethodSig(Il2CppClass *k, const char *name, int argc, const char *const *types)` | - |

#### `src/KegelParse.h` (2)

| Function | What it does |
|---|---|
| `static inline std::string KegelTrim(const std::string &s)` | - |
| `static inline KegelFile KegelParseLines(const std::vector<std::string> &L)` | - |

#### `src/Log.mm` (14)

| Function | What it does |
|---|---|
| **Two ring buffers, so chatty game output can't push out the useful lines** | |
| `static NSString *Stamp(void)` | - |
| `static void Push(NSMutableArray<NSString *> *buf, NSUInteger max, NSString *line)` | - |
| `void BFLogEvent(NSString *source, NSString *msg)` | - |
| `static void LogConsoleLine(NSString *line)` | - |
| `NSString *BFLogText(void)` | - |
| **console capture** | |
| `static void *ReaderThread(void *arg)` | - |
| `void BFLogCaptureStart(void)` | - |
| **network path (Wi-Fi/cellular, IPv4/IPv6, DNS)** | |
| `void BFNetMonitorStart(void)` | - |
| **connection test** | |
| `static double MsSince(CFAbsoluteTime t)` | - |
| `static NSString *AddrString(const struct sockaddr *sa)` | - |
| `static NSString *TcpConnect(const struct sockaddr *sa, socklen_t len, int port, int timeoutMs)` | - |
| `static void TestHost(const char *host, int tcpPort)` | - |
| `static void TestHTTP(NSString *url)` | - |
| `void BFNetTest(void)` | - |

#### `src/LookDue.h` (1)

| Function | What it does |
|---|---|
| `inline bool BPLookDue(int now, int last, int tapFrame)` | Whether a caller that last looked at frame `last` should look now (frame `now`); `tapFrame`: when the last tap was noticed (far in the pa... |

#### `src/Menu.mm` (184)

| Function | What it does |
|---|---|
| `static UIColor *Accent(void)` | - |
| `static UIColor *Dim(CGFloat a)` | - |
| `static UIColor *PanelColor(void)` | - |
| `NSString *BFPinsText(uint16_t mask)` | 0x240 -> "7-10" |
| `static UIWindow *HostWindow(void)` | - |
| `- (instancetype)init` | - |
| `- (void)reload` | - |
| `- (void)pan:(UIPanGestureRecognizer *)g` | - |
| `- (void)frame:(CADisplayLink *)l` | - |
| `+ (instancetype)shared` | - |
| `- (instancetype)init` | - |
| `- (UILabel *)label:(NSString *)text size:(CGFloat)size weight:(UIFontWeight)weight color:(UIColor *)color` | - |
| `- (UIStackView *)hstack:(NSArray<UIView *> *)views spacing:(CGFloat)spacing` | - |
| `- (UIStackView *)vstack` | - |
| `- (UIView *)cardView` | - |
| `- (UISwitch *)switchOn:(BOOL)on action:(SEL)action` | - |
| `- (UIButton *)button:(NSString *)title filled:(BOOL)filled small:(BOOL)small action:(SEL)action` | - |
| `- (UIButton *)linkButton:(NSString *)title url:(NSString *)url` | - |
| `- (UIView *)row:(NSString *)title help:(NSString *)help control:(UIView *)control` | A row: title (and a dim (i) when it has a description), the control on the right. |
| `- (void)titleTapped:(UITapGestureRecognizer *)g` | - |
| `- (void)helpToggled` | - |
| `- (void)syncHelpButton` | - |
| `- (UIView *)cell:(UIView *)content` | pads a row into a cell of a card |
| `- (UIView *)cellForLabel:(UILabel *)l` | - |
| `- (UIView *)group:(NSString *)title icon:(NSString *)icon key:(NSString *)key open:(BOOL)defOpen cells:(NSA...` | A titled card holding cells. |
| `- (UIView *)sliderCell:(NSString *)title value:(UILabel *)value reset:(SEL)reset slider:(UISlider *)slider ...` | title + live value + reset button, the slider, and a description |
| `- (UIView *)buttonCell:(UIButton *)b` | - |
| `static NSComparisonResult BPCompareVersions(NSString *a, NSString *b)` | GitHub's "latest release" (the one marked Latest on the Releases page; drafts and pre-releases are skipped). |
| `- (void)checkForUpdates` | - |
| `- (void)openUpdate` | - |
| `- (UIView *)footer` | two lines so nothing can get cut off on a narrow screen: logo BowlingPlus . |
| `- (void)buildMenuIn:(UIView *)host` | - |
| `- (BOOL)menuVisible` | - |
| `- (void)showMenu` | - |
| `- (void)hideMenu` | - |
| `- (void)overlayTapped:(UITapGestureRecognizer *)g` | - |
| `- (void)keyboardChanged:(NSNotification *)n` | - |
| `- (void)keyboardHidden:(NSNotification *)n` | - |
| `- (void)skinChanged:(UISwitch *)s` | - |
| `static float RecommendedPinFric(void)` | - |
| `- (void)pinPhysChanged:(UISwitch *)s` | - |
| `- (void)pinRateChanged:(UISwitch *)s` | - |
| `- (void)pinFricChanged:(UISlider *)s` | - |
| `- (void)pinFricReset` | - |
| `- (void)updatePinFricLabel` | - |
| `- (void)syncArsSortButton` | - |
| `- (void)arsSortTapped` | - |
| `- (void)hideStatsChanged:(UISwitch *)s` | - |
| `- (void)loftHudChanged:(UISwitch *)s` | - |
| `- (void)loftSwipeChanged:(UISwitch *)s` | - |
| `- (void)backupChanged:(UISwitch *)s` | - |
| `- (void)rampsChanged:(UISwitch *)s` | - |
| `- (void)roKindChanged:(UISwitch *)s` | - |
| `- (void)loftChanged:(UISlider *)s` | - |
| `- (void)loftReset` | - |
| `- (void)updateLoftLabel` | - |
| `- (void)unstickChanged:(UISwitch *)s` | - |
| `- (void)ipv4Changed:(UISwitch *)s` | - |
| `- (void)menuButtonChanged:(UISwitch *)s` | - |
| `- (void)ringerChanged:(UISwitch *)s` | - |
| `- (void)fpsChanged:(UISwitch *)s` | - |
| `- (void)spareChanged:(UISwitch *)s` | - |
| `- (void)oilMirrorChanged:(UISwitch *)s` | - |
| `- (void)oilBreakChanged:(UISwitch *)s` | - |
| `- (void)oilThickChanged:(UISwitch *)s` | - |
| `- (void)pinImageChanged:(UISwitch *)s` | - |
| `- (void)pinLibraryTapped` | - |
| `- (void)bgTapped` | - |
| `- (void)bgChanged:(UISwitch *)s` | - |
| `- (void)oilColorTapped` | - |
| `- (void)noTapChanged:(UISwitch *)s` | - |
| `- (void)notchChanged:(UISwitch *)s` | - |
| `- (void)keepBoardChanged:(UISwitch *)s` | - |
| `- (void)camStillChanged:(UISwitch *)s` | - |
| `- (void)autoAdvanceChanged:(UISwitch *)s` | - |
| `- (void)trajChanged:(UISwitch *)s` | - |
| `- (void)trajFadeChanged:(UISwitch *)s` | - |
| `- (void)trajColorTapped:(UIButton *)b` | - |
| `- (void)trajAlphaChanged:(UISlider *)s` | - |
| `- (void)trajWidthChanged:(UISlider *)s` | - |
| `- (void)trajLengthChanged:(UISlider *)s` | - |
| `- (void)trajAlphaReset` | - |
| `- (void)trajWidthReset` | - |
| `- (void)trajLengthReset` | - |
| `- (void)syncTraj` | The trajectory card's switches, sliders (unless one is being dragged), values and the picked color's ring. |
| `- (void)oilInvisChanged:(UISwitch *)s` | - |
| `- (void)card:(UIView *)card tab:(int)tab in:(UIStackView *)stack` | A card in one of the tabs (0 Play, 1 Oil, 2 Look, 3 Setup): added to the stack, shown only on its tab. |
| `- (void)showTab:(int)tab` | - |
| `- (void)placeTabLine:(NSInteger)i` | the cyan line sits under tab i of 4 (its centre at (2i + 1) / 8 of the row) |
| `- (void)tabChanged:(UISegmentedControl *)seg` | - |
| `- (void)quickItemChanged:(UISwitch *)s` | - |
| `- (void)oilRealChanged:(UISwitch *)s` | - |
| `- (void)keepOilChanged:(UISwitch *)s` | - |
| `- (void)oilRingsChanged:(UISwitch *)s` | - |
| `- (void)wipeAutoChanged:(UISwitch *)s` | - |
| `- (void)reoilTapped` | - |
| `- (void)wipeTapped` | - |
| `- (void)syncOilWearButton` | - |
| `- (void)oilWearTapped` | - |
| `- (void)oilBallTapped` | - |
| `- (void)oilLibraryTapped` | - |
| `- (void)autoChanged:(UISwitch *)s` | - |
| `- (void)copyLogTapped` | - |
| `- (void)netTestTapped` | - |
| `- (void)copyDebugTapped` | - |
| `- (void)backupTapped` | - |
| `- (void)speedChanged:(UISlider *)s` | - |
| `- (void)speedDone:(UISlider *)s` | - |
| `- (void)speedReset` | - |
| `- (void)spinChanged:(UISlider *)s` | - |
| `- (void)spinTyped` | Tap the spin number: type the rpm a full-spin throw should have, or a multiplier (src/SpinInput.h reads it). |
| `- (void)spinReset` | - |
| `- (void)updateSpeedLabel` | - |
| `- (void)searchTapped` | - |
| `- (void)clearTapped` | - |
| `- (BOOL)textFieldShouldReturn:(UITextField *)textField` | - |
| `- (void)realCoreChanged:(UISwitch *)s` | - |
| `- (void)ballFetch:(NSURL *)u tries:(int)tries done:(void (^)(NSData *, NSInteger))done` | A GET, tried again after a pause when the site says it's busy (429 / 5xx |
| `- (NSData *)ballFetchSync:(NSURL *)u code:(NSInteger *)code` | The same GET, waited for (the import runs on a background queue, never the session's own). |
| `- (NSData *)ballPostSync:(NSURL *)u json:(NSString *)json` | A JSON POST, waited for: a Storm-family store's product search (every weight's RG). nil unless it answers 200. |
| `static std::vector<uint8_t> BallRGBA(UIImage *im, size_t max, int &ow, int &oh)` | A picture as RGBA (rows top to bottom, not premultiplied), no side over max. |
| `static NSArray *BallJson(const Str &s)` | "Find a ball": the maker, then the ball (the built-in list, BFBallBrandsJson / BFBallFindJson), then the import. |
| `- (void)findBallTapped` | - |
| `- (void)showBalls:(NSArray *)balls title:(NSString *)title withBrand:(BOOL)withBrand` | - |
| `- (void)readyMadeTapped` | The ready-made balls as a list to pick from (the same sheet as Find a ball; a UIMenu dropdown didn't open in the game). |
| `- (void)ballPresetPicked:(NSInteger)i` | - |
| `- (void)importBallTapped` | A custom ball: the page, Storm's 360-degree frames if it has them, its photo (NSURLSession, decoded to RGBA here); the rest in CustomBall... |
| `static void ClearStack(UIStackView *s)` | - |
| `- (void)refreshBallList` | The ball in your hand (2.0.1; else the one in use): its spinning preview, what was read from its page, its picture, drill and RG; the lib... |
| `- (void)ballsFoldTapped` | - |
| `- (void)ballDetailsTapped` | - |
| `- (void)pictureTapped` | The shown ball's picture: your own (a ball photo, or any picture to wrap round it) or the website's. |
| `- (void)rackBallTapped:(UIButton *)b` | Add to rack / Remove from rack (tag: the ball, negative to take it off): the rack preset that's on, or with none on the ball in use. |
| `- (void)rgTapped` | RG and differential for a ball (the page had none, or you have the box's numbers) |
| `- (void)askRgFor:(int)ballId name:(NSString *)name rg:(float)rg diff:(float)diff why:(NSString *)why` | - |
| `- (void)drillTapped` | The drill screen for the ball in use: where its design sits under the finger holes, pin down or pin up. |
| `- (void)openReleaseTap:(NSString *)what` | The release window's Drill / RG / diff copies ("drill <id>" / "rg <id>", BFReleaseTapAt) |
| `- (NSDictionary *)ballWithId:(NSInteger)ballId` | One ball's drill screen or RG / differential from its own row in Your balls (2.0.1: every ball, not only the one in use). |
| `- (void)drillBallTapped:(UIButton *)b` | - |
| `- (void)refreshRacks` | ---- Racks (2.0.1): the presets, put on, edited, renamed, deleted; a new one from the rack as it is or picked |
| `- (void)rackDialChanged:(UISwitch *)s` | - |
| `- (void)rackPutOnTapped:(UIButton *)b` | - |
| `- (void)rackSaveTapped` | - |
| `- (void)rackNewTapped` | - |
| `- (void)rackEditTapped:(UIButton *)b` | - |
| `- (void)rackMoreTapped:(UIButton *)b` | A rack's Edit: change its balls, rename it, or delete it (2.0.1: one button, not three). |
| `- (void)rackRenameTapped:(UIButton *)b` | - |
| `- (void)rackDeleteTapped:(UIButton *)b` | - |
| `- (void)pickRack:(NSInteger)index name:(NSString *)name current:(NSArray *)current` | The picker for a preset's balls: your game balls, then your custom balls, up to your rack's slots. |
| `- (void)sitePictureTapped` | - |
| `- (void)ownPictureTapped` | - |
| `- (void)resumeTapped` | - |
| `- (void)refresh` | - |
| `- (void)syncControls` | - |
| `- (UIButton *)pinButton:(int)pin` | - |
| `- (void)buildPickerIn:(UIView *)host` | - |
| `- (void)updatePins` | - |
| `- (void)pinTapped:(UIButton *)b` | - |
| `- (void)presetTapped:(UIButton *)b` | - |
| `- (void)allTapped` | - |
| `- (void)noneTapped` | - |
| `- (void)skipTapped` | - |
| `- (void)rackTapped` | - |
| `- (void)autoTapped` | - |
| `- (void)pickerClosed` | - |
| `static UIViewController *TopController(void)` | - |
| `- (void)setSkipVisible:(BOOL)visible` | - |
| `- (void)skipTutorialTapped` | - |
| `- (void)showPickerWithMask:(uint16_t)mask oneShot:(BOOL)oneShot` | - |
| `- (void)hidePicker` | - |
| `- (BOOL)pickerVisible` | - |
| **tapping the game's pin layouts (see Game.mm, BFPinTapAt)** | |
| `- (void)tapped:(UITapGestureRecognizer *)g` | - |
| `- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)t` | - |
| `- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGe...` | - |
| `void BFPinTapInstall(void)` | - |
| `void BFMenuToggle(void)` | - |
| `void BFMenuShowPinPicker(uint16_t mask)` | - |
| `void BFMenuShowPinPickerOneShot(uint16_t mask)` | - |
| `void BFMenuHidePinPicker(void)` | - |
| `bool BFMenuPickerVisible(void)` | - |
| `bool BFMenuPickerOneShot(void)` | - |
| `bool BFMenuVisible(void)` | - |
| `void BFMenuOpenRelease(const char *what)` | - |
| `void BFMenuSetSkipTutorialVisible(bool visible)` | - |

#### `src/MenuButton.mm` (12)

| Function | What it does |
|---|---|
| `- (instancetype)init` | - |
| `- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event` | - |
| `- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event` | - |
| `- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event` | - |
| `- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event` | - |
| `static void BFButtonSpot(CGFloat px, CGFloat py, CGFloat r, CGFloat w, CGFloat h, CGFloat insetTop, CGFloat...` | The nearest spot to (px, py), the centre of a button of radius r on a w x h screen whose safe area starts insetTop from the top and ends... |
| `static CGPoint BFMenuButtonClampedCenter(CGPoint p, UIView *host, CGSize size)` | - |
| `static void BFMenuButtonSavePosition(CGPoint center, CGSize hostSize)` | - |
| `static void BFMenuButtonLoadPosition(void)` | - |
| `void BFMenuButtonStart(void)` | - |
| `static UIWindow *BFMenuButtonHost(void)` | The game's own window (the app delegate's), the same one Privacy.mm treats as "the game". |
| `void BFMenuButtonRefresh(void)` | Call whenever it might need to appear/disappear/move: after the setting changes, when the menu opens or closes, on rotation (BFMenuButton... |

#### `src/OilCollection.mm` (2)

| Function | What it does |
|---|---|
| `static NSArray *B(int a, int b, int loads, int speed, double ft)` | - |
| `NSArray<NSDictionary *> *BFOilCollection(void)` | - |

#### `src/OilUI.mm` (233)

| Function | What it does |
|---|---|
| **A pattern is what you'd program into a real Kegel lane machine: forward and reverse load s** | |
| `static NSDictionary *OilCompute(int base, NSArray *fwd, NSArray *rev, int drop, BOOL exact, int feet, BOOL ...` | The game side's oil engine (src/shared/OilLibrary.inc) with Foundation values: nil fwd and rev = the game's own pattern |
| `static NSArray<NSDictionary *> *OilBuiltins(void)` | The game's own patterns: [{index, name, feet, ml}] |
| `static UIColor *OAccent(void)` | - |
| `static UIColor *OYellow(void)` | - |
| `static UIColor *OPanel(void)` | - |
| `static UIColor *ODim(CGFloat a)` | - |
| `static UIFont *OFont(CGFloat size, UIFontWeight w)` | - |
| `static UIWindow *OHostWindow(void)` | - |
| `static UIViewController *OTopController(void)` | - |
| `static UILabel *OLabel(NSString *text, CGFloat size, UIFontWeight w, UIColor *color)` | - |
| `static UIButton *OButton(NSString *title, BOOL filled, id target, SEL action)` | - |
| `static UIStackView *OStack(NSArray<UIView *> *views, UILayoutConstraintAxis axis, CGFloat spacing)` | - |
| `static UIView *OCard(void)` | - |
| `static UIStackView *OSheetLook(UIView **overlayOut, UIView **cardOut, BOOL top, BOOL menu)` | a full-window dimmed layer with a scrolling card; returns the card's content stack. menu: the BowlingPlus menu's look (frosted glass with... |
| `static UIStackView *OSheet(UIView **overlayOut, UIView **cardOut, BOOL top)` | - |
| `static void OPresent(UIView *overlay, UIView *card, BOOL fromTop)` | - |
| `static void ODismiss(UIView *overlay)` | - |
| `static void OToast(NSString *text)` | - |
| `static UIButton *OMenuButton(NSString *title, BOOL filled)` | The menu's pieces for its pop-ups (Menu.mm draws the same): a cyan pill (filled: the current or main choice), the grey pill Cancel, a tit... |
| `static UIButton *OMenuCancel(NSString *title)` | - |
| `static void OMenuHeader(UIStackView *stack, NSString *title, NSString *subtitle)` | - |
| `static UITextField *OMenuField(NSString *placeholder, NSString *text)` | - |
| `static void OChooseLook(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items, BOOL menu)` | items: [{title, action (block), primary?, destructive?, confirm? |
| `static void OChoose(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items)` | - |
| `void BFShowChoices(NSString *title, NSString *subtitle, NSArray<NSString *> *titles, NSInteger current, voi...` | For the menu (Menu.mm): a list of choices on our own panel in the menu's look, the current one filled and ticked |
| `void BFShowPick(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items, NSInteger max, void (^...` | For the menu (Menu.mm): pick up to max of a list (a rack preset's balls), each a pill that fills when picked, with a dim line under its t... |
| `void BFConfirm(NSString *title, NSString *message, NSString *actionTitle, void (^action)(void))` | For the menu (Menu.mm): a question in the menu's look, its one action (a cyan pill) and Cancel; with no action title, just a message and OK. |
| `static void OMenuSetFilled(UIButton *b, BOOL filled)` | A pill's look switched between filled (the current choice) and outlined. |
| `static NSDictionary *ODict(const Str &json)` | - |
| `- (instancetype)initWithSide:(int)side points:(CGFloat)pts` | - |
| `- (int)pixels` | - |
| `- (void)pan:(UIPanGestureRecognizer *)g` | - |
| `- (void)redraw` | - |
| `static UILabel *OSectionTitle(NSString *t)` | A small section title on our panels (the Ball mods screen's Drilling / Surface and RG). |
| `void BFShowDrill(int ballId, void (^done)(NSString *message))` | For the menu (Menu.mm): the Ball mods screen for a library ball (2.0.1: drilling, surface and RG / differential in one place). |
| `static NSString *OFilterKey(NSString *t)` | A list's text reduced for the filter box: lower case, letters and digits only, "!q" as "iq" (Storm's !Q balls). |
| `void BFShowFilterList(NSString *title, NSString *subtitle, NSArray<NSString *> *titles, NSString *filter, v...` | For the menu (Menu.mm): a long list to pick from on our own panel (the top of the screen, so the keyboard doesn't cover it), with a box t... |
| `static void OAskFields(NSString *title, NSString *subtitle, NSArray<NSString *> *labels, NSArray<NSString *...` | For the menu (Menu.mm): a few things to type on our own panel in the menu's look, at the top of the screen (the keyboard below it); the m... |
| `void BFAskNumbers(NSString *title, NSString *subtitle, NSArray<NSString *> *labels, NSArray<NSString *> *va...` | For the menu (Menu.mm): a few numbers to type (decimal keypad); Save hands back what's in the boxes, Cancel nothing. |
| `void BFAskText(NSString *title, NSString *subtitle, NSString *placeholder, NSString *value, NSString *actio...` | For the menu (Menu.mm): one line to type (numbers and punctuation keyboard); the action button hands it back. |
| `static void OPresentVC(UIViewController *vc)` | - |
| `static void ODonePresenting(void)` | hide our window and give the game its window back |
| `static NSArray *MirroredArray(NSString *key, NSString *oldKey, NSString *file)` | Your patterns live in NSUserDefaults (as up to 1.7.6) and, since 1.7.7, also in oil_patterns.json in BowlingPlus's own folder, which is u... |
| `static NSMutableArray<NSDictionary *> *LoadPatterns(void)` | - |
| `static void SavePatterns(NSArray *patterns)` | - |
| `static NSString *ActiveId(void)` | - |
| `static NSDictionary *PatternById(NSString *pid)` | - |
| `static void ApplyActive(void)` | - |
| `static void SetActiveId(NSString *pid)` | - |
| `static void UpsertPattern(NSDictionary *p)` | - |
| `static int Clampi(id v, int lo, int hi, int def)` | - |
| `static NSArray *CleanSteps(id raw)` | [[start, stop, loads, speed, travelToFeet], ...]. |
| `static NSString *BoardLabel(int b)` | Kegel boards 1-39: 2 = "2L", 38 = "2R" |
| `static NSString *EncodePattern(NSDictionary *p)` | - |
| `static NSDictionary *DecodePattern(NSString *code)` | - |
| `static void ThicknessRGB(float v, CGFloat out[3])` | - |
| `static UIView *OLegend(void)` | [Thin ====gradient==== Thick] |
| `static UIImage *RenderPreview(NSDictionary *r, CGSize size)` | Lane drawn sideways: foul line on the left, pins on the right, the bowler's left boards on top. |
| `- (instancetype)initWithTitle:(NSString *)title min:(int)lo max:(int)hi` | - |
| `- (void)setValue:(int)value` | - |
| `- (void)step:(UIButton *)b` | - |
| `+ (void)editPattern:(NSDictionary *)p done:(void (^)(NSDictionary *))done` | - |
| `- (void)startFrom:(int)index announce:(BOOL)announce` | - |
| `- (void)build` | - |
| `- (UIView *)tab:(NSString *)text` | - |
| `- (void)refreshBaseMenu` | - |
| `- (void)pickStart` | our own picker (iOS pop-up menus don't open inside the game) |
| `- (void)startFromPattern:(NSDictionary *)c` | - |
| `- (void)rebuildSteps` | - |
| `- (UIView *)stepRow:(NSMutableArray<NSMutableArray<NSNumber *> *> *)list index:(NSUInteger)i ends:(NSMutabl...` | - |
| `- (void)addFwd` | - |
| `- (void)addRev` | - |
| `- (void)schedulePreview` | - |
| `- (void)updatePreview` | - |
| `- (BOOL)textFieldShouldReturn:(UITextField *)t` | - |
| `- (void)cancel` | - |
| `- (void)save` | - |
| `static void LibraryRowLayout(UIView *dot, UIView *thumb, UIView *texts, UIView *more)` | A library row's columns: the dot, thumbnail and menu button keep their size; only the text column grows or shrinks (and wraps). |
| `+ (instancetype)shared` | - |
| `- (void)show` | - |
| `- (void)outsideTap:(UITapGestureRecognizer *)g` | - |
| `- (void)hide` | - |
| `- (UIImage *)thumbFor:(NSDictionary *)p` | - |
| `- (UIView *)row:(NSDictionary *)p` | - |
| `- (void)moreTapped:(UIButton *)b` | - |
| `- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch` | - |
| `- (void)pickRow:(UITapGestureRecognizer *)g` | - |
| `- (void)reload` | - |
| `- (void)newPattern` | - |
| `- (void)remove:(NSDictionary *)p` | - |
| `- (void)share:(NSDictionary *)p` | - |
| `- (void)importCode:(NSString *)code` | - |
| `- (void)paste` | - |
| `- (void)kegelFile` | - |
| `- (void)photo` | - |
| `- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results` | - |
| `- (void)scan` | - |
| `- (void)stopScan` | - |
| `- (void)captureOutput:(AVCaptureOutput *)output didOutputMetadataObjects:(NSArray<__kindof AVMetadataObject...` | - |
| `+ (instancetype)shared` | - |
| `static NSString *ModeHelp(int m)` | - |
| `- (void)show` | - |
| `- (void)outside:(UITapGestureRecognizer *)g` | - |
| `- (void)hide` | - |
| `- (void)pick:(UIButton *)b` | - |
| `static UIButton *TabButton(NSString *title, BOOL filled, id target, SEL action)` | - |
| `- (void)tick` | - |
| `- (void)open` | - |
| `- (void)openModes` | - |
| `- (instancetype)initWithFrame:(CGRect)f` | - |
| `- (void)reset` | - |
| `- (CGRect)track` | - |
| `- (void)drawRect:(CGRect)r` | - |
| `- (void)track:(UITouch *)touch done:(BOOL)done` | - |
| `- (void)touchesBegan:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (void)touchesMoved:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (void)touchesEnded:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (void)touchesCancelled:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (instancetype)init` | - |
| `- (BOOL)canPreventGestureRecognizer:(UIGestureRecognizer *)g` | - |
| `- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer *)g` | - |
| `- (void)touchesBegan:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (void)touchesMoved:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (void)lift:(UIEvent *)e` | - |
| `- (void)touchesEnded:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `- (void)touchesCancelled:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e` | - |
| `static NSString *LoftText(float ft)` | - |
| `- (void)build` | - |
| `- (void)handlePan:(UIPanGestureRecognizer *)g` | - |
| `- (void)reveal` | - |
| `- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g` | - |
| `- (void)boxPan:(UIPanGestureRecognizer *)g` | - |
| `- (void)swipedAway` | - |
| `- (void)syncStats` | - |
| `- (UIButton *)quickButton:(SEL)action` | - |
| `- (void)syncActions` | The action buttons' labels |
| `- (void)reoilTapped` | - |
| `- (void)wipeTapped` | - |
| `- (void)pinsTapped` | - |
| `- (void)racksTapped` | - |
| `- (void)statsTapped` | - |
| `- (void)backupTapped` | - |
| `- (void)tick` | - |
| `void BFOilUIStart(void)` | - |
| `void BFOilShowLibrary(void)` | - |
| `static UIColor *OilOnWood(CGFloat hue)` | What oil of this hue looks like on the lane: the shader blends wood with the color (about 40% for normal oil) and only uses the hue. |
| `static UIImage *RainbowTrack(void)` | - |
| `void BFOilShowColorPicker(void)` | - |
| `static NSDictionary *KegelFromJSON(NSData *data)` | .Pattern |
| `static NSDictionary *KegelFromText(NSString *text)` | .txt: the Kegel text export, the same format as the game's 48 built-in patterns (shared parser, KegelParse.h). |
| `static int KegelBoard(NSString *t)` | "2L" -> 2, "6R" -> 34, "20" -> 20 |
| `static NSDictionary *KegelFromPDFText(NSString *text, NSString *title)` | - |
| `static NSDictionary *KegelFromPDF(NSData *data, NSString *fileName)` | - |
| `static NSData *ZipFile(NSData *zip, NSString *ext)` | The first file in a .zip whose name ends with ext (skips macOS "__MACOSX" copies). |
| `static NSDictionary *KegelImport(NSData *data, NSString *fileName)` | - |
| `- (void)documentPicker:(UIDocumentPickerViewController *)c didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls` | - |
| `- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)c` | - |
| `static void ImportKegelFile(void (^done)(NSDictionary *pattern, NSString *error))` | - |
| `static NSString *PinSourcePath(void)` | the picture as picked, so later fixes can redo it |
| `static uint8_t *PinRGBA(UIImage *img, int w, int h)` | Draw a UIImage into a w x h RGBA buffer (rows top-down) on white; transparent parts become pin white. |
| `static NSData *PinPNG(uint8_t *buf, int side)` | - |
| `static NSData *PinProcess(UIImage *img, NSString **message)` | Two layouts, told apart by shape: - wrap (about 2:1): the pin's surface unrolled evenly (see the wrap guide); converted to the game's lay... |
| `static NSString *SavePinImage(UIImage *img, BOOL turnOn)` | The old single-picture save (still used once, to redo a pre-1.4.8 picture from its original). |
| `- (void)finish:(UIImage *)img` | - |
| `- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results` | - |
| `- (void)documentPicker:(UIDocumentPickerViewController *)c didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls` | - |
| `- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)c` | - |
| `static void PinImageUpgrade(void)` | When a version improves the processing, redo the saved picture from the original (kept since 1.4.8). |
| `void BFPinImagePick(BOOL fromFiles, void (^done)(NSString *message))` | - |
| `void BFPictureImagePick(void (^done)(NSString *message), void (^onImage)(UIImage *))` | - |
| `static void PickPicture(BOOL fromFiles, void (^done)(NSString *message), void (^onImage)(UIImage *))` | - |
| `void BFPinImageShareGuide(void)` | The layout guide and a clean template (the game's own pin, 1024 x 1024), as files to save or send. |
| `static NSString *PinLibDir(void)` | - |
| `static NSString *PinFile(NSString *pid)` | - |
| `static NSString *PinSrcFile(NSString *pid)` | - |
| `static NSMutableArray<NSDictionary *> *PinLibLoad(void)` | - |
| `static void PinLibSave(NSArray *a)` | - |
| `static NSString *PinLastId(void)` | - |
| `static void PinSetLastId(NSString *pid)` | - |
| `static const BPPinPreset *PinPresetFor(NSString *pid)` | - |
| `static NSDictionary *PinEntry(NSString *pid)` | - |
| `static NSString *PinActiveId(void)` | - |
| `static NSString *PinEnsureFile(NSString *pid)` | The entry's picture in the game's layout; a preset is converted on first use (a second or two: call it off the main thread). nil if it ca... |
| `static NSString *PinUse(NSString *pid)` | Puts an entry on the pins (nil: the game's own pins). |
| `static void PinLibMigrate(void)` | 1.6.8: the picture you had becomes the first entry of the library ("My pin"). |
| `static void PinAddPicked(UIImage *img, void (^done)(NSString *message))` | (any thread) |
| `NSString *BFPinActiveName(void)` | - |
| `NSString *BFPinUseLast(void)` | - |
| `- (instancetype)init` | - |
| `- (void)stop` | - |
| `- (void)pan:(UIPanGestureRecognizer *)g` | - |
| `- (void)showFile:(NSString *)file orPNG:(NSData *)png` | - |
| `- (void)frame:(CADisplayLink *)l` | - |
| `+ (instancetype)shared` | - |
| `- (void)show` | - |
| `- (void)outsideTap:(UITapGestureRecognizer *)g` | - |
| `- (void)hide` | - |
| `- (void)libraryChanged:(NSNotification *)n` | - |
| `- (void)select:(NSString *)pid` | Shows a pin in the preview (it isn't used until "Use this pin"). |
| `- (void)reload` | - |
| `- (UIImage *)thumbFor:(NSDictionary *)e` | - |
| `- (UIView *)row:(NSDictionary *)e` | - |
| `- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch` | - |
| `- (void)pickRow:(UITapGestureRecognizer *)g` | - |
| `- (void)useSelected` | - |
| `- (void)moreTapped:(UIButton *)b` | - |
| `- (void)rename:(NSDictionary *)e` | - |
| `- (void)share:(NSDictionary *)e` | - |
| `- (void)remove:(NSDictionary *)e` | - |
| `- (void)addFromPhotos` | - |
| `- (void)addFromFiles` | - |
| `- (void)add:(BOOL)files` | - |
| `- (void)guide` | - |
| `void BFPinShowLibrary(void)` | - |
| `static NSString *BgSourcePath(void)` | - |
| `static NSInteger BgFitMode(void)` | - |
| `static NSArray<NSString *> *BgFitNames(void)` | - |
| `static UIImage *BgFitted(UIImage *src, NSInteger mode)` | - |
| `static NSString *BgSave(NSInteger mode)` | bg_source.png -> bg_image.png |
| `NSString *BFBgStatus(void)` | - |
| `+ (instancetype)shared` | - |
| `static UIView *BgRow(NSString *title, NSString *help, UIView *control)` | - |
| `- (void)show` | - |
| `- (void)outside:(UITapGestureRecognizer *)g` | - |
| `- (void)hide` | - |
| `- (void)refresh` | - |
| `- (void)onChanged` | - |
| `- (void)titleChanged` | - |
| `- (void)fitChanged` | - |
| `- (void)picked:(UIImage *)img` | - |
| `- (void)fromPhotos` | - |
| `- (void)fromFiles` | - |
| `void BFBgShowSheet(void)` | - |

#### `src/OilWear.h` (15)

| Function | What it does |
|---|---|
| `inline const CoverParams &Params(int cover)` | Tuned so 30 reactive throws (3 games) at 17 mph / 350 rpm leave the track from 10 to 35 ft with about 60 % of its oil (tools/tests/oil). |
| `inline CoverParams ParamsFor(int cover, float smooth)` | A cover with its surface (2.0.1's grit): smooth 0 a 500-grit sanding, 1 polished, 0.5 the middle the tuning above had (1500-2000 grit). |
| `inline void BallOilClear(BallOil &b)` | - |
| `inline double LaneSum(const Lane &l)` | - |
| `inline double BallSum(const BallOil &b)` | - |
| `inline float Len3(const float v[3])` | ---- small vector helpers |
| `inline void Cross(const float a[3], const float b[3], float o[3])` | - |
| `inline void RotInv(const float q[4], const float v[3], float o[3])` | v by the inverse of q (world -> ball frame) |
| `inline void Turn(const float p[3], const float a[3], float th, float o[3])` | p about the unit axis a by angle th (Rodrigues) |
| `inline int RingIndex(const float d[3])` | the surface cell for a direction in the ball's frame |
| `inline float Clampf(float v, float a, float b)` | - |
| `inline bool OnLane(const Lane &l, const Frame &f, float r)` | - |
| `inline Totals Step(Lane &lane, BallOil &ball, int cover, float wearScale, const Frame &a, const Frame &b, f...` | The ball's contact from frame a to frame b: wears the lane and the ball (see the top of the file). |
| `inline void BetweenThrows(BallOil &ball, int cover)` | Between two throws: some of the surface oil soaks in; the track starts from its place again. |
| `inline void RingTexture(const BallOil &b, int cover, unsigned char *rgba, int w, int h)` | The oil on the ball as a picture for the ring overlay: w x h RGBA, the top row first, equirectangular in the ball's frame (x across: long... |

#### `src/PinPreview.h` (3)

| Function | What it does |
|---|---|
| `static void PinPreviewNormals(BPPinShade *s)` | Smooth normals: each triangle's normal is turned to point away from the pin's axis (the mesh's winding isn't relied on), then corners at... |
| `static inline void PinTexel(const uint8_t *tex, int side, float u, float v, float out[3])` | bilinear |
| `static void PinPreviewRender(BPPinShade *s, const uint8_t *tex, int side, float angle, uint8_t *out, int w,...` | Draws the pin turned `angle` radians about its axis into out (w x h RGBA, rows top-down, background transparent). tex: the picture in the... |

#### `src/PinWake.h` (8)

| Function | What it does |
|---|---|
| `static inline float PinWakeLook(float frame)` | How far ahead to look, from the time between looks: two frames and a bit, so nothing gets there between two of them. |
| `static inline float PWDot(PWVec a, PWVec b)` | - |
| `static inline PWVec PWAt(const PWPin &p, float h)` | - |
| `static inline float PWLen(PWVec a)` | - |
| `static inline float PWLean(const PWPin &p)` | How far a pin leans, in degrees (0 upright). |
| `static inline float PWSegGap(PWVec p1, PWVec q1, PWVec p2, PWVec q2)` | The shortest distance between two segments (Ericson's closest points; the second may be a point). |
| `static inline float PWSpeed(const PWPin &p)` | The speed of a pin's fastest point: its centre's, plus what its turning adds at the ends (spinning on its axis adds little). |
| `static unsigned PinWakePick(const PWPin *pin, int n, const PWBall &ball, float look)` | The pins to keep awake this frame (bit i = pin i): the ones to give their own velocity back. look |

#### `src/PinWrap.h` (3)

| Function | What it does |
|---|---|
| `static inline int PinShapeAt(int x, int y, int side)` | - |
| `static void PinWrapToLayout(const uint8_t *wrap, int ww, int wh, const uint8_t *tmpl, uint8_t *out, int side)` | "Wrap" layout -> the game's pin picture. |
| `static void PinFillAround(uint8_t *px, int side, int cleanEdges)` | Seam fix. |

#### `src/Platform.h` (5)

| Function | What it does |
|---|---|
| **printf with std::string arguments** | |
| `template <typename T> inline T Arg(T v)` | - |
| `inline const char *Arg(const std::string &s)` | - |
| `inline const char *Arg(std::string &s)` | - |
| `inline Str Fmt(const char *fmt)` | - |
| **time** | |
| `inline double BFNow()` | seconds, monotonic (CFAbsoluteTimeGetCurrent() on iOS) |

#### `src/Privacy.mm` (12)

| Function | What it does |
|---|---|
| **At startup the game always asks My.Games' privacy SDK (MRGS) to show its agreement page** | |
| `int BFPrivacyAcceptCount(void)` | - |
| `Str BFPrivacyDebug(void)` | - |
| `static void CollectWebViews(UIView *v, Class wk, NSMutableArray *out)` | - |
| `static NSArray<UIWindow *> *AllWindows(void)` | - |
| `bool BFPrivacyPageVisible(void)` | any web page on screen (the SDK shows its pages in a WKWebView) |
| **keeping the page out of sight (never the game itself)** | |
| `static UIWindow *MainWindow(void)` | - |
| `static void Conceal(UIView *web)` | - |
| `static void Reveal(UIView *web)` | - |
| `static void SetState(UIView *web, int st)` | - |
| `static void Eval(UIView *web, NSString *js, void (^done)(id))` | - |
| `static void PrivacyTick(void)` | - |
| `void BFPrivacyStart(void)` | - |

#### `src/QuickBar.h` (2)

| Function | What it does |
|---|---|
| `inline int BPQuickShown(int chosen, bool oilReal)` | The chosen buttons that can show now: unknown bits dropped, Wipe only while Realistic oil is on (there's no oil on the ball without it).... |
| `inline const char *BPQuickName(int bit)` | The name of one button (for the menu); nullptr for an unknown one. |

#### `src/RackDial.mm` (19)

| Function | What it does |
|---|---|
| `static UIWindow *RDWindow(void)` | The game's window (not our presenter window above it). |
| `static UIColor *RDCyan(void)` | - |
| `static NSDictionary *RDDict(const Str &json)` | A JSON object from the shared code (empty when broken). |
| `- (instancetype)initWithFrame:(CGRect)f` | - |
| `static CGFloat RDNotch(NSInteger k)` | Notch k's angle (degrees, 0 up, clockwise): -150 to +150. |
| `- (void)drawRect:(CGRect)rect` | - |
| `- (void)tap` | - |
| `- (void)pan:(UIPanGestureRecognizer *)p` | Dragging round the dial: the notch nearest the finger lights; let go there to put it on. |
| `- (void)build` | - |
| `- (void)show:(NSDictionary *)st` | The state on the label and the dial. |
| `- (void)hide` | - |
| `- (void)tick` | - |
| `- (UIButton *)button:(NSString *)t action:(SEL)a` | - |
| `- (void)build` | - |
| `- (void)drillTapped` | - |
| `- (void)tick` | - |
| `void BFRackDialStart(void)` | Starts the overlay's quarter-second look (from BFOilUIStart). |
| `void BFRackDialTouch(float x, float y)` | A finger came down at p (window points; the oil tab's touch watcher): anywhere but the dial, the overlay goes at once (the game is about... |
| `void BFRackDialTouchUp(void)` | All fingers up: the overlay may come back after half a second (if the game is still at the rack). |

#### `src/RackPresets.h` (6)

| Function | What it does |
|---|---|
| `inline Json BPRacksJson(const BPRacks &r)` | The presets as racks.json's JSON. |
| `inline BPRacks BPRacksFrom(const Json &j)` | racks.json back (at most 10 presets of 10 balls, names cut to 24 characters; anything broken reads as none). |
| `inline BPRackPlan BPRackPlanFor(const BPRack &r, const std::vector<BPRackOwned> &owned, const std::vector<i...` | - |
| `inline std::vector<BPRackOwned> BPRackRestorePlan(const std::vector<BPRackOwned> &original, const std::vect...` | After Practice (or back to your rack): the game's own flag for each ball BowlingPlus set and that's still as it set it; a ball it didn't... |
| `inline bool BPRackChanged(const std::vector<BPRackOwned> &now, const std::vector<BPRackOwned> &weSet)` | Did you change the rack in the game's Arsenal since we set it? |
| `inline BPRack BPRackFromCurrent(const Str &name, const std::vector<BPRackOwned> &owned, const std::vector<i...` | The rack as it is now as a preset: its game balls, then the custom balls in it. |

#### `src/RingerSound.mm` (6)

| Function | What it does |
|---|---|
| `static bool UnityBool(const void *m)` | - |
| `static void Look(void)` | - |
| `static void Check(void)` | - |
| `void BFRingerStart(void)` | - |
| `void BFRingerApply(void)` | - |
| `Str BFRingerLine(void)` | - |

#### `src/SavedDataWatch.mm` (5)

| Function | What it does |
|---|---|
| `static Counts Count(void)` | - |
| `void BFSavedDataEarly(void)` | At process start (from BFStart, before the game runs): read only. |
| `static void Save(Counts c)` | - |
| `void BFSavedDataCheck(void)` | Once BowlingPlus starts (the app in front, its data readable): compare with when you last left the game. |
| `Str BFSavedDataLine(void)` | - |

#### `src/Shake.mm` (3)

| Function | What it does |
|---|---|
| `void BFHandleShake(NSString *source)` | - |
| `static void OnAccel(CMAcceleration a, NSTimeInterval t)` | - |
| `void BFShakeStart(void)` | - |

#### `src/ShotKeep.h` (6)

| Function | What it does |
|---|---|
| `inline int BPShotFind(const BPShotState &s, int ball)` | - |
| `inline void BPShotKeep(BPShotState &s, int ball, float x, float y)` | - |
| `inline void BPShotBegin(BPShotState &s, const BPShotIn &in)` | At START_POS with a ball: its spot, and waiting to put the shoes on it. |
| `inline BPShotOut BPShotStep(BPShotState &s, const BPShotIn &in)` | - |
| `inline bool BPHoldTripBack(const BPShotState &s, const BPShotIn &in, float countdownNow)` | The camera's trip back after a frozen shot, before the game plays it. |
| `inline bool BPReplaySoundBack(int loc, bool playing, bool soundOn)` | Replay sound (1.8.1, a fix for the game). |

#### `src/SpinInput.h` (3)

| Function | What it does |
|---|---|
| `inline bool BPSpinFromText(const char *text, float *mult)` | Reads what was typed; false (and *mult untouched) for anything that isn't a positive number. |
| `inline int BPSpinRpm(float mult)` | The rpm a full-spin throw gets with this multiplier. |
| `inline std::string BPSpinLabel(float mult)` | The label next to the slider |

#### `src/Theme.h` (4)

| Function | What it does |
|---|---|
| `static inline UIColor *BPAccent(void)` | - |
| `static inline UIColor *BPAccentDeep(void)` | - |
| `static inline UIColor *BPCardColor(void)` | - |
| `static inline UIColor *BPGlassColor(void)` | - |

#### `src/Theme.mm` (7)

| Function | What it does |
|---|---|
| `static void RegisterFont(const unsigned char *bytes, size_t len)` | - |
| `UIFont *BPFont(CGFloat size, UIFontWeight weight)` | - |
| `void BPGlow(UIView *v, CGFloat radius, float opacity)` | - |
| `void BPFrost(UIView *panel, CGFloat radius)` | - |
| `- (instancetype)initWithFrame:(CGRect)frame` | - |
| `- (void)setOn:(BOOL)on animated:(BOOL)animated` | - |
| `- (void)syncGlow` | - |

#### `src/TinyPng.h` (4)

| Function | What it does |
|---|---|
| `inline uint32_t BPPngCrc(const uint8_t *p, size_t n, uint32_t c = 0xFFFFFFFFu)` | - |
| `inline void BPPngBe32(std::vector<uint8_t> &o, uint32_t v)` | - |
| `inline void BPPngChunk(std::vector<uint8_t> &o, const char *type, const std::vector<uint8_t> &data)` | - |
| `inline std::vector<uint8_t> BPPngRGBA(const uint8_t *rgba, int w, int h)` | rgba: w * h * 4 bytes, the top row first. |

#### `src/Trajectory.h` (11)

| Function | What it does |
|---|---|
| `inline BPTrajRGB BPTrajColor(int i)` | - |
| `inline const char *BPTrajColorName(int i)` | The menu's names, in the same order; nullptr past the last one. |
| `inline void BPTrajPixels(int color, float alpha, bool fade, float length, unsigned char *px, int w, int h)` | The line's texture, w x h RGBA (rows of w pixels; x runs along the line, start to pins, as the LineRenderer stretches it; y across it, so... |
| `inline BPTrajPlan BPTrajDecide(BPTrajLineState &st, bool curNull, bool curOurs, float wantWidth)` | - |
| `inline float BPTrajWidthFor(const void *const *mats, const float *widths, int n, const void *m)` | The game's width for one of its materials, from its TrajectoryHolder._data (Width per Material); -1 if not there. |
| `inline float BPTrajTileX(float lineLength)` | The picture's tiling along the throw line so it spans the lane once (the game's lines tile per meter): 1 / length. |
| `inline float BPTrajWidth(float scale)` | The line's world width for a menu scale (1 = the game's light blue line's 0.05 quad), held to 0.1x..3x. |
| `inline void BPTrajClampCfg(int *color, float *alpha, float *width, float *length)` | The trajectory settings held in range (Engine.mm / Engine.cpp, after loading and after every change): a color out of range is the first o... |
| `inline float BPNotchFraction(float insetTop, float screenHeight)` | How much of the screen's height the replay's top bar moves down: the top safe area (points on iOS, dp on Android) over the screen's heigh... |
| `inline float BPNotchShift(float fraction, float canvasHeight)` | That fraction in the canvas's own units (the height of the canvas the bar is drawn on). |
| `inline void BPNotchApply(float shift, float pivotY, float *posY, float *sizeY)` | Bring the top edge of a RectTransform stretched to its parent's height down by shift, its bottom edge staying where it is (Unity: offsetM... |

### Android native (`android/native/`)

#### `android/native/Dns.cpp` (8)

| Function | What it does |
|---|---|
| `static bool IsGameHost(const char *node)` | - |
| `static void LogOnce(const char *node, const Str &what)` | - |
| `static int BF_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints, struct addri...` | - |
| `static int CurrentProt(uintptr_t addr)` | The protection the page holding `addr` has right now (from /proc/self/maps), so it can be put back exactly as it was. -1 if it can't be r... |
| `static int Rebind(const struct dl_phdr_info *info, const char *symbol, void *replacement)` | Point every import slot for `symbol` in this loaded library at `replacement`. |
| `static int FindIl2cpp(struct dl_phdr_info *info, size_t, void *data)` | - |
| `void BFDnsHookStart(void)` | libil2cpp.so is loaded right after BowlingPlus (Unity's NativeLoader.load), so wait for it to show up and attach before the game's first... |
| `int BFDnsHookSlots(void)` | - |

#### `android/native/Engine.cpp` (16)

| Function | What it does |
|---|---|
| `void BFSetDataDir(const Str &filesDir)` | - |
| `Str BFDataDir(void)` | - |
| `static Str GuardPath()` | - |
| `static int ReadGuard()` | - |
| `static void WriteGuard(int v)` | - |
| `void BFLogLine(const Str &s)` | - |
| `void BFMarkHealthy(void)` | - |
| `void BFExitSafeMode(void)` | - |
| `Json BFConfigJson(void)` | Same keys as the iOS NSUserDefaults dictionary, so the two builds read the same way. |
| `static void Clamp()` | - |
| `bool BFConfigSet(const Str &k, double v)` | - |
| `static int ReadCandidate(const Str &path, Json &out, Str &text)` | One place the settings might be (config.json, its backup) |
| `void BFLoadConfig(void)` | Loads the settings (BPConfigStore.h has the rules): config.json, else config.bak.json (the last file that loaded fine). |
| `void BFSaveConfig(void)` | - |
| `void BFEngineStart(void)` | - |
| `void BFEngineGuardTick(void)` | A launch still running after 60 s didn't crash, even if the game is stuck loading (for example its server can't be reached): that must no... |

#### `android/native/Game.cpp` (19)

| Function | What it does |
|---|---|
| **Android only: what the shared code asks each platform for (declared at the top of src/shar** | |
| `static Str PictureDir()` | - |
| `static Str StreamingAssetsDir()` | The APK's assets folder, as Unity reads it |
| `static const char *FpsBlocked()` | Android has no Info.plist switch: a screen with a fast mode can use it (BP.java asks the window for it) |
| `static void AppState(bool *foreground, bool *dataLocked)` | Runs on Unity's thread while the app is in front; Android has no "protected data" lock |
| `static void RunGuarded(void (*body)())` | - |
| `Str BFSavedDataLine(void)` | iOS watches the game's saved data being emptied (SavedDataWatch.mm); Android's game data isn't shared with ours |
| `Str BFRingerLine(void)` | - |
| `bool BFGamePinToFile(const Str &path)` | the game's current pin picture (for the pin library), Unity's thread |
| `void BFSetTopInset(float top, float height)` | - |
| `static bool NtTopInset(float *top, float *height)` | - |
| `static void TestUiLook()` | The UI names, looked up until they're all found (an early call, at the login screen, used to latch a miss forever: every later ui / click... |
| `static Str TestUiLabel(void *go)` | - |
| `Str BFTestUi()` | Each active button on screen |
| `Str BFTestTutorial(const Str &what)` | The game's tutorial through its own methods (Bowling.GUI.TutorialManager.Instance) |
| `Str BFTestClick(const Str &want)` | Press the first active button with that name (or label). |
| `static bool TestFieldsLook()` | - |
| `static Str TestValue(const Str &t, const unsigned char *p)` | one field's value, by its C# type name |
| `static Str TestFields(void *obj, Il2CppClass *k, bool statics)` | "name=value ..." for every instance field of obj (parents first), or of k's static fields when obj is null. |
| `Str BFTestStoreBalls()` | - |

#### `android/native/Il2Cpp.cpp` (29)

| Function | What it does |
|---|---|
| `static int FindIl2cppPath(struct dl_phdr_info *info, size_t, void *data)` | - |
| `static bool LoadApi()` | - |
| `bool IL::Ready()` | - |
| `Il2CppClass *IL::FindClass(const char *ns, const char *name)` | - |
| `static bool ParamIs(const MethodInfo *m, uint32_t idx, const char *want)` | - |
| `const MethodInfo *IL::FindMethod(Il2CppClass *k, const char *name, int argc, const char *p0, const char *p1)` | - |
| `int IL::FieldOffset(Il2CppClass *k, const char *name)` | - |
| `bool IL::FieldTypeName(Il2CppClass *k, const char *name, char *out, size_t size)` | The C# type of an instance or static field, e.g. "System.Int32" (empty if unknown). |
| `FieldInfo *IL::StaticField(Il2CppClass *k, const char *name)` | - |
| `void IL::StaticRead(FieldInfo *f, void *out)` | - |
| `const char *IL::ClassName(Il2CppClass *k)` | - |
| `void IL::StaticWrite(FieldInfo *f, void *value)` | value types only (no GC write barrier needed) |
| `Il2CppObject *IL::TypeOf(Il2CppClass *k)` | - |
| `Il2CppClass *IL::ClassOf(void *obj)` | - |
| `Il2CppObject *IL::Invoke(const MethodInfo *m, void *obj, void **args, bool *ok)` | - |
| `bool IL::InvokeBool(const MethodInfo *m, void *obj, void **args, bool fallback)` | - |
| `int IL::InvokeInt(const MethodInfo *m, void *obj, void **args, int fallback)` | - |
| `void *IL::Unbox(Il2CppObject *boxed)` | - |
| `Il2CppString *IL::NewString(const char *utf8)` | - |
| `Str IL::Text(void *s)` | - |
| `void *IL::Api(const char *name)` | - |
| `void IL::SetRef(void *obj, int offset, void *value)` | - |
| `Il2CppArray *IL::NewArray(Il2CppClass *elementClass, size_t length)` | - |
| `Il2CppObject *IL::NewObject(Il2CppClass *k)` | - |
| `IL::GCHandle IL::Keep(void *obj)` | - |
| `void IL::Release(GCHandle h)` | - |
| `void *IL::Target(GCHandle h)` | - |
| `bool IL::Alive(void *o)` | - |
| `const MethodInfo *IL::FindMethodSig(Il2CppClass *k, const char *name, int argc, const char *const *types)` | - |

#### `android/native/Jni.cpp` (41)

| Function | What it does |
|---|---|
| **JNI helpers** | |
| `static Str JStr(JNIEnv *env, jstring s)` | - |
| `static jstring NewJStr(JNIEnv *env, const Str &s)` | Java strings come as "modified UTF-8"; ours are plain UTF-8, which NewStringUTF can reject (emoji). |
| `static void UiCall(const char *cmd, const Str &arg)` | posts to the Android UI thread (BP.ui never blocks) |
| `static void PokeGame()` | BP.poke(): ask Unity to run our queue on its next frame |
| **Unity-thread job queue** | |
| `static bool RunOnGame(std::function<void()> fn, int timeoutMs)` | Runs fn on Unity's thread. timeoutMs = 0: fire and forget. |
| `static void DrainJobs()` | - |
| **what the game code (Game.cpp, src/shared) and Log.cpp ask of the platform** | |
| `bool BFMenuVisible(void)` | - |
| `bool BFOverlayVisible(void)` | - |
| `bool BFMenuPickerVisible(void)` | - |
| `bool BFMenuPickerOneShot(void)` | - |
| `void BFMenuShowPinPicker(uint16_t mask)` | - |
| `void BFMenuShowPinPickerOneShot(uint16_t mask)` | - |
| `void BFMenuHidePinPicker(void)` | - |
| `void BFMenuSetSkipTutorialVisible(bool visible)` | - |
| `bool BFPrivacyPageVisible(void)` | - |
| `int BFPrivacyAcceptCount(void)` | - |
| `Str BFPrivacyDebug(void)` | - |
| `Str BFDeviceLine(void)` | - |
| `int BFScreenMaxHz(void)` | - |
| `Str BFAppAssetList(void)` | - |
| `void BFHttpTest(const char *url)` | called on Log.cpp's worker thread |
| **Java -> native** | |
| `static Json StateJson()` | everything the menu, the oil tab and the library show (on Unity's thread) |
| `static Json KegelFromText(const Str &textIn)` | OilUI.mm KegelFromText, with the shared parser (KegelParse.h) |
| `static void SaveConfigSoon()` | - |
| `static bool GameCmd(const Str &cmd, const Str &arg, Str &out)` | - |
| `static jstring JNICALL N_call(JNIEnv *env, jclass, jstring jcmd, jstring jarg)` | - |
| `static void JNICALL N_tick(JNIEnv *, jclass)` | once per frame, on Unity's thread |
| `static void JNICALL N_drain(JNIEnv *, jclass)` | just the menu's queued actions |
| `static void JNICALL N_logLine(JNIEnv *env, jclass, jstring jsource, jstring jmsg)` | - |
| `static jbyteArray JNICALL N_bytes(JNIEnv *env, jclass, jstring jname)` | the embedded PNGs (PinGuide.h, Logo.h) and fonts |
| `static void JNICALL N_pinPreviewTexture(JNIEnv *env, jclass, jbyteArray jrgba, jint side)` | - |
| `static jboolean JNICALL N_pinPreviewRender(JNIEnv *env, jclass, jfloat angle, jint w, jint h, jintArray jout)` | - |
| `static jbyteArray JNICALL N_pinWrap(JNIEnv *env, jclass, jbyteArray jsrc, jint ww, jint wh, jbyteArray jtmp...` | OilUI.mm SavePinImage, the two pixel steps (PinWrap.h, shared with iOS). |
| `static jstring JNICALL N_ballBuild(JNIEnv *env, jclass, jbyteArray jpx, jint w, jint h)` | A custom ball's photo (RGBA, w x h) from the menu: its sheet and icon made and saved (CustomBalls.inc). |
| `static jboolean JNICALL N_ballFrame(JNIEnv *env, jclass, jint index, jint count, jbyteArray jpx, jint w, ji...` | A turntable frame (index of count) of the custom ball page read last (CustomBalls.inc). |
| `static jstring JNICALL N_ballPicture(JNIEnv *env, jclass, jint id, jbyteArray jpx, jint w, jint h)` | Your own picture (RGBA) for library ball id (CustomBalls.inc). |
| `static jboolean JNICALL N_drillRender(JNIEnv *env, jclass, jint side, jint w, jint h, jintArray jout)` | One picture of the drill screen's work (side 0 the grip, 1 the other side), as ARGB ints. |
| `static jboolean JNICALL N_ballPreview(JNIEnv *env, jclass, jfloat angle, jint w, jint h, jintArray jout)` | One frame of the menu's spinning ball in use, as ARGB ints. |
| `static void JNICALL N_pinFill(JNIEnv *env, jclass, jbyteArray jpx, jint side, jboolean clean)` | - |
| **Inside JNI_OnLoad, FindClass uses the class loader that is loading this library: the game'** | |
| `static jclass FindAppClass(JNIEnv *env, const char *name)` | - |
| `static void StartJavaSide(JNIEnv *env)` | - |

#### `android/native/Log.cpp` (9)

| Function | What it does |
|---|---|
| `static Str Stamp()` | - |
| `static void Push(const Str &line)` | - |
| `void BFLogEvent(const Str &source, const Str &msg)` | - |
| `Str BFLogText(void)` | - |
| **connection test** | |
| `static double MsSince(double t)` | - |
| `static Str AddrString(const struct sockaddr *sa)` | - |
| `static Str TcpConnect(const struct sockaddr *sa, socklen_t len, int port, int timeoutMs)` | - |
| `static void TestHost(const char *host, int tcpPort)` | - |
| `void BFNetTest(void)` | - |

### Android Java (`android/java/com/bowlingplus/`)

#### `android/java/com/bowlingplus/BF.java` (3)

| Function | What it does |
|---|---|
| `private BF() {}` | - |
| `static int compareVersions(String a, String b)` | GitHub's latest-release tag vs ours |
| `private static int parse(String s) { try { return Integer.parseInt(s.replaceAll("[^0-9]", "")); } catch (Th...` | - |

#### `android/java/com/bowlingplus/BP.java` (31)

| Function | What it does |
|---|---|
| `private BP() {}` | - |
| `public static void boot()` | Called from JNI_OnLoad (Jni.cpp), on the thread that loads libmain.so: the game's activity is being created at that moment. |
| `private static Activity unityActivity()` | UnityPlayer.currentActivity: set by Unity as soon as its player exists (that is what loads libmain.so) |
| `private static Application currentApplication()` | - |
| `private static Activity currentActivity()` | - |
| `private static void hookLifecycle(Application a)` | - |
| `static List<Activity> liveActivities()` | - |
| `static void onActivity(final Activity act)` | - |
| `private static boolean isGameActivity(Activity act)` | - |
| **per-frame tick (iOS: a CADisplayLink on the main thread Unity uses)** | |
| `static void startTick()` | - |
| `static void reportInsets()` | - |
| `static boolean postToGame(Runnable job)` | Also used by the menu to make the game look at its queued actions on the very next frame. |
| `public static void poke()` | Make the game run the menu's queued actions on its very next frame. |
| `private static void resolveUnityPlayer()` | - |
| **shake detector (Shake.mm)** | |
| `static void startShake()` | - |
| `static void onAccel(double ax0, double ay0, double az0, double t)` | - |
| `static void handleShake()` | - |
| **tap the game's pin layouts (BFPinTapAt)** | |
| `static void installTap(Activity act)` | - |
| `TapSpy(Window.Callback orig, Window window) { this.orig = orig; this.window = window; }` | - |
| `void watch(MotionEvent ev)` | - |
| `static void applyFps()` | ---- High frame rate: ask the window for the display's fastest mode (120, 144 Hz...) while it's on, and while a BowlingPlus panel is open. |
| `static Display.Mode bestMode(Activity act)` | the fastest mode at the screen's current resolution (120, 144 Hz...), or null before Android 6 |
| `static int maxHz(Activity act)` | the top refresh rate this screen can run at its resolution: the frame rate High frame rate asks the game for |
| `static Display displayOf(Activity act)` | - |
| `static String deviceLine()` | - |
| **called from the native side (Jni.cpp)** | |
| `public static void ui(final String cmd, final String arg)` | post a command to the Android UI thread: show/hide the menu, the pin picker, the skip button |
| `public static byte[] encodePng(byte[] rgba, int w, int h)` | - |
| `public static String assetList()` | Every "- Assets/..." line of every .manifest in the APK's AssetBundles folder (Game.cpp AppAssetNames). |
| `private static void collectManifests(AssetManager am, String dir, StringBuilder sb) throws Exception` | - |
| `public static void httpTest(final String url)` | - |
| `static void logEvent(String src, String msg) { try { N.call("logEvent", src + "\t" + msg); } catch (Throwab...` | - |

#### `android/java/com/bowlingplus/Backup.java` (8)

| Function | What it does |
|---|---|
| `private Backup() {}` | - |
| `static void run(Activity act)` | - |
| `private static File build(Context c) throws IOException` | - |
| `private static void pruneOld(File dir)` | Each backup can be up to 40 MB and they used to pile up in the cache. |
| `private static void writeManifest(Context c, ZipOutputStream z) throws IOException` | - |
| `private static String esc(String s) { return s.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", "\...` | - |
| `private static void addDir(ZipOutputStream z, File dir, String prefix, long[] used) throws IOException` | - |
| `private static void share(Activity act, File zip)` | - |

#### `android/java/com/bowlingplus/Bg.java` (12)

| Function | What it does |
|---|---|
| `private Bg() {}` | - |
| `static File image() { String p = N.call("bgImagePath"); return p == null ? null : new File(p); }` | - |
| `static File source() { File f = image(); return f == null ? null : new File(f.getParentFile(), "bg_source.p...` | - |
| `static int fitMode() { int m = Oil.prefs().getInt("bgFit", 0); return m < 0 \|\| m > 3 ? 0 : m; }` | - |
| `static Bitmap fitted(Bitmap src, int mode)` | The same four ways as iOS (BgFitted) |
| `static String save(int mode) {           // bg_source.png -> bg_image.png` | bg_source.png -> bg_image.png |
| `static String status()` | - |
| `public static void show(Activity a)` | - |
| `static void hide()` | - |
| `static void refresh()` | - |
| `static void picked(byte[] bytes)` | - |
| `static void pick(boolean fromFiles)` | - |

#### `android/java/com/bowlingplus/BpFileProvider.java` (3)

| Function | What it does |
|---|---|
| `static String authority(android.content.Context c) { return c.getPackageName() + ".bowlingplus.fileprovider...` | - |
| `public static Uri uriFor(android.content.Context c, File f)` | - |
| `private File resolve(Uri uri)` | - |

#### `android/java/com/bowlingplus/ButtonSpot.java` (3)

| Function | What it does |
|---|---|
| `private ButtonSpot() {}` | - |
| `static int[] clamp(int x, int y, int size, int w, int h, int gap, int bottomGap, int barTop, int[] cuts)` | The nearest spot to (x, y), the top-left corner of a size x size button, that keeps it inside a w x h view, bottomGap above its bottom, b... |
| `static int clamp(int v, int lo, int hi) { return v < lo ? lo : Math.min(v, Math.max(lo, hi)); }` | - |

#### `android/java/com/bowlingplus/Config.java` (10)

| Function | What it does |
|---|---|
| `private Config() {}` | - |
| `static synchronized void load(String json)` | - |
| `static synchronized JSONObject get() { return cfg; }` | - |
| `static boolean b(String key, boolean def)` | The native side sends switches as booleans, but a value set from here may be a number: accept both. |
| `static double d(String key, double def) { return get().optDouble(key, def); }` | - |
| `static int i(String key, int def) { return get().optInt(key, def); }` | - |
| `static synchronized void set(String key, boolean v)` | - |
| `static synchronized void set(String key, double v)` | - |
| `private static void send(String key, double v)` | - |
| `static void refresh()` | Pull the native side's current view (after it clamps, after the game changes something). |

#### `android/java/com/bowlingplus/Editor.java` (31)

| Function | What it does |
|---|---|
| `static void edit(Activity a, JSONObject p, Done done)` | - |
| `static List<JSONArray> toList(JSONArray a) { List<JSONArray> o = new ArrayList<>(); for (int i = 0; i < a.l...` | - |
| `void startFrom(int index, boolean announce)` | - |
| `void applyStart(String cr, boolean announce)` | - |
| `JSONObject jWith(String k, int v) { JSONObject j = Oil.clone(pattern); try { j.put(k, v); j.put("fwd", new ...` | - |
| `void build()` | - |
| `View tab(String text)` | - |
| `void refreshBaseMenu()` | - |
| `void loadBuiltins(final Runnable then)` | Ask the game for its patterns on the worker thread; then run `then` on the UI thread. |
| `List<JSONObject> builtins() { return builtinsCache != null ? builtinsCache : new ArrayList<>(); }` | - |
| `void pickStart()` | - |
| `void showStartMenu()` | - |
| `void startFromPattern(JSONObject cc)` | - |
| `void rebuildSteps()` | - |
| `View stepRow(final List<JSONArray> list, final int i, List<TextView> ends)` | - |
| `void addStep(boolean forward)` | - |
| `JSONArray listTail(List<JSONArray> l) { try { return new JSONArray(l.get(l.size() - 1).toString()); } catch...` | - |
| `void schedulePreview() { startGen++; debounce.removeCallbacksAndMessages(null); debounce.postDelayed(this::...` | Every edit comes through here. |
| `void updatePreview()` | - |
| `void applyPreview(String cr, JSONObject r, android.graphics.Bitmap bmp)` | - |
| `JSONObject computeArgNow()` | - |
| `void cancel() { cancelCleanup(); FrameLayout root = UiKit.content(act); if (root != null) root.removeView(h...` | - |
| `void cancelCleanup() { debounce.removeCallbacksAndMessages(null); previewGen++; startGen++; }   // tapped o...` | - |
| `void save()` | - |
| `void put(String k, Object v) { try { pattern.put(k, v); } catch (Throwable ignored) {} }` | - |
| `static JSONArray mk(int a, int b, int l, int sp, int ft) { JSONArray s = new JSONArray(); s.put(a); s.put(b...` | - |
| `static String boardLabel(int b) { if (b < 20) return b + "L"; if (b == 20) return "20"; return (40 - b) + "...` | - |
| **a big, thumb-friendly stepper (BFOilStepper)** | |
| `Stepper(Context c, String title, int lo, int hi, Fmt fmt)` | - |
| `Button pad(Context c, String s)` | - |
| `void setValue(int v) { value = Math.max(min, Math.min(max, v)); valueLabel.setText(format != null ? format....` | - |
| `void step(int d) { int v = Math.max(min, Math.min(max, value + d)); if (v == value) return; setValue(v); if...` | - |

#### `android/java/com/bowlingplus/FbLogin.java` (5)

| Function | What it does |
|---|---|
| `private FbLogin() {}` | - |
| `static void start()` | - |
| `private static void tick()` | - |
| `static void inspectIntent(Activity act)` | Called by BP's lifecycle hook for every activity that is created or resumed. |
| `private static void watch() throws Exception` | - |

#### `android/java/com/bowlingplus/Kegel.java` (12)

| Function | What it does |
|---|---|
| `private Kegel() {}` | - |
| `static JSONObject fromJson(byte[] data)` | .Pattern JSON |
| `static JSONObject fromPdf(byte[] data, String fileName)` | PDF data sheet: one row per step "# START STOP LOADS MICS SPEED BUFF TANK from -> to T.OIL". |
| `static JSONObject fromPdfText(String text, String title)` | - |
| `static int board(String t)` | - |
| `static String pdfText(byte[] data)` | Android 15+ (API 35) has PdfRenderer text; older versions fall back to raw stream text, which works on some uncompressed-text PDFs and fa... |
| `static String pdfTextViaRenderer(byte[] data)` | API 35 PdfRenderer adds getPage().getTextContents(); reached by reflection so older builds compile. |
| `static String pdfTextRaw(byte[] data)` | Last resort: pull "(...)Tj" and "[...]TJ" text strings out of uncompressed PDF content streams. |
| `static String unescape(String s) { return s.replace("\\(", "(").replace("\\)", ")").replace("\\\\", "\\").r...` | - |
| `static byte[] zipFile(byte[] zip, String ext)` | First entry in a zip whose name ends with ext (stored or deflated), skipping __MACOSX copies. |
| `static int u16(byte[] b, int o) { return (b[o] & 0xff) \| (b[o + 1] & 0xff) << 8; }` | - |
| `static long u32(byte[] b, int o) { return (b[o] & 0xffL) \| (b[o + 1] & 0xffL) << 8 \| (b[o + 2] & 0xffL) <...` | - |

#### `android/java/com/bowlingplus/Menu.java` (82)

| Function | What it does |
|---|---|
| `private Menu() {}` | - |
| `static boolean visible() { return overlay != null && overlay.getParent() != null; }` | - |
| `public static void toggle(Activity a)` | - |
| `static void show(Activity a)` | - |
| `static void hide()` | - |
| `public void run() { if (visible()) { BP.poke(); tickRefresh(); refresh.postDelayed(this, 500); } }` | - |
| **building** | |
| `static FrameLayout build(final Activity a)` | - |
| **helpers** | |
| `static LinearLayout.LayoutParams mt(Context c, int topDp) { LinearLayout.LayoutParams p = UiKit.lp(ViewGrou...` | - |
| `static LinearLayout.LayoutParams mlH(Context c, int leftDp) { LinearLayout.LayoutParams p = UiKit.lp(ViewGr...` | - |
| `static View space(Context c, int w) { View v = new View(c); v.setLayoutParams(UiKit.lp(UiKit.dp(c, w), 1));...` | - |
| `static Switch toggle(Context c, final String key, final Runnable after)` | - |
| `static View rowView(Context c, String title, String help, View control)` | one row: title (+ (i) and a hidden description), the control on the right |
| `static View cell(Context c, View content)` | - |
| `static View group(Context c, String icon, String title, final String key, boolean defOpen, View[] cells)` | - |
| `static SeekBar slider(Context c, int max)` | - |
| `static SeekBar.OnSeekBarChangeListener sliderListener(final Run onChange)` | - |
| `static View sliderCell(Context c, String title, TextView value, SeekBar slider, String help, final Run reset)` | - |
| `static View footer(Context c)` | - |
| `static Button linkButton(Context c, String title, final String url)` | - |
| **live refresh** | |
| `static void tickRefresh()` | - |
| `static void applyState(String s)` | - |
| `static void syncAll()` | - |
| `static void syncSwitches(View v)` | - |
| `static double recommendedPinFric() { return Config.b("pinRate2x", false) ? 0.25 : 0.40; }   // Game.cpp Pin...` | - |
| `static void updatePinFricLabel()` | - |
| `static void syncPinFric()` | - |
| `static void updateLoftLabel()` | - |
| `static void syncArsSortButton()` | - |
| `static void pickArsenalOrder(Activity a)` | - |
| `static View rampsStack(Context c)` | - |
| `static void typeSpin(Context c)` | Tap the spin number: type the rpm a full-spin throw should have, or a multiplier (src/SpinInput.h reads it). |
| `static void syncWearButton()` | - |
| `static void pickWear(Context c)` | - |
| `static void pickCover(Context c)` | - |
| `static View card(int tab, View v)` | a card in one of the tabs (0 Play, 1 Oil, 2 Look, 3 Setup): shown only on its tab |
| `static android.graphics.drawable.Drawable tabLine(Context c)` | the open tab's cyan line: 2 dp along the bottom, the middle ~90% of the tab wide |
| `static int curTab() { int t = Config.i("menuTab", 0); return t < 0 \|\| t > 3 ? 0 : t; }` | - |
| `static void showTab(int tab)` | - |
| `static void updateSpeedLabels()` | - |
| `static void syncTraj()` | The trajectory card's sliders, values and the picked color's ring. |
| `static void syncColorButton()` | - |
| `static void toggleHelp()` | - |
| `static void syncHelpButton()` | - |
| `static void onPinPicked(String msg) { if (pinImageLabel != null) pinImageLabel.setText(msg); tickRefresh(); }` | - |
| `static void copyAsync(final Button b, final String reset, final boolean withLog)` | - |
| `static void copy(Button b, String reset, String text)` | - |
| `static void readyMade(final Activity a)` | The ready-made balls as a list to pick from (the menu's own panel, as Find a ball's): picked, imported like its link. |
| `static void findBall(final Activity a)` | - |
| `static void showBalls(final Activity a, final org.json.JSONArray balls, String title, boolean withBrand)` | A list of balls with a box that narrows it as you type; picking one imports it. |
| `static void askRg(final Activity a, final int id, final String name, double rg, double diff, String why)` | RG and differential for a library ball (the page had none, or the box's numbers): ballSetRg. |
| `static boolean isBallLink(String t)` | A web address rather than a ball's name: http, www., .com, or a dot and a slash (a name can have a slash |
| `static String filterKey(String t)` | A list entry reduced for the filter box: lower case, letters and digits only, "!q" as "iq" (Storm's !Q balls). |
| `static void importBall(String link)` | ---- custom balls: the import runs on its own thread (the page, then its photo), the native side does the rest |
| `static String importBallNow(String link, Found found)` | The whole import, blocking (the menu's thread, or the emulator trial's "importBall"): what to tell the player. |
| `static byte[] rgbaOf(android.graphics.Bitmap bm, int max, int[] wh)` | A bitmap as RGBA bytes (rows top to bottom), no side over max; wh gets its size. |
| `static byte[] httpGet(String url, int max) throws Exception` | A GET, tried again after a pause when the site says it's busy (429 / 5xx |
| `static byte[] httpPostJson(String url, String json, int max) throws Exception` | A JSON POST: a Storm-family store's product search (every weight's RG). |
| `static byte[] httpGetOnce(String url, int max) throws Exception` | - |
| `static void refreshBallList()` | The ball in your hand (2.0.1; else the one in use): its spinning preview, a line about it (its page's details on request), Ball mods and... |
| `static void openReleaseTap(final Activity a, String what)` | The release window's Drill / RG / diff copies ("drill <id>" / "rg <id>") |
| `static void refreshRacks()` | ---- Racks (2.0.1): the presets, put on, edited, renamed, deleted; a new one from the rack as it is or picked |
| `static void pickRack(final Activity a, final int index, final String name, final org.json.JSONArray current)` | The picker for a rack's balls: your game balls, then your custom balls, up to your rack's slots. |
| `DrillPic(Context c, int side, int sizeDp)` | - |
| `void redraw()` | - |
| `static void drill(final Activity a, int id)` | The drill screen for a library ball. |
| `BallSpin(Context c)` | - |
| `void reload() { has = true; }   // the next frame reads the ball in use again (native side caches it)` | - |
| `private void loop()` | - |
| `static void checkForUpdates()` | - |
| `static void setText(TextView t, String s)` | The menu refreshes twice a second; re-setting identical text still costs a layout pass of the whole menu, which is felt while scrolling. |
| `static void setTextOrHide(TextView t, String s)` | - |
| `static boolean prefBool(String k, boolean def) { return act.getSharedPreferences("BowlingPlus", Context.MOD...` | - |
| `static void setPref(String k, boolean v) { act.getSharedPreferences("BowlingPlus", Context.MODE_PRIVATE).ed...` | - |
| `static String pinsText(int mask)` | - |
| `static boolean pickerVisible() { return picker != null && picker.overlay.getParent() != null; }` | - |
| `public static void showPicker(Activity a, int mask, boolean oneShot)` | - |
| `public static void hidePicker() { hidePickerView(); N.call("pickerHidden"); }` | - |
| `static void hidePickerView() { if (picker != null) { FrameLayout root = UiKit.content(act); if (root != nul...` | - |
| `Picker(final Activity a, int startMask, boolean one)` | - |
| `Button pinButton(Context c, final int pin)` | - |
| `void updatePins()` | - |
| `public static void setSkipVisible(final Activity a, boolean vis)` | - |

#### `android/java/com/bowlingplus/MenuButton.java` (11)

| Function | What it does |
|---|---|
| `private MenuButton() {}` | - |
| `static void start() { refresh(); }` | - |
| `static void refresh()` | Called whenever it might need to appear/disappear/move: after the config toggle, after the activity changes, when the menu opens or close... |
| `private static void build(Activity act, FrameLayout root)` | - |
| `private static void attach(Activity act, FrameLayout root)` | - |
| `private static void remove()` | - |
| `private static void place(Activity act, FrameLayout root)` | posX/posY (0..1) -> actual pixels, clamped so the whole button stays on screen and clear of the status bar / camera cutout (clampPos). |
| `private static boolean onTouch(View v, MotionEvent ev)` | - |
| `private static int[] clampPos(View root, int x, int y, int size)` | The nearest spot to (x, y) (the button's top-left corner, in the content view) that keeps the button on screen, 24 dp above the bottom, b... |
| `private static void loadPosition(Activity act)` | ---- remembered position: fraction of screen width/height, so it survives rotation and different devices |
| `private static void savePosition(Activity act)` | - |

#### `android/java/com/bowlingplus/N.java` (2)

| Function | What it does |
|---|---|
| `private N() {}` | - |
| `static String call(String cmd) { return call(cmd, ""); }` | convenience |

#### `android/java/com/bowlingplus/Oil.java` (50)

| Function | What it does |
|---|---|
| `private Oil() {}` | - |
| `static android.content.SharedPreferences prefs() { return (act != null ? act : BP.app).getSharedPreferences...` | ========================= storage ========================= |
| `static JSONArray loadPatterns()` | - |
| `static void savePatterns(JSONArray a) { prefs().edit().putString("oilPatterns", a.toString()).apply(); }` | - |
| `static String activeId() { return prefs().getString("oilActive", ""); }` | - |
| `static void setActiveId(String id) { prefs().edit().putString("oilActive", id == null ? "" : id).apply(); a...` | - |
| `static void applyActive()` | - |
| `static JSONObject patternById(String id)` | - |
| `static void upsert(JSONObject p)` | - |
| `static List<JSONObject> collection()` | - |
| `public static void showLibrary(Activity a)` | - |
| `static void hide()` | - |
| `static void reload()` | - |
| `static View row(final JSONObject p, final int gen)` | - |
| `static int loadsOf(JSONObject p)` | - |
| `static void moreMenu(final JSONObject p)` | - |
| `static void remove(JSONObject p)` | - |
| `static Bitmap previewFor(JSONObject p, int w, int h)` | ========================= preview ========================= |
| `static JSONObject computeArg(JSONObject p)` | - |
| `static float[] floats(JSONObject r, String key)` | float grid tagged {"$f32":"base64"} by the native side |
| `static void thicknessRGB(float v, float[] out)` | - |
| `static Bitmap renderPreview(JSONObject r, int outW, int outH)` | Lane sideways: foul line left, pins right, bowler's left on top (RenderPreview). |
| `static View legend(Context c)` | - |
| `static String encode(JSONObject p)` | ========================= share / import codes ========================= |
| `static JSONObject decode(String code)` | - |
| `static void importCode(String code)` | - |
| `static void share(final JSONObject p)` | - |
| `static void shareCode(String code, Bitmap qr)` | - |
| `static Uri androidUri(java.io.File f)` | - |
| `static void importQrFromPhoto()` | - |
| `static void importKegel()` | ========================= Kegel file import ========================= |
| `static JSONObject kegelImport(byte[] data, String fileName)` | - |
| `static JSONObject kegelFromText(String text)` | .txt uses the shared native parser (same as the game's 48 patterns) so the two builds agree |
| `static JSONArray cleanSteps(JSONArray raw)` | - |
| `public static void showColorPicker(Activity a)` | ========================= oil color picker ========================= |
| `static int oilOnWood(float hue)` | - |
| `public static void pickPinImage(Activity a, boolean fromFiles, final Cb done)` | ========================= pin image ========================= |
| `static void savePin(byte[] imageBytes, Cb done) { Pins.addPicked(imageBytes, done); }   // into the pin lib...` | - |
| `static Processed processPin(byte[] imageBytes)` | - |
| `static byte[] rgbaOnWhite(Bitmap img, int w, int h)` | draw the image onto white at w x h, return RGBA rows top-down |
| `static byte[] toPng(Bitmap bmp) { ByteArrayOutputStream bos = new ByteArrayOutputStream(); bmp.compress(Bit...` | - |
| `public static void sharePinGuide(Activity a)` | - |
| `static java.io.File writeAsset(java.io.File dir, String name, String key) throws Exception` | - |
| `static void start() { applyActive(); }   // the pattern you had on last time` | - |
| **small helpers** | |
| `static LinearLayout.LayoutParams mt(Context c, int topDp) { return Menu.mt(c, topDp); }` | - |
| `static View space(Context c, int w) { return Menu.space(c, w); }` | - |
| `static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }` | - |
| `static JSONObject clone(JSONObject p) { try { return new JSONObject(p.toString()); } catch (Throwable t) { ...` | - |
| `static void copyToClip(String s) { ((android.content.ClipboardManager) act.getSystemService(Context.CLIPBOA...` | - |
| `static String stripExt(String f) { if (f == null) return "Kegel pattern"; int d = f.lastIndexOf('.'); retur...` | - |

#### `android/java/com/bowlingplus/OilTab.java` (30)

| Function | What it does |
|---|---|
| `private OilTab() {}` | - |
| `static void start()` | - |
| `static int modeNow()` | - |
| `static void update()` | - |
| `private static void remove()` | - |
| `static String modeHelp(int m)` | ---- the game mode picker: picking one restarts the game at frame 1 (BFGameModeSelect, on Unity's thread) |
| `static void pickMode(final Activity a)` | - |
| `private static String loftText(double ft)` | ---- the LOFT slider (holding the ball, Practice): 0 (the game's own release) to BF.MAX_LOFT ft, in half feet |
| `private static void updateLoft(Activity a, FrameLayout root, boolean show)` | - |
| `private static void reveal()` | - |
| `private static void tuck()` | - |
| `SwipeBox(Context c) { super(c); }` | - |
| `private boolean sideways(MotionEvent e)` | - |
| `private void startDrag()` | - |
| `private void down(MotionEvent e) { sx = e.getRawX(); sy = e.getRawY(); downAt = e.getEventTime(); dragging ...` | - |
| `Grip(Context c) { super(c); }` | - |
| `static void touchDown(float x, float y)` | - |
| `static boolean onBar(float x, float y)` | (x, y) on the Quick bar (its own buttons don't hide the rack dial) |
| `private static boolean inside(View v, float x, float y)` | - |
| `static void touchUp()` | - |
| `private static void syncStats()` | - |
| `private static int handNow()` | which Quick bar buttons can show now (the native side asks src/QuickBar.h, so both platforms agree) The game's own left-hand setting (1 l... |
| `private static int quickShown()` | - |
| `private static Button quickButton(Activity a, View.OnClickListener click)` | - |
| `private static void removeLoft()` | - |
| `LoftSlider(Context c) { super(c); }` | - |
| `private float top() { return UiKit.dp(getContext(), 14); }` | - |
| `private float bottom() { return getHeight() - UiKit.dp(getContext(), 14); }` | - |
| `private void track(float y, boolean done)` | - |
| `private static int topInset(View v)` | keep clear of the status bar and the camera cut-out (the game is portrait, so they're at the top) |

#### `android/java/com/bowlingplus/Pickers.java` (9)

| Function | What it does |
|---|---|
| `private Pickers() {}` | - |
| `static void pickImage(Activity act, ImageCb cb)` | - |
| `static void pickFile(Activity act, String[] mimes, FileCb cb)` | - |
| `static void launch(Activity act, Intent intent, int req)` | A tiny transparent relay Activity (declared in the merged manifest) forwards the result here. |
| `static void deliver(int req, int result, Intent data, Runnable done)` | Reading the picked file can be slow (a photo from Drive is downloaded first), so it happens on a worker thread. |
| `static Bitmap loadBitmap(Uri uri)` | - |
| `static byte[] readBytes(Uri uri)` | - |
| `static byte[] readAll(InputStream is) throws Exception` | - |
| `static String nameOf(Uri uri)` | - |

#### `android/java/com/bowlingplus/Pins.java` (37)

| Function | What it does |
|---|---|
| `private Pins() {}` | - |
| `static android.content.SharedPreferences prefs() { return Oil.prefs(); }` | ========================= storage ========================= |
| `static JSONArray load() { try { return new JSONArray(prefs().getString("pinLibrary", "[]")); } catch (Throw...` | - |
| `static void save(JSONArray a) { prefs().edit().putString("pinLibrary", a.toString()).apply(); }` | - |
| `static String lastId() { return prefs().getString("pinActive", ""); }` | - |
| `static void setLastId(String id) { prefs().edit().putString("pinActive", id == null ? "" : id).apply(); }` | - |
| `static File pinImage() { String p = N.call("pinImagePath"); return p == null ? null : new File(p); }` | - |
| `static File dir() { File f = pinImage(); return f == null ? null : new File(f.getParentFile(), "pins"); }` | - |
| `static File file(String id) { File d = dir(); return d == null ? null : new File(d, id + ".png"); }` | - |
| `static File srcFile(String id) { File d = dir(); return d == null ? null : new File(d, id + "_src.png"); }` | - |
| `static List<JSONObject> presets()` | - |
| `static JSONObject entry(String id)` | - |
| `static String activeId() { return Config.b("pinImage", false) && entry(lastId()) != null ? lastId() : ""; }` | - |
| `static byte[] readAll(File f)` | - |
| `static boolean writeAll(File f, byte[] data)` | - |
| `static synchronized File ensureFile(String id)` | The entry's picture in the game's layout; a preset is converted on first use (a second or two: not on the UI thread). null if it can't be... |
| `static String use(String id)` | Puts an entry on the pins ("" or null: the game's own pins). |
| `static String useLast() { return use(entry(lastId()) != null ? lastId() : null); }` | - |
| `static String activeName() { JSONObject e = entry(activeId()); return e != null ? e.optString("name") : nul...` | - |
| `static void migrate()` | 1.6.8: the picture you had becomes the first entry of the library ("My pin"). |
| `static void addPicked(final byte[] imageBytes, final Oil.Cb done)` | From the picker: convert (off the UI thread), save, add, put on the pins. |
| `Spin(Context c, TextView note)` | - |
| `void stop() { running = false; }` | - |
| `void show(final File f, final byte[] png)` | - |
| `private void loop()` | - |
| `public static void show(Activity a)` | - |
| `static void closed()` | - |
| `static void hide()` | - |
| `static void select(String id)` | Shows a pin in the preview (it isn't used until "Use this pin"). |
| `static void reload()` | - |
| `static Bitmap thumbFor(final JSONObject e, final ImageView into)` | - |
| `static View row(final JSONObject e)` | - |
| `static void moreMenu(final JSONObject e)` | - |
| `static void rename(final JSONObject e)` | - |
| `static void share(final JSONObject e)` | - |
| `static void confirmDelete(final JSONObject e)` | - |
| `static void remove(JSONObject e)` | - |

#### `android/java/com/bowlingplus/Privacy.java` (13)

| Function | What it does |
|---|---|
| `private Privacy() {}` | - |
| `static void start()` | - |
| `public void run()` | - |
| `static void doTick()` | - |
| `static List<View> roots()` | Every window of the app: the activities we've seen (the page is its own activity, MRGSWebViewActivity) plus, when Android allows reading... |
| `static void collect(View v, List<WebView> out)` | - |
| `static void probe(final WebView w)` | - |
| `static boolean isMrgs(WebView w)` | MRGS's own activity (MRGSWebViewActivity) or an MRGS view somewhere above the web view. |
| `static void conceal(WebView w)` | - |
| `static void reveal(WebView w)` | - |
| `static boolean gBFSafe() { return false; }   // the native side gates its own actions; we just hide/press` | - |
| `static void pushStatus()` | - |
| `static String unquote(String s)` | - |

#### `android/java/com/bowlingplus/Qr.java` (3)

| Function | What it does |
|---|---|
| `private Qr() {}` | - |
| `static Bitmap encode(String text, int size)` | - |
| `static String decode(Bitmap bmp)` | - |

#### `android/java/com/bowlingplus/RackDial.java` (11)

| Function | What it does |
|---|---|
| `private RackDial() {}` | - |
| `static void start()` | Starts the quarter-second look (from BP, with the oil tab). |
| `private static void ask(final String cmd, final String arg)` | A step or a position asked for, then the state it gives back shown. |
| `private static void hide() { if (box != null && box.getParent() != null) ((ViewGroup) box.getParent()).remo...` | - |
| `static void touchDown(float x, float y)` | A finger down at (x, y) (window pixels, UI thread): anywhere but the dial, the overlay goes at once. |
| `static void touchUp()` | All fingers up: it may come back after half a second (if the game is still at the rack). |
| `private static void update(JSONObject st)` | - |
| `private static void release(JSONObject st)` | - |
| `private static void build(Activity a)` | - |
| `Dial(Context c) { super(c); }` | - |
| `private static float notch(int k) { return -150f + k * (300f / 9f); }` | notch k's angle (degrees, 0 up, clockwise): -150 to +150 |

#### `android/java/com/bowlingplus/TestBridge.java` (5)

| Function | What it does |
|---|---|
| `static boolean onEmulator()` | - |
| `static void start(Activity act)` | - |
| `private static android.view.View findText(android.view.View v, String t)` | The last-added (top-most) shown button or label under v whose text has t (BowlingPlus's own views; the game draws its own). |
| `private static android.view.View findAnyText(android.view.View v, String t)` | The first shown text view under v (in drawing order) whose text has t, clickable or not. |
| `private static void print(String cmd, String text)` | logcat keeps a line to about 4 KB: the answer in pieces, line by line. |

#### `android/java/com/bowlingplus/UiKit.java` (39)

| Function | What it does |
|---|---|
| `static int accent(float a) { return Color.argb((int) (a * 255), 0, 172, 237); }` | - |
| `static Typeface font(int weight) {             // 400, 500 or 600` | 400, 500 or 600 |
| `private UiKit() {}` | - |
| `static int dim(float a) { return Color.argb((int) (a * 255), 255, 255, 255); }` | - |
| `static int dp(Context c, float v) { return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP...` | - |
| `static FrameLayout content(Activity act) { return act == null ? null : act.findViewById(android.R.id.conten...` | - |
| `static GradientDrawable round(int color, float radius, Context c)` | - |
| `static GradientDrawable roundStroke(int color, float radius, int strokeColor, float strokeW, Context c)` | - |
| `static TextView label(Context c, String text, float sp, int color, boolean bold)` | - |
| `static Switch sw(Context c, boolean on)` | - |
| `static Button button(Context c, String title, boolean filled, boolean small)` | - |
| `static void setFilled(Context c, Button b, boolean filled)` | A pill switched between filled (the current choice) and outlined. |
| `static LinearLayout row(Context c, boolean horizontal)` | - |
| `static LinearLayout.LayoutParams lp(int w, int h) { return new LinearLayout.LayoutParams(w, h); }` | - |
| `static LinearLayout.LayoutParams lpWeight(float weight)` | - |
| `static EditText field(Context c, String hint)` | - |
| `static ImageView image(Context c, byte[] png, float size)` | - |
| `static boolean overlayOpen() { return overlayCount > 0; }` | - |
| `private static void overlayChanged(int delta)` | - |
| `Overlay(Context c)` | - |
| `static FrameLayout overlay(Activity act, final OnDismiss onOutside)` | - |
| `static boolean presentOpen(Activity act)` | One of our cards (a sheet, a question, the drill screen) is up over the game. |
| `static FrameLayout present(Activity act, LinearLayout content, int gravity, int maxWidthDp, OnDismiss onOut...` | - |
| `static ScrollView cardScroll(Activity act, LinearLayout content, int gravity, int maxWidthDp)` | - |
| `private static ScrollView wrapMaxHeight(final LinearLayout card, final int maxH)` | card whose height is capped (so a long menu scrolls) |
| `Sheet(Activity a, LinearLayout c) { act = a; col = c; }` | - |
| `void close()` | - |
| `Button add(String title, boolean filled, Runnable r)` | a pill that closes the sheet, then runs what it does |
| `Button cancel(String title)` | - |
| `void show(int gravity)` | - |
| `static LinearLayout.LayoutParams gap(Context c, int topDp)` | - |
| `static Button cancelPill(Context c, String title)` | - |
| `static Sheet sheet(Activity a, String title, String subtitle)` | - |
| `static void choices(Activity a, String title, String subtitle, String[] titles, int current, IntPick picked)` | a list of choices, the current one (or none: -1) filled and ticked |
| `static void pick(Activity a, String title, String subtitle, String[] titles, String[] subs, boolean[] on, i...` | pick up to max of a list (a rack's balls): each a pill that fills when picked, its dim line under its title; Save hands back the picked i... |
| `static void confirm(Activity a, String title, String message, String action, Runnable done)` | a question and its one action (a filled pill) and Cancel; with no action title, a message and OK |
| `static void ask(Activity a, String title, String subtitle, String[] labels, String[] values, String[] hints...` | a few boxes to type in (at the top, the keyboard below); the action hands back what's in them, Cancel nothing |
| `static void toast(Activity act, String text)` | - |
| `static void openUrl(Activity act, String url)` | - |

### Host tools and checks (`tools/`)

#### `tools/codemap/gen.py` (14)

| Function | What it does |
|---|---|
| `def read(rel)` | - |
| `def first_sentence(text)` | - |
| `def comment_above(lines, i)` | The comment block right above line i (// lines, or a /* */ block), as text. |
| `def trailing_comment(line)` | - |
| `def body_end(lines, i)` | Index of the line holding the closing brace of the block opened on (or after) line i. |
| `def section_at(lines, i, current)` | A section banner starting on line i ('// ---- Title ----', or a '// -----' rule with the title on the next line). |
| `def functions(rel)` | [(name, signature, description, first line, last line, section)] for a source file. |
| `def source_files()` | - |
| `def py_functions(rel)` | - |
| `def settings()` | - |
| `def ticks(all_funcs)` | [(tick, file, callers)]: every *Tick function and the functions (same platform) whose body calls it. |
| `def generate()` | - |
| `def public_bf_names()` | - |
| `def main()` | - |

#### `tools/tests/common.py` (4)

| Function | What it does |
|---|---|
| `def read(path)` | A file's text; src/Game.mm and android/native/Game.cpp with their shared code (src/shared/*.inc) put back in |
| `def region(src, start, end)` | The text from the line holding `start` up to (not including) `end`. |
| `def function(src, head)` | A whole function (from `head`, e.g. 'static float LoftVz(', to its closing brace). |
| `def build_and_run(cpp_text, name, here)` | - |

<!-- END GENERATED -->
