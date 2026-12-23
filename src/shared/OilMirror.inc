// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). The oil drawing on the side the physics uses (mirror fix), and the show-thickness colors.
// ---- 1) mirror fix ----
static int sIdSizeX = 0, sIdOilMap = 0;
static int sMirrorLanes = 0;

// The flip needs the oil texture on Repeat, but the game makes each pattern's texture on Clamp when it
// first shows it (GenerateRG16Texture; later redraws reuse it). So: every frame we check the lane's
// current texture, and in the background we create every pattern's texture once
// (OilMapGenerator.GetTextureForId) and set it, so swiping the pattern carousel never flashes blank.
static void SetOilWrap(void *tex) {
    if (!Alive(tex) || !N.T_getWrap || !N.T_setWrap) return;
    int wrap = gBF.oilMirrorFix ? 0 : 1;          // 0 Repeat, 1 Clamp (the game's own setting)
    if (InvokeInt(N.T_getWrap, tex, nullptr, -1) == wrap) return;
    void *a[] = { &wrap };
    Invoke(N.T_setWrap, tex, a);
}

static int sPrewarmNext = 0, sPrewarmFor = -1, sPrewarmDone = 0;
static void OilPrewarmStep() {
    ListView lv;
    if (!N.OG_texForId || !OilList(lv)) return;
    if (sPrewarmFor != (int)gBF.oilMirrorFix) { sPrewarmFor = gBF.oilMirrorFix; sPrewarmNext = 0; sPrewarmDone = 0; }
    for (int n = 0; n < 6 && sPrewarmNext < lv.size; n++, sPrewarmNext++) {
        int idx = sPrewarmNext;                   // the picture cache is keyed by list position, not OilDescription.Id
        void *a[] = { &idx };
        void *tex = Invoke(N.OG_texForId, nullptr, a);
        if (Alive(tex)) { SetOilWrap(tex); sPrewarmDone++; }
    }
}

// The shot replay draws the recorded oil into its own texture (ReplayerInterfaceManager.manageOilOnLane,
// field oilTexture), made on Clamp, so it needs the same treatment. The replayer's screen is only in the scene while a
// replay is open, so it's only looked for then (2.0.4: it was searched for every 5 s for as long as the game ran, ~1 ms on
// a phone and ~4 ms on the emulator each time, and a replay could play for up to 5 s before it was found).
static Ref sReplayer;
static Seek sReplayerSeek;
static void ReplayOilTick() {
    if (!N.tReplayer || N.ri_oilTex < 0) return;
    void *r = sReplayer.get();
    if (!r) {
        if (sLoc != LOC_REPLAYER) { sReplayerSeek = Seek(); return; }     // the next replay: looked for on its first frame
        r = SeekFirst(sReplayerSeek, N.tReplayer, 6, 60);
        sReplayer.set(r);
    }
    if (r) SetOilWrap(At<void *>(r, N.ri_oilTex));
}

// redraw one pattern's cached picture (carousel previews and the lane use these)
static void ReloadOilIndex(int idx) {
    void *gen = OilGenerator();
    if (!gen || idx < 0) return;
    if (N.OG_reloadById) { void *a[] = { &idx }; Invoke(N.OG_reloadById, gen, a); }
    else if (N.OG_reloadCurrent) Invoke(N.OG_reloadCurrent, gen, nullptr);
    if (N.OG_texForId) { void *a[] = { &idx }; SetOilWrap(Invoke(N.OG_texForId, nullptr, a)); }
}

static void *sLaneTex[16];
static int sIdOilHue = 0;
static float sHueShown = -1;                      // the hue BowlingPlus last put on the lane (-1 = game's own)

// Oil color: the lane shader only takes a hue (_OilHue; it uses full saturation and brightness).
static void ApplyHueTo(void *mat) {
    if (gBF.oilHue < 0 || !sIdOilHue || !N.M_getFloatI || !N.M_setFloatS) return;
    void *ga[] = { &sIdOilHue };
    bool ok = false;
    Il2CppObject *boxed = Invoke(N.M_getFloatI, mat, ga, &ok);
    float cur = (ok && boxed) ? *(float *)Unbox(boxed) : -2;
    if (fabsf(cur - gBF.oilHue) < 0.0005f) return;
    float v = gBF.oilHue;
    void *sa[] = { NewString("_OilHue"), &v };
    Invoke(N.M_setFloatS, mat, sa);
}

// The mirror fix needs the oil texture on Repeat, and this game only has Unity's one wrap setting for both
// directions (set_wrapModeU / V are stripped). Along the lane that wraps the far edge onto the foul-line row:
// the GPU blends the two over the last half row, which drew a thin line of heavy oil, in the oil color,
// behind the pins. The shader's lane coordinate is y / _SizeY and the lane surface ends exactly at 1, so
// _SizeY is made a hair longer: the far edge then stops inside the last row, short of the wrap. For a
// 240-row map that's 0.25% (the drawing ends about an inch short at 40 ft). Looks only: the oil you bowl
// on is the game's grid, which this doesn't touch. The game's own value is kept per material and put back
// when the mirror fix is off.
static struct { void *mat; float base; } sSizeY[16];
static int sIdSizeY = 0, sSizeYRows = 0;
static float sSizeYScale = 1.0f;

static void LaneLengthFix(void *mat, void *tex) {
    if (!sIdSizeY && N.Sh_propToId) { void *a[] = { NewString("_SizeY") }; sIdSizeY = InvokeInt(N.Sh_propToId, nullptr, a, 0); }
    void *ha[] = { NewString("_SizeY") };
    if (!sIdSizeY || !InvokeBool(N.M_hasProp, mat, ha, false)) return;
    void *ga[] = { &sIdSizeY };
    bool ok = false;
    Il2CppObject *boxed = Invoke(N.M_getFloatI, mat, ga, &ok);
    if (!ok || !boxed) return;
    float v = *(float *)Unbox(boxed);
    int slot = -1, empty = -1;
    for (int j = 0; j < 16; j++) {
        if (sSizeY[j].mat == mat) { slot = j; break; }
        if (!sSizeY[j].mat && empty < 0) empty = j;
    }
    if (slot < 0) {                                // first time we see this material: its value is the game's
        static int sNextSlot = 0;
        if (v == 0) return;
        slot = empty >= 0 ? empty : (sNextSlot++ % 16);   // full: reuse the oldest entry
        sSizeY[slot].mat = mat; sSizeY[slot].base = v;
    }
    float base = sSizeY[slot].base;
    int rows = (N.T_getH && Alive(tex)) ? InvokeInt(N.T_getH, tex, nullptr, 0) : 0;
    if (rows < 16) rows = 240;                     // the game's maps are 240 rows (4 per foot over 60 ft)
    float scale = gBF.oilMirrorFix ? rows / (rows - 0.6f) : 1.0f;   // last sample lands 0.1 row inside the edge
    sSizeYRows = rows; sSizeYScale = scale;
    float want = base * scale;
    if (fabsf(v - want) > fabsf(base) * 1e-5f) {
        void *sa[] = { NewString("_SizeY"), &want };
        Invoke(N.M_setFloatS, mat, sa);
    }
}

static void OilMirrorTick() {
    if (!sSettled || !N.R_getSharedMat || !N.M_hasProp || !N.M_getFloatI || !N.M_setFloatS) return;
    bool full = sFrame % 30 == 0;
    void *gen = OilGenerator();
    ListView lines;
    if (!gen || N.og_lines < 0 || !ReadList(At<void *>(gen, N.og_lines), lines)) return;
    if (!sIdSizeX && N.Sh_propToId) {
        void *a1[] = { NewString("_SizeX") };
        sIdSizeX = InvokeInt(N.Sh_propToId, nullptr, a1, 0);
        void *a2[] = { NewString("_OilMap") };
        sIdOilMap = InvokeInt(N.Sh_propToId, nullptr, a2, 0);
        void *a3[] = { NewString("_OilHue") };
        sIdOilHue = InvokeInt(N.Sh_propToId, nullptr, a3, 0);
    }
    if (!sIdOilMap) return;
    int lanes = 0;
    for (int i = 0; i < lines.size && i < 16; i++) {
        void *r = lines.items[i];
        if (!Alive(r)) continue;
        void *mat = Invoke(N.R_getSharedMat, r, nullptr);
        if (!Alive(mat)) continue;
        if (N.M_getTexI) {                         // every frame: a new texture on the lane gets Repeat at once
            void *ta[] = { &sIdOilMap };
            void *tex = Invoke(N.M_getTexI, mat, ta);
            if (tex != sLaneTex[i]) { sLaneTex[i] = tex; SetOilWrap(tex); }
        }
        ApplyHueTo(mat);                           // every frame, so the game can't put its own color back
        if (!full) { lanes++; continue; }
        void *ha[] = { NewString("_SizeX") };
        if (!InvokeBool(N.M_hasProp, mat, ha, false)) continue;
        void *ga[] = { &sIdSizeX };
        bool ok = false;
        Il2CppObject *boxed = Invoke(N.M_getFloatI, mat, ga, &ok);
        if (!ok || !boxed) continue;
        float v = *(float *)Unbox(boxed);
        float want = gBF.oilMirrorFix ? -fabsf(v) : fabsf(v);
        if (v != want && v != 0) {
            void *sa[] = { NewString("_SizeX"), &want };
            Invoke(N.M_setFloatS, mat, sa);
        }
        if (N.M_getTexI) {
            void *ta[] = { &sIdOilMap };
            SetOilWrap(Invoke(N.M_getTexI, mat, ta));
        }
        LaneLengthFix(mat, sLaneTex[i]);
        lanes++;
    }
    sMirrorLanes = lanes;
    if (gBF.oilHue < 0 && sHueShown >= 0) {       // back to the game's own color
        if (N.OG_updateColor) Invoke(N.OG_updateColor, gen, nullptr);
        sHueShown = -1;
    } else if (gBF.oilHue >= 0) sHueShown = gBF.oilHue;
    if (sLoc == LOC_REPLAYER || full) ReplayOilTick();   // its texture only matters in the replayer
    if (full) OilPrewarmStep();
}

// ---- 2) show breakdown after every shot ----
static int sOilPrevLoc = -1;
static int sBreakdownRedraws = 0;

static void OilBreakdownTick() {
    int prev = sOilPrevLoc;
    sOilPrevLoc = sLoc;
    if (!gBF.oilBreakdown || gBF.oilInvisible || !InPracticeOil() || !N.OG_reloadCurrent) return;
    bool shotDone = (prev == LOC_THROWING || prev == LOC_ON_PINDECK || prev == LOC_REPLAYER) &&
                    (sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN);
    if (!shotDone) return;
    void *gen = OilGenerator();
    if (!gen) return;
    Invoke(N.OG_reloadCurrent, gen, nullptr);     // redraws from the live grid if it changed
    sBreakdownRedraws++;
}

