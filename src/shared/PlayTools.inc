// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.7.5: hide ball stats, loft, left or right hand, game modes (9-pin no-tap...), ramps & obstacles.
// ---- 1.7.5: ball stats off, loft, game modes, ramps & obstacles ----
// (shared by src/Game.mm and android/native/Game.cpp; BP175_LOG and BP175_CLOCK are set just above this block)
#include <stdarg.h>

static void Bp175Log(const char *fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    BFLog(BP175_LOG, (const char *)buf);
}

static bool BpPractice() { return InPracticeOil() && sLoc != LOC_REPLAYER; }   // Practice, not its replays or the tutorial

static bool BpBallPos(BFVec3 &p) {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_sphere < 0 || !X.tr_getPos) return false;
    void *go = At<void *>(rpt, N.rpt_sphere);
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *b = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    p = *(BFVec3 *)Unbox(b);
    return true;
}

static bool BpBallVel(void *rb, BFVec3 &v) {
    bool ok = false;
    Il2CppObject *b = rb && N.RB_getVel ? Invoke(N.RB_getVel, rb, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    v = *(BFVec3 *)Unbox(b);
    return true;
}

// ---- hide the ball stats (looks only, everywhere): the game's own switch for them ----
// The game shows ball stats only from a player level up: Client.Core.Constants.BALL_INFO_SHOW_LEVEL, read by nothing
// but the ball stats (1.907: BallOnReturnerInfo.CanShowBallInfo / Update, the rack's balls, every frame; and
// Ball_Description.CanShowBallInfo / Handledragchange / HandlelocationChange, the ball in your hand, its canvas on a
// drag or a new location). So while hidden it's out of reach (in memory) and the game hides them itself; off puts the
// game's value back. The ball in your hand is refreshed at once through the game's own HandlelocationChange.
static FieldInfo *sBsLevelF = nullptr;
static Il2CppClass *sBsDesc = nullptr;
static const MethodInfo *sBsRefresh = nullptr;
static bool sBsHidden = false, sBsLooked = false;
static int sBsGameLevel = -1, sBsChanges = 0;
static void BallStatsTick() {
    if (sFrame % 10 != 0) return;
    bool want = gBF.hideBallStats && sSettled;
    if (want == sBsHidden) return;
    if (!sBsLooked) {
        sBsLooked = true;
        sBsLevelF = N.Constants ? StaticField(N.Constants, "BALL_INFO_SHOW_LEVEL") : nullptr;
        sBsDesc = FindClass("", "Ball_Description");
        sBsRefresh = sBsDesc ? XM(sBsDesc, "HandlelocationChange", 0) : nullptr;
    }
    if (!sBsLevelF) return;
    if (want) { StaticRead(sBsLevelF, &sBsGameLevel); int never = 0x7fffffff; StaticWrite(sBsLevelF, &never); }
    else if (sBsGameLevel >= 0) StaticWrite(sBsLevelF, &sBsGameLevel);
    sBsHidden = want;
    sBsChanges++;
    Il2CppArray *d = sBsDesc && sBsRefresh ? FindAllLoaded(TypeOf(sBsDesc)) : nullptr;   // the ball in your hand, now
    for (size_t i = 0; i < Len(d); i++) Invoke(sBsRefresh, Elem(d, i), nullptr);
    Bp175Log("ball stats: %s (the game's ball info level %d)", want ? "hidden" : "shown again", sBsGameLevel);
}

// ---- loft (Practice) ----
// The ball leaves your hand with one push (see Ball speed). Loft adds an upward speed at that moment, worked out so
// the ball comes down the chosen distance further on: a flight of d metres at forward speed v needs
// vz = g d / (2 v). The lane's bounciness (0.65 x the ball's 0.65, Multiply) would bounce a ball that comes down from
// the air, so while it's flying BowlingPlus watches it, and as it touches the lane its upward speed is taken away
// (the "landing damper"; the ramps use it too). It only runs before the pins.
static bool sLoftDone = false;
static double sDampUntil = 0;
static bool sDampAir = false;
static float sLaneZ = 0, sLaneX = 0, sFoulY = 0, sHeadY = 18.263f;   // from the head pin while it stands
static bool sLaneRef = false;
static int sLoftThrows = 0, sDampHits = 0;
static float sLoftLastVz = 0;

// The head pin is only taken from a full rack (all ten up, as the pinsetter set them), and once known it may only move
// a few cm unless three readings in a row agree on a new place (another lane). While obstacles are on the lane it
// doesn't change at all: they were placed from it, and the throw checks use it. Before 1.7.6 a head pin left standing
// but pushed aside by a first ball moved the lane reference, so the obstacles were looked for where they weren't
// drawn and a ball could roll through a barstool.
static int sLaneMoveVotes = 0;
static int sRoParts = 0;                       // (the obstacles' pieces on the lane; see Ramps & obstacles below)
static void LaneRefTick() {                      // where this lane is (the head pin, standing on its spot)
    if (sFrame % 30 != 0 || !sSettled || sLoc == LOC_THROWING || sLoc == LOC_ON_PINDECK) return;
    if (sLaneRef && sRoParts > 0) return;          // obstacles on the lane were placed from it: it stays until they go
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return;
    Il2CppArray *up = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    if (!up || Len(up) < 10) return;
    for (int i = 0; i < 10; i++) if (!((bool *)Data(up))[i]) return;   // a full rack only
    Il2CppArray *kegs = TurnKegels();
    if (!kegs || Len(kegs) < 1) return;
    void *go = Elem(kegs, 0);
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return;
    BFVec3 p = *(BFVec3 *)Unbox(pb);
    if (p.z < -0.05f || p.z > 0.05f) return;      // not on its spot
    if (sLaneRef && (fabsf(p.x - sLaneX) > 0.03f || fabsf(p.y - sHeadY) > 0.03f)) {
        if (++sLaneMoveVotes < 3) return;         // a moved pin, or really another lane: wait for it to repeat
        Bp175Log("lane reference moved from (%.3f, %.3f) to (%.3f, %.3f)", sLaneX, sHeadY, p.x, p.y);
    }
    sLaneMoveVotes = 0;
    sLaneX = p.x;
    sHeadY = p.y;
    sFoulY = p.y - 18.263f;                       // Constants: the head pin is 18.263 m from the foul line
    sLaneZ = p.z + 0.0005f;                       // pins stand 0.5 mm into the lane
    sLaneRef = true;
}

static float sDampPrevVz = 0;
static int sLoftCapped = 0;
static float sLoftLastH0 = 0;

static void DampStart(double seconds) {
    double until = BP175_CLOCK + seconds;
    if (until > sDampUntil) sDampUntil = until;
    sDampAir = false;
    sDampPrevVz = 0;
}

// The upward speed for a loft of ft feet, the ball let go at vh m/s (along the lane) h0 m above where it rolls (its
// centre's height on the lane). It must come down d past here: with z(t) = h0 + vz t - g t^2 / 2 = 0 at t = d / vh,
// vz = g d / (2 vh) - h0 vh / d. (Up to 1.7.5 the h0 term was missing, so a ball let go above the lane flew further than
// asked, most at small lofts.) The flight's top is held to 1 m above the lane (a slow ball asked for a long loft would go
// up 1.5 m or more): such a ball comes down short of the setting (capped). A ball let go high with a tiny loft is aimed
// down, but gently (no faster than 1 m/s).
static float LoftVz(float ft, float vh, float h0, bool &capped) {
    const float g = 9.81f;
    float d = fminf(ft, (float)BF_MAX_LOFT) * 0.3048f;
    float vz = g * d / (2.0f * vh) - h0 * vh / d;
    float top = sqrtf(2.0f * g * fmaxf(1.0f - h0, 0.0f));
    capped = vz > top;
    if (capped) vz = top;
    return fmaxf(vz, -1.0f);
}

static void LoftTick() {
    if (!BpPractice() || sLoc != LOC_THROWING) { sLoftDone = false; return; }
    if (sLoftDone || !N.RB_getVel || !N.RB_setVel) return;
    float ft = gBF.loftFt;
    if (!(ft > 0.05f)) return;
    void *rb = BallBody();
    if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    BFVec3 v;
    if (!BpBallVel(rb, v)) return;
    float vh = sqrtf(v.x * v.x + v.y * v.y);
    if (vh < 1.0f) return;                        // not launched yet
    sLoftDone = true;
    BFVec3 p;
    float h0 = sLaneRef && BpBallPos(p) ? fminf(fmaxf(p.z - (sLaneZ + 0.108f), 0.0f), 1.0f) : 0.0f;
    bool capped = false;
    float vz = LoftVz(ft, vh, h0, capped);
    if (capped) sLoftCapped++;
    v.z = vz;
    void *a[] = { &v };
    Invoke(N.RB_setVel, rb, a);
    sLoftThrows++;
    sLoftLastVz = vz;
    sLoftLastH0 = h0;
    DampStart(4.0);
    Bp175Log("loft %.1f ft: %.2f m/s up at %.1f m/s, let go %.2f m above the lane%s", ft, vz, vh, h0, capped ? " (held to a 1 m high flight)" : "");
}

bool BFLoftHudVisible(void) {                    // the loft slider: holding the ball in Practice
    return N.ok && sSettled && gBF.loftHud && gBFStatus.offline && sMode == MODE_FUN && !sInTutorial && sLoc == LOC_START_POS;
}

// ---- game modes (Practice) ----
// The game mode button on the practice pattern screen picks one of these and restarts the game at frame 1, the way
// the game's own pattern screen does when you apply a pattern (PracticeOil.HandlePlayPracticeUpdated, 1.907): the
// session's AddMode = 1, RunPsycsTest.restartGame(true), RunPsycsTest.StartFun(true, true, false), and the floating
// window closes (FloatingMenu.closeClick).
enum { GM_NORMAL = 0, GM_INVISIBLE = 1, GM_NOTAP = 2, GM_RAMPS = 3, GM_COUNT = 4 };
static bool sGmRestart = false;
static int sGmRestartAt = 0, sGmRestarts = 0;
static const char *sGmWhy = "";

int BFGameModeNow(void) {
    if (gBF.rampsMode) return GM_RAMPS;
    if (gBF.noTap9) return GM_NOTAP;
    if (gBF.oilInvisible) return GM_INVISIBLE;
    return GM_NORMAL;
}

void BFGameModeSelect(int m) {                    // from the UI; the restart happens on the next frames, on Unity's thread
    if (m < 0 || m >= GM_COUNT) return;
    gBF.oilInvisible = m == GM_INVISIBLE;
    gBF.noTap9 = m == GM_NOTAP;
    gBF.rampsMode = m == GM_RAMPS;
    BFSaveConfig();
    sGmRestart = true;
    sGmRestartAt = sFrame;
}

static void *GmField(void *obj, const char *name) {
    if (!obj) return nullptr;
    int off = FieldOffset(ClassOf(obj), name);
    void *v = off >= 0 ? At<void *>(obj, off) : nullptr;
    return v;
}

static void *GmSession() {                       // InfoScreenManager.SessionP1 (the session Practice plays in)
    void *im = GmField(sRPT.get(), "infoManager");
    if (!im) return nullptr;
    static const MethodInfo *get = nullptr;
    if (!get) get = FindMethod(ClassOf(im), "get_SessionP1", 0);
    bool ok = false;
    void *s = get ? (void *)Invoke(get, im, nullptr, &ok) : nullptr;
    return ok ? s : nullptr;
}

static void *GmGame() {                          // the game being played: SessionP1.GetLastGame()
    void *s = GmSession();
    if (!s) return nullptr;
    static const MethodInfo *last = nullptr;
    if (!last) last = FindMethod(ClassOf(s), "GetLastGame", 0);
    bool ok = false;
    void *g = last ? (void *)Invoke(last, s, nullptr, &ok) : nullptr;
    return ok ? g : nullptr;
}

static int sGmCurOff = -2, sGmCountOff = -2, sGmEndOff = -2;
static const MethodInfo *sGmScore = nullptr;
static bool GmGameInfo(void *g, int &cur, int &count, bool &end) {
    if (!g) return false;
    if (sGmCurOff == -2) {
        Il2CppClass *k = ClassOf(g);
        char tn[64];
        sGmCurOff = FieldTypeName(k, "curFrame", tn, sizeof(tn)) && !strcmp(tn, "System.Int32") ? FieldOffset(k, "curFrame") : -1;
        sGmCountOff = FieldTypeName(k, "FRAME_COUNT", tn, sizeof(tn)) && !strcmp(tn, "System.Int32") ? FieldOffset(k, "FRAME_COUNT") : -1;
        sGmEndOff = FieldTypeName(k, "endOfGame", tn, sizeof(tn)) && !strcmp(tn, "System.Boolean") ? FieldOffset(k, "endOfGame") : -1;
        sGmScore = FindMethod(k, "GetGameScore", 0);
    }
    if (sGmCurOff < 0 || sGmCountOff < 0 || sGmEndOff < 0) return false;
    cur = At<int>(g, sGmCurOff);
    count = At<int>(g, sGmCountOff);
    end = At<bool>(g, sGmEndOff);
    return count > 0 && count <= 30;
}

static bool GmRestartGame() {
    void *rpt = sRPT.get();
    if (!rpt) { sGmWhy = "no lane"; return false; }
    Il2CppClass *k = ClassOf(rpt);
    static const MethodInfo *restart = nullptr, *startFun = nullptr;
    if (!restart) restart = FindMethod(k, "restartGame", 1);
    if (!startFun) startFun = FindMethod(k, "StartFun", 3);
    if (!restart) { sGmWhy = "restartGame not found"; return false; }
    void *s = GmSession();
    static const MethodInfo *addMode = nullptr;
    if (s && !addMode) addMode = FindMethod(ClassOf(s), "set_AddMode", 1);
    int one = 1, zero = 0;
    if (s && addMode) { void *a[] = { &one }; Invoke(addMode, s, a); }
    bool ok = false;
    void *ra[] = { &one };
    Invoke(restart, rpt, ra, &ok);
    if (!ok) { sGmWhy = "restartGame failed"; return false; }
    if (startFun) { void *sa[] = { &one, &one, &zero }; Invoke(startFun, rpt, sa, &ok); }
    if (BFPracticeLobbyOpen()) {                  // the pattern screen: close it, as the game's own Apply does
        void *fm = GmField(rpt, "floatingMenuManager");
        static const MethodInfo *close = nullptr;
        if (fm && !close) close = FindMethod(ClassOf(fm), "closeClick", 0);
        if (fm && close) Invoke(close, fm, nullptr);
    }
    sGmRestarts++;
    sGmWhy = "restarted";
    return true;
}

// ---- ramps & obstacles (Practice) ----
// Each new rack gets a random layout (src/RampLayouts.h: 28 ramp layouts, 14 barstool layouts; never both at once).
// Ramps: the ball has to roll over one, or the shot scores 0 (it's put in the gutter once it's past them without
// climbing one). Barstools: touch one and the shot scores 0 the same way. In the last frame a ramp layout has a 45%
// chance of sliding slowly from side to side. The best game played in this mode from frame 1 to the end is kept.
// The pieces are Unity primitives (GameObject.CreatePrimitive): a ramp is a cube tilted up (its back face goes into
// the lane, so it shows as a wedge; its BoxCollider is the ramp), a stool is three cylinders (base with a box collider,
// post with its own capsule, seat without one). They use a copy of the pins' material with BowlingPlus's own
// textures, on the lane's layer (drawn by the lane camera, hit by the ball and the pins). A ramp's collider gets its own
// material with no friction and no bounce: "oiled", so the ball doesn't hook on it (1.7.5's first build left Unity's
// default, 0.18 against the ball, and a spinning ball turned hard as it climbed).
#include "RampLayouts.h"

static const int kRoMaxParts = 180;                // up to 2 barstools of 40 pieces (room for more)
static Ref sRoPart[kRoMaxParts];
static int sRoKind = 0, sRoLayout = -1, sRoLastLayout = -1, sRoLastStool = -1, sRoLastGate = -1;   // kind 1 ramps, 2 stools, 3 gates
static bool sRoMoving = false;
static double sRoMoveT0 = 0;
static float sRoMoveA = 0, sRoMoveBaseX = 0;
static bool sRoThrew = true, sRoThrow = false, sRoDecided = false, sRoHit = false, sRoAirEarly = false;
static int sRoLastThrowFrame = -1000;
static BFVec3 sRoPrev = { 0, 0, 0 };
static int sRoHits = 0, sRoMisses = 0, sRoStoolHits = 0, sRoBuilds = 0, sRoFails = 0;
enum { RO_RAMP = 0, RO_BAND, RO_TOP, RO_CHROME, RO_PIN, RO_GATE, RO_MATS };
static Ref sRoMat[RO_MATS];                        // ramp, seat side, seat top, chrome, the stool's pin
static uintptr_t sRoTex[RO_MATS] = { 0, 0, 0, 0, 0, 0 };
static int sRoStoolPins = 0, sRoBounces = 0, sRoLateGutters = 0, sRoPassed = 0;
static float sRoStoolMin = 9;                      // this throw: the ball's closest pass to a barstool's middle
static bool sRoStoolHit = false, sRoLateDone = false, sRoGateHit = false;
static double sRoGateT = 0, sRoStoolT = 0;
static float sRoGateV = 0, sRoStoolV = 0;
static int sRoGateHits = 0;
static Il2CppClass *sRoGO = nullptr, *sRoRenderer = nullptr, *sRoCollider = nullptr, *sRoBox = nullptr;
static const MethodInfo *sRoCreate = nullptr, *sRoSetPos = nullptr, *sRoSetRot = nullptr, *sRoSetScale = nullptr, *sRoSetLayer = nullptr,
                        *sRoSetMat = nullptr, *sRoColEnable = nullptr, *sRoAddComp = nullptr, *sRoBoxSize = nullptr,
                        *sRoRbSetPos = nullptr, *sRoSetName = nullptr, *sRoColMat = nullptr, *sRoMatSetDf = nullptr, *sRoMatSetSf = nullptr;
static int sRoOiled = 0;
static bool sRoLooked = false;
static const char *sRoWhy = "";
static ObjRef sRoGame;                             // the game played in this mode from frame 1 (a plain C# object)
static bool sRoClean = false, sRoScored = false;
static int sRoLastScore = -1;
static uint32_t sRoRand = 0;

struct BPQuat { float x, y, z, w; };

static uint32_t RoRand() {                         // xorshift, seeded from the clock
    if (!sRoRand) sRoRand = (uint32_t)fmod(BP175_CLOCK * 1000.0, 4294967296.0) | 1u;
    sRoRand ^= sRoRand << 13; sRoRand ^= sRoRand >> 17; sRoRand ^= sRoRand << 5;
    return sRoRand;
}

static bool RoResolve() {
    if (sRoLooked) return sRoCreate && sRoSetPos && sRoSetRot && sRoSetScale && sRoSetMat;
    sRoLooked = true;
    ExtraResolve();
    sRoGO = FindClass("UnityEngine", "GameObject");
    sRoRenderer = FindClass("UnityEngine", "Renderer");
    sRoCollider = FindClass("UnityEngine", "Collider");
    sRoBox = FindClass("UnityEngine", "BoxCollider");
    Il2CppClass *tr = FindClass("UnityEngine", "Transform");
    sRoCreate = XM(sRoGO, "CreatePrimitive", 1, "UnityEngine.PrimitiveType");
    sRoSetPos = XM(tr, "set_position", 1, "UnityEngine.Vector3");
    sRoSetRot = XM(tr, "set_rotation", 1, "UnityEngine.Quaternion");
    sRoSetScale = XM(tr, "set_localScale", 1, "UnityEngine.Vector3");
    sRoSetLayer = XM(sRoGO, "set_layer", 1, "System.Int32");
    sRoSetMat = XM(sRoRenderer, "set_material", 1, "UnityEngine.Material");
    sRoColEnable = XM(sRoCollider, "set_enabled", 1, "System.Boolean");
    sRoAddComp = XM(sRoGO, "AddComponent", 1, "System.Type");
    sRoBoxSize = XM(sRoBox, "set_size", 1, "UnityEngine.Vector3");
    sRoRbSetPos = XM(N.Rigidbody, "set_position", 1, "UnityEngine.Vector3");
    sRoSetName = XM(X.Object, "set_name", 1, "System.String");
    Il2CppClass *pm = FindClass("UnityEngine", "PhysicsMaterial");
    sRoColMat = XM(sRoCollider, "get_material", 0);
    sRoMatSetDf = XM(pm, "set_dynamicFriction", 1, "System.Single");
    sRoMatSetSf = XM(pm, "set_staticFriction", 1, "System.Single");
    if (!sRoCreate || !sRoSetPos || !sRoSetRot || !sRoSetScale || !sRoSetMat) sRoWhy = "a Unity method is missing";
    return sRoCreate && sRoSetPos && sRoSetRot && sRoSetScale && sRoSetMat;
}

static void *RoTexture(int i) {
    void *t = sRoTex[i] ? Target(sRoTex[i]) : nullptr;
    if (Alive(t)) return t;
    if (!N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    static const unsigned char *const pngs[RO_MATS] = { kRampPNG, kSeatBandPNG, kSeatTopPNG, kChromePNG, kStoolPinPNG, kGatePNG };
    static const size_t lens[RO_MATS] = { sizeof(kRampPNG), sizeof(kSeatBandPNG), sizeof(kSeatTopPNG), sizeof(kChromePNG), sizeof(kStoolPinPNG), sizeof(kGatePNG) };
    const unsigned char *png = pngs[i];
    size_t len = lens[i];
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, len) : nullptr;
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png, len);
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    if (sRoTex[i]) Release(sRoTex[i]);
    sRoTex[i] = Keep(tex);
    return tex;
}

static void *RoMaterial(int i) {                  // a copy of the pins' material with our texture
    void *m = sRoMat[i].get();
    if (m) return m;
    void *inv = sInvData.get();
    if (!inv && N.tInvData) { inv = FirstAlive(FindAll(N.tInvData)); sInvData.set(inv); }
    void *src = inv && N.inv_pinMat >= 0 ? At<void *>(inv, N.inv_pinMat) : nullptr;
    void *tex = RoTexture(i);
    if (!Alive(src) || !tex || !X.mat_ctor || !X.mat_setTex || !X.Material) return nullptr;
    Il2CppObject *mat = NewObject(X.Material);
    bool ok = false;
    void *ma[] = { src };
    if (mat) Invoke(X.mat_ctor, mat, ma, &ok);
    if (!ok) return nullptr;
    void *ta[] = { tex };
    Invoke(X.mat_setTex, mat, ta);
    DontUnload(mat);
    sRoMat[i].set(mat);
    return mat;
}

static void RoClear(const char *why) {
    for (int i = 0; i < sRoParts; i++) {
        void *go = sRoPart[i].get();
        if (go && X.obj_destroy) { void *a[] = { go }; Invoke(X.obj_destroy, nullptr, a); }
        sRoPart[i].set(nullptr);
    }
    if (sRoParts && why) Bp175Log("ramps: cleared (%s)", why);
    sRoParts = 0;
    sRoKind = 0;
    sRoLayout = -1;
    sRoMoving = false;
}

// one piece: a primitive (3 cube, 2 cylinder) at a world position, turned, scaled, with a material and a layer
static void *RoPiece(int type, BFVec3 pos, BPQuat q, BFVec3 scale, int mat, int layer, int collider, const char *name) {
    if (sRoParts >= kRoMaxParts) return nullptr;
    void *a[] = { &type };
    bool ok = false;
    void *go = (void *)Invoke(sRoCreate, nullptr, a, &ok);
    if (!ok || !Alive(go)) return nullptr;
    sRoPart[sRoParts++].set(go);
    if (sRoSetName) { void *na[] = { NewString(name) }; Invoke(sRoSetName, go, na); }
    void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return go;
    void *sa[] = { &scale };
    Invoke(sRoSetScale, tr, sa);
    void *qa[] = { &q };
    Invoke(sRoSetRot, tr, qa);
    void *pa[] = { &pos };
    Invoke(sRoSetPos, tr, pa);
    if (layer >= 0 && sRoSetLayer) { void *la[] = { &layer }; Invoke(sRoSetLayer, go, la); }
    void *m = RoMaterial(mat);
    void *r = m && sRoRenderer ? GetComp(go, TypeOf(sRoRenderer)) : nullptr;
    if (r) { void *ma[] = { m }; Invoke(sRoSetMat, r, ma); }
    if (collider == 3 && sRoCollider && sRoColMat && sRoMatSetDf && sRoMatSetSf) {   // 3: its own, oiled (no friction)
        // Collider.get_material gives this collider its own copy of the default material (bounce 0); friction 0 there
        // means 0 against the ball too (the ball's Multiply wins), so a spinning ball doesn't hook on the ramp: it
        // slides up it as on the oil, and the lane's own oil friction takes over again where it lands.
        void *c = GetComp(go, TypeOf(sRoCollider));
        void *pm = c ? (void *)Invoke(sRoColMat, c, nullptr, &ok) : nullptr;
        if (ok && Alive(pm)) {
            float zero = 0;
            void *za[] = { &zero };
            bool ok1 = false, ok2 = false;
            Invoke(sRoMatSetDf, pm, za, &ok1);
            Invoke(sRoMatSetSf, pm, za, &ok2);
            if (ok1 && ok2) sRoOiled++;
        }
    }
    if (collider != 1 && collider != 3 && sRoCollider && sRoColEnable) {   // 0: none, 2: a box instead of the primitive's own
        void *c = GetComp(go, TypeOf(sRoCollider));
        bool off = false;
        if (c) { void *ea[] = { &off }; Invoke(sRoColEnable, c, ea); }
        if (collider == 2 && sRoAddComp && sRoBox) {
            void *ta[] = { TypeOf(sRoBox) };
            void *box = (void *)Invoke(sRoAddComp, go, ta, &ok);
            BFVec3 size = { 1.0f, 2.0f, 1.0f };           // the cylinder mesh: 1 wide, 2 tall (local y)
            if (ok && Alive(box) && sRoBoxSize) { void *ba[] = { &size }; Invoke(sRoBoxSize, box, ba); }
        }
    }
    return go;
}

// The lane's own layer: lane_2 and pindeck are on Default (0), which every lane camera draws and the ball and the pins
// collide with (level1's layer collision matrix). The pins are on 15 "Kegels"; the game finds what the ball hit by tag.
static int RoLayer() { return 0; }

// a ramp's box: front top edge 2 mm under the lane at y0, back top edge h up, deep enough to reach under the lane
static void RoRampPose(const BPRamp &r, float x, BFVec3 &pos, BPQuat &q, BFVec3 &scale) {
    float th = r.deg * 0.0174533f, L = r.h / sinf(th), t = r.h / cosf(th) + 0.25f;
    scale = { r.w, L, t };
    q = { sinf(th * 0.5f), 0, 0, cosf(th * 0.5f) };
    pos = { sLaneX + x, sFoulY + r.y0 + 0.5f * L * cosf(th) + 0.5f * t * sinf(th), sLaneZ - 0.002f + 0.5f * L * sinf(th) - 0.5f * t * cosf(th) };
}

// ---- the barstool: a Brunswick-style pin stool ----
// A flat X of four chrome bars from a low hub, a bowling pin (the game's own pin model, wearing the pin library's
// Brunswick Max Crown picture) standing on the hub as the post, a round chrome foot ring round the pin's belly on four
// struts from the pin's foot, and a round seat on the pin's head: blue sides with white crowns, a grey vinyl top with the
// Brunswick logo and three ball holes. The pieces have no colliders: a ball that reaches a stool is bounced off it
// by BowlingPlus (RoStoolBounce), so the legs never trip it up and the shot always ends in a gutter.
static const float kStoolLegR = 0.17f;             // the legs' reach from the post (metres)
static const float kStoolReach = 0.245f;           // ball centre to the stool's middle when the ball meets a leg or the ring
static const float kStoolPinH = 0.44f;             // the post: a pin 1.15 x real size
static const float kStoolPinBase = 0.065f;         // ...standing on the hub

static BPQuat QMul(BPQuat a, BPQuat b) {
    return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
static BPQuat QAxis(float ax, float ay, float az, float rad) {
    float s = sinf(rad * 0.5f);
    return { ax * s, ay * s, az * s, cosf(rad * 0.5f) };
}

// The game's own pin model: PinsRender/PinsRender/candlepin_graphicsN/pin_graphics/polySurface60 (the lane's visible
// pins, "pin_diff" material). Taken from the one standing on the head pin's spot (its renderer's world box must be a
// standing pin's), with its scale and height; cloned (Object.Instantiate: just a MeshFilter and a MeshRenderer), scaled
// up to kStoolPinH and turned so its Brunswick side faces the bowler (RoStoolPin).
static Ref sRoPinSrc;
static BFVec3 sRoPinScale = { 1, 1, 1 };
static bool sRoPinKnown = false;
static const MethodInfo *sRoFindGO = nullptr, *sRoInstantiate = nullptr, *sRoGetRot = nullptr, *sRoLossy = nullptr, *sRoBounds = nullptr;
static float sRoPinTall = 0.381f;                 // the source pin's height on the lane (its renderer's bounds)

static void RoFindPinModel() {
    if (sRoPinKnown && sRoPinSrc.get()) return;
    if (!sRoFindGO) {
        sRoFindGO = XM(sRoGO, "Find", 1, "System.String");
        sRoInstantiate = XM(X.Object, "Instantiate", 1, "UnityEngine.Object");
        sRoGetRot = XM(X.Transform, "get_rotation", 0);
        sRoLossy = XM(X.Transform, "get_lossyScale", 0);
        sRoBounds = XM(sRoRenderer, "get_bounds", 0);
    }
    if (!sRoFindGO || !sRoInstantiate || !sRoGetRot || !sRoLossy || !sRoBounds || !X.tr_getPos || !sRoRenderer) return;
    Il2CppArray *kegs = TurnKegels();
    void *keg = kegs && Len(kegs) ? Elem(kegs, 0) : nullptr;
    bool ok = false;
    void *ktr = Alive(keg) ? (void *)Invoke(N.GO_getTransform, keg, nullptr, &ok) : nullptr;
    Il2CppObject *kb = ok && ktr ? Invoke(X.tr_getPos, ktr, nullptr, &ok) : nullptr;
    if (!ok || !kb) return;
    BFVec3 kp = *(BFVec3 *)Unbox(kb);
    float best = 0.5f;
    for (int i = 1; i <= 10; i++) {
        char path[96];
        snprintf(path, sizeof(path), "PinsRender/PinsRender/candlepin_graphics%d/pin_graphics/polySurface60", i);
        void *fa[] = { NewString(path) };
        void *go = (void *)Invoke(sRoFindGO, nullptr, fa, &ok);
        if (!ok || !Alive(go)) continue;
        void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
        Il2CppObject *pb = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
        if (!ok || !pb) continue;
        BFVec3 p = *(BFVec3 *)Unbox(pb);
        float dx = p.x - kp.x, dy = p.y - kp.y, d = sqrtf(dx * dx + dy * dy);
        if (d >= best) continue;
        Il2CppObject *rb = Invoke(sRoGetRot, tr, nullptr, &ok);
        Il2CppObject *sb = ok && rb ? Invoke(sRoLossy, tr, nullptr, &ok) : nullptr;
        if (!ok || !sb) continue;
        // where the model stands: its renderer's world box (centre, half size); the pin's foot is the box's bottom
        void *ren = GetComp(go, TypeOf(sRoRenderer));
        Il2CppObject *bb = ren ? Invoke(sRoBounds, ren, nullptr, &ok) : nullptr;
        if (!ok || !bb) continue;
        struct { BFVec3 c, e; } box = *(decltype(box) *)Unbox(bb);
        if (box.e.z < 0.15f || box.e.z > 0.25f || box.e.x > 0.1f || box.e.y > 0.1f) continue;   // not standing
        best = d;
        sRoPinSrc.set(go);
        sRoPinTall = 2 * box.e.z;
        sRoPinScale = *(BFVec3 *)Unbox(sb);
        sRoPinKnown = true;
    }
}

static void *RoStoolPin(float x, float y, float z, int layer) {   // the post: a clone of the game's pin, 1.15 x
    RoFindPinModel();
    void *src = sRoPinSrc.get();
    if (!src || sRoParts >= kRoMaxParts) return nullptr;
    void *a[] = { src };
    bool ok = false;
    void *go = (void *)Invoke(sRoInstantiate, nullptr, a, &ok);
    if (!ok || !Alive(go)) return nullptr;
    sRoPart[sRoParts++].set(go);
    if (sRoSetName) { void *na[] = { NewString("BowlingPlus stool pin") }; Invoke(sRoSetName, go, na); }
    void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return go;
    const float k = kStoolPinH / sRoPinTall;
    BFVec3 sc = { sRoPinScale.x * k, sRoPinScale.y * k, sRoPinScale.z * k };
    // The lane's pins are set at random turns (BowlingPlus's own pin turns), so the source pin's turn says nothing about
    // where its logo is. The mesh (polySurface60: 0.38 tall along its own y, centred on its origin) wears the pin
    // picture's Brunswick logo toward its own -z (its USBC side toward +z; read from the mesh's UVs through the app's
    // own wrap-to-layout converter). Turned so its y is up (world z) and its -z faces the bowler (world -y): its x goes
    // to world -x, a half turn about (0, 1, 1)/sqrt(2).
    BPQuat front = { 0, 0.70710678f, 0.70710678f, 0 };
    BFVec3 pos = { x, y, z + 0.5f * kStoolPinH };   // the mesh's middle
    void *sa[] = { &sc };
    Invoke(sRoSetScale, tr, sa);
    void *qa[] = { &front };
    Invoke(sRoSetRot, tr, qa);
    void *pa[] = { &pos };
    Invoke(sRoSetPos, tr, pa);
    if (layer >= 0 && sRoSetLayer) { void *la[] = { &layer }; Invoke(sRoSetLayer, go, la); }
    void *m = RoMaterial(RO_PIN);
    void *r = m && sRoRenderer ? GetComp(go, TypeOf(sRoRenderer)) : nullptr;
    if (r) { void *ma[] = { m }; Invoke(sRoSetMat, r, ma); }
    sRoStoolPins++;
    return go;
}

static void RoStool(float x, float y, int layer) {
    const float z = sLaneZ;
    const BPQuat up = { 0.70710678f, 0, 0, 0.70710678f };   // a cylinder's own axis (local y) to world up (z)
    // the base: four flat chrome bars in an X (diagonal to the lane), from a low hub down to the lane
    const float hubZ = z + 0.04f, legLen = 0.18f, drop = 0.025f;
    float slope = atanf(drop / kStoolLegR);
    for (int k = 0; k < 4; k++) {
        float phi = 0.7853982f + k * 1.5707963f;
        BPQuat q = QMul(QAxis(0, 0, 1, phi - 1.5707963f), QAxis(1, 0, 0, -slope));   // local y: outwards and down
        float c = cosf(slope) * legLen * 0.5f;
        BFVec3 pos = { x + cosf(phi) * c, y + sinf(phi) * c, hubZ - sinf(slope) * legLen * 0.5f };
        RoPiece(3, pos, q, BFVec3{ 0.034f, legLen, 0.013f }, RO_CHROME, layer, 0, "BowlingPlus stool leg");
    }
    RoPiece(2, BFVec3{ x, y, z + 0.045f }, up, BFVec3{ 0.07f, 0.02f, 0.07f }, RO_CHROME, layer, 0, "BowlingPlus stool hub");
    // the post
    if (!RoStoolPin(x, y, z + kStoolPinBase, layer))
        RoPiece(2, BFVec3{ x, y, z + kStoolPinBase + kStoolPinH * 0.5f }, up, BFVec3{ 0.07f, kStoolPinH * 0.5f, 0.07f }, RO_CHROME, layer, 0, "BowlingPlus stool post");
    // the foot ring round the pin's belly: a circle of short chrome tubes
    const float ringR = 0.15f, ringZ = z + 0.18f;
    const int segs = 28;
    for (int k = 0; k < segs; k++) {
        float th = (k + 0.5f) * 6.2831853f / segs;
        BPQuat q = QAxis(0, 0, 1, th);                // local y along the ring
        BFVec3 pos = { x + ringR * cosf(th), y + ringR * sinf(th), ringZ };
        RoPiece(2, pos, q, BFVec3{ 0.014f, ringR * 3.1415927f / segs * 1.12f, 0.014f }, RO_CHROME, layer, 0, "BowlingPlus stool ring");
    }
    // ...held by four struts from the foot of the pin, out and up to the ring (over the legs)
    const float r0 = 0.035f, z0 = z + kStoolPinBase + 0.025f;
    float dr = ringR - r0, dz = ringZ - z0, len = sqrtf(dr * dr + dz * dz), lift = atan2f(dz, dr);
    for (int k = 0; k < 4; k++) {
        float phi = 0.7853982f + k * 1.5707963f, rm = r0 + 0.5f * dr;
        BPQuat q = QMul(QAxis(0, 0, 1, phi - 1.5707963f), QAxis(1, 0, 0, lift));    // local y: outwards and up
        RoPiece(2, BFVec3{ x + rm * cosf(phi), y + rm * sinf(phi), z0 + 0.5f * dz }, q, BFVec3{ 0.011f, len * 0.5f, 0.011f }, RO_CHROME, layer, 0, "BowlingPlus stool strut");
    }
    // the seat on the pin's head: blue sides with crowns; on top the grey vinyl with the logo and three ball holes
    const float seatZ = z + kStoolPinBase + kStoolPinH - 0.01f;
    RoPiece(2, BFVec3{ x, y, seatZ + 0.04f }, up, BFVec3{ 0.34f, 0.04f, 0.34f }, RO_BAND, layer, 0, "BowlingPlus stool seat");
    RoPiece(2, BFVec3{ x, y, seatZ + 0.086f }, up, BFVec3{ 0.325f, 0.008f, 0.325f }, RO_TOP, layer, 0, "BowlingPlus stool cushion");
}

// ---- gates: barriers across part of the lane (as in Wii bowling) ----
// One or two on one line across the lane. Each is a striped panel on two chrome posts with feet; a gate at the lane's
// edge stops 2.7 cm short of it (the ball in the gutter would show through it). No colliders: BowlingPlus bounces a ball
// that meets a panel back off its face and along it into the nearer gutter (RoGateBounce); the shot scores 0.
static const float kGateThick = 0.05f, kGateBottom = 0.045f, kGateTall = 0.20f, kGateEdge = 0.50f;

static void RoGates(const BPGateLayout &G, int layer) {
    const BPQuat up = { 0.70710678f, 0, 0, 0.70710678f };   // local y up, local z toward the bowler (the cube's
                                                            // +z face shows the picture upright: u = 0.5 - x, v = 0.5 + y)
    const float y = sFoulY + G.y, z = sLaneZ;
    for (int i = 0; i < G.n; i++) {
        float x0 = fmaxf(G.g[i].x0, -kGateEdge), x1 = fminf(G.g[i].x1, kGateEdge), w = x1 - x0;
        RoPiece(3, BFVec3{ sLaneX + 0.5f * (x0 + x1), y, z + kGateBottom + 0.5f * kGateTall }, up,
                BFVec3{ w, kGateTall, kGateThick }, RO_GATE, layer, 0, "BowlingPlus gate");
        for (int e = 0; e < 2; e++) {
            float px = sLaneX + (e ? x1 : x0);
            RoPiece(2, BFVec3{ px, y, z + 0.14f }, up, BFVec3{ 0.04f, 0.14f, 0.04f }, RO_CHROME, layer, 0, "BowlingPlus gate post");
            RoPiece(3, BFVec3{ px, y, z + 0.008f }, BPQuat{ 0, 0, 0, 1 }, BFVec3{ 0.045f, 0.22f, 0.016f }, RO_CHROME, layer, 0, "BowlingPlus gate foot");
        }
    }
}

// one lane layout: what RoBuildShot puts on the lane (a rack's, or a replayed shot's)
static float sRoReplayX = NAN;                    // a replayed sliding ramp's x (NAN: follow the clock)
static float RoRampX(int i);
struct RoShot { int kind, layout; bool moving; float moveA, moveBaseX; double moveT0; };
static RoShot sRoLive = { 0, -1, false, 0, 0, 0 };   // the rack's own layout (put back after a replay)
static int sRoShowing = -1;                        // what's on the lane: -1 the rack's, -2 nothing (a replay we
                                                   // don't know), else the replayed shot's snapshot

static bool RoBuildShot(const RoShot &sh, bool log) {
    RoClear(nullptr);
    if (!sLaneRef) { sRoWhy = "lane not found yet"; return false; }
    if (sh.kind == 0 || sh.layout < 0) return false;
    int layer = RoLayer();
    sRoMoving = false;
    if (sh.kind == 1) {
        if (sh.layout >= kRampLayoutCount) return false;
        const BPRampLayout &L = kRampLayouts[sh.layout];
        sRoKind = 1; sRoLayout = sh.layout;
        sRoMoving = sh.moving; sRoMoveA = sh.moveA; sRoMoveBaseX = sh.moveBaseX; sRoMoveT0 = sh.moveT0;
        for (int i = 0; i < L.n; i++) {
            BFVec3 pos, scale; BPQuat q;
            RoRampPose(L.r[i], i == 0 && sRoMoving ? RoRampX(0) : L.r[i].x, pos, q, scale);
            RoPiece(3, pos, q, scale, 0, layer, 3, "BowlingPlus ramp");
        }
        if (log) Bp175Log("ramps: \"%s\" (%d ramp%s)%s", L.name, L.n, L.n == 1 ? "" : "s", sRoMoving ? ", sliding" : "");
    } else if (sh.kind == 3) {
        if (sh.layout >= kGateLayoutCount) return false;
        const BPGateLayout &G = kGateLayouts[sh.layout];
        sRoKind = 3; sRoLayout = sh.layout;
        RoGates(G, layer);
        if (log) Bp175Log("ramps: gates \"%s\" (%d gate%s at %.1f m)", G.name, G.n, G.n == 1 ? "" : "s", G.y);
    } else {
        if (sh.layout >= kStoolLayoutCount) return false;
        const BPStoolLayout &L = kStoolLayouts[sh.layout];
        sRoKind = 2; sRoLayout = sh.layout;
        for (int i = 0; i < L.n; i++) RoStool(sLaneX + L.s[i].x, sFoulY + L.s[i].y, layer);
        if (log) Bp175Log("ramps: obstacles \"%s\" (%d barstool%s)", L.name, L.n, L.n == 1 ? "" : "s");
    }
    if (!sRoParts) { sRoKind = 0; sRoLayout = -1; sRoMoving = false; sRoFails++; sRoWhy = "couldn't make the pieces"; return false; }
    sRoWhy = "on the lane";
    return true;
}

static bool RoBuild(bool lastFrame) {              // a new random layout for a new rack
    RoShot sh = { 0, -1, false, 0, 0, 0 };
    // which kinds are on (Ramps, Barstools, Gates in the menu; all off counts as all on), picked in proportion to
    // their number of layouts
    bool useR = gBF.roRamps, useS = gBF.roStools, useG = gBF.roGates;
    if (!useR && !useS && !useG) useR = useS = useG = true;
    int nR = useR ? kRampLayoutCount : 0, nS = useS ? kStoolLayoutCount : 0, nG = useG ? kGateLayoutCount : 0;
    int roll = (int)(RoRand() % (uint32_t)(nR + nS + nG));
    int kind = roll < nR ? 1 : roll < nR + nS ? 2 : 3;
    if (useR && lastFrame && RoRand() % 100 < 45) { kind = 1; sh.moving = true; }
    if (kind == 3) {
        int pick;
        for (int tries = 0; ; tries++) { pick = (int)(RoRand() % (uint32_t)kGateLayoutCount); if (pick != sRoLastGate || tries > 20) break; }
        sh.kind = 3; sh.layout = pick; sRoLastGate = pick;
    } else if (kind == 1) {
        int pick;
        for (int tries = 0; ; tries++) {
            pick = (int)(RoRand() % (uint32_t)kRampLayoutCount);
            if (tries > 20) break;
            if (pick == sRoLastLayout) continue;
            if (sh.moving && kRampLayouts[pick].n != 1) continue;              // only single ramps slide
            if (sh.moving && kRampLayouts[pick].r[0].w > 0.6f) continue;
            break;
        }
        const BPRampLayout &L = kRampLayouts[pick];
        if (sh.moving && L.n != 1) sh.moving = false;
        sh.kind = 1; sh.layout = pick; sRoLastLayout = pick;
        if (sh.moving) {
            sh.moveA = 0.5f - 0.5f * L.r[0].w - 0.02f;
            sh.moveBaseX = 0;
            float s0 = sh.moveA > 0.01f ? fmaxf(-1.0f, fminf(1.0f, L.r[0].x / sh.moveA)) : 0.0f;
            sh.moveT0 = BP175_CLOCK - asinf(s0) / 6.2831853f * 7.0;   // it starts where the layout puts it
        }
    } else {
        int pick;
        for (int tries = 0; ; tries++) { pick = (int)(RoRand() % (uint32_t)kStoolLayoutCount); if (pick != sRoLastStool || tries > 20) break; }
        sh.kind = 2; sh.layout = pick; sRoLastStool = pick;
    }
    sRoLive = sh;
    sRoShowing = -1;
    if (!RoBuildShot(sh, true)) return false;
    sRoBuilds++;
    return true;
}

static float RoRampX(int i) {                       // a ramp's x now (lane-relative), sliding in the last frame
    const BPRampLayout &L = kRampLayouts[sRoLayout];
    if (!sRoMoving) return L.r[i].x;
    if (sRoReplayX == sRoReplayX) return sRoReplayX;   // a replay: where it was when the ball was where it is now
    double t = BP175_CLOCK - sRoMoveT0;
    return sRoMoveBaseX + sRoMoveA * sinf((float)(t * 6.2831853 / 7.0));
}

static void RoMoveTick() {
    if (!sRoMoving || sRoKind != 1 || sRoParts < 1) return;
    void *go = sRoPart[0].get();
    bool ok = false;
    void *tr = go ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    if (!ok || !tr) return;
    BFVec3 pos, scale; BPQuat q;
    RoRampPose(kRampLayouts[sRoLayout].r[0], RoRampX(0), pos, q, scale);
    void *pa[] = { &pos };
    Invoke(sRoSetPos, tr, pa);
}

// the shot scores 0: the ball goes into the nearer gutter, keeping its speed down the lane. It's put just above the
// gutter's middle (x +-0.649 m), clear of the lane edge, the planks and the dividers, and drops in: the engine would
// push an overlapping ball out at any speed (InventaryData.ResetRigidBody sets its max depenetration to 100000).
static void RoToGutter(const BFVec3 &p, const char *why, float speed = 0) {   // speed: down the gutter (0: the ball's own)
    void *rb = BallBody();
    BFVec3 v = { 0, 0, 0 };
    if (!rb || !sRoRbSetPos || !BpBallVel(rb, v)) return;
    float side = p.x - sLaneX >= 0 ? 1.0f : -1.0f;
    BFVec3 to = { sLaneX + side * 0.649f, p.y, sLaneZ + 0.115f };
    void *pa[] = { &to };
    Invoke(sRoRbSetPos, rb, pa);
    BFVec3 nv = { 0, speed > 0 ? speed : fmaxf(v.y, 2.0f) * 0.9f, 0 };
    void *va[] = { &nv };
    Invoke(N.RB_setVel, rb, va);
    Bp175Log("ramps: %s, 0 for this shot", why);
}

static float SegDist2(float ax, float ay, float bx, float by, float px, float py) {   // point to segment, squared
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 1e-8f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float qx = ax + t * dx - px, qy = ay + t * dy - py;
    return qx * qx + qy * qy;
}

static bool RoOnRamp(const BFVec3 &p) {           // over a ramp's footprint (or just before it)
    if (sRoKind != 1 || sRoLayout < 0) return false;
    const BPRampLayout &L = kRampLayouts[sRoLayout];
    float lx = p.x - sLaneX, ly = p.y - sFoulY;
    for (int i = 0; i < L.n; i++) {
        const BPRamp &r = L.r[i];
        float back = r.y0 + r.h / tanf(r.deg * 0.0174533f);
        if (ly > r.y0 - 0.3f && ly < back + 0.05f && fabsf(lx - RoRampX(i)) < 0.5f * r.w + 0.12f) return true;
    }
    return false;
}

// the ball meets a barstool (it has no collider of its own): it bounces off the legs like off a heavy steel stand.
// Put it where it touched (kStoolReach from the stool's middle), reflect its velocity off the contact normal with some
// loss, scrub most of its spin (so the hook can't bring it back) and keep it going down the lane and off to the side the
// contact points to, fast enough to reach the gutter before the pins: a shot that hits a barstool scores 0.
static bool RoStoolBounce(const BFVec3 &p, int i) {
    const BPStoolLayout &L = kStoolLayouts[sRoLayout];
    void *rb = BallBody();
    BFVec3 v = { 0, 0, 0 };
    if (!rb || !BpBallVel(rb, v)) return false;
    float sx = L.s[i].x, sy = L.s[i].y;
    float ax = sRoPrev.x - sLaneX, ay = sRoPrev.y - sFoulY, bx = p.x - sLaneX, by = p.y - sFoulY;
    float R = kStoolReach, cx = bx, cy = by;
    float fx = ax - sx, fy = ay - sy, dx = bx - ax, dy = by - ay;
    float qa = dx * dx + dy * dy, qb = 2 * (fx * dx + fy * dy), qc = fx * fx + fy * fy - R * R;
    float db = sqrtf((bx - sx) * (bx - sx) + (by - sy) * (by - sy));
    bool inside = db < R - 0.01f;                   // the ball's centre is in the stool's reach right now
    if (qc <= 0) {                                  // already inside at the last frame: push out from where it is now
        if (!inside) return false;                  // ...and it's on its way out
        float ox = bx - sx, oy = by - sy;
        if (db < 1e-4f) { ox = dx; oy = dy; db = sqrtf(ox * ox + oy * oy); }
        if (db < 1e-4f) { ox = 1; oy = 0; db = 1; }
        cx = sx + ox / db * R; cy = sy + oy / db * R;
    } else if (qa > 1e-8f) {                        // first touch along the frame's path
        float disc = qb * qb - 4 * qa * qc;
        float t = disc > 0 ? (-qb - sqrtf(disc)) / (2 * qa) : 1;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        cx = ax + t * dx; cy = ay + t * dy;
    }
    float nx = cx - sx, ny = cy - sy, nl = sqrtf(nx * nx + ny * ny);
    if (nl < 1e-4f) return false;
    nx /= nl; ny /= nl;
    float vn = v.x * nx + v.y * ny;
    if (vn >= 0 && !inside) return false;           // moving away from it already
    float speed = sqrtf(v.x * v.x + v.y * v.y);
    if (speed < 0.3f) return false;
    // reflect: restitution 0.45 along the normal, some friction along the leg (a ball found already inside and
    // leaving is just put back outside, going the way it was)
    float e = 0.45f;
    float tx = v.x - vn * nx, ty = v.y - vn * ny;
    float vx = vn < 0 ? 0.85f * tx - e * vn * nx : v.x, vy = vn < 0 ? 0.85f * ty - e * vn * ny : v.y;
    // Off to the side the contact points to. Met head-on, to the nearer gutter (a coin toss for a stool in the middle):
    // the stools of a pair stand at the same distance, and a ball sent across the lane toward the other one bounced
    // between the two.
    float side = fabsf(nx) > 0.05f ? (nx > 0 ? 1.0f : -1.0f) : fabsf(sx) > 0.02f ? (sx > 0 ? 1.0f : -1.0f) : (RoRand() & 1) ? 1.0f : -1.0f;
    if (sRoStoolHit) {                              // a second stool in one throw: straight into the gutter
        sRoDecided = true;
        RoToGutter(p, "hit a second barstool", sRoStoolV);
        sRoBounces++;
        return true;
    }
    float out = 0.8f * speed;                       // what's left after the knock
    float pinsY = sLaneRef ? sHeadY - sFoulY : 18.263f;
    float left = fmaxf(pinsY - 0.9f - cy, 0.3f);
    float dist = 0.53f - side * cx + 0.05f;         // to just over the gutter's edge
    // Off to the side: fast enough to reach the gutter before the pins, and at least as fast as what bounced back off
    // the stool's front. Down the lane as it bounced, but never back into the stool (vx nx + vy ny >= 0 for a contact on
    // its front) and never back up the lane more steeply than one in two: a ball that meets a stool head-on bounces back
    // a little and off to the side, into the gutter, then down it (RoStoolsTick). 1.7.5 and 1.7.6's second build kept a
    // third of the speed going forward whatever the contact, so a ball that met a stool nearly head-on went into it again
    // every frame, slower each time, until it was too slow to bounce and rolled through; and one sent across the lane
    // from the inside of a pair bounced between the two (tools/tests/stools found both). The speed left is then taken
    // off evenly, so the direction stays.
    float need = 1.2f * dist / (left / fmaxf(vy, 0.35f * speed));
    float back = -e * vn * fabsf(ny);
    vx = side * fmaxf(fmaxf(need, fabsf(vx)), back);
    float vyMax = ny < -1e-3f ? vx * nx / -ny : 2.0f * fabsf(vx), vyMin = -0.5f * fabsf(vx);
    vy = fmaxf(fminf(vy, vyMax), vyMin);
    // Sent across the lane toward another stool (the inside of a pair side by side), it goes behind it (as far down the
    // lane as it may) or in front of it (as far back) if one of those is clear all the way to the gutter.
    auto clear = [&](float wy) {
        float t = dist / fmaxf(fabsf(vx), 1e-3f), ex = cx + vx * t, ey = cy + wy * t;
        for (int j = 0; j < L.n; j++)
            if (j != i && SegDist2(cx, cy, ex, ey, L.s[j].x, L.s[j].y) < (kStoolReach + 0.01f) * (kStoolReach + 0.01f)) return false;
        return true;
    };
    if (!clear(vy)) { if (clear(vyMax)) vy = vyMax; else if (clear(vyMin)) vy = vyMin; }
    float sp = sqrtf(vx * vx + vy * vy);
    if (sp > out) { vx *= out / sp; vy *= out / sp; }
    BFVec3 to = { sLaneX + cx, sFoulY + cy, p.z };
    BFVec3 nv = { vx, vy, v.z };
    if (sRoRbSetPos) { void *pa[] = { &to }; Invoke(sRoRbSetPos, rb, pa); }
    void *va[] = { &nv };
    Invoke(N.RB_setVel, rb, va);
    if (N.RB_getAngVel && N.RB_setAngVel) {         // the knock takes most of the spin off
        bool ok = false;
        Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
        if (ok && bw) {
            BFVec3 w = *(BFVec3 *)Unbox(bw);
            BFVec3 nw = { w.x * 0.3f, w.y * 0.3f, w.z * 0.3f };
            void *wa[] = { &nw };
            Invoke(N.RB_setAngVel, rb, wa);
        }
    }
    if (!sRoStoolHit) { sRoStoolHits++; sRoStoolT = BP175_CLOCK; sRoStoolV = fmaxf(0.5f * speed, 3.0f); }
    sRoStoolHit = true;
    sRoBounces++;
    Bp175Log("ramps: bounced off barstool %d (%.2f, %.2f) -> (%.2f, %.2f), 0 for this shot", i + 1, v.x, v.y, vx, vy);
    return true;
}

// the throw among barstools, each frame (p: the ball; lx, ly, lz: the same against the lane's centre, foul line and
// surface). The stools are looked at before the gutter: a fast ball at a low frame rate can cross a stool's reach and
// the lane's edge in one frame (up to 1.7.6's second build it was then just taken as in the gutter, through the leg).
// After a stool, once the ball is over the gutter (or 2.5 s on, wherever it is), it goes down the gutter like after
// a gate: a ball sent along the stool's edge to the side has little speed down the lane.
static void RoStoolsTick(const BFVec3 &p, float lx, float ly, float lz) {
    const BPStoolLayout &L = kStoolLayouts[sRoLayout];
    float lastY = 0;
    float ax = sRoPrev.x - sLaneX, ay = sRoPrev.y - sFoulY;
    bool gutter = ly > 0.3f && fabsf(lx) > 0.58f;
    int bounces = sRoBounces;
    for (int i = 0; i < L.n; i++) {
        lastY = fmaxf(lastY, L.s[i].y);
        float d2 = SegDist2(ax, ay, lx, ly, L.s[i].x, L.s[i].y);
        if (lz < 0.70f && d2 < sRoStoolMin * sRoStoolMin) sRoStoolMin = sqrtf(d2);
        if (lz < 0.70f && d2 < kStoolReach * kStoolReach && RoStoolBounce(p, i)) break;
    }
    if (sRoBounces != bounces) return;             // just bounced: it's back on the lane at the stool
    if (sRoStoolHit && (fabsf(lx) > 0.56f || BP175_CLOCK - sRoStoolT > 2.5)) {
        sRoDecided = true;
        RoToGutter(p, "hit a barstool", sRoStoolV);
        return;
    }
    if (gutter) { sRoDecided = true; return; }     // in a gutter already: 0 anyway
    if (!sRoStoolHit && ly > lastY + 0.5f) {                              // cleared them
        sRoDecided = true;
        if (sRoStoolMin < kStoolReach - 0.03f) {   // shouldn't happen: it came that close and wasn't bounced
            sRoPassed++;
            Bp175Log("ramps: the ball came within %.2f m of a barstool's middle without a bounce", sRoStoolMin);
        }
    }
    // after a barstool the shot is 0: a ball that is somehow still on the lane near the pins goes in the gutter
    float pinsY = sLaneRef ? sHeadY - sFoulY : 18.263f;
    if (sRoStoolHit && !sRoDecided && ly > pinsY - 1.2f) {
        sRoDecided = true;
        sRoLateGutters++;
        RoToGutter(p, "still on the lane after a barstool");
    }
}

static void RoSnapStart();
static void RoSnapSample(const BFVec3 &p);

// the ball meets a gate's panel: it's put against the face, bounces back a little and runs along the face toward the
// nearer gutter, spin mostly gone; RoThrowTick sends it down the gutter once it's there. The shot scores 0.
static bool RoGateBounce(const BFVec3 &p, float cx, float face, int i) {
    void *rb = BallBody();
    BFVec3 v = { 0, 0, 0 };
    if (!rb || !BpBallVel(rb, v) || v.y <= 0.2f) return false;
    float speed = sqrtf(v.x * v.x + v.y * v.y);
    float side = fabsf(cx) > 0.01f ? (cx > 0 ? 1.0f : -1.0f) : ((RoRand() & 1) ? 1.0f : -1.0f);
    float vx = side * fminf(fmaxf(0.55f * speed, 2.0f), 5.0f), vy = -fminf(0.15f * v.y, 0.8f);
    BFVec3 to = { sLaneX + cx, sFoulY + face - 0.005f, p.z };
    BFVec3 nv = { vx, vy, fminf(v.z, 0.0f) };
    if (sRoRbSetPos) { void *pa[] = { &to }; Invoke(sRoRbSetPos, rb, pa); }
    void *va[] = { &nv };
    Invoke(N.RB_setVel, rb, va);
    if (N.RB_getAngVel && N.RB_setAngVel) {
        bool ok = false;
        Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
        if (ok && bw) {
            BFVec3 w = *(BFVec3 *)Unbox(bw);
            BFVec3 nw = { w.x * 0.2f, w.y * 0.2f, w.z * 0.2f };
            void *wa[] = { &nw };
            Invoke(N.RB_setAngVel, rb, wa);
        }
    }
    sRoGateHit = true;
    sRoGateT = BP175_CLOCK;
    sRoGateV = fmaxf(0.6f * speed, 3.0f);
    sRoGateHits++;
    Bp175Log("ramps: hit gate %d at x %.2f (%.2f m/s), off to the %s gutter, 0 for this shot", i + 1, cx, speed, side > 0 ? "2-pin side" : "7-pin side");
    return true;
}

static void RoPinsStart();                       // (the last frame's pins, below)

static void RoThrowTick() {
    BFVec3 p;
    if (!BpBallPos(p)) return;
    if (!sRoThrow) {
        void *rb = BallBody();
        BFVec3 v;
        // let go: off the hand (not kinematic) and moving. Up to 1.7.6's second build a ball still in the hand
        // swinging faster than 1 m/s counted, and the damper below then worked on the swing (see DampTick).
        if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true) || !BpBallVel(rb, v) || v.x * v.x + v.y * v.y < 1.0f) return;
        sRoThrow = true; sRoThrew = true; sRoDecided = false; sRoHit = false; sRoAirEarly = false; sRoPrev = p;
        sRoStoolHit = false; sRoLateDone = false; sRoGateHit = false; sRoStoolMin = 9;
        DampStart(8.0);
        RoSnapStart();
        RoPinsStart();
    }
    RoSnapSample(p);
    if (sRoGateHit && !sRoDecided) {               // bounced off a gate: once it's over the gutter, down the gutter
        if (fabsf(p.x - sLaneX) > 0.56f || BP175_CLOCK - sRoGateT > 1.5) {
            sRoDecided = true;
            RoToGutter(p, "hit a gate", sRoGateV);
        }
        sRoPrev = p;
        return;
    }
    if (sRoDecided || sRoKind == 0 || sRoLayout < 0) { sRoPrev = p; return; }
    float lx = p.x - sLaneX, ly = p.y - sFoulY, lz = p.z - sLaneZ;
    // in a gutter already: 0 anyway (past the foul line, the ball's centre 5 cm past the lane's edge: it's going in);
    // barstools look first (RoStoolsTick)
    if (sRoKind != 2 && ly > 0.3f && fabsf(lx) > 0.58f) { sRoDecided = true; sRoPrev = p; return; }
    if (sRoKind == 1) {
        const BPRampLayout &L = kRampLayouts[sRoLayout];
        float lastBack = 0, firstY0 = 1e9f;
        for (int i = 0; i < L.n; i++) firstY0 = fminf(firstY0, L.r[i].y0);
        if (ly < firstY0 - 0.2f && lz > 0.16f) sRoAirEarly = true;          // lofted before the ramps
        for (int i = 0; i < L.n; i++) {
            const BPRamp &r = L.r[i];
            float th = r.deg * 0.0174533f, back = r.y0 + r.h / tanf(th);
            lastBack = fmaxf(lastBack, back);
            float dx = fabsf(lx - RoRampX(i));
            bool on = false;
            if (ly >= r.y0 && ly <= back && dx <= 0.5f * r.w + 0.02f) {
                float hs = (ly - r.y0) * tanf(th);              // the ramp's surface under the ball
                on = hs > 0.025f && lz >= 0.108f + 0.5f * hs && lz <= 0.108f + hs + 0.15f;
            }
            // riding the ramp's side edge: the ball's centre is just outside the ramp but the ball sits on its corner,
            // lifted off the lane (it rolls off the side, still going for the pins)
            if (!on && ly >= r.y0 && ly <= back && dx <= 0.5f * r.w + 0.10f) {
                float hs = (ly - r.y0) * tanf(th);
                on = hs > 0.03f && lz >= 0.108f + 0.02f && lz <= 0.108f + hs + 0.15f;
            }
            // just past it and flying (a slow frame can skip the climb itself), unless it was lofted over everything
            if (!on && !sRoAirEarly && ly > back && ly < back + 2.5f && dx < 0.5f * r.w + 0.3f && lz > 0.19f) on = true;
            if (on) {
                sRoHit = true;
                sRoDecided = true;
                sRoHits++;
                Bp175Log("ramps: over ramp %d of \"%s\"", i + 1, L.name);
                break;
            }
        }
        if (!sRoDecided && ly > lastBack + 0.6f) {
            sRoDecided = true;
            sRoMisses++;
            RoToGutter(p, "missed the ramp");
        }
    } else if (sRoKind == 3) {
        const BPGateLayout &G = kGateLayouts[sRoLayout];
        float face = G.y - 0.5f * kGateThick - 0.108f;   // the ball's centre when it meets a panel's face
        float ax = sRoPrev.x - sLaneX, ay = sRoPrev.y - sFoulY;
        if (ay < face && ly >= face && lz - 0.108f < kGateBottom + kGateTall) {   // reached the line, not flying over
            float t = (face - ay) / fmaxf(ly - ay, 1e-5f), cx = ax + t * (lx - ax);
            for (int i = 0; i < G.n; i++) {
                float x0 = fmaxf(G.g[i].x0, -kGateEdge), x1 = fminf(G.g[i].x1, kGateEdge);
                if (cx >= x0 - 0.10f && cx <= x1 + 0.10f && RoGateBounce(p, cx, face, i)) break;
            }
        }
        if (!sRoGateHit && ly > G.y + 0.5f) sRoDecided = true;           // through the opening
    } else RoStoolsTick(p, lx, ly, lz);
    sRoPrev = p;
}

// ---- replays: show the layout each shot was bowled on ----
// A new rack gets a new layout as soon as the pins are reset, so a replay watched later would show the wrong lane.
// Every shot bowled on a layout keeps a snapshot: the layout, the replay's own frame and throw numbers, and where the
// ball crossed the foul line and its breakpoint, read from the game's recording (RunPsycsTest.replayManager) through
// ReplayManager's own getters. In the replayer, the playing ReplayManager (ReplayerInterfaceManager.replayManagers
// [curRecordId], or any that is playing) is asked the same things; the snapshot that matches is put on the lane,
// nothing if none does (a shot from before, or with no obstacles), and the rack's layout comes back after the replay.
// A sliding ramp follows the ball: its x was sampled against the ball's distance down the lane while it was bowled.
struct RoSnap {
    RoShot shot;
    int frame, thr;                                // ReplayData.FrameIndex / ThrowIndex
    BFVec3 foul, brk;                              // the ball after the foul line, at the breakpoint
    int n;                                         // a sliding ramp's x against the ball's y
    float sy[96], sx[96];
    bool used, keyed;
    uint32_t seq;
};
static const int kRoSnaps = 24;
static RoSnap sRoSnaps[kRoSnaps];
static uint32_t sRoSnapSeq = 0;
static int sRoSnapNext = 0, sRoCurSnap = -1, sRoSnapsMade = 0, sRoReplayMatches = 0, sRoReplayUnknown = 0;
static ObjRef sRoRecMgr, sRoRecData, sRoPlayData;
static bool sRoRpLooked = false;
static int sRoOffRec = -1, sRoOffPrac = -1, sRoOffIface = -1, sRoOffMgrs = -1, sRoOffCur = -1;
static const MethodInfo *sRmData = nullptr, *sRmPlayed = nullptr, *sRmFoul = nullptr, *sRmBrk = nullptr, *sRmNow = nullptr,
                        *sRdFrame = nullptr, *sRdThrow = nullptr, *sRdCount = nullptr;
static int sRoRecFrames = 0;

static int RoTypedOff(Il2CppClass *k, const char *name, const char *type) {
    char tn[160];
    return k && FieldTypeName(k, name, tn, sizeof(tn)) && !strcmp(tn, type) ? FieldOffset(k, name) : -1;
}

static bool RoReplayResolve() {
    if (sRoRpLooked) return sRmData && sRdFrame;
    sRoRpLooked = true;
    Il2CppClass *rm = FindClass("", "ReplayManager"), *rd = FindClass("", "ReplayData"), *ri = FindClass("", "ReplayerInterfaceManager");
    if (!rm || !rd || !N.RunPsycsTest) return false;
    sRoOffRec = RoTypedOff(N.RunPsycsTest, "replayManager", "ReplayManager");
    sRoOffPrac = RoTypedOff(N.RunPsycsTest, "replayPractice", "ReplayManager");
    sRoOffIface = RoTypedOff(N.RunPsycsTest, "manReplayInterface", "ReplayerInterfaceManager");
    sRoOffMgrs = RoTypedOff(ri, "replayManagers", "ReplayManager[]");
    sRoOffCur = RoTypedOff(ri, "curRecordId", "System.Int32");
    sRmData = XM(rm, "get_Data", 0);
    sRmPlayed = XM(rm, "get_IsPlayed", 0);
    sRmFoul = XM(rm, "GetBallPositionAfterFoulFrame", 0);
    sRmBrk = XM(rm, "GetBallPositionAtBreakpointFrame", 0);
    sRmNow = XM(rm, "GetBallPositionAtCurrentFrame", 0);
    sRdFrame = XM(rd, "get_FrameIndex", 0);
    sRdThrow = XM(rd, "get_ThrowIndex", 0);
    sRdCount = XM(rd, "get_FrameCount", 0);
    Bp175Log("ramps: replay lookup rec %d practice %d iface %d managers %d cur %d methods %d", sRoOffRec, sRoOffPrac, sRoOffIface,
             sRoOffMgrs, sRoOffCur, (sRmData && sRmPlayed && sRmFoul && sRmBrk && sRmNow && sRdFrame && sRdThrow) ? 1 : 0);
    return sRmData && sRdFrame;
}

static bool RoZero(const BFVec3 &a) { return a.x == 0 && a.y == 0 && a.z == 0; }

static bool RoVecOf(const MethodInfo *m, void *obj, BFVec3 &out) {
    if (!m || !obj) return false;
    bool ok = false;
    Il2CppObject *b = Invoke(m, obj, nullptr, &ok);
    if (!ok || !b) return false;
    out = *(BFVec3 *)Unbox(b);
    return true;
}

// the shot's key, from a ReplayManager holding its data
static bool RoReplayKey(void *mgr, void *&data, int &frame, int &thr, BFVec3 &foul, BFVec3 &brk) {
    bool ok = false;
    data = mgr && sRmData ? (void *)Invoke(sRmData, mgr, nullptr, &ok) : nullptr;
    if (!ok || !data) return false;
    frame = sRdFrame ? InvokeInt(sRdFrame, data, nullptr, -1) : -1;
    thr = sRdThrow ? InvokeInt(sRdThrow, data, nullptr, -1) : -1;
    foul = brk = BFVec3{ 0, 0, 0 };
    RoVecOf(sRmFoul, mgr, foul);
    RoVecOf(sRmBrk, mgr, brk);
    return true;
}

static void RoSnapStart() {                       // a throw on a layout begins
    if (sRoKind == 0 || sRoShowing != -1 || !RoReplayResolve()) { sRoCurSnap = -1; return; }
    RoSnap &sn = sRoSnaps[sRoSnapNext];
    sRoCurSnap = sRoSnapNext;
    sRoSnapNext = (sRoSnapNext + 1) % kRoSnaps;
    sn.shot = sRoLive;
    sn.frame = sn.thr = -1;
    sn.foul = sn.brk = BFVec3{ 0, 0, 0 };
    sn.n = 0;
    sn.used = true;
    sn.keyed = false;
    sn.seq = ++sRoSnapSeq;
    sRoSnapsMade++;
    void *rpt = sRPT.get();
    void *mgr = rpt && sRoOffRec >= 0 ? At<void *>(rpt, sRoOffRec) : nullptr;
    sRoRecMgr.set(mgr);
    bool ok = false;
    void *data = mgr ? (void *)Invoke(sRmData, mgr, nullptr, &ok) : nullptr;
    sRoRecData.set(ok ? data : nullptr);
    sRoRecFrames = 0;
}

static void RoSnapSample(const BFVec3 &p) {      // a sliding ramp's x against the ball's distance down the lane
    if (sRoCurSnap < 0 || !sRoMoving) return;
    RoSnap &sn = sRoSnaps[sRoCurSnap];
    float ly = p.y - sFoulY;
    if (sn.n >= 96 || (sn.n && ly < sn.sy[sn.n - 1] + 0.2f)) return;
    sn.sy[sn.n] = ly;
    sn.sx[sn.n] = RoRampX(0);
    sn.n++;
}

static void RoSnapKeyTick() {                     // after the throw: read the recording's key (kept up to date until
    if (sRoCurSnap < 0 || sFrame % 10 != 0) return;   // the next throw, in case the game fills it in late)
    void *mgr = sRoRecMgr.get();
    void *data = nullptr, *was = sRoRecData.get();
    RoSnap &sn = sRoSnaps[sRoCurSnap];
    int frame, thr;
    BFVec3 foul, brk;
    if (!RoReplayKey(mgr, data, frame, thr, foul, brk)) return;
    // the recording moved on (the game reuses its ReplayData: StartRecord clears it): keep what we read
    int count = sRdCount ? InvokeInt(sRdCount, data, nullptr, -1) : -1;
    if ((was && data != was) || count < sRoRecFrames) { sRoCurSnap = -1; return; }
    sRoRecFrames = count;
    sn.frame = frame; sn.thr = thr; sn.foul = foul; sn.brk = brk;
    sn.keyed = frame >= 0 || !RoZero(foul) || !RoZero(brk);
}

static void *RoReplayPlayer() {                   // the ReplayManager the replayer is playing
    void *rpt = sRPT.get();
    if (!rpt) return nullptr;
    void *first = nullptr;
    void *iface = sRoOffIface >= 0 ? At<void *>(rpt, sRoOffIface) : nullptr;
    if (iface && Alive(iface) && sRoOffMgrs >= 0) {
        Il2CppArray *a = At<Il2CppArray *>(iface, sRoOffMgrs);
        int cur = sRoOffCur >= 0 ? At<int>(iface, sRoOffCur) : -1;
        if (a && cur >= 0 && (size_t)cur < Len(a)) {
            first = ((void **)Data(a))[cur];
            if (first && sRmPlayed && InvokeBool(sRmPlayed, first, nullptr, false)) return first;
        }
        for (size_t i = 0; a && i < Len(a); i++) {
            void *m = ((void **)Data(a))[i];
            if (m && sRmPlayed && InvokeBool(sRmPlayed, m, nullptr, false)) return m;
        }
    }
    int offs[2] = { sRoOffPrac, sRoOffRec };
    for (int o : offs) {
        void *m = o >= 0 ? At<void *>(rpt, o) : nullptr;
        if (m && sRmPlayed && InvokeBool(sRmPlayed, m, nullptr, false)) return m;
    }
    return first;
}

static void RoReplayTick() {
    if (!RoReplayResolve()) return;
    void *mgr = RoReplayPlayer();
    void *data = nullptr;
    int frame = -1, thr = -1;
    BFVec3 foul, brk;
    if (!mgr) return;
    if (sFrame % 5 == 0 || sRoShowing == -1) {
        if (!RoReplayKey(mgr, data, frame, thr, foul, brk)) return;
        bool fresh = data != sRoPlayData.get() || sRoShowing == -1;
        if (fresh) {
            sRoPlayData.set(data);
            int best = -2;
            float bestD = 0.06f;
            for (int k = 0; k < kRoSnaps; k++) {
                const RoSnap &sn = sRoSnaps[k];
                if (!sn.used || !sn.keyed || sn.frame != frame || sn.thr != thr) continue;
                // across the lane and up only: a saved replay may keep fewer frames (its compression), so the frame
                // nearest the foul line or the breakpoint can sit a step further down the lane, but hardly to the side
                float d = 0;
                if (!RoZero(foul) && !RoZero(sn.foul)) d += fabsf(foul.x - sn.foul.x) + fabsf(foul.z - sn.foul.z);
                if (!RoZero(brk) && !RoZero(sn.brk)) d += fabsf(brk.x - sn.brk.x);
                if (RoZero(foul) && RoZero(brk)) d = 0.05f;   // no positions to go by: the latest shot with these numbers
                if (d < bestD || (d == bestD && best >= 0 && sn.seq > sRoSnaps[best].seq)) { bestD = d; best = k; }
            }
            if (best != sRoShowing) {
                sRoReplayX = NAN;
                if (best >= 0) {
                    if (RoBuildShot(sRoSnaps[best].shot, false)) sRoReplayMatches++;
                    Bp175Log("ramps: replay of frame %d throw %d shows its layout (snapshot %d, off by %.3f m)", frame + 1, thr + 1, best, bestD);
                } else {
                    RoClear(nullptr);
                    sRoReplayUnknown++;
                    Bp175Log("ramps: replay of frame %d throw %d: no layout recorded for it, lane left clear", frame + 1, thr + 1);
                }
                sRoShowing = best;
            }
        }
    }
    if (sRoShowing >= 0 && sRoMoving && sRoKind == 1) {   // the sliding ramp, where it was when the ball was here
        const RoSnap &sn = sRoSnaps[sRoShowing];
        BFVec3 b;
        if (sn.n > 0 && RoVecOf(sRmNow, mgr, b)) {
            float ly = b.y - sFoulY, x = sn.sx[0];
            if (ly >= sn.sy[sn.n - 1]) x = sn.sx[sn.n - 1];
            else for (int i = 1; i < sn.n; i++)
                if (ly < sn.sy[i]) {
                    float t = (ly - sn.sy[i - 1]) / fmaxf(sn.sy[i] - sn.sy[i - 1], 1e-4f);
                    t = t < 0 ? 0 : t;
                    x = sn.sx[i - 1] + t * (sn.sx[i] - sn.sx[i - 1]);
                    break;
                }
            sRoReplayX = x;
            RoMoveTick();
        }
    }
}

static void RoReplayDone() {                      // out of the replayer: the rack's own layout again
    if (sRoShowing == -1) return;
    sRoShowing = -1;
    sRoReplayX = NAN;
    sRoPlayData.set(nullptr);
    if (sRoLive.kind) RoBuildShot(sRoLive, false);
    else RoClear(nullptr);
}

// A ball that was in the air came down and bounced since the last look: going up now and coming down then (a bounce
// at 60 looks a second can already be 2 cm up when it's seen, so the height alone missed some, and the ball hopped), or
// going up fast just above the lane. Up to 10 cm above its rolling height (h); DampTick then puts it back on the lane
// with no upward speed.
static bool DampBounced(bool air, float vz, float prevVz, float h) {
    return air && vz > 0.05f && h < 0.10f && (prevVz < -0.4f || (h < 0.02f && vz > 0.25f));
}

static void DampTick() {
    if (sLoc != LOC_THROWING && sLoc != LOC_ON_PINDECK) { sDampUntil = 0; return; }
    if (BP175_CLOCK > sDampUntil || !N.RB_getVel || !N.RB_setVel) return;
    BFVec3 p, v;
    void *rb = BallBody();
    if (!rb || !BpBallPos(p)) return;
    // Only a ball off the hand. In the hand it's kinematic and the animation moves it: 1.7.6's second build caught the
    // swing coming up near the lane as a "bounce" and moved the ball (the hand let go of it in the wrong place, and the
    // replay recorded it there for a frame).
    if (InvokeBool(N.RB_isKinematic, rb, nullptr, true)) { sDampAir = false; sDampPrevVz = 0; return; }
    if (!BpBallVel(rb, v)) return;
    float rest = sLaneZ + 0.108f;
    if (sLaneRef && p.y > sHeadY - 0.7f) return;  // the pins: leave the ball alone
    if (fabsf(p.x - sLaneX) > 0.55f) return;      // in a gutter
    if (RoOnRamp(p)) return;                      // climbing a ramp
    if (p.z > rest + 0.03f) sDampAir = true;
    bool bounced = DampBounced(sDampAir, v.z, sDampPrevVz, p.z - rest);
    sDampPrevVz = v.z;
    if (bounced) {
        v.z = 0;
        void *a[] = { &v };
        Invoke(N.RB_setVel, rb, a);
        static const MethodInfo *setPos = nullptr;
        if (!setPos && N.Rigidbody) setPos = XM(N.Rigidbody, "set_position", 1, "UnityEngine.Vector3");
        // (2 mm above its rolling height: a ball pushed into the lane would be thrown out of it, the game lets the
        // engine push it out at any speed)
        if (setPos && p.z > rest + 0.008f) { BFVec3 q = { p.x, p.y, rest + 0.002f }; void *pa[] = { &q }; Invoke(setPos, rb, pa); }
        sDampHits++;
        sDampPrevVz = 0;
    }
}

static bool RoOnLane() { return sRoParts > 0; }
static uint16_t RoPinsUp();

static bool RoFullRack() { return RoPinsUp() == 0x3FF; }

static uint16_t RoPinsUp() {                       // the pins up for this rack (_kegsUp), bit i for pin i + 1
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return 0;
    Il2CppArray *up = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    if (!up || Len(up) < 10) return 0;
    uint16_t m = 0;
    for (int i = 0; i < 10; i++) if (((bool *)Data(up))[i]) m |= (uint16_t)(1u << i);
    return m;
}

static bool RoPinState(int i, BFVec3 &pos, float &lean) {   // where kegel i is now, and how far it leans (degrees)
    Il2CppArray *k = TurnKegels();
    void *go = k && (size_t)i < Len(k) ? Elem(k, i) : nullptr;
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return false;
    pos = *(BFVec3 *)Unbox(pb);
    lean = TurnPinLean(i);
    return lean >= 0;
}

// A new layout only for a new rack: the game's next frame (or a new game), or, in the last frame, the full rack the
// pinsetter sets after a strike or a spare. A full rack after a throw isn't enough: a shot the game takes back (a ball
// thrown off the lane onto the next one) and a first ball that knocks nothing down leave all ten standing too, and
// up to 1.7.6's second build each of those re-rolled the layout, so a bad one could be thrown away at will. The rack a
// layout was made for is the game, its frame, and, in the last frame, whether a full rack was set again since: pins
// seen down (in _kegsUp, or knocked over during a throw, RoPinsTick) and then all ten up. A layout taken off the lane
// by something else (a new scene) comes back the same while it's the same rack, even with pins down (it used to stay
// away until the next full rack).
static ObjRef sRoRackGame;
static int sRoRackFrame = -1, sRoKept = 0, sRoPinKnocks = 0;
static bool sRoRackLast = false, sRoSawDown = false, sRoReset = false;
static RoShot sRoKeep = { 0, -1, false, 0, 0, 0 };

static bool RoKindOn(int kind) {
    bool r = gBF.roRamps, s = gBF.roStools, g = gBF.roGates;
    if (!r && !s && !g) return true;
    return kind == 1 ? r : kind == 2 ? s : kind == 3 ? g : false;
}

// What to do at a calm moment. parts: obstacles on the lane; full: all ten pins up; threw: a ball thrown since they
// were made; info: the game's frame could be read; same: the same game and frame as when they were made; reset: a
// full rack set again since; restore: the layout made for this rack can be put back (its kind still picked in the
// menu); holding: the next ball is in the hand. A rack is only taken as the same one once the next ball is picked up:
// before that the game may not have moved on to its next frame yet.
enum { RACK_WAIT = 0, RACK_TRACK, RACK_KEEP, RACK_RESTORE, RACK_NEW };
static int RoRackDecide(bool parts, bool full, bool threw, bool info, bool same, bool reset, bool restore, bool holding) {
    if (!parts) {
        if (same && !reset && restore) return RACK_RESTORE;   // the same rack, pins down or not
        return full ? RACK_NEW : RACK_WAIT;
    }
    if (!full) return RACK_WAIT;
    if (!threw) return info ? RACK_TRACK : RACK_WAIT;   // no throw since it was made: the game catching up
    if (!same || reset) return RACK_NEW;
    return holding ? RACK_KEEP : RACK_WAIT;
}

// The last frame's pins during a throw. After a strike the game racks all ten again directly (VERIFIED_NOTES 5a), so
// _kegsUp never shows them down: the pins themselves are watched instead. A pin that stood when the ball was let go
// and now leans more than 30 degrees, or has moved 5 cm along or across the lane, or dropped 5 cm, was knocked. Only
// until 2 s after the ball reaches the pins (8 s after it's let go at most): what the pinsetter does with them after
// that isn't a knock.
static BFVec3 sRoPinAt[10];
static uint16_t sRoPinWatch = 0;
static double sRoPinT0 = 0, sRoPinAtPins = 0;

static void RoPinsStart() {                        // the ball is let go
    sRoPinWatch = 0;
    sRoPinT0 = BP175_CLOCK;
    sRoPinAtPins = 0;
    if (!sRoRackLast) return;
    uint16_t up = RoPinsUp();
    for (int i = 0; i < 10; i++) {
        float lean;
        if (up >> i & 1 && RoPinState(i, sRoPinAt[i], lean)) sRoPinWatch |= (uint16_t)(1u << i);
    }
}

static void RoPinsTick() {                         // during the throw, every 5 frames
    if (!sRoPinWatch || sFrame % 5 != 0) return;
    double now = BP175_CLOCK;
    BFVec3 b;
    if (!sRoPinAtPins && BpBallPos(b) && b.y > sHeadY - 0.2f) sRoPinAtPins = now;
    if ((sRoPinAtPins && now - sRoPinAtPins > 2.0) || now - sRoPinT0 > 8.0) { sRoPinWatch = 0; return; }
    for (int i = 0; i < 10; i++) {
        if (!(sRoPinWatch >> i & 1)) continue;
        BFVec3 p;
        float lean;
        if (!RoPinState(i, p, lean)) continue;
        float dx = p.x - sRoPinAt[i].x, dy = p.y - sRoPinAt[i].y;
        if (lean > 30.0f || dx * dx + dy * dy > 0.05f * 0.05f || p.z < sRoPinAt[i].z - 0.05f) {
            sRoSawDown = true;
            sRoPinKnocks++;
            sRoPinWatch = 0;
            return;
        }
    }
}

static void RoFallTick() {                         // every 5 frames outside the replayer
    if (sFrame % 5 != 0) return;
    if (!RoFullRack()) sRoSawDown = true;
    else if (sRoSawDown) sRoReset = true;
}

static void RoRackTick() {
    // once the rack is surely done: holding the ball, or a second and a half after the throw at the rack or the top screen
    bool calm = sLoc == LOC_START_POS || ((sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN) && sFrame - sRoLastThrowFrame > 90);
    if (!calm || sFrame % 15 != 0 || !sLaneRef) return;
    bool full = RoFullRack();
    if (!full && sRoParts) return;
    void *g = GmGame();
    int cur = -1, count = 10;
    bool end = false;
    bool info = GmGameInfo(g, cur, count, end);
    bool same = info && g == sRoRackGame.get() && cur == sRoRackFrame;
    switch (RoRackDecide(sRoParts > 0, full, sRoThrew, info, same, sRoReset, sRoKeep.kind && RoKindOn(sRoKeep.kind), sLoc == LOC_START_POS)) {
    case RACK_WAIT: return;
    case RACK_TRACK: sRoRackGame.set(g); sRoRackFrame = cur; sRoRackLast = cur >= count - 1; return;
    case RACK_KEEP: sRoThrew = false; sRoKept++; return;
    case RACK_RESTORE:
        sRoLive = sRoKeep;
        sRoShowing = -1;
        if (RoBuildShot(sRoKeep, true)) { sRoThrew = false; sRoKept++; }
        return;
    default:
        if (!RoBuild(info && cur >= count - 1)) return;
        sRoThrew = false;
        sRoSawDown = sRoReset = false;
        sRoKeep = sRoLive;
        sRoRackGame.set(info ? g : nullptr);
        sRoRackFrame = info ? cur : -1;
        sRoRackLast = info && cur >= count - 1;
    }
}

static void RampsTick() {
    bool want = gBF.rampsMode && InPracticeOil() && sSettled && N.ok;
    if (!want) {
        if (sRoParts) RoClear(gBF.rampsMode ? "left Practice" : "mode off");
        sRoThrow = false; sRoShowing = -1; sRoReplayX = NAN; sRoLive.kind = 0; sRoCurSnap = -1;
        return;
    }
    if (!RoResolve()) return;
    if (sRoParts && !sRoPart[0].get()) { sRoParts = 0; sRoKind = 0; sRoLayout = -1; sRoThrew = true; }   // a new scene took them
    if (sLoc == LOC_REPLAYER) { RoReplayTick(); return; }   // replays show the shot's own layout
    RoReplayDone();
    RoFallTick();
    if (sLoc == LOC_THROWING || sLoc == LOC_ON_PINDECK) { sRoLastThrowFrame = sFrame; RoMoveTick(); RoThrowTick(); RoPinsTick(); return; }
    sRoThrow = false;
    RoSnapKeyTick();
    RoMoveTick();
    RoRackTick();
}

static void RampsScoreTick() {                    // the best game in this mode, frame 1 to the end
    if (sFrame % 30 != 0 || !sSettled) return;
    void *g = GmGame();
    int cur = 0, count = 0;
    bool end = false;
    if (!GmGameInfo(g, cur, count, end)) return;
    bool on = gBF.rampsMode && BpPractice();
    if (on && g != sRoGame.get()) {               // a game we haven't seen: counts only if it starts in this mode
        static const MethodInfo *empty = nullptr;
        if (!empty) empty = FindMethod(ClassOf(g), "isCurFrameEmpty", 0);
        sRoGame.set(g);
        sRoClean = cur == 0 && !end && (!empty || InvokeBool(empty, g, nullptr, false));
        sRoScored = false;
    } else if (!gBF.rampsMode && g == sRoGame.get() && !end) sRoClean = false;
    if (end && g == sRoGame.get() && sRoClean && !sRoScored) {
        sRoScored = true;
        int score = sGmScore ? InvokeInt(sGmScore, g, nullptr, -1) : -1;
        if (score < 0) return;
        sRoLastScore = score;
        if (score > gBF.rampsBest) {
            gBF.rampsBest = score;
            BFSaveConfig();
            Bp175Log("ramps: new best game %d", score);
        } else Bp175Log("ramps: game over, %d (best %d)", score, gBF.rampsBest);
    }
}

int BFRampsLastScore(void) { return sRoLastScore; }

static void GameModeTick() {
    if (sGmRestart && sFrame - sGmRestartAt >= 2) {
        // between shots only (the pattern screen, the rack, holding the ball); asked for elsewhere, it waits a while
        bool between = sLoc == LOC_UPPER_SCREEN || sLoc == LOC_BALL_RETURNER || sLoc == LOC_START_POS || sLoc == LOC_BOTTOM_MONITOR;
        if (BpPractice() && between) {
            sGmRestart = false;
            RoClear("restart");
            sRoThrew = true;
            sRoGame.set(nullptr);
            bool ok = GmRestartGame();
            Bp175Log("game mode %d: %s", BFGameModeNow(), ok ? "the game starts again at frame 1" : sGmWhy);
        } else if (sFrame - sGmRestartAt > 600) {
            sGmRestart = false;
            sGmWhy = "not in Practice between shots";
            Bp175Log("game mode %d: set, no restart (%s)", BFGameModeNow(), sGmWhy);
        }
    }
    RampsScoreTick();
}

// ---- left or right hand (1.8.1; was "backup ball", which mirrored the spin at release): the game's own setting ----
// The game's Settings switch (Bowling.GUI.SettingsManager.LeftRightLogic) is one call, GameParams.SetSetting(G_LEFT_HAND
// 12, 1 - slider): 1 = left. Everything that cares reads it when it needs it (RunPsycsTest.ReleaseBall at the throw,
// UpdateShoes, updateGloves, ReleaseManager), so the menu and the Quick bar make the same call (saved, as the game's own
// switch does) and show what the game has. Read here on the game's thread every half second, for any thread.
static volatile int sHand = -1, sHandWant = -1;   // the game's G_LEFT_HAND (-1 not read yet), and a change asked for
static int sHandSets = 0;
int BFLeftHand(void) { int w = sHandWant; return w >= 0 ? w : sHand; }   // a change asked for shows at once
void BFRequestLeftHand(int left) { sHandWant = left ? 1 : 0; }

static void HandTick() {
    int want = sHandWant;
    if (want >= 0 && sSettled) {
        sHandWant = -1;
        if (GameSettingSet(12, want, true)) { sHandSets++; Bp175Log("hand: %s (the game's setting)", want ? "left" : "right"); }
        sHand = GameSettingGet(12);
    } else if (sSettled && sFrame % 30 == 0) sHand = GameSettingGet(12);
}

static void Bp175Tick() {                         // after SpeedTick and SpinTick
    TIMED(LaneRefTick());
    TIMED(BallStatsTick());
    TIMED(LoftTick());
    TIMED(HandTick());
    TIMED(RampsTick());
    TIMED(DampTick());
    TIMED(GameModeTick());
}

static void Bp175Debug(char *buf, size_t size) {
    snprintf(buf, size, "1.7.5: stats hidden=%d (the game's level %d, changes %d) | loft %.1f ft hud=%d throws=%d last vz %.2f h0 %.2f capped %d damped %d | lane x %.3f foul %.3f z %.4f ref=%d"
                        " | mode %d restarts %d (%s) | ramps on=%d kind %d layout %d moving %d parts %d oiled %d builds %d same rack %d (frame %d, last-frame pins knocked %d) fails %d (%s) hits %d misses %d stools %d bounces %d late %d stool pins %d best %d last %d clean %d | replays: shots kept %d showing %d matched %d unknown %d | gates hit %d | stool passes %d | kinds r%d s%d g%d | hand %d (1 left, the game's setting) set %d | loft swipe %d",
             sBsHidden ? 1 : 0, sBsGameLevel, sBsChanges, gBF.loftFt, gBF.loftHud ? 1 : 0, sLoftThrows, sLoftLastVz, sLoftLastH0, sLoftCapped, sDampHits, sLaneX, sFoulY, sLaneZ, sLaneRef ? 1 : 0,
             BFGameModeNow(), sGmRestarts, sGmWhy, gBF.rampsMode ? 1 : 0, sRoKind, sRoLayout, sRoMoving ? 1 : 0, sRoParts, sRoOiled, sRoBuilds, sRoKept, sRoRackFrame + 1, sRoPinKnocks, sRoFails, sRoWhy,
             sRoHits, sRoMisses, sRoStoolHits, sRoBounces, sRoLateGutters, sRoStoolPins, gBF.rampsBest, sRoLastScore, sRoClean ? 1 : 0,
             sRoSnapsMade, sRoShowing, sRoReplayMatches, sRoReplayUnknown, sRoGateHits, sRoPassed, gBF.roRamps ? 1 : 0, gBF.roStools ? 1 : 0, gBF.roGates ? 1 : 0,
             (int)sHand, sHandSets, gBF.loftSwipe ? 1 : 0);
}

