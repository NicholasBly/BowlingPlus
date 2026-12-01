// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Ball speed, spin (RPM) boost and spare shooting mode (Practice only), and the ball's collision mode for them.
static void BallCCDTick() {   // continuous collision for the ball, while realistic pin physics or a speed boost is on
    if (sFrame % 15 != 0) return;
    bool want = gBFStatus.offline && (gBF.pinPhys || gBF.speedMult > 1.5f);
    if (!want && !sBallCCDOn) return;
    void *rb = BallBody();
    if (!rb) return;
    SetCDM(rb, want ? BallCDM() : CDM_DISCRETE);
    sBallCCDOn = want;
}

// ---------------------------------------------------------------------------
// Ball speed (Practice only)
// The game launches the ball with one push, then the hook comes from friction with
// the oil. So we wait for the launch and multiply the ball's speed once.
// ---------------------------------------------------------------------------
static bool sBoosted = false;

static void SpeedTick() {
    float mult = fminf(gBF.speedMult, BF_MAX_SPEED);
    if (!gBFStatus.offline || mult < 1.01f || sLoc != LOC_THROWING) { sBoosted = false; return; }
    if (sBoosted || !N.RB_getVel || !N.RB_setVel) return;
    void *rb = BallBody();
    if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    bool ok = false;
    Il2CppObject *boxed = Invoke(N.RB_getVel, rb, nullptr, &ok);
    if (!ok || !boxed) return;
    Vec3 v = *(Vec3 *)Unbox(boxed);
    float speed = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (speed < 1.0f) return;   // not launched yet
    if (mult > 1.5f) SetCDM(rb, BallCDM());   // a very fast ball must not skip through the pins
    Vec3 nv = { v.x * mult, v.y * mult, v.z * mult };
    void *a[] = { &nv };
    Invoke(N.RB_setVel, rb, a);
    sBoosted = true;
    BFLog("ball speed x%.1f (%.1f -> %.1f m/s)", mult, speed, speed * mult);
}

// ---------------------------------------------------------------------------
// Spin (RPM) boost (Practice only)
// At release the game turns the throw's spin (RunPsycsTest.rotation, in rpm, capped near 600 by the
// controls) into the ball's spin once: AddTorque(rotation x 2 pi / 60, VelocityChange). The hook is
// the physics engine's friction, which BallSoundManager.OnCollisionStay sets every step:
//   friction = oil x min(spin, BallMaxOmega) / BallMaxOmega x InventaryData.rpmFactor x (wear)
// so spin above BallMaxOmega adds nothing (1.4.9 spun the ball faster but didn't hook more). The boost
// multiplies the ball's spin once right after release (same axis, same hook side) and, for the spin the
// cap cuts off, raises rpmFactor by the same amount while that ball rolls (exactly the friction an
// uncapped formula would give), then puts the game's value back.
// ---------------------------------------------------------------------------
static bool sSpun = false;
static int sSpunFrom = 0, sSpunTo = 0;
static float sRpmFactorOrig = -1, sGrip = 1;
static float sSpinGripNow = 1;          // the boost's grip for the ball rolling now (1 when none); OwGripTick writes it
static Ref sSpinInv;

static void *SpinInventary() {
    void *inv = sSpinInv.get();
    if (!inv && N.tInvData) { inv = FirstAlive(FindAll(N.tInvData)); sSpinInv.set(inv); }
    return inv;
}

static void SpinGripRestore() {
    if (sRpmFactorOrig < 0) return;
    void *inv = SpinInventary();
    if (inv && N.inv_rpmFactor >= 0) At<float>(inv, N.inv_rpmFactor) = sRpmFactorOrig;
    BFLog("ball grip back to the game's (rpmFactor %.3f)", sRpmFactorOrig);
    sRpmFactorOrig = -1;
}

static void SpinTick() {
    float mult = fminf(fmaxf(gBF.spinMult, BF_MIN_SPIN), BF_MAX_SPIN);   // typed RPM can be under 1x (src/SpinInput.h)
    if (!gBFStatus.offline || fabsf(mult - 1.0f) < 0.01f || sLoc != LOC_THROWING) { sSpun = false; sSpinGripNow = 1; return; }
    if (sSpun || !N.RB_getAngVel || !N.RB_setAngVel || !N.RB_getVel) return;
    void *rb = BallBody();
    if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    bool ok = false;
    Il2CppObject *bv = Invoke(N.RB_getVel, rb, nullptr, &ok);
    if (!ok || !bv) return;
    Vec3 v = *(Vec3 *)Unbox(bv);
    if (sqrtf(v.x * v.x + v.y * v.y + v.z * v.z) < 1.0f) return;   // not released yet
    sSpun = true;
    Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
    if (!ok || !bw) return;
    Vec3 w = *(Vec3 *)Unbox(bw);
    float rad = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z);
    if (rad < 0.5f) return;                       // a no-spin throw: nothing to multiply
    if (N.RB_getMaxAng) {
        Il2CppObject *bm = Invoke(N.RB_getMaxAng, rb, nullptr, &ok);
        float maxw = (ok && bm) ? *(float *)Unbox(bm) : 0;
        if (maxw > 0 && rad * mult > maxw) mult = maxw / rad;   // never past the engine's own limit
    }
    Vec3 nw = { w.x * mult, w.y * mult, w.z * mult };
    void *a[] = { &nw };
    Invoke(N.RB_setAngVel, rb, a);
    // grip: the friction formula caps spin at BallMaxOmega; make up for what it cuts off
    void *inv = SpinInventary();
    sGrip = 1;
    if (inv && N.inv_rpmFactor >= 0 && N.inv_maxOmega >= 0) {
        float maxOmega = At<float>(inv, N.inv_maxOmega);
        if (maxOmega <= 0 && N.inv_maxRpm >= 0) maxOmega = At<float>(inv, N.inv_maxRpm) * 6.2831853f / 60.f;   // like get_BallMaxOmega
        if (maxOmega > 1) {
            sGrip = fmaxf(1.f, rad * mult / maxOmega);
            sSpinGripNow = sGrip;                 // written to rpmFactor by OwGripTick (with the oily-ball grip)
        }
    }
    sSpunFrom = (int)lroundf(rad * 60.f / 6.2831853f);
    sSpunTo = (int)lroundf(rad * mult * 60.f / 6.2831853f);
    BFLog("ball spin x%.1f (%d -> %d rpm), grip x%.2f", mult, sSpunFrom, sSpunTo, sGrip);
    // the scoreboard's "599 rpm": show the boosted number
    void *rpt = sRPT.get();
    Il2CppArray *texts = (rpt && N.rpt_rpmText >= 0) ? At<Il2CppArray *>(rpt, N.rpt_rpmText) : nullptr;
    for (size_t i = 0; i < Len(texts) && N.Txt_get && N.Txt_set; i++) {
        void *t = Elem(texts, i);
        if (!Alive(t)) continue;
        Str cur = Text((Il2CppString *)Invoke(N.Txt_get, t, nullptr));
        int shown = StrInt(cur);
        if (shown <= 0) continue;
        size_t cut = cur.find_first_not_of("0123456789");
        Str rest = cut == Str::npos ? Str() : cur.substr(cut);
        void *ta[] = { NewString(Fmt("%d%s", (int)lroundf(shown * mult), rest).c_str()) };
        Invoke(N.Txt_set, t, ta);
    }
}

// ---------------------------------------------------------------------------
// Spare shooting mode (Practice only)
// Every shot, the game builds a 10-slot "pins standing" list (RunPsycsTest._kegsUp)
// and racks it with UpdatePinPositions(). Pins set to false are dropped far below
// the lane, out of play. On a fresh rack we let you edit that list first.
// ---------------------------------------------------------------------------
static bool sSparePending = false;          // a pick was made for this frame and not thrown yet
static uint16_t sSpareMask = BF_ALL_PINS;

static bool ApplyPinMask(uint16_t mask) {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0 || !N.RPT_UpdatePinPositions) return false;
    Il2CppArray *kegs = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    size_t n = Len(kegs);
    if (!n || n > 32) return false;
    bool *k = (bool *)Data(kegs);
    for (size_t i = 0; i < n; i++) k[i] = i < 10 ? ((mask >> i) & 1) != 0 : true;   // slot i = pin i+1
    Invoke(N.RPT_UpdatePinPositions, rpt, nullptr);
    // same event the game fires after racking, so the pin display updates
    void *ev = N.rpt_kegsUpdate >= 0 ? At<void *>(rpt, N.rpt_kegsUpdate) : nullptr;
    if (ev) {
        const MethodInfo *inv = FindMethod(ClassOf(ev), "Invoke", 1);
        if (inv) { void *a[] = { kegs }; Invoke(inv, ev, a); }
    }
    BFLog("spare mode: racked pins mask 0x%03x", mask);
    return true;
}

static void SpareTick() {
    bool oneShotUp = BFMenuPickerVisible() && BFMenuPickerOneShot();
    if (oneShotUp) {                                   // opened by tapping a pin layout: stays while a shot is being set up
        bool setup = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_BOTTOM_MONITOR;
        if (!gBFStatus.offline || !setup) { BFMenuHidePinPicker(); oneShotUp = false; }
    }
    // a pick made by tapping stays in force until you throw, even with Spare shooting mode off
    bool active = gBFStatus.offline && (gBF.spareMode || sSparePending);
    if (!active) {
        if (BFMenuPickerVisible() && !oneShotUp) BFMenuHidePinPicker();
        sSparePending = false;
        return;
    }
    if (sLoc == LOC_THROWING) sSparePending = false;
    if (sLoc != LOC_START_POS) {
        if (BFMenuPickerVisible() && !oneShotUp) BFMenuHidePinPicker();
        return;
    }
    if (sPrevLoc == LOC_START_POS) return;           // act once, right when the shot gets set up
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return;
    Il2CppArray *kegs = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    size_t n = Len(kegs);
    if (!n || n > 32) return;
    bool *k = (bool *)Data(kegs);
    for (size_t i = 0; i < n; i++) if (!k[i]) return;   // not a fresh rack (2nd ball) - leave it alone
    if (sSparePending) {                               // e.g. you switched balls: keep your pick
        if (sSpareMask != BF_ALL_PINS) ApplyPinMask(sSpareMask);
        return;
    }
    if (!gBF.spareMode) return;
    if (gBF.spareAuto) {                               // auto-rack: same pins every frame, no questions
        BFApplySpareSelection(gBF.lastPinMask);
        return;
    }
    BFMenuShowPinPicker(gBF.lastPinMask);
}

void BFApplySpareSelection(uint16_t mask) {
    mask &= BF_ALL_PINS;
    if (!mask) mask = BF_ALL_PINS;
    sSpareMask = mask;
    sSparePending = true;
    if (mask != BF_ALL_PINS) {
        gBF.lastPinMask = mask;
        BFSaveConfig();
        ApplyPinMask(mask);
    }
}

// Closed the picker with the X: no changes. In Spare mode that also means "don't ask again this frame".
void BFSpareDismissed(void) {
    if (BFMenuPickerOneShot()) return;
    sSpareMask = BF_ALL_PINS;
    sSparePending = true;
}

// Tapped a pin layout: re-rack exactly these pins right now (even all ten), and keep them if the game re-racks
// before you throw (switching balls). Only for this shot: Spare shooting mode stays off.
void BFApplySpareSelectionNow(uint16_t mask) {
    mask &= BF_ALL_PINS;
    if (!mask) mask = BF_ALL_PINS;
    sSpareMask = mask;
    sSparePending = true;
    if (mask != BF_ALL_PINS) { gBF.lastPinMask = mask; BFSaveConfig(); }
    ApplyPinMask(mask);
    void *rpt = sRPT.get();                            // the little screen under the ball return shows a picture of the pins
    void *rm = (rpt && N.rpt_renderMon >= 0) ? At<void *>(rpt, N.rpt_renderMon) : nullptr;
    if (Alive(rm) && N.RTO_render) Invoke(N.RTO_render, rm, nullptr);
}
