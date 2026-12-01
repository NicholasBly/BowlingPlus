// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). The game's own settings, and the 9-pin no-tap game mode (Practice).
// ---- the game's own settings, for the game modes ----
// What the game has (1.907): GameParams.GetSetting(type) reads the current mode's GameSettings (GameParams._allSettings,
// a Dictionary<GameModes, GameSettings>; mode NONE (4) reads another mode). GameParams.SetSetting saves to disk
// (GameSettings.SaveState); GameSettings.SetSetting on the mode's own object changes memory only. SettingType:
// G_SOUNDS 0, OFF_CROSSOVER 1, CHANGE_OIL 2, CHANGE_LANE 3, SHOW_OIL_PATTERN 4, LIFT_BUMPERS 5, FRAME_COUNT 6 ...
// OilMapGenerator.IsActive = GetSetting(SHOW_OIL_PATTERN) > 0 && player level > 2, and ReDrawOil only shows the oil when
// it's active, so with that setting at 0 in memory the game never puts the oil on the lane.
static const MethodInfo *sGsGet = nullptr, *sGsSetMem = nullptr, *sGsSetSaved = nullptr, *sGsItem = nullptr;
static Il2CppClass *sGsParams = nullptr;
static void *GameSettingsNow() {
    if (!sGsParams) sGsParams = FindClass("", "GameParams");
    if (!sGsParams) return nullptr;
    void *dict = nullptr;
    static FieldInfo *all = nullptr;
    if (!all) all = StaticField(sGsParams, "_allSettings");
    if (!all) return nullptr;
    StaticRead(all, &dict);
    if (!dict) return nullptr;
    if (!sGsItem) sGsItem = XM(ClassOf(dict), "get_Item", 1);
    int mode = sMode;
    void *a[] = { &mode };
    bool ok = false;
    void *gs = sGsItem ? (void *)Invoke(sGsItem, dict, a, &ok) : nullptr;
    if (!ok || !gs) return nullptr;
    if (!sGsGet) {
        sGsGet = XM(ClassOf(gs), "GetSetting", 1);
        sGsSetMem = XM(ClassOf(gs), "SetSetting", 2);
        sGsSetSaved = XM(sGsParams, "SetSetting", 2);
    }
    return gs;
}
static int GameSettingGet(int type) {
    void *gs = GameSettingsNow();
    void *a[] = { &type };
    return gs && sGsGet ? InvokeInt(sGsGet, gs, a, -1) : -1;
}
static bool GameSettingSet(int type, int value, bool save) {   // save: through GameParams (as the game's own menu does)
    void *gs = GameSettingsNow();
    if (!gs) return false;
    void *a[] = { &type, &value };
    bool ok = false;
    if (save && sGsSetSaved) Invoke(sGsSetSaved, nullptr, a, &ok);
    else if (sGsSetMem) Invoke(sGsSetMem, gs, a, &ok);
    return ok;
}

// ---- game mode: 9-pin no-tap (Practice) ----
// What the game has (1.907, RunPsycsTest's update, constructor values): after a throw, once every pin is slower than
// sleepVelocity (0.1 m/s) or asleep, it sets `end` and counts `_curTimeout` down from `_timeout` (1.5 s), then calls
// endThrought, which reads each pin's position and up direction, builds the standing list and scores the throw
// (InfoScreenManager.ProcessThrow); `_globalTimeout` (3.5 s) ends it anyway if the pins never settle.
// No-tap: on a ball from a full rack, as soon as `end` is set with exactly one pin standing, BowlingPlus pushes that pin
// back toward the pit (it slides and tips over) well inside the 1.5 s, so the game counts 10 and scores its own strike.
// If it's somehow still up with 0.4 s to go, it's put under the deck, where the game keeps the pins that are down.
static int sNtEndOff = -2, sNtCurOff = -2;
static bool sNtThrow = false, sNtFull = false, sNtHandled = false;
static int sNtPin = -1, sNtKnocks = 0, sNtFallbacks = 0;

static bool NtPinStanding(int i, void *go) {
    float lean = TurnPinLean(i);
    if (lean < 0 || lean > 20.0f) return false;
    bool ok = false;
    void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return false;
    BFVec3 p = *(BFVec3 *)Unbox(pb);
    return p.z > -0.05f && p.z < 0.1f && p.y < 19.2f && p.y > 17.5f;   // upright, on the deck
}

static void NoTapTick() {
    bool want = gBF.noTap9 && gBFStatus.offline && sSettled && sTurnKeep;
    if (!want) { sNtThrow = false; return; }
    void *rpt = sRPT.get();
    if (!rpt || !N.RB_setVel) return;
    if (sNtEndOff == -2) {
        char tn[64];
        Il2CppClass *k = ClassOf(rpt);
        sNtEndOff = FieldTypeName(k, "end", tn, sizeof(tn)) && !strcmp(tn, "System.Boolean") ? FieldOffset(k, "end") : -1;
        sNtCurOff = FieldTypeName(k, "_curTimeout", tn, sizeof(tn)) && !strcmp(tn, "System.Single") ? FieldOffset(k, "_curTimeout") : -1;
    }
    if (sNtEndOff < 0 || sNtCurOff < 0) return;
    if (sLoc == LOC_THROWING && !sNtThrow) {             // a throw: was the rack before it full?
        bool full = sTurnCount == 10;
        for (int i = 0; i < sTurnCount; i++) if (!sTurnHave[i] || !sTurnWasUp[i]) full = false;
        sNtThrow = true;
        sNtFull = full;
        sNtHandled = false;
        sNtPin = -1;
    }
    if (sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER) sNtThrow = false;
    if (!sNtThrow || !sNtFull || !At<bool>(rpt, sNtEndOff)) return;
    Il2CppArray *kegs = TurnKegels();
    if (!kegs || Len(kegs) != 10) return;
    if (!sNtHandled) {
        sNtHandled = true;
        int standing = 0, which = -1;
        for (int i = 0; i < 10; i++) {
            void *go = Elem(kegs, i);
            if (Alive(go) && NtPinStanding(i, go)) { standing++; which = i; }
        }
        if (standing != 1) return;
        void *rb = GetComp(Elem(kegs, which), N.tRigidbody);
        if (!rb) return;
        BFVec3 push = { 0.0f, 1.3f, 0.0f };             // toward the pit: friction at the base tips it over
        void *a[] = { &push };
        Invoke(N.RB_setVel, rb, a);
        sNtPin = which;
        sNtKnocks++;
        char msg[96];
        snprintf(msg, sizeof(msg), "9 on the first ball: the %d pin goes over for the strike", which + 1);
        BFLog("9-pin no-tap: %s", (const char *)msg);
        return;
    }
    if (sNtPin < 0) return;
    float left = At<float>(rpt, sNtCurOff);
    void *go = Elem(kegs, sNtPin);
    if (left < 0.4f && Alive(go) && NtPinStanding(sNtPin, go)) {   // still up: put it where the game keeps down pins
        bool ok = false;
        void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
        Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
        static const MethodInfo *setPos = XM(X.Transform, "set_position", 1, "UnityEngine.Vector3");
        if (ok && pb && setPos) {
            BFVec3 p = *(BFVec3 *)Unbox(pb);
            p.z = -200.0f;
            void *a[] = { &p };
            Invoke(setPos, tr, a);
            sNtFallbacks++;
            BFLog("9-pin no-tap: %s", "the pin stayed up: put it down");
        }
        sNtPin = -1;
    }
}

static void NoTapDebug(char *buf, size_t size) {
    snprintf(buf, size, "9-pin no-tap: on=%d fields=%d/%d knocked over=%d put down=%d", gBF.noTap9 ? 1 : 0, sNtEndOff, sNtCurOff, sNtKnocks, sNtFallbacks);
}
