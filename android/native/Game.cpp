// BowlingPlus's game side on Android. The game logic is the shared code in src/shared (the same files iOS runs, in the
// same order); this file adds what only Android has. Runs on Unity's main thread (Jni.cpp).
#include "BFShared.h"
#include "Il2Cpp.h"
#include <atomic>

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
#include "shared/RealisticOil.inc"
#include "shared/Trajectory.inc"
#include "shared/YourShot.inc"
#include "shared/OilLibrary.inc"
#include "shared/PinTap.inc"
#include "shared/PinSounds.inc"
#include "shared/MainLoop.inc"
#include "shared/DebugInfo.inc"

// ===========================================================================
// Android only: what the shared code asks each platform for (declared at the top of src/shared/Core.inc)
// ===========================================================================
static Str PictureDir() { return BFDataDir(); }     // files/BowlingPlus

// The APK's assets folder, as Unity reads it: "jar:file://<apk>!/assets"
static Str StreamingAssetsDir() { return N.App_streaming ? Text(Invoke(N.App_streaming, nullptr, nullptr)) : Str(); }

// Android has no Info.plist switch: a screen with a fast mode can use it (BP.java asks the window for it)
static const char *FpsBlocked() { return nullptr; }

// Runs on Unity's thread while the app is in front; Android has no "protected data" lock
static void AppState(bool *foreground, bool *dataLocked) { *foreground = true; *dataLocked = false; }

static void RunGuarded(void (*body)()) { body(); }

// iOS watches the game's saved data being emptied (SavedDataWatch.mm); Android's game data isn't shared with ours
Str BFSavedDataLine(void) { return Str(); }
Str BFRingerLine(void) { return Str(); }     // (Android's ringer doesn't mute media sound)

bool BFGamePinToFile(const Str &path) {           // the game's current pin picture (for the pin library), Unity's thread
    std::vector<uint8_t> png;
    if (!sSettled || !GamePinPNG(png)) return false;
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(png.data(), 1, png.size(), f) == png.size();
    fclose(f);
    return ok;
}


// The camera cut-out's safe top and the screen's height in dp,
// sent by the Java side (BP.reportInsets) through Jni.cpp "insets"; 0 without a cut-out (or when the game doesn't
// draw under it)
static std::atomic<float> sNtTopDp{ 0 }, sNtHeightDp{ 0 };
void BFSetTopInset(float top, float height) { sNtTopDp = top; sNtHeightDp = height; }
static bool NtTopInset(float *top, float *height) {
    *top = sNtTopDp.load();
    *height = sNtHeightDp.load();
    return *height > 0;
}


// ---- the emulator trial's menu tools (Android only; TestBridge: "ui" lists the buttons on screen with their labels,
// "click <name or label>" presses one through its own onClick, as a tap on it would). Nothing calls them on a phone.
static struct {
    bool looked;
    Il2CppClass *btn, *txt, *tmp;
    const MethodInfo *go, *txtGet, *tmpGet, *onClick, *invoke, *interact;
} sTU;

static void TestUiLook() {
    if (sTU.looked) return;
    sTU.looked = true;
    sTU.btn = FindClass("UnityEngine.UI", "Button");
    sTU.txt = FindClass("UnityEngine.UI", "Text");
    sTU.tmp = FindClass("TMPro", "TMP_Text");
    sTU.go = Meth(FindClass("UnityEngine", "Component"), "get_gameObject", 0);
    sTU.txtGet = sTU.txt ? Meth(sTU.txt, "get_text", 0) : nullptr;
    sTU.tmpGet = sTU.tmp ? Meth(sTU.tmp, "get_text", 0) : nullptr;
    sTU.onClick = sTU.btn ? Meth(sTU.btn, "get_onClick", 0) : nullptr;
    sTU.invoke = Meth(FindClass("UnityEngine.Events", "UnityEvent"), "Invoke", 0);
    Il2CppClass *sel = FindClass("UnityEngine.UI", "Selectable");
    sTU.interact = sel ? Meth(sel, "IsInteractable", 0) : nullptr;
}

static Str TestUiLabel(void *go) {
    if (sTU.txt && sTU.txtGet) {
        void *t = GetCompInChildren(go, TypeOf(sTU.txt));
        Str s = t ? Text(Invoke(sTU.txtGet, t, nullptr)) : Str();
        if (!s.empty()) return s;
    }
    if (sTU.tmp && sTU.tmpGet) {
        void *t = GetCompInChildren(go, TypeOf(sTU.tmp));
        if (t) return Text(Invoke(sTU.tmpGet, t, nullptr));
    }
    return Str();
}

// Each active button on screen: "name | label" (one per line).
Str BFTestUi() {
    TestUiLook();
    if (!sTU.btn || !sTU.go || !N.GO_activeInHierarchy) return "no UnityEngine.UI.Button";
    Il2CppArray *all = FindAll(TypeOf(sTU.btn));
    Str out;
    int n = 0;
    for (size_t i = 0; i < Len(all) && n < 120; i++) {
        void *b = Elem(all, i);
        void *go = Alive(b) ? (void *)Invoke(sTU.go, b, nullptr) : nullptr;
        if (!Alive(go) || !InvokeBool(N.GO_activeInHierarchy, go, nullptr, false)) continue;
        bool can = !sTU.interact || InvokeBool(sTU.interact, b, nullptr, true);
        Str label = TestUiLabel(go);
        for (char &c : label) if (c == '\n' || c == '\r') c = ' ';
        out += NameOf(go) + " | " + label + (can ? "" : " (not interactable)") + "\n";
        n++;
    }
    return Fmt("%d buttons on screen\n", n) + out;
}

// The game's tutorial through its own methods (Bowling.GUI.TutorialManager.Instance): "state" (in it, stage, step),
// "popup" (PopupClick: Jason's "Tap to continue"), "close" (closeTutorial), "skip" (SkipTutorial).
Str BFTestTutorial(const Str &what) {
    Il2CppClass *k = FindClass("Bowling.GUI", "TutorialManager");
    if (!k) return "no TutorialManager";
    void *tm = nullptr;
    if (FieldInfo *inst = StaticField(k, "Instance")) StaticRead(inst, &tm);
    if (!Alive(tm)) return "no TutorialManager.Instance";
    auto state = [&]() -> Str {
        const MethodInfo *in = Meth(k, "IsInTutorial", 0), *sg = Meth(k, "get_Stage", 0), *sp = Meth(k, "get_Step", 0);
        int stage = -99, step = -99;
        bool ok = false;
        Il2CppObject *b = sg ? Invoke(sg, tm, nullptr, &ok) : nullptr;
        if (ok && b) stage = *(int *)Unbox(b);
        b = sp ? Invoke(sp, tm, nullptr, &ok) : nullptr;
        if (ok && b) step = *(int *)Unbox(b);
        return Fmt("in tutorial %d, stage %d, step %d", in ? (int)InvokeBool(in, tm, nullptr, false) : -1, stage, step);
    };
    const char *m = what == "popup" ? "PopupClick" : what == "close" ? "closeTutorial" : what == "skip" ? "SkipTutorial" : nullptr;
    if (!m) return state();
    const MethodInfo *mi = Meth(k, m, 0);
    if (!mi) return Str("no TutorialManager.") + m;
    bool ok = false;
    Invoke(mi, tm, nullptr, &ok);
    return Str(m) + (ok ? " done" : " failed") + "; " + state();
}

// Press the first active button with that name (or label).
Str BFTestClick(const Str &want) {
    TestUiLook();
    if (!sTU.btn || !sTU.go || !sTU.onClick || !sTU.invoke || !N.GO_activeInHierarchy) return "can't click: names missing";
    Il2CppArray *all = FindAll(TypeOf(sTU.btn));
    for (size_t i = 0; i < Len(all); i++) {
        void *b = Elem(all, i);
        void *go = Alive(b) ? (void *)Invoke(sTU.go, b, nullptr) : nullptr;
        if (!Alive(go) || !InvokeBool(N.GO_activeInHierarchy, go, nullptr, false)) continue;
        Str name = NameOf(go), label = TestUiLabel(go);
        if (name != want && label != want) continue;
        bool ok = false;
        void *ev = Invoke(sTU.onClick, b, nullptr, &ok);
        if (!ok || !Alive(ev)) return "no onClick on " + name;
        Invoke(sTU.invoke, ev, nullptr, &ok);
        return "clicked " + name + " (" + label + ")" + (ok ? "" : " - failed");
    }
    return "no button on screen called " + want;
}
