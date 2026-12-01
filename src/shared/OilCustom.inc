// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Custom oil patterns: the game's Kegel engine, our copy of its drawing, Kegel-accurate oil, Start from.
// ---- 4) custom patterns through the game's Kegel engine ----
static Json sCustomPattern;                       // set by the pattern library; null = off
static Str sCustomAppliedId;                      // "" = nothing applied
static ObjRef sCustomTarget;
static int sCustomTargetIdx = -1;               // its list position (the picture cache's key)
static Json sLastKegel;                           // what the engine computed for the custom pattern (oil report)
static Str sOilReportSource;
static int sLastKegelBase = -1;
static std::vector<float> sCustomBackup;
static Str sCustomNote;

static void *TemplateAsset(int index) {           // a real pattern file, for the machine settings
    void *d = OilDescAt(index);
    if (!d) d = OilDescAt(0);
    return (d && sOdSrcAsset >= 0) ? At<void *>(d, sOdSrcAsset) : nullptr;
}

static bool KegelSteps(void *pattern, const Json *fwd, const Json *rev) {
    static int fOff = -2, rOff = -2;
    if (fOff == -2) { fOff = FieldOffset(ClassOf(pattern), "mForward"); rOff = FieldOffset(ClassOf(pattern), "mReverse"); }
    void *lists[2] = { fOff >= 0 ? At<void *>(pattern, fOff) : nullptr, rOff >= 0 ? At<void *>(pattern, rOff) : nullptr };
    const Json *steps[2] = { fwd, rev };
    for (int d = 0; d < 2; d++) {
        void *list = lists[d];
        if (!list) return false;
        const MethodInfo *clear = FindMethod(ClassOf(list), "Clear", 0), *add = FindMethod(ClassOf(list), "Add", 5);
        if (!clear || !add) return false;
        Invoke(clear, list, nullptr);
        for (const Json &s : Items(steps[d])) {
            if (s.size() < 4) continue;
            int start = s[0].i(), stop = s[1].i(), loads = s[2].i(), speed = s[3].i();
            // the engine works out a step's end from loads x speed; zero-load (travel only) steps use this
            float ef = s.size() > 4 ? s[4].f() : 0;
            void *a[] = { &start, &stop, &loads, &speed, &ef };
            Invoke(add, list, a);
        }
    }
    return true;
}

static Json KegelReadSteps(void *list) {          // [[start, stop, loads, speed, endFeet], ...]
    ListView lv;
    Json out = Json::Arr();
    if (!list || !ReadList(list, lv)) return out;
    static int sO = -2, eO, lO, pO;
    static const MethodInfo *ef = nullptr;
    for (int i = 0; i < lv.size; i++) {
        void *ls = lv.items[i];
        if (!ls) continue;
        if (sO == -2) {
            Il2CppClass *k = ClassOf(ls);
            sO = FieldOffset(k, "mStart"); eO = FieldOffset(k, "mStop"); lO = FieldOffset(k, "mLoads"); pO = FieldOffset(k, "mSpeed");
            ef = FindMethod(k, "get_EndFootage", 0);
        }
        if (sO < 0) break;
        bool ok = false;
        Il2CppObject *f = ef ? Invoke(ef, ls, nullptr, &ok) : nullptr;
        out.push(JNums({ (double)At<int>(ls, sO), (double)At<int>(ls, eO), (double)At<int>(ls, lO), (double)At<int>(ls, pO),
                         ok && f ? (double)*(float *)Unbox(f) : 0.0 }));
    }
    return out;
}

// Runs the game's Kegel engine. With no steps (null), returns the template pattern's own steps.
// drop = the sheet's "Reverse Brush Drop" in feet (Pattern.mTravel, 0xC4). Graph3DReverse only lays a
// reverse step's oil if that step ends short of it, so a custom pattern must not inherit the template's
// value. 0 = keep the template's.
static Json KegelRun(int templateIndex, const Json *fwd, const Json *rev, int drop) {
    if (!N.D_drawFromFile || !N.D_graphF || !N.D_graphR || !N.Drawer) return Json();
    void *asset = TemplateAsset(templateIndex);
    if (!asset) return Json();
    void *a[] = { asset };
    bool ok = false;
    Invoke(N.D_drawFromFile, nullptr, a, &ok);
    if (!ok) return Json();
    void *pattern = ReadStaticObj(sDrPattern, N.Drawer, "mPattern");
    if (!pattern) return Json();
    static int travOff = -2;
    if (travOff == -2) travOff = FieldOffset(ClassOf(pattern), "mTravel");
    int templateDrop = travOff >= 0 ? At<int>(pattern, travOff) : -1;
    if ((fwd || rev) && drop > 0 && travOff >= 0) At<int>(pattern, travOff) = drop;
    int usedDrop = travOff >= 0 ? At<int>(pattern, travOff) : -1;
    if (fwd || rev) {
        if (!KegelSteps(pattern, fwd, rev)) return Json();
        OilGrid u;
        if (!GridOf(ReadStaticObj(sDrUnits, N.Drawer, "Units"), u)) return Json();
        memset(u.data, 0, sizeof(float) * u.w * u.h);
        Invoke(N.D_graphF, nullptr, nullptr, &ok);
        if (!ok) return Json();
        Invoke(N.D_graphR, nullptr, nullptr, &ok);
        if (!ok) return Json();
    }
    OilGrid u;
    if (!GridOf(ReadStaticObj(sDrUnits, N.Drawer, "Units"), u)) return Json();
    int w = 0, h = 0;
    if (!sGpMapW) sGpMapW = StaticField(N.GameParams, "OIL_MAP_WIDTH");
    if (!sGpMapH) sGpMapH = StaticField(N.GameParams, "OIL_MAP_LENGTH");
    if (sGpMapW) StaticRead(sGpMapW, &w);
    if (sGpMapH) StaticRead(sGpMapH, &h);
    if (w <= 0 || h <= 0 || w > 1024 || h > 16384) return Json();
    std::vector<float> grid((size_t)w * h);
    float *g = grid.data(), maxv = 0, sum = 0;
    for (int x = 0; x < w; x++)
        for (int y = 0; y < h; y++) {               // OilDescription.Parce: OilMatrix[w,h] = Units[w + 1, h / 4]
            int ux = x + 1, uy = y / 4;
            float v = (ux < u.w && uy < u.h) ? u.data[(size_t)ux * u.h + uy] : 0;
            g[(size_t)x * h + y] = v;
            maxv = fmaxf(maxv, v);
            sum += v;
        }
    void *fl = nullptr, *rl = nullptr;
    static int fOff = -2, rOff = -2;
    if (fOff == -2) { fOff = FieldOffset(ClassOf(pattern), "mForward"); rOff = FieldOffset(ClassOf(pattern), "mReverse"); }
    if (fOff >= 0) fl = At<void *>(pattern, fOff);
    if (rOff >= 0) rl = At<void *>(pattern, rOff);
    Json r = Json::Obj();
    r.set("w", w); r.set("h", h); r.set("grid", Json::FloatsOf(std::move(grid))); r.set("max", maxv); r.set("sum", sum);
    r.set("fwd", KegelReadSteps(fl)); r.set("rev", KegelReadSteps(rl)); r.set("drop", usedDrop); r.set("tdrop", templateDrop);
    return r;
}

// ---- BowlingPlus's copy of the game's Kegel drawing (Kegel.Drawer.Graph3DForward / Graph3DReverse) ----
// Decoded instruction by instruction and checked against the game on device (1.4.1 oil report: every
// sampled cell matched). Custom patterns are drawn with this instead of going through the game's
// PatternLoadScreens.Add, which rejects forward travel (zero-load) steps and places the first reverse
// step at a template setting (Pattern 0xC8), so sheets came out wrong. Here every step's distance is
// the sheet's (exact patterns) or the engine's own "new math" (patterns made in the editor).
struct KStep { int start, stop, loads, speed; float end; float ul = 50; };   // ul: the step's microliters per board

static int NetRound(double x) {                   // .NET Math.Round: halves go to the even number
    double f = floor(x), d = x - f;
    if (d == 0.5) return ((long long)f % 2 == 0) ? (int)f : (int)f + 1;
    return (int)floor(x + 0.5);
}

// Step ends: exact = the sheet's "End" column; otherwise LoadScreen.get_EndFootage's new math.
static void KegelEnds(const Json *fwdIn, const Json *revIn, bool exact, std::vector<KStep> &fwd, std::vector<KStep> &rev) {
    float prev = 0;
    bool first = true;
    for (int d = 0; d < 2; d++) {
        for (const Json &a : Items(d == 0 ? fwdIn : revIn)) {
            if (a.size() < 4) continue;
            KStep k = { a[0].i(), a[1].i(), a[2].i(), a[3].i(), a.size() > 4 ? a[4].f() : 0,
                        a.size() > 5 && a[5].f() > 0 ? a[5].f() : 50.f };
            if (k.speed <= 0) continue;
            if (!exact && k.loads != 0) {
                float dist = k.loads * k.speed * 17.f / 120.f;
                if (d == 0) k.end = first ? (k.loads - 1) * k.speed * 17.f / 120.f : prev + dist;
                else { k.end = prev - dist; if (k.end < 1.f) k.end = 0; }
            }
            prev = k.end;
            first = false;
            (d == 0 ? fwd : rev).push_back(k);
        }
    }
}

// fillGaps (BowlingPlus improvement, custom patterns only): the game only carries oil past a board's
// LAST oiled foot. A pattern that skips a board and comes back to it (2026 PBA Regional 37: 7L-7R, then
// 4L-9R; Kegel's "Start 5 and Stop 15" calibration pattern: alternating 2 ft bars) leaves it bare in
// between. Kegel draws those feet as buffed, a thin film. They get the same film the game's own transfer
// ends at (the board's loads so far x 1.5), never more than the oil on either side, before the reverse pass.
static void KegelDraw(const std::vector<KStep> &fwd, const std::vector<KStep> &rev, int travel, float U[41][60], bool fillGaps) {
    memset(U, 0, sizeof(float) * 41 * 60);
    float spd[61] = {}, buff[39] = {};
    int last[39] = {}, loads[39] = {};
    static bool cov[41][60];
    static int lsum[41][60];                       // loads a board has had once the oil head covers this foot
    memset(cov, 0, sizeof(cov));
    memset(lsum, 0, sizeof(lsum));
    auto put = [&](int b, int r, float v) { if (b >= 0 && b < 41 && r >= 0 && r < 60) U[b][r] = v; };
    auto get = [&](int b, int r) -> float { return (b >= 0 && b < 41 && r >= 0 && r < 60) ? U[b][r] : 0.f; };
    // forward
    int cur = 0, prevEnd = -1, end = 0;
    for (const KStep &k : fwd) {
        end = NetRound(k.end);
        float sp = (float)k.speed;
        if (k.loads != 0) {
            if (cur <= end) {
                for (int r = cur; r <= end; r++) {
                    if (r <= 60) spd[r] = sp;
                    for (int b = k.start; b <= k.stop; b++) {
                        put(b, r, 339.f / sp);
                        if (b >= 0 && b < 41 && r >= 0 && r < 60) {
                            cov[b][r] = true;
                            lsum[b][r] = (b < 39 ? loads[b] : 0) + k.loads;
                        }
                        if (r == end && b >= 0 && b < 39) { last[b] = end; loads[b] += k.loads; }
                    }
                }
                for (int b = 2; b <= 38; b++)       // boards this step doesn't oil keep building machine time
                    if (b < k.start || b > k.stop) buff[b] += (float)(end - prevEnd) / sp;
            }
        } else {                                  // travel: no oil, machine time for every board
            for (int b = 2; b <= 38; b++) {
                buff[b] += (float)(end - prevEnd) / sp;
                if (last[b] == 0) last[b] = cur;
            }
            for (int r = cur; r <= end && r <= 60; r++) spd[r] = sp;
        }
        cur = end + 1;
        prevEnd = end;
    }
    // transfer brush: each board fades from its last oiled foot to loads x 1.5 at the pattern's end
    int endRow = end;
    for (int b = 2; b <= 38; b++) {
        put(b, endRow, loads[b] * 1.5f);
        float slope = buff[b] != 0 ? (get(b, endRow) - get(b, last[b])) / buff[b] : 0.f;
        for (int r = last[b] + 1; r < endRow; r++) put(b, r, get(b, r - 1) + (spd[r] > 0 ? slope / spd[r] : 0.f));
    }
    if (fillGaps) {
        for (int b = 2; b <= 38; b++) {
            int p = -1;
            for (int r = 0; r <= endRow && r < 60; r++) {
                if (!cov[b][r]) continue;
                if (p >= 0 && r - p > 1) {            // feet p+1 .. r-1 were skipped by the oil head
                    float film = fminf(lsum[b][p] * 1.5f, fminf(U[b][p], U[b][r]));
                    for (int q = p + 1; q < r; q++) if (U[b][q] == 0) U[b][q] = film;
                }
                p = r;
            }
        }
    }
    // reverse: new = 2 x old + 339 / speed; only steps ending short of the reverse brush drop pick
    // their own boards (others keep the previous step's); a travel step to the foul line still oils
    int bs = 0, be = 0, row = 0;
    for (const KStep &k : rev) {
        int e = NetRound(k.end);
        float add = 339.f / (float)k.speed;
        if (k.loads >= 1) {
            if (e < travel) { bs = k.start; be = k.stop; }
            if (row >= e && bs <= be)
                for (int r = row; r >= e; r--) for (int b = bs; b <= be; b++) put(b, r, 2 * get(b, r) + add);
            row = e - 1;
        } else if (k.loads == 0 && e >= 1) {
            row = e - 1;
        } else if (e == 0) {
            if (row >= 0 && bs <= be)
                for (int r = row; r >= 0; r--) for (int b = bs; b <= be; b++) put(b, r, 2 * get(b, r) + add);
        } else {
            row = e - 1;
        }
    }
}

// custom = a BowlingPlus pattern: fill skipped gaps, and put Kegel's left boards on the bowler's left.
// The game's own grids have lane column 0 on the bowler's RIGHT (OilMatrix[w] = Units[w + 1]), so its
// Kegel patterns are mirrored; device screenshots of 2026 PBA Regional 37 (lopsided: 2L-6R, 4L-9R)
// showed the left-side features on the right. custom = false reproduces the game exactly (self-check).
// ---- Kegel-accurate oil, v2 (custom patterns, "Kegel-accurate oil" on) ----
// Everything below was measured from Kegel's own charts and files (2025 U.S. Open #4, 2017 SEA Games Long,
// 2026 Regional 37, the Start 5 / Stop 15 calibration pattern; see VERIFIED_NOTES.md "Kegel's chart"):
//  * Geometry is continuous. A load travels speed x 0.14 ft (14 in/s = 1.96 ft per load), the first step of
//    the forward pass counts loads - 1, and a step covers exactly [previous end, end]. The sheet's whole-foot
//    "10 -> 14" is that rounded for display (it is 9.80 -> 13.72). The lane's oil map has 4 rows per foot, so
//    edges land within 0.125 ft and a partly covered row gets its share of the oil.
//  * Oil per foot per board = 339 / speed x uL / 50 (the game's density, Kegel's own for 50 uL), added for
//    every pass over a cell. Reverse oil counts only below the reverse brush drop.
//  * The final travel to the foul line carries the last loaded reverse step's oil down the front of the lane
//    (over that step's boards), like the brush on a real machine.
//  * A brushed film covers EVERY board from 2 to 38 (also boards the oil head never crossed) from the foul
//    line to the pattern distance: strongest at the foul line, fading linearly, then a lighter tier from the
//    reverse brush drop to the distance. Kegel's chart draws exactly this under the passes.
//  * No scaling to the game's total: the units are the game's own single-pass units (a 50 uL pass at 14 in/s
//    is 24), so the oil amounts are the sheet's, not inflated.
static const float kFilmFront = 25.f;           // film at the foul line, in game oil units (about one 50 uL pass)
static float KegelDensity(const KStep &k) { return k.speed > 0 ? 339.f / k.speed * (k.ul / 50.f) : 0.f; }

// Step ends from the sheet's loads and speeds. precise: the given ends are exact (Kegel's .Pattern file, the
// collection): use them as they are. Otherwise (PDF / text / editor) the loaded steps are recomputed with
// Kegel's rule and only the travel destinations (zero-load steps) are taken from the sheet.
static void KegelExactChainV(const std::vector<KStep> &fwdIn, const std::vector<KStep> &revIn, int drop, bool precise,
                             std::vector<KStep> &fwd, std::vector<KStep> &rev) {
    float pos = 0;
    bool first = true;
    for (KStep k : fwdIn) {
        if (k.speed <= 0) continue;
        if (k.loads > 0 && !precise) k.end = pos + fmaxf(0, (float)(first ? k.loads - 1 : k.loads)) * k.speed * 0.14f;
        if (k.end < pos) k.end = pos;              // oil never goes back up the lane in the forward pass
        pos = k.end;
        first = false;
        fwd.push_back(k);
    }
    float rpos = 0;
    bool started = false;
    for (KStep k : revIn) {
        if (k.speed <= 0) continue;
        if (k.loads > 0) {
            if (!started) { rpos = drop > 0 ? (float)drop : pos; started = true; }
            if (!precise) k.end = rpos - k.loads * k.speed * 0.14f;
        } else if (started && k.end > rpos) k.end = rpos;   // a travel never goes back up either
        if (k.end < 0) k.end = 0;
        started = true;
        rpos = k.end;
        rev.push_back(k);
    }
}

static std::vector<KStep> KegelParseSteps(const Json *in) {
    std::vector<KStep> out;
    for (const Json &a : Items(in)) {
        if (a.size() < 4) continue;
        out.push_back({ a[0].i(), a[1].i(), a[2].i(), a[3].i(), a.size() > 4 ? a[4].f() : 0,
                        a.size() > 5 && a[5].f() > 0 ? a[5].f() : 50.f });
    }
    return out;
}

static void KegelDrawExactK(const std::vector<KStep> &fwd, const std::vector<KStep> &rev, int drop, int feet, float V[41][240]) {
    memset(V, 0, sizeof(float) * 41 * 240);
    float lastFwd = 0;
    for (const KStep &k : fwd) lastFwd = fmaxf(lastFwd, k.end);
    float dist = feet > 0 ? (float)feet : ceilf(lastFwd);
    if (dist > 60.f) dist = 60.f;
    float dropEff = (drop > 0 && drop < dist) ? (float)drop : dist;
    // [boards b0..b1] x [ft a..b] += v, each 0.25 ft row by the share of it the interval covers
    auto addRect = [&](int b0, int b1, float a, float b, float v) {
        a = fmaxf(a, 0.f);
        b = fminf(b, 60.f);
        if (b <= a || v == 0) return;
        int r0 = (int)floorf(a * 4.f), r1 = (int)ceilf(b * 4.f) - 1;
        for (int r = r0; r <= r1 && r < 240; r++) {
            float lo = fmaxf(a, r / 4.f), hi = fminf(b, (r + 1) / 4.f);
            float cov = (hi - lo) * 4.f;
            if (cov <= 0) continue;
            for (int bd = b0; bd <= b1; bd++) if (bd >= 1 && bd <= 39) V[bd][r] += v * cov;
        }
    };
    // the brushed film, boards 2..38 (Kegel's chart: strongest at the foul line, lighter past the brush drop)
    auto film = [&](float ft) -> float {
        float fa = kFilmFront * (1.f - 0.01177f * ft);
        if (ft < dropEff) return fa;
        float atDrop = 0.6f * kFilmFront * (1.f - 0.01177f * dropEff), atEnd = 0.27f * kFilmFront;
        return dist > dropEff ? atDrop + (atEnd - atDrop) * (ft - dropEff) / (dist - dropEff) : atDrop;
    };
    for (int r = 0; r < 240; r++) {
        float ft = (r + 0.5f) / 4.f;
        if (ft >= dist) break;
        float f = film(ft);
        for (int bd = 2; bd <= 38; bd++) V[bd][r] += f;
    }
    float prev = 0;
    for (const KStep &k : fwd) {                   // forward passes: [previous end, end]
        if (k.loads > 0) addRect(k.start, k.stop, prev, k.end, KegelDensity(k));
        prev = k.end;
    }
    float p = drop > 0 ? (float)drop : dist;       // reverse passes: [end, previous end], below the brush drop
    bool haveLast = false;
    int lb0 = 0, lb1 = -1;
    float ldens = 0;
    for (const KStep &k : rev) {
        if (k.loads > 0) {
            float hi = drop > 0 ? fminf(p, (float)drop) : p;
            addRect(k.start, k.stop, k.end, hi, KegelDensity(k));
            haveLast = true; lb0 = k.start; lb1 = k.stop; ldens = KegelDensity(k);
        } else if (k.end < 0.5f && haveLast) {     // the last travel to the foul line: the brush carries the last load down
            addRect(lb0, lb1, 0.f, p, ldens);
        }
        p = k.end;
    }
}

static Json KegelDrawPattern(const Json *fwdIn, const Json *revIn, int drop, bool exact, bool custom, int feet = 0, bool precise = false) {
    std::vector<KStep> fwd, rev;
    bool kegel2 = custom;                          // BowlingPlus patterns always use the Kegel-accurate model
    static float U[41][60], V[41][240];
    if (kegel2) {                                  // Kegel-accurate v2: exact distances, 0.25 ft rows, full-lane film
        KegelExactChainV(KegelParseSteps(fwdIn), KegelParseSteps(revIn), drop, precise, fwd, rev);
        KegelDrawExactK(fwd, rev, drop, feet, V);
    } else {                                       // the game's own model
        KegelEnds(fwdIn, revIn, exact, fwd, rev);
        KegelDraw(fwd, rev, drop > 0 ? drop : 60, U, custom);
    }
    int w = 0, h = 0;
    if (!sGpMapW) sGpMapW = StaticField(N.GameParams, "OIL_MAP_WIDTH");
    if (!sGpMapH) sGpMapH = StaticField(N.GameParams, "OIL_MAP_LENGTH");
    if (sGpMapW) StaticRead(sGpMapW, &w);
    if (sGpMapH) StaticRead(sGpMapH, &h);
    if (w <= 0 || h <= 0 || w > 1024 || h > 16384) { w = 39; h = 240; }
    std::vector<float> grid((size_t)w * h);
    float *g = grid.data(), maxv = 0, sum = 0;
    for (int x = 0; x < w; x++)
        for (int y = 0; y < h; y++) {               // like OilDescription.Parce: OilMatrix[w,h] = Units[w + 1, h / 4]
            int board = custom ? w - x : x + 1;
            float v = 0;
            if (board >= 0 && board < 41) {
                if (kegel2) v = V[board][y * 240 / h];            // the map's rows are the model's rows (4 per foot)
                else if (y / 4 < 60) v = U[board][y / 4];
            }
            g[(size_t)x * h + y] = v;
            maxv = fmaxf(maxv, v);
            sum += v;
        }
    Json fo = Json::Arr(), ro = Json::Arr();
    for (const KStep &k : fwd) fo.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, k.ul }));
    for (const KStep &k : rev) ro.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, k.ul }));
    Json r = Json::Obj();
    r.set("w", w); r.set("h", h); r.set("grid", Json::FloatsOf(std::move(grid))); r.set("max", maxv); r.set("sum", sum);
    r.set("fwd", fo); r.set("rev", ro); r.set("drop", drop > 0 ? drop : 60); r.set("tdrop", drop); r.set("feet", feet);
    return r;
}

// Engine self-check for the oil report: draw one of the game's own patterns with our copy (its steps and
// brush drop as the game reads them) and compare with the game's own drawing.
static Str KegelSelfCheck(int index) {
    Json game = KegelRun(index, nullptr, nullptr, 0);
    if (game.isNull()) return "self-check: couldn't read the pattern";
    Json ours = KegelDrawPattern(&game["fwd"], &game["rev"], game["tdrop"].i(), true, false);
    const Json &a = game["grid"], &b = ours["grid"];
    if (!a.fl || !b.fl || a.fl->size() != b.fl->size()) return "self-check: size mismatch";
    const float *x = a.fl->data(), *y = b.fl->data();
    size_t n = a.fl->size(), bad = 0;
    float worst = 0;
    for (size_t i = 0; i < n; i++) { float d = fabsf(x[i] - y[i]); if (d > 0.05f) bad++; worst = fmaxf(worst, d); }
    return Fmt("self-check vs game's own drawing of pattern %d: max diff %.3f, %zu of %zu cells differ", index + 1, worst, bad, n);
}

static void KeepOilReleaseFor(void *desc);   // 1.7.7 block: Don't re-oil's clean grid goes back before custom oil changes a pattern
static void RestoreCustom() {
    KeepOilReleaseFor(sCustomTarget.get());
    void *d = sCustomTarget.get();
    OilGrid src, live;
    if (d && sOdSource >= 0 && GridOf(At<void *>(d, sOdSource), src) && (size_t)src.w * src.h == sCustomBackup.size()) {
        memcpy(src.data, sCustomBackup.data(), sizeof(float) * sCustomBackup.size());
        if (sOdMatrix >= 0 && GridOf(At<void *>(d, sOdMatrix), live) && live.w == src.w && live.h == src.h)
            memcpy(live.data, src.data, sizeof(float) * sCustomBackup.size());
        ReloadOilIndex(sCustomTargetIdx);         // redraw THAT pattern's picture, not whichever is current
        BFLog("custom oil: the original pattern is back");
    }
    sCustomTarget.set(nullptr);
    sCustomTargetIdx = -1;
    sCustomBackup.clear();
    sCustomAppliedId.clear();
}

static void OilCustomTick() {
    bool want = !sCustomPattern.isNull() && InPracticeOil() && !gBF.oilInvisible;
    void *cur = CurrentOilDesc();
    bool safe = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN;
    Str pid = sCustomPattern["id"].str();
    if (!sCustomAppliedId.empty() && (!want || cur != sCustomTarget.get() || pid != sCustomAppliedId)) {
        if (!want || safe) RestoreCustom();
    }
    if (!want || !sCustomAppliedId.empty() || !cur || !safe || sOdSource < 0 || sOdMatrix < 0) return;
    OilGrid src, live;
    if (!GridOf(At<void *>(cur, sOdSource), src) || !GridOf(At<void *>(cur, sOdMatrix), live) || src.w != live.w || src.h != live.h) return;
    // Build from the pattern's own starting template, never from the pattern it replaces: the template's
    // machine settings would leak in and the same custom pattern would look different on each host.
    ListView ol;
    int base = sCustomPattern["base"].i();
    if (!OilList(ol) || base < 0 || base >= ol.size) base = 0;
    Json r = KegelDrawPattern(&sCustomPattern["fwd"], &sCustomPattern["rev"], sCustomPattern["drop"].i(),
                              sCustomPattern["exact"].truthy(), true,
                              sCustomPattern["feet"].i(), sCustomPattern["precise"].truthy());
    sLastKegel = r;
    sLastKegelBase = base;
    const Json &grid = r["grid"];
    if (r["w"].i() != src.w || r["h"].i() != src.h || !grid.fl || grid.fl->size() != (size_t)src.w * src.h) {
        sCustomNote = "couldn't build the pattern";
        sCustomAppliedId = pid.empty() ? Str("?") : pid;      // don't retry every tick
        return;
    }
    KeepOilReleaseFor(cur);                       // the source grid must be the pattern's own, not Don't re-oil's worn one
    if (!GridOf(At<void *>(cur, sOdSource), src)) return;
    sCustomBackup.assign(src.data, src.data + (size_t)src.w * src.h);
    memcpy(src.data, grid.fl->data(), sizeof(float) * grid.fl->size());    // a new game copies this clean grid back, so it stays
    memcpy(live.data, grid.fl->data(), sizeof(float) * grid.fl->size());
    sCustomTarget.set(cur);
    sCustomTargetIdx = OilSelected() - 1;
    sCustomAppliedId = pid.empty() ? Str("?") : pid;
    sCustomNote.clear();
    ReloadOilIndex(sCustomTargetIdx);
    BFLog("custom oil: \"%s\" is on the lane", sCustomPattern["name"].str());
}

// ---- 4b) the game's own patterns as Kegel steps (the editor's "Start from") ----
// The game builds its 48 patterns with its simplified Kegel engine, but each still carries its real Kegel file
// (OilDescription._source, a TextAsset). The pattern editor can start a custom pattern from one of them.
static std::map<int, Json> sBuiltinSpec;      // null = its file couldn't be read
static int sBuiltinFails = 0;

static const Json *BuiltinSpec(int idx, void *desc) {
    if (idx < 0 || idx >= 64 || !desc) return nullptr;
    auto found = sBuiltinSpec.find(idx);
    if (found != sBuiltinSpec.end()) return found->second.isNull() ? nullptr : &found->second;
    OilDescOffsets(desc);
    Json spec;
    void *ta = sOdSrcAsset >= 0 ? At<void *>(desc, sOdSrcAsset) : nullptr;
    if (Alive(ta) && N.TA_getText) {
        Str text = Text(Invoke(N.TA_getText, ta, nullptr));
        if (!text.empty()) {
            std::vector<std::string> lines = StrSplit(text, "\n");
            KegelFile f = KegelParseLines(lines);
            if (f.ok) {
                Json fw = Json::Arr(), rv = Json::Arr();
                for (const KegelFileStep &k : f.fwd) fw.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, (double)f.ul }));
                for (const KegelFileStep &k : f.rev) rv.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, (double)f.ul }));
                Str nm = sOdName >= 0 ? Text(At<void *>(desc, sOdName)) : Str();
                spec = Json::Obj();
                spec.set("fwd", fw); spec.set("rev", rv); spec.set("drop", f.drop); spec.set("feet", f.feet); spec.set("ul", f.ul);
                spec.set("name", nm.empty() ? Str("pattern") : nm);
            }
        }
    }
    Json &slot = sBuiltinSpec[idx];
    slot = spec;
    if (spec.isNull()) { sBuiltinFails++; BFLog("built-in oil pattern %d: couldn't read its Kegel file, it keeps the game's drawing", idx + 1); return nullptr; }
    return &slot;
}

Json BFOilBuiltinSpec(int idx) {                  // for the editor's "Start from"
    void *d = OilDescAt(idx);
    const Json *s = d ? BuiltinSpec(idx, d) : nullptr;
    return s ? *s : Json();
}
