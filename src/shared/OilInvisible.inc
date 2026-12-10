// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Invisible oil: the oil drawing hidden and a random unlocked pattern every game (Practice).
// ---- 3) invisible oil: hidden drawing + a random unlocked built-in pattern every game ----
static int sInvisOrig = -1, sInvisCur = -1, sInvisPicks = 0;
static bool sOilWasDirty = false;
static Str sInvisNote;

static int RandomUnlockedOil(int avoid) {         // returns OIL_SELECTED value (1 + list index), or -1
    if (!sPmData) sPmData = StaticField(N.PracticeMgr, "_practiceData");
    void *pd = nullptr;
    if (sPmData) StaticRead(sPmData, &pd);
    static int oilDataOff = -2;
    if (pd && oilDataOff == -2) oilDataOff = FieldOffset(ClassOf(pd), "oil_data");
    Il2CppArray *arr = (pd && oilDataOff >= 0) ? At<Il2CppArray *>(pd, oilDataOff) : nullptr;
    ListView oils;
    if (!arr || !Len(arr) || !OilList(oils)) { sInvisNote = "couldn't read your unlocked patterns"; return -1; }
    static int idOff = -2, stOff = -2;
    std::vector<int> picks;
    for (size_t i = 0; i < Len(arr); i++) {
        void *e = Elem(arr, i);
        if (!e) continue;
        if (idOff == -2) { idOff = FieldOffset(ClassOf(e), "oil_id"); stOff = FieldOffset(ClassOf(e), "state"); }
        if (idOff < 0 || stOff < 0 || At<int>(e, stOff) != 2) continue;    // EOilState.Unlocked
        int oilId = At<int>(e, idOff);
        for (int k = 0; k < oils.size; k++) {
            void *d = oils.items[k];
            OilDescOffsets(d);
            if (d && sOdId >= 0 && At<int>(d, sOdId) == oilId && k + 1 != avoid) { picks.push_back(k + 1); break; }
        }
    }
    if (picks.empty()) { sInvisNote = "no other unlocked patterns"; return -1; }
    sInvisNote = Fmt("picks from your %lu unlocked patterns", (unsigned long)picks.size() + 1);
    return picks[arc4random_uniform((uint32_t)picks.size())];
}

// The oil used to flash on the lane for a moment after picking a ball: the game's SelectBall redraws the oil and shows it
// (OilMapGenerator.ReDrawOil), and this tick hid it again a frame later. Now, while invisible oil is on, the game's own
// "show oil pattern" setting is 0 in memory (not saved), so the game never shows it; it's restored (and saved) when
// invisible oil is turned off. gBF.oilShowOrig keeps the original across a crash.
static int sInvisShowOrig = 0;
static void OilInvisibleTick() {
    void *gen = OilGenerator();
    bool want = gBF.oilInvisible && InPracticeOil();
    bool safe = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN;
    if (!sInvisShowOrig && gBF.oilShowOrig > 0) sInvisShowOrig = gBF.oilShowOrig;   // (left over from a crash)
    if (want && sSettled && sMode == MODE_FUN) {
        int cur = GameSettingGet(4);                    // SHOW_OIL_PATTERN
        if (cur > 0 && GameSettingSet(4, 0, false)) {
            if (!sInvisShowOrig) sInvisShowOrig = cur;
            if (gBF.oilShowOrig != sInvisShowOrig) { gBF.oilShowOrig = sInvisShowOrig; BFSaveConfig(); }
            bool off = false;
            void *a[] = { &off };
            if (gen && N.OG_showOnLane) Invoke(N.OG_showOnLane, gen, a);   // hide what's on the lane now
            BFLog("invisible oil: %s", "the game's oil display is off while invisible oil is on");
        }
    }
    if (!want && sInvisShowOrig > 0 && safe && sSettled && sMode == MODE_FUN) {
        if (GameSettingSet(4, sInvisShowOrig, true)) {  // back, and saved (as the game's own settings menu does)
            sInvisShowOrig = 0;
            gBF.oilShowOrig = 0;
            BFSaveConfig();
            if (gen && N.OG_reloadRedraw && sInvisOrig <= 0) Invoke(N.OG_reloadRedraw, gen, nullptr);   // show it again
            BFLog("invisible oil: %s", "the game's oil display is back");
        }
    }
    if (!want) {
        if (sInvisOrig > 0 && safe && gen && N.OG_reloadRedraw) {   // put the pattern you picked back
            SetOilSelected(sInvisOrig);
            Invoke(N.OG_reloadRedraw, gen, nullptr);
            BFLog("invisible oil: off, back to your pattern");
        }
        if (safe) sInvisOrig = sInvisCur = -1;
        return;
    }
    if (gen && N.OG_isActive && N.OG_showOnLane && InvokeBool(N.OG_isActive, gen, nullptr, false)) {
        bool off = false;
        void *a[] = { &off };
        Invoke(N.OG_showOnLane, gen, a);
    }
    if (!safe || !gen || !N.OG_reloadRedraw) return;
    int sel = OilSelected();
    bool clean = LiveIsClean(CurrentOilDesc());
    bool newGame = sOilWasDirty && clean && !gBF.keepOil;   // Don't re-oil keeps the hidden pattern too
    sOilWasDirty = !clean;
    if (sel == sInvisCur && !newGame) return;
    if (sel != sInvisCur) sInvisOrig = sel;        // the pattern the game / lobby set
    int pick = RandomUnlockedOil(sInvisOrig);
    if (pick <= 0) { sInvisCur = sel; return; }
    SetOilSelected(pick);
    Invoke(N.OG_reloadRedraw, gen, nullptr);       // fresh oil for that pattern
    bool off = false;
    void *a[] = { &off };
    if (N.OG_showOnLane) Invoke(N.OG_showOnLane, gen, a);
    sInvisCur = pick;
    sInvisPicks++;
    BFLog("invisible oil: random unlocked pattern for this game");
}
