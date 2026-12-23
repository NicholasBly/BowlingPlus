// pinlab: the game's pin physics rebuilt on PhysX 4.1 (the engine Unity 6 embeds), with the game's own data:
// pin colliders (5 convex hulls + 2 capsules, from level1/sharedassets1), masses, centre of mass and inertia
// (RunPsycsTest), materials and combine modes (Multiply), the deck/lane/kickback/gutter/pit boxes, the rack
// (Constants: 12-inch triangle, head pin at y 18.263), and the scene settings from PhysicsManager/TimeManager.
// Experiments (argv[1]): ballpin, pinpin, rack, bowlscore, usbc, topple, topplecases, rest, ramp, gutter. Output: CSV on stdout.
#include "PxPhysicsAPI.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <random>
#include <fstream>
#include <sstream>
#include "../../../src/PinWake.h"          // the live code BowlingPlus runs in the game (keep-awake)
using namespace physx;

static PxDefaultAllocator gAlloc;
static PxDefaultErrorCallback gErr;
static PxFoundation *gFound;
static PxPhysics *gPhys;
static PxCooking *gCook;
static PxDefaultCpuDispatcher *gDisp;

// ---------------- scene data ----------------
struct Hull { std::string mat; std::vector<PxVec3> v; PxConvexMesh *mesh = nullptr; };
struct Cap { std::string mat; float r, h; PxVec3 c; int dir; };
struct Box { std::string name, mat; PxVec3 c, half; PxQuat q; };
struct Mat { float sf, df, e; int fc = 1, bc = 1; };   // fc/bc: Unity PhysicsMaterialCombine (0 Average, 1 Multiply, 2 Minimum, 3 Maximum)
static std::vector<Hull> gHulls;
static std::vector<Cap> gCaps;
static std::vector<Box> gBoxes;
static std::map<std::string, Mat> gMatData;

static void LoadScene(const char *path) {
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream s(line);
        std::string kind;
        s >> kind;
        if (kind == "hull") {
            Hull h; std::string go; int n;
            s >> go >> h.mat >> n;
            for (int i = 0; i < n; i++) { std::getline(f, line); std::istringstream p(line); PxVec3 v; p >> v.x >> v.y >> v.z; h.v.push_back(v); }
            gHulls.push_back(h);
        } else if (kind == "capsule") {
            Cap c; std::string go;
            s >> go >> c.mat >> c.r >> c.h >> c.c.x >> c.c.y >> c.c.z >> c.dir;
            gCaps.push_back(c);
        } else if (kind == "box") {
            Box b;
            s >> b.name >> b.mat >> b.c.x >> b.c.y >> b.c.z >> b.half.x >> b.half.y >> b.half.z >> b.q.x >> b.q.y >> b.q.z >> b.q.w;
            gBoxes.push_back(b);
        } else if (kind == "material") {
            std::string n; Mat m;
            s >> n >> m.sf >> m.df >> m.e >> m.fc >> m.bc;
            gMatData[n] = m;
        }
    }
}

// ---------------- configuration ----------------
struct Cfg {
    const char *name = "stock";
    float dt = 0.0075f;               // TimeManager fixed timestep (1058399 / 141120000)
    int posIters = 7, velIters = 7;    // PhysicsManager defaults
    float contactOffset = 0.0005f;     // PhysicsManager default contact offset
    float bounceThreshold = 0.03f;
    float sleepThreshold = 0.01f;
    int pinCdm = 0, ballCdm = 0;       // Unity CollisionDetectionMode: 0 discrete, 1 continuous, 2 continuous dynamic, 3 speculative
    float pinDepen = 1e5f, ballDepen = 1e5f;   // InventaryData.ResetRigidBody sets 100000 for pins and the ball
    float pinMaxAng = 1e5f;            // ...and maxAngularVelocity 100000
    float pinDamp = 0, pinAngDamp = 0;
    float pinRestitution = -1;         // -1: the game's (not settable at runtime: PhysicsMaterial.set_bounciness is stripped)
    float pinPinFriction = -1;         // -1: the game's
    float deckFriction = -1;           // -1: the game's (Pindeck 0.9 static / 0.6 dynamic; settable at runtime)
    bool pinsAsleep = false;           // the game puts every pin to sleep when it racks (UpdatePinPositions: Rigidbody.Sleep)
    bool keepAwake = false;            // every pin kept awake all the time (each frame it gets its own velocity back)
    bool smartWake = false;            // BowlingPlus 2.0.4: src/PinWake.h picks which (PIN_PHYSICS_STUDY.md, "Sleeping pins")
    float frame = 1.0f / 60.0f;        // the screen's frame: how often BowlingPlus gets to look
};

static std::map<std::string, PxMaterial *> gMats;
static PxMaterial *GetMat(const std::string &n, const Cfg &c) {
    std::string key = n + "|" + std::to_string(c.pinRestitution) + "|" + std::to_string(c.pinPinFriction) + "|" + std::to_string(c.deckFriction);
    auto it = gMats.find(key);
    if (it != gMats.end()) return it->second;
    Mat m = gMatData.count(n) ? gMatData[n] : Mat{ 0.3f, 0.3f, 0.65f, 1, 1 };
    bool pin = n == "Pin" || n == "PinButtom";
    if (pin && c.pinRestitution >= 0) m.e = c.pinRestitution * (n == "PinButtom" ? 0.4f / 0.65f : 1.0f);
    if (pin && c.pinPinFriction >= 0) { m.df = c.pinPinFriction; m.sf = c.pinPinFriction; }
    if (n == "Pindeck" && c.deckFriction >= 0) { m.df = c.deckFriction; m.sf = c.deckFriction; }
    PxMaterial *mat = gPhys->createMaterial(m.sf, m.df, m.e);
    // Unity's PhysicsMaterialCombine is Average 0, Multiply 1, Minimum 2, Maximum 3 (the game's metadata); PhysX's
    // enum is ordered by priority instead (average, min, multiply, max), and the higher of a pair's two modes wins.
    // The game's own materials are Multiply (1), except the cushions' and pit floor's bounce (Minimum) and the
    // kickbacks' bounce (Maximum). (Before 1.7.5 this harness used Minimum for all of them, which was wrong.)
    static const PxCombineMode::Enum kMode[4] = { PxCombineMode::eAVERAGE, PxCombineMode::eMULTIPLY, PxCombineMode::eMIN, PxCombineMode::eMAX };
    mat->setFrictionCombineMode(kMode[m.fc & 3]);
    mat->setRestitutionCombineMode(kMode[m.bc & 3]);
    gMats[key] = mat;
    return mat;
}

static PxFilterFlags Shader(PxFilterObjectAttributes a0, PxFilterData, PxFilterObjectAttributes a1, PxFilterData, PxPairFlags &pf, const void *, PxU32) {
    pf = PxPairFlag::eCONTACT_DEFAULT | PxPairFlag::eDETECT_CCD_CONTACT;
    return PxFilterFlag::eDEFAULT;
}

struct World {
    Cfg cfg;
    PxScene *scene = nullptr;
    std::vector<PxRigidDynamic *> pins;
    PxRigidDynamic *ball = nullptr;
    float sinceWake = 1e9f;            // time since the last keep-awake pass
    ~World() { if (scene) scene->release(); }
};

static void ApplyCdm(PxRigidDynamic *b, int cdm) {
    b->setRigidBodyFlag(PxRigidBodyFlag::eENABLE_CCD, cdm == 1 || cdm == 2);
    b->setRigidBodyFlag(PxRigidBodyFlag::eENABLE_SPECULATIVE_CCD, cdm == 3);
}

static void MakeScene(World &w) {
    PxSceneDesc sd(gPhys->getTolerancesScale());
    sd.gravity = PxVec3(0, 0, -9.81f);                     // Z is up in this game
    sd.cpuDispatcher = gDisp;
    sd.filterShader = Shader;
    sd.bounceThresholdVelocity = w.cfg.bounceThreshold;
    sd.solverType = PxSolverType::ePGS;                     // PhysicsManager solver type 0
    sd.frictionType = PxFrictionType::ePATCH;               // friction type 0
    sd.flags |= PxSceneFlag::eENABLE_PCM | PxSceneFlag::eENABLE_CCD;
    w.scene = gPhys->createScene(sd);
    for (auto &b : gBoxes) {
        PxRigidStatic *s = gPhys->createRigidStatic(PxTransform(b.c, b.q));
        PxShape *sh = PxRigidActorExt::createExclusiveShape(*s, PxBoxGeometry(b.half), *GetMat(b.mat, w.cfg));
        sh->setContactOffset(w.cfg.contactOffset);
        sh->setRestOffset(0);
        w.scene->addActor(*s);
    }
}

static PxRigidDynamic *AddPin(World &w, const PxTransform &pose) {
    PxRigidDynamic *b = gPhys->createRigidDynamic(pose);
    for (auto &h : gHulls) {
        if (!h.mesh) {
            PxConvexMeshDesc d;
            d.points.count = (PxU32)h.v.size(); d.points.stride = sizeof(PxVec3); d.points.data = h.v.data();
            d.flags = PxConvexFlag::eCOMPUTE_CONVEX;
            h.mesh = gCook->createConvexMesh(d, gPhys->getPhysicsInsertionCallback());
        }
        PxShape *sh = PxRigidActorExt::createExclusiveShape(*b, PxConvexMeshGeometry(h.mesh), *GetMat(h.mat, w.cfg));
        sh->setContactOffset(w.cfg.contactOffset); sh->setRestOffset(0);
    }
    for (auto &c : gCaps) {                                  // Unity capsule height includes the caps; PhysX's axis is X
        float hh = std::max(0.0f, c.h * 0.5f - c.r);
        PxShape *sh = PxRigidActorExt::createExclusiveShape(*b, PxCapsuleGeometry(c.r, hh), *GetMat(c.mat, w.cfg));
        sh->setLocalPose(PxTransform(c.c, PxQuat(-PxHalfPi, PxVec3(0, 1, 0))));   // X -> Z (dir 2)
        sh->setContactOffset(w.cfg.contactOffset); sh->setRestOffset(0);
    }
    b->setMass(1.644f);
    b->setCMassLocalPose(PxTransform(PxVec3(0, 0, 0.1498f)));                   // RunPsycsTest.pinCenterMass
    b->setMassSpaceInertiaTensor(PxVec3(0.013934150f, 0.013934150f, 0.0019148530f));   // pinInertiaTensor
    b->setLinearDamping(w.cfg.pinDamp); b->setAngularDamping(w.cfg.pinAngDamp);
    b->setMaxDepenetrationVelocity(w.cfg.pinDepen);
    b->setMaxAngularVelocity(w.cfg.pinMaxAng);
    b->setSleepThreshold(w.cfg.sleepThreshold);
    b->setSolverIterationCounts(w.cfg.posIters, w.cfg.velIters);
    ApplyCdm(b, w.cfg.pinCdm);
    w.scene->addActor(*b);
    w.pins.push_back(b);
    if (w.cfg.pinsAsleep) b->putToSleep();
    return b;
}

static PxRigidDynamic *AddBall(World &w, const PxVec3 &p, float mass) {
    PxRigidDynamic *b = gPhys->createRigidDynamic(PxTransform(p));
    PxShape *sh = PxRigidActorExt::createExclusiveShape(*b, PxSphereGeometry(0.108f), *GetMat("Ball", w.cfg));
    sh->setContactOffset(w.cfg.contactOffset); sh->setRestOffset(0);
    PxRigidBodyExt::setMassAndUpdateInertia(*b, mass);
    b->setMaxDepenetrationVelocity(w.cfg.ballDepen);
    b->setMaxAngularVelocity(1e5f);
    b->setSleepThreshold(w.cfg.sleepThreshold);
    b->setSolverIterationCounts(w.cfg.posIters, w.cfg.velIters);
    ApplyCdm(b, w.cfg.ballCdm);
    w.scene->addActor(*b);
    w.ball = b;
    return b;
}

// the rack (Constants: step (0.1524, 0.26396), head pin y 18.263, standing z -0.0005)
static PxVec3 PinSpot(int i) {
    static const float m[10][2] = { { 0, 0 }, { 1, 1 }, { -1, 1 }, { 2, 2 }, { 0, 2 }, { -2, 2 }, { 3, 3 }, { 1, 3 }, { -1, 3 }, { -3, 3 } };
    return PxVec3(0.15239999f * m[i][0], 18.263f + 0.26396456f * m[i][1], -0.0005f);
}

static float Tilt(PxRigidDynamic *b) {                   // degrees between the pin's axis and world up
    PxVec3 up = b->getGlobalPose().q.rotate(PxVec3(0, 0, 1));
    return acosf(std::max(-1.0f, std::min(1.0f, up.z))) * 57.29578f;
}

// deepest overlap between two pins (all shape pairs), metres
static float PinOverlap(PxRigidDynamic *a, PxRigidDynamic *b) {
    PxShape *sa[8], *sb[8];
    int na = a->getShapes(sa, 8), nb = b->getShapes(sb, 8);
    float worst = 0;
    PxTransform pa = a->getGlobalPose(), pb = b->getGlobalPose();
    for (int i = 0; i < na; i++)
        for (int j = 0; j < nb; j++) {
            PxVec3 dir; PxF32 depth;
            PxGeometryHolder ga = sa[i]->getGeometry(), gb = sb[j]->getGeometry();
            if (PxGeometryQuery::computePenetration(dir, depth, ga.any(), pa * sa[i]->getLocalPose(), gb.any(), pb * sb[j]->getLocalPose()))
                worst = std::max(worst, (float)depth);
        }
    return worst;
}

// BowlingPlus's once-a-frame look (src/PinWake.h on the lab's pins).
static void SmartWake(World &w) {
    PWPin pp[10]; int n = std::min((int)w.pins.size(), 10);
    auto V = [](const PxVec3 &v) { PWVec r = { v.x, v.y, v.z }; return r; };
    for (int i = 0; i < n; i++) {
        PxTransform t = w.pins[i]->getGlobalPose();
        pp[i] = { t.p.z > -0.05f && t.p.y < 19.3f, w.pins[i]->isSleeping(), V(t.p), V(t.q.rotate(PxVec3(0, 0, 1))), V(w.pins[i]->getLinearVelocity()), V(w.pins[i]->getAngularVelocity()) };
    }
    PWBall ball = { false, { 0, 0, 0 }, { 0, 0, 0 } };
    if (w.ball) ball = { true, V(w.ball->getGlobalPose().p), V(w.ball->getLinearVelocity()) };
    unsigned keep = PinWakePick(pp, n, ball, PinWakeLook(w.cfg.frame));
    for (int i = 0; i < n; i++) if (keep >> i & 1) w.pins[i]->setLinearVelocity(w.pins[i]->getLinearVelocity());
}

// One physics step. Keeping a pin awake = giving it its own velocity back, once per 60 Hz frame: PhysX (and Unity's
// Rigidbody.linearVelocity setter, which passes autowake = true) then restarts its 0.4 s wake counter.
static void Step(World &w) {
    if ((w.cfg.keepAwake || w.cfg.smartWake) && (w.sinceWake += w.cfg.dt) >= w.cfg.frame) {
        w.sinceWake = 0;
        if (w.cfg.smartWake) SmartWake(w);
        else for (auto *p : w.pins) p->setLinearVelocity(p->getLinearVelocity());
    }
    w.scene->simulate(w.cfg.dt);
    w.scene->fetchResults(true);
}

// The pins as they stand when the ball gets there: asleep since they were racked, or (keep-awake) awake for the last second.
static void Settle(World &w) { if (w.cfg.keepAwake) for (int s = 0; s < (int)(1.0f / w.cfg.dt); s++) Step(w); }

// ---------------- configurations ----------------
// "<name>+sleep": the pins asleep until hit, as the game has them; "+wake": the same, with BowlingPlus 2.0.4's src/PinWake.h
// (60 frames a second; "+wake30": 30, "+wake15"...); "+awake": every pin always awake. Without any of these, the pins are awake at first but nothing keeps them so (how every run before 2.0.4 was made).
static Cfg Named(const std::string &n) {
    Cfg c;
    size_t plus = n.find('+');
    if (plus != std::string::npos) {
        std::string mode = n.substr(plus + 1);
        c = Named(n.substr(0, plus));
        static std::vector<std::string> *names = new std::vector<std::string>();
        names->reserve(64); names->push_back(n); c.name = names->back().c_str();
        c.pinsAsleep = true;
        if (mode == "awake") c.keepAwake = true;
        else if (mode == "wake") c.smartWake = true;
        else if (mode.rfind("wake", 0) == 0 && atoi(mode.c_str() + 4) >= 5) { c.smartWake = true; c.frame = 1.0f / atoi(mode.c_str() + 4); }   // e.g. +wake30: 30 frames a second
        else if (mode != "sleep") { fprintf(stderr, "unknown pin mode %s\n", n.c_str()); exit(1); }
        return c;
    }
    if (n == "stock") { c.name = "stock"; }                                               // the game as shipped
    else if (n == "bp") { c.name = "bp"; c.ballCdm = 2; }                                  // BowlingPlus today: ball CCD (pin fix misses the lane pins)
    else if (n == "ccd") { c.name = "ccd"; c.ballCdm = 2; c.pinCdm = 2; }                  // + lane pins ContinuousDynamic
    else if (n == "spec") { c.name = "spec"; c.ballCdm = 2; c.pinCdm = 3; }                // + lane pins speculative
    else if (n == "ccd_dp") { c.name = "ccd_dp"; c.ballCdm = 2; c.pinCdm = 2; c.pinDepen = 3.0f; }   // + pins' max depenetration 3 m/s
    else if (n == "spec_dp") { c.name = "spec_dp"; c.ballCdm = 2; c.pinCdm = 3; c.pinDepen = 3.0f; }
    else if (n == "dt2") { c.name = "dt2"; c.ballCdm = 2; c.pinCdm = 2; c.dt = 0.0025f; }  // not reachable at runtime (no fixedDeltaTime setter)
    else if (n == "it20") { c.name = "it20"; c.ballCdm = 2; c.pinCdm = 2; c.posIters = 20; c.velIters = 10; }   // not reachable (setters stripped)
    else if (n == "co5") { c.name = "co5"; c.ballCdm = 2; c.contactOffset = 0.005f; }       // contact offset 5 mm (not settable at runtime)
    else if (n == "co10") { c.name = "co10"; c.ballCdm = 2; c.contactOffset = 0.01f; }     // Unity's default contact offset
    else if (n == "dt375") { c.name = "dt375"; c.ballCdm = 2; c.dt = 0.00375f; }            // 2x physics rate (timestep, data write only)
    else if (n == "dt25") { c.name = "dt25"; c.ballCdm = 2; c.dt = 0.0025f; }               // 3x physics rate
    else if (n == "dt375co5") { c.name = "dt375co5"; c.ballCdm = 2; c.dt = 0.00375f; c.contactOffset = 0.005f; }
    else if (n == "dt375_pf02") { c = Named("dt375"); c.name = "dt375_pf02"; c.pinPinFriction = 0.2f; }
    else if (n == "dt375_pf035") { c = Named("dt375"); c.name = "dt375_pf035"; c.pinPinFriction = 0.35f; }
    else if (n == "dt375_deck03") { c = Named("dt375"); c.name = "dt375_deck03"; c.deckFriction = 0.3f; }
    else if (n == "dt375_e75") { c = Named("dt375"); c.name = "dt375_e75"; c.pinRestitution = 0.75f; }
    else if (n == "stock_pf02") { c.name = "stock_pf02"; c.pinPinFriction = 0.2f; }
    else if (n == "dt375_pf025") { c = Named("dt375"); c.name = "dt375_pf025"; c.pinPinFriction = 0.25f; }
    else if (n == "dt375_pf03") { c = Named("dt375"); c.name = "dt375_pf03"; c.pinPinFriction = 0.30f; }
    else if (n == "dt375_pf04") { c = Named("dt375"); c.name = "dt375_pf04"; c.pinPinFriction = 0.40f; }
    else if (n == "stock_pf025") { c.name = "stock_pf025"; c.ballCdm = 2; c.pinPinFriction = 0.25f; }
    else if (n == "stock_pf03") { c.name = "stock_pf03"; c.ballCdm = 2; c.pinPinFriction = 0.3f; }
    else if (n == "ref") { c.name = "ref"; c.dt = 0.0005f; c.posIters = 20; c.velIters = 10; c.ballCdm = 2; c.pinCdm = 2; }   // converged reference
    else if (n.find("_pf0") != std::string::npos) {   // e.g. stock_pf045, dt375_pf025, ref_pf025: pin material friction 0.45...
        size_t at = n.find("_pf0");
        c = Named(n.substr(0, at)); c.ballCdm = 2; c.pinPinFriction = (float)atof(("0." + n.substr(at + 4)).c_str());
        static std::vector<std::string> names; names.reserve(64); names.push_back(n); c.name = names.back().c_str();
    }
    else { fprintf(stderr, "unknown cfg %s\n", n.c_str()); exit(1); }
    return c;
}

// ---------------- experiment 1: ball onto one standing pin ----------------
// Ball rolling (pure roll) at v toward the head pin, centre offset `off` sideways. Records the pin's peak speed,
// its direction, the ball's deflection, and the deepest ball-pin overlap.
static void ExpBallPin(const Cfg &cfg, float v, float off, float mass, float &pinSpeed, float &pinAngle, float &ballDefl, float &overlap, float &tiltAt1s) {
    World w; w.cfg = cfg; MakeScene(w);
    PxRigidDynamic *pin = AddPin(w, PxTransform(PinSpot(0)));
    Settle(w);
    PxVec3 start(off, PinSpot(0).y - 1.2f, 0.108f);
    PxRigidDynamic *ball = AddBall(w, start, mass);
    ball->setLinearVelocity(PxVec3(0, v, 0));
    ball->setAngularVelocity(PxVec3(-v / 0.108f, 0, 0));   // rolling down +Y: contact point at rest needs wx = -v/r
    pinSpeed = 0; PxVec3 pv(0); overlap = 0; PxVec3 bv0 = ball->getLinearVelocity();
    int steps = (int)(1.0f / cfg.dt + 0.5f);
    for (int s = 0; s < steps; s++) {
        Step(w);
        PxVec3 lv = pin->getLinearVelocity();
        if (lv.magnitude() > pinSpeed) { pinSpeed = lv.magnitude(); pv = lv; }
        PxShape *ps[8], *bs; int n = pin->getShapes(ps, 8); ball->getShapes(&bs, 1);
        for (int i = 0; i < n; i++) {
            PxVec3 dir; PxF32 depth;
            PxGeometryHolder g1 = ps[i]->getGeometry(), g2 = bs->getGeometry();
            if (PxGeometryQuery::computePenetration(dir, depth, g1.any(), pin->getGlobalPose() * ps[i]->getLocalPose(), g2.any(), ball->getGlobalPose() * bs->getLocalPose()))
                overlap = std::max(overlap, (float)depth);
        }
    }
    pinAngle = atan2f(pv.x, pv.y) * 57.29578f;
    PxVec3 bv = ball->getLinearVelocity();
    ballDefl = atan2f(bv.x, bv.y) * 57.29578f;
    tiltAt1s = Tilt(pin);
    (void)bv0;
}

// ---------------- experiment 2: a moving pin onto a standing pin ----------------
// kinds: 0 upright sliding, 1 lying broadside (axis along x) flying, 2 lying head-first (axis along y), 3 tumbling end over end
static void ExpPinPin(const Cfg &cfg, int kind, float v, float off, float h, float spin,
                      float &tSpeed, float &transfer, float &overlap, float &energyGain, int &knocked, int &missed) {
    World w; w.cfg = cfg; MakeScene(w);
    PxVec3 target = PinSpot(0);
    PxRigidDynamic *tp = AddPin(w, PxTransform(target));
    PxVec3 vel(0, v, 0), ang(0);
    float back = 0.45f;
    PxTransform pose;
    if (kind == 0) pose = PxTransform(PxVec3(off, target.y - back, -0.0005f));
    else {
        PxVec3 axis = kind == 1 ? PxVec3(1, 0, 0) : kind == 2 ? PxVec3(0, 1, 0) : PxVec3(0, 1, 1).getNormalized();
        PxQuat q = PxShortestRotation(PxVec3(0, 0, 1), axis);          // the pin's long axis (local +Z) -> axis
        PxVec3 com(off, target.y - back - (kind == 2 ? 0.2f : 0.0f), h);
        pose = PxTransform(com - q.rotate(PxVec3(0, 0, 0.1498f)), q);  // place the centre of mass there
        if (kind == 1) ang = PxVec3(spin, 0, 0);                        // broadside, spinning about its own axis
        if (kind == 2) ang = PxVec3(0, spin, 0);                        // head first, spinning about its own axis
        if (kind == 3) ang = PxVec3(spin, 0, 0);                        // tilted 45 degrees, tumbling end over end
    }
    Settle(w);
    PxRigidDynamic *pp = AddPin(w, pose);
    pp->setLinearVelocity(vel);
    pp->setAngularVelocity(ang);
    if (kind != 0) { pp->setActorFlag(PxActorFlag::eDISABLE_GRAVITY, false); }
    float m = 1.644f;
    auto KE = [&](PxRigidDynamic *b) {
        PxVec3 lv = b->getLinearVelocity(), av = b->getAngularVelocity();
        PxVec3 I = b->getMassSpaceInertiaTensor();
        PxQuat q = b->getGlobalPose().q * b->getCMassLocalPose().q;
        PxVec3 al = q.rotateInv(av);
        return 0.5f * m * lv.magnitudeSquared() + 0.5f * (I.x * al.x * al.x + I.y * al.y * al.y + I.z * al.z * al.z);
    };
    auto PE = [&](PxRigidDynamic *b) { return m * 9.81f * (b->getGlobalPose() * b->getCMassLocalPose()).p.z; };
    float ke0 = KE(pp) + KE(tp);
    float e0 = ke0 + PE(pp) + PE(tp);
    PxVec3 p0 = pp->getLinearVelocity() * m;
    tSpeed = 0; overlap = 0; energyGain = 0;
    float eMax = 0;
    int steps = (int)(0.5f / cfg.dt + 0.5f);
    for (int s = 0; s < steps; s++) {
        Step(w);
        tSpeed = std::max(tSpeed, tp->getLinearVelocity().magnitude());
        overlap = std::max(overlap, PinOverlap(pp, tp));
        // energy right after contact (gravity adds energy over time, so compare within the first 0.12 s)
        if (s * cfg.dt < 0.12f) eMax = std::max(eMax, KE(pp) + KE(tp) + PE(pp) + PE(tp));
    }
    transfer = (tSpeed * m) / std::max(1e-6f, p0.magnitude());
    energyGain = (eMax - e0) / std::max(1e-6f, ke0);   // energy created by the contact, as a share of the starting kinetic energy
    for (int s = 0; s < (int)(1.0f / cfg.dt); s++) Step(w);
    knocked = Tilt(tp) > 45.0f;
    missed = tSpeed < 0.05f;
}

// ---------------- experiment 3: full rack ----------------
static void ExpRack(const Cfg &cfg, float v, float boardOff, float entryDeg, float rpm, float mass, unsigned seed, int &down, unsigned &leaveMask) {
    World w; w.cfg = cfg; MakeScene(w);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> turn(0, 6.2831853f);
    for (int i = 0; i < 10; i++) AddPin(w, PxTransform(PinSpot(i), PxQuat(turn(rng), PxVec3(0, 0, 1))));
    // ball heading into the pocket from the right (1-3 side is -x): entry angle toward +x (left)
    float a = entryDeg * 0.0174533f;
    PxVec3 dir(sinf(a), cosf(a), 0);
    PxVec3 hit(boardOff, PinSpot(0).y, 0.108f);
    PxVec3 start = hit - dir * 1.0f;
    Settle(w);
    PxRigidDynamic *ball = AddBall(w, start, mass);
    ball->setLinearVelocity(dir * v);
    // rolling about the axis perpendicular to travel, plus some axis tilt (side rotation) from rpm
    float wroll = v / 0.108f, wtot = rpm * 0.10472f;
    PxVec3 rollAxis = PxVec3(0, 0, 1).cross(dir).getNormalized() * -1.0f;   // rolling forward
    PxVec3 side = PxVec3(0, 0, 1) * 0.0f + dir;                              // spin component about the travel direction (hook)
    float wside = std::max(0.0f, std::sqrt(std::max(0.0f, wtot * wtot - wroll * wroll)));
    ball->setAngularVelocity(rollAxis * (-wroll) + side * wside);
    for (int s = 0; s < (int)(4.0f / cfg.dt); s++) Step(w);
    down = 0; leaveMask = 0;
    for (int i = 0; i < 10; i++) {
        PxVec3 p = w.pins[i]->getGlobalPose().p;
        bool standing = Tilt(w.pins[i]) < 15.0f && fabsf(p.z) < 0.03f && fabsf(p.x - PinSpot(i).x) < 0.5f && p.y < 19.2f;
        if (standing) leaveMask |= 1u << i; else down++;
    }
}

// ---------------- experiment 5: USBC Bowlscore, rebuilt ----------------
// A rolling ball (pure roll, like a ramp) into a full rack at an entry angle (toward the 1-3 pocket) and an offset:
// the sideways distance between the ball's centre and the head pin's centre when they touch (0 to 5.5 inches).
// lineOffset (the "usbc" experiment, 2.0.4): the offset as USBC sets it, "how many inches the ball's line of action is
// offset from the center of the head pin": where the ball's path crosses the head pin's row. The ball is still short of that
// row when it touches the pin, so at 10 degrees it touches 1.1 inches further out than its line.
static void ExpBowlscore(const Cfg &cfg, float v, float offIn, float entryDeg, float mass, unsigned seed, int &down, unsigned &leave, bool lineOffset = false) {
    World w; w.cfg = cfg; MakeScene(w);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> turn(0, 6.2831853f);
    for (int i = 0; i < 10; i++) AddPin(w, PxTransform(PinSpot(i), PxQuat(turn(rng), PxVec3(0, 0, 1))));
    float a = entryDeg * 0.0174533f;
    PxVec3 dir(sinf(a), cosf(a), 0);                       // heading up-lane and toward +x (the 1-3 pocket is on -x)
    float off = offIn * 0.0254f, reach = 0.108f + 0.0599f;
    if (lineOffset) for (int i = 0; i < 20; i++) off = std::min(reach * 0.9999f, offIn * 0.0254f + sqrtf(std::max(0.0f, reach * reach - off * off)) * tanf(a));
    PxVec3 head = PinSpot(0);
    PxVec3 touch(head.x - off, head.y - sqrtf(std::max(0.0f, reach * reach - off * off)), 0.108f);   // ball centre at contact
    // the straight path through that point; start 1 m back along it
    Settle(w);
    PxRigidDynamic *ball = AddBall(w, touch - dir * 1.0f, mass);
    ball->setLinearVelocity(dir * v);
    ball->setAngularVelocity(PxVec3(0, 0, 1).cross(dir) * (v / 0.108f));   // pure roll
    for (int s = 0; s < (int)(4.0f / cfg.dt); s++) Step(w);
    down = 0; leave = 0;
    for (int i = 0; i < 10; i++) {
        PxVec3 p = w.pins[i]->getGlobalPose().p;
        bool standing = Tilt(w.pins[i]) < 15.0f && fabsf(p.z) < 0.03f && fabsf(p.x - PinSpot(i).x) < 0.5f && p.y < 19.2f;
        if (standing) leave |= 1u << i; else down++;
    }
}

// ---------------- experiment 4: a standing rack left alone (stability) ----------------
static void ExpRest(const Cfg &cfg, float &maxDrift, float &maxTilt) {
    World w; w.cfg = cfg; MakeScene(w);
    for (int i = 0; i < 10; i++) AddPin(w, PxTransform(PinSpot(i)));
    for (int s = 0; s < (int)(5.0f / cfg.dt); s++) Step(w);
    maxDrift = 0; maxTilt = 0;
    for (int i = 0; i < 10; i++) {
        PxVec3 p = w.pins[i]->getGlobalPose().p;
        maxDrift = std::max(maxDrift, (PxVec3(p.x, p.y, 0) - PxVec3(PinSpot(i).x, PinSpot(i).y, 0)).magnitude());
        maxTilt = std::max(maxTilt, Tilt(w.pins[i]));
    }
}

// ---------------- experiment 6: ramps (BowlingPlus 1.7.5 "Ramps & obstacles") ----------------
// A ramp is a box (w x L x t) tilted up `deg` about x: its front top edge 2 mm under the lane at y0, its back top edge h
// above it (L = h / sin(deg)), and t deep enough that its back face goes into the lane (a solid wedge). Its material has no
// friction and no bounce, as BowlingPlus "oils" it (PINLAB_RAMPFRIC for another friction). The ball rolls straight up the lane at the
// ramp's centre (pure roll, from y 0.6), and BowlingPlus's landing damper runs once per 60 Hz frame (a ball that comes
// down on the lane after flying has its upward speed removed instead of hopping). Records: did it climb (highest point),
// where it came down, where it was at the pins (y 17.6), and whether it stayed on the lane.
struct RampSpec { float x, y0, w, h, deg; };

static void AddRamp(World &w, const RampSpec &r) {
    // BowlingPlus gives each ramp collider its own material with friction 0 and no bounce ("oiled", since 1.7.5's
    // second build); PINLAB_RAMPFRIC sets another friction (0.6 = Unity's default material, 0.18 against the ball)
    static PxMaterial *mat = nullptr;
    if (!mat) {
        float f = getenv("PINLAB_RAMPFRIC") ? (float)atof(getenv("PINLAB_RAMPFRIC")) : 0.0f;
        mat = gPhys->createMaterial(f, f, 0.0f);                 // Average combine (PhysX default)
    }
    // thick enough that its back face reaches under the lane: it shows as a solid wedge (BowlingPlus builds it the same way)
    float th = r.deg * 0.0174533f, L = r.h / sinf(th), t = r.h / cosf(th) + 0.25f, z0 = -0.002f;
    PxVec3 c(r.x, r.y0 + 0.5f * L * cosf(th) + 0.5f * t * sinf(th), z0 + 0.5f * L * sinf(th) - 0.5f * t * cosf(th));
    PxRigidStatic *s = gPhys->createRigidStatic(PxTransform(c, PxQuat(th, PxVec3(1, 0, 0))));
    PxShape *sh = PxRigidActorExt::createExclusiveShape(*s, PxBoxGeometry(0.5f * r.w, 0.5f * L, 0.5f * t), *mat);
    sh->setContactOffset(w.cfg.contactOffset); sh->setRestOffset(0);
    w.scene->addActor(*s);
}

struct RampResult { float apex, landY, hopZ, xAtPins, zAtPins, vAtPins; int hops, climbed, onLane, reached; };

static RampResult ExpRamp(const Cfg &cfg, const RampSpec &r, float v, float aimOff, bool damper) {
    World w; w.cfg = cfg; MakeScene(w);
    AddRamp(w, r);
    const float R = 0.108f, rest = R;
    PxRigidDynamic *ball = AddBall(w, PxVec3(r.x + aimOff, 0.6f, rest), 6.80f);
    ball->setLinearVelocity(PxVec3(0, v, 0));
    float side = getenv("PINLAB_SIDESPIN") ? (float)atof(getenv("PINLAB_SIDESPIN")) : 0.0f;   // rad/s about the direction of travel (hook spin)
    ball->setAngularVelocity(PxVec3(-v / R, side, 0));
    RampResult o{};
    o.apex = rest; o.landY = -1; o.xAtPins = 99; o.zAtPins = 99; o.onLane = 1;
    bool air = false, landed = false, rising = false;
    int perFrame = std::max(1, (int)(1.0f / 60.0f / cfg.dt + 0.5f));
    for (int s = 0; s < (int)(6.0f / cfg.dt); s++) {
        Step(w);
        PxVec3 p = ball->getGlobalPose().p, lv = ball->getLinearVelocity();
        o.apex = std::max(o.apex, p.z);
        if (p.z > rest + 0.03f) air = true;
        if (air && p.z < rest + 0.01f && p.y > r.y0 + 0.5f) {
            if (!landed) { landed = true; o.landY = p.y; }
            if (lv.z > 0.25f && !rising) { o.hops++; rising = true; }
        }
        if (lv.z <= 0) rising = false;
        if (landed) o.hopZ = std::max(o.hopZ, p.z - rest);
        if (damper && s % perFrame == 0 && air && p.z < rest + 0.02f && lv.z > 0.25f) {
            lv.z = 0; ball->setLinearVelocity(lv);
        }
        if (fabsf(p.x) > 0.527f + 0.02f && p.z < 0.1f) o.onLane = 0;
        if (!o.reached && p.y >= 17.6f) { o.reached = 1; o.xAtPins = p.x; o.zAtPins = p.z; o.vAtPins = lv.magnitude(); }
        if (p.y > 18.0f || p.z < -0.5f) break;
    }
    o.climbed = o.apex > rest + 0.5f * r.h;
    return o;
}

// ---------------- experiment 7: a standing pin topples into its neighbour (the 4 into the 2) ----------------
// A pin standing at `base` starts tilted `tiltDeg` over its base edge toward the compass direction (line to pin `to`) + `offDeg`,
// turning over at `omega` rad/s (what a slow topple from rest has there: ToppleOmega). Records whether the neighbour
// fell, how far it leaned, the speed it got and the deepest overlap.
struct ToppleResult { int fell; float maxTilt, speed, overlap; };

// how fast a pin that toppled from rest (its balance point, over the base edge) is turning at a tilt
static float ToppleOmega(float tiltDeg, float extra) {
    const float m = 1.644f, h = 0.1498f, r = 0.0247f, I = 0.01393415f + m * (h * h + r * r), g = 9.81f;
    float t = tiltDeg * 0.0174533f, bal = atan2f(r, h), R = sqrtf(h * h + r * r);
    float e = m * g * R * (1.0f - cosf(t - bal));
    return sqrtf(2.0f * e / I + extra * extra);
}

// How the toppling pin starts: standing at `base`, tipped tiltDeg toward dirRad over its base edge, turning over at omega.
struct ToppleStart { PxTransform pose; PxVec3 vel, ang; };
static ToppleStart MakeTopple(PxVec3 base, float dirRad, float tiltDeg, float omega, float turnA) {
    float th = tiltDeg * 0.0174533f;
    PxVec3 d(cosf(dirRad), sinf(dirRad), 0), ax = PxVec3(0, 0, 1).cross(d);   // turning about ax tips the pin toward d
    PxQuat q = PxQuat(th, ax) * PxQuat(turnA, PxVec3(0, 0, 1));
    // the lowest point of the pin's own colliders goes on the deck (0.2 mm above it)
    float low = 1e9f; PxVec3 lowP(0);
    for (auto &hu : gHulls) for (auto &v : hu.v) { PxVec3 p = q.rotate(v); if (p.z < low) { low = p.z; lowP = p; } }
    ToppleStart t;
    t.pose = PxTransform(PxVec3(base.x, base.y, -0.001f - low + 0.0002f), q);
    t.ang = ax * omega;
    t.vel = t.ang.cross(q.rotate(PxVec3(0, 0, 0.1498f)) - lowP);            // rolling over the edge that touches
    return t;
}

static ToppleResult ExpTopple(const Cfg &cfg, int to, const ToppleStart &st, float turnB) {
    World w; w.cfg = cfg; MakeScene(w);
    PxRigidDynamic *t = AddPin(w, PxTransform(PinSpot(to), PxQuat(turnB, PxVec3(0, 0, 1))));
    Settle(w);
    PxRigidDynamic *p = AddPin(w, st.pose);
    p->setAngularVelocity(st.ang);
    p->setLinearVelocity(st.vel);
    ToppleResult o{ 0, 0, 0, 0 };
    for (int s = 0; s < (int)(2.5f / cfg.dt); s++) {
        Step(w);
        o.maxTilt = std::max(o.maxTilt, Tilt(t));
        o.speed = std::max(o.speed, t->getLinearVelocity().magnitude());
        if (s * cfg.dt < 0.6f) o.overlap = std::max(o.overlap, PinOverlap(p, t));
    }
    o.fell = Tilt(t) > 45.0f;
    return o;
}

int main(int argc, char **argv) {
    gFound = PxCreateFoundation(PX_PHYSICS_VERSION, gAlloc, gErr);
    PxTolerancesScale sc;
    gPhys = PxCreatePhysics(PX_PHYSICS_VERSION, *gFound, sc, false, nullptr);
    gCook = PxCreateCooking(PX_PHYSICS_VERSION, *gFound, PxCookingParams(sc));
    gDisp = PxDefaultCpuDispatcherCreate(0);
    LoadScene(argc > 2 ? argv[2] : "scene.txt");
    std::string exp = argc > 1 ? argv[1] : "ballpin";
    std::vector<std::string> cfgs;
    for (int i = 3; i < argc; i++) cfgs.push_back(argv[i]);
    if (cfgs.empty()) cfgs = { "stock", "bp", "ccd", "spec", "ccd_dp", "ref" };
    if (exp == "ballpin") {
        printf("cfg,v,mass,offset,pinSpeed,pinAngle,ballDefl,overlap_mm,tilt1s\n");
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            for (float v : { 7.5f, 9.0f, 10.3f })
                for (float mass : { 5.437f, 6.80f })
                    for (float off = -0.16f; off <= 0.1601f; off += 0.02f) {
                        float ps, pa, bd, ov, tl;
                        ExpBallPin(c, v, off, mass, ps, pa, bd, ov, tl);
                        printf("%s,%.1f,%.3f,%.3f,%.4f,%.2f,%.2f,%.2f,%.1f\n", c.name, v, mass, off, ps, pa, bd, ov * 1000, tl);
                    }
        }
    } else if (exp == "pinpin") {
        printf("cfg,kind,v,offset,height,spin,tSpeed,transfer,overlap_mm,energyGain,knocked,missed\n");
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            for (int kind = 0; kind < 4; kind++)
                for (float v : { 1.5f, 3.0f, 5.0f, 7.0f })
                    for (float off = -0.12f; off <= 0.1201f; off += 0.03f)
                        for (float spin : { 0.0f, 20.0f, 45.0f }) {
                            if (kind == 0 && spin > 0) continue;
                            float h = kind == 0 ? 0 : 0.12f;
                            float ts, tr, ov, eg; int kn, mi;
                            ExpPinPin(c, kind, v, off, h, spin, ts, tr, ov, eg, kn, mi);
                            printf("%s,%d,%.1f,%.3f,%.3f,%.0f,%.4f,%.4f,%.2f,%.3f,%d,%d\n", c.name, kind, v, off, h, spin, ts, tr, ov * 1000, eg, kn, mi);
                        }
        }
    } else if (exp == "rack") {
        int n = getenv("PINLAB_N") ? atoi(getenv("PINLAB_N")) : 60;
        printf("cfg,seed,v,board,entry,rpm,down,leave\n");
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            for (int s = 0; s < n; s++) {
                std::mt19937 r(1000 + s);
                std::uniform_real_distribution<float> u(0, 1);
                float v = 7.6f + 1.8f * u(r);                      // 17..21 mph
                float board = -0.075f - 0.06f * u(r);               // around the 1-3 pocket (ball centre left of the 3 pin... -x side)
                float entry = 2.0f + 5.0f * u(r);                   // 2..7 degrees
                float rpm = 250 + 250 * u(r);
                int down; unsigned leave;
                ExpRack(c, v, board, entry, rpm, 6.80f, 5000 + s, down, leave);
                printf("%s,%d,%.2f,%.3f,%.2f,%.0f,%d,%u\n", c.name, s, v, board, entry, rpm, down, leave);
                fflush(stdout);
            }
        }
    } else if (exp == "usbc") {
        // Bowlscore as USBC runs it (2020 string pinsetter report, results/usbc_2020_control.csv): the offset is the ball's
        // line of travel, about 14 mph at the pins (550 rpm there: rolling, not skidding), 0-5.5 in x 0-10 degrees
        printf("cfg,offset_in,entry,shot,down,leave\n");
        int shots = getenv("PINLAB_SHOTS") ? atoi(getenv("PINLAB_SHOTS")) : 2;
        float v = getenv("PINLAB_V") ? atof(getenv("PINLAB_V")) : 6.26f;
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            for (int oi = 0; oi <= 22; oi++) for (int ang = 0; ang <= 10; ang++) for (int sh = 0; sh < shots; sh++) {
                int down; unsigned leave;
                ExpBowlscore(c, v, oi * 0.25f, (float)ang, 6.80f, (getenv("PINLAB_SEED") ? atoi(getenv("PINLAB_SEED")) : 77) + oi * 1000 + ang * 10 + sh * 100000, down, leave, true);
                printf("%s,%.2f,%d,%d,%d,%u\n", c.name, oi * 0.25f, ang, sh, down, leave);
            }
            fflush(stdout);
        }
    } else if (exp == "bowlscore") {
        printf("cfg,offset_in,entry,shot,down,leave\n");
        int shots = getenv("PINLAB_SHOTS") ? atoi(getenv("PINLAB_SHOTS")) : 2;
        float v = getenv("PINLAB_V") ? atof(getenv("PINLAB_V")) : 8.0f;
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            for (int oi = 0; oi <= 22; oi++)
                for (int ang = 0; ang <= 10; ang++)
                    for (int sh = 0; sh < shots; sh++) {
                        int down; unsigned leave;
                        ExpBowlscore(c, v, oi * 0.25f, (float)ang, 6.80f, (getenv("PINLAB_SEED") ? atoi(getenv("PINLAB_SEED")) : 77) + oi * 1000 + ang * 10 + sh, down, leave);
                        printf("%s,%.2f,%d,%d,%d,%u\n", c.name, oi * 0.25f, ang, sh, down, leave);
                    }
            fflush(stdout);
        }
    } else if (exp == "ramp") {
        // PINLAB_RAMPS="id,x,y0,w,h,deg;..."  PINLAB_SPEEDS="6,8,10"  PINLAB_AIM="0" (ball centre offset from the ramp's centre)
        printf("cfg,id,x,y0,w,h,deg,v,aim,damper,apex,climbed,landY,hops,hopZ,onLane,reached,xAtPins,zAtPins,vAtPins\n");
        std::vector<float> speeds, aims;
        { std::stringstream ss(getenv("PINLAB_SPEEDS") ? getenv("PINLAB_SPEEDS") : "6,8,10"); std::string t; while (std::getline(ss, t, ',')) speeds.push_back(atof(t.c_str())); }
        { std::stringstream ss(getenv("PINLAB_AIM") ? getenv("PINLAB_AIM") : "0"); std::string t; while (std::getline(ss, t, ',')) aims.push_back(atof(t.c_str())); }
        int damp = getenv("PINLAB_DAMPER") ? atoi(getenv("PINLAB_DAMPER")) : 1;
        std::stringstream rs(getenv("PINLAB_RAMPS") ? getenv("PINLAB_RAMPS") : "0,0,6,0.5,0.2,15");
        std::string item;
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            rs.clear(); rs.seekg(0);
            while (std::getline(rs, item, ';')) {
                int id; RampSpec r;
                if (sscanf(item.c_str(), "%d,%f,%f,%f,%f,%f", &id, &r.x, &r.y0, &r.w, &r.h, &r.deg) != 6) continue;
                for (float v : speeds)
                    for (float aim : aims) {
                        RampResult o = ExpRamp(c, r, v, aim, damp != 0);
                        printf("%s,%d,%.3f,%.2f,%.2f,%.2f,%.1f,%.1f,%.3f,%d,%.3f,%d,%.2f,%d,%.3f,%d,%d,%.3f,%.3f,%.2f\n", c.name, id, r.x, r.y0, r.w, r.h, r.deg, v, aim, damp,
                               o.apex, o.climbed, o.landY, o.hops, o.hopZ, o.onLane, o.reached, o.xAtPins, o.zAtPins, o.vAtPins);
                    }
                fflush(stdout);
            }
        }
    } else if (exp == "gutter") {
        // BowlingPlus's "0 for this shot": the ball put just above a gutter's middle with its speed down the lane.
        // Records the fastest it moves (a ball put inside something gets pushed out fast) and where it ends up.
        printf("cfg,side,v,maxSpeed,minAbsX,maxZ,yAt4s,pinsDown\n");
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            for (float side : { -1.0f, 1.0f })
                for (float v : { 3.0f, 6.0f, 9.0f }) {
                    World w; w.cfg = c; MakeScene(w);
                    for (int i = 0; i < 10; i++) AddPin(w, PxTransform(PinSpot(i)));
                    PxRigidDynamic *b = AddBall(w, PxVec3(side * 0.649f, 12.0f, 0.115f), 6.8f);
                    b->setLinearVelocity(PxVec3(0, v, 0));
                    float maxSp = 0, minX = 9, maxZ = -9;
                    for (int s2 = 0; s2 < (int)(4.0f / c.dt); s2++) {
                        Step(w);
                        PxVec3 p = b->getGlobalPose().p;
                        maxSp = std::max(maxSp, b->getLinearVelocity().magnitude());
                        if (p.y < 18.0f) minX = std::min(minX, fabsf(p.x));
                        maxZ = std::max(maxZ, p.z);
                    }
                    int down = 0;
                    for (int i = 0; i < 10; i++) if (Tilt(w.pins[i]) > 15.0f || fabsf(w.pins[i]->getGlobalPose().p.z) > 0.03f) down++;
                    printf("%s,%.0f,%.1f,%.2f,%.3f,%.3f,%.2f,%d\n", c.name, side, v, maxSp, minX, maxZ, b->getGlobalPose().p.y, down);
                }
        }
    } else if (exp == "topple") {
        // the 4 pin topples toward the 2, `off` degrees beside it. PINLAB_N = pairs of pin turns per angle (default 12);
        // PINLAB_EXTRA = extra turning speed at the balance point, rad/s ("0" = pushed only just far enough)
        // PINLAB_VIDEO=1: the hit measured in the player's 2.0.3 video (the pin's base had moved a little, fall direction -108.6)
        int n = getenv("PINLAB_N") ? atoi(getenv("PINLAB_N")) : 12;
        bool video = getenv("PINLAB_VIDEO") != nullptr;
        std::vector<float> extras;
        { std::stringstream ss(getenv("PINLAB_EXTRA") ? getenv("PINLAB_EXTRA") : "0.5"); std::string t; while (std::getline(ss, t, ',')) extras.push_back(atof(t.c_str())); }
        printf("cfg,off,extra,run,fell,maxTilt,speed,overlap_mm\n");
        for (auto &cn : cfgs) {
            Cfg c = Named(cn);
            PxVec3 base = video ? PxVec3(0.2889f, 18.7638f, 0) : PinSpot(3), to = PinSpot(1);
            float line = atan2f(to.y - base.y, to.x - base.x);
            for (float ex : extras)
                for (int oi = video ? 16 : 0; oi <= (video ? 40 : 40); oi++) {
                    float off = video ? (float)oi * 0.5f : (float)(oi - 20) * 1.5f;                    // degrees beside the line between the pins
                    for (int r = 0; r < n; r++) {
                        std::mt19937 rng(9000 + r);
                        std::uniform_real_distribution<float> u(0, 1);
                        float a = u(rng) * 6.2831853f, b = u(rng) * 6.2831853f;
                        float jit = (u(rng) - 0.5f) * 0.5f;                                             // +-0.25 degrees
                        ToppleResult o = ExpTopple(c, 1, MakeTopple(base, line + (off + jit) * 0.0174533f, 20.0f, ToppleOmega(20.0f, ex), a), b);
                        printf("%s,%.1f,%.2f,%d,%d,%.2f,%.3f,%.2f\n", c.name, off, ex, r, o.fell, o.maxTilt, o.speed, o.overlap * 1000);
                    }
                    fflush(stdout);
                }
        }
    } else if (exp == "topplecases") {
        // The emulator trial's cases (tools/emu/pinwake.txt runs them on the game's real pins): PINLAB_OFFS (degrees beside
        // the line between the pins) x PINLAB_N turns. Prints each setup's results here, then the scenario's argument.
        std::vector<float> offs;
        { std::stringstream ss(getenv("PINLAB_OFFS") ? getenv("PINLAB_OFFS") : "7,9,10,11"); std::string t; while (std::getline(ss, t, ',')) offs.push_back(atof(t.c_str())); }
        int n = getenv("PINLAB_N") ? atoi(getenv("PINLAB_N")) : 3, k = 0;
        PxVec3 base = PinSpot(3), to = PinSpot(1);
        float line = atan2f(to.y - base.y, to.x - base.x);
        std::string arg;
        std::vector<int> fell(cfgs.size(), 0);
        for (float off : offs) for (int r = 0; r < n; r++, k++) {
            std::mt19937 rng(9000 + r);
            std::uniform_real_distribution<float> u(0, 1);
            float a = u(rng) * 6.2831853f, b = u(rng) * 6.2831853f;
            ToppleStart st = MakeTopple(base, line + off * 0.0174533f, 20.0f, ToppleOmega(20.0f, 0.5f), a);
            printf("# case %d, %.1f deg:", k, off);
            for (size_t c = 0; c < cfgs.size(); c++) {
                ToppleResult o = ExpTopple(Named(cfgs[c]), 1, st, b);
                fell[c] += o.fell;
                printf("  %s %s %.1f", cfgs[c].c_str(), o.fell ? "FELL" : "stood", o.maxTilt);
            }
            printf("\n");
            char buf[300];
            snprintf(buf, sizeof(buf), ",%.4f %.4f %.5f %.5f %.5f %.5f %.5f %.3f %.3f %.3f %.3f %.3f %.3f %.3f", st.pose.p.x, st.pose.p.y, st.pose.p.z, st.pose.q.x, st.pose.q.y,
                     st.pose.q.z, st.pose.q.w, st.vel.x, st.vel.y, st.vel.z, st.ang.x, st.ang.y, st.ang.z, b);
            arg += buf;
        }
        for (size_t c = 0; c < cfgs.size(); c++) printf("# %s: %d of %d fell\n", cfgs[c].c_str(), fell[c], k);
        printf("bp pinTopple 0 %s\nbp pinTopple 1 %s\n", arg.c_str(), arg.c_str());
    } else if (exp == "rest") {
        printf("cfg,maxDrift_mm,maxTilt_deg\n");
        for (auto &cn : cfgs) { Cfg c = Named(cn); float d, t; ExpRest(c, d, t); printf("%s,%.3f,%.3f\n", c.name, d * 1000, t); }
    }
    return 0;
}
