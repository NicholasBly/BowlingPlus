// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Pins keep their turn (Practice): the rack and re-rack keep each pin turned as it stood.
// ---- pins keep their turn (Practice) ----
// What the game does (read from its code, 1.907, the same on iOS and Android):
//  - The pins on the lane are InventaryData.kegels (UsePinHolder is off; PinHolder's pins never move).
//  - RunPsycsTest.UpdatePinPositions racks them. It first copies _kegsUp into the static
//    mdl_ShootCurrentData.CurrentData.Before, then for each kegel i, in order: moves it to its spot (or 200 m
//    under the floor when _kegsUp[i] is false), sets transform.rotation = Euler(0, 0, Random.Range(0, 16) x 22.5)
//    (a random turn about the vertical axis, world Z), resets and sleeps its Rigidbody, and puts its visible
//    model on the spot.
//  - It runs on every rack: after each throw (Reset, from endThrought) and on every ball pickup or switch
//    (ChangeBall -> RecalculatePinsUpState -> UpdatePinPositions), with the same pins up. So each pickup gave
//    every pin a new random turn.
// The fix (1.6.6): Random.Range(int, int) doesn't call the engine directly. It loads the engine's function from a
// pointer IL2CPP fills on first use (in the game's writable data), puts the caller's return address back and
// jumps to it. BowlingPlus points that pointer at its own function (BFRandomRangeInt), which always draws the
// game's own random number and, only for the call from UpdatePinPositions' Random.Range(0, 16), may hand back the
// pin's kept turn instead. That happens inside the rack, before the game sets the rotation, so a kept turn is
// never drawn any other way, not even for one frame. (1.6.2-1.6.5 put turns back after the game had already
// turned the pins, so the new turn could always show for at least the frame it was racked in.) No game code is
// changed: it's a data pointer, which is all a non-jailbroken iPhone allows.
// The rule: a pin keeps its turn while it stands. It gets a new random turn when it comes back after being down:
// knocked over (its body leans more than 15 degrees when the game counts the throw: TurnCountTick) or off the
// lane at the last rack. That new turn is decided in advance (sTurnPend, BowlingPlus's own random draw; the game's
// draw still happens and is discarded), so the pinsetter can already carry the pin with it (see the pinsetter part
// below). Outside Practice the game's own turn is used (and remembered, so nothing jumps when you come back).
static double PinNow() { return BFNow(); }   // seconds, monotonic

struct Quat { float x, y, z, w; };
static Ref sInvData;                       // InventaryData (also used by the pin image code and Copy debug info)

typedef int32_t (*BFRandIntFn)(int32_t, int32_t);
static BFRandIntFn *sRandSlot = nullptr;   // the game's pointer to the engine's Random.RandomRangeInt
static BFRandIntFn sRandEngine = nullptr;  // the engine function it pointed to
static uintptr_t sTurnSite[4];             // where UpdatePinPositions' Random.Range(0, 16) returns to
static int sTurnSites = 0;
static int sTurnHook = 0;                  // 0 not tried yet, 1 in place, -1 not possible (sTurnWhy)
static const char *sTurnWhy = "not tried yet";
static const int kTurnMax = 32;
static int32_t sTurnValue[kTurnMax];       // each kegel's turn, in 22.5 degree steps (the game's own draw)
static bool sTurnHave[kTurnMax], sTurnWasUp[kTurnMax], sTurnUpKnown[kTurnMax];
static int32_t sTurnPend[kTurnMax];        // the turn kegel i gets the next time it comes back up (decided in advance)
static bool sTurnPendHave[kTurnMax];
static uint32_t sTurnRng = 0;
static int sTurnNext = 0;                  // the kegel the next call is for (they come in order, one per kegel)
static int sTurnCount = 10;                // kegels per rack (InventaryData.kegels length)
static double sTurnLast = -1;
static bool sTurnKeep = false;             // Practice: keep turns
static FieldInfo *sShotData = nullptr;     // mdl_ShootCurrentData.CurrentData (looked up on first use, see TurnPinUp)
static int sShotBefore = -2;               // mdl_ShootData.Before (bool[]): the pins up for this rack
static int sKegelsOff = -2;                // InventaryData.kegels (GameObject[])
// Copy debug info
static int sTurnRacks = 0, sTurnKept = 0, sTurnNew = 0, sTurnKnocked = 0, sTurnOffLane = 0, sTurnOther = 0;
static int sTurnUpUnknown = 0, sTurnTiltFails = 0;
static float sTurnMaxStandTilt = 0;        // the most a kept (standing) pin leaned when racked

// The kegels array (and its length) from the static InventaryData._instance: no object pointer kept around.
static Il2CppArray *TurnKegels() {
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (!inv) return nullptr;
    if (sKegelsOff == -2) {
        char tn[64];
        sKegelsOff = (FieldTypeName(N.InventaryData, "kegels", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject[]")) ? FieldOffset(N.InventaryData, "kegels") : -1;
    }
    return sKegelsOff >= 0x10 ? At<Il2CppArray *>(inv, sKegelsOff) : nullptr;
}

// Is kegel i up for this rack? 1 up, 0 down, -1 unknown. Read from the copy UpdatePinPositions has just made
// (so the game has run that class's start-up code by now: looking it up here has no side effects).
static int TurnPinUp(int i) {
    if (sShotBefore == -2) {
        sShotBefore = -1;
        Il2CppClass *cur = FindClass("", "mdl_ShootCurrentData");
        Il2CppClass *data = FindClass("", "mdl_ShootData");
        char tn[64];
        if (cur && data && FieldTypeName(data, "Before", tn, sizeof(tn)) && !strcmp(tn, "System.Boolean[]")) {
            sShotData = StaticField(cur, "CurrentData");
            if (sShotData) sShotBefore = FieldOffset(data, "Before");
        }
    }
    if (!sShotData || sShotBefore < 0x10) return -1;
    void *shot = nullptr;
    StaticRead(sShotData, &shot);
    Il2CppArray *a = shot ? At<Il2CppArray *>(shot, sShotBefore) : nullptr;
    if (!a || (size_t)i >= Len(a)) return -1;
    return ((bool *)Data(a))[i] ? 1 : 0;
}

// How far kegel i leans right now, in degrees (-1 if it can't be read). Standing, its axis (local Z) is world up: cos(lean) = 1 - 2(x^2 + y^2).
static float TurnPinLean(int i) {
    Il2CppArray *k = TurnKegels();
    void *go = (k && (size_t)i < Len(k)) ? Elem(k, i) : nullptr;
    if (!go || !N.GO_getTransform || !N.Tr_getRot) return -1;
    bool ok = false;
    void *tr = Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return -1;
    Il2CppObject *b = Invoke(N.Tr_getRot, tr, nullptr, &ok);
    if (!ok || !b) return -1;
    Quat q = *(Quat *)Unbox(b);
    float c = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
    return acosf(fmaxf(-1.0f, fminf(1.0f, c))) * 57.29578f;
}

// How each pin was left when the game counted the throw. That has to be read then and not at the next rack: about 5 s after
// the count the sweeper knocks every real pin off the deck, the standing ones too (you see the pinsetter's copies of those
// held up: the emulator trial's pin trace, 2.0.4). Until 2.0.3 the lean was read at the rack, so with the pinsetter running
// (not Skip the pinsetter) the pins left for your second ball all got a new turn, and a first ball counted as a strike.
static bool sTurnCounted = false;
static float sTurnCountLean[kTurnMax];
static int sTurnLoc = -1;

// Every frame: the moment the game goes from the throw to the pin deck is right after it counted (endThrought).
static void TurnCountTick() {
    bool counted = sLoc == LOC_ON_PINDECK && sTurnLoc == LOC_THROWING;
    sTurnLoc = sLoc;
    if (sLoc == LOC_THROWING) sTurnCounted = false;
    if (!counted) return;
    for (int i = 0; i < sTurnCount && i < kTurnMax; i++) sTurnCountLean[i] = TurnPinLean(i);
    sTurnCounted = true;
}

// How far kegel i leaned when the game counted, or leans now if there was no count since the last rack (a ball picked up,
// or Skip the pinsetter racked them in the same frame: no sweep then).
static float TurnLeftLean(int i) { return sTurnCounted ? sTurnCountLean[i] : TurnPinLean(i); }

static int32_t TurnRandom16() {                    // xorshift32, seeded from the clock
    if (!sTurnRng) sTurnRng = (uint32_t)fmod(PinNow() * 1000.0, 4294967291.0) | 1u;
    sTurnRng ^= sTurnRng << 13;
    sTurnRng ^= sTurnRng >> 17;
    sTurnRng ^= sTurnRng << 5;
    return (int32_t)(sTurnRng % 16u);
}

static int32_t TurnPending(int i) {
    if (!sTurnPendHave[i]) { sTurnPend[i] = TurnRandom16(); sTurnPendHave[i] = true; }
    return sTurnPend[i];
}

// The turn kegel i will get at the next rack if it's up then: the same rule as TurnPick, decided now.
static int32_t TurnPredict(int i) {
    if (sTurnHave[i] && (sTurnWasUp[i] || !sTurnUpKnown[i]) && TurnLeftLean(i) <= 15.0f) return sTurnValue[i];
    return TurnPending(i);
}

// For the pin physics counts (PinPhysRack, further down): what this rack says about the throw before it.
static int sRackKnocked = 0;
static bool sRackFull = true;
static unsigned sRackLeave = 0;
static unsigned sRackWas = 0, sRackUp = 0;    // the pins up at the last rack, and at this one
static bool sRackKnown = true;                 // ...and the game said so for every pin
static bool sRackSecond = false;               // some pins that were up aren't any more: the rack for your second ball
static int sTurnFellLate = 0;                  // pins the game counted as standing that lay down by how they leaned
static void PinPhysRack(int knocked, bool fullRack, unsigned leave);

// A rack for your second ball (some pins that were up aren't any more) IS the game's count of the first: the pins it left
// up are the ones still standing, however they lie by now. knocked / leave come in as worked out from how the pins leaned
// (all a full rack can say: the pins are new). Returns how many pins it counted as standing that leaned as if they lay.
static int RackCount(unsigned was, unsigned up, int *knocked, unsigned *leave) {
    if (!(was & ~up)) return 0;                        // every pin up again: a new frame (or nothing fell)
    int late = 0, down = 0;
    for (int i = 0; i < 10; i++) {
        if (!(was >> i & 1)) continue;
        if (!(up >> i & 1)) down++;
        else if (!(*leave >> i & 1)) late++;
    }
    *knocked = down;
    *leave = was & up;
    return late;
}

// Kegel i's turn for this rack. r is the game's own random draw.
static int32_t TurnPick(int32_t r) {
    double now = PinNow();
    if (now - sTurnLast > 0.25 || now < sTurnLast) {   // a new rack (the 10 calls come within a millisecond)
        sTurnNext = 0;
        Il2CppArray *k = sTurnKeep ? TurnKegels() : nullptr;
        if (k && Len(k) >= 1 && Len(k) <= (size_t)kTurnMax) sTurnCount = (int)Len(k);
    }
    sTurnLast = now;
    int i = sTurnNext % sTurnCount;                    // (two racks in a row wrap around)
    sTurnNext = i + 1;
    if (i == 0) { sTurnRacks++; sRackKnocked = 0; sRackFull = true; sRackLeave = 0; sRackWas = sRackUp = 0; sRackKnown = true; }
    if (i == 0) {                                      // (Before holds the whole rack already: is it a second ball's?)
        bool known = true, gone = false;
        for (int k = 0; k < sTurnCount; k++) {
            int u = TurnPinUp(k);
            if (u < 0) known = false;
            if (u == 0 && sTurnHave[k] && sTurnWasUp[k]) gone = true;
        }
        sRackSecond = known && gone;
    }
    int up = TurnPinUp(i);
    if (up < 0) sTurnUpUnknown++;
    bool keep = false, wasUp = sTurnHave[i] && sTurnWasUp[i];
    if (!wasUp) sRackFull = false;
    if (wasUp) sRackWas |= 1u << i;
    if (up == 1) sRackUp |= 1u << i;
    if (up < 0) sRackKnown = false;
    if (sTurnKeep && sTurnHave[i]) {
        if (up == 0) {                                 // off the lane: its turn doesn't show, keep it as it is
            keep = true;
            sTurnOffLane++;
            if (wasUp) sRackKnocked++;                 // (the game put it down: it fell in the last throw)
        } else if (sTurnWasUp[i] || up < 0) {         // standing at the last rack: kept unless it was knocked over
            float lean = TurnLeftLean(i);
            if (lean < 0) sTurnTiltFails++;
            if (lean > 15.0f && sRackSecond && up == 1) keep = true;                 // the game says it stands (RackCount counts it)
            else if (lean > 15.0f) { sTurnKnocked++; if (wasUp) sRackKnocked++; }
            else {
                keep = true;
                sTurnKept++;
                if (lean > sTurnMaxStandTilt) sTurnMaxStandTilt = lean;
                if (wasUp) sRackLeave |= 1u << i;
            }
        }
    }
    if (keep) r = sTurnValue[i];
    else {
        if (sTurnKeep) {                               // the turn decided in advance, then the next one
            r = TurnPending(i);
            sTurnPend[i] = TurnRandom16();
            sTurnNew++;
        }
        sTurnValue[i] = r;
        sTurnHave[i] = true;
    }
    if (up >= 0) sTurnWasUp[i] = up == 1;
    sTurnUpKnown[i] = up >= 0;
    if (i == sTurnCount - 1 && sTurnKeep) {
        if (sRackKnown) sTurnFellLate += RackCount(sRackWas, sRackUp, &sRackKnocked, &sRackLeave);
        PinPhysRack(sRackKnocked, sRackFull, sRackLeave);
    }
    if (i == sTurnCount - 1) sTurnCounted = false;     // (the next rack without a throw: how they stand then)
    return r;
}

// ---- the pinsetter's pins show the same turns (Practice) ----
// What the game does (1.907, read from its code and scene): when the pinsetter lifts the standing pins for your
// second ball, PinSetterManager.Update hides the real pins' visible models (kegels_renderers) and shows its own
// pin models instead, InventaryData.pinseterKegelRenderer[pin number - 1], which hang from the animated pinsetter
// joints with one fixed orientation; when it sets a new rack it shows them on the way down, and the real pins are
// racked (UpdatePinPositions) when it's done. Every frame it also copies their world position and rotation onto
// pindeckKegelRenderer. PinSetterManager.mirrorOnPinsetter[i] are their reflections, under a second, upside-down
// copy of the machine. So every lifted or lowered pin showed the same face, whatever its turn.
// The fix: each model's root (static local rotation; only the joints are animated) gets an extra twist about its
// own long axis (root local Z) so it shows the turn its pin has, or will get at the next rack (TurnPredict). From
// the clips, at the pick-up and the placing pose every model root stands upright turned -3.544 degrees, so the
// twist is turn + 3.544; the upside-down reflections need 3.544 - turn. A model is only changed while it's hidden.
static const float kSetterTwist = 3.544f;
static Ref sSetterMgr;
static int sSetterPinsOff = -2, sSetterMirrorOff = -2;
static void *sSetterGo[kTurnMax], *sMirrorGo[kTurnMax];     // identity only (to notice a new scene), never read
static Quat sSetterBase[kTurnMax], sMirrorBase[kTurnMax];    // each model root's own local rotation
static int sSetterShown[kTurnMax], sMirrorShown[kTurnMax];   // the turn it shows (-1: the game's own, -2: not set yet)
static int sSetterSets = 0, sSetterFails = 0, sSetterBusy = 0;
static double sSetterLast = -1;

static Quat QMul(Quat a, Quat b) {
    Quat r;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return r;
}

static Quat QTurnZ(float deg) {
    float h = deg * 0.008726646f;                      // half the angle, in radians
    Quat q = { 0.0f, 0.0f, sinf(h), cosf(h) };
    return q;
}

// Sets one model root to its own rotation turned `deg` about its long axis (or back to its own rotation).
// Returns 1 done, 0 skipped (shown right now), -1 failed.
static int SetterTwist(void *go, void **seen, Quat *base, float deg, bool restore) {
    if (!go) return -1;
    if (N.GO_activeH && InvokeBool(N.GO_activeH, go, nullptr, false)) return 0;
    bool ok = false;
    void *tr = Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return -1;
    if (*seen != go) {                                 // first time (or a new scene): remember its own rotation
        Il2CppObject *b = Invoke(N.Tr_getLocalRot, tr, nullptr, &ok);
        if (!ok || !b) return -1;
        *base = *(Quat *)Unbox(b);
        *seen = go;
    }
    Quat q = restore ? *base : QMul(*base, QTurnZ(deg));
    void *a[] = { &q };
    Invoke(N.Tr_setLocalRot, tr, a, &ok);
    return ok ? 1 : -1;
}

static void PinsetterTurnTick() {
    if (!N.GO_getTransform || !N.Tr_getLocalRot || !N.Tr_setLocalRot || sTurnHook != 1) return;
    double now = PinNow();
    if (now - sSetterLast < 0.1 && now >= sSetterLast) return;   // 10 times a second is plenty: it shows them seconds later
    sSetterLast = now;
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (!inv) return;
    if (sSetterPinsOff == -2) {
        char tn[64];
        sSetterPinsOff = (FieldTypeName(N.InventaryData, "pinseterKegelRenderer", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject[]")) ? FieldOffset(N.InventaryData, "pinseterKegelRenderer") : -1;
        for (int i = 0; i < kTurnMax; i++) sSetterShown[i] = sMirrorShown[i] = -2;
    }
    Il2CppArray *pins = sSetterPinsOff >= 0x10 ? At<Il2CppArray *>(inv, sSetterPinsOff) : nullptr;
    if (!pins) return;
    void *mgr = sSetterMgr.get();
    if (!mgr && sFrame % 120 == 0) {
        Il2CppClass *k = FindClass("", "PinSetterManager");
        if (k && sSetterMirrorOff == -2) {
            char tn[64];
            sSetterMirrorOff = (FieldTypeName(k, "mirrorOnPinsetter", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject[]")) ? FieldOffset(k, "mirrorOnPinsetter") : -1;
        }
        if (k) { mgr = FirstAlive(FindAll(TypeOf(k))); sSetterMgr.set(mgr); }
    }
    Il2CppArray *mir = (mgr && sSetterMirrorOff >= 0x10) ? At<Il2CppArray *>(mgr, sSetterMirrorOff) : nullptr;
    int n = (int)Len(pins);
    if (n > kTurnMax) n = kTurnMax;
    for (int i = 0; i < n; i++) {
        int want = sTurnKeep ? TurnPredict(i) : -1;    // -1: the game's own model, untouched
        void *go = Elem(pins, i);
        if (want != sSetterShown[i] || go != sSetterGo[i]) {
            if (want < 0 && sSetterShown[i] == -2) sSetterShown[i] = -1;   // never touched: nothing to put back
            else {
                int r = SetterTwist(go, &sSetterGo[i], &sSetterBase[i], want * 22.5f + kSetterTwist, want < 0);
                if (r > 0) { sSetterShown[i] = want; sSetterSets++; }
                else if (r == 0) sSetterBusy++;
                else sSetterFails++;
            }
        }
        void *mgo = (mir && (size_t)i < Len(mir)) ? Elem(mir, i) : nullptr;
        if (mgo && (want != sMirrorShown[i] || mgo != sMirrorGo[i])) {
            if (want < 0 && sMirrorShown[i] == -2) sMirrorShown[i] = -1;
            else if (SetterTwist(mgo, &sMirrorGo[i], &sMirrorBase[i], kSetterTwist - want * 22.5f, want < 0) > 0) sMirrorShown[i] = want;
        }
    }
}

// ---- the sweeper's banner (everywhere, looks only) ----
// What the game has (1.907, scene level1, read from the files): the blue "BELMO" banner on the pin sweeper is a
// world-space Canvas, PinSpotter/animation_mashina/.../pinspotter_1:joint42/joint1/GrabliCaption/Canvas (about
// 198 canvas units per metre). Its layers sit at different depths (canvas z): Image (a dark plate) +7.3, Bar (the
// head-to-head timer) 0, and Logo 0 with Fan (the blue stars) 0, H2H (grey, head-to-head) -1 and Text (the
// letters) -3 under it (Logo is scaled 0.962). The sweeper bar around it (mesh polySurface2130, skinned to joint42
// and joint1) is a frame: front face at -4.95 around a window about x -122..122, y -10..11, a dark back panel at
// +4.45, end blocks reaching -7.3, and it bends during the sweep (joint1 turns up to about 12 degrees against
// joint42). So the banner sat recessed in the bar: on a device the bar covered both of its ends (B and O cut by
// straight lines, both layers), and at the back of the lane the back panel covered the whole blue layer while the
// letters, a little further forward, stayed. PinSpotterInfoPannel (jasonLogo = Logo, bar = Bar's Image) only
// switches the two on and off, so a position set on them stays.
// The fix: Logo and Bar are moved to z = -12, in front of every part of the bar (its most forward part, the end
// blocks, is at -7.3), and sized to the bar's window: x -122.2..122.2, y -10.0..11.3 (measured from the mesh).
static const float kBannerZ = -12.0f;
static Ref sBannerPanel;
static int sBannerLogoOff = -2, sBannerBarOff = -2;
static int sBannerSets = 0, sBannerFails = 0;

struct BFVec3 { float x, y, z; };

// Moves one banner layer unless it's already there. Returns 1 moved, 0 already there, -1 failed.
static int BannerPlace(void *tr, float h) {          // h: the layer's own rect height (canvas units)
    bool ok = false;
    Il2CppObject *b = Invoke(N.Tr_getLocalPos, tr, nullptr, &ok);
    if (!ok || !b) return -1;
    BFVec3 cur = *(BFVec3 *)Unbox(b);
    if (fabsf(cur.z - kBannerZ) < 0.01f) return 0;
    BFVec3 pos = { 0.0f, 0.65f, kBannerZ };
    BFVec3 scale = { 244.4f / 256.0f, 21.3f / h, 0.962f };    // (z scale kept: the Logo's layers keep their order)
    void *a[] = { &pos };
    Invoke(N.Tr_setLocalPos, tr, a, &ok);
    if (!ok) return -1;
    void *c[] = { &scale };
    Invoke(N.Tr_setLocalScale, tr, c, &ok);
    return ok ? 1 : -1;
}

static void SweeperBannerTick() {
    if (!N.Tr_getLocalPos || !N.Tr_setLocalPos || !N.Tr_setLocalScale || !N.GO_getTransform || !N.Comp_getTransform) return;
    if (sFrame % 60 != 0) return;
    void *panel = sBannerPanel.get();
    if (!panel) {
        Il2CppClass *k = FindClass("", "PinSpotterInfoPannel");
        if (!k) return;
        if (sBannerLogoOff == -2) {
            char tn[64];
            sBannerLogoOff = (FieldTypeName(k, "jasonLogo", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject")) ? FieldOffset(k, "jasonLogo") : -1;
            sBannerBarOff = (FieldTypeName(k, "bar", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.UI.Image")) ? FieldOffset(k, "bar") : -1;
        }
        panel = FirstAlive(FindAll(TypeOf(k)));
        if (!panel) return;
        sBannerPanel.set(panel);
    }
    void *logo = sBannerLogoOff >= 0x10 ? At<void *>(panel, sBannerLogoOff) : nullptr;
    void *bar = sBannerBarOff >= 0x10 ? At<void *>(panel, sBannerBarOff) : nullptr;
    bool ok = false;
    void *tr = Alive(logo) ? Invoke(N.GO_getTransform, logo, nullptr, &ok) : nullptr;
    int r = (ok && tr) ? BannerPlace(tr, 22.0f) : -1;
    if (r > 0) sBannerSets++; else if (r < 0 && logo) sBannerFails++;
    ok = false;
    tr = Alive(bar) ? Invoke(N.Comp_getTransform, bar, nullptr, &ok) : nullptr;
    r = (ok && tr) ? BannerPlace(tr, 23.0f) : -1;
    if (r > 0) sBannerSets++; else if (r < 0 && bar) sBannerFails++;
}

// Stands in for the engine's Random.RandomRangeInt. The game's Random.Range(int, int) jumps here with its
// caller's return address intact, so __builtin_return_address(0) is the call site in the game's code.
__attribute__((noinline)) static int32_t BFRandomRangeInt(int32_t lo, int32_t hi) {
    uintptr_t ra = (uintptr_t)__builtin_return_address(0);
    int32_t r = sRandEngine(lo, hi);                   // always the game's own draw, so its random sequence is unchanged
    if (lo == 0 && hi == 16) {
        for (int s = 0; s < sTurnSites; s++)
            if (ra == sTurnSite[s]) return TurnPick(r);
        sTurnOther++;
    }
    return r;
}

// The data pointer a Random.Range(int, int) / RandomRangeInt body loads the engine's function from:
//   adrp xN, page ... ldr x2, [xN, #off] ... br x2   (a tail call: the caller's return address is kept)
// Returns nullptr for anything else, including a body that returns instead of jumping.
static void *RandSlotIn(const uint32_t *code) {
    uintptr_t page[32];
    bool have[32];
    memset(have, 0, sizeof(have));
    void *slot = nullptr;
    for (int k = 0; k < 24; k++) {
        uint32_t w = code[k];
        uintptr_t pc = (uintptr_t)(code + k);
        if ((w & 0x9F000000u) == 0x90000000u) {                    // ADRP
            int64_t imm = (int64_t)((((w >> 5) & 0x7FFFFu) << 2) | ((w >> 29) & 3u));
            if (imm & (1 << 20)) imm -= (1 << 21);
            page[w & 31] = (uintptr_t)((int64_t)(pc & ~(uintptr_t)0xFFF) + imm * 4096);
            have[w & 31] = true;
        } else if ((w & 0xFFC0001Fu) == 0xF9400002u) {             // LDR X2, [Xn, #imm]
            int rn = (int)((w >> 5) & 31);
            slot = have[rn] ? (void *)(page[rn] + ((w >> 10) & 0xFFFu) * 8) : nullptr;
        } else if (w == 0xD61F0040u) {                             // BR X2
            return slot;
        } else if (w == 0xD65F03C0u) {                             // RET
            return nullptr;
        }
    }
    return nullptr;
}

// Return addresses of the Random.Range(0, 16) calls in UpdatePinPositions (the first 4 KB of it): a BL whose
// target loads the engine function from `slot`, with MOV W1, #16 among the 4 instructions before it.
static int FindTurnSites(const uint32_t *code, void *slot, uintptr_t *out, int max) {
    int n = 0;
    for (int k = 4; k < 1024 && n < max; k++) {
        uint32_t w = code[k];
        if ((w & 0xFC000000u) != 0x94000000u) continue;            // BL
        bool sixteen = false;
        for (int j = 1; j <= 4; j++) if (code[k - j] == 0x52800201u) sixteen = true;   // MOV W1, #16
        if (!sixteen) continue;
        int64_t imm = (int64_t)(w & 0x3FFFFFFu);
        if (imm & (1 << 25)) imm -= (1 << 26);
        const uint32_t *target = (const uint32_t *)((int64_t)(uintptr_t)(code + k) + imm * 4);
        if (RandSlotIn(target) == slot) out[n++] = (uintptr_t)(code + k + 1);
    }
    return n;
}

static void TurnHookInstall() {
    sTurnHook = -1;
    Il2CppClass *rnd = FindClass("UnityEngine", "Random");
    const MethodInfo *m = rnd ? FindMethod(rnd, "RandomRangeInt", 2) : nullptr;
    if (!m && rnd) m = FindMethod(rnd, "Range", 2, "System.Int32", "System.Int32");
    // MethodInfo starts with its code pointer (methodPointer)
    const uint32_t *rcode = m ? *(const uint32_t *const *)m : nullptr;
    const uint32_t *ucode = N.RPT_UpdatePinPositions ? *(const uint32_t *const *)N.RPT_UpdatePinPositions : nullptr;
    if (!rcode || !ucode) { sTurnWhy = "Random.Range or UpdatePinPositions not found"; return; }
    BFRandIntFn *slot = (BFRandIntFn *)RandSlotIn(rcode);
    if (!slot) { sTurnWhy = "Random.Range has an unexpected shape"; return; }
    sTurnSites = FindTurnSites(ucode, (void *)slot, sTurnSite, 4);
    if (!sTurnSites) { sTurnWhy = "no Random.Range(0, 16) in UpdatePinPositions"; return; }
    BFRandIntFn engine = *slot;                        // filled the first time the game drew a random number
    if (!engine) {
        typedef void *(*ResolveFn)(const char *);
        ResolveFn resolve = (ResolveFn)Api("il2cpp_resolve_icall");
        if (resolve) engine = (BFRandIntFn)resolve("UnityEngine.Random::RandomRangeInt(System.Int32,System.Int32)");
    }
    if (!engine || engine == BFRandomRangeInt) { sTurnWhy = "the engine's random function wasn't found"; return; }
    sRandEngine = engine;
    sRandSlot = slot;
    __atomic_store_n(slot, (BFRandIntFn)BFRandomRangeInt, __ATOMIC_RELEASE);
    sTurnHook = 1;
    sTurnWhy = "in place";
}

static void PinTurnTick() {
    TurnCountTick();
    if (!sTurnHook && sSettled && N.RPT_UpdatePinPositions) {
        TurnHookInstall();
        char msg[160];
        snprintf(msg, sizeof(msg), "%s (%d call site%s)", sTurnWhy, sTurnSites, sTurnSites == 1 ? "" : "s");
        BFLog("pin turns: %s", (const char *)msg);
    }
    sTurnKeep = sTurnHook == 1 && sSettled && sMode == MODE_FUN;   // Practice, its replays included
    if (sSettled) { PinsetterTurnTick(); SweeperBannerTick(); }
}

static void TurnDebug(char *buf, size_t size) {
    snprintf(buf, size, "pin turns: hook=%s sites=%d keep=%d kegels=%d | racks=%d kept=%d new=%d knocked=%d offLane=%d | other=%d upUnknown=%d leanFails=%d maxStandLean=%.1f not as the game counted=%d | pinsetter: found=%d mirrors=%d sets=%d busy=%d fails=%d | sweeper banner: found=%d moved=%d fails=%d",
             sTurnWhy, sTurnSites, sTurnKeep ? 1 : 0, sTurnCount, sTurnRacks, sTurnKept, sTurnNew, sTurnKnocked, sTurnOffLane,
             sTurnOther, sTurnUpUnknown, sTurnTiltFails, sTurnMaxStandTilt, sTurnFellLate, sSetterPinsOff >= 0x10 ? 1 : 0,
             sSetterMirrorOff >= 0x10 && sSetterMgr.get() ? 1 : 0, sSetterSets, sSetterBusy, sSetterFails,
             sBannerPanel.get() ? 1 : 0, sBannerSets, sBannerFails);
}

