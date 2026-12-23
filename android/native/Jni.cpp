// How BowlingPlus gets into the game on Android (the iOS Tweak.xm + Engine.mm start-up).
//
// The patched APK ships this library as lib/arm64-v8a/libmain.so and the game's own libmain.so renamed to
// libmain_orig.so. Unity's Java code loads "main" first thing; our JNI_OnLoad loads the original and hands
// it the call (so Unity starts exactly as before), then:
//  - starts the IPv4 DNS filter (it attaches to libil2cpp.so as soon as that loads),
//  - starts BowlingPlus's Java side (the menu). Its classes ship as an extra classesN.dex in the patched APK
//    (tools/patch_apk.py), so the game's own class loader finds them like any other app class.
// None of the game's own code, resources or libraries is changed.
//
// Threads: on iOS the game and UIKit share the main thread. On Android, Unity runs on its own "UnityMain"
// thread and the menu on the UI thread, so every menu action that touches the game is queued here and run
// on Unity's thread (RunOnGame), between frames, like the iOS tick.
#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/system_properties.h>
#include <unistd.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include "BFShared.h"
#include "KegelParse.h"
#include "PinWrap.h"
#include "PinPresets.h"
#include "SpinInput.h"
#include "QuickBar.h"
#include "Trajectory.h"
#include "PinPreview.h"
#include "PinGuide.h"
#include "Logo.h"
#include "PoppinsFont.h"

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "BowlingPlus", __VA_ARGS__)

void BFSetDataDir(const Str &filesDir);   // Engine.cpp
void BFEngineStart(void);
void BFEngineGuardTick(void);

static JavaVM *sVM;
static jclass sBP;                        // com.bowlingplus.BP (global ref)
static jmethodID sUi, sAssetList, sHttpTest, sPoke;
static std::atomic<bool> sStarted{ false };

// ---------------------------------------------------------------------------
// JNI helpers
// ---------------------------------------------------------------------------
struct Env {
    JNIEnv *env = nullptr;
    bool attached = false;
    Env() {
        if (!sVM) return;
        if (sVM->GetEnv((void **)&env, JNI_VERSION_1_6) != JNI_OK) {
            if (sVM->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
            else env = nullptr;
        }
    }
    ~Env() { if (attached) sVM->DetachCurrentThread(); }
    bool clear() { if (env && env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return true; } return false; }
};

static Str JStr(JNIEnv *env, jstring s) {
    if (!s) return Str();
    const char *c = env->GetStringUTFChars(s, nullptr);
    Str o = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return o;
}

// Java strings come as "modified UTF-8"; ours are plain UTF-8, which NewStringUTF can reject (emoji).
// Going through a byte[] and Java's own decoder is always safe.
static jstring NewJStr(JNIEnv *env, const Str &s) {
    jbyteArray b = env->NewByteArray((jsize)s.size());
    if (!b) return nullptr;
    env->SetByteArrayRegion(b, 0, (jsize)s.size(), (const jbyte *)s.data());
    jclass strCls = env->FindClass("java/lang/String");
    jmethodID ctor = env->GetMethodID(strCls, "<init>", "([BLjava/lang/String;)V");
    jstring cs = env->NewStringUTF("UTF-8");
    jstring out = (jstring)env->NewObject(strCls, ctor, b, cs);
    env->DeleteLocalRef(b);
    env->DeleteLocalRef(cs);
    env->DeleteLocalRef(strCls);
    return out;
}

static void UiCall(const char *cmd, const Str &arg) {   // posts to the Android UI thread (BP.ui never blocks)
    Env e;
    if (!e.env || !sBP || !sUi) return;
    jstring c = e.env->NewStringUTF(cmd), a = NewJStr(e.env, arg);
    e.env->CallStaticVoidMethod(sBP, sUi, c, a);
    e.clear();
    e.env->DeleteLocalRef(c);
    if (a) e.env->DeleteLocalRef(a);
}

static void PokeGame() {   // BP.poke(): ask Unity to run our queue on its next frame
    Env e;
    if (!e.env || !sBP || !sPoke) return;
    e.env->CallStaticVoidMethod(sBP, sPoke);
    e.clear();
}

// ---------------------------------------------------------------------------
// Unity-thread job queue
// ---------------------------------------------------------------------------
struct Job {
    std::function<void()> fn;
    int state = 0;   // 0 queued, 1 running, 2 done, 3 cancelled
};
static std::mutex sJobLock;
static std::condition_variable sJobCv;
static std::deque<std::shared_ptr<Job>> sJobs;
static std::atomic<pid_t> sGameTid{ 0 };

// Runs fn on Unity's thread. timeoutMs = 0: fire and forget. Returns false if Unity didn't get to it in
// time (paused, or busy loading), in which case fn never runs. Queuing pokes Unity (BP.poke), so the queue
// is looked at on the very next frame.
static bool RunOnGame(std::function<void()> fn, int timeoutMs) {
    if (sGameTid && gettid() == sGameTid) { fn(); return true; }
    auto j = std::make_shared<Job>();
    j->fn = std::move(fn);
    {
        std::lock_guard<std::mutex> g(sJobLock);
        sJobs.push_back(j);
    }
    PokeGame();   // the per-frame tick would get to it too, but not while this (UI) thread is waiting
    if (timeoutMs <= 0) return true;
    std::unique_lock<std::mutex> lk(sJobLock);
    if (sJobCv.wait_for(lk, std::chrono::milliseconds(timeoutMs), [&] { return j->state == 2; })) return true;
    if (j->state == 0) { j->state = 3; return false; }               // never started: drop it
    sJobCv.wait(lk, [&] { return j->state == 2; });                   // already running: it uses our stack, wait
    return true;
}

static void DrainJobs() {
    for (;;) {
        std::shared_ptr<Job> j;
        {
            std::lock_guard<std::mutex> g(sJobLock);
            if (sJobs.empty()) return;
            j = sJobs.front();
            sJobs.pop_front();
            if (j->state == 3) continue;
            j->state = 1;
        }
        try { if (j->fn) j->fn(); } catch (...) { BFLog("exception in a menu action"); }
        {
            std::lock_guard<std::mutex> g(sJobLock);
            j->state = 2;
        }
        sJobCv.notify_all();
    }
}

// ---------------------------------------------------------------------------
// what the game code (Game.cpp, src/shared) and Log.cpp ask of the platform
// ---------------------------------------------------------------------------
static std::atomic<bool> sOverlayVisible{ false }, sMenuVisible{ false }, sPickerVisible{ false }, sPickerOneShot{ false }, sPrivacyVisible{ false };
static std::atomic<int> sPrivacyAccepted{ 0 };
static std::mutex sStrLock;
static Str sPrivacyDebug = "privacy: (not started)", sDeviceLine = "Android", sAssetListCache;
static int sMaxHz = 0;

bool BFMenuVisible(void) { return sMenuVisible; }
bool BFOverlayVisible(void) { return sOverlayVisible; }
bool BFMenuPickerVisible(void) { return sPickerVisible; }
bool BFMenuPickerOneShot(void) { return sPickerVisible && sPickerOneShot; }
void BFMenuShowPinPicker(uint16_t mask) {
    sPickerVisible = true;
    sPickerOneShot = false;
    UiCall("picker", Fmt("%d,0", mask));
}
void BFMenuShowPinPickerOneShot(uint16_t mask) {
    sPickerVisible = true;
    sPickerOneShot = true;
    UiCall("picker", Fmt("%d,1", mask));
}
void BFMenuHidePinPicker(void) {
    if (!sPickerVisible) return;
    sPickerVisible = false;
    UiCall("hidePicker", "");
}
void BFMenuSetSkipTutorialVisible(bool visible) { UiCall("skip", visible ? "1" : "0"); }

bool BFPrivacyPageVisible(void) { return sPrivacyVisible; }
int BFPrivacyAcceptCount(void) { return sPrivacyAccepted; }
Str BFPrivacyDebug(void) { std::lock_guard<std::mutex> g(sStrLock); return sPrivacyDebug; }
Str BFDeviceLine(void) { std::lock_guard<std::mutex> g(sStrLock); return sDeviceLine; }
int BFScreenMaxHz(void) { return sMaxHz; }

Str BFAppAssetList(void) {
    {
        std::lock_guard<std::mutex> g(sStrLock);
        if (!sAssetListCache.empty()) return sAssetListCache;
    }
    Env e;
    if (!e.env || !sBP || !sAssetList) return Str();
    jstring s = (jstring)e.env->CallStaticObjectMethod(sBP, sAssetList);
    if (e.clear() || !s) return Str();
    Str v = JStr(e.env, s);
    e.env->DeleteLocalRef(s);
    std::lock_guard<std::mutex> g(sStrLock);
    sAssetListCache = v;
    return v;
}

void BFHttpTest(const char *url) {   // called on Log.cpp's worker thread
    Env e;
    if (!e.env || !sBP || !sHttpTest) return;
    jstring u = e.env->NewStringUTF(url);
    e.env->CallStaticVoidMethod(sBP, sHttpTest, u);
    e.clear();
    e.env->DeleteLocalRef(u);
}

// ---------------------------------------------------------------------------
// Java -> native
// ---------------------------------------------------------------------------
static Json StateJson() {          // everything the menu, the oil tab and the library show (on Unity's thread)
    Json s = Json::Obj();
    s.set("status", BFStatusLine());
    s.set("ball", BFBallLine());
    s.set("customBall", BFBallStatus());
    s.set("arsenal", BFArsenalLine());
    s.set("fps", BFFpsLine());
    s.set("oil", BFOilStatusLine());
    { char ob[240]; BFOilBallText(ob, sizeof(ob)); s.set("oilBall", Str(ob)); }   // realistic oil: the ball in your hand and its type
    s.set("pinImage", BFPinImageStatus());
    s.set("pinPhys", BFPinPhysStatus());
    s.set("lobby", Json::Bool_(BFPracticeLobbyOpen()));
    s.set("oilReady", Json::Bool_(BFOilReady()));
    s.set("safe", Json::Bool_(gBFSafeMode));
    s.set("offline", Json::Bool_(gBFStatus.offline));
    s.set("rampsLast", BFRampsLastScore());
    s.set("leftHand", BFLeftHand());                     // the game's own hand setting (1 left, 0 right, -1 not read yet)
    s.set("mode", BFGameModeNow());
    s.set("cfg", BFConfigJson());
    return s;
}

static Json KegelFromText(const Str &textIn) {   // OilUI.mm KegelFromText, with the shared parser (KegelParse.h)
    Str text;
    for (char c : textIn) if (c != '\r') text += c;
    std::vector<std::string> lines = StrSplit(text, "\n");
    KegelFile f = KegelParseLines(lines);
    if (!f.ok) return Json();
    Json fw = Json::Arr(), rv = Json::Arr();
    for (const KegelFileStep &k : f.fwd) fw.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, (double)f.ul }));
    for (const KegelFileStep &k : f.rev) rv.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, (double)f.ul }));
    Str name = f.name;
    if (lines.size() > 2 && KegelTrim(lines[0]) != "-1") {   // the other layout: line 1 is the series, line 2 holds the name
        Str clean = StrStripTags(lines[2]);
        if (!clean.empty()) name = clean;
    }
    Json p = Json::Obj();
    p.set("name", name.empty() ? Str("Kegel pattern") : name);
    p.set("feet", f.feet); p.set("drop", f.drop); p.set("ul", f.ul); p.set("fwd", fw); p.set("rev", rv);
    return p;
}

// Settings changes arrive in bursts (a slider sends one per step while you drag it). Apply each at once,
// but write config.json once, 300 ms after the burst, instead of rewriting the file on every step.
static std::atomic<bool> sSaveQueued{ false };
static void SaveConfigSoon() {
    if (sSaveQueued.exchange(true)) return;   // a save is already coming and will pick this change up
    std::thread([] {
        usleep(300 * 1000);
        sSaveQueued = false;                  // cleared first: a change from here on queues another save
        BFSaveConfig();
    }).detach();
}

Str BFTestUi();                    // Game.cpp: the emulator trial's menu tools
Str BFTestClick(const Str &want);
Str BFTestTutorial(const Str &what);
Str BFTestStoreBalls();

static bool GameCmd(const Str &cmd, const Str &arg, Str &out) {
    if (cmd == "state") { out = StateJson().Dump(); return true; }
    if (cmd == "debug") { out = BFDebugInfo(); return true; }
    if (cmd == "ui") { out = BFTestUi(); return true; }            // the emulator trial (TestBridge): the buttons on screen
    if (cmd == "click") { out = BFTestClick(arg); return true; }   // ...and press one
    if (cmd == "tutorial") { out = BFTestTutorial(arg); return true; }   // ...and the game's tutorial
    if (cmd == "storeBalls") { out = BFTestStoreBalls(); return true; }   // ...and every store ball's data (research)
    if (cmd == "lobby") { out = BFPracticeLobbyOpen() ? "1" : "0"; return true; }   // the practice pattern screen is open
    if (cmd == "hud") {          // flags: the practice pattern screen is open, the loft slider should show (holding the ball), in Practice
        out = Str(BFPracticeLobbyOpen() ? "1" : "0") + (BFLoftHudVisible() ? "1" : "0") + (gBFStatus.offline ? "1" : "0") +
              (BFRackBarVisible() ? "1" : "0") + (gBF.rackDial ? "1" : "0");   // (2.0.1: at the rack with presets; the RACKS toggle)
        return true;
    }
    if (cmd == "mode") { BFGameModeSelect(atoi(arg.c_str())); out = Fmt("%d", BFGameModeNow()); return true; }   // game mode: set + restart
    if (cmd == "standing") { out = Fmt("%d", (int)BFStandingMask()); return true; }   // the Quick bar's Pick pins
    if (cmd == "spare") { BFApplySpareSelection((uint16_t)atoi(arg.c_str())); return true; }
    if (cmd == "spareNow") { BFApplySpareSelectionNow((uint16_t)atoi(arg.c_str())); return true; }
    if (cmd == "spareDismissed") { BFSpareDismissed(); return true; }
    if (cmd == "arsenal") { BFSetArsenalQuery(arg); return true; }
    if (cmd == "skipTutorial") { BFRequestSkipTutorial(); return true; }
    if (cmd == "applyHue") { BFOilApplyHue(); return true; }
    if (cmd == "gamePinPNG") { out = BFGamePinToFile(arg) ? arg : Str(); return true; }   // arg: the file to write
    if (cmd == "releaseState") { out = BFReleaseStateJson(); return true; }
    if (cmd == "rackDialToggle") { BFRackDialToggle(); out = gBF.rackDial ? "1" : "0"; return true; }
    if (cmd == "releaseTap") {   // (answered at once: the copies' places are kept on the game's thread)
        float u = 0, v = 0;
        if (sscanf(arg.c_str(), "%f,%f", &u, &v) == 2) out = BFReleaseTapAt(u, v);
        return true;
    }
    if (cmd == "pinTap") {
        float u = 0, v = 0;
        if (sscanf(arg.c_str(), "%f,%f", &u, &v) == 2) BFPinTapAt(u, v);
        return true;
    }
    if (cmd == "setCustom") {
        bool ok = false;
        Json p = arg.empty() ? Json() : Json::Parse(arg, &ok);
        BFOilSetCustom(p.isObj() ? &p : nullptr);
        return true;
    }
    if (cmd == "oilBuiltins") { out = (BFOilReady() ? BFOilBuiltins() : Json::Arr()).Dump(); return true; }
    if (cmd == "builtinSpec") { out = BFOilBuiltinSpec(atoi(arg.c_str())).Dump(); return true; }
    if (cmd == "oilCompute") {   // {base, fwd, rev, drop, exact, feet, precise}; no fwd/rev = the game's own pattern
        if (!BFOilReady()) { out = "null"; return true; }
        Json a = Json::Parse(arg);
        const Json *fwd = a.find("fwd"), *rev = a.find("rev");
        Json r = BFOilCompute(a["base"].i(), fwd, rev, a["drop"].i(), a["exact"].truthy(), a["feet"].i(), a["precise"].truthy());
        out = r.Dump();
        return true;
    }
    return false;
}

static jstring JNICALL N_call(JNIEnv *env, jclass, jstring jcmd, jstring jarg) {
    Str cmd = JStr(env, jcmd), arg = JStr(env, jarg), out;
    // ---- no game access: run right here
    if (cmd == "start") {   // {filesDir, device, maxHz}
        Json a = Json::Parse(arg);
        {
            std::lock_guard<std::mutex> g(sStrLock);
            sDeviceLine = a["device"].str();
        }
        sMaxHz = a["maxHz"].i();
        BFSetDataDir(a["filesDir"].str());
        BFEngineStart();
        sStarted = true;
        return NewJStr(env, BFConfigJson().Dump());
    }
    if (cmd == "config") return NewJStr(env, BFConfigJson().Dump());
    if (cmd == "spinText") {     // typed RPM (src/SpinInput.h): the multiplier, or "" when it isn't a number
        float m = 0;
        return NewJStr(env, BPSpinFromText(arg.c_str(), &m) ? Fmt("%.6f", m) : Str());
    }
    if (cmd == "coverSet") { BFOilBallCoverSet(atoi(arg.c_str())); return nullptr; }   // realistic oil: thread-safe asks,
    if (cmd == "reoil") { BFReoilNow(); return nullptr; }                                // done on the next game frame
    if (cmd == "wipe") { BFWipeBall(); return nullptr; }
    if (cmd == "leftHand") {                                                            // the game's own setting: arg 1 / 0 sets it
        if (!arg.empty()) BFRequestLeftHand(arg == "1");
        return NewJStr(env, Fmt("%d", BFLeftHand()));
    }
    if (cmd == "quickShown") return NewJStr(env, Fmt("%d", BPQuickShown(gBF.quickItems, gBF.oilReal)));   // the Quick bar (src/QuickBar.h)
    if (cmd == "trajColors") {   // the trajectory line's colors (src/Trajectory.h): "r,g,b,Name;..."
        Str s;
        for (int i = 0; i < BP_TRAJ_COLORS; i++) { BPTrajRGB c = BPTrajColor(i); s += Fmt("%d,%d,%d,%s;", c.r, c.g, c.b, BPTrajColorName(i)); }
        return NewJStr(env, s);
    }
    if (cmd == "insets") {       // "top,height" in dp (BP.reportInsets): the replay's notch fix
        float top = 0, h = 0;
        if (sscanf(arg.c_str(), "%f,%f", &top, &h) == 2) BFSetTopInset(top, h);
        return nullptr;
    }
    if (cmd == "ballLevel") return NewJStr(env, Fmt("%d", (int)lroundf(BFOilBallLevel() * 100)));     // how oily the ball is, %
    if (cmd == "spinLabel") return NewJStr(env, BPSpinLabel((float)atof(arg.c_str())));
    if (cmd == "set") {          // "key=value"
        size_t eq = arg.find('=');
        if (eq != Str::npos && BFConfigSet(arg.substr(0, eq), atof(arg.c_str() + eq + 1))) SaveConfigSoon();
        return nullptr;
    }
    if (cmd == "maxHz") { sMaxHz = atoi(arg.c_str()); return nullptr; }
    if (cmd == "log") return NewJStr(env, BFLogText());
    if (cmd == "logEvent") {     // "source\tmessage"
        size_t t = arg.find('\t');
        if (t != Str::npos) BFLogEvent(arg.substr(0, t), arg.substr(t + 1));
        else BFLogEvent("java", arg);
        return nullptr;
    }
    if (cmd == "netTest") { BFNetTest(); return nullptr; }
    if (cmd == "menuVisible") { sMenuVisible = arg == "1"; return nullptr; }
    if (cmd == "overlay") { sOverlayVisible = arg == "1"; return nullptr; }
    if (cmd == "pickerHidden") { sPickerVisible = false; return nullptr; }
    if (cmd == "privacy") {      // {visible, accepted, debug}
        Json a = Json::Parse(arg);
        sPrivacyVisible = a["visible"].truthy();
        sPrivacyAccepted = a["accepted"].i();
        std::lock_guard<std::mutex> g(sStrLock);
        sPrivacyDebug = a["debug"].str();
        return nullptr;
    }
    if (cmd == "exitSafe") { BFExitSafeMode(); return nullptr; }
    if (cmd == "pinImagePath") return NewJStr(env, BFPinImagePath());
    if (cmd == "bgImagePath") return NewJStr(env, BFBgImagePath());
    if (cmd == "pinPresets") {      // [{id, name, sub}] (ids and names are plain text: no quotes)
        Str o = "[";
        for (int i = 0; i < kBPPinPresetCount; i++)
            o += Str(i ? "," : "") + "{\"id\":\"" + kBPPinPresets[i].id + "\",\"name\":\"" + kBPPinPresets[i].name + "\",\"sub\":\"" + kBPPinPresets[i].sub + "\"}";
        return NewJStr(env, o + "]");
    }
    if (cmd == "kegelText") return NewJStr(env, KegelFromText(arg).Dump());
    // custom balls (the menu's import, on its own thread; nothing here touches the game)
    if (cmd == "ballUrl") return NewJStr(env, BFBallFetchUrl(arg));
    if (cmd == "ballWeights") return NewJStr(env, BFBallWeights(arg));
    if (cmd == "pinTopple") return NewJStr(env, BFPinToppleTest(arg));
    if (cmd == "ballTestStoreRebuild") return NewJStr(env, BFBallTestStoreRebuild(atoi(arg.c_str())));
    if (cmd == "ballReadyMade") return NewJStr(env, BFBallReadyMade(arg));
    if (cmd == "ballParse") { size_t nl = arg.find('\n'); return NewJStr(env, nl == Str::npos ? Str("{}") : BFBallParse(arg.substr(0, nl), arg.substr(nl + 1))); }
    if (cmd == "ballList") return NewJStr(env, BFBallListJson());
    if (cmd == "ballRemove") { BFBallRemove(atoi(arg.c_str())); return nullptr; }
    // the drill screen (CustomBalls.inc; the picture is drillRender below)
    if (cmd == "drillOpen") return NewJStr(env, BFBallDrillOpen(atoi(arg.c_str())));
    if (cmd == "drillDrag") { int side = 0; float dx = 0, dy = 0, r = 0; sscanf(arg.c_str(), "%d %f %f %f", &side, &dx, &dy, &r); BFBallDrillDrag(side, dx, dy, r); return nullptr; }
    if (cmd == "drillTwist") { BFBallDrillTwist((float)atof(arg.c_str())); return nullptr; }
    if (cmd == "drillLayout") return NewJStr(env, BFBallDrillLayout(atoi(arg.c_str())));
    if (cmd == "drillMovePin") return NewJStr(env, BFBallDrillMovePin(arg == "1"));
    if (cmd == "drillThumb") return NewJStr(env, BFBallDrillThumb(arg == "1"));
    if (cmd == "drillState") return NewJStr(env, BFBallDrillState());
    if (cmd == "drillSurface") return NewJStr(env, BFBallDrillSurface(atoi(arg.c_str())));
    if (cmd == "rackState") return NewJStr(env, BFRackStateJson());
    if (cmd == "rackSelect") return NewJStr(env, BFRackSelect(atoi(arg.c_str())));
    if (cmd == "rackStep") return NewJStr(env, BFRackStep(atoi(arg.c_str())));
    if (cmd == "rackList") return NewJStr(env, BFRackListJson());
    if (cmd == "rackChoices") return NewJStr(env, BFRackChoicesJson());
    if (cmd == "rackSaveCurrent") return NewJStr(env, BFRackSaveCurrent(arg));
    if (cmd == "rackAddCustom") return NewJStr(env, BFRackAddCustom(atoi(arg.c_str())));
    if (cmd == "rackRemoveCustom") return NewJStr(env, BFRackRemoveCustom(atoi(arg.c_str())));
    {   // "index rest": rackSet (rest = JSON), rackRename (rest = name), rackDelete
        size_t sp = arg.find(' ');
        int idx = atoi(arg.c_str());
        Str rest = sp == Str::npos ? Str() : arg.substr(sp + 1);
        if (cmd == "rackSet") return NewJStr(env, BFRackSet(idx, rest));
        if (cmd == "rackRename") return NewJStr(env, BFRackRename(idx, rest));
        if (cmd == "rackDelete") return NewJStr(env, BFRackDelete(idx));
    }
    if (cmd == "drillReset") return NewJStr(env, BFBallDrillReset());
    if (cmd == "drillSave") return NewJStr(env, BFBallDrillSave());
    if (cmd == "drillClose") { BFBallDrillClose(); return nullptr; }
    if (cmd == "drillRadius") { int w = 0, h = 0; sscanf(arg.c_str(), "%d %d", &w, &h); return NewJStr(env, Fmt("%.3f", BFBallDrillRadius(w, h))); }
    if (cmd == "ballSelect") { BFBallSelect(atoi(arg.c_str())); return nullptr; }
    if (cmd == "ballSite") { BFBallUseSitePicture(atoi(arg.c_str())); return nullptr; }
    if (cmd == "ballStatus") return NewJStr(env, BFBallStatus());
    if (cmd == "ballPresets") return NewJStr(env, BFBallPresetsJson());
    if (cmd == "ballBrands") return NewJStr(env, BFBallBrandsJson());
    if (cmd == "ballSetRg") { int id = 0; float rg = 0, df = 0; sscanf(arg.c_str(), "%d %f %f", &id, &rg, &df); return NewJStr(env, BFBallSetRg(id, rg, df)); }
    if (cmd == "ballFind") { size_t nl = arg.find('\n'); return NewJStr(env, BFBallFindJson(nl == Str::npos ? arg : arg.substr(0, nl), nl == Str::npos ? Str() : arg.substr(nl + 1))); }
    // ---- everything else touches the game: Unity's thread
    if (!sStarted) return nullptr;
    bool known = true;
    // Commands that only change something and return nothing are fire-and-forget: the UI thread never waits
    // for Unity (it used to wait up to 1.5 s per call, e.g. on every step of the oil-color slider). The
    // queue is first-in first-out, so they still run in the order they were sent.
    bool noReply = cmd == "pinTap" || cmd == "spare" || cmd == "spareNow" || cmd == "spareDismissed" || cmd == "arsenal" ||
                   cmd == "skipTutorial" || cmd == "applyHue" || cmd == "setCustom";
    int timeout = noReply ? 0 : cmd == "storeBalls" ? 90000 : (cmd == "debug" || cmd == "ui" || cmd == "oilCompute" || cmd == "oilBuiltins" || cmd == "builtinSpec") ? 4000 : 1500;
    if (timeout == 0) {
        RunOnGame([cmd, arg] { Str o; GameCmd(cmd, arg, o); }, 0);
        return nullptr;
    }
    bool ran = RunOnGame([&] { known = GameCmd(cmd, arg, out); }, timeout);
    if (!ran || !known) return nullptr;
    return out.empty() ? nullptr : NewJStr(env, out);
}

static void JNICALL N_tick(JNIEnv *, jclass) {   // once per frame, on Unity's thread
    sGameTid = gettid();
    DrainJobs();
    if (!sStarted) return;
    BFEngineGuardTick();
    BFEngineTick();
}

static void JNICALL N_drain(JNIEnv *, jclass) {  // just the menu's queued actions
    sGameTid = gettid();
    DrainJobs();
}

static void JNICALL N_logLine(JNIEnv *env, jclass, jstring jsource, jstring jmsg) {
    BFLogEvent(JStr(env, jsource), JStr(env, jmsg));
}

static jbyteArray JNICALL N_bytes(JNIEnv *env, jclass, jstring jname) {   // the embedded PNGs (PinGuide.h, Logo.h) and fonts
    Str n = JStr(env, jname);
    const unsigned char *p = nullptr;
    unsigned int len = 0;
    if (n == "pinGuide") { p = kBPPinGuidePNG; len = kBPPinGuidePNGLen; }
    else if (n == "pinTemplate") { p = kBPPinTemplatePNG; len = kBPPinTemplatePNGLen; }
    else if (n == "wrapGuide") { p = kBPPinWrapGuidePNG; len = kBPPinWrapGuidePNGLen; }
    else if (n == "wrapTemplate") { p = kBPPinWrapTemplatePNG; len = kBPPinWrapTemplatePNGLen; }
    else if (n == "logo") { p = kBPLogoPNG; len = kBPLogoPNGLen; }
    else if (n == "poppins400") { p = kPoppinsRegular; len = sizeof kPoppinsRegular; }     // the menu's font (PoppinsFont.h)
    else if (n == "poppins500") { p = kPoppinsMedium; len = sizeof kPoppinsMedium; }
    else if (n == "poppins600") { p = kPoppinsSemiBold; len = sizeof kPoppinsSemiBold; }
    else if (n.size() > 7 && n.substr(0, 7) == "preset:") {   // the pin library's built-in pictures (PinPresets.h)
        for (int i = 0; i < kBPPinPresetCount; i++)
            if (n.substr(7) == kBPPinPresets[i].id) { p = kBPPinPresets[i].png; len = kBPPinPresets[i].len; }
    }
    if (!p) return nullptr;
    jbyteArray a = env->NewByteArray((jsize)len);
    if (a) env->SetByteArrayRegion(a, 0, (jsize)len, (const jbyte *)p);
    return a;
}

// The pin library's spinning preview (PinPreview.h, shared with iOS): the picture is handed over once, then each
// frame is drawn into the caller's int[] (ARGB, as Bitmap.setPixels wants).
static std::mutex sSpinLock;
static std::vector<uint8_t> sSpinTex, sSpinOut;
static std::vector<float> sSpinZ;
static int sSpinSide = 0;
static BPPinShade sSpinShade;

static void JNICALL N_pinPreviewTexture(JNIEnv *env, jclass, jbyteArray jrgba, jint side) {
    std::lock_guard<std::mutex> g(sSpinLock);
    jsize n = jrgba ? env->GetArrayLength(jrgba) : 0;
    if (side <= 0 || n != side * side * 4) { sSpinTex.clear(); sSpinSide = 0; return; }
    sSpinTex.resize((size_t)n);
    env->GetByteArrayRegion(jrgba, 0, n, (jbyte *)sSpinTex.data());
    sSpinSide = side;
}

static jboolean JNICALL N_pinPreviewRender(JNIEnv *env, jclass, jfloat angle, jint w, jint h, jintArray jout) {
    std::lock_guard<std::mutex> g(sSpinLock);
    if (!sSpinSide || w <= 0 || h <= 0 || !jout || env->GetArrayLength(jout) < w * h) return JNI_FALSE;
    sSpinOut.resize((size_t)w * h * 4);
    sSpinZ.resize((size_t)w * h);
    PinPreviewRender(&sSpinShade, sSpinTex.data(), sSpinSide, angle, sSpinOut.data(), w, h, sSpinZ.data());
    std::vector<jint> px((size_t)w * h);
    for (size_t i = 0; i < px.size(); i++) {
        const uint8_t *q = &sSpinOut[i * 4];
        px[i] = (jint)(((uint32_t)q[3] << 24) | ((uint32_t)q[0] << 16) | ((uint32_t)q[1] << 8) | q[2]);
    }
    env->SetIntArrayRegion(jout, 0, (jsize)px.size(), px.data());
    return JNI_TRUE;
}

// OilUI.mm SavePinImage, the two pixel steps (PinWrap.h, shared with iOS). RGBA rows top-down.
static jbyteArray JNICALL N_pinWrap(JNIEnv *env, jclass, jbyteArray jsrc, jint ww, jint wh, jbyteArray jtmpl, jint side) {
    if (!jsrc || ww <= 0 || wh <= 0 || side <= 0 || env->GetArrayLength(jsrc) < ww * wh * 4) return nullptr;
    std::vector<uint8_t> src((size_t)ww * wh * 4), tmpl, out((size_t)side * side * 4, 0);
    env->GetByteArrayRegion(jsrc, 0, ww * wh * 4, (jbyte *)src.data());
    if (jtmpl && env->GetArrayLength(jtmpl) >= side * side * 4) {
        tmpl.resize((size_t)side * side * 4);
        env->GetByteArrayRegion(jtmpl, 0, side * side * 4, (jbyte *)tmpl.data());
    }
    PinWrapToLayout(src.data(), ww, wh, tmpl.empty() ? nullptr : tmpl.data(), out.data(), side);
    PinFillAround(out.data(), side, 0);
    jbyteArray a = env->NewByteArray(side * side * 4);
    if (a) env->SetByteArrayRegion(a, 0, side * side * 4, (const jbyte *)out.data());
    return a;
}

// A custom ball's photo (RGBA, w x h) from the menu: its sheet and icon made and saved (CustomBalls.inc).
static jstring JNICALL N_ballBuild(JNIEnv *env, jclass, jbyteArray jpx, jint w, jint h) {
    if (!jpx || w <= 0 || h <= 0 || env->GetArrayLength(jpx) < (jsize)w * h * 4) return NewJStr(env, BFBallBuild(nullptr, 0, 0));
    jbyte *p = env->GetByteArrayElements(jpx, nullptr);
    if (!p) return nullptr;
    Str out = BFBallBuild((const uint8_t *)p, w, h);
    env->ReleaseByteArrayElements(jpx, p, JNI_ABORT);
    return NewJStr(env, out);
}

// A turntable frame (index of count) of the custom ball page read last (CustomBalls.inc).
static jboolean JNICALL N_ballFrame(JNIEnv *env, jclass, jint index, jint count, jbyteArray jpx, jint w, jint h) {
    if (!jpx || w <= 0 || h <= 0 || env->GetArrayLength(jpx) < (jsize)w * h * 4) return JNI_FALSE;
    jbyte *p = env->GetByteArrayElements(jpx, nullptr);
    if (!p) return JNI_FALSE;
    bool ok = BFBallAddFrame(index, count, (const uint8_t *)p, w, h);
    env->ReleaseByteArrayElements(jpx, p, JNI_ABORT);
    return ok ? JNI_TRUE : JNI_FALSE;
}

// Your own picture (RGBA) for library ball id (CustomBalls.inc). JSON.
static jstring JNICALL N_ballPicture(JNIEnv *env, jclass, jint id, jbyteArray jpx, jint w, jint h) {
    if (!jpx || w <= 0 || h <= 0 || env->GetArrayLength(jpx) < (jsize)w * h * 4) return NewJStr(env, BFBallUsePicture(id, nullptr, 0, 0));
    jbyte *p = env->GetByteArrayElements(jpx, nullptr);
    if (!p) return nullptr;
    Str out = BFBallUsePicture(id, (const uint8_t *)p, w, h);
    env->ReleaseByteArrayElements(jpx, p, JNI_ABORT);
    return NewJStr(env, out);
}

// One picture of the drill screen's work (side 0 the grip, 1 the other side), as ARGB ints.
static jboolean JNICALL N_drillRender(JNIEnv *env, jclass, jint side, jint w, jint h, jintArray jout) {
    if (w <= 0 || h <= 0 || !jout || env->GetArrayLength(jout) < w * h) return JNI_FALSE;
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    if (!BFBallDrillRender(side, rgba.data(), w, h)) return JNI_FALSE;
    std::vector<jint> px((size_t)w * h);
    for (size_t i = 0; i < px.size(); i++) {
        const uint8_t *q = &rgba[i * 4];
        px[i] = (jint)(((uint32_t)q[3] << 24) | ((uint32_t)q[0] << 16) | ((uint32_t)q[1] << 8) | q[2]);
    }
    env->SetIntArrayRegion(jout, 0, (jsize)px.size(), px.data());
    return JNI_TRUE;
}

// One frame of the menu's spinning ball in use, as ARGB ints.
static jboolean JNICALL N_ballPreview(JNIEnv *env, jclass, jfloat angle, jint w, jint h, jintArray jout) {
    if (w <= 0 || h <= 0 || !jout || env->GetArrayLength(jout) < w * h) return JNI_FALSE;
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    if (!BFBallPreview(angle, rgba.data(), w, h)) return JNI_FALSE;
    std::vector<jint> px((size_t)w * h);
    for (size_t i = 0; i < px.size(); i++) {
        const uint8_t *q = &rgba[i * 4];
        px[i] = (jint)(((uint32_t)q[3] << 24) | ((uint32_t)q[0] << 16) | ((uint32_t)q[1] << 8) | q[2]);
    }
    env->SetIntArrayRegion(jout, 0, (jsize)px.size(), px.data());
    return JNI_TRUE;
}

static void JNICALL N_pinFill(JNIEnv *env, jclass, jbyteArray jpx, jint side, jboolean clean) {
    if (!jpx || side <= 0 || env->GetArrayLength(jpx) < side * side * 4) return;
    jbyte *p = env->GetByteArrayElements(jpx, nullptr);
    if (!p) return;
    PinFillAround((uint8_t *)p, side, clean ? 1 : 0);
    env->ReleaseByteArrayElements(jpx, p, 0);
}

// ---------------------------------------------------------------------------
// start-up
// ---------------------------------------------------------------------------
// Inside JNI_OnLoad, FindClass uses the class loader that is loading this library: the game's own, which
// also holds our classesN.dex.
static jclass FindAppClass(JNIEnv *env, const char *name) {
    jclass c = env->FindClass(name);
    if (env->ExceptionCheck() || !c) {
        env->ExceptionClear();
        LOGE("class %s not found - was the APK patched with tools/patch_apk.py (it adds BowlingPlus's dex)?", name);
        return nullptr;
    }
    return c;
}

static void StartJavaSide(JNIEnv *env) {
    jclass bp = FindAppClass(env, "com/bowlingplus/BP");
    jclass n = FindAppClass(env, "com/bowlingplus/N");
    if (!bp || !n) return;
    static const JNINativeMethod methods[] = {
        { (char *)"call", (char *)"(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;", (void *)N_call },
        { (char *)"tick", (char *)"()V", (void *)N_tick },
        { (char *)"drain", (char *)"()V", (void *)N_drain },
        { (char *)"logLine", (char *)"(Ljava/lang/String;Ljava/lang/String;)V", (void *)N_logLine },
        { (char *)"bytes", (char *)"(Ljava/lang/String;)[B", (void *)N_bytes },
        { (char *)"pinWrap", (char *)"([BII[BI)[B", (void *)N_pinWrap },
        { (char *)"pinFill", (char *)"([BIZ)V", (void *)N_pinFill },
        { (char *)"pinPreviewTexture", (char *)"([BI)V", (void *)N_pinPreviewTexture },
        { (char *)"pinPreviewRender", (char *)"(FII[I)Z", (void *)N_pinPreviewRender },
        { (char *)"ballBuild", (char *)"([BII)Ljava/lang/String;", (void *)N_ballBuild },
        { (char *)"ballFrame", (char *)"(II[BII)Z", (void *)N_ballFrame },
        { (char *)"ballPicture", (char *)"(I[BII)Ljava/lang/String;", (void *)N_ballPicture },
        { (char *)"ballPreview", (char *)"(FII[I)Z", (void *)N_ballPreview },
        { (char *)"drillRender", (char *)"(III[I)Z", (void *)N_drillRender },
    };
    if (env->RegisterNatives(n, methods, sizeof(methods) / sizeof(methods[0])) != JNI_OK) {
        env->ExceptionClear();
        LOGE("RegisterNatives failed");
        return;
    }
    sBP = (jclass)env->NewGlobalRef(bp);
    // A failed lookup leaves a NoSuchMethodError pending, and any further JNI call with an exception pending is
    // illegal (CheckJNI aborts the app), so check after every lookup.
    auto bridge = [&](const char *name, const char *sig) -> jmethodID {
        jmethodID m = env->GetStaticMethodID(bp, name, sig);
        if (env->ExceptionCheck() || !m) { env->ExceptionClear(); LOGE("BP.%s%s is missing", name, sig); return nullptr; }
        return m;
    };
    sUi = bridge("ui", "(Ljava/lang/String;Ljava/lang/String;)V");
    sAssetList = bridge("assetList", "()Ljava/lang/String;");
    sHttpTest = bridge("httpTest", "(Ljava/lang/String;)V");
    sPoke = bridge("poke", "()V");
    jmethodID boot = env->GetStaticMethodID(bp, "boot", "()V");
    if (env->ExceptionCheck() || !boot) { env->ExceptionClear(); LOGE("BP.boot missing"); return; }
    env->CallStaticVoidMethod(bp, boot);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
}

extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved) {
    sVM = vm;
    jint version = JNI_VERSION_1_6;
    // 1) Unity first, exactly as before
    void *orig = dlopen("libmain_orig.so", RTLD_NOW);
    if (!orig) {
        LOGE("libmain_orig.so not found (%s) - the APK wasn't patched with tools/patch_apk.py?", dlerror());
    } else if (auto onload = (jint (*)(JavaVM *, void *))dlsym(orig, "JNI_OnLoad")) {
        version = onload(vm, reserved);
    }
    // 2) BowlingPlus (never let a failure here stop the game)
    try {
        BFDnsHookStart();   // before the game's first server lookup
        JNIEnv *env = nullptr;
        if (vm->GetEnv((void **)&env, JNI_VERSION_1_6) == JNI_OK && env) StartJavaSide(env);
    } catch (...) {
        LOGE("start-up failed");
    }
    return version;
}
