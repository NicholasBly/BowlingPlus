// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). The per-frame tick that runs every feature, and the menu's status lines.
static void OilTick() {
    TIMED(OilBreakdownTick());                           // every frame (it watches for the end of a shot)
    TIMED(OilMirrorTick());                              // every frame (cheap texture check), full pass every 30
    if (sFrame % 30 != 0) return;
    TIMED(OilThicknessTick());
    TIMED(OilInvisibleTick());
    TIMED(OilCustomTick());
}

// ---------------------------------------------------------------------------
// Main loop + menu text
// ---------------------------------------------------------------------------
// Every feature's per-frame work, in order. BFEngineTick runs it through RunGuarded (iOS: that also catches an
// Objective-C exception, from UIKit or Foundation, so one bad frame never takes the game down).
static void TickAll() {
    try {
        TIMED(UpdateState());
        TIMED(TutorialTick());
        TIMED(StuckTick());
        TIMED(SpinnerTick());
        TIMED(DiagTick());
        TIMED(OilTick());
        TIMED(FpsTick());
        TIMED(PinTurnTick());
        TIMED(PinPhysTick());
        TIMED(PinToppleTick());
        TIMED(PinWakeTick());
        TIMED(PinTraceTick());
        TIMED(RateTick());
        TIMED(NoTapTick());
        TIMED(BgTick());
        TIMED(BannerTopTick());
        TIMED(PinImageTick());
        TIMED(BallCCDTick());
        TIMED(SpeedTick());
        TIMED(SpinTick());
        TIMED(Bp175Tick());
        TIMED(Bp177Tick());
        TIMED(Bp179Tick());
        TIMED(Bp181Tick());
        TIMED(SpareTick());
        TIMED(CurrentBallTick());
        TIMED(SkinDataTick());
        TIMED(SkinRefreshTick());
        TIMED(InHandFallbackTick());
        TIMED(CustomBallsTick());
        TIMED(RackPresetsTick());
        TIMED(ReleaseButtonsTick());
        TIMED(ArsenalTick());
    } catch (...) {
        BFLog("C++ exception in tick");
    }
}

void BFEngineTick(void) {
    sFrame++;
    if (sStartTime == 0) sStartTime = BFNow();
    if (gBFSafeMode) return;
    if (!N.ok) {
        static int attempts = 0;
        // hands off for the first 5 seconds while the game boots
        if (sFrame < 300 || sFrame % 30 != 0 || attempts > 200) return;
        if (!Ready()) return;
        attempts++;
        try { N.ok = Resolve(); } catch (...) { N.ok = false; BFLog("error while connecting to the game"); }
        gBFStatus.engineReady = N.ok;
        if (!N.ok) return;
    }
    double tick0 = TickNowUs();
    RunGuarded(TickAll);
    sTickTime.Add(TickNowUs() - tick0);
    sTickParts.EndFrame();
    sPrevLoc = sLoc;
}

Str BFStatusLine(void) {
    if (gBFSafeMode) return "Safe mode: the game didn't finish starting twice in a row, so BowlingPlus paused itself to keep the game working.";
    if (!gBFStatus.engineReady || !sSettled) return "Waiting for the game to finish loading...";
    if (sInTutorial) return "Tutorial: use the Skip tutorial button at the top right";
    if (gBFStatus.offline) return "Practice (offline): everything is active";
    if (gBFStatus.gameMode == MODE_COMPETE) return "Online match: fun stuff is paused";
    if (gBFStatus.gameMode == MODE_TUTORIAL) return "Tutorial: fun stuff is paused";
    return "Menus / online: fun stuff is paused";
}

Str BFBallLine(void) {
    std::vector<Str> lines;
    if (!sBallLine.empty()) lines.push_back(sBallLine);
    if (!gBF.textureFix) {
        lines.push_back("Skin fix: off");
        return StrJoin(lines, "\n");
    }
    switch (sPearlFail) {
        case PF_OK:      lines.push_back("Match Up Pearl: fixed (its burgundy art, from the game's own Pearl/Hybrid skin file)"); break;
        case PF_WAITING: lines.push_back("Match Up Pearl: waiting for the store data..."); break;
        case PF_NO_PEARL:lines.push_back("Match Up Pearl: not in the store list"); break;
        case PF_NO_SHEET:lines.push_back("Match Up Pearl: its skin file isn't in the game's catalog, fixed in your hand only"); break;
        default:         lines.push_back("Match Up Pearl: couldn't change the game data, fixed in your hand only"); break;
    }
    if (sBPFixed) lines.push_back("Match Up BP: fixed (its Black Pearl art; the game pointed it at a file that isn't in the app)");
    else if (sCurSkin == SKIN_BP && !sBPHasSkin && sPearlFail != PF_WAITING)
        lines.push_back("Match Up BP: no working skin found, drawn look-alike in your hand");
    return StrJoin(lines, "\n");
}

Str BFArsenalLine(void) {
    if (sQuery.empty()) return "Type part of a ball name and tap Search, then open the Arsenal.";
    if (sShown >= 0) return Fmt("Showing %d of %d balls for \"%s\"", sShown, sTotal, sQuery);
    return Fmt("Searching for \"%s\" - open the Arsenal", sQuery);
}

static float InvokeFloat(const MethodInfo *m, void *obj, float fallback) {
    bool ok = false;
    Il2CppObject *r = Invoke(m, obj, nullptr, &ok);
    return (ok && r) ? *(float *)Unbox(r) : fallback;
}

static Str PathInfo(int id) {                // "123 Text_X_Y.png" for the debug info
    if (id < 0) return "none";
    Str p = DlcPath(id);
    if (p.empty()) return Fmt("%d (not in catalog)", id);
    return Fmt("%d %s%s", id, StrLastPath(p), Shipped(id) == 0 ? " (NOT in app files)" : "");
}
