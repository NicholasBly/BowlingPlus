// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.7.7: realistic oil (wear, carrydown, ball types), don't re-oil, oil rings on the ball, wipe.
// ---- 1.7.7: realistic oil, don't re-oil, oil rings ----
// Practice only. The model is src/OilWear.h (tools/tests/oil), the ball types
// src/BallCovers.h (tools/tests/balls), the decisions below are checked by tools/tests/keepoil.
//  - Realistic oil (gBF.oilReal): every frame of a throw, the ball's contact walks the current pattern's live grid
//    (OilMatrix) through ow::Step, by the ball's cover, speed and spin; the game's own push (displacement_percent)
//    is 0 meanwhile and put back after. The lane's drawing is refreshed after each shot.
//  - Each ball (by item id) keeps the oil on its surface between throws; an oily ball grips a little less. The one
//    writer of InventaryData.rpmFactor is OwGripTick (the RPM boost's grip times the oily-ball grip).
//  - Don't re-oil (gBF.keepOil): after each shot the worn live grid is copied into the pattern's _sourceOilMatrix
//    (its clean grid kept here first), so the game's new-game reset puts the worn lane back. A different pattern,
//    Re-oil now, switching it off or leaving Practice puts the clean grid back. The worn lane is also saved to
//    kept_oil.bin and comes back the next time Practice opens with the same pattern.
#include "OilWear.h"
#include "BallCovers.h"
#include "TinyPng.h"
#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <vector>

static std::string OwFilePath(const char *name) { return BFDataDir() + "/" + name; }   // files/BowlingPlus (Library/Application Support on iOS)

static void OwLog(const char *fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    BFLog("%s", (const char *)buf);
}

// ---- keep-oil decisions (begin)
// Pure decisions (tools/tests/keepoil cuts this part out and runs it).
enum { KEEP_NONE = 0, KEEP_SAVE = 1, KEEP_REOIL = 2, KEEP_RELEASE = 3 };
struct KeepIn { bool on = false, practice = false, haveBackup = false, keyChanged = false, shotEnded = false, reoil = false; };
// What Don't re-oil does this frame: keep the worn lane (SAVE), fresh oil (REOIL), or put the clean grid back (RELEASE).
static int KeepOilDecide(const KeepIn &k) {
    if (!k.practice || !k.on) return k.haveBackup ? KEEP_RELEASE : KEEP_NONE;   // leaving Practice / switched off
    if (k.haveBackup && k.keyChanged) return KEEP_RELEASE;                     // a different pattern
    if (k.reoil) return KEEP_REOIL;
    if (k.shotEnded) return KEEP_SAVE;
    return KEEP_NONE;
}
// The game's own oil push (displacement_percent) is 0 only while realistic oil runs in Practice (its replays included).
static bool OwDispZero(bool oilReal, bool practice) { return oilReal && practice; }
// InventaryData.rpmFactor's one writer multiplies these: the RPM boost's grip and the oily-ball grip, each while active.
static float OwGripWant(bool spinActive, float spinGrip, bool ringActive, float ringGrip) {
    return (spinActive ? spinGrip : 1.0f) * (ringActive ? ringGrip : 1.0f);
}
// ---- keep-oil decisions (end)

static const float kOwWearScale[3] = { 1.0f, 2.0f, 4.0f };   // Wear speed: Real, Faster, Fastest
static const float kOwBallRadius = 0.1085f;

// ---- the game's pieces: its oil push, the lane's size (found by name; fallbacks are the scene's lane)
static FieldInfo *sOwDisp = nullptr;
static int sOwResolved = 0;                 // 0 not yet, 1 done
static float sOwDispOrig = -1;              // the game's value while BowlingPlus holds it at 0
static char sOwDispWhere[120] = "not looked up yet";
static float sOwLaneW = 1.054f, sOwLaneL = 18.288f;
static char sOwLaneFrom[120] = "the scene's lane (fallback)";

// A static float field of k by one of `names`, if it holds a value in [lo, hi].
static FieldInfo *OwStaticFloat(Il2CppClass *k, const char *const *names, float lo, float hi, float *out, const char **used) {
    if (!k) return nullptr;
    for (int i = 0; names[i]; i++) {
        char tn[64] = "";
        if (FieldTypeName(k, names[i], tn, sizeof(tn)) && strcmp(tn, "System.Single") != 0) continue;
        FieldInfo *f = StaticField(k, names[i]);
        if (!f) continue;
        float v = -1;
        StaticRead(f, &v);
        if (v >= lo && v <= hi) { *out = v; *used = names[i]; return f; }
    }
    return nullptr;
}

static void OwResolve() {
    if (sOwResolved) return;
    sOwResolved = 1;
    static const char *const kDisp[] = { "displacement_percent", nullptr };
    static const char *const kOwners[] = { "BallSoundManager", "OilMapGenerator", "OilHeightToFriction", "GameParams", "RunPsycsTest", nullptr };
    for (int i = 0; kOwners[i] && !sOwDisp; i++) {
        float v = 0;
        const char *used = nullptr;
        sOwDisp = OwStaticFloat(FindClass("", kOwners[i]), kDisp, 0.0f, 1.0f, &v, &used);
        if (sOwDisp) snprintf(sOwDispWhere, sizeof(sOwDispWhere), "%s.displacement_percent (the game's %.2f)", kOwners[i], v);
    }
    if (!sOwDisp) snprintf(sOwDispWhere, sizeof(sOwDispWhere), "displacement_percent not found: the game's own push stays on too");
    static const char *const kW[] = { "LANE_WIDTH", "laneWidth", "ROAD_WIDTH", "roadWidth", "LANE_W", "TRACK_WIDTH", nullptr };
    static const char *const kL[] = { "LANE_LENGTH", "laneLength", "ROAD_LENGTH", "roadLength", "LANE_L", "TRACK_LENGTH", nullptr };
    float w = 0, l = 0;
    const char *uw = nullptr, *ul = nullptr;
    if (OwStaticFloat(N.GameParams, kW, 0.9f, 1.2f, &w, &uw)) sOwLaneW = w;
    if (OwStaticFloat(N.GameParams, kL, 17.0f, 19.5f, &l, &ul)) sOwLaneL = l;
    snprintf(sOwLaneFrom, sizeof(sOwLaneFrom), "width %.3f (%s), length %.3f (%s)", sOwLaneW, uw ? uw : "fallback", sOwLaneL, ul ? ul : "fallback");
    OwLog("realistic oil: %s; lane %s", sOwDispWhere, sOwLaneFrom);
}

// Holds the game's oil push at 0 while realistic oil runs, and puts its value back the moment it doesn't.
static void OwDispTick() {
    bool zero = OwDispZero(gBF.oilReal, InPracticeOil());
    if (zero) OwResolve();
    if (!sOwDisp) return;
    float cur = 0;
    StaticRead(sOwDisp, &cur);
    if (zero) {
        if (sOwDispOrig < 0) { sOwDispOrig = cur; OwLog("realistic oil: the game's oil push (%.2f) is off", cur); }
        if (cur != 0) { float z = 0; StaticWrite(sOwDisp, &z); }
    } else if (sOwDispOrig >= 0) {
        StaticWrite(sOwDisp, &sOwDispOrig);
        OwLog("realistic oil: the game's oil push is back (%.2f)", sOwDispOrig);
        sOwDispOrig = -1;
    }
}

// The current pattern's live grid.
static bool OwLiveGrid(OilGrid &g) {
    void *d = CurrentOilDesc();
    if (!d) return false;
    OilDescOffsets(d);
    return sOdMatrix >= 0 && GridOf(At<void *>(d, sOdMatrix), g);
}

// ---- each ball's oil, and its type
struct OwBall { ow::BallOil oil; int cover = BP_REACTIVE, how = BP_HOW_DEFAULT; bool known = false; std::string name;
                float smooth = 0.5f; int smoothVer = -1; };   // 2.0.1: its surface (BPBallSmooth / the store's grit column)
static std::map<int, OwBall> sOwBalls;      // by item id; the oil on each ball stays with it when you switch
static std::map<std::string, int> sOwYours; // ball name -> the type you set (ball_covers.txt)
static bool sOwYoursLoaded = false;
static std::atomic<int> sOwCoverAsk{ -2 };  // from the menu (any thread): -1 back to its spec sheet, 0..2 a type
static std::atomic<bool> sOwWipeAsk{ false };
static std::atomic<float> sOwBallLevel{ 0 };   // the oiliest stripe on the ball in your hand, 0..1 of a ring's capacity
enum { OW_HOW_YOURS = 3 };
static int sOwCurBallId = -1;               // the item id of the ball in your hand
static int sRgVersion = 0;                  // the oil on a ball changed between throws: the ring picture is redrawn

static void OwYoursLoad() {
    if (sOwYoursLoaded) return;
    sOwYoursLoaded = true;
    FILE *f = fopen(OwFilePath("ball_covers.txt").c_str(), "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {                  // "cover<TAB>ball name"
        char *tab = strchr(line, '\t');
        if (!tab) continue;
        std::string name(tab + 1);
        while (!name.empty() && (name.back() == '\n' || name.back() == '\r')) name.pop_back();
        int c = atoi(line);
        if (!name.empty() && c >= 0 && c <= 2) sOwYours[name] = c;
    }
    fclose(f);
}
static void OwYoursSave() {
    std::string path = OwFilePath("ball_covers.txt"), tmp = path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");
    if (!f) return;
    for (auto &kv : sOwYours) fprintf(f, "%d\t%s\n", kv.second, kv.first.c_str());
    fclose(f);
    rename(tmp.c_str(), path.c_str());
}

static OwBall *OwCurrentBall() {
    void *item = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (!item) return nullptr;
    int id = N.item_itemId >= 0 ? At<int>(item, N.item_itemId) : 0;
    sOwCurBallId = id;
    auto it = sOwBalls.find(id);
    if (it == sOwBalls.end()) {
        if (sOwBalls.size() >= 16) sOwBalls.erase(sOwBalls.begin());
        it = sOwBalls.emplace(id, OwBall()).first;
        ow::BallOilClear(it->second.oil);
    }
    OwBall &b = it->second;
    CbLive *cl = CbLiveByShopId(id);
    bool custom = cl != nullptr;                    // a live custom ball: its name from its spec sheet
    if (b.known && custom && b.name != cl->spec.name) {
        // a custom ball under an id another custom ball had (a library from before ids stopped being reused): not
        // that ball's name, type or oil
        OwLog("ball oil: %s is a different custom ball from %s (same id): starts clean", cl->spec.name.c_str(), b.name.c_str());
        b = OwBall();
        ow::BallOilClear(b.oil);
        sNames.erase(id);
    }
    int sv = sCbLookVersion.load() * 1000 + sCbVersion.load();
    if (b.smoothVer != sv) {                       // its surface: a custom ball's (its drill's grit), else the store's column
        b.smoothVer = sv;
        static const float kCol[5] = { 0.f, 0.3f, 0.6f, 0.78f, 0.95f };   // 500, 1000, 2000, 3000, 4000 / polished
        void *shop = custom ? nullptr : ShopItemOf(item);
        int po = shop ? CbOff(shop, "polishing") : -1;
        int col = po >= 0 ? At<int>(shop, po) : 2;
        b.smooth = custom ? BPBallSmooth(cl->spec) : kCol[col >= 0 && col <= 4 ? col : 2];
    }
    if (!b.known) {
        b.name = custom ? cl->spec.name : ItemName(item);
        if (!b.name.empty()) {                              // the store data may not be ready yet: try again later
            OwYoursLoad();
            auto y = sOwYours.find(b.name);
            if (y != sOwYours.end()) { b.cover = y->second; b.how = OW_HOW_YOURS; }
            else if ((b.cover = CbCoverFor(b.name)) >= 0) b.how = BP_HOW_TABLE;   // a custom ball: its spec sheet's cover
            else b.cover = BPBallCover(b.name.c_str(), &b.how);
            b.known = true;
            OwLog("ball oil: %s is %s (%s)", b.name.c_str(), BPCoverName(b.cover), b.how == OW_HOW_YOURS ? "set by you" : BPCoverHow(b.how));
        }
    }
    return &b;
}

// Menu requests, done here on the game's thread.
static void OwAsks(OwBall *b) {
    if (!b) return;
    if (sOwWipeAsk.exchange(false)) { ow::BallOilClear(b->oil); sRgVersion++; sOwBallLevel = 0; OwLog("ball oil: %s wiped", b->name.c_str()); }
    int ask = sOwCoverAsk.exchange(-2);
    if (ask != -2 && !b->name.empty()) {
        OwYoursLoad();
        if (ask < 0) {
            sOwYours.erase(b->name);
            if ((b->cover = CbCoverFor(b->name)) >= 0) b->how = BP_HOW_TABLE;
            else b->cover = BPBallCover(b->name.c_str(), &b->how);
        }
        else { sOwYours[b->name] = ask; b->cover = ask; b->how = OW_HOW_YOURS; }
        OwYoursSave();
        sRgVersion++;
        OwLog("ball oil: %s set to %s", b->name.c_str(), BPCoverName(b->cover));
    }
}

// ---- the ball, as the model needs it (relative to the lane: x from its centre, y from the foul line, z above it)
static bool OwBallFrame(ow::Frame &f) {
    void *rb = BallBody();
    if (!rb || !N.RB_getAngVel || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return false;   // still in the hand
    BFVec3 p, v;
    if (!BpBallPos(p) || !BpBallVel(rb, v)) return false;
    bool ok = false;
    Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
    if (!ok || !bw) return false;
    BFVec3 w = *(BFVec3 *)Unbox(bw);
    void *rpt = sRPT.get();
    void *go = (rpt && N.rpt_sphere >= 0) ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    void *tr = (Alive(go) && N.GO_getTransform) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *bq = (ok && tr && N.Tr_getRot) ? Invoke(N.Tr_getRot, tr, nullptr, &ok) : nullptr;
    if (!ok || !bq) return false;
    const float *q = (const float *)Unbox(bq);
    float lx = sLaneRef ? sLaneX : 0, ly = sLaneRef ? sFoulY : 0, lz = sLaneRef ? sLaneZ : 0;
    f.pos[0] = p.x - lx; f.pos[1] = p.y - ly; f.pos[2] = p.z - lz;
    f.vel[0] = v.x; f.vel[1] = v.y; f.vel[2] = v.z;
    f.omega[0] = w.x; f.omega[1] = w.y; f.omega[2] = w.z;
    for (int i = 0; i < 4; i++) f.rot[i] = q[i];
    f.radius = kOwBallRadius;
    f.dt = 0;
    return true;
}

// ---- realistic oil, each frame
static ow::Frame sOwPrev;
static bool sOwHavePrev = false, sOwThrowing = false, sOwShotEnded = false;
static double sOwPrevT = 0;
static int sOwPrevLoc = -1;
static float sOwGripNow = 1;
static bool sOwGripActive = false;
static ow::Totals sOwThrow;                 // this throw so far
static int sOwThrows = 0, sOwWornFrames = 0, sOwNoGrid = 0;
static char sOwLastThrow[200] = "no throw yet";
static OwBall *sOwBall = nullptr;           // the ball in your hand (updated every frame in Practice)

static void OwWearTick() {
    int prevLoc = sOwPrevLoc;
    sOwPrevLoc = sLoc;
    sOwShotEnded = (prevLoc == LOC_THROWING || prevLoc == LOC_ON_PINDECK || prevLoc == LOC_REPLAYER) &&
                   (sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN);
    sOwGripActive = false;
    if (!BpPractice()) { sOwHavePrev = false; sOwBall = nullptr; return; }
    double now = BFNow();
    sOwBall = OwCurrentBall();
    OwAsks(sOwBall);
    if (!gBF.oilReal || !sOwBall) { sOwHavePrev = false; return; }
    OwBall *b = sOwBall;
    ow::Frame f;
    if (sLoc == LOC_THROWING && OwBallFrame(f)) {
        if (!sOwThrowing) { sOwThrowing = true; sOwThrow = ow::Totals(); }
        OilGrid g;
        if (sOwHavePrev && OwLiveGrid(g)) {
            sOwPrev.dt = (float)(now - sOwPrevT);
            ow::Lane lane = { g.data, g.w, g.h, sOwLaneW, sOwLaneL };
            ow::Totals t = ow::Step(lane, b->oil, b->cover, kOwWearScale[gBF.oilWearX >= 0 && gBF.oilWearX <= 2 ? gBF.oilWearX : 0], sOwPrev, f, b->smooth);
            sOwThrow.picked += t.picked; sOwThrow.absorbed += t.absorbed; sOwThrow.laid += t.laid; sOwThrow.steps += t.steps;
            if (t.steps) sOwWornFrames++;
        } else if (sOwHavePrev) sOwNoGrid++;
        sOwPrev = f;
        sOwPrevT = now;
        sOwHavePrev = true;
        sOwGripActive = true;
        sOwGripNow = b->oil.grip;
    } else sOwHavePrev = false;
    if (sOwShotEnded && sOwThrowing) {
        sOwThrowing = false;
        ow::BetweenThrows(b->oil, b->cover);
        if (gBF.wipeAuto) ow::BallOilClear(b->oil);
        sRgVersion++;
        sOwThrows++;
        snprintf(sOwLastThrow, sizeof(sOwLastThrow), "last throw: picked up %.1f, soaked in %.1f, laid down %.1f (%d steps), on the ball now %.1f, grip x%.2f",
                 sOwThrow.picked, sOwThrow.absorbed, sOwThrow.laid, sOwThrow.steps, ow::BallSum(b->oil), b->oil.grip);
        OwLog("realistic oil: %s", sOwLastThrow);
        if (!gBF.oilInvisible && !gBF.oilBreakdown) {        // show the wear (Show oil breakdown redraws on its own)
            void *gen = OilGenerator();
            if (gen && N.OG_reloadCurrent) Invoke(N.OG_reloadCurrent, gen, nullptr);
        }
    }
}

// The one writer of InventaryData.rpmFactor: the RPM boost's grip (SpinTick's sSpinGripNow) times the oily-ball grip.
static void OwGripTick() {
    bool throwing = gBFStatus.offline && sLoc == LOC_THROWING;
    float want = throwing ? OwGripWant(sSpinGripNow > 1.001f, sSpinGripNow, sOwGripActive && gBF.oilReal, sOwGripNow) : 1.0f;
    void *inv = SpinInventary();
    if (!inv || N.inv_rpmFactor < 0) return;
    if (fabsf(want - 1.0f) > 0.001f) {
        if (sRpmFactorOrig < 0) sRpmFactorOrig = At<float>(inv, N.inv_rpmFactor);
        At<float>(inv, N.inv_rpmFactor) = sRpmFactorOrig * want;
    } else if (sRpmFactorOrig >= 0) SpinGripRestore();
}

// ---- oil rings on the ball you see: a see-through sphere a little bigger than the ball, its child (so it spins with it),
// wearing the ring picture (ow::RingTexture, as a PNG through the game's own LoadImage), redrawn after each throw, on a
// wipe and when you switch balls. Which see-through shader the game has and which object draws the ball are found at
// runtime (Copy debug info: "rings:"); without them the rings still work (the grip), they just aren't drawn.
static Ref sRgObj, sRgMat, sRgParent, sRgShader;
static GCHandle sRgTex = 0;
static const MethodInfo *sRgShFind = nullptr, *sRgMatSh = nullptr, *sRgSetParent = nullptr, *sRgLocPos = nullptr, *sRgLocRot = nullptr,
                        *sRgBounds = nullptr, *sRgLossy = nullptr;
static bool sRgLooked = false;
static char sRgWhy[140] = "not tried yet";
static int sRgDrawn = 0, sRgMade = 0;
static int sRgDrawnVersion = -1;            // the ring picture last drawn (sRgVersion)
static int sRgDrawnBall = -1;

static bool RgResolve() {
    if (sRgLooked) return sRgShader.get() && sRgMatSh && sRgSetParent;
    sRgLooked = true;
    if (!RoResolve() || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) { snprintf(sRgWhy, sizeof(sRgWhy), "Unity pieces missing (primitives or textures)"); return false; }
    Il2CppClass *sh = FindClass("UnityEngine", "Shader"), *tr = FindClass("UnityEngine", "Transform");
    sRgShFind = XM(sh, "Find", 1, "System.String");
    sRgMatSh = XM(X.Material, ".ctor", 1, "UnityEngine.Shader");
    sRgSetParent = XM(tr, "SetParent", 2, "UnityEngine.Transform", "System.Boolean");
    sRgLocPos = XM(tr, "set_localPosition", 1, "UnityEngine.Vector3");
    sRgLocRot = XM(tr, "set_localRotation", 1, "UnityEngine.Quaternion");
    sRgBounds = XM(sRoRenderer, "get_bounds", 0);
    sRgLossy = XM(tr, "get_lossyScale", 0);
    static const char *const kShaders[] = { "Sprites/Default", "UI/Default", "Legacy Shaders/Transparent/Diffuse", "Mobile/Particles/Alpha Blended",
                                            "Particles/Alpha Blended", "Transparent/Diffuse", nullptr };
    for (int i = 0; kShaders[i] && sRgShFind; i++) {
        void *a[] = { NewString(kShaders[i]) };
        void *s = (void *)Invoke(sRgShFind, nullptr, a);
        if (Alive(s)) { sRgShader.set(s); snprintf(sRgWhy, sizeof(sRgWhy), "shader %s", kShaders[i]); break; }
    }
    if (!sRgShader.get()) snprintf(sRgWhy, sizeof(sRgWhy), "%s", !sRgShFind ? "Shader.Find isn't in the game" : "no see-through shader found");
    else if (!sRgMatSh || !sRgSetParent) snprintf(sRgWhy, sizeof(sRgWhy), "a Unity method is missing (%s)", !sRgMatSh ? "Material(Shader)" : "Transform.SetParent");
    OwLog("oil rings: %s", sRgWhy);
    return sRgShader.get() && sRgMatSh && sRgSetParent;
}

static void *RgTransform(void *go) {
    bool ok = false;
    void *tr = (Alive(go) && N.GO_getTransform) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    return ok ? tr : nullptr;
}

// The ball you see: the one in your hand (sphere_render) when it's showing, else the rolling ball.
static void *RgBallGo() {
    void *rpt = sRPT.get();
    if (!rpt) return nullptr;
    void *vis = N.rpt_sphereRender >= 0 ? At<void *>(rpt, N.rpt_sphereRender) : nullptr;
    void *phys = N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    bool visOn = Alive(vis) && X.go_activeSelf && InvokeBool(X.go_activeSelf, vis, nullptr, false) && GetCompInChildren(vis, N.tRenderer);
    if (visOn && sLoc != LOC_THROWING && sLoc != LOC_ON_PINDECK) return vis;
    if (Alive(phys) && GetCompInChildren(phys, N.tRenderer)) return phys;
    return visOn ? vis : nullptr;
}

static void RgDestroy() {
    void *o = sRgObj.get();
    if (o && X.obj_destroy) { void *a[] = { o }; Invoke(X.obj_destroy, nullptr, a); }
    sRgObj.set(nullptr);
    sRgParent.set(nullptr);
}

static void *RgTexture(const OwBall &b) {
    static unsigned char px[128 * 64 * 4];
    ow::RingTexture(b.oil, b.cover, px, 128, 64);
    std::vector<uint8_t> png = BPPngRGBA(px, 128, 64);
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    void *old = sRgTex ? Target(sRgTex) : nullptr;
    if (sRgTex) Release(sRgTex);
    sRgTex = Keep(tex);
    if (Alive(old) && X.obj_destroy) { void *a[] = { old }; Invoke(X.obj_destroy, nullptr, a); }
    return tex;
}

// The overlay sphere under ballGo: made once per ball object, centred on it and a hair bigger.
static void *RgEnsure(void *ballGo) {
    void *o = sRgObj.get();
    if (o && sRgParent.get() == ballGo) return o;
    RgDestroy();
    int type = 0;                                         // PrimitiveType.Sphere
    void *a[] = { &type };
    void *go = (void *)Invoke(sRoCreate, nullptr, a);
    if (!Alive(go)) return nullptr;
    if (sRoSetName) { void *na[] = { NewString("BowlingPlus oil rings") }; Invoke(sRoSetName, go, na); }
    void *col = sRoCollider ? GetComp(go, TypeOf(sRoCollider)) : nullptr;
    if (col && sRoColEnable) { bool off = false; void *ca[] = { &off }; Invoke(sRoColEnable, col, ca); }
    void *mat = sRgMat.get();
    if (!mat) {
        mat = NewObject(X.Material);
        bool ok = false;
        void *ma[] = { sRgShader.get() };
        if (mat) Invoke(sRgMatSh, mat, ma, &ok);
        if (!ok) { snprintf(sRgWhy, sizeof(sRgWhy), "couldn't make the material"); return nullptr; }
        DontUnload(mat);
        sRgMat.set(mat);
    }
    void *r = GetComp(go, N.tRenderer);
    if (r) { void *ra[] = { mat }; Invoke(sRoSetMat, r, ra); }
    void *tr = RgTransform(go), *ptr = RgTransform(ballGo);
    if (!tr || !ptr) { void *da[] = { go }; if (X.obj_destroy) Invoke(X.obj_destroy, nullptr, da); return nullptr; }
    bool worldStays = false;
    void *pa[] = { ptr, &worldStays };
    Invoke(sRgSetParent, tr, pa);
    BFVec3 zero = { 0, 0, 0 };
    void *za[] = { &zero };
    if (sRgLocPos) Invoke(sRgLocPos, tr, za);
    BPQuat id = { 0, 0, 0, 1 };
    void *qa[] = { &id };
    if (sRgLocRot) Invoke(sRgLocRot, tr, qa);
    float d = 0.216f, sc = 1;                             // the ball's size (its renderer's bounds) over its scale
    void *br = GetCompInChildren(ballGo, N.tRenderer);
    bool ok = false;
    Il2CppObject *bb = (br && sRgBounds) ? Invoke(sRgBounds, br, nullptr, &ok) : nullptr;
    if (ok && bb) {
        const float *e = (const float *)Unbox(bb);         // Bounds: centre, extents (world)
        float m = 2 * fmaxf(e[3], fmaxf(e[4], e[5]));
        if (m > 0.1f && m < 0.4f) {
            d = m;
            BFVec3 c = { e[0], e[1], e[2] };               // centred on the ball's mesh, wherever its object's origin is
            void *ca[] = { &c };
            if (sRoSetPos) Invoke(sRoSetPos, tr, ca);
        }
    }
    Il2CppObject *ls = sRgLossy ? Invoke(sRgLossy, ptr, nullptr, &ok) : nullptr;
    if (ok && ls) { float s0 = ((const float *)Unbox(ls))[0]; if (s0 > 1e-4f) sc = s0; }
    float k = d * 1.012f / sc;
    BFVec3 scale = { k, k, k };
    void *sa[] = { &scale };
    Invoke(sRoSetScale, tr, sa);
    if (sRoSetLayer && N.GO_layer) { int layer = InvokeInt(N.GO_layer, ballGo, nullptr, 0); void *la[] = { &layer }; Invoke(sRoSetLayer, go, la); }
    sRgObj.set(go);
    sRgParent.set(ballGo);
    sRgMade++;                                             // (the shared material already wears the picture)
    return go;
}

static void OwRingsTick() {
    bool want = gBF.oilReal && gBF.oilRings && BpPractice() && sOwBall && ow::BallSum(sOwBall->oil) > 0.5;
    if (!want) {
        void *o = sRgObj.get();
        if (o && X.go_setActive) { bool off = false; void *a[] = { &off }; Invoke(X.go_setActive, o, a); }
        if (!BpPractice()) RgDestroy();                    // nothing of BowlingPlus's stays outside Practice
        return;
    }
    if (sFrame % 6 != 0 || !RgResolve()) return;
    void *ballGo = RgBallGo();
    if (!ballGo) return;
    void *o = RgEnsure(ballGo);
    if (!o) return;
    if (X.go_setActive) { bool on = true; void *a[] = { &on }; Invoke(X.go_setActive, o, a); }
    if (sRgDrawnVersion == sRgVersion && sRgDrawnBall == sOwCurBallId) return;
    void *mat = sRgMat.get();
    void *tex = mat ? RgTexture(*sOwBall) : nullptr;
    if (!tex || !X.mat_setTex) return;
    void *ta[] = { tex };
    Invoke(X.mat_setTex, mat, ta);
    sRgDrawnVersion = sRgVersion;
    sRgDrawnBall = sOwCurBallId;
    sRgDrawn++;
}

// ---- don't re-oil
static std::vector<float> sKeepClean;       // the pattern's clean grid while its worn grid sits in _sourceOilMatrix
static ObjRef sKeepDesc;                    // ...the pattern (OilDescription) it belongs to
static std::string sKeepKey;                // ...and which pattern that was ("OIL_SELECTED|custom pattern id")
static std::atomic<bool> sKeepReoilAsk{ false };
static std::string sKeepFileTried;          // kept_oil.bin was looked at for this pattern this session
static int sKeepShots = 0, sKeepReoils = 0, sKeepReleases = 0, sKeepRestored = 0;

static std::string KeepKeyNow() {
    char b[24];
    snprintf(b, sizeof(b), "%d|", OilSelected());
    return std::string(b) + sCustomAppliedId;
}
static bool KeepGrids(void *d, OilGrid &src, OilGrid &live) {
    if (!d) return false;
    OilDescOffsets(d);
    return sOdSource >= 0 && sOdMatrix >= 0 && GridOf(At<void *>(d, sOdSource), src) && GridOf(At<void *>(d, sOdMatrix), live) &&
           src.w == live.w && src.h == live.h;
}
static void KeepRedraw() {
    int idx = OilSelected() - 1;
    if (idx >= 0) ReloadOilIndex(idx);
    void *gen = OilGenerator();
    if (gen && N.OG_reloadCurrent && !gBF.oilInvisible) Invoke(N.OG_reloadCurrent, gen, nullptr);
}
// The clean grid back into its pattern's _sourceOilMatrix (and the live grid too with fresh).
static void KeepRelease(bool fresh, bool forgetFile) {
    void *d = sKeepDesc.get();
    OilGrid src, live;
    if (d && !sKeepClean.empty() && KeepGrids(d, src, live) && (size_t)src.w * src.h == sKeepClean.size()) {
        memcpy(src.data, sKeepClean.data(), sizeof(float) * sKeepClean.size());
        if (fresh) memcpy(live.data, src.data, sizeof(float) * sKeepClean.size());
    }
    sKeepClean.clear();
    sKeepDesc.set(nullptr);
    sKeepKey.clear();
    if (forgetFile) remove(OwFilePath("kept_oil.bin").c_str());
}
// Custom oil calls this before it changes a pattern's grids, so it never takes the worn grid for the original.
static void KeepOilReleaseFor(void *desc) {
    if (sKeepClean.empty() || (desc && desc != sKeepDesc.get())) return;
    KeepRelease(false, false);
    sKeepReleases++;
    OwLog("don't re-oil: the clean oil is back before custom oil changes the pattern");
}

// kept_oil.bin: "BPKO" 1, the pattern key, the grid's size, its values.
static void KeepWriteFile(const std::string &key, const OilGrid &g) {
    std::string path = OwFilePath("kept_oil.bin"), tmp = path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    int head[4] = { 0x4F4B5042, 1, (int)key.size(), 0 };
    int wh[2] = { g.w, g.h };
    bool ok = fwrite(head, sizeof(head), 1, f) == 1 && fwrite(key.data(), 1, key.size(), f) == key.size() &&
              fwrite(wh, sizeof(wh), 1, f) == 1 && fwrite(g.data, sizeof(float), (size_t)g.w * g.h, f) == (size_t)g.w * g.h;
    ok = fclose(f) == 0 && ok;
    if (ok) rename(tmp.c_str(), path.c_str());
    else remove(tmp.c_str());
}
static bool KeepReadFile(std::string &key, std::vector<float> &grid, int &w, int &h) {
    FILE *f = fopen(OwFilePath("kept_oil.bin").c_str(), "rb");
    if (!f) return false;
    int head[4] = { 0 }, wh[2] = { 0 };
    bool ok = fread(head, sizeof(head), 1, f) == 1 && head[0] == 0x4F4B5042 && head[1] == 1 && head[2] >= 0 && head[2] < 4096;
    if (ok) { key.resize(head[2]); ok = fread(&key[0], 1, key.size(), f) == key.size() && fread(wh, sizeof(wh), 1, f) == 1; }
    ok = ok && wh[0] > 0 && wh[1] > 0 && wh[0] <= 4096 && wh[1] <= 65536;
    if (ok) { grid.resize((size_t)wh[0] * wh[1]); ok = fread(grid.data(), sizeof(float), grid.size(), f) == grid.size(); }
    fclose(f);
    w = wh[0]; h = wh[1];
    return ok;
}

// After a shot: the worn grid becomes the pattern's clean grid (the game's new-game reset then puts it back).
static void KeepSave(void *d, const std::string &key) {
    OilGrid src, live;
    if (!KeepGrids(d, src, live)) return;
    size_t n = (size_t)src.w * src.h;
    if (sKeepClean.empty()) {
        sKeepClean.assign(src.data, src.data + n);
        sKeepDesc.set(d);
        sKeepKey = key;
        OwLog("don't re-oil: keeping this lane's oil from now on");
    }
    memcpy(src.data, live.data, sizeof(float) * n);
    sKeepShots++;
    KeepWriteFile(key, live);
}

// Practice opened with the same pattern as last time: the worn lane comes back from kept_oil.bin.
static void KeepTryFile(void *d, const std::string &key) {
    if (sKeepFileTried == key) return;
    sKeepFileTried = key;
    std::string fk;
    std::vector<float> grid;
    int w = 0, h = 0;
    OilGrid src, live;
    if (!KeepReadFile(fk, grid, w, h) || fk != key || !KeepGrids(d, src, live) || src.w != w || src.h != h) return;
    for (float &v : grid) if (!(v >= 0)) v = 0; else if (v > 99.99f) v = 99.99f;
    sKeepClean.assign(src.data, src.data + grid.size());
    sKeepDesc.set(d);
    sKeepKey = key;
    memcpy(src.data, grid.data(), sizeof(float) * grid.size());
    memcpy(live.data, grid.data(), sizeof(float) * grid.size());
    sKeepRestored++;
    KeepRedraw();
    OwLog("don't re-oil: the lane's oil from last time is back");
}

static void KeepOilTick() {
    // (2.0.3: off, nothing kept and no re-oil asked: KeepOilDecide can only say "nothing", so nothing is looked up.
    // It read the oil pattern every frame regardless, which cost 3.3 ms a frame on the emulator when the game's
    // pattern data wasn't loaded: OilList searched everything in memory each time)
    if (!gBF.keepOil && sKeepClean.empty() && !sKeepReoilAsk.load()) return;
    bool practice = InPracticeOil();
    bool safe = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN;
    std::string key = KeepKeyNow();
    KeepIn in;
    in.on = gBF.keepOil;
    in.practice = practice;
    in.haveBackup = !sKeepClean.empty();
    in.keyChanged = in.haveBackup && key != sKeepKey;
    in.shotEnded = sOwShotEnded;
    in.reoil = safe && sKeepReoilAsk.load();
    void *d = CurrentOilDesc();
    switch (KeepOilDecide(in)) {
    case KEEP_SAVE: KeepSave(d, key); break;
    case KEEP_REOIL: {
        sKeepReoilAsk = false;
        if (!sKeepClean.empty()) KeepRelease(true, true);
        else {
            OilGrid src, live;
            if (KeepGrids(d, src, live)) memcpy(live.data, src.data, sizeof(float) * (size_t)src.w * src.h);
            remove(OwFilePath("kept_oil.bin").c_str());
        }
        sKeepReoils++;
        KeepRedraw();
        OwLog("don't re-oil: fresh oil");
        break;
    }
    case KEEP_RELEASE:
        KeepRelease(false, practice);                       // leaving Practice keeps the file for next time
        sKeepReleases++;
        OwLog("don't re-oil: the clean oil is back (%s)", !practice ? "left Practice" : !gBF.keepOil ? "switched off" : "a different pattern");
        break;
    default: break;
    }
    if (sKeepReoilAsk.load() && safe && practice && !gBF.keepOil) {   // Re-oil now with Don't re-oil off: fresh oil anyway
        sKeepReoilAsk = false;
        OilGrid src, live;
        if (KeepGrids(d, src, live)) memcpy(live.data, src.data, sizeof(float) * (size_t)src.w * src.h);
        sKeepReoils++;
        KeepRedraw();
    }
    if (gBF.keepOil && practice && safe && sKeepClean.empty() && d) KeepTryFile(d, key);
}

// ---- text for the menu and Copy debug info (built here, read from any thread)
static std::mutex sOwTextLock;
static std::string sOwBallText, sOwDebugText;

static void OwTextTick() {
    if (sFrame % 15 != 0) return;
    float lvl = 0;
    if (sOwBall && gBF.oilReal) {
        float cap = ow::Params(sOwBall->cover).capacity, mx = 0;
        for (int i = 0; i < ow::RING_CELLS; i++) mx = fmaxf(mx, sOwBall->oil.ring[i]);
        lvl = cap > 0 ? fminf(1.0f, mx / cap) : 0;
    }
    sOwBallLevel = lvl;
    std::string ball;
    if (sOwBall && !sOwBall->name.empty()) {
        char b[220];
        snprintf(b, sizeof(b), "%s: %s (%s)%s", sOwBall->name.c_str(), BPCoverName(sOwBall->cover),
                 sOwBall->how == OW_HOW_YOURS ? "set by you" : BPCoverHow(sOwBall->how),
                 ow::BallSum(sOwBall->oil) > 0.5 ? ", oil on it" : "");
        ball = b;
    }
    char d[1100];
    snprintf(d, sizeof(d),
             "1.7.7 realistic oil: on=%d wear x%.0f throws=%d frames=%d noGrid=%d | %s | push: %s, held at 0=%d | lane %s\n"
             "1.7.7 don't re-oil: on=%d kept=%d shots=%d reoils=%d releases=%d restored=%d key=%s | rings=%d (%s, made %d, drawn %d) wipeAuto=%d balls=%d grip x%.2f",
             gBF.oilReal, kOwWearScale[gBF.oilWearX >= 0 && gBF.oilWearX <= 2 ? gBF.oilWearX : 0], sOwThrows, sOwWornFrames, sOwNoGrid,
             sOwLastThrow, sOwDispWhere, sOwDispOrig >= 0, sOwLaneFrom,
             gBF.keepOil, !sKeepClean.empty(), sKeepShots, sKeepReoils, sKeepReleases, sKeepRestored, sKeepKey.c_str(),
             gBF.oilRings, sRgWhy, sRgMade, sRgDrawn, gBF.wipeAuto, (int)sOwBalls.size(), sOwGripNow);
    std::lock_guard<std::mutex> g(sOwTextLock);
    sOwBallText = ball;
    sOwDebugText = d;
}

static void Bp177Tick() {                          // after SpinTick and Bp175Tick
    TIMED(OwDispTick());
    TIMED(OwWearTick());
    TIMED(KeepOilTick());
    TIMED(OwGripTick());
    TIMED(OwRingsTick());
    TIMED(OwTextTick());
}

// Every ball in the store with its type (Copy debug info's "balls:" lines; paste them into a file for
// tools/dev/balls/list_balls.py). Read on the game's thread.
static std::string OwBallsList() {
    ListView lv;
    void *list = ShopItemsList();
    if (!list || N.shop_name < 0 || !ReadList(list, lv)) return "balls: the store isn't loaded yet\n";
    std::string out;
    int n = 0, counts[3] = { 0, 0, 0 }, unlisted = 0;
    OwYoursLoad();
    for (int i = 0; i < lv.size; i++) {
        void *it = lv.items[i];
        if (!it || TexcOff(it) < 0) continue;                // balls are the store entries with a texc field
        std::string name = Text(At<void *>(it, N.shop_name));
        if (name.empty()) continue;
        int how = BP_HOW_DEFAULT, c;
        auto y = sOwYours.find(name);
        if (y != sOwYours.end()) { c = y->second; how = OW_HOW_YOURS; }
        else c = BPBallCover(name.c_str(), &how);
        counts[c]++;
        if (how == BP_HOW_DEFAULT) unlisted++;
        out += "balls: " + name + "\t" + BPCoverName(c) + "\t" + (how == OW_HOW_YOURS ? "set by you" : BPCoverHow(how)) + "\n";
        n++;
    }
    char head[160];
    snprintf(head, sizeof(head), "balls in the store: %d (%d reactive, %d urethane, %d plastic; %d not in the table)\n", n, counts[0], counts[1], counts[2], unlisted);
    return head + out;
}

// ---- for the menus (any thread)
void BFOilBallText(char *out, size_t n) { std::lock_guard<std::mutex> g(sOwTextLock); snprintf(out, n, "%s", sOwBallText.c_str()); }
void BFOilWearText(char *out, size_t n) { std::lock_guard<std::mutex> g(sOwTextLock); snprintf(out, n, "%s", sOwDebugText.c_str()); }
void BFOilBallCoverSet(int cover) { sOwCoverAsk = cover < 0 ? -1 : cover > 2 ? 2 : cover; }
void BFReoilNow(void) { sKeepReoilAsk = true; }
void BFWipeBall(void) { sOwWipeAsk = true; }
float BFOilBallLevel(void) { return sOwBallLevel.load(); }

