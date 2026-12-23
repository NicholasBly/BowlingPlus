#pragma once
#import <Foundation/Foundation.h>
#include <stdint.h>
#include <stdbool.h>

#define BF_ALL_PINS ((uint16_t)0x3FF)
#define BF_VERSION_C "2.0.4"          // the version (also in control, android BFShared.h, BF.java, CHANGELOG.md, README.md)
#define BF_VERSION @BF_VERSION_C
#define BF_PLATFORM_VERSION "ios"
#define BF_MAX_SPEED 5.0f
#define BF_MAX_SPIN 17.0f          // 17 x the game's 600 rpm cap ~ 10,000 rpm
#define BF_MIN_SPIN (100.0f / 600.0f)   // typed RPM can slow the spin down to 100 rpm (src/SpinInput.h)
#define BF_MAX_LOFT 16             // loft slider top, in feet

// Settings (saved in NSUserDefaults)
typedef struct {
    bool     textureFix;   // Match Up BP / Pearl skin fix (looks only, works everywhere)
    float    speedMult;    // ball speed multiplier 1...5 (Practice only)
    bool     spareMode;    // pick pins at the start of each frame (Practice only)
    uint16_t lastPinMask;  // bit i set = pin (i+1) standing
    bool     spareAuto;    // rack lastPinMask every frame without asking
    bool     fps120;       // 120 FPS mode (needs CADisableMinimumFrameDurationOnPhone in Info.plist)
    bool     privacyOK;    // you accepted the My.Games privacy page once: it's pressed for you, out of sight, from now on
    bool     unstick;      // time limits for loading waits / spinners that can hang forever
    bool     gameIPv4;     // resolve the game's servers to IPv4 only (their IPv6 doesn't answer)
    bool     oilMirrorFix; // draw the oil on the side the physics uses (fixes mirrored carrydown)
    bool     oilBreakdown; // redraw the lane oil after every shot (practice)
    bool     oilInvisible; // hide the oil + random unlocked built-in pattern every game (practice)
    bool     oilThickness; // lane oil colors show thickness (display only)
    float    oilHue;       // oil color hue 0-1 for the lane, -1 = the game's own
    bool     pinImage;     // pins use the player's own image (looks only)
    float    spinMult;     // ball spin (RPM) multiplier 1...17 (Practice only)
    bool     menuHelp;     // show every description in the shake menu (off: they stay hidden)
    bool     menuButton;   // show a draggable on-screen button to open the menu, as well as shake
    // (new fields go last: the initializers in Engine.mm / Engine.cpp are positional)
    bool     bgImage;      // the alley background uses the player's own picture (looks only)
    bool     bgTitle;      // ...and the room's name stays on it
    bool     pinPhys;      // realistic pin physics (Practice): pin collider friction, ball continuous collision
    float    pinFric;      // ...the pins' friction (0 = recommended: 0.35, or 0.25 with pinRate2x; see Game PinFriction)
    bool     pinRate2x;    // ...and physics twice as often (experimental: writes the engine's fixed step)
    int      oilShowOrig;  // the game's SHOW_OIL_PATTERN while invisible oil keeps it at 0 in memory (0: not changed)
    bool     noTap9;       // game mode: 9-pin no-tap (9 or more on a full rack is a strike; Practice)
    bool     hideBallStats; // hide the ball stats, in your hand and on the ball rack (looks only, everywhere)
    bool     loftHud;      // Practice: the loft slider while you hold the ball (on by default, set in BFLoadConfig)
    float    loftFt;       // ...loft in feet, 0 = the game's own release (0...BF_MAX_LOFT)
    int      arsSort;      // Arsenal order: 0 the game's, 1 name, 2 power, 3 hook, 4 length, 5 RPM, 6 condition
    bool     arsDesc;      // ...high to low (Z to A for names)
    bool     rampsMode;    // game mode: ramps & obstacles (Practice)
    int      rampsBest;    // ...the best game played in it
    bool     roRamps, roStools, roGates;   // ...which obstacles it uses (all on by default, set in BFLoadConfig)
    bool     loftSwipe;    // ...the LOFT slider hides at the right edge until swiped in
    bool     rackDial;     // 2.0.1: the rack presets' dial at the rack (the Quick bar's RACKS toggle; off by default)
    bool     oilReal;      // Practice: realistic oil (src/OilWear.h): the ball wears the lane by its cover, speed and revs
    int      oilWearX;     // ...wear speed: 0 Real (x1), 1 Faster (x2), 2 Fastest (x4)
    bool     keepOil;      // Practice: don't re-oil: a new game keeps the worn lane until you change patterns or re-oil
    bool     oilRings;     // ...the oil the ball picks up shows as rings on it (on by default, set in BFLoadConfig)
    bool     wipeAuto;     // ...the ball is wiped after every throw
    int      quickItems;   // the Quick bar's buttons (src/QuickBar.h BP_QB_*; BP_QB_DEFAULT, set in BFLoadConfig)
    int      menuTab;      // the menu's last tab: 0 Play, 1 Oil, 2 Look, 3 Setup
    bool     trajCustom;   // custom trajectory line (src/Trajectory.h; looks only, everywhere)
    int      trajColor;    // ...its color (BP_TRAJ_*)
    float    trajAlpha;    // ...opacity 0.1-1 (0.85, set in BFLoadConfig)
    float    trajWidth;    // ...width, times the game's 0.05 (0.1-3; 0.25, set in BFLoadConfig)
    bool     trajFade;     // ...fades toward the pins
    float    trajLength;   // ...how much of the line shows, 0.25-1 (1, set in BFLoadConfig)
    bool     replayNotch;  // the replay's scoreboard and Select shot below a notch / Dynamic Island (on, set in BFLoadConfig)
    bool     keepBoard;    // 1.8.1: the next shot starts on the board you started this one from (Practice; src/ShotKeep.h)
    bool     camStill;     // 1.8.1: the camera stays where it was when the ball left your hand (looks only, everywhere)
    bool     autoAdvance;  // 1.8.1: skip the pinsetter after each shot (the game's own tap to skip; not in the tutorial)
    bool     ringerOff;    // iPhone: the game's sound plays with the ringer (silent) switch off (on, set in BFLoadConfig; Android: unused)
    bool     realCore;     // 1.8.2: every ball with known specs rolls with its real RG, differential and asymmetry (Practice; src/BallCores.h)
} BFConfig;

// Live game status for the menu
typedef struct {
    bool engineReady;      // IL2CPP found + game classes resolved
    bool offline;          // Practice (GameParams.gameMode == FUN)
    int  gameMode;
    int  location;
} BFStatus;

#ifdef __cplusplus
extern "C" {
#endif
extern BFConfig gBF;
extern BFStatus gBFStatus;
#ifdef __cplusplus
}
#include "BPConfigStore.h"
extern BPCfgState gBFCfg;   // where the settings came from, and whether saving is allowed yet (Engine.mm)
extern "C" {
#endif
extern bool gBFSafeMode;   // crash guard tripped: BowlingPlus stays out of the way

void BFMarkHealthy(void);   // the game reached the lane fine, reset the crash guard
void BFExitSafeMode(void);

void BFLog(NSString *fmt, ...) NS_FORMAT_FUNCTION(1, 2);
void BFStart(void);
void BFSavedDataEarly(void);     // SavedDataWatch.mm: at process start / once started
void BFSavedDataCheck(void);
void BFRingerStart(void);        // RingerSound.mm: game sound with the ringer off
void BFRingerApply(void);
void BFHandleShake(NSString *source);
void BFLoadConfig(void);
void BFSaveConfig(void);
NSString *BFFilesDir(void);                      // Library/Application Support/BowlingPlus (Engine.mm)
bool BFWriteJsonFile(NSString *name, id obj);     // ...a dictionary / array as JSON there, atomically
id BFReadJsonFile(NSString *name);                // ...and back (nil if it isn't there)

// Game.mm
void BFEngineTick(void);
void BFRequestSkipTutorial(void);   // runs the game's own TutorialManager.SkipTutorial() next frame
NSString *BFWriteBackup(void);      // Backup.mm: zip the app sandbox, returns the file path (or nil)

// Log.mm (diagnostics log; "Copy log" in the menu)
void BFLogEvent(NSString *source, NSString *msg);
NSString *BFLogText(void);
void BFLogCaptureStart(void);
void BFNetMonitorStart(void);
void BFNetTest(void);

// Game.mm - oil (practice)
@class UIColor, UIImage;
bool BFOilReady(void);
void BFOilShowColorPicker(void);                  // OilUI.mm
void BFPinImagePick(BOOL fromFiles, void (^done)(NSString *message));   // OilUI.mm
void BFPictureImagePick(void (^done)(NSString *message), void (^onImage)(UIImage *));   // OilUI.mm: a photo for the caller (custom balls)
void BFPinImageShareGuide(void);                  // OilUI.mm
void BFPinShowLibrary(void);                       // OilUI.mm: the pin library (presets, your pictures, 3D preview)
NSString *BFPinActiveName(void);                   // OilUI.mm: the pin picture on the pins (nil: the game's own)
NSString *BFPinUseLast(void);
NSData *BFGamePinPNG(void);                        // Game.mm: the game's current pin picture as PNG (main thread), nil if it can't                      // OilUI.mm: puts the last chosen picture back on (the menu switch)
void BFBgShowSheet(void);                          // OilUI.mm: the alley background sheet
NSString *BFBgStatus(void);
void BFOilApplyHue(void);                         // Game.mm: push gBF.oilHue to the lane now      // runs the game's Kegel engine
NSArray<UIColor *> *BFOilColors(int n, float *maxHeight);                       // the game's oil color gradient
NSArray<NSDictionary *> *BFOilCollection(void);   // OilCollection.mm: built-in BowlingPlus patterns
bool BFPracticeLobbyOpen(void);
bool BFRackBarVisible(void);                         // RackPresets.inc: Practice, at the rack, rack presets saved (the Quick bar's RACKS)
void BFRackDialToggle(void);                         // the RACKS toggle: the dial on / off (saved)
bool BFLoftHudVisible(void);                         // Game.mm: holding the ball in Practice with the loft slider on
int BFGameModeNow(void);                             // Game.mm: 0 normal, 1 invisible oil, 2 9-pin no-tap, 3 ramps & obstacles
void BFGameModeSelect(int mode);                     // Game.mm: sets it, saves, and restarts the game at frame 1 (next frames)
int BFRampsLastScore(void);                          // Game.mm: the last finished ramps game (-1: none yet)
void BFShowChoices(NSString *title, NSString *subtitle, NSArray<NSString *> *titles, NSInteger current, void (^picked)(NSInteger index));   // OilUI.mm: our own choice panel
void BFAskNumbers(NSString *title, NSString *subtitle, NSArray<NSString *> *labels, NSArray<NSString *> *values, void (^done)(NSArray<NSString *> *values));   // OilUI.mm: numbers to type
void BFShowFilterList(NSString *title, NSString *subtitle, NSArray<NSString *> *titles, NSString *filter, void (^picked)(NSInteger index));   // OilUI.mm: a long list with a box that narrows it
void BFConfirm(NSString *title, NSString *message, NSString *actionTitle, void (^action)(void));   // OilUI.mm: a question and its one action (no action title: a message and OK)
void BFAskText(NSString *title, NSString *subtitle, NSString *placeholder, NSString *value, NSString *actionTitle, void (^done)(NSString *text));   // OilUI.mm: one line to type
void BFShowDrill(int ballId, void (^done)(NSString *message));   // OilUI.mm: the drill screen for a library ball
void BFRackDialStart(void);   // RackDial.mm: the rack presets' dial at the rack (started with the oil tab)
void BFRackDialTouch(float x, float y);   // RackDial.mm: a finger down at (x, y) window points: off the dial, it goes at once
void BFRackDialTouchUp(void);             // ...all fingers up: it may come back half a second later
void BFMenuOpenRelease(const char *what); // Menu.mm: "mods <id>" (or "drill" / "rg <id>"): the Ball mods screen or RG panel for that ball
void BFShowPick(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items, NSInteger max, void (^done)(NSArray<NSNumber *> *picked));   // OilUI.mm: pick up to max

// OilUI.mm - custom oil pattern library
void BFOilUIStart(void);
void BFOilShowLibrary(void);

void BFOilBallText(char *out, size_t n);          // Game: the ball in your hand and its type (realistic oil), for the menu
void BFOilWearText(char *out, size_t n);          // Game: realistic oil / don't re-oil lines for Copy debug info
void BFOilBallCoverSet(int cover);                // Game: the ball in your hand: -1 its spec sheet, 0 reactive, 1 urethane, 2 plastic
void BFReoilNow(void);                            // Game: fresh oil on the lane (next safe moment)
void BFWipeBall(void);                            // Game: wipe the oil off the ball in your hand
int  BFLeftHand(void);                            // Game: the game's own left-hand setting (1 left, 0 right, -1 not read yet)
void BFRequestLeftHand(int left);                 // Game: set it (on the game's thread, saved, as the game's own switch does)
float BFOilBallLevel(void);                       // Game: how oily the ball in your hand is, 0..1 (any thread)
void BFTrajText(char *out, size_t n);             // Game: the 1.7.9 line for Copy debug info (trajectory line, replay notch)
void BFShotKeepText(char *out, size_t n);         // Game: the 1.8.1 line for Copy debug info (keep board, camera stays put)
void BFShotKeepTap(void);                         // Game: a tap on the screen (any thread; before BFPinTapAt), for tap to skip
uint16_t BFStandingMask(void);                    // Game: the pins standing now (game thread)

// Dns.mm
void BFDnsHookStart(void);
int BFDnsHookSlots(void);

// Privacy.mm
void BFPrivacyStart(void);
int BFPrivacyAcceptCount(void);
bool BFPrivacyPageVisible(void);

// pin layouts + the spare picker
bool BFPinTapAt(float u, float v);                  // Game.mm: a tap (0..1 of the screen, v up); true if it opened the picker
void BFApplySpareSelectionNow(uint16_t mask);       // Game.mm: re-rack these pins right now, for this shot only
void BFSpareDismissed(void);                        // Game.mm: the picker was closed with the X
void BFMenuShowPinPickerOneShot(uint16_t mask);     // Menu.mm: the picker without Auto (this shot only)
bool BFMenuPickerOneShot(void);
bool BFMenuVisible(void);
void BFPinTapInstall(void);                         // Menu.mm: listen for taps on the game's window
void BFApplySpareSelection(uint16_t mask);

// Menu.mm
void BFMenuToggle(void);
void BFMenuShowPinPicker(uint16_t mask);
void BFMenuHidePinPicker(void);
bool BFMenuPickerVisible(void);
void BFMenuSetSkipTutorialVisible(bool visible);
NSString *BFPinsText(uint16_t mask);   // e.g. "7-10"

// Shake.mm
void BFShakeStart(void);

// MenuButton.mm
void BFMenuButtonStart(void);
void BFMenuButtonRefresh(void);   // call after gBF.menuButton changes, and whenever the menu opens/closes
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
// BFLog with C text and std::string arguments, as on Android (the game code both platforms share is written this
// way): BFLog("lane %d, ball %s", lane, name). A C++ overload beside the Objective-C BFLog(@"...").
#include "Platform.h"
template <typename... A> inline void BFLog(const char *fmt, const A &...a) { Str s = Fmt(fmt, a...); BFLog(@"%s", s.c_str()); }

// Objective-C <-> the C++ types the shared game code uses (Bridge.mm)
// (a text with a byte that isn't UTF-8 is nil to iOS: then without that byte, not an empty text)
inline NSString *NS(const Str &s) { return [NSString stringWithUTF8String:s.c_str()] ?: [NSString stringWithUTF8String:StrCut(s, s.size()).c_str()] ?: @""; }
inline Str StrOf(NSString *s) { return s.UTF8String ?: ""; }
id NSOfJson(const Json &j);        // objects -> NSDictionary, arrays -> NSArray, float grids -> NSData, null -> nil
Json JsonOfNS(id obj);             // and back (NSNumber booleans stay booleans)
inline void BFLogEvent(const Str &source, const Str &msg) { BFLogEvent(NS(source), NS(msg)); }

// The game side: src/shared (and Game.mm for the platform parts). The same C++ declarations as android/native/BFShared.h.
Str BFDebugInfo(void);             // text for the "Copy debug info" button
Str BFFpsLine(void);               // status line under the 120 FPS switch
Str BFStatusLine(void);
Str BFBallLine(void);
Str BFArsenalLine(void);
// 1.8.2 custom balls (src/shared/CustomBalls.inc), the menu's side (any thread): the address to fetch for a product
// link, the fetched page read (JSON: ok, error, image, summary), the photo turned into the ball (RGBA, rows top to
// bottom; JSON: ok, error, id, summary), the library ([{id, name, line, ...}]) and removing a ball.
Str BFBallFetchUrl(const Str &link);
Str BFBallParse(const Str &url, const Str &body);
Str BFBallReadyMade(const Str &url);   // a ready-made ball with its own numbers: BFBallParse without the page ("" for other links)
Str BFBallWeights(const Str &reply);
Str BFPinToppleTest(const Str &ask);   // emulator trial: the real 4 pin toppled against the 2 (src/shared/PinPhysics.inc)
Str BFBallTestStoreRebuild(int holdSeconds);   // emulator trial: the game's store rebuilt without ours (as on a reconnect)   // the store's product search reply (BFBallParse's weightsUrl / weightsBody)
Str BFBallBuild(const uint8_t *rgba, int w, int h);
Str BFBallListJson(void);
void BFBallRemove(int id);
Str BFBallPresetsJson(void);                                   // ready-made balls: [{name, url}]
Str BFBallSetRg(int id, float rg, float diff);                // your RG / differential for a library ball: {ok, error, line}
Str BFBallBrandsJson(void);                                    // "Find a ball": [{brand, count, turntables}]
Str BFBallFindJson(const Str &brand, const Str &query);        // a brand's balls / a search: [{brand, name, url, turntable, checked}]
bool BFBallAddFrame(int index, int count, const uint8_t *rgba, int w, int h);   // a turntable frame of the page read last
Str BFBallUsePicture(int id, const uint8_t *rgba, int w, int h);            // your own picture for a library ball
void BFBallUseSitePicture(int id);                            // back to the website's picture
void BFBallSelect(int id);                                    // the ball in use (0: none)
Str BFBallStatus(void);                                       // a line about the ball in use (rack full...)
bool BFBallPreview(float angle, uint8_t *out, int w, int h);  // one frame of the menu's spinning ball in use
// The drill screen (CustomBalls.inc): a library ball's design under the game's grip, and its layout
Str BFBallDrillOpen(int id);                                   // JSON {ok, error, id, name, layout, hookDown, hookUp, line}
bool BFBallDrillRender(int side, uint8_t *out, int w, int h);  // side 0 the grip, 1 the other side (RGBA)
float BFBallDrillRadius(int w, int h);                          // the ball's radius in such a picture
void BFBallDrillDrag(int side, float dx, float dy, float R);    // a drag on a picture (dx right, dy down)
void BFBallDrillTwist(float degrees);                          // round the pin
Str BFBallDrillLayout(int layout);                             // the pin to pin down's spot (0) or pin up's (1): JSON state
Str BFBallDrillMovePin(bool pin);                              // drags move the pin (true) or the design: JSON state
Str BFBallDrillThumb(bool none);                               // no thumb hole (two-handed): JSON state
Str BFBallDrillState();                                        // JSON state as it is (after drags)
Str BFBallDrillSurface(int surface);                           // the surface (grit): 0 box, a grit, -1 polished: JSON state
Str BFRackStateJson();                                          // the rack overlay: shown, position, names (Your rack first), note
Str BFRackSelect(int pos);                                     // 0 your rack, n preset n: state JSON
Str BFRackStep(int dir);                                       // next (1) / previous (-1) round the dial: state JSON
Str BFRackListJson();                                          // the presets with their balls' names
Str BFRackChoicesJson();                                       // the picker: owned game balls, custom balls, slots
Str BFRackSaveCurrent(const Str &name);                        // the rack as it is as a new preset: list JSON
Str BFRackSet(int index, const Str &json);                     // a preset's name and balls (-1: new): list JSON
Str BFRackRename(int index, const Str &name);                  // list JSON
Str BFRackDelete(int index);                                   // list JSON
Str BFReleaseTapAt(float u, float v);                          // a tap (0..1, v up) on the release window's Ball mods copy: "mods id" / ""
Str BFReleaseStateJson();                                      // the release window for the platforms' own Drill / RG buttons (when the copies aren't there)
Str BFRackAddCustom(int id);                                   // Use with a preset on: added to it; its name ("" none on)
int BFRackHasCustom(int id);                                   // RackPresets.inc: on the rack preset that's on (1/0), -1 none on
Str BFRackRemoveCustom(int id);                                // ...off it again (the menu's "Remove from rack"); the rack's name
Str BFBallDrillReset();                                        // where every ball starts: JSON state
Str BFBallDrillSave();                                         // JSON {ok, error, line}
void BFBallDrillClose();
void BFSetArsenalQuery(const Str &query);         // "" = no search
Str BFPinImagePath(void);                         // Documents/BowlingPlus/pin_image.png
Str BFPinImageStatus(void);                       // what the pins show right now
Str BFBgImagePath(void);                          // Documents/BowlingPlus/bg_image.png (fitted to the wall, 2820:850)
Str BFPinPhysStatus(void);                        // first-ball counts with realistic pin physics on and off
Str BFOilStatusLine(void);
Json BFOilBuiltins(void);                         // [{index, name, feet, ml}]
Json BFOilCompute(int templateIndex, const Json *fwd, const Json *rev, int drop, bool exact, int feet, bool precise);   // fwd and rev null: the game's own pattern; exact: each step's own end distance
void BFOilSetCustom(const Json *pattern);         // the pattern library's active pattern (null: off)
Json BFOilBuiltinSpec(int index);                 // a game pattern's Kegel file as steps ({fwd, rev, drop, feet, ul, name}) or null
// What the shared code asks of iOS: Game.mm (and Engine.mm, Privacy.mm)
Str BFDataDir(void);                              // Engine.mm: BFFilesDir() as a C++ string
Str BFAppAssetList(void);                         // Game.mm: every asset bundle's .manifest lines
Str BFDeviceLine(void);                           // Game.mm: "iOS 17.2 | iPhone14,2"
int BFScreenMaxHz(void);                          // Game.mm: the screen's top refresh rate
bool BFOverlayVisible(void);                      // Game.mm: false (Android caps the game to 30 FPS behind its panels)
Str BFPrivacyDebug(void);                         // Privacy.mm: a line for Copy debug info
Str BFRingerLine(void);                           // RingerSound.mm: Copy debug info
Str BFSavedDataLine(void);                        // SavedDataWatch.mm: was the game's saved data emptied (Copy debug info)
#endif
