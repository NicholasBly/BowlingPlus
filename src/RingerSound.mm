// Game sound with the ringer off (iPhone). Unity puts the app's audio session in the Ambient category, which the
// Ring/Silent switch (or the Action button's silent mode) mutes, so the game is silent unless the ringer is on. While
// this is on, BowlingPlus sets the session to Playback, mixing with other apps (your music keeps playing): the silent
// switch no longer mutes the game and the volume buttons control it. Unity can set its own category again (after an
// interruption, an ad, a video), so it's checked every 2 s; turned off, the game's own category comes back. If the
// game stops its audio output while the phone is on silent (Unity's AudioSettings.Mobile.stopAudioOutputOnMute), it's
// started again. Main thread only.
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>
#include <string.h>
#import "BFShared.h"
#import "Il2Cpp.h"

using namespace IL;

static NSString *sOrigCat;                       // the game's category before BowlingPlus changed it
static AVAudioSessionCategoryOptions sOrigOpt;
static int sSets = 0, sRestores = 0, sRestarts = 0, sFails = 0;
static NSTimer *sTimer;
static Il2CppClass *sMobile;                                     // UnityEngine.AudioSettings.Mobile
static const MethodInfo *sMuteState, *sStopOnMute, *sStartOut;
static bool sLooked = false;

static bool UnityBool(const void *m) { return m ? InvokeBool(m, nullptr, nullptr, false) : false; }

static void Look(void) {
    if (sLooked || !Ready()) return;
    sLooked = true;
    Il2CppClass *outer = FindClass("UnityEngine", "AudioSettings");   // its nested class Mobile
    typedef Il2CppClass *(*NestedFn)(Il2CppClass *, void **);
    NestedFn nested = (NestedFn)Api("il2cpp_class_get_nested_types");
    void *it = nullptr;
    for (Il2CppClass *k; outer && nested && (k = nested(outer, &it));)
        if (ClassName(k) && !strcmp(ClassName(k), "Mobile")) { sMobile = k; break; }
    if (sMobile) {
        sMuteState = FindMethod(sMobile, "get_muteState", 0);
        sStopOnMute = FindMethod(sMobile, "get_stopAudioOutputOnMute", 0);
        sStartOut = FindMethod(sMobile, "StartAudioOutput", 0);
    }
}

static void Check(void) {
    AVAudioSession *s = [AVAudioSession sharedInstance];
    NSError *e = nil;
    if (gBF.ringerOff) {
        bool ours = [s.category isEqualToString:AVAudioSessionCategoryPlayback] && (s.categoryOptions & AVAudioSessionCategoryOptionMixWithOthers);
        if (!ours) {
            if (!sOrigCat) { sOrigCat = s.category; sOrigOpt = s.categoryOptions; }
            if ([s setCategory:AVAudioSessionCategoryPlayback withOptions:AVAudioSessionCategoryOptionMixWithOthers error:&e]) sSets++;
            else { sFails++; if (sFails <= 3) BFLog(@"ringer: couldn't set the audio session to play on silent: %@", e.localizedDescription); }
        }
        // the game may have stopped its own output because the phone is on silent
        Look();
        if (sStartOut && UnityBool(sStopOnMute) && UnityBool(sMuteState)) {
            Invoke(sStartOut, nullptr, nullptr);
            sRestarts++;
        }
    } else if (sOrigCat) {
        if ([s.category isEqualToString:AVAudioSessionCategoryPlayback] && [s setCategory:sOrigCat withOptions:sOrigOpt error:&e]) sRestores++;
        sOrigCat = nil;
    }
}

void BFRingerStart(void) {
    if (sTimer) return;
    Check();
    sTimer = [NSTimer scheduledTimerWithTimeInterval:2.0 repeats:YES block:^(NSTimer *t) { Check(); }];
    for (NSString *n in @[ AVAudioSessionInterruptionNotification, AVAudioSessionMediaServicesWereResetNotification, UIApplicationDidBecomeActiveNotification ])
        [[NSNotificationCenter defaultCenter] addObserverForName:n object:nil queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification *x) { Check(); }];
}

void BFRingerApply(void) { Check(); }             // the menu's switch changed

Str BFRingerLine(void) {
    AVAudioSession *s = [AVAudioSession sharedInstance];
    NSString *cat = [s.category stringByReplacingOccurrencesOfString:@"AVAudioSessionCategory" withString:@""];
    return Fmt("ringer: on=%d session=%s mix=%d (game's own: %s) sets=%d restores=%d fails=%d | unity muteState=%d stopOnMute=%d restarted=%d",
               gBF.ringerOff, StrOf(cat), (s.categoryOptions & AVAudioSessionCategoryOptionMixWithOthers) ? 1 : 0,
               sOrigCat ? StrOf([sOrigCat stringByReplacingOccurrencesOfString:@"AVAudioSessionCategory" withString:@""]) : Str("-"),
               sSets, sRestores, sFails, UnityBool(sMuteState), UnityBool(sStopOnMute), sRestarts);
}
