// The phone's own audio output for BowlingPlus's pin sounds (iOS, 1.8.2): an AVAudioEngine with one source node that
// asks the shared engine (BFPinSoundsRender, src/shared/PinSounds.inc) for sound on the audio thread. It plays in the
// game's own audio session, so the game's volume, the ringer setting (RingerSound.mm) and other apps' music behave as
// for the game.
// Keeping it going: iOS stops the engine on a call, an alarm or a route change (headphones), and after the app has been
// away the engine can say it's running while it no longer asks for sound (seen on an iPhone: silent pins and a silent
// "Hear a strike" after coming back). So the game's tick (BFAudioOutStart, every frame) watches the render calls: none
// for a second while the game is on screen counts as stopped, and it's started again; coming back to the app, an
// interruption ending and the engine's own "configuration changed" restart it too, and iOS resetting its media
// services makes a new engine. It's only started while the app is on screen (iOS refuses in the background, error
// 'what'). Until it plays again BFAudioOutRunning says no, so the game's own pin sounds come back meanwhile.
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>
#import "BFShared.h"

static AVAudioEngine *sEngine;
static AVAudioSourceNode *sNode;
static int sRate = 0, sStarts = 0, sFails = 0, sStops = 0, sStalls = 0, sRebuilds = 0, sFailsInRow = 0;
static volatile int sCallbacks = 0;
static int sSeenCallbacks = -1;
static double sTryAt = -10, sLastProgress = -10;
static volatile bool sRestart = false, sRebuild = false;
static NSString *sErr;
static float sMono[4096];   // (a one-channel output: the right half goes here)

static void Watch(void) {
    static bool once = false;
    if (once) return;
    once = true;
    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
    [nc addObserverForName:UIApplicationDidBecomeActiveNotification object:nil queue:nil usingBlock:^(NSNotification *n) { sRestart = true; }];
    [nc addObserverForName:AVAudioSessionInterruptionNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
        if ([n.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue] == AVAudioSessionInterruptionTypeEnded) sRestart = true;
    }];
    [nc addObserverForName:AVAudioSessionMediaServicesWereResetNotification object:nil queue:nil usingBlock:^(NSNotification *n) { sRebuild = true; }];
    [nc addObserverForName:AVAudioEngineConfigurationChangeNotification object:nil queue:nil usingBlock:^(NSNotification *n) { sRestart = true; }];
}

static void TearDown(void) {
    if (!sEngine) return;
    [sEngine stop];
    if (sNode) [sEngine detachNode:sNode];
    sNode = nil; sEngine = nil;
    sRebuilds++;
}

static bool Make(void) {
    if (sEngine) return true;
    Watch();
    sEngine = [AVAudioEngine new];
    AVAudioFormat *hw = [sEngine.outputNode outputFormatForBus:0];
    double rate = hw.sampleRate > 8000 ? hw.sampleRate : 48000;
    AVAudioFormat *fmt = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:rate channels:2];   // float, one buffer per channel
    if (!fmt) { sEngine = nil; sErr = @"no audio format"; return false; }
    int r = (int)rate;
    sNode = [[AVAudioSourceNode alloc] initWithFormat:fmt renderBlock:^OSStatus(BOOL *silence, const AudioTimeStamp *ts, AVAudioFrameCount frames, AudioBufferList *abl) {
        sCallbacks++;
        if (abl->mNumberBuffers < 1) return noErr;
        float *l = (float *)abl->mBuffers[0].mData;
        float *rr = abl->mNumberBuffers > 1 ? (float *)abl->mBuffers[1].mData : sMono;
        for (AVAudioFrameCount done = 0; done < frames;) {
            int n = (int)(frames - done); if (abl->mNumberBuffers < 2 && n > 4096) n = 4096;
            BFPinSoundsRender(l + done, abl->mNumberBuffers > 1 ? rr + done : sMono, n, r);
            done += n;
        }
        return noErr;
    }];
    [sEngine attachNode:sNode];
    [sEngine connect:sNode to:sEngine.mainMixerNode format:fmt];
    sRate = r;
    return true;
}

static bool OnScreen(void) { return [UIApplication sharedApplication].applicationState == UIApplicationStateActive; }

void BFAudioOutStart(void) {
    double now = BFNow();
    if (sCallbacks != sSeenCallbacks) { sSeenCallbacks = sCallbacks; sLastProgress = now; }
    if (!OnScreen()) return;   // (iOS won't start it in the background; the restart waits for the app to come back)
    if (sRebuild) { sRebuild = false; TearDown(); sTryAt = -10; }
    if (sRestart) { sRestart = false; if (sEngine.running) { [sEngine stop]; sStops++; } sTryAt = -10; }
    if (sEngine.running) {
        if (now - sLastProgress < 1.0) return;   // playing
        [sEngine stop]; sStalls++; sTryAt = -10;      // "running" but no sound asked for in a second: start it again
        if (sStalls <= 3) BFLog(@"pin sounds: audio out stopped asking for sound: starting it again");
    }
    if (now - sTryAt < 1) return;
    sTryAt = now;
    if (sFailsInRow >= 2) { TearDown(); sFailsInRow = 0; }   // (two refusals in a row: a new engine)
    if (!Make()) { sFails++; sFailsInRow++; return; }
    NSError *e = nil;
    [[AVAudioSession sharedInstance] setActive:YES error:nil];
    [sEngine prepare];
    if ([sEngine startAndReturnError:&e]) {
        sStarts++; sFailsInRow = 0; sLastProgress = now;   // (a moment's grace for the first render call)
        if (sStarts == 1) BFLog(@"pin sounds: audio out started (%d Hz)", sRate);
    } else {
        sFails++; sFailsInRow++; sErr = e.localizedDescription;
        if (sFails <= 3) BFLog(@"pin sounds: audio out didn't start: %@", sErr);
    }
}

void BFAudioOutStop(void) {
    if (sEngine.running) { [sEngine pause]; sStops++; }
}

// Playing: the engine runs and has asked for sound within the last 0.75 s
bool BFAudioOutRunning(void) { return sEngine && sEngine.running && BFNow() - sLastProgress < 0.75; }

Str BFAudioOutLine(void) {
    double quiet = BFNow() - sLastProgress;
    return Fmt("audio out: %s %d Hz, started %d, stopped %d, stalled %d, new engines %d, failed %d%s%s, callbacks %d (last %.1f s ago)",
               BFAudioOutRunning() ? "running" : sEngine.running ? "running but silent" : sEngine ? "idle" : "none", sRate, sStarts, sStops, sStalls,
               sRebuilds, sFails, sErr ? " last " : "", sErr ? StrOf(sErr) : Str(), sCallbacks, quiet);
}
