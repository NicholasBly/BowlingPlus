// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.8.1: keep my board, camera stays at the line, skip the pinsetter, the replay sound fix.
// ---- 1.8.1: keep board, camera stays put ----
// (shared by src/Game.mm and android/native/Game.cpp.) The decisions are src/ShotKeep.h (tools/tests/shotkeep); this
// feeds them from the game and carries them out. From the game's code (decompiled, 1.907):
//  - GameParams._playerLocation (sLoc): START_POS while you set up; the static DragManager.dragging from your finger
//    going down on the ball or the shoes (OnBeginDrag) until it lifts (ReleaseBall, which for a throw turns the
//    location THROWING). src/ShotKeep.h has the whole order, and how the first two device builds got it wrong.
//  - RunPsycsTest._dragManager (DragManager): its transform is your shoes (get_Position / set_Position; checkPositionX
//    keeps a spot inside the lane, as RunPsycsTest.ResetDragger does before its own set_Position).
//  - The follow camera is one of two (the game turns one on and the other off, e.g. RunPsycsTest.playMultiplayerReplay):
//    RunPsycsTest.moveCamera1 (MoveWithBallAnimated), whose UpdateCall (each frame, from RunPsycsTest.Update_4) follows
//    the ball once its y + adjastment_y is past yStart; and RunPsycsTest.practiceCamera (MoveWithBall), whose own Update
//    leaves the camera where it is (only its field of view, and in one game mode its start view) while the ball's y is
//    at most goToNormal and dontMove. Those gates out of reach (1e9), the camera stays where it was. Nothing in the
//    game writes them while you play (they're set up in the scene).
//  - Tap to skip the pinsetter: RunPsycsTest.endThrought (the ball and pins settled) turns the location ON_PINDECK and
//    starts curTime2ShowMenu; Update_2 counts it down there and then goes on to the next shot. The game's tap (UI, no
//    code calls it) runs RunPsycsTest.tapToSkipPinspotterAnim, which cuts the countdown to 0.01 s, and with the
//    camera left at the line the tap no longer reaches it. So while frozen at ON_PINDECK a tap (BFShotKeepTap, from
//    the same tap listeners as BFPinTapAt) calls it here.
// Keep board only in Practice (where you stand changes play: AGENTS.md rule 1); the camera everywhere (looks only).
#include "ShotKeep.h"
#include <stdarg.h>
static_assert((int)LOC_UPPER_SCREEN == (int)BP_SHOT_LOC_UPPER && (int)LOC_START_POS == (int)BP_SHOT_LOC_START && (int)LOC_THROWING == (int)BP_SHOT_LOC_THROW &&
              (int)LOC_ON_PINDECK == (int)BP_SHOT_LOC_PINDECK && (int)LOC_REPLAYER == (int)BP_SHOT_LOC_REPLAYER,
              "ShotKeep.h's locations");

static Il2CppClass *sSkDragK = nullptr;
static int sSkOffDrag = -1;
static int sSkOffCam = -1, sSkOffYStart = -1, sSkOffPCam = -1, sSkOffDontMove = -1, sSkOffGoNormal = -1;
static FieldInfo *sSkDragging = nullptr;
static const MethodInfo *sSkGetPos = nullptr, *sSkSetPos = nullptr, *sSkCheckX = nullptr, *sSkTapSkip = nullptr,
                        *sSkCompGO = nullptr, *sSkCenter = nullptr;
static int sSkCenters = 0;                  // camera re-centred after a put back (as the game does after you move)
// The game's own saved spots (PositionSave: per ball, InventoryHelper._currentBallId, then per oil pattern and the ball's
// spin type). RunPsycsTest.endThrought saves one after each throw, ResetDragger puts the shoes on it when you pick the
// ball: keep board keeps it in step (src/ShotKeep.h BPShotOut.save), so the game puts you on your board itself.
static const MethodInfo *sSkAddSaved = nullptr, *sSkGetSaved = nullptr, *sSkCurBall = nullptr;
static FieldInfo *sSkBallIdF = nullptr;
static int sSkGameSaves = 0, sSkGameSaveFails = 0, sSkGameSaveId = 0;
static BFVec3 sSkGameHad = {0, 0, 0}, sSkGameSaved = {0, 0, 0};
static volatile bool sSkTapped = false;     // a tap on the screen since the last frame (BFShotKeepTap: any thread)
static int sSkSkips = 0, sSkOffCountdown = -1, sSkOffAnim = -1, sSkOffPosStart = -1;
static int sSkStartSaves = 0, sSkStartShot = -1;   // keep board, seamless: throws whose spot the game saved as yours
static float sSkStartGame = 0, sSkStartOurs = 0;   // ...the last one: the game's x, and yours
static const MethodInfo *sSkAnimItem = nullptr, *sSkAnimSample = nullptr, *sSkStEnabled = nullptr, *sSkStWeight = nullptr,
                        *sSkStTime = nullptr;
static bool sSkLooked = false;
static BPShotState sSk;
// A camera's follow gate while frozen: the camera, the field (a float), its own value to put back.
struct SkGate { Ref obj; int off = -1; float own = 0; };
static SkGate sSkGates[3];
static int sSkNGates = 0;
static int sSkFreezes = 0, sSkPosFails = 0, sSkSetFails = 0, sSkSnapsDone = 0, sSkHolds = 0, sSkHeldShot = 0;
static BFVec3 sSkCamAtLast = {0, 0, 0};       // where the camera froze last shot, and how far from it it ended up
static int sSkEndMeasure = 0;
static float sSkEndDist = -1;
static bool sSkCamKnown = false;            // where the main camera was when it froze, and how far it's gone since
static BFVec3 sSkCamAt = {0, 0, 0};
static float sSkCamMoved = 0, sSkCamMovedLast = -1;
static char sSkWhy[160] = "not tried yet";
static int sSkBall = -1, sSkShown = -1, sSkLastFrom = -1;   // for debug info: the ball, the shoes showing
static char sSkLast[120] = "none yet";      // the last put back

// Recent events (for Copy debug info: what happened around a ball pick, a put back, the shoes going missing).
static char sSkEv[12][80];
static int sSkEvHead = 0, sSkEvCount = 0;
static void SkEvent(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(sSkEv[sSkEvHead], sizeof(sSkEv[0]), fmt, ap);
    va_end(ap);
    sSkEvHead = (sSkEvHead + 1) % 12;
    sSkEvCount++;
}
static int sSkPrevLoc = -1, sSkPrevBall = -2, sSkPrevShown = -1, sSkPrevBallShown = -1, sSkHiddenFrames = 0, sSkHiddenSeen = 0;

static void SkResolve() {
    if (sSkLooked) return;
    sSkLooked = true;
    Il2CppClass *rpt = FindClass("", "RunPsycsTest");
    Il2CppClass *cam = FindClass("", "MoveWithBallAnimated"), *pcam = FindClass("", "MoveWithBall");
    sSkDragK = FindClass("", "DragManager");
    if (rpt) {
        sSkOffDrag = FieldOffset(rpt, "_dragManager");
        sSkOffCam = FieldOffset(rpt, "moveCamera1");
        sSkOffPCam = FieldOffset(rpt, "practiceCamera");
        sSkTapSkip = XM(rpt, "tapToSkipPinspotterAnim", 0);
        sSkOffCountdown = FieldOffset(rpt, "curTime2ShowMenu");
        sSkOffAnim = FieldOffset(rpt, "_animation");
        sSkOffPosStart = FieldOffset(rpt, "positionStart");
    }
    if (sSkDragK) sSkDragging = StaticField(sSkDragK, "dragging");
    if (Il2CppClass *ps = FindClass("", "PositionSave")) {
        sSkAddSaved = XM(ps, "AddSavedPosition", 4);
        sSkGetSaved = XM(ps, "GetSavedPosition", 3);
    }
    if (N.InvHelper) {                                      // what endThrought and ResetDragger pass: the ball's id, the ball
        sSkBallIdF = StaticField(N.InvHelper, "_currentBallId");
        sSkCurBall = XM(N.InvHelper, "get_CurrentBall", 0);
    }
    if (cam) {
        sSkOffYStart = FieldOffset(cam, "yStart");
        // What the game's DragManager.ReleaseBall calls on moveCamera1 when you lift your finger after moving your
        // shoes (not a throw): the camera slides over to the ball again (moveToBallX, MoveWithBallAnimated.UpdateCall).
        sSkCenter = XM(cam, "centerOnBall", 0);
    }
    if (pcam) { sSkOffDontMove = FieldOffset(pcam, "dontMove"); sSkOffGoNormal = FieldOffset(pcam, "goToNormal"); }
    sSkGetPos = XM(sSkDragK, "get_Position", 0);
    sSkSetPos = XM(sSkDragK, "set_Position", 1, "UnityEngine.Vector3");
    sSkCheckX = XM(sSkDragK, "checkPositionX", 1);
    sSkCompGO = XM(FindClass("UnityEngine", "Component"), "get_gameObject", 0);
    Il2CppClass *anim = FindClass("UnityEngine", "Animation"), *ast = FindClass("UnityEngine", "AnimationState");
    sSkAnimItem = XM(anim, "get_Item", 1);
    sSkAnimSample = XM(anim, "Sample", 0);
    sSkStEnabled = XM(ast, "set_enabled", 1);
    sSkStWeight = XM(ast, "set_weight", 1);
    sSkStTime = XM(ast, "set_normalizedTime", 1);
    bool shoes = sSkOffDrag >= 0 && sSkGetPos && sSkSetPos;
    snprintf(sSkWhy, sizeof(sSkWhy), "%s%s%s%s%s%s", shoes ? "shoes ok" : "no shoes (keep board can't work)",
             sSkOffCam >= 0 && sSkOffYStart >= 0 ? "" : ", no moveCamera1",
             sSkOffPCam >= 0 && sSkOffDontMove >= 0 && sSkOffGoNormal >= 0 ? "" : ", no practiceCamera",
             sSkCheckX ? "" : ", no checkPositionX", sSkCenter ? "" : ", no centerOnBall", sSkDragging ? "" : ", no dragging flag");
    if (!sSkTapSkip) snprintf(sSkWhy + strlen(sSkWhy), sizeof(sSkWhy) - strlen(sSkWhy), ", no tap to skip");
    OwLog("keep board / camera: %s", sSkWhy);
}

// Move one camera's follow gate out of reach, remembering its own value.
static void SkGateOut(void *obj, int off) {
    if (!Alive(obj) || off < 0 || sSkNGates >= 3) return;
    SkGate &g = sSkGates[sSkNGates++];
    g.obj.set(obj);
    g.off = off;
    g.own = At<float>(obj, off);
    At<float>(obj, off) = 1e9f;
}

// The cameras back to following (their own values, unless the game has set new ones meanwhile).
static void SkUnfreeze() {
    for (int i = 0; i < sSkNGates; i++) {
        void *o = sSkGates[i].obj.get();
        if (o && At<float>(o, sSkGates[i].off) > 1e8f) At<float>(o, sSkGates[i].off) = sSkGates[i].own;
        sSkGates[i].obj.set(nullptr);
    }
    sSkNGates = 0;
    if (sSkCamKnown) { sSkCamMovedLast = sSkCamMoved; sSkCamAtLast = sSkCamAt; sSkEndMeasure = 6; }
    sSkCamKnown = false;
}

// The ball in your hand (its item id, the game's cached InventoryHelper._currentBall; -1 not known).
static int SkBallId() {
    void *item = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    return item && N.item_itemId >= 0 ? At<int>(item, N.item_itemId) : -1;
}

// The game's camera trip back after a shot ("toScreenBackwards" on RunPsycsTest._animation) at its end, the way
// RunPsycsTest.ChangeBall puts it there: on, weight 1, time 1, Sample, off, time 0.
static bool SkSnapBack(void *rpt) {
    void *anim = sSkOffAnim >= 0 ? At<void *>(rpt, sSkOffAnim) : nullptr;
    if (!Alive(anim) || !sSkAnimItem || !sSkAnimSample || !sSkStEnabled || !sSkStWeight || !sSkStTime) return false;
    void *na[] = { NewString("toScreenBackwards") };
    bool ok = false;
    Il2CppObject *st = Invoke(sSkAnimItem, anim, na, &ok);
    if (!ok || !st) return false;
    bool on = true, off = false;
    float one = 1, zero = 0;
    void *a1[] = { &on }, *a2[] = { &one }, *a3[] = { &off }, *a4[] = { &zero };
    Invoke(sSkStEnabled, st, a1);
    Invoke(sSkStWeight, st, a2);
    Invoke(sSkStTime, st, a2);
    Invoke(sSkAnimSample, anim, nullptr);
    Invoke(sSkStEnabled, st, a3);
    Invoke(sSkStTime, st, a4);
    return true;
}

// Start the game's camera trip back already at its end (on, weight 1, time 1), so its own Play finishes it there.
static bool SkHoldEnd(void *rpt) {
    void *anim = sSkOffAnim >= 0 ? At<void *>(rpt, sSkOffAnim) : nullptr;
    if (!Alive(anim) || !sSkAnimItem || !sSkStEnabled || !sSkStWeight || !sSkStTime) return false;
    void *na[] = { NewString("toScreenBackwards") };
    bool ok = false;
    Il2CppObject *st = Invoke(sSkAnimItem, anim, na, &ok);
    if (!ok || !st) return false;
    bool on = true;
    float one = 1;
    void *a1[] = { &on }, *a2[] = { &one };
    Invoke(sSkStEnabled, st, a1);
    Invoke(sSkStWeight, st, a2);
    Invoke(sSkStTime, st, a2);
    return true;
}

// Where the main camera is (for debug info: did it stay put?).
static bool SkCamPos(BFVec3 &p) {
    if (!N.Cam_main || !N.Comp_getTransform || !X.tr_getPos) return false;
    bool ok = false;
    void *cam = Invoke(N.Cam_main, nullptr, nullptr, &ok);
    void *tr = ok && Alive(cam) ? (void *)Invoke(N.Comp_getTransform, cam, nullptr, &ok) : nullptr;
    Il2CppObject *b = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    p = *(BFVec3 *)Unbox(b);
    return true;
}

// A tap on the screen (the tap listeners, before BFPinTapAt; any thread): the frame after, ShotKeepTick passes it to
// the game's tap to skip if the camera's frozen at the pins.
void BFShotKeepTap(void) { sSkTapped = true; }

// Each frame on the lane: what the game shows into BPShotStep, and what it says done.
// Your spot into the game's own save for the ball in your hand: PositionSave.AddSavedPosition(v, 0, _currentBallId,
// CurrentBall), the call endThrought makes after a throw. v is the game's saved Vector3 for the ball with x yours (the
// shoes' position if it has none: ResetDragger only uses one that isn't zero).
static void SkSaveForGame(BFVec3 pos, float x, int ball) {
    if (!sSkAddSaved || !sSkBallIdF || !sSkCurBall) { sSkGameSaveFails++; return; }
    int id = 0, player = 0;
    StaticRead(sSkBallIdF, &id);
    bool ok = false;
    void *bd = Invoke(sSkCurBall, nullptr, nullptr, &ok);
    if (!ok || !Alive(bd)) { sSkGameSaveFails++; return; }
    BFVec3 v = pos;
    sSkGameHad = {0, 0, 0};
    if (sSkGetSaved) {
        void *ga[] = { &player, &id, bd };
        bool gok = false;
        Il2CppObject *r = Invoke(sSkGetSaved, nullptr, ga, &gok);
        if (gok && r) sSkGameHad = *(const BFVec3 *)Unbox(r);
        if (sSkGameHad.x != 0 || sSkGameHad.y != 0 || sSkGameHad.z != 0) v = sSkGameHad;
    }
    v.x = x;
    void *a[] = { &v, &player, &id, bd };
    ok = false;
    Invoke(sSkAddSaved, nullptr, a, &ok);
    if (!ok) { sSkGameSaveFails++; return; }
    sSkGameSaves++; sSkGameSaveId = id; sSkGameSaved = v;
    SkEvent("f%d your spot into the game's save: ball %d (id %d) x %.3f (it had %.3f)", sFrame, ball, id, x, sSkGameHad.x);
}

static void ShotKeepTick() {
    bool tapped = sSkTapped;
    sSkTapped = false;
    void *rpt = sRPT.get();
    bool keep = gBF.keepBoard && BpPractice();
    bool skipOn = gBF.autoAdvance && !sInTutorial;
    if (!keep && !gBF.camStill && !skipOn && !sSkNGates) { sSk = BPShotState(); return; }
    if (!rpt || !sSettled) {                                // left the lane: nothing to carry over
        if (sSkNGates) SkUnfreeze();
        sSk = BPShotState();
        return;
    }
    SkResolve();
    BPShotIn in;
    in.loc = sLoc;
    void *rb = BallBody();
    in.ballInHand = !rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true);
    in.keepBoard = keep;
    in.camStill = gBF.camStill;
    in.autoAdvance = skipOn;
    in.countdown = sSkOffCountdown >= 0 ? At<float>(rpt, sSkOffCountdown) : 0;
    void *drag = sSkOffDrag >= 0 ? At<void *>(rpt, sSkOffDrag) : nullptr;
    BFVec3 pos = {0, 0, 0};
    in.havePos = false;
    if (Alive(drag) && sSkGetPos) {                         // the shoes (for keep board, and debug info)
        bool ok = false;
        Il2CppObject *pb = Invoke(sSkGetPos, drag, nullptr, &ok);
        if (ok && pb) { pos = *(const BFVec3 *)Unbox(pb); in.havePos = true; }
        else sSkPosFails++;
        bool dragging = false;
        if (sSkDragging) StaticRead(sSkDragging, &dragging);
        in.dragging = dragging;
        bool gok = false;
        void *go = sSkCompGO ? (void *)Invoke(sSkCompGO, drag, nullptr, &gok) : nullptr;
        in.shown = !(gok && Alive(go) && N.GO_activeInHierarchy) || InvokeBool(N.GO_activeInHierarchy, go, nullptr, true);
        in.ball = SkBallId();
        sSkBall = in.ball;
        sSkShown = in.shown;
    }
    if (sLoc != LOC_START_POS) sSkLastFrom = sLoc;
    int ballShown = -1;                                     // the ball's renderer (RunPsycsTest's sphere render)
    if (N.rpt_sphereRender >= 0 && N.GO_activeInHierarchy) {
        void *br = At<void *>(rpt, N.rpt_sphereRender);
        if (Alive(br)) ballShown = InvokeBool(N.GO_activeInHierarchy, br, nullptr, true);
    }
    if (sLoc != sSkPrevLoc || in.ball != sSkPrevBall)
        SkEvent("f%d loc %d->%d ball %d shoes %d ball shown %d", sFrame, sSkPrevLoc, sLoc, in.ball, (int)in.shown, ballShown);
    else if ((int)in.shown != sSkPrevShown || ballShown != sSkPrevBallShown)
        SkEvent("f%d shoes shown %d, ball shown %d (loc %d ball %d)", sFrame, (int)in.shown, ballShown, sLoc, in.ball);
    if (sLoc != sSkPrevLoc) sSkHiddenFrames = 0;
    if (sLoc == LOC_START_POS && (!in.shown || ballShown == 0)) {   // at the start with no shoes or no ball: the glitch?
        if (++sSkHiddenFrames == 120) { sSkHiddenSeen++; SkEvent("f%d MISSING at the start: shoes %d ball %d (ball id %d)", sFrame, (int)in.shown, ballShown, in.ball); }
    }
    sSkPrevLoc = sLoc; sSkPrevBall = in.ball; sSkPrevShown = in.shown; sSkPrevBallShown = ballShown;
    in.x = pos.x;
    in.y = pos.y;
    BPShotOut o = BPShotStep(sSk, in);
    if (o.unfreeze) SkUnfreeze();
    if (o.freeze) {
        if (sSkNGates) SkUnfreeze();
        if (sSkOffCam >= 0) SkGateOut(At<void *>(rpt, sSkOffCam), sSkOffYStart);
        if (sSkOffPCam >= 0) {
            void *pc = At<void *>(rpt, sSkOffPCam);
            SkGateOut(pc, sSkOffDontMove);
            SkGateOut(pc, sSkOffGoNormal);
        }
        sSkFreezes++;
        sSkCamMoved = 0;
        sSkCamKnown = SkCamPos(sSkCamAt);
    } else if (sSkNGates && sSkCamKnown) {
        BFVec3 c;
        if (SkCamPos(c)) {
            float dx = c.x - sSkCamAt.x, dy = c.y - sSkCamAt.y, dz = c.z - sSkCamAt.z;
            sSkCamMoved = fmaxf(sSkCamMoved, sqrtf(dx * dx + dy * dy + dz * dz));
        }
    }
    if (o.writeStart && sSkOffPosStart >= 0) {             // keep board, seamless: the spot the game saves after the shot
        float &sx = At<float>(rpt, sSkOffPosStart);         // RunPsycsTest.positionStart.x
        if (sSkStartShot != sSk.releases) {
            sSkStartShot = sSk.releases;
            sSkStartSaves++;
            sSkStartGame = sx;
            sSkStartOurs = o.startX;
            SkEvent("f%d start spot for the game %.3f -> %.3f (ball %d)", sFrame, sx, o.startX, in.ball);
        }
        sx = o.startX;
    }
    if (o.snapBack) {                                       // the shot over: no trip back from the pins
        bool ok = SkSnapBack(rpt);
        if (ok) sSkSnapsDone++;
        SkEvent("f%d camera trip back snapped%s", sFrame, ok ? "" : " (failed)");
    }
    if (o.skip && sSkTapSkip) {                             // skip the pinsetter: the game's own tap to skip
        bool ok = false;
        Invoke(sSkTapSkip, rpt, nullptr, &ok);
        SkEvent("f%d skipped the pinsetter%s", sFrame, ok ? "" : " (failed)");
    } else if (tapped && sSkNGates && sLoc == LOC_ON_PINDECK && sSkTapSkip) {   // tap to skip, with the camera at the line
        bool ok = false;
        Invoke(sSkTapSkip, rpt, nullptr, &ok);
        if (ok) sSkSkips++;
    }
    float cdNow = sSkOffCountdown >= 0 ? At<float>(rpt, sSkOffCountdown) : 0;   // after any skip above
    if (BPHoldTripBack(sSk, in, cdNow) && SkHoldEnd(rpt)) {
        sSkHolds++;
        if (sSkHeldShot != sSk.releases) { sSkHeldShot = sSk.releases; SkEvent("f%d camera trip back held at its end", sFrame); }
    }
    if (sSkEndMeasure > 0 && --sSkEndMeasure == 0) {       // where the camera ended up after the shot
        BFVec3 c;
        if (SkCamPos(c)) {
            float dx = c.x - sSkCamAtLast.x, dy = c.y - sSkCamAtLast.y, dz = c.z - sSkCamAtLast.z;
            sSkEndDist = sqrtf(dx * dx + dy * dy + dz * dz);
        }
    }
    if (o.setX && Alive(drag) && sSkSetPos) {
        BFVec3 p = pos;
        p.x = o.x;
        if (sSkCheckX) { void *ca[] = { &p }; Invoke(sSkCheckX, drag, ca); }   // inside the lane, as ResetDragger does
        void *sa[] = { &p };
        bool ok = false;
        Invoke(sSkSetPos, drag, sa, &ok);
        if (!ok) sSkSetFails++;
        // The camera follows, as after your own move: without it the shoes and ball could end up off screen.
        void *c1 = sSkOffCam >= 0 ? At<void *>(rpt, sSkOffCam) : nullptr;
        if (ok && sSkCenter && Alive(c1)) {
            bool cok = false;
            Invoke(sSkCenter, c1, nullptr, &cok);
            if (cok) sSkCenters++;
        }
        snprintf(sSkLast, sizeof(sSkLast), "ball %d x %.3f -> %.3f (asked %.3f), %d frames after loc %d -> 3, frame %d",
                 in.ball, pos.x, p.x, o.x, sSk.stayFrames, sSkLastFrom, sFrame);
        SkEvent("f%d put back ball %d x %.3f -> %.3f", sFrame, in.ball, pos.x, p.x);
    }
    if (o.save) SkSaveForGame(pos, o.saveX, in.ball);
}

// ---- replay sound (a fix for the game; src/ShotKeep.h BPReplaySoundBack): in the replayer, a replay playing again
// after a pause gets its sound back (ReplayManager._isPlayed, playSound).
static Il2CppObject *sRsType = nullptr;
static int sRsOffPlayed = -1, sRsOffSound = -1, sRsBack = 0, sRsScanAt = -1000;
static bool sRsLooked = false;
static Ref sRsMgr[4];
static int sRsN = 0;
static void ReplaySoundTick() {
    if (sLoc != LOC_REPLAYER || !sSettled) { sRsScanAt = -1000; return; }
    if (!sRsLooked) {
        sRsLooked = true;
        if (Il2CppClass *k = FindClass("", "ReplayManager")) {
            sRsType = TypeOf(k);
            sRsOffPlayed = FieldOffset(k, "_isPlayed");
            sRsOffSound = FieldOffset(k, "playSound");
        }
    }
    if (!sRsType || sRsOffPlayed < 0 || sRsOffSound < 0) return;
    if (sFrame - sRsScanAt >= 60) {                         // the replayer's replays (a few), looked for once a second
        sRsScanAt = sFrame;
        Il2CppArray *all = FindAll(sRsType);
        sRsN = 0;
        for (size_t i = 0; i < Len(all) && sRsN < 4; i++) {
            void *m = Elem(all, i);
            if (Alive(m)) sRsMgr[sRsN++].set(m);
        }
    }
    for (int i = 0; i < sRsN; i++) {
        void *m = sRsMgr[i].get();
        if (m && BPReplaySoundBack(sLoc, At<bool>(m, sRsOffPlayed), At<bool>(m, sRsOffSound))) {
            At<bool>(m, sRsOffSound) = true;
            sRsBack++;
        }
    }
}

static void Bp181Tick() {                          // after Bp179Tick
    TIMED(ShotKeepTick());
    TIMED(ReplaySoundTick());
}

// Copy debug info's 1.8.1 lines (the game's thread).
void BFShotKeepText(char *out, size_t n) {
    void *rpt = sRPT.get();
    void *c1 = rpt && sSkOffCam >= 0 ? At<void *>(rpt, sSkOffCam) : nullptr;
    void *c2 = rpt && sSkOffPCam >= 0 ? At<void *>(rpt, sSkOffPCam) : nullptr;
    auto on = [](void *c) { return !Alive(c) ? -1 : N.Beh_enabled ? (int)InvokeBool(N.Beh_enabled, c, nullptr, true) : 2; };
    snprintf(out, n, "1.8.1 keep board: on=%d (practice %d) | %s | loc %d | throws %d, put back %d (set fails %d, camera re-centred %d), "
             "moved by you %d, lane changes %d, read fails %d | ball %d (spots for %d balls), shoes showing %d | spot %s "
             "x=%.3f y=%.3f, now %s | last put back: %s | the game's own spot set to yours %d times (last %.3f -> %.3f) | "
             "your spot into the game's save %d times (fails %d%s), last ball id %d (%.3f, %.3f, %.3f), it had (%.3f, %.3f, %.3f)\n"
             "1.8.1 camera stays put: on=%d | throws let go %d, frozen %d (gates now %d), taps to skip %d, trips back held "
             "%d frames, snapped %d of %d | moveCamera1 on=%d yStart %.2f, practiceCamera on=%d dontMove %.2f | camera moved "
             "%.2f m while frozen (last throw), %.2f now, ended %.2f m from where it froze\n"
             "1.8.1 replay sound: %s, replays seen %d, sound back on %d times\n"
             "1.8.1 skip the pinsetter: on=%d (tutorial %d), skipped %d | shoes or ball missing at the start %d times",
             gBF.keepBoard, BpPractice(), sSkWhy, sLoc, sSk.starts, sSk.sets, sSkSetFails, sSkCenters, sSk.userMoves, sSk.drops,
             sSkPosFails, sSkBall, sSk.nSpots, sSkShown, sSk.haveSpot ? "kept" : "none", sSk.spotX, sSk.spotY,
             sSk.stay == BP_SHOT_WAIT ? "waiting to put you back" : sSk.stay == BP_SHOT_WATCH ? "watching" : "yours", sSkLast,
             sSkStartSaves, sSkStartGame, sSkStartOurs,
             sSkGameSaves, sSkGameSaveFails, !sSkAddSaved ? ", no AddSavedPosition" : !sSkBallIdF ? ", no _currentBallId" :
             !sSkCurBall ? ", no get_CurrentBall" : "", sSkGameSaveId, sSkGameSaved.x, sSkGameSaved.y, sSkGameSaved.z,
             sSkGameHad.x, sSkGameHad.y, sSkGameHad.z,
             gBF.camStill, sSk.releases, sSkFreezes, sSkNGates, sSkSkips, sSkHolds, sSkSnapsDone, sSk.snaps, on(c1),
             Alive(c1) && sSkOffYStart >= 0 ? At<float>(c1, sSkOffYStart) : -1.0f, on(c2),
             Alive(c2) && sSkOffDontMove >= 0 ? At<float>(c2, sSkOffDontMove) : -1.0f, sSkCamMovedLast,
             sSkCamKnown ? sSkCamMoved : -1.0f, sSkEndDist,
             !sRsLooked ? "not in the replayer yet" : sRsType && sRsOffPlayed >= 0 && sRsOffSound >= 0 ? "ok" : "missing ReplayManager fields",
             sRsN, sRsBack, gBF.autoAdvance, sInTutorial, sSk.autoSkips, sSkHiddenSeen);
    size_t len = strlen(out);                               // the recent events, oldest first
    if (len + 30 < n) len += snprintf(out + len, n - len, "\n1.8.1 recent:");
    int k = sSkEvCount < 12 ? sSkEvCount : 12;
    for (int i = 0; i < k && len + 4 < n; i++) {
        int j = (sSkEvHead - k + i + 12) % 12;
        len += snprintf(out + len, n - len, "%s %s", i ? " |" : "", sSkEv[j]);
    }
}
