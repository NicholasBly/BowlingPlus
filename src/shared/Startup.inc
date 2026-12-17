// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Getting into the game: skip tutorial, don't get stuck connecting, the spinner watchdog, loading diagnostics.
// ---------------------------------------------------------------------------
// Skip tutorial
// A fresh install makes you play the tutorial before you can log in. The game already has a
// complete skip (TutorialManager.SkipTutorial: marks it done, restarts the lane, goes to the
// top screen in normal play). We just show a button for it.
// Careful: IsInTutorial() only checks the tutorial's "active stage", and SkipTutorial() never
// clears that, so it keeps saying yes after a skip (v1.1.0's button got stuck on screen).
// The game's own "tutorial completed" flag is the reliable part.
// ---------------------------------------------------------------------------
static Ref sTutorial;
static Seek sTutorialSeek;
static bool sInTutorial = false, sSkipRequested = false, sSkipDone = false;

void BFRequestSkipTutorial(void) { sSkipRequested = true; }

// SkipTutorial() leaves its active stage behind. That stage then "finishes" on your first
// throw, and the game's normal end-of-stage cleanup restarts the lane, kicking you back to the
// main menu once. We do that cleanup right away, like HandleTutorialStageEnded does:
// unhook the stage's OnStageEnded and clear _activeStage (every handler null-checks it).
static void ClearTutorialStage(void *tm) {
    if (!tm || N.tm_activeStage < 0) return;
    void *stage = At<void *>(tm, N.tm_activeStage);
    if (!stage) return;
    int ended = FieldOffset(ClassOf(stage), "OnStageEnded");
    if (ended >= 0) At<void *>(stage, ended) = nullptr;   // storing null needs no GC write barrier
    At<void *>(tm, N.tm_activeStage) = nullptr;
    BFLog("tutorial: cleared the stage SkipTutorial left behind");
}

static void TutorialTick() {
    if (!N.Tutorial || !N.TM_IsInTutorial) return;
    if (!sSkipRequested && sFrame % 30 != 0) return;
    void *tm = sTutorial.get();
    if (!tm && !sSkipDone) { tm = SeekFirst(sTutorialSeek, N.tTutorial, 60, 600); sTutorial.set(tm); }
    bool in = sSettled && tm && !sSkipDone && InvokeBool(N.TM_IsInTutorial, tm, nullptr, false);
    if (in && N.CSM_TutorialDone && InvokeBool(N.CSM_TutorialDone, nullptr, nullptr, false)) in = false;
    if (sSkipRequested) {
        sSkipRequested = false;
        if (in && N.TM_SkipTutorial) {
            BFLog("skipping the tutorial (the game's own SkipTutorial)");
            Invoke(N.TM_SkipTutorial, tm, nullptr);
            ClearTutorialStage(tm);
        }
        sSkipDone = true;     // never show the button again this session
        in = false;
    }
    if (in != sInTutorial) {
        sInTutorial = in;
        BFMenuSetSkipTutorialVisible(in);
    }
}

// ---------------------------------------------------------------------------
// Don't get stuck connecting
// With some networks (seen with NextDNS DNS-over-HTTPS) the connection neither works nor cleanly
// fails. The loading screen only offers its gray "play offline" button once the connector gives up
// for good (LoadingWindow.HandleServerDisconnected checks Connector.WithoutReconnect); otherwise it
// keeps reconnecting forever. The startup wait for the privacy SDK (InitState.WaitGDRPCallback)
// has no time limit either. With no internet at all both fail fast, which is why that case works.
// So we add the time limits the game is missing:
//  - loading screen on "connecting" for 30 s straight -> show the game's own offline section
//    (SwitchToSection(_offlineSection)). If the connection comes through later, the game
//    switches sections itself.
//  - privacy SDK silent for 20 s while no privacy page is on screen -> mark the wait done, which
//    is what happens when the SDK can't reach its server.
// ---------------------------------------------------------------------------
static Seek sLoadingWndSeek;
static Ref sLoadingWnd;   // (sCoreLoop is declared before UpdateState, which uses it)
static double sGdprWaitSince = 0, sConnectingSince = 0;
static int sUnstuckCount = 0;

static bool GOActive(void *go) {
    return go && N.GO_activeInHierarchy && InvokeBool(N.GO_activeInHierarchy, go, nullptr, false);
}

static bool SectionActive(void *lw, int off) { return off >= 0 && GOActive(At<void *>(lw, off)); }

static void StuckTick() {
    if (!gBF.unstick || sFrame % 30 != 0) return;
    double now = BFNow();

    // 1) startup wait for the privacy SDK
    if (!sSettled && N.MonoCoreLoop && N.InitState && N.mcl_sm >= 0 && N.sm_state >= 0 && N.is_gdpr >= 0) {
        void *mcl = sCoreLoop.get();
        if (!mcl) { mcl = SeekFirst(sCoreLoopSeek, N.tMonoCoreLoop, 30, 600); sCoreLoop.set(mcl); }
        void *sm = mcl ? At<void *>(mcl, N.mcl_sm) : nullptr;
        void *state = sm ? At<void *>(sm, N.sm_state) : nullptr;
        bool waiting = state && ClassOf(state) == N.InitState && !At<bool>(state, N.is_gdpr);
        if (!waiting || BFPrivacyPageVisible()) sGdprWaitSince = 0;   // never cut short a page you're reading
        else if (!sGdprWaitSince) sGdprWaitSince = now;
        else if (now - sGdprWaitSince > 20) {
            At<bool>(state, N.is_gdpr) = true;
            sGdprWaitSince = 0;
            sUnstuckCount++;
            BFLog("loading: privacy SDK silent for 20 s, carrying on (like with no internet)");
        }
    }

    // 2) loading screen stuck on "connecting"
    if (!N.LoadingWindow || !N.LW_Switch || N.lw_offline < 0) return;
    void *lw = sLoadingWnd.get();
    if (!lw && !sHealthy) { lw = SeekFirst(sLoadingWndSeek, N.tLoadingWindow, 60, 600); sLoadingWnd.set(lw); }   // gone for good once the game's up (FindAll costs ~4 ms)
    bool stuck = lw && (SectionActive(lw, N.lw_conn) || SectionActive(lw, N.lw_noConn)) &&
                 !SectionActive(lw, N.lw_offline) && !SectionActive(lw, N.lw_login) && !SectionActive(lw, N.lw_online);
    if (!stuck) { sConnectingSince = 0; return; }
    if (!sConnectingSince) { sConnectingSince = now; return; }
    if (now - sConnectingSince < 30) return;
    void *a[] = { At<void *>(lw, N.lw_offline) };
    Invoke(N.LW_Switch, lw, a);
    sConnectingSince = 0;   // if it goes back to "connecting", wait another 30 s
    sUnstuckCount++;
    BFLog("loading: stuck connecting for 30 s, showing the game's offline button");
}

// ---------------------------------------------------------------------------
// Spinner watchdog
// The white loading circle (Processing) shows while the game waits for a server answer
// (e.g. PracticeOil.HandleApplyClicked -> Processing.Show -> PracticeManager.PlayPractice ->
// Connector.Sender). It has no time limit, so a request lost on a dead connection spins forever.
// After 30 s we hide it (Processing.Hide until its count is 0; Hide floors the count at 0, so a
// late answer can't break the next spinner). You're back on the screen you came from and can retry.
// ---------------------------------------------------------------------------
static FieldInfo *sProcInst;
static double sSpinnerSince = 0;
static int sSpinnerCount = 0;

static void SpinnerTick() {
    if (sFrame % 30 != 0 || !sSettled || !N.Processing || !N.Proc_Hide || N.proc_count < 0) return;
    void *p = ReadStaticObj(sProcInst, N.Processing, "_instance");
    sSpinnerCount = (p && Alive(p)) ? At<int>(p, N.proc_count) : 0;
    if (!gBF.unstick || sSpinnerCount <= 0) { sSpinnerSince = 0; return; }
    double now = BFNow();
    if (!sSpinnerSince) { sSpinnerSince = now; return; }
    if (now - sSpinnerSince < 30) return;
    int was = sSpinnerCount;
    for (int i = 0; i < 10 && At<int>(p, N.proc_count) > 0; i++) Invoke(N.Proc_Hide, p, nullptr);
    sSpinnerSince = 0;
    sUnstuckCount++;
    BFLog("spinner: no server answer for 30 s, hid it so you can try again (count was %d)", was);
}

// ---------------------------------------------------------------------------
// Diagnostics: write the loading/connection state to the log whenever it changes
// (core loop state, loading screen sections, Connector + ReconnectManager statics, the
// Photon peer's server and protocol, iOS reachability, which game windows are open).
// Connector/ReconnectManager are only read once the game itself is using them (loading
// window up, or startup past InitState): reading a class's statics runs its static setup.
// The game's own Logger is turned up to "All" for the first 2 minutes so its messages land
// in the captured console output.
// ---------------------------------------------------------------------------
#include "LookDue.h"
static double sStartTime = 0;   // first engine tick (about when the game starts)
static Str sLastDiag, sLastWindows;
static Il2CppObject *sLobbyType = nullptr;     // 2.0.1: the home screen's window class (MainLobbyManager), from the windows scan
static Il2CppObject *sReleaseType = nullptr;   // ...and the "Set up release" window's (ReleaseManager; iOS's FindClass misses it)
static Ref sLobbyWnd;                          // 2.0.3: the home screen's window itself, once seen (no search to ask if it shows)
static std::atomic<int> sTapSeq{ 0 };          // 2.0.3: taps (BFReleaseTapAt sees every tap on both platforms)
static int sTapSeen = -1, sTapFrame = -100000; // ...the last one the game's thread saw, and its frame
static std::atomic<double> sTapAt{ 0 };        // ...and when the last tap was (BFNow; for the looks made from UI timers)

// The scan's window types worth keeping (by class name: the windows are all FloatinMenuWnd).
static void KeepWindowType(void *w) {
    const char *n = ClassName(ClassOf(w));
    if (!n) return;
    if (strcmp(n, "MainLobbyManager") == 0) { if (!sLobbyType) sLobbyType = TypeOf(ClassOf(w)); if (!sLobbyWnd.get()) sLobbyWnd.set(w); }
    if (!sReleaseType && strcmp(n, "ReleaseManager") == 0) { sReleaseType = TypeOf(ClassOf(w)); BFLog("release window: its class found by name"); }
}

// Worth searching the scene for a game window now (2.0.3: each search costs ~1 ms on a phone, ~4 ms on the emulator,
// and they ran on half-second timers): the game's windows open on a tap, so every 24 frames or more in the 2 s after
// one, and every 5 s besides. last: this caller's last look (its own, so the caller's own cadence never misses; a
// first build matched frame numbers to a pattern its callers' cadences never hit, and the release window was never
// found). Taps seen here are counted from the frame they were first noticed.
static bool WindowLookDue(int &last) {
    int seq = sTapSeq.load();
    if (seq != sTapSeen) { sTapSeen = seq; sTapFrame = sFrame; }
    if (!BPLookDue(sFrame, last, sTapFrame)) return false;   // (src/LookDue.h; tools/tests/lookdue)
    last = sFrame;
    return true;
}

// The game's home screen (its main lobby window) is up: the window kept from the windows scan, asked directly; a
// search for it only when it's gone (a new scene) and a look is due.
static bool MainLobbyUp() {
    void *w = sLobbyWnd.get();
    if (w && !Alive(w)) { sLobbyWnd.set(nullptr); w = nullptr; }
    static int last = -100000;
    if (!w && sLobbyType && WindowLookDue(last)) { w = FirstAlive(FindAll(sLobbyType)); sLobbyWnd.set(w); }
    return w && GOActive(GameObjectOf(w));
}
static FieldInfo *sCsState, *sCsConnecting, *sCsDoReconnect, *sCsDiscByServer, *sCsWithout, *sCsRedirect, *sCsPeer, *sCsRelays, *sCsClientApi, *sCsServerApi;
static FieldInfo *sRmState, *sRmCount, *sRmEnd, *sLgLevel, *sLgGlobal;
static int sLoggerOrig = -100;
static bool sLoggerRestored = false;

static int SInt(Il2CppClass *k, FieldInfo *&f, const char *name) {
    if (!k) return -99;
    if (!f) f = StaticField(k, name);
    int v = -99;
    if (f) StaticRead(f, &v);
    return v;
}
static int SBool(Il2CppClass *k, FieldInfo *&f, const char *name) {
    if (!k) return -1;
    if (!f) f = StaticField(k, name);
    uint8_t v = 0;
    if (!f) return -1;
    StaticRead(f, &v);
    return v ? 1 : 0;
}
static Str SStr(Il2CppClass *k, FieldInfo *&f, const char *name) {
    void *o = ReadStaticObj(f, k, name);
    return o ? Text(o) : Str("-");
}

static Str QueueStrings(void *q) {   // System.Collections.Generic.Queue<string>, read by field names
    if (!q) return "-";
    Il2CppClass *k = ClassOf(q);
    int arrOff = FieldOffset(k, "_array"), headOff = FieldOffset(k, "_head"), sizeOff = FieldOffset(k, "_size");
    if (arrOff < 0 || headOff < 0 || sizeOff < 0) return "?";
    Il2CppArray *arr = At<Il2CppArray *>(q, arrOff);
    int head = At<int>(q, headOff), size = At<int>(q, sizeOff);
    size_t len = Len(arr);
    if (!arr || size < 0 || len == 0 || (size_t)size > len || head < 0 || (size_t)head >= len) return "?";
    std::vector<Str> out;
    for (int i = 0; i < size && i < 8; i++) {
        void *s = ((void **)Data(arr))[((size_t)head + i) % len];
        out.push_back(s ? Text(s) : Str("?"));
    }
    return "[" + StrJoin(out, " ") + "]";
}

static void GameLoggerTick() {   // more game output for the first 2 minutes
    if (!N.GameLogger || sLoggerRestored) return;
    if (!sLgLevel) sLgLevel = StaticField(N.GameLogger, "CommonMaxLoggingLevel");
    if (!sLgLevel) return;
    static int levelOff = -2;
    void *global = ReadStaticObj(sLgGlobal, N.GameLogger, "Global");
    if (levelOff == -2) levelOff = FieldOffset(N.GameLogger, "_loggingLevel");
    if (sLoggerOrig == -100) {
        StaticRead(sLgLevel, &sLoggerOrig);
        BFLog("game logger: level was %d, set to 0 (All) for 2 minutes", sLoggerOrig);
    }
    int all = 0;
    if (BFNow() - sStartTime < 120) {
        StaticWrite(sLgLevel, &all);
        if (global && levelOff >= 0) At<int>(global, levelOff) = 0;
    } else {
        StaticWrite(sLgLevel, &sLoggerOrig);
        sLoggerRestored = true;
        BFLog("game logger: back to level %d", sLoggerOrig);
    }
}

static void DiagTick() {
    // twice a second while the game starts (the startup log); once the game is up, every 5 s is enough to log
    // a connection change
    // (2.0.3: on frame 45 of each cycle, not 0, where the other half-second jobs run; every 5 s once healthy, not 2)
    const int f = sFrame - 45;
    if (f < 0 || f % (sHealthy && !BFMenuVisible() ? 600 : 30) != 0) return;
    GameLoggerTick();
    // where startup is
    Str core = "-";
    bool pastInit = sSettled;
    void *mcl = sCoreLoop.get();
    if (!mcl) { mcl = SeekFirst(sCoreLoopSeek, N.tMonoCoreLoop, 30, 600); sCoreLoop.set(mcl); }
    void *sm = (mcl && N.mcl_sm >= 0) ? At<void *>(mcl, N.mcl_sm) : nullptr;
    void *state = (sm && N.sm_state >= 0) ? At<void *>(sm, N.sm_state) : nullptr;
    if (state) {
        core = ClassName(ClassOf(state));
        if (ClassOf(state) == N.InitState && N.is_gdpr >= 0) core += Fmt("(gdprDone=%d)", At<bool>(state, N.is_gdpr) ? 1 : 0);
        else pastInit = true;
    }
    void *lw = sLoadingWnd.get();
    if (!lw && !sHealthy) { lw = SeekFirst(sLoadingWndSeek, N.tLoadingWindow, 60, 600); sLoadingWnd.set(lw); }   // gone for good once the game's up (FindAll costs ~4 ms)
    Str load = "-";
    if (lw) {
        pastInit = true;
        load = Fmt("%c%c%c%c%c",
                SectionActive(lw, N.lw_noConn) ? 'N' : 'n', SectionActive(lw, N.lw_conn) ? 'C' : 'c', SectionActive(lw, N.lw_login) ? 'L' : 'l',
                SectionActive(lw, N.lw_online) ? 'O' : 'o', SectionActive(lw, N.lw_offline) ? 'F' : 'f');
    }
    Str conn = "(not started)";
    if (pastInit && N.Connector) {
        static const char *names[] = { "OFFLINE", "MASTER_CONNECTING", "MASTER_CONNECTED", "GAME_CONNECTING", "GAME_CONNECTED" };
        int st = SInt(N.Connector, sCsState, "_state");
        void *peer = ReadStaticObj(sCsPeer, N.Connector, "peer");
        Str server = "-";
        int proto = -1, v6 = -1;
        if (peer) {
            static int pbOff = -2;
            static const MethodInfo *isV6 = nullptr;
            if (pbOff == -2) pbOff = FieldOffset(ClassOf(peer), "peerBase");
            void *pb = pbOff >= 0 ? At<void *>(peer, pbOff) : nullptr;
            if (pb && !isV6) isV6 = FindMethod(ClassOf(pb), "get_IsIpv6", 0);
            if (pb && isV6) v6 = InvokeBool(isV6, pb, nullptr, false) ? 1 : 0;
            static const MethodInfo *addr = nullptr, *tp = nullptr;
            if (!addr) addr = FindMethod(ClassOf(peer), "get_ServerAddress", 0);
            if (!tp) tp = FindMethod(ClassOf(peer), "get_TransportProtocol", 0);
            if (addr) { void *sa = Invoke(addr, peer, nullptr); server = sa ? Text(sa) : Str("?"); }
            if (tp) proto = InvokeInt(tp, peer, nullptr, -1);
        }
        Str relays = QueueStrings(ReadStaticObj(sCsRelays, N.Connector, "_relays"));
        conn = Fmt("%s(%d) connecting=%d reconnect=%d discByServer=%d noReconnect=%d server=%s proto=%d ipv6=%d redirect=%s relays=%s api=%s/%s",
                st >= 0 && st <= 4 ? names[st] : "?", st, SBool(N.Connector, sCsConnecting, "_isConnecting"),
                SBool(N.Connector, sCsDoReconnect, "doReconnect"), SBool(N.Connector, sCsDiscByServer, "wasDiscByServer"),
                SBool(N.Connector, sCsWithout, "WithoutReconnect"), server, proto, v6, SStr(N.Connector, sCsRedirect, "redirectTo"), relays,
                SStr(N.Connector, sCsClientApi, "Client_API_Version"), SStr(N.Connector, sCsServerApi, "Server_API_Version"));
        if (N.Reconnect)
            conn += Fmt(" | reconnectMgr state=%d count=%d end=%d", SInt(N.Reconnect, sRmState, "reconnectState"),
                    SInt(N.Reconnect, sRmCount, "reconnectCount"), SInt(N.Reconnect, sRmEnd, "reconnectSequenceEnd"));
    }
    int reach = N.App_reach ? InvokeInt(N.App_reach, nullptr, nullptr, -1) : -1;   // 0 none, 1 cellular, 2 wifi
    Str diag = Fmt("core=%s | loading=%s | conn=%s | reach=%d | spinner=%d", core, load, conn, reach, sSpinnerCount);
    if (diag != sLastDiag) {
        sLastDiag = diag;
        BFLogEvent("game", diag);
    }
    // which game windows are open (every 2 s while the game starts; every 20 s once it's up: the scene search costs ~4 ms)
    if (f % (sHealthy ? 1200 : 120) == 0 && N.tFloatWnd) {
        std::vector<Str> names;
        Il2CppArray *all = FindAll(N.tFloatWnd);
        for (size_t i = 0; i < Len(all); i++) {
            void *w = Elem(all, i);
            if (Alive(w)) KeepWindowType(w);
            if (Alive(w) && GOActive(GameObjectOf(w))) names.push_back(ClassName(ClassOf(w)));
        }
        std::sort(names.begin(), names.end());
        Str list = names.empty() ? Str("(none)") : StrJoin(names, ", ");
        if (list != sLastWindows) {
            sLastWindows = list;
            BFLogEvent("ui", "windows open: " + list);
        }
    }
}
