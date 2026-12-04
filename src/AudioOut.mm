// The phone's own audio output for BowlingPlus's pin sounds (iOS, 1.8.2): an AVAudioEngine with one source node that
// asks the shared engine (BFPinSoundsRender, src/shared/PinSounds.inc) for sound on the audio thread. It plays in the
// game's own audio session, so the game's volume, the ringer setting (RingerSound.mm) and other apps' music behave as
// for the game. iOS stops the engine on a call, an alarm or a route change (headphones); the game's tick starts it
// again (BFAudioOutStart, at most every 2 s).
#import <AVFoundation/AVFoundation.h>
#import "BFShared.h"

static AVAudioEngine *sEngine;
static AVAudioSourceNode *sNode;
static int sRate = 0, sStarts = 0, sFails = 0, sStops = 0;
static volatile int sCallbacks = 0;
static double sTryAt = -10;
static NSString *sErr;
static float sMono[4096];   // (a one-channel output: the right half goes here)

static bool Make(void) {
    if (sEngine) return true;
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

void BFAudioOutStart(void) {
    if (sEngine.running) return;
    double now = BFNow();
    if (now - sTryAt < 2) return;
    sTryAt = now;
    if (!Make()) { sFails++; return; }
    NSError *e = nil;
    [sEngine prepare];
    if ([sEngine startAndReturnError:&e]) { sStarts++; if (sStarts == 1) BFLog(@"pin sounds: audio out started (%d Hz)", sRate); }
    else { sFails++; sErr = e.localizedDescription; if (sFails <= 3) BFLog(@"pin sounds: audio out didn't start: %@", sErr); }
}

void BFAudioOutStop(void) {
    if (sEngine.running) { [sEngine pause]; sStops++; }
}

bool BFAudioOutRunning(void) { return sEngine && sEngine.running; }

Str BFAudioOutLine(void) {
    return Fmt("audio out: %s %d Hz, started %d, stopped %d, failed %d%s%s, callbacks %d", sEngine.running ? "running" : sEngine ? "idle" : "none",
               sRate, sStarts, sStops, sFails, sErr ? " last " : "", sErr ? StrOf(sErr) : Str(), sCallbacks);
}
