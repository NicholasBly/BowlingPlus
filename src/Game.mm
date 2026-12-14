// BowlingPlus's game side on iOS. The game logic is the shared code in src/shared (the same files Android runs, in the
// same order); this file adds what only iOS has. Runs on the main thread (Engine.mm's display link).
#import <UIKit/UIKit.h>
#import "BFShared.h"
#import "Il2Cpp.h"
#include <sys/utsname.h>

#include "shared/Core.inc"
#include "shared/PinTurn.inc"
#include "shared/PinImage.inc"
#include "shared/SpeedSpinSpare.inc"
#include "shared/Skins.inc"
#include "shared/EngineMethods.inc"
#include "shared/Banner.inc"
#include "shared/PinPhysics.inc"
#include "shared/GameModes.inc"
#include "shared/BPTexture.inc"
#include "shared/SkinInHand.inc"
#include "shared/Startup.inc"
#include "shared/HighFps.inc"
#include "shared/ArsenalOrder.inc"
#include "shared/ArsenalSearch.inc"
#include "shared/OilLane.inc"
#include "shared/OilMirror.inc"
#include "shared/OilInvisible.inc"
#include "shared/OilCustom.inc"
#include "shared/OilColors.inc"
#include "shared/PlayTools.inc"
#include "shared/CustomBalls.inc"
#include "shared/RackPresets.inc"
#include "shared/RealisticOil.inc"
#include "shared/Trajectory.inc"
#include "shared/YourShot.inc"
#include "shared/OilLibrary.inc"
#include "shared/PinTap.inc"
#include "shared/ReleaseButtons.inc"
#include "shared/MainLoop.inc"
#include "shared/DebugInfo.inc"

// ===========================================================================
// iOS only: what the shared code asks each platform for (declared at the top of src/shared/Core.inc)
// ===========================================================================
static Str PictureDir() {                       // Documents/BowlingPlus (the Files app can see it)
    NSString *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    return StrOf([docs stringByAppendingPathComponent:@"BowlingPlus"]);
}

// Unity's streamingAssetsPath on iOS: <app>/Data/Raw
static Str StreamingAssetsDir() { return StrOf([[NSBundle mainBundle].bundlePath stringByAppendingPathComponent:@"Data/Raw"]); }

// The top safe area and the screen's height, in points (read every 2 s; on an iPhone 8 the top is 20 or 0, on a
// notch / Dynamic Island iPhone 44-62)
static bool NtTopInset(float *top, float *height) {
    static double at = -10;
    static float t = 0, h = 0;
    double now = BFNow();
    if (now - at > 2) {
        at = now;
        UIWindow *w = nil;
        for (UIWindow *x in [UIApplication sharedApplication].windows) if (x.isKeyWindow) { w = x; break; }
        if (!w) w = [UIApplication sharedApplication].windows.firstObject;
        if (w) { t = (float)w.safeAreaInsets.top; h = (float)w.bounds.size.height; }
    }
    *top = t;
    *height = h;
    return h > 0;
}

// Above 60 Hz needs CADisableMinimumFrameDurationOnPhone in the app's Info.plist (the patched IPA has it)
static bool PlistAllows120() {
    return [[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CADisableMinimumFrameDurationOnPhone"] boolValue];
}
static const char *FpsBlocked() {
    return PlistAllows120() ? nullptr : "This copy of the game isn't allowed above 60 Hz. Install the patched IPA for high frame rates.";
}

// In front, and whether the phone is locked with its files protected (Copy debug info's settings line; main thread)
static void AppState(bool *foreground, bool *dataLocked) {
    UIApplication *app = [UIApplication sharedApplication];
    *foreground = app.applicationState != UIApplicationStateBackground;
    *dataLocked = !app.protectedDataAvailable;
}

// One frame's work; an Objective-C exception (UIKit, Foundation) is logged instead of taking the game down
static void RunGuarded(void (*body)()) {
    @try {
        body();
    } @catch (NSException *e) {
        BFLog(@"ObjC exception in tick: %@", e);
    }
}

// Every asset bundle's .manifest in the app ("- Assets/..." lines), read once
Str BFAppAssetList(void) {
    static Str text;
    static bool done = false;
    if (done) return text;
    done = true;
    NSString *root = [[NSBundle mainBundle].bundlePath stringByAppendingPathComponent:@"Data/Raw/AssetBundles"];
    for (NSString *rel in [[NSFileManager defaultManager] enumeratorAtPath:root]) {
        if (![rel hasSuffix:@".manifest"]) continue;
        NSString *txt = [NSString stringWithContentsOfFile:[root stringByAppendingPathComponent:rel] encoding:NSUTF8StringEncoding error:nil];
        if (txt.length) { text += StrOf(txt); text += "\n"; }
    }
    return text;
}

// "iOS 17.2 | iPhone14,2" (Copy debug info's first line)
Str BFDeviceLine(void) {
    struct utsname u;
    uname(&u);
    return Fmt("iOS %s | %s", StrOf([UIDevice currentDevice].systemVersion), u.machine);
}

// The screen's top refresh rate (120 on ProMotion)
int BFScreenMaxHz(void) { return (int)[UIScreen mainScreen].maximumFramesPerSecond; }

// Android caps the game to 30 FPS while one of its panels is open; on iOS the game keeps its rate
bool BFOverlayVisible(void) { return false; }

// ---- iOS only: for the pin library and the oil colors ----
NSData *BFGamePinPNG(void) {                     // the game's current pin picture (for the pin library), main thread
    std::vector<uint8_t> png;
    if (!sSettled || !GamePinPNG(png)) return nil;
    return [NSData dataWithBytes:png.data() length:png.size()];
}

NSArray<UIColor *> *BFOilColors(int n, float *maxHeight) {
    NSMutableArray *out = [NSMutableArray array];
    void *cd = ReadStaticObj(sOgColor, N.OilGen, "_colorData");
    static int gOff = -2, mOff = -2;
    if (cd && gOff == -2) { gOff = FieldOffset(ClassOf(cd), "OilGradient"); mOff = FieldOffset(ClassOf(cd), "MaxHeight"); }
    void *grad = (cd && gOff >= 0) ? At<void *>(cd, gOff) : nullptr;
    if (maxHeight) *maxHeight = (cd && mOff >= 0) ? At<float>(cd, mOff) : 0;
    const MethodInfo *eval = grad ? FindMethod(ClassOf(grad), "Evaluate", 1) : nullptr;
    for (int i = 0; i < n && eval; i++) {
        float t = n > 1 ? (float)i / (n - 1) : 0;
        void *a[] = { &t };
        bool ok = false;
        Il2CppObject *c = Invoke(eval, grad, a, &ok);
        if (!ok || !c) break;
        float *f = (float *)Unbox(c);
        [out addObject:[UIColor colorWithRed:f[0] green:f[1] blue:f[2] alpha:f[3]]];
    }
    return out;
}
