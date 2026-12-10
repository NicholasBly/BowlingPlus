// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). High frame rate mode (120 FPS), and the 30 FPS cap while a BowlingPlus panel is open.
// ---------------------------------------------------------------------------
// 120 FPS mode
// The game takes its frame rate from a table in Client.Core.Constants: on phones MENU_FRAME_RATE
// = 30 and GAME_FRAME_RATE = 60 (the PC / Facebook GameRoom build used FB_FRAME_RATE = 200). We
// set the phone values to 120, so the game applies 120 itself at every screen change, and we
// re-apply it if anything sets a lower rate. iOS only allows more than 60 Hz when Info.plist has
// CADisableMinimumFrameDurationOnPhone = YES, which the patched IPA sets.
// ---------------------------------------------------------------------------
static FieldInfo *sGameFpsF, *sMenuFpsF;
static int sOrigGameFps = -1, sOrigMenuFps = -1;
static bool sFpsApplied = false;



static void SetTargetFps(int v) {
    void *a[] = { &v };
    Invoke(N.App_setFps, nullptr, a);
}

// High frame rate mode's target: the screen's top refresh rate at its resolution (BP.java: 120, 144 Hz...), or 120
// if that isn't known or the screen is a 60 Hz one (the mode then just asks for more than it can show)
static int HighFps() {
    int hz = BFScreenMaxHz();
    return hz >= 90 && hz <= 240 ? hz : 120;
}

// While a BowlingPlus panel (the menu, the oil library, the editor...) is open, the lane behind it is dimmed
// and not being played, but the game would keep drawing it at 60 or 120 FPS. That load shares the phone's GPU
// with the panel's own scrolling, which then stutters. So while a panel is open the game is capped to the
// 30 FPS it already uses for its own menus, and put back the moment the panel closes.
static int sOverlayRestoreFps = -1;     // the rate to go back to; -1 = not capped right now
static bool sOverlayWas = false;

static void OverlayFpsTick() {
    if (!sSettled || !N.App_setFps || !N.App_getFps) return;
    bool ov = BFOverlayVisible();
    bool change = ov != sOverlayWas;
    if (!change && !(ov && sFrame % 30 == 0)) return;   // only act on a change, or re-check once in a while
    sOverlayWas = ov;
    int cur = InvokeInt(N.App_getFps, nullptr, nullptr, -1);
    if (ov) {
        if (cur > 30) {
            if (sOverlayRestoreFps < 0) sOverlayRestoreFps = cur;
            SetTargetFps(30);
            if (change) BFLog("panel open: game capped to 30 FPS (was %d)", cur);
        }
    } else if (sOverlayRestoreFps > 0) {
        int back = (gBF.fps120 && sFpsApplied) ? HighFps() : sOverlayRestoreFps;
        SetTargetFps(back);
        BFLog("panel closed: game back to %d FPS", back);
        sOverlayRestoreFps = -1;
    }
}

static void FpsTick() {
    OverlayFpsTick();
    if (!sSettled || sFrame % 30 != 0 || !N.Constants || !N.App_setFps) return;
    if (!sGameFpsF) sGameFpsF = StaticField(N.Constants, "GAME_FRAME_RATE");
    if (!sMenuFpsF) sMenuFpsF = StaticField(N.Constants, "MENU_FRAME_RATE");
    if (!sGameFpsF || !sMenuFpsF) return;
    if (gBF.fps120) {
        if (!sFpsApplied) {
            StaticRead(sGameFpsF, &sOrigGameFps);
            StaticRead(sMenuFpsF, &sOrigMenuFps);
            int v = HighFps();
            StaticWrite(sGameFpsF, &v);
            StaticWrite(sMenuFpsF, &v);
            sFpsApplied = true;
            BFLog("high frame rate: frame rate table menu %d / game %d -> %d", sOrigMenuFps, sOrigGameFps, v);
        }
        int hi = HighFps();
        if (sOverlayRestoreFps < 0 && InvokeInt(N.App_getFps, nullptr, nullptr, hi) != hi) SetTargetFps(hi);   // (not while a panel has it capped)
    } else if (sFpsApplied) {
        int game = sOrigGameFps > 0 ? sOrigGameFps : 60, menu = sOrigMenuFps > 0 ? sOrigMenuFps : 30;
        StaticWrite(sGameFpsF, &game);
        StaticWrite(sMenuFpsF, &menu);
        SetTargetFps(game);   // the game sets its own value again at the next screen change
        sFpsApplied = false;
        if (sOverlayRestoreFps >= 0) sOverlayRestoreFps = game;   // a panel has it capped: closing it restores the normal rate, not 120
        BFLog("high frame rate: off, frame rate table back to %d / %d", menu, game);
    }
}

Str BFFpsLine(void) {
    // the screen must offer a fast mode (Android: BP.java asks the window for the fastest one while this is on), and on
    // iOS the app must allow it (CADisableMinimumFrameDurationOnPhone in Info.plist: FpsBlocked)
    long screenMax = BFScreenMaxHz();
    if (const char *why = FpsBlocked()) return why;
    if (screenMax > 0 && screenMax < 90) return Fmt("This screen tops out at %ld Hz.", screenMax);
    if (!gBF.fps120) return Fmt("Off: the game's normal 30 FPS menus / 60 FPS gameplay (this screen can do %ld Hz).", screenMax);
    if (!sFpsApplied) return "On: applies once the lane has loaded.";
    int cur = N.App_getFps ? InvokeInt(N.App_getFps, nullptr, nullptr, -1) : -1;
    return Fmt("On: game asks for %d FPS (screen max %ld Hz).", cur, screenMax);
}
