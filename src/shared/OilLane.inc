// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Oil basics: how the game's oil works, reading the lane's oil grid, when the oil features may run.
// ---------------------------------------------------------------------------
// Oil (practice)
// How the game's oil works (see VERIFIED_NOTES.md section 12):
//  - Each pattern is an OilDescription (OilDescriptionData.Oils) with a live grid OilMatrix
//    [board, row] and a clean copy _sourceOilMatrix. GameParams.OIL_SELECTED is 1 + its index.
//  - While the ball touches the lane, BallSoundManager moves 20% of the oil from the cell it just
//    left to the cell it's on (breakdown + carrydown). A new game copies the clean grid back.
//  - The lane shader draws the grid with u = 1 - x/_SizeX, which mirrors it left/right against the
//    physics (board = (x + W/2)/W * columns). Symmetric patterns hide it; the ball track and
//    carrydown show up on the wrong side. Fix: _SizeX < 0 and the oil texture on Repeat, so
//    u = 1 + x/_SizeX wraps to exactly x/_SizeX (the mesh spans 0..SizeX).
//  - Patterns are real Kegel lane-machine files, turned into the grid at runtime by the game's
//    Kegel engine: Drawer.drawFromFile -> Pattern (forward/reverse PatternLoadScreens of
//    start board, stop board, loads, speed) -> Units; OilMatrix[w,h] = Units[w + 1, h / 4].
// Everything here changes the game only in offline practice and is undone when you leave it.
// ---------------------------------------------------------------------------
struct OilGrid { void *arr = nullptr; float *data = nullptr; int w = 0, h = 0; };

static bool GridOf(void *arr, OilGrid &g) {      // float[,]: bounds at +0x10, data at +0x20
    g = OilGrid();
    if (!arr) return false;
    uint8_t *bounds = At<uint8_t *>(arr, 0x10);
    if (!bounds) return false;
    size_t d0 = *(size_t *)bounds, d1 = *(size_t *)(bounds + 0x10);
    if (d0 == 0 || d1 == 0 || d0 > 4096 || d1 > 65536) return false;
    g.arr = arr;
    g.w = (int)d0;
    g.h = (int)d1;
    g.data = (float *)((uint8_t *)arr + 0x20);
    return true;
}

static Ref sOilGen, sOilData;
static Seek sOilGenSeek;
static FieldInfo *sGpSel, *sGpMapW, *sGpMapH, *sDrPattern, *sDrUnits, *sOgColor, *sPmData;
static int sOdOils = -2, sOdMatrix = -2, sOdSource = -2, sOdSrcAsset = -2, sOdName = -2, sOdId = -2, sOdDist = -2, sOdVol = -2;

static void *OilGenerator() {
    void *g = sOilGen.get();
    if (!g) { g = SeekFirst(sOilGenSeek, N.tOilGen, 60, 300); sOilGen.set(g); }
    return g;
}

static bool OilList(ListView &lv) {
    void *d = sOilData.get();
    // (a search of everything in memory: when it finds nothing it waits, 0.5 s doubling up to 5 s, before the next.
    // 2.0.3: it searched on every call, every frame from Don't re-oil, while the game's pattern data wasn't loaded)
    static Seek seek;
    if (!d && N.tOilDescData && sFrame >= seek.next) {
        d = FirstAlive(FindAllLoaded(N.tOilDescData));
        sOilData.set(d);
        if (d) seek.wait = 0;
        else { seek.wait = seek.wait ? std::min(seek.wait * 2, 600) : 60; seek.next = sFrame + seek.wait; }
    }
    if (!d) return false;
    if (sOdOils == -2) sOdOils = FieldOffset(ClassOf(d), "Oils");
    return sOdOils >= 0 && ReadList(At<void *>(d, sOdOils), lv) && lv.size > 0;
}

static void OilDescOffsets(void *desc) {
    if (sOdMatrix != -2 || !desc) return;
    Il2CppClass *k = ClassOf(desc);
    sOdMatrix = FieldOffset(k, "OilMatrix");
    sOdSource = FieldOffset(k, "_sourceOilMatrix");
    sOdSrcAsset = FieldOffset(k, "_source");
    sOdName = FieldOffset(k, "LongName");
    sOdId = FieldOffset(k, "Id");
    sOdDist = FieldOffset(k, "Distance");
    sOdVol = FieldOffset(k, "Volume");
}

static int OilSelected() { int v = 0; if (!sGpSel) sGpSel = StaticField(N.GameParams, "OIL_SELECTED"); if (sGpSel) StaticRead(sGpSel, &v); return v; }
static void SetOilSelected(int v) { if (!sGpSel) sGpSel = StaticField(N.GameParams, "OIL_SELECTED"); if (sGpSel) StaticWrite(sGpSel, &v); }

static void *OilDescAt(int index) {
    ListView lv;
    if (!OilList(lv) || index < 0 || index >= lv.size) return nullptr;
    void *d = lv.items[index];
    OilDescOffsets(d);
    return d;
}
static void *CurrentOilDesc() { return OilDescAt(OilSelected() - 1); }

static bool LiveIsClean(void *desc) {             // live grid == clean grid (fresh oil, e.g. a new game)
    OilGrid live, src;
    if (!desc || sOdMatrix < 0 || sOdSource < 0) return false;
    if (!GridOf(At<void *>(desc, sOdMatrix), live) || !GridOf(At<void *>(desc, sOdSource), src)) return false;
    return live.w == src.w && live.h == src.h && memcmp(live.data, src.data, sizeof(float) * live.w * live.h) == 0;
}

static bool InPractice() {
    return sSettled && gBFStatus.offline && sMode == MODE_FUN && !sInTutorial;
}

// For the oil features a shot replay is still part of the practice game. (gBFStatus.offline is false
// while LOC_REPLAYER is up, which made custom/invisible oil restore the original pattern for the replay.)
static bool InPracticeOil() {
    return sSettled && sMode == MODE_FUN && !sInTutorial && (gBFStatus.offline || sLoc == LOC_REPLAYER);
}
