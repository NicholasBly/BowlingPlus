#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import "BFShared.h"
#include "PinSoundCfg.h"
#import "BPConfigStore.h"
#include "Trajectory.h"
#include <math.h>

BFConfig gBF = { true, 1.0f, false, BF_ALL_PINS, false, false, false, true, true, true, false, false, false, -1.0f, false, 1.0f, false };
BFStatus gBFStatus = { false, false, -1, -1 };
bool gBFSafeMode = false;

static NSString *const kGuardKey = @"BowlingPlus.startGuard";

void BFMarkHealthy(void) {
    [[NSUserDefaults standardUserDefaults] setInteger:0 forKey:kGuardKey];
    BFLog(@"game started fine - crash guard reset");
}

void BFExitSafeMode(void) {
    gBFSafeMode = false;
    [[NSUserDefaults standardUserDefaults] setInteger:0 forKey:kGuardKey];
    BFLog(@"safe mode turned off from the menu");
}

void BFLog(NSString *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    NSString *s = [[NSString alloc] initWithFormat:fmt arguments:ap];
    va_end(ap);
    NSLog(@"[BowlingPlus] %@", s);
    BFLogEvent(@"bf", s);
}

static NSString *const kCfgKey = @"BowlingPlus.config.v1";
BPCfgState gBFCfg;

// Library/Application Support/BowlingPlus: BowlingPlus's own files. Up to 1.7.6 every setting lived only in
// NSUserDefaults, the store the game's Unity PlayerPrefs and the Facebook SDK share (PlayerPrefs.DeleteAll clears
// the whole store), and nothing stopped a save before the load: one launch that couldn't read them (in the background,
// or before the phone's first unlock) followed by an automatic save put every setting back to its default.
NSString *BFFilesDir(void) {
    static NSString *dir;
    if (!dir) {
        NSURL *u = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
        dir = [u.path stringByAppendingPathComponent:@"BowlingPlus"];
        [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    }
    return dir;
}

Str BFDataDir(void) { return StrOf(BFFilesDir()); }   // the same folder, for the shared game code (src/shared)

// Writes a plist-type object (dictionary / array) as JSON, atomically, readable after the first unlock.
bool BFWriteJsonFile(NSString *name, id obj) {
    if (!obj || ![NSJSONSerialization isValidJSONObject:obj]) return false;
    NSData *d = [NSJSONSerialization dataWithJSONObject:obj options:0 error:nil];
    return d && [d writeToFile:[BFFilesDir() stringByAppendingPathComponent:name]
                       options:NSDataWritingAtomic | NSDataWritingFileProtectionCompleteUntilFirstUserAuthentication error:nil];
}

id BFReadJsonFile(NSString *name) {
    NSData *d = [NSData dataWithContentsOfFile:[BFFilesDir() stringByAppendingPathComponent:name]];
    return d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
}

// One place the settings might be: BPCFG_MISSING / UNREADABLE / BAD / GOOD (BPConfigStore.h), and the settings.
static int CfgCandidate(NSString *path, NSDictionary **out, NSData **raw) {
    BOOL dir = NO;
    if (![[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&dir]) return BPCFG_MISSING;
    NSData *d = dir ? nil : [NSData dataWithContentsOfFile:path options:0 error:nil];
    if (!d) return BPCFG_UNREADABLE;           // there, but locked or unreadable
    id j = [NSJSONSerialization JSONObjectWithData:d options:0 error:nil];
    if (![j isKindOfClass:[NSDictionary class]]) return BPCFG_BAD;
    *out = j;
    *raw = d;
    return BPCFG_GOOD;
}

// Loads the settings (BPConfigStore.h has the rules): config.json, else config.bak.json (the last file that loaded
// fine), else the NSUserDefaults key 1.7.6 and older used. Settings that are there but can't be read are not
// loaded, and then nothing is saved over them.
void BFLoadConfig(void) {
    gBF.loftHud = true;
    gBF.oilRings = true;
    gBF.quickItems = 31;   // BP_QB_DEFAULT
    gBF.trajAlpha = 0.85f;
    gBF.trajWidth = BP_TRAJ_WIDTH_DEFAULT;
    gBF.trajLength = 1;
    gBF.replayNotch = true;
    gBF.ringerOff = true;
    gBF.pinSound = BP_PACK_REAL; gBF.ballPit = BP_BALLPIT_OURS; gBF.pinSoundVol = 1.0f; gBF.pinSoundRoom = 1.0f; gBF.pinSoundLanes = 1.0f;
    gBF.roRamps = gBF.roStools = gBF.roGates = true;
    NSString *file = [BFFilesDir() stringByAppendingPathComponent:@"config.json"];
    NSString *bak = [BFFilesDir() stringByAppendingPathComponent:@"config.bak.json"];
    NSDictionary *fd = nil, *bd = nil, *od = nil;
    NSData *fraw = nil, *braw = nil;
    int cf = CfgCandidate(file, &fd, &fraw), cb = CfgCandidate(bak, &bd, &braw);
    bool locked = ![UIApplication sharedApplication].protectedDataAvailable;
    od = [[NSUserDefaults standardUserDefaults] dictionaryForKey:kCfgKey]
        ?: [[NSUserDefaults standardUserDefaults] dictionaryForKey:@"BowlingFix.config.v1"];   // saved before the rename
    // NSUserDefaults reads as empty while the app's data is locked: then "nothing there" can't be trusted
    int co = [od isKindOfClass:[NSDictionary class]] ? BPCFG_GOOD : (locked ? BPCFG_UNREADABLE : BPCFG_MISSING);
    bool loaded = false;
    int src = BPCfgPick(cf, cb, co, &loaded);
    gBFCfg.source = src;
    gBFCfg.locked = !loaded;
    if (!loaded) {
        BFLog(@"settings: they're there but can't be read yet - not loaded, and nothing will be saved over them");
        return;
    }
    if (cf == BPCFG_BAD) {                      // kept aside for a look, and out of the way of the next save
        NSString *bad = [BFFilesDir() stringByAppendingPathComponent:@"config.bad.json"];
        [[NSFileManager defaultManager] removeItemAtPath:bad error:nil];
        [[NSFileManager defaultManager] moveItemAtPath:file toPath:bad error:nil];
        BFLog(@"settings: config.json didn't parse - kept as config.bad.json");
    }
    NSDictionary *d = src == BPCFG_FILE ? fd : src == BPCFG_BACKUP ? bd : src == BPCFG_OLD ? od : nil;
    gBFCfg.keys = (int)d.count;
    gBFCfg.loaded = true;
    if (src == BPCFG_FILE) [fraw writeToFile:bak options:NSDataWritingAtomic error:nil];   // the last good copy
    if (src != BPCFG_FILE && d) {
        BFLog(@"settings: loaded from the %@ - writing config.json", src == BPCFG_OLD ? @"old store (1.7.6 and older)" : @"backup");
        dispatch_async(dispatch_get_main_queue(), ^{ BFSaveConfig(); });   // after the values below are applied
    }
    if (![d isKindOfClass:[NSDictionary class]]) return;
    if (d[@"tex"])   gBF.textureFix  = [d[@"tex"] boolValue];
    if (d[@"speed"]) gBF.speedMult   = [d[@"speed"] floatValue];
    if (d[@"spin"])  gBF.spinMult    = [d[@"spin"] floatValue];
    if (d[@"menuHelp"]) gBF.menuHelp = [d[@"menuHelp"] boolValue];
    if (d[@"menuButton"]) gBF.menuButton = [d[@"menuButton"] boolValue];
    if (d[@"spare"]) gBF.spareMode   = [d[@"spare"] boolValue];
    if (d[@"mask"])  gBF.lastPinMask = (uint16_t)[d[@"mask"] unsignedIntValue];
    if (d[@"auto"])  gBF.spareAuto   = [d[@"auto"] boolValue];
    if (d[@"fps120"]) gBF.fps120     = [d[@"fps120"] boolValue];
    if (d[@"unstick"]) gBF.unstick   = [d[@"unstick"] boolValue];
    if (d[@"ipv4"])    gBF.gameIPv4  = [d[@"ipv4"] boolValue];
    if (d[@"oilMirror"]) gBF.oilMirrorFix = [d[@"oilMirror"] boolValue];
    if (d[@"oilBreak"])  gBF.oilBreakdown = [d[@"oilBreak"] boolValue];
    if (d[@"oilInvis"])  gBF.oilInvisible = [d[@"oilInvis"] boolValue];
    if (d[@"oilThick2"]) gBF.oilThickness = [d[@"oilThick2"] boolValue];   // new name: 1.4.1's default-on is dropped
    if (d[@"oilHue"])    gBF.oilHue = [d[@"oilHue"] floatValue];
    if (d[@"pinImage"])  gBF.pinImage = [d[@"pinImage"] boolValue];
    if (d[@"bgImage"])   gBF.bgImage = [d[@"bgImage"] boolValue];
    if (d[@"bgTitle"])   gBF.bgTitle = [d[@"bgTitle"] boolValue];
    if (d[@"pinPhys"])   gBF.pinPhys = [d[@"pinPhys"] boolValue];
    if (d[@"pinFric"])   gBF.pinFric = [d[@"pinFric"] floatValue];
    // 1.7.0-1.7.4 stored 0.25 for "recommended"; since 1.7.5 0 means recommended (0.40, or 0.25 with the double rate)
    if (!d[@"pinFricV2"] && fabsf(gBF.pinFric - 0.25f) < 0.001f) gBF.pinFric = 0;
    if (d[@"pinRate2x"]) gBF.pinRate2x = [d[@"pinRate2x"] boolValue];
    if (d[@"oilShowOrig"]) gBF.oilShowOrig = [d[@"oilShowOrig"] intValue];
    if (d[@"noTap9"])    gBF.noTap9 = [d[@"noTap9"] boolValue];
    if (d[@"hideBallStats"]) gBF.hideBallStats = [d[@"hideBallStats"] boolValue];
    if (d[@"loftHud"])   gBF.loftHud = [d[@"loftHud"] boolValue];
    if (d[@"loftFt"])    gBF.loftFt = [d[@"loftFt"] floatValue];
    if (d[@"arsSort"])   gBF.arsSort = [d[@"arsSort"] intValue];
    if (d[@"arsDesc"])   gBF.arsDesc = [d[@"arsDesc"] boolValue];
    if (d[@"rampsMode"]) gBF.rampsMode = [d[@"rampsMode"] boolValue];
    if (d[@"rampsBest"]) gBF.rampsBest = [d[@"rampsBest"] intValue];
    if (d[@"roRamps"])  gBF.roRamps = [d[@"roRamps"] boolValue];
    if (d[@"roStools"]) gBF.roStools = [d[@"roStools"] boolValue];
    if (d[@"roGates"])  gBF.roGates = [d[@"roGates"] boolValue];
    if (d[@"loftSwipe"]) gBF.loftSwipe = [d[@"loftSwipe"] boolValue];
    if (d[@"oilReal"])  gBF.oilReal = [d[@"oilReal"] boolValue];
    if (d[@"oilWearX"]) gBF.oilWearX = [d[@"oilWearX"] intValue];
    if (d[@"keepOil"])  gBF.keepOil = [d[@"keepOil"] boolValue];
    if (d[@"oilRings"]) gBF.oilRings = [d[@"oilRings"] boolValue];
    if (d[@"wipeAuto"]) gBF.wipeAuto = [d[@"wipeAuto"] boolValue];
    if (d[@"quickItems"]) gBF.quickItems = [d[@"quickItems"] intValue];
    if (d[@"menuTab"]) gBF.menuTab = [d[@"menuTab"] intValue];
    if (d[@"trajCustom"]) gBF.trajCustom = [d[@"trajCustom"] boolValue];
    if (d[@"trajColor"]) gBF.trajColor = [d[@"trajColor"] intValue];
    if (d[@"trajAlpha"]) gBF.trajAlpha = [d[@"trajAlpha"] floatValue];
    if (d[@"trajWidth"]) gBF.trajWidth = [d[@"trajWidth"] floatValue];
    if (d[@"trajFade"]) gBF.trajFade = [d[@"trajFade"] boolValue];
    if (d[@"trajLength"]) gBF.trajLength = [d[@"trajLength"] floatValue];
    if (d[@"replayNotch"]) gBF.replayNotch = [d[@"replayNotch"] boolValue];
    if (d[@"keepBoard"]) gBF.keepBoard = [d[@"keepBoard"] boolValue];
    if (d[@"camStill"]) gBF.camStill = [d[@"camStill"] boolValue];
    if (d[@"autoAdvance"]) gBF.autoAdvance = [d[@"autoAdvance"] boolValue];
    if (d[@"ringerOff"]) gBF.ringerOff = [d[@"ringerOff"] boolValue];
    if (d[@"pinSound"]) { gBF.pinSound = [d[@"pinSound"] intValue]; BPPinSoundMigrate(&gBF.pinSound, [d[@"pinSoundV"] intValue]); }   // (the first 1.8.2 test builds' packs)
    if (d[@"ballPit"]) gBF.ballPit = [d[@"ballPit"] intValue];
    BPBallPitClamp(&gBF.ballPit);
    if (d[@"pinSoundVol"]) gBF.pinSoundVol = [d[@"pinSoundVol"] floatValue];
    if (d[@"pinSoundRoom"]) gBF.pinSoundRoom = [d[@"pinSoundRoom"] floatValue];
    if (d[@"pinSoundLanes"]) gBF.pinSoundLanes = [d[@"pinSoundLanes"] floatValue];
    BPPinSoundClamp(&gBF.pinSound, &gBF.pinSoundVol, &gBF.pinSoundRoom, &gBF.pinSoundLanes);
    if (d[@"privacyOK"]) gBF.privacyOK = [d[@"privacyOK"] boolValue];
    else if ([d[@"privacy"] boolValue]) gBF.privacyOK = true;     // auto-accept was on: you had accepted before
    if (isnan(gBF.speedMult) || gBF.speedMult < 1.f) gBF.speedMult = 1.f;
    if (gBF.speedMult > BF_MAX_SPEED) gBF.speedMult = BF_MAX_SPEED;   // v1.0 allowed up to 500x
    if (isnan(gBF.spinMult) || gBF.spinMult <= 0) gBF.spinMult = 1.f;
    if (gBF.spinMult < BF_MIN_SPIN) gBF.spinMult = BF_MIN_SPIN;
    if (gBF.spinMult > BF_MAX_SPIN) gBF.spinMult = BF_MAX_SPIN;
    gBF.lastPinMask &= BF_ALL_PINS;
    if (!gBF.lastPinMask) gBF.lastPinMask = BF_ALL_PINS;
    if (isnan(gBF.loftFt) || gBF.loftFt < 0) gBF.loftFt = 0;
    if (gBF.loftFt > BF_MAX_LOFT) gBF.loftFt = BF_MAX_LOFT;
    if (gBF.arsSort < 0 || gBF.arsSort > 6) gBF.arsSort = 0;
    if (gBF.oilWearX < 0 || gBF.oilWearX > 2) gBF.oilWearX = 0;
    gBF.quickItems &= 63;
    if (gBF.menuTab < 0 || gBF.menuTab > 3) gBF.menuTab = 0;
    BPTrajClampCfg(&gBF.trajColor, &gBF.trajAlpha, &gBF.trajWidth, &gBF.trajLength);
}

void BFSaveConfig(void) {
    if (!BPCfgMaySave(gBFCfg)) {
        if (gBFCfg.early == 1) BFLog(@"settings: a save before the settings were loaded - skipped (nothing saved over them)");
        return;
    }
    NSDictionary *d = @{ @"tex": @(gBF.textureFix), @"speed": @(gBF.speedMult), @"spin": @(gBF.spinMult), @"menuHelp": @(gBF.menuHelp), @"menuButton": @(gBF.menuButton),
                         @"spare": @(gBF.spareMode), @"mask": @(gBF.lastPinMask),
                         @"auto": @(gBF.spareAuto),
                         @"fps120": @(gBF.fps120), @"privacyOK": @(gBF.privacyOK),
                         @"unstick": @(gBF.unstick), @"ipv4": @(gBF.gameIPv4),
                         @"oilMirror": @(gBF.oilMirrorFix), @"oilBreak": @(gBF.oilBreakdown), @"oilInvis": @(gBF.oilInvisible), @"oilThick2": @(gBF.oilThickness), @"oilHue": @(gBF.oilHue), @"pinImage": @(gBF.pinImage), @"bgImage": @(gBF.bgImage), @"bgTitle": @(gBF.bgTitle), @"pinPhys": @(gBF.pinPhys), @"pinFric": @(gBF.pinFric), @"pinRate2x": @(gBF.pinRate2x), @"oilShowOrig": @(gBF.oilShowOrig), @"noTap9": @(gBF.noTap9),
                         @"hideBallStats": @(gBF.hideBallStats), @"loftHud": @(gBF.loftHud), @"loftFt": @(gBF.loftFt), @"arsSort": @(gBF.arsSort), @"arsDesc": @(gBF.arsDesc), @"rampsMode": @(gBF.rampsMode), @"rampsBest": @(gBF.rampsBest), @"roRamps": @(gBF.roRamps), @"roStools": @(gBF.roStools), @"roGates": @(gBF.roGates), @"loftSwipe": @(gBF.loftSwipe),
                         @"oilReal": @(gBF.oilReal), @"oilWearX": @(gBF.oilWearX), @"keepOil": @(gBF.keepOil), @"oilRings": @(gBF.oilRings), @"wipeAuto": @(gBF.wipeAuto),
                         @"quickItems": @(gBF.quickItems), @"menuTab": @(gBF.menuTab),
                         @"trajCustom": @(gBF.trajCustom), @"trajColor": @(gBF.trajColor), @"trajAlpha": @(gBF.trajAlpha), @"trajWidth": @(gBF.trajWidth), @"trajFade": @(gBF.trajFade), @"trajLength": @(gBF.trajLength), @"replayNotch": @(gBF.replayNotch), @"keepBoard": @(gBF.keepBoard), @"camStill": @(gBF.camStill), @"autoAdvance": @(gBF.autoAdvance), @"ringerOff": @(gBF.ringerOff), @"pinSound": @(gBF.pinSound), @"pinSoundV": @(BP_PINSOUND_VERSION), @"ballPit": @(gBF.ballPit), @"pinSoundVol": @(gBF.pinSoundVol), @"pinSoundRoom": @(gBF.pinSoundRoom), @"pinSoundLanes": @(gBF.pinSoundLanes), @"pinFricV2": @1 };
    [[NSUserDefaults standardUserDefaults] setObject:d forKey:kCfgKey];   // kept too, so 1.7.6 and older still read them
    if (BFWriteJsonFile(@"config.json", d)) gBFCfg.saves++;
    else gBFCfg.writeFails++;
}

// Runs once per screen refresh on the main thread - the same thread Unity uses on
// iOS, so it's safe to talk to the game between its frames.
@interface BFTicker : NSObject
- (void)tick:(CADisplayLink *)link;
@end
@implementation BFTicker
- (void)tick:(CADisplayLink *)link { BFEngineTick(); }
@end

static BFTicker *sTicker;
static CADisplayLink *sLink;

static void BFEngineStart(void) {
    if (sLink) return;
    // Only once the app is in front and its data can be read: iOS can start the app in the background (a
    // notification, a prewarm) or before the phone's first unlock, when the settings can't be read yet.
    UIApplication *app = [UIApplication sharedApplication];
    if (app.applicationState == UIApplicationStateBackground || !app.protectedDataAvailable) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            BFLog(@"waiting to start: the app is %@ and its data is %@", app.applicationState == UIApplicationStateBackground ? @"in the background" : @"in front",
                  app.protectedDataAvailable ? @"readable" : @"locked");
        }
        return;                                    // did-become-active / protected-data-available try again
    }
    BFLoadConfig();
    BFSavedDataCheck();      // was the game's saved data emptied since last time? (the Facebook sign-outs)
    BFRingerStart();         // the game's sound with the ringer off (RingerSound.mm)
    // Crash guard: count launches that crashed before the game finished starting. After 2 in a row, BowlingPlus
    // stays out of the way so the game still works (the shake menu can turn it back on).
    NSUserDefaults *ud = [NSUserDefaults standardUserDefaults];
    NSInteger unfinished = [ud integerForKey:kGuardKey];
    if (unfinished >= 2) {
        gBFSafeMode = true;
        BFLog(@"SAFE MODE: the last %ld launches didn't finish starting, so BowlingPlus is paused", (long)unfinished);
    }
    [ud setInteger:unfinished + 1 forKey:kGuardKey];
    // A launch still running after 60 s didn't crash, even if the game is stuck loading (for example its
    // server can't be reached): that must not pause BowlingPlus, whose "Fix connection" helps exactly then.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(60 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        if ([[NSUserDefaults standardUserDefaults] integerForKey:kGuardKey] > 0) {
            [[NSUserDefaults standardUserDefaults] setInteger:0 forKey:kGuardKey];
            BFLog(@"still running after 60 s (no crash) - crash guard reset");
        }
    });
    sTicker = [BFTicker new];
    sLink = [CADisplayLink displayLinkWithTarget:sTicker selector:@selector(tick:)];
    sLink.preferredFramesPerSecond = 60;   // our checks never need more than 60 per second
    [sLink addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    BFShakeStart();
    BFMenuButtonStart();
    if (!gBFSafeMode) {
        BFPrivacyStart();
        BFPinTapInstall();
        BFOilUIStart();
        BFNetMonitorStart();   // network changes into the log (event-driven); the connection test runs only from the menu, as on Android
    }
    BFLog(@"v%@ started - shake the phone to open the menu", BF_VERSION);
}

void BFStart(void) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        BFSavedDataEarly();    // the game's saved data before the game can touch it (SavedDataWatch.mm)
        BFLogCaptureStart();   // record the game's console output from the very start
        BFDnsHookStart();      // before the game's first server lookup
        // runs as soon as the app's main loop starts
        dispatch_async(dispatch_get_main_queue(), ^{
            [[NSNotificationCenter defaultCenter] addObserverForName:UIApplicationDidBecomeActiveNotification
                                                              object:nil
                                                               queue:[NSOperationQueue mainQueue]
                                                          usingBlock:^(NSNotification *note) { BFEngineStart(); }];
            [[NSNotificationCenter defaultCenter] addObserverForName:UIApplicationProtectedDataDidBecomeAvailable
                                                              object:nil
                                                               queue:[NSOperationQueue mainQueue]
                                                          usingBlock:^(NSNotification *note) { BFEngineStart(); }];
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(4 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
                BFEngineStart();
            });
        });
    });
}
