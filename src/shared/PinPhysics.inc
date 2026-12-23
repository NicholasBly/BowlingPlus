// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Realistic pin physics (Practice): pin friction, continuous collision, the double physics rate.
// ---- realistic pin physics (Practice) ----
// What the game has (1.907, scene level1 + code; see VERIFIED_NOTES 5f and tools/dev/pinlab): the pins on the lane are
// PinsPhys/PinUnity1..10 (InventaryData.kegels), each with seven colliders (five convex hulls, two capsules) whose
// physics materials "Pin" / "PinButtom" have friction 0.5 dynamic / 0.3 static, combined by Multiply (Unity's
// PhysicsMaterialCombine 1) with whatever they touch: pin on pin 0.25, pin on deck 0.30, pin on ball 0.15.
// InventaryData.ResetRigidBody rebuilds every pin's Rigidbody at each rack (DestroyImmediate + AddComponent, then
// maxDepenetrationVelocity and maxAngularVelocity 100000); the colliders and their materials stay.
// A PhysX 4.1 model of exactly that setup (tools/dev/pinlab), run through the US Bowling Congress's Bowlscore test
// (23 offsets x 11 entry angles), strikes 50.4% (+-2.2) of the time with the pins asleep as the game racks them; real pins
// strike 41.9-44.3%. With PinWake.h (below) and the pins' material friction at 0.35 it strikes 44.2% (+-1.4), and with 0.25
// plus the double physics rate 44.8% (+-1.4). (1.7.5-2.0.3 used 0.40 at the game's rate: 44.0% then, but the model's pins
// were awake; with PinWake.h 0.40 gives 46.9%.) Entry angle makes little difference either way.
// (1.7.0-1.7.4 used 0.25 at any rate: that model combined the materials by Minimum, which was wrong, and put the game
// at 25%. Rerun with Multiply in 1.7.5; VERIFIED_NOTES 5f.)
// So, while it's on: every lane pin collider's material (Collider.material, a per-collider copy) gets the chosen
// friction (static and dynamic), and the ball uses continuous collision. Off, outside Practice or on a new scene, the
// materials get their own values back. It also counts first balls (from a full rack) with it on and off, and logs each.
static float PinFricRecommended() { return gBF.pinRate2x ? 0.25f : 0.35f; }
static const int kPPMax = 96;
static Ref sPPMat[kPPMax];                    // the pin colliders' materials (per-collider copies)
static float sPPSf0[kPPMax], sPPDf0[kPPMax];   // their own frictions
static int sPPCount = 0, sPPSets = 0, sPPFails = 0;
static bool sPPApplied = false;
static Il2CppClass *sPPMatClass = nullptr, *sPPColClass = nullptr;
static const MethodInfo *sPPGetDf = nullptr, *sPPSetDf = nullptr, *sPPGetSf = nullptr, *sPPSetSf = nullptr, *sPPColMat = nullptr;
static bool sPPTried = false, sThrowSeen = false;
static bool sRateOn = false;                   // (the double physics rate, below)
struct PPStats { int balls, strikes, pins, leaves[10]; };
static PPStats sPPStats[3];                   // [0] the game's own pins, [1] realistic, [2] realistic + double rate

static float PinFriction() { return gBF.pinFric >= 0.05f && gBF.pinFric <= 1.0f ? gBF.pinFric : PinFricRecommended(); }

static bool PPResolve() {
    if (sPPTried) return sPPSetDf && sPPSetSf && sPPColMat;
    sPPTried = true;
    ExtraResolve();
    sPPMatClass = FindClass("UnityEngine", "PhysicsMaterial");
    sPPColClass = FindClass("UnityEngine", "Collider");
    sPPGetDf = XM(sPPMatClass, "get_dynamicFriction", 0);
    sPPSetDf = XM(sPPMatClass, "set_dynamicFriction", 1, "System.Single");
    sPPGetSf = XM(sPPMatClass, "get_staticFriction", 0);
    sPPSetSf = XM(sPPMatClass, "set_staticFriction", 1, "System.Single");
    sPPColMat = XM(sPPColClass, "get_material", 0);
    return sPPSetDf && sPPSetSf && sPPColMat;
}

static float PPFloat(const MethodInfo *m, void *obj, float def) {
    bool ok = false;
    Il2CppObject *b = m ? Invoke(m, obj, nullptr, &ok) : nullptr;
    return ok && b ? *(float *)Unbox(b) : def;
}

// Every collider under the lane pins (the pin GameObject and two levels of children), and its material.
static void PPCollect(void *tr, int depth) {
    if (!tr || depth > 2 || sPPCount >= kPPMax) return;
    bool ok = false;
    void *go = (void *)Invoke(X.comp_go, tr, nullptr, &ok);
    void *ga[] = { TypeOf(sPPColClass) };
    void *col = ok && go ? (void *)Invoke(X.go_getComponent, go, ga, &ok) : nullptr;
    if (ok && Alive(col)) {
        void *mat = (void *)Invoke(sPPColMat, col, nullptr, &ok);   // (makes this collider's own copy, once)
        if (ok && Alive(mat)) {
            sPPSf0[sPPCount] = PPFloat(sPPGetSf, mat, 0.3f);
            sPPDf0[sPPCount] = PPFloat(sPPGetDf, mat, 0.5f);
            sPPMat[sPPCount++].set(mat);
        }
    }
    int n = InvokeInt(X.tr_childCount, tr, nullptr, 0);
    for (int i = 0; i < n && i < 16; i++) {
        void *ia[] = { &i };
        void *ch = (void *)Invoke(X.tr_child, tr, ia, &ok);
        if (ok && ch) PPCollect(ch, depth + 1);
    }
}

static void PPSet(int i, float sf, float df) {
    void *mat = sPPMat[i].get();
    if (!Alive(mat)) { sPPFails++; return; }
    void *a[] = { &sf }, *b[] = { &df };
    bool ok1 = false, ok2 = false;
    Invoke(sPPSetSf, mat, a, &ok1);
    Invoke(sPPSetDf, mat, b, &ok2);
    if (ok1 && ok2) sPPSets++; else sPPFails++;
}

static void PPRestore() {
    for (int i = 0; i < sPPCount; i++) PPSet(i, sPPSf0[i], sPPDf0[i]);
    sPPApplied = false;
}

static void PinPhysTick() {
    if (!sSettled) return;
    // (a shot replay is still Practice: gBFStatus.offline is false while LOC_REPLAYER is up)
    bool want = gBF.pinPhys && (gBFStatus.offline || (sMode == MODE_FUN && sLoc == LOC_REPLAYER));
    // a real throw (the ball leaves the hand faster than 1 m/s; picking a ball up passes LOC_THROWING too)
    if (sLoc == LOC_THROWING && !sThrowSeen && N.RB_getVel) {
        void *rb = BallBody();
        bool ok = false;
        Il2CppObject *bv = rb ? Invoke(N.RB_getVel, rb, nullptr, &ok) : nullptr;
        if (ok && bv) { BFVec3 v = *(BFVec3 *)Unbox(bv); if (v.x * v.x + v.y * v.y + v.z * v.z > 1.0f) sThrowSeen = true; }
    }
    if (sFrame % 30 != 0) return;
    if (!want && !sPPApplied) return;
    if (!PPResolve() || !X.tr_child || !X.go_getComponent || !X.comp_go) return;
    if (sPPCount && !Alive(sPPMat[0].get())) { sPPCount = 0; sPPApplied = false; }   // a new scene: find them again
    if (!want) { PPRestore(); BFLog("pin physics: %s", "off: the game's own pin friction is back"); return; }
    if (!sPPCount) {
        Il2CppArray *k = TurnKegels();
        for (size_t i = 0; k && i < Len(k); i++) {
            void *go = Elem(k, i);
            bool ok = false;
            void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
            if (ok && tr) PPCollect(tr, 0);
        }
        if (!sPPCount) return;
        char msg[160];
        snprintf(msg, sizeof(msg), "found %d pin colliders (their own friction %.2f static / %.2f dynamic)", sPPCount, sPPSf0[0], sPPDf0[0]);
        BFLog("pin physics: %s", (const char *)msg);
    }
    float f = PinFriction();
    for (int i = 0; i < sPPCount; i++) {                 // set, and put back if anything changed it
        void *mat = sPPMat[i].get();
        if (!Alive(mat)) continue;
        if (!sPPApplied || fabsf(PPFloat(sPPGetDf, mat, f) - f) > 0.001f || fabsf(PPFloat(sPPGetSf, mat, f) - f) > 0.001f) PPSet(i, f, f);
    }
    if (!sPPApplied) {
        char msg[96];
        snprintf(msg, sizeof(msg), "on: pin friction %.2f", f);
        BFLog("pin physics: %s", (const char *)msg);
    }
    sPPApplied = true;
}

static void PinPhysRack(int knocked, bool fullRack, unsigned leave) {
    if (!sThrowSeen) return;                            // a rack without a throw (picking up a ball, spare mode...)
    sThrowSeen = false;
    char pins[40] = "";
    for (int i = 0; i < 10; i++)
        if (leave >> i & 1) snprintf(pins + strlen(pins), sizeof(pins) - strlen(pins), "%s%d", pins[0] ? "-" : "", i + 1);
    char msg[160];
    if (!fullRack) {
        snprintf(msg, sizeof(msg), "second ball: %d down%s%s (%s)", knocked, pins[0] ? ", left " : ", all down", pins, sPPApplied ? "realistic" : "game's own");
        BFLog("pin physics: %s", (const char *)msg);
        return;
    }
    PPStats &s = sPPStats[sPPApplied ? (sRateOn ? 2 : 1) : 0];
    s.balls++;
    s.pins += knocked;
    if (knocked >= 10) s.strikes++;
    else if (knocked == 9) for (int i = 0; i < 10; i++) if (leave >> i & 1) s.leaves[i]++;
    snprintf(msg, sizeof(msg), "first ball: %s%s%s (%s, friction %.2f)", knocked >= 10 ? "strike" : "", knocked >= 10 ? "" : "left ", knocked >= 10 ? "" : pins,
             sPPApplied ? (sRateOn ? "realistic, double rate" : "realistic") : "game's own", sPPApplied ? PinFriction() : sPPCount ? sPPDf0[0] : 0.5f);
    BFLog("pin physics: %s", (const char *)msg);
}

// ---- soft hits on sleeping pins (Practice, part of Realistic pin physics; 2.0.4) ----
// The game puts every pin to sleep when it racks them, and PhysX puts a touched pin straight back to sleep (its speed
// thrown away) in any step where it moves slowly: a pin another one falls against softly hardly rocks, and stays up where
// it should go over (seen on a device: the 4 pin against the 2). src/PinWake.h has the whole story and picks the pins to
// keep awake; this reads the lane pins and the ball once the ball is near the pins, and gives the picked pins their own
// velocity back (Unity's setter passes PhysX autowake = true: libunity 0x6ad6a0, UnityFramework 0xd649ec), which changes
// nothing but the wake counter. Rigidbody.WakeUp isn't in the game any more.
#include "PinWake.h"
static Ref sPWBody[10], sPWTr[10];
static const MethodInfo *sPWIsAsleep = nullptr, *sPWSleep = nullptr;
static bool sPWTried = false, sPWOn = false;
static double sPWLast = -1;
static int sPWThrows = 0, sPWSets = 0, sPWFails = 0, sPWWoken = 0, sPWUp = 0, sPWUpAsleep = 0, sPWFrozen = 0;
static int sPTFix = -1;                        // the topple test (below) running: 0 without, 1 with this; -1 not running
static int sPinTrace = 0;                      // the pin trace (below), tests only: 0 off, 1 on, 2 on and PinWakeTick held off

// The methods this needs, looked up once. False: something's missing, so it stays off.
static bool PWResolve() {
    if (!sPWTried) {
        sPWTried = true;
        ExtraResolve();
        sPWIsAsleep = XM(N.Rigidbody, "IsSleeping", 0);
        sPWSleep = XM(N.Rigidbody, "Sleep", 0);
    }
    return sPWIsAsleep && N.RB_getVel && N.RB_setVel && N.RB_getAngVel && N.RB_isKinematic && N.Tr_getRot && X.tr_getPos;
}

// A Vector3 getter's answer.
static bool PWVec3Of(const MethodInfo *m, void *obj, PWVec &out) {
    bool ok = false;
    Il2CppObject *b = m && obj ? Invoke(m, obj, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    BFVec3 v = *(BFVec3 *)Unbox(b);
    out = { v.x, v.y, v.z };
    return true;
}

// The lane pins' bodies (the game makes new ones at every rack) and transforms. False: no pins.
static bool PWFind() {
    Il2CppArray *k = TurnKegels();
    if (!k) return false;
    for (int i = 0; i < 10; i++) {
        if (sPWBody[i].get() && sPWTr[i].get()) continue;
        void *go = (size_t)i < Len(k) ? Elem(k, i) : nullptr;
        bool ok = false;
        void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
        sPWBody[i].set(Alive(go) ? GetComp(go, N.tRigidbody) : nullptr);
        sPWTr[i].set(ok && Alive(tr) ? tr : nullptr);
    }
    return true;
}

// Pin i as PinWake.h wants it: where it is, how it leans, asleep or how it moves. ok = false when it's off the deck.
static PWPin PWRead(int i) {
    PWPin p = {};
    void *rb = sPWBody[i].get(), *tr = sPWTr[i].get();
    bool ok = false;
    if (!rb || !tr || !PWVec3Of(X.tr_getPos, tr, p.base)) return p;
    if (p.base.z < -0.05f || p.base.y > 19.3f) return p;                // down in the pit, or put away under the floor
    Il2CppObject *b = Invoke(N.Tr_getRot, tr, nullptr, &ok);
    if (!ok || !b) return p;
    Quat q = *(Quat *)Unbox(b);
    p.up = { 2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y) };   // its local Z
    p.asleep = InvokeBool(sPWIsAsleep, rb, nullptr, true);
    if (!p.asleep && (!PWVec3Of(N.RB_getVel, rb, p.vel) || !PWVec3Of(N.RB_getAngVel, rb, p.spin))) return p;
    p.ok = true;
    return p;
}

// Every frame from the ball getting near the pins until the game counts them (endThrought: LOC_ON_PINDECK; after that the
// pinsetter has them, and a pin woken then can fall over after it was counted as standing: the emulator trial, 2.0.4):
// wakes the pins about to be touched, keeps rocking ones awake.
static void PinWakeTick() {
    bool want = sSettled && gBFStatus.offline && (sPTFix >= 0 ? sPTFix == 1 : gBF.pinPhys && sThrowSeen && sLoc == LOC_THROWING && sPinTrace != 2);
    if (!want) { sPWOn = false; return; }
    if (!PWResolve()) return;
    PWBall ball = {};
    if (sPTFix < 0) {
        void *rb = BallBody();
        bool ok = false;
        void *tr = rb ? (void *)Invoke(N.Comp_getTransform, rb, nullptr, &ok) : nullptr;
        ball.ok = ok && tr && PWVec3Of(X.tr_getPos, tr, ball.pos) && PWVec3Of(N.RB_getVel, rb, ball.vel);
        if (!sPWOn && (!ball.ok || ball.pos.y + ball.vel.y * 0.3f < 17.5f)) return;   // more than 0.3 s before the pins: they sleep on
    }
    double now = PinNow();
    bool first = !sPWOn;
    if (first && !PWFind()) return;
    sPWOn = true;
    float look = PinWakeLook(first || now < sPWLast ? 0.0f : (float)(now - sPWLast));
    sPWLast = now;
    PWPin pin[10];
    for (int i = 0; i < 10; i++) pin[i] = PWRead(i);
    if (first) {
        sPWThrows++;
        for (int i = 0; i < 10; i++) if (pin[i].ok) { sPWUp++; if (pin[i].asleep) sPWUpAsleep++; }
    }
    unsigned keep = PinWakePick(pin, 10, ball, look);
    for (int i = 0; i < 10; i++) {
        if (!(keep >> i & 1)) continue;
        void *rb = sPWBody[i].get();
        if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) continue;
        if (pin[i].asleep) { sPWWoken++; if (PWLean(pin[i]) > kPWLean) sPWFrozen++; }
        BFVec3 v = { pin[i].vel.x, pin[i].vel.y, pin[i].vel.z };          // (zero for a sleeping one)
        void *a[] = { &v };
        bool ok = false;
        Invoke(N.RB_setVel, rb, a, &ok);
        if (ok) sPWSets++; else sPWFails++;
    }
}

// Copy debug info's line: whether it ran, how many pins were asleep when the ball got there, how many it woke.
static void PinWakeDebug(char *buf, size_t size) {
    snprintf(buf, size, "soft pin hits: %s | throws %d, pins asleep as the ball got there %d of %d | woken %d (stopped leaning %d), kept awake %d times, fails %d",
             !sPWTried ? "not used yet" : PWResolve() ? "ready" : "not possible here", sPWThrows, sPWUpAsleep, sPWUp, sPWWoken, sPWFrozen, sPWSets, sPWFails);
}

// ---- the topple test (the emulator trial's: tools/emu/pinwake.txt; nothing asks for it on a phone) ----
// The real 4 pin toppled against the real 2 pin on the game's own lane, from the starting positions the lab made
// (tools/dev/pinlab "topplecases"), with and without the above: does the 2 fall, and how far did it lean? Asked through
// BFPinToppleTest("<0 without | 1 with> , <case> , <case>..."), a case being 14 numbers: the 4 pin's position, rotation
// (x y z w), velocity, turning, and the 2 pin's turn. Each result is a log line "pin topple: ...".
struct PTCase { float n[14]; };
static std::mutex sPTMx;
static Str sPTAsk;                               // (under sPTMx)
static std::vector<PTCase> sPTCases;
static int sPTAt = -1, sPTStep = 0, sPTWith = 0, sPTFell = 0;
static double sPTSince = 0;
static float sPTLean = 0;
static Str sPTPath;                              // the first case, frame by frame: to compare with the lab
static bool sPTAsleep = false, sPTWasUp[10];         // the pins that were up before the test
static float RateManagedStep();                  // (below)

static bool PTRack(bool all) {                   // the lane with only the 2 and 4 pins, or the pins it had again
    void *rpt = sRPT.get();
    Il2CppArray *up = rpt && N.rpt_kegsUp >= 0 ? At<Il2CppArray *>(rpt, N.rpt_kegsUp) : nullptr;
    if (!up || Len(up) < 10 || !N.RPT_UpdatePinPositions) return false;
    if (!all && sPTAt == 0) for (int i = 0; i < 10; i++) sPTWasUp[i] = ((bool *)Data(up))[i];
    for (int i = 0; i < 10; i++) ((bool *)Data(up))[i] = all ? sPTWasUp[i] : i == 1 || i == 3;
    bool ok = false;
    Invoke(N.RPT_UpdatePinPositions, rpt, nullptr, &ok);
    return ok;
}

// Kegel i's transform put somewhere (pos may be null) and turned.
static void PTSetPose(int i, const BFVec3 *pos, const Quat &q) {
    void *tr = sPWTr[i].get();
    static const MethodInfo *setPos = XM(X.Transform, "set_position", 1, "UnityEngine.Vector3");
    void *a[] = { (void *)pos }, *b[] = { (void *)&q };
    if (tr && pos && setPos) Invoke(setPos, tr, a);
    if (tr && N.Tr_setRot) Invoke(N.Tr_setRot, tr, b);
}

// One step of the test a frame: the case's rack, the 2 pin to sleep as the game leaves it, the 4 pin on its way, the result.
static void PinToppleTick() {
    if (sPTAt < 0) {
        Str ask;
        { std::lock_guard<std::mutex> g(sPTMx); if (sPTAsk.empty()) return; ask.swap(sPTAsk); }
        if (!sSettled || !gBFStatus.offline || (sLoc != LOC_BALL_RETURNER && sLoc != LOC_START_POS) || !PWResolve() || !sPWSleep) {
            BFLog("pin topple: %s", "not in Practice with the pins up"); return;
        }
        if (ask.compare(0, 6, "trace ") == 0) { sPinTrace = atoi(ask.c_str() + 6); BFLog("pin trace: mode %d", sPinTrace); return; }
        sPTCases.clear();
        sPTWith = atoi(ask.c_str());
        for (size_t c = ask.find(','); c != Str::npos; c = ask.find(',', c + 1)) {
            PTCase k; const char *p = ask.c_str() + c + 1; int got = 0;
            for (; got < 14; got++) { char *e; k.n[got] = strtof(p, &e); if (e == p) break; p = e; }
            if (got == 14) sPTCases.push_back(k);
        }
        if (sPTCases.empty()) { BFLog("pin topple: %s", "no cases"); return; }
        sPTAt = 0; sPTStep = 0; sPTFell = 0;
    }
    double now = PinNow();
    char msg[200];
    if (sPTAt >= (int)sPTCases.size() || !gBFStatus.offline || sLoc == LOC_THROWING) {        // done (or you threw): the rack back
        snprintf(msg, sizeof(msg), "done: %s, step %.2f ms, friction %.2f: %d of %d fell", sPTWith ? "with" : "without", RateManagedStep() * 1000.0f,
                 sPPApplied ? PinFriction() : sPPCount ? sPPDf0[0] : 0.5f, sPTFell, sPTAt);
        BFLog("pin topple: %s", (const char *)msg);
        PTRack(true);
        sPTAt = -1; sPTFix = -1;
        return;
    }
    const PTCase &c = sPTCases[sPTAt];
    if (sPTStep == 0) {                          // the two pins racked by the game itself, the 2 pin turned as asked
        sPTFix = 0;
        for (int i = 0; i < 10; i++) { sPWBody[i].set(nullptr); sPWTr[i].set(nullptr); }
        if (!PTRack(false) || !PWFind()) { BFLog("pin topple: %s", "couldn't rack"); sPTAt = (int)sPTCases.size(); return; }
        Quat q = { 0, 0, sinf(c.n[13] * 0.5f), cosf(c.n[13] * 0.5f) };
        PTSetPose(1, nullptr, q);
        sPTStep = 1; sPTSince = now;
    } else if (sPTStep == 1 && now - sPTSince > 0.15) {                                    // as the game leaves it: asleep
        void *rb = sPWBody[1].get();
        if (rb) Invoke(sPWSleep, rb, nullptr);
        sPTStep = 2; sPTSince = now;
    } else if (sPTStep == 2 && now - sPTSince > 0.15) {                                    // the 4 pin on its way over
        PWPin two = PWRead(1);
        sPTAsleep = two.asleep;
        BFVec3 pos = { c.n[0], c.n[1], c.n[2] }, v = { c.n[7], c.n[8], c.n[9] }, w = { c.n[10], c.n[11], c.n[12] };
        Quat q = { c.n[3], c.n[4], c.n[5], c.n[6] };
        PTSetPose(3, &pos, q);
        void *rb = sPWBody[3].get(), *a[] = { &v }, *b[] = { &w };
        if (rb) { Invoke(N.RB_setVel, rb, a); Invoke(N.RB_setAngVel, rb, b); }
        sPTLean = 0; sPTFix = sPTWith;
        sPTStep = 3; sPTSince = now;
    } else if (sPTStep == 3) {
        PWPin two = PWRead(1), four = PWRead(3);
        float lean = two.ok ? PWLean(two) : 90.0f;
        if (lean > sPTLean) sPTLean = lean;
        if (sPTAt == 0 && now - sPTSince < 0.6)      // time ms, the 4 pin's lean and turning, its bottom (mm from where it stood), the 2 pin's lean
            sPTPath += Fmt(" %.0f:%.1f:%.2f:%.0f:%.0f:%.2f", (now - sPTSince) * 1000, PWLean(four), PWLen(four.spin), (four.base.x - 0.3048f) * 1000, (four.base.y - 18.7909f) * 1000, lean);
        bool still = now - sPTSince > 1.5 && (four.asleep || PWSpeed(four) < 0.05f || !four.ok) && (lean > 60 || two.asleep || PWSpeed(two) < 0.12f);
        if (!still && now - sPTSince < 8.0) return;
        bool fell = lean > 45.0f;
        if (fell) sPTFell++;
        snprintf(msg, sizeof(msg), "case %d %s: %s, leaned %.2f, ends %.2f, asleep before %d, %.1f s", sPTAt, sPTWith ? "with" : "without",
                 fell ? "FELL" : "stood", sPTLean, lean, sPTAsleep ? 1 : 0, now - sPTSince);
        BFLog("pin topple: %s", (const char *)msg);
        if (sPTAt == 0) BFLog("pin topple: path%s", sPTPath.c_str());
        sPTPath.clear();
        sPTAt++; sPTStep = 0; sPTFix = -1;
    }
}

// What each pin does from the ball reaching the pins to the next rack, one log line a throw (tests only: BFPinToppleTest
// "trace 1", or "trace 2" with PinWakeTick held off). Written when something changes: "ms/L<where the game is>", then for
// each pin "number:lean" with z asleep, a awake, x off the deck. Lean steps: 2, 5, 15, 60 degrees.
static void PinTraceTick() {
    static Str line;
    static int was[10], wasLoc = -1;
    static bool on = false;
    static double since = 0, last = 0;
    if (!sPinTrace || !sSettled || !gBFStatus.offline || sPTAt >= 0 || !PWResolve()) { on = false; return; }
    double now = PinNow();
    if (!on) {
        void *rb = sLoc == LOC_THROWING && sThrowSeen ? BallBody() : nullptr;
        bool ok = false;
        void *tr = rb ? (void *)Invoke(N.Comp_getTransform, rb, nullptr, &ok) : nullptr;
        PWVec p = {};
        if (!ok || !tr || !PWVec3Of(X.tr_getPos, tr, p) || p.y < 17.5f || !PWFind()) return;
        on = true; since = last = now; wasLoc = -1;
        for (int i = 0; i < 10; i++) was[i] = -1;
        line.clear();
    }
    PWFind();
    Str ev;
    for (int i = 0; i < 10; i++) {
        PWPin p = PWRead(i);
        float lean = p.ok ? PWLean(p) : 0;
        int st = !p.ok ? 100 : lean > 60 ? 50 : (lean > 15 ? 6 : lean > 5 ? 4 : lean > 2 ? 2 : 0) + (p.asleep ? 1 : 0);
        if (st == was[i]) continue;
        was[i] = st;
        ev += p.ok ? Fmt(" %d:%.1f%s", i + 1, lean, p.asleep ? "z" : "a") : Fmt(" %d:x", i + 1);
    }
    if (!ev.empty() || sLoc != wasLoc) line += Fmt(" | %.0f(%.0f)/L%d", (now - since) * 1000, (now - last) * 1000, sLoc) + ev;
    wasLoc = sLoc; last = now;
    bool over = now - since > 25 || (sLoc != LOC_THROWING && sLoc != LOC_ON_PINDECK && now - since > 3);
    if (!over && line.size() < 700) return;
    BFLog("pin trace:%s", line.c_str());
    line = " ...";
    if (over) on = false;
}

// The emulator trial asks for a topple test (any thread; PinToppleTick runs it).
Str BFPinToppleTest(const Str &ask) {
    std::lock_guard<std::mutex> g(sPTMx);
    sPTAsk = ask;
    return "asked";
}

// ---- double physics rate (Practice, experimental) ----
// What the engine has (Unity 6000.0.67f1, read from libunity.so and UnityFramework; the same on both): the setter of
// Time.fixedDeltaTime is stripped (managed and native), but the native getter survives. It calls the TimeManager getter
// (its first BL) and reads the step as a rational: count (int64, +0x50) x denominator (u32, +0x5c) / numerator (u32,
// +0x58) = 1058399 / 141120000 s = 7.5 ms. The TimeManager's own sync (a virtual method) copies those 16 bytes to +0x70
// and stores 1/step as a float at +0x84. BowlingPlus writes the halved count to +0x50 and +0x70 and 2/step to +0x84 (what
// that sync would write for half the step), only after checking all of them hold exactly the expected values and the
// game's own getter agrees; it reads the getter back afterwards, and puts the old values back when it's off, outside
// Practice, or on a new scene. Safety: during every throw the ball's measured speed (how far it moves per real second)
// is compared with its own velocity; if physics runs fast or slow (ratio outside 0.8..1.25) twice in a row, it undoes the
// change and stays off until the game restarts. In the PhysX model (PIN_PHYSICS_STUDY.md): Bowlscore 37.5% -> 40.5%,
// pocket throws 37% -> 46% strikes, entry angle matters more, the 10 pin still the most common single-pin leave.
typedef void *(*BFTimeMgrFn)();
static uint8_t *sTM = nullptr;
static bool sRateTried = false, sRateBroken = false, sRateLastThrow = false;
static int64_t sRateCount0 = 0;
static float sRateInv0 = 0;
static const char *sRateWhy = "off";
static const MethodInfo *sRateGetDt = nullptr;
static int sRateChecks = 0, sRateBad = 0;
static float sRateRatio = 0, sRateRatioOff = 0;

static float RateManagedStep() {
    if (!sRateGetDt) sRateGetDt = XM(FindClass("UnityEngine", "Time"), "get_fixedDeltaTime", 0);
    return PPFloat(sRateGetDt, nullptr, -1.0f);
}

// In the native step getter's code: the first BL (the TimeManager getter), if the step is read right after it
// (ldr x?, [x0, #0x50] and ldr w?, [x0, #0x58]) as in both builds. Returns the BL's target, or null and why.
static const uint8_t *RateFindGetter(const uint32_t *code, const char **why) {
    for (int i = 0; i < 6; i++) {
        uint32_t ins = code[i];
        if ((ins & 0xFC000000u) != 0x94000000u) continue;
        bool r50 = false, r58 = false;
        for (int k = i + 1; k < i + 6; k++) {
            uint32_t c = code[k];
            if ((c & 0xFFFFFFE0u) == (0xF9400000u | (0x50u / 8) << 10)) r50 = true;
            if ((c & 0xFFFFFFE0u) == (0xB9400000u | (0x58u / 4) << 10)) r58 = true;
        }
        if (!r50 || !r58) { *why = "the step getter isn't the expected code"; return nullptr; }
        int32_t imm = (int32_t)(ins << 6) >> 6;
        return (const uint8_t *)(code + i) + (intptr_t)imm * 4;
    }
    *why = "the step getter has no call";
    return nullptr;
}

static uint8_t *RateTimeManager() {
    if (sTM || sRateTried) return sTM;
    sRateTried = true;
    typedef void *(*ResolveFn)(const char *);
    ResolveFn resolve = (ResolveFn)Api("il2cpp_resolve_icall");
    if (!resolve) { sRateWhy = "no il2cpp_resolve_icall"; return nullptr; }
    const uint32_t *code = (const uint32_t *)resolve("UnityEngine.Time::get_fixedDeltaTime");
    if (!code) code = (const uint32_t *)resolve("UnityEngine.Time::get_fixedDeltaTime()");
    if (!code) { sRateWhy = "no native step getter"; return nullptr; }
    const uint8_t *fn = RateFindGetter(code, &sRateWhy);
    if (!fn) return nullptr;
    sTM = (uint8_t *)((BFTimeMgrFn)fn)();
    if (!sTM) sRateWhy = "no TimeManager";
    return sTM;
}

static double RateStepAt(const uint8_t *tm, int off) {           // a rational at tm+off, in seconds
    int64_t count = *(const int64_t *)(tm + off);
    uint32_t num = *(const uint32_t *)(tm + off + 8), den = *(const uint32_t *)(tm + off + 12);
    return num ? (double)count * den / num : 0.0;
}

static bool RateApply(bool on) {
    uint8_t *tm = RateTimeManager();
    if (!tm) return false;
    if (on) {
        double dt = RateStepAt(tm, 0x50);
        float managed = RateManagedStep();
        bool same = *(int64_t *)(tm + 0x70) == *(int64_t *)(tm + 0x50) && *(uint64_t *)(tm + 0x78) == *(uint64_t *)(tm + 0x58);
        float inv = *(float *)(tm + 0x84);
        if (dt < 0.002 || dt > 0.05 || fabs(managed - dt) > 1e-5 || !same || fabsf(inv - (float)(1.0 / dt)) > 0.01f * (float)(1.0 / dt)) {
            sRateWhy = "the engine's step isn't laid out as expected (left alone)";
            return false;
        }
        sRateCount0 = *(int64_t *)(tm + 0x50);
        sRateInv0 = inv;
        int64_t half = (sRateCount0 + 1) / 2;
        *(int64_t *)(tm + 0x50) = half;
        *(int64_t *)(tm + 0x70) = half;
        *(float *)(tm + 0x84) = (float)(1.0 / RateStepAt(tm, 0x50));
        float now = RateManagedStep();
        if (fabs(now - dt / 2) > 1e-5) {                            // the game doesn't see it: put it back
            *(int64_t *)(tm + 0x50) = sRateCount0;
            *(int64_t *)(tm + 0x70) = sRateCount0;
            *(float *)(tm + 0x84) = sRateInv0;
            sRateWhy = "the game didn't see the new step (put back)";
            return false;
        }
        sRateOn = true;
        sRateWhy = "on";
        char msg[120];
        snprintf(msg, sizeof(msg), "double physics rate on: step %.3f ms -> %.3f ms", dt * 1000, now * 1000.0);
        BFLog("pin physics: %s", (const char *)msg);
        return true;
    }
    if (!sRateOn) return true;
    *(int64_t *)(tm + 0x50) = sRateCount0;
    *(int64_t *)(tm + 0x70) = sRateCount0;
    *(float *)(tm + 0x84) = sRateInv0;
    sRateOn = false;
    if (!sRateBroken) sRateWhy = "off";
    char msg[96];
    snprintf(msg, sizeof(msg), "double physics rate off: step back to %.3f ms", RateManagedStep() * 1000.0);
    BFLog("pin physics: %s", (const char *)msg);
    return true;
}

// During a throw: does the ball move as fast as its velocity says? (physics time = real time)
static double sSpdT0 = -1, sSpdY0 = 0, sSpdVSum = 0;
static int sSpdN = 0;
static bool sSpdDone = false;
static void RateSpeedCheck() {
    if (sLoc != LOC_THROWING) { sSpdT0 = -1; sSpdDone = false; return; }
    sRateLastThrow = sRateOn;                       // the rate this throw (and so its replay) is recorded at
    if (sSpdDone || !N.RB_getVel) return;
    void *rb = BallBody();
    bool ok = false;
    Il2CppObject *bv = rb ? Invoke(N.RB_getVel, rb, nullptr, &ok) : nullptr;
    if (!ok || !bv) return;
    BFVec3 v = *(BFVec3 *)Unbox(bv);
    void *tr = Invoke(N.Comp_getTransform, rb, nullptr, &ok);
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return;
    float y = ((BFVec3 *)Unbox(pb))->y;
    double t = PinNow();
    if (v.y < 3.0f || y > 16.5f) { if (sSpdT0 >= 0 && v.y < 3.0f) sSpdT0 = -1; return; }   // rolling down the lane, before the pins
    if (sSpdT0 < 0) { sSpdT0 = t; sSpdY0 = y; sSpdVSum = 0; sSpdN = 0; return; }
    sSpdVSum += v.y;
    sSpdN++;
    if (t - sSpdT0 < 0.3 || sSpdN < 8) return;
    float ratio = (float)(((y - sSpdY0) / (t - sSpdT0)) / (sSpdVSum / sSpdN));
    sSpdDone = true;
    char msg[120];
    if (!sRateOn) { sRateRatioOff = ratio; snprintf(msg, sizeof(msg), "speed check (normal rate): ball moved at %.2f x its velocity", ratio); BFLog("pin physics: %s", (const char *)msg); return; }
    sRateRatio = ratio;
    sRateChecks++;
    bool bad = ratio < 0.8f || ratio > 1.25f;
    sRateBad = bad ? sRateBad + 1 : 0;
    snprintf(msg, sizeof(msg), "speed check (double rate): ball moved at %.2f x its velocity%s", ratio, bad ? " - out of range" : "");
    BFLog("pin physics: %s", (const char *)msg);
    if (sRateBad >= 2) {
        sRateBroken = true;
        sRateWhy = "switched itself off: physics ran at the wrong speed";
        RateApply(false);
    }
}

static void RateTick() {
    if (!sSettled) return;
    RateSpeedCheck();
    if (sFrame % 30 != 0) return;
    // A replay plays one recorded frame per physics step, so it runs at the rate its throw was recorded at (1.7.1 put
    // the normal rate back on the replay screen, which played double-rate throws at half speed).
    bool replay = sMode == MODE_FUN && sLoc == LOC_REPLAYER;
    bool want = gBF.pinPhys && gBF.pinRate2x && !sRateBroken && (replay ? sRateLastThrow : gBFStatus.offline);
    if (want && !sRateOn) RateApply(true);
    else if (!want && sRateOn) RateApply(false);
    else if (sRateOn && sTM && *(int64_t *)(sTM + 0x50) != (sRateCount0 + 1) / 2) {   // something put the step back
        sRateOn = false;
        BFLog("pin physics: %s", "the engine's step changed by itself: double rate will be applied again");
    }
}

static void RateDebug(char *buf, size_t size) {
    snprintf(buf, size, "physics rate: want=%d on=%d step=%.3f ms (game %.3f) | %s | speed checks %d, last %.2f (normal rate %.2f)",
             gBF.pinRate2x ? 1 : 0, sRateOn ? 1 : 0, RateManagedStep() * 1000.0f, sRateCount0 ? sRateCount0 * 1000.0 / 141120000.0 : 7.5,
             sRateWhy, sRateChecks, sRateRatio, sRateRatioOff);
}

static void PinPhysStatus(char *buf, size_t size) {
    char part[3][120];
    for (int k = 0; k < 3; k++) {
        const PPStats &s = sPPStats[k];
        if (!s.balls) snprintf(part[k], sizeof(part[k]), "no first balls yet");
        else snprintf(part[k], sizeof(part[k]), "%d first ball%s, %d strike%s (%.0f%%), %.1f pins", s.balls, s.balls == 1 ? "" : "s",
                      s.strikes, s.strikes == 1 ? "" : "s", 100.0 * s.strikes / s.balls, (double)s.pins / s.balls);
    }
    snprintf(buf, size, "Realistic: %s\nRealistic + double rate: %s\nGame's own: %s%s%s", part[1], part[2], part[0],
             sRateBroken ? "\nDouble rate: " : "", sRateBroken ? sRateWhy : "");
}

static void PinPhysDebug(char *buf, size_t size) {
    int topPin = -1, topN = 0;
    for (int i = 0; i < 10; i++) if (sPPStats[1].leaves[i] > topN) { topN = sPPStats[1].leaves[i]; topPin = i + 1; }
    snprintf(buf, size, "pin physics: on=%d friction=%.2f (own %.2f/%.2f) colliders=%d applied=%d sets=%d fails=%d | first balls realistic %d/%d strikes %d pins (top leave %d x%d) | own %d/%d strikes %d pins",
             gBF.pinPhys ? 1 : 0, PinFriction(), sPPCount ? sPPSf0[0] : -1.0f, sPPCount ? sPPDf0[0] : -1.0f, sPPCount, sPPApplied ? 1 : 0, sPPSets, sPPFails,
             sPPStats[1].strikes, sPPStats[1].balls, sPPStats[1].pins, topPin, topN, sPPStats[0].strikes, sPPStats[0].balls, sPPStats[0].pins);
    size_t used = strlen(buf);
    if (used + 1 < size) snprintf(buf + used, size - used, " | double rate %d/%d strikes %d pins", sPPStats[2].strikes, sPPStats[2].balls, sPPStats[2].pins);
}

Str BFPinPhysStatus(void) {                       // for the menu
    char buf[300];
    PinPhysStatus(buf, sizeof(buf));
    return Str(buf);
}
