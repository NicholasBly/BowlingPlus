// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.8.2 pin sounds: BowlingPlus's own (src/PinAudio.h) in place of the game's, with sound packs.
// ---- new pin sounds ----
// Two packs (src/PinSoundCfg.h): Real pins plays the game's own recordings: the game's handler runs and plays its clip
// as always, and when it played nothing (that clip still playing from the last hit, or a hit softer than it bothers
// with) BowlingPlus plays the matching recording itself on the same pin (AudioSource.PlayOneShot, which overlaps),
// at the strength of the hit; same for the ball's hits on pins. So a strike gets every hit, not a handful. The game
// has no way left to read a clip's samples (Unity 6 stripped AudioClip.GetData from it), so they can't go through
// BowlingPlus's own engine. Old wood lanes is made by that engine (src/PinAudio.h), as described below.
// The ball into the pit: the game's sound there (ball_hit_table / ball_hit_wall) can be turned off or replaced by the
// engine's thud (BallSoundManager.OnCollisionEnter comes to BowlingPlus first too).
// What the game does (read from its code): every pin carries a KegelSoundManager. Its OnCollisionEnter sorts a hit by
// what the pin touched (tag Road, Wall, Kegel or Table) and how hard (soft / middle / hard; the softest are skipped),
// plays the matching recorded clip (AudioSource arrays hit_keg_wals / hit_keg_road / pin_to_pin_buttom, soft to hard)
// if that one isn't already playing, and notes it in the replay (ReplayManager.AddSoundEventToLastFrame). The ball's
// own hit on a pin is a clip in BallSoundManager (ball_hit_first_kegel / ball_hit_next_kegel); replays play the
// ball's with BallSoundHolder. It never sets those sources' volume itself. Unity's AudioClip.Create / SetData were
// stripped from the game, so BowlingPlus can't hand it new clips: it plays through the phone's own audio (AudioOut).
//  - The pins' OnCollisionEnter comes to BowlingPlus first (its code pointer in IL2CPP's MethodInfo, writable data):
//    each hit becomes a pa::Hit with its speed, impulse, where on the pin and where across the lane. Then the game's
//    own handler runs as always, so its replays (saved and shared ones too) keep their sound events.
//  - With a sound pack playing, the game's pin and ball-on-pin clips are turned down (each AudioSource's volume to 0,
//    put back as it was when the pack is off or the sound can't play), live and in replays.
//  - Replays: the hits of the last throw are kept with the replay frame they happened in and played again as that
//    replay reaches them. Any other replay (the replay viewer's older shots, saved ones) gets its hits from the game's
//    own sound events: BowlingPlus watches the turned-down clips start and plays a hit of that kind and strength.
#include "PinAudio.h"
#include "PinSoundCfg.h"

static pa::Engine *sPA = nullptr;              // made on the game thread; the platform's audio thread renders it
static int sPAInitRate = 0;
typedef void (*KsmCollisionFn)(void *self, void *collision, const MethodInfo *method);
static KsmCollisionFn sKsmOrig = nullptr;
static int sPsHook = 0;                        // 0 not yet, 1 in place, -1 failed
static const char *sPsHookWhy = "not tried yet";
static bool sPsActive = false;                 // Old wood lanes, the hook and the phone's audio all up: ours play, the game's are down
static bool sPsReal = false;                   // Real pins and the hook: the game's recordings, every hit
static bool sPsBallOurs = false;               // the ball into the pit: BowlingPlus's thud (its hook and the phone's audio up)
static volatile bool sPsTest = false;          // the emulator trial (no sound card there): act as if the audio were up
static int sPsHookCalls = 0;                   // every call through the hook, ours or not
static volatile bool sPsKnockWant = false;     // the emulator trial: push the head pin into the others (no ball there)
static const char *sPsKnock = "";
static const MethodInfo *sPsRelVel, *sPsCollGO, *sPsContacts, *sPsGetTag, *sPsTrPos, *sPsTrRot;
static const MethodInfo *sPsSrcVol, *sPsSrcSetVol, *sPsSrcClip, *sPsSrcPlaying;
static Il2CppClass *sPsKsm;
static int sPsOffEnabled = -1, sPsOffReplay = -1;
static int sPsCalls = 0, sPsHits[pa::KINDS] = {}, sPsQuiet = 0, sPsSkippedRack = 0, sPsUnknown = 0, sPsNoPin = 0;
static char sPsUnknownTag[24] = "";
// where each kind of hit happens (debug info: to tell the game's surfaces apart): down the lane from the head pin,
// across, and up from the head pin's base, summed per kind; and the last few hits
static float sPsWhere[pa::KINDS][3];
static int sPsWhereN[pa::KINDS];
struct PsRecent { uint8_t kind; int8_t pin; float speed, down, across, up; };
static PsRecent sPsRecent[8];
static int sPsRecentN = 0;
static double sPsLastHit[10][pa::KINDS];      // each pin's last hit of each kind (repeats of a pin settling: one sound)
static int sPsRepeats = 0, sPsMachine = 0;   // (machine: hits inside the pinsetter, out of sight: no sound)
static float sPsMaxSpeed = 0, sPsMaxImpulse = 0, sPsHMin = 9, sPsHMax = -9;
// the lane's layout, from the pins standing on their spots: head pin, across (7 to 10) and down the lane
static bool sPsLayout = false;
static Vec3 sPsHead, sPsAcross, sPsDown;
static int sPsLayoutAt = -1000;
// replays
struct PsReplayHit { int frame; pa::Hit h; void *src, *clip; float scale; };   // (src: a Real pins recording; else an engine hit)
static PsReplayHit sPsRec[512];
static int sPsRecN = 0, sPsRecLost = 0, sPsReplayKept = 0, sPsReplayWatched = 0, sPsReplayLast = -1;
static void *sPsRecData = nullptr;             // the ReplayData those hits belong to (compared, never used)
static ObjRef sPsReplayMan;                    // (a plain C# object, not a Unity one)
static bool sPsWasRecording = false, sPsWatching = false;
static int sPsOffData = -1, sPsOffFrames = -1, sPsOffPlayed = -1, sPsOffRecorded = -1, sPsOffCur = -1, sPsOffPlaySound = -1, sPsOffCompress = -1;
// the game's own clips for pin hits: turned down while ours play
struct PsSrc { void *src; float orig; int8_t pin, kind, level; bool down, was; };
static PsSrc sPsSrc[192];
static int sPsSrcN = 0, sPsSrcAt = -1000, sPsSrcDown = 0;
static void *sPsSrcKey = nullptr;
// "Hear a strike"
static const pa::Scripted *sPsDemo = nullptr;
static volatile bool sPsDemoWant = false;
static bool sPsDemoAsked = false;
static int sPsDemos = 0, sPsDemoMissed = 0;
static int sPsDemoN = 0, sPsDemoNext = 0;
static double sPsDemoAt = 0;

static void PsReplayLook(void *rm);
static inline Vec3 V3Sub(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static inline float V3Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float V3Len(Vec3 a) { return sqrtf(V3Dot(a, a)); }
static inline Vec3 V3Scale(Vec3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }

static bool PsVec3(const MethodInfo *m, void *obj, Vec3 *out) {
    if (!m || !obj) return false;
    Il2CppObject *r = Invoke(m, obj, nullptr);
    if (!r) return false;
    *out = *(Vec3 *)Unbox(r);
    return true;
}

// A pin GameObject -> 0..9 (or -1)
static int PsPinIndex(void *go) {
    Il2CppArray *k = TurnKegels();
    if (!k || !go) return -1;
    size_t n = Len(k) < 10 ? Len(k) : 10;
    for (size_t i = 0; i < n; i++) if (Elem(k, i) == go) return (int)i;
    return -1;
}

static bool PsPinPose(int i, Vec3 *pos, Vec3 *up) {
    Il2CppArray *k = TurnKegels();
    if (!k || i < 0 || i >= (int)Len(k) || !N.GO_getTransform) return false;
    void *tr = Invoke(N.GO_getTransform, Elem(k, i), nullptr);
    if (!tr || !PsVec3(sPsTrPos, tr, pos)) return false;
    if (up) {
        Il2CppObject *r = sPsTrRot ? Invoke(sPsTrRot, tr, nullptr) : nullptr;
        if (!r) { *up = { 0, 0, 1 }; return true; }
        float *q = (float *)Unbox(r);   // x y z w; the pin's own axis is its local Z (world Z is up in this game)
        float x = q[0], y = q[1], z = q[2], w = q[3];
        *up = { 2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y) };
    }
    return true;
}

// The pins on their spots: the head pin, across (7-pin to 10-pin, 3 ft) and down the lane (head pin to the back row,
// 2.6 ft). Taken whenever the 10 pins stand in that shape, so it follows the lane you're on.
static void PsLayoutTick() {
    if (sFrame - sPsLayoutAt < 120) return;
    sPsLayoutAt = sFrame;
    Vec3 p[10];
    for (int i = 0; i < 10; i++) if (!PsPinPose(i, &p[i], nullptr)) return;
    Vec3 across = V3Sub(p[9], p[6]), back = V3Scale({ p[6].x + p[7].x + p[8].x + p[9].x, p[6].y + p[7].y + p[8].y + p[9].y,
                                                      p[6].z + p[7].z + p[8].z + p[9].z }, 0.25f);
    Vec3 down = V3Sub(back, p[0]);
    float la = V3Len(across), ld = V3Len(down);
    if (fabsf(la - 0.914f) > 0.08f || fabsf(ld - 0.792f) > 0.08f) return;   // not standing on their spots
    sPsHead = p[0]; sPsAcross = V3Scale(across, 1 / la); sPsDown = V3Scale(down, 1 / ld);
    sPsLayout = true;
}

static void *PsRecordingData(void *rm) {      // the ReplayData being recorded now (null: not recording)
    if (!rm || sPsOffRecorded < 0 || sPsOffData < 0 || !At<bool>(rm, sPsOffRecorded) || (sPsOffPlayed >= 0 && At<bool>(rm, sPsOffPlayed))) return nullptr;
    return At<void *>(rm, sPsOffData);
}

static void PsQueue(const pa::Hit &h) {
    if (!sPA) return;
    sPA->Push(h);
    sPsHits[h.kind < pa::KINDS ? h.kind : 0]++;
    // kept for this throw's replay, at the frame being recorded now
    void *data = PsRecordingData(sPsReplayMan.get());
    void *frames = data && sPsOffFrames >= 0 ? At<void *>(data, sPsOffFrames) : nullptr;
    if (!frames) return;
    if (data != sPsRecData) { sPsRecData = data; sPsRecN = 0; }
    int size = At<int>(frames, 0x18);   // List<T>._size
    if (sPsRecN < 512) sPsRec[sPsRecN++] = { size, h, nullptr, nullptr, 0 }; else sPsRecLost++;
}
// A Real pins recording, kept the same way (the game's own replay notes have only the clips it played itself)
static void PsKeepReal(void *src, void *clip, float scale) {
    void *data = PsRecordingData(sPsReplayMan.get());
    void *frames = data && sPsOffFrames >= 0 ? At<void *>(data, sPsOffFrames) : nullptr;
    if (!frames) return;
    if (data != sPsRecData) { sPsRecData = data; sPsRecN = 0; }
    pa::Hit h;
    if (sPsRecN < 512) sPsRec[sPsRecN++] = { At<int>(frames, 0x18), h, src, clip, scale }; else sPsRecLost++;
}

// One pin's OnCollisionEnter, read into a hit (false: no sound for it)
static bool PsRead(void *self, void *collision, pa::Hit *out) {
    sPsCalls++;
    if (sPsOffEnabled >= 0 && !At<bool>(self, sPsOffEnabled)) { sPsSkippedRack++; return false; }   // the game is racking
    void *rm = sPsOffReplay >= 0 ? At<void *>(self, sPsOffReplay) : nullptr;
    if (rm && rm != sPsReplayMan.get()) { sPsReplayMan.set(rm); PsReplayLook(rm); }   // (Practice has its own)
    if (rm && sPsOffPlayed >= 0 && At<bool>(rm, sPsOffPlayed)) return false;   // a replay: it gets its hits another way
    void *go = GameObjectOf(self);
    int pin = PsPinIndex(go);
    if (pin < 0) { sPsNoPin++; pin = (int)(((uintptr_t)go >> 4) % 10); }   // (still a pin: one of the ten sounds)
    Vec3 rv;
    if (!PsVec3(sPsRelVel, collision, &rv)) return false;
    float speed = V3Len(rv);
    if (speed < 0.25f) { sPsQuiet++; return false; }   // resting contact jitter
    if (speed > sPsMaxSpeed) sPsMaxSpeed = speed;
    // the impulse and where it touched (the first contact point)
    float impulse = 0;
    Vec3 point = { 0, 0, 0 }; bool havePoint = false;
    Il2CppArray *cs = sPsContacts ? (Il2CppArray *)Invoke(sPsContacts, collision, nullptr) : nullptr;
    if (cs && Len(cs) > 0) {
        char *base = (char *)Data(cs);   // ContactPoint: point 0x0, normal 0xC, impulse 0x18; 0x30 each
        for (size_t i = 0; i < Len(cs) && i < 8; i++) impulse += V3Len(*(Vec3 *)(base + i * 0x30 + 0x18));
        point = *(Vec3 *)base; havePoint = true;
    }
    if (impulse > sPsMaxImpulse) sPsMaxImpulse = impulse;
    pa::Hit h;
    // PhysX's impulses run about twice what the engine was tuned on (mass x speed, src/PinAudio.h): 9 N s for a pin
    // dropped at 3.5 m/s in the emulator, where the engine's own estimate is about 4
    h.pin = (int8_t)pin; h.speed = speed; h.impulse = impulse * 0.5f;
    Vec3 pp, up;
    if (havePoint && PsPinPose(pin, &pp, &up)) {
        float raw = V3Dot(V3Sub(point, pp), up) / 0.381f;   // the pin's origin is its base; 15 in tall
        if (raw < sPsHMin) sPsHMin = raw;
        if (raw > sPsHMax) sPsHMax = raw;
        h.height = raw < 0 ? 0 : raw > 1 ? 1 : raw;
    }
    float across = pa::kPinX[pin] * 0.15f, down = 0, upz = 0;   // (no layout yet: the pin's own spot)
    if (havePoint && sPsLayout) {
        Vec3 d = V3Sub(point, sPsHead);
        across = V3Dot(d, sPsAcross); down = V3Dot(d, sPsDown); upz = d.z;   // (world Z is up)
    }
    h.pan = across / 0.55f; if (h.pan > 1) h.pan = 1; if (h.pan < -1) h.pan = -1;
    // what it hit
    void *other = sPsCollGO ? Invoke(sPsCollGO, collision, nullptr) : nullptr;
    void *rpt = sRPT.get();
    void *ball = rpt && N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    int surface = -1;
    if (other && other == ball) {
        surface = pa::SURF_BALL;
    } else {
        int op = PsPinIndex(other);
        Str tag = op < 0 && other && sPsGetTag ? Text(Invoke(sPsGetTag, other, nullptr)) : Str();
        if (op >= 0) {
            if (op < pin) return false;   // both pins hear it: play it once, from the lower-numbered pin
            surface = pa::SURF_PIN; h.other = (int8_t)op;
        } else if (tag == "Kegel") {
            surface = pa::SURF_PIN; h.impulse *= 0.7f;   // a pin that isn't one of the ten we know: both will play it
        } else if (tag == "Road" || tag == "Gutter") {
            surface = pa::SURF_ROAD;
        } else if (tag == "Table") {
            surface = pa::SURF_TABLE;
        } else if (tag == "Wall") {
            surface = pa::SURF_WALL;
        } else {
            sPsUnknown++; snprintf(sPsUnknownTag, sizeof sPsUnknownTag, "%s", tag.empty() ? "(none)" : tag.c_str());
            return false;
        }
    }
    int kind = pa::Place(surface, sPsLayout && havePoint, down, across, upz);   // (src/PinAudio.h: the surfaces, the machine)
    if (kind < 0) { sPsMachine++; return false; }
    h.kind = (uint8_t)kind;
    if (h.kind == pa::PIN_WALL) h.pan = across < 0 ? -1.0f : 1.0f;
    // A pin settling or carried along (the pit's belt: the same pin every few cm at 0.6 m/s, seen in the emulator)
    // touches again and again: a soft repeat within a moment of the last is the same sound
    double now = BFNow(), &last = sPsLastHit[pin][h.kind < pa::KINDS ? h.kind : 0];
    double gap = h.kind == pa::PIN_PIT || h.kind == pa::PIN_BACK ? 0.30 : 0.06;
    if (now - last < gap && speed < (h.kind == pa::PIN_PIT ? 1.2f : 1.5f)) { sPsRepeats++; return false; }
    last = now;
    if (havePoint && sPsLayout && h.kind < pa::KINDS) {
        sPsWhere[h.kind][0] += down; sPsWhere[h.kind][1] += across; sPsWhere[h.kind][2] += upz; sPsWhereN[h.kind]++;
        sPsRecent[sPsRecentN++ % 8] = { h.kind, h.pin, speed, down, across, upz };
    }
    *out = h;
    return true;
}

// ---- Real pins: the game's recordings, every hit
// A pin's clips: KegelSoundManager's arrays, soft to hard: [0] hit_keg_wals (walls), [1] hit_keg_road (the deck),
// [2] pin_to_pin_buttom (pins). The ball's: BallSoundManager's ball_hit_first_kegel / ball_hit_next_kegel.
static int sPsOffArr[3] = { -1, -1, -1 }, sPsOffBallArr[2] = { -1, -1 }, sPsOffFirstKeg = -1;
static const MethodInfo *sPsOneShot2, *sPsOneShot1;
typedef void (*OneShotIcall)(void *source, void *clip, float volumeScale);
static OneShotIcall sPsOneShotIcall;
static int sPsOffCachedPtr = -1;
static int sPsRealGame = 0, sPsRealExtra = 0, sPsRealBallGame = 0, sPsRealBallExtra = 0, sPsRealCapped = 0, sPsOneShotFails = 0;
static const char *sPsOneShotHow = "-";
static double sPsRealBucket = 0, sPsRealBucketAt = 0;

static int PsRealArray(int kind) {
    switch (kind) {
        case pa::PIN_WALL: case pa::PIN_BACK: return 0;
        case pa::PIN_DECK: case pa::PIN_PIT: return 1;
        case pa::PIN_PIN: return 2;
    }
    return -1;
}
// soft / middle / hard by the hit's speed (pins on things at 0.25-6 m/s; the ball on pins at 3-9 m/s), and how loud
// within that level, so the strength follows the hit; the Pin volume slider on top
static int PsRealLevel(float speed, bool ball, float *scale) {
    float lo = ball ? 4.0f : 1.5f, hi = ball ? 6.5f : 3.2f;
    int lvl = speed < lo ? 0 : speed < hi ? 1 : 2;
    float t = lvl == 0 ? (speed - (ball ? 1.5f : 0.4f)) / (lo - (ball ? 1.5f : 0.4f)) : lvl == 1 ? (speed - lo) / (hi - lo) : (speed - hi) / hi;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float s = lvl == 0 ? 0.25f + 0.55f * t : lvl == 1 ? 0.6f + 0.4f * t : 0.75f + 0.25f * t;
    *scale = s * gBF.pinSoundVol;
    return lvl;
}
static void *PsArrSource(void *obj, int off, int lvl) {
    Il2CppArray *a = obj && off >= 0 ? At<Il2CppArray *>(obj, off) : nullptr;
    if (!a || !Len(a)) return nullptr;
    void *s = Elem(a, (size_t)lvl < Len(a) ? (size_t)lvl : Len(a) - 1);
    return Alive(s) ? s : nullptr;
}
static bool PsSrcPlaying(void *src);
static void PsSnap(void *obj, int off, bool was[3]) { for (int l = 0; l < 3; l++) was[l] = PsSrcPlaying(PsArrSource(obj, off, l)); }
static bool PsStarted(void *obj, int off, const bool was[3]) {
    for (int l = 0; l < 3; l++) if (!was[l] && PsSrcPlaying(PsArrSource(obj, off, l))) return true;
    return false;
}
// One recording on a source: PlayOneShot(clip, volumeScale) overlaps whatever that source is playing
static bool PsPlayOneShot(void *src, void *clip, float scale) {
    if (!src || !clip || !Alive(src)) return false;
    if (scale > 1.5f) scale = 1.5f;
    if (sPsOneShot2) { void *a[] = { clip, &scale }; Invoke(sPsOneShot2, src, a); return true; }
    if (sPsOneShotIcall && sPsOffCachedPtr >= 0) {
        void *s = At<void *>(src, sPsOffCachedPtr), *c = At<void *>(clip, sPsOffCachedPtr);
        if (s && c) { sPsOneShotIcall(s, c, scale); return true; }
    }
    if (sPsOneShot1) { void *a[] = { clip }; Invoke(sPsOneShot1, src, a); return true; }
    sPsOneShotFails++;
    return false;
}
// (at most ~60 extra recordings a second, 16 at once: Unity mixes 32 voices and drops the quietest past that; in the
// emulator 3 pushed pins asked for 51 in under a second, of which the game itself played 4)
static bool PsRealRoom() {
    double now = BFNow();
    sPsRealBucket += (now - sPsRealBucketAt) * 60; sPsRealBucketAt = now;
    if (sPsRealBucket > 16) sPsRealBucket = 16;
    if (sPsRealBucket < 1) { sPsRealCapped++; return false; }
    sPsRealBucket -= 1;
    return true;
}
static void PsKeepReal(void *src, void *clip, float scale);
static void PsRealPlay(void *obj, int off, int lvl, float scale, bool ball) {
    void *src = PsArrSource(obj, off, lvl);
    void *clip = src && sPsSrcClip ? Invoke(sPsSrcClip, src, nullptr) : nullptr;
    if (!clip || !PsRealRoom()) return;
    if (PsPlayOneShot(src, clip, scale)) { if (ball) sPsRealBallExtra++; else sPsRealExtra++; PsKeepReal(src, clip, scale); }
}

// Ours first, then the game's own as always (its replay notes kept): with Old wood lanes its clips are turned down and
// the engine plays the hit; with Real pins its clip plays, and if it played nothing BowlingPlus plays the recording
static void PsKsmHook(void *self, void *collision, const MethodInfo *method) {
    sPsHookCalls++;
    pa::Hit h; bool have = false;
    if ((sPsActive || sPsReal) && self && collision) have = PsRead(self, collision, &h);
    if (have && sPsActive) PsQueue(h);
    int arr = have && sPsReal ? PsRealArray(h.kind) : -1;
    int off = arr >= 0 ? sPsOffArr[arr] : -1;
    bool was[3] = {};
    if (off >= 0) PsSnap(self, off, was);
    if (sKsmOrig) sKsmOrig(self, collision, method);
    if (off < 0) return;
    if (PsStarted(self, off, was)) { sPsRealGame++; sPsHits[h.kind]++; return; }
    if (h.speed < 0.5f) return;
    float scale; int lvl = PsRealLevel(h.speed, false, &scale);
    PsRealPlay(self, off, lvl, scale, false);
    sPsHits[h.kind]++;
}

// ---- the ball: its hits on pins (Real pins) and into the pit (BowlingPlus's thud)
typedef void (*BsmCollisionFn)(void *self, void *collision, const MethodInfo *method);
static BsmCollisionFn sBsmOrig = nullptr;
static int sPsBallHook = 0, sPsBallCalls = 0, sPsBallPit = 0, sPsBallBack = 0;
static const char *sPsBallHookWhy = "not tried yet";
static double sPsBallPitAt = -10, sPsBallBackAt = -10;
static Il2CppClass *sPsBsm;

static void PsBsmHook(void *self, void *collision, const MethodInfo *method) {
    sPsBallCalls++;
    bool want = (sPsReal || sPsBallOurs) && self && collision;
    void *other = want && sPsCollGO ? Invoke(sPsCollGO, collision, nullptr) : nullptr;
    Vec3 rv = { 0, 0, 0 };
    float speed = other && PsVec3(sPsRelVel, collision, &rv) ? V3Len(rv) : 0;
    int pin = other ? PsPinIndex(other) : -1;
    // the ball on a pin (Real pins): the game's first-pin or next-pin clip, or ours if it played nothing
    int off = -1; bool was[3] = {};
    if (pin >= 0 && sPsReal && speed > 1.0f) {
        bool first = sPsOffFirstKeg >= 0 && !At<bool>(self, sPsOffFirstKeg);   // (no pin hit yet this throw)
        off = sPsOffBallArr[first ? 0 : 1];
        if (off >= 0) PsSnap(self, off, was);
    }
    // into the pit (BowlingPlus's): the pit's floor ("Table") or the backstop (a "Wall" behind the deck)
    int pit = -1;
    if (pin < 0 && other && sPsBallOurs && speed > 0.5f) {
        Str tag = sPsGetTag ? Text(Invoke(sPsGetTag, other, nullptr)) : Str();
        float down = 2;
        void *rpt = sRPT.get();
        void *ball = rpt && N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
        Vec3 bp;
        if (sPsLayout && ball && N.GO_getTransform && PsVec3(sPsTrPos, Invoke(N.GO_getTransform, ball, nullptr), &bp)) down = V3Dot(V3Sub(bp, sPsHead), sPsDown);
        double now = BFNow();
        if (tag == "Table" && now - sPsBallPitAt > 0.4) { pit = pa::BALL_PIT; sPsBallPitAt = now; }
        else if (tag == "Wall" && down > 1.0f && now - sPsBallBackAt > 0.4) { pit = pa::BALL_BACK; sPsBallBackAt = now; }
    }
    if (sBsmOrig) sBsmOrig(self, collision, method);
    if (off >= 0) {
        if (PsStarted(self, off, was)) sPsRealBallGame++;
        else { float scale; int lvl = PsRealLevel(speed, true, &scale); PsRealPlay(self, off, lvl, scale, true); }
    }
    if (pit >= 0) {
        pa::Hit h; h.kind = (uint8_t)pit; h.pin = -1; h.speed = speed; h.pan = 0;
        PsQueue(h);
        if (pit == pa::BALL_PIT) sPsBallPit++; else sPsBallBack++;
    }
}

static void PsBallHookTry() {
    if (sPsBallHook || sPsHook != 1) return;   // (after the pins' hook: it looks up what both need)
    sPsBsm = FindClass("", "BallSoundManager");
    const MethodInfo *m = sPsBsm ? FindMethod(sPsBsm, "OnCollisionEnter", 1) : nullptr;
    if (!m) { sPsBallHook = -1; sPsBallHookWhy = "no BallSoundManager.OnCollisionEnter"; return; }
    sPsOffBallArr[0] = FieldOffset(sPsBsm, "ball_hit_first_kegel");
    sPsOffBallArr[1] = FieldOffset(sPsBsm, "ball_hit_next_kegel");
    sPsOffFirstKeg = FieldOffset(sPsBsm, "firstKegCollision");
    void **mp = (void **)m;
    if (!mp[0]) { sPsBallHook = -1; sPsBallHookWhy = "no code pointer yet"; return; }
    sBsmOrig = (BsmCollisionFn)mp[0];
    bool virt = mp[1] == mp[0];
    __atomic_store_n(&mp[0], (void *)PsBsmHook, __ATOMIC_RELEASE);
    if (virt) __atomic_store_n(&mp[1], (void *)PsBsmHook, __ATOMIC_RELEASE);
    sPsBallHook = 1; sPsBallHookWhy = virt ? "in place (both pointers)" : "in place";
    BFLog("pin sounds: the ball's collisions now come to BowlingPlus first (%s)", sPsBallHookWhy);
}

// Point KegelSoundManager.OnCollisionEnter at PsKsmHook: MethodInfo's first field is the method's code pointer (every
// IL2CPP version), which Unity's call to a script's OnCollisionEnter goes through (il2cpp_runtime_invoke). Since
// IL2CPP 29 the second field is the pointer virtual calls use, the same one for a method like this; before 29 it's
// the invoker, never equal, so it's left alone.
static void PsHookTry() {
    if (sPsHook) return;
    sPsKsm = FindClass("", "KegelSoundManager");
    const MethodInfo *m = sPsKsm ? FindMethod(sPsKsm, "OnCollisionEnter", 1) : nullptr;
    Il2CppClass *coll = FindClass("UnityEngine", "Collision");
    Il2CppClass *tr = FindClass("UnityEngine", "Transform");
    Il2CppClass *as = FindClass("UnityEngine", "AudioSource");
    if (!m || !coll || !tr || !as) { sPsHook = -1; sPsHookWhy = !m ? "no KegelSoundManager.OnCollisionEnter" : "no Collision / Transform / AudioSource"; return; }
    sPsRelVel = FindMethod(coll, "get_relativeVelocity", 0);
    sPsCollGO = FindMethod(coll, "get_gameObject", 0);
    sPsContacts = FindMethod(coll, "get_contacts", 0);
    sPsGetTag = FindMethod(N.GameObject, "get_tag", 0);
    sPsTrPos = FindMethod(tr, "get_position", 0);
    sPsTrRot = FindMethod(tr, "get_rotation", 0);
    sPsSrcSetVol = FindMethod(as, "set_volume", 1);
    sPsSrcVol = FindMethod(as, "get_volume", 0);
    sPsSrcClip = FindMethod(as, "get_clip", 0);
    sPsSrcPlaying = FindMethod(as, "get_isPlaying", 0);
    sPsOneShot2 = FindMethod(as, "PlayOneShot", 2);
    sPsOneShot1 = FindMethod(as, "PlayOneShot", 1);
    if (Il2CppClass *uo = FindClass("UnityEngine", "Object")) sPsOffCachedPtr = FieldOffset(uo, "m_CachedPtr");
    typedef void *(*ResolveFn)(const char *);
    if (ResolveFn resolve = (ResolveFn)Api("il2cpp_resolve_icall")) sPsOneShotIcall = (OneShotIcall)resolve("UnityEngine.AudioSource::PlayOneShotHelper_Injected");
    sPsOneShotHow = sPsOneShot2 ? "PlayOneShot(clip, volume)" : sPsOneShotIcall && sPsOffCachedPtr >= 0 ? "the engine's PlayOneShotHelper" : sPsOneShot1 ? "PlayOneShot(clip) (no volume)" : "none";
    sPsOffArr[0] = FieldOffset(sPsKsm, "hit_keg_wals");
    sPsOffArr[1] = FieldOffset(sPsKsm, "hit_keg_road");
    sPsOffArr[2] = FieldOffset(sPsKsm, "pin_to_pin_buttom");
    sPsOffEnabled = FieldOffset(sPsKsm, "enabledSound");
    sPsOffReplay = FieldOffset(sPsKsm, "replayMan");
    if (!sPsRelVel || !sPsCollGO) { sPsHook = -1; sPsHookWhy = "no Collision getters"; return; }
    if (!sPsSrcSetVol || !sPsSrcVol) { sPsHook = -1; sPsHookWhy = "no AudioSource volume"; return; }
    void **mp = (void **)m;
    if (!mp[0]) { sPsHook = -1; sPsHookWhy = "no code pointer yet"; return; }
    sKsmOrig = (KsmCollisionFn)mp[0];
    bool virt = mp[1] == mp[0];
    __atomic_store_n(&mp[0], (void *)PsKsmHook, __ATOMIC_RELEASE);
    if (virt) __atomic_store_n(&mp[1], (void *)PsKsmHook, __ATOMIC_RELEASE);
    sPsHook = 1; sPsHookWhy = virt ? "in place (both pointers)" : "in place";
    BFLog("pin sounds: the pins' collisions now come to BowlingPlus first (%s)", sPsHookWhy);
}

// ---- the game's own clips for pin hits
static float PsGetVolume(void *src) {
    Il2CppObject *r = sPsSrcVol ? Invoke(sPsSrcVol, src, nullptr) : nullptr;
    return r ? *(float *)Unbox(r) : 1.0f;
}
static void PsSetVolume(void *src, float v) {
    void *a[] = { &v };
    if (sPsSrcSetVol) Invoke(sPsSrcSetVol, src, a);
}
static void PsSrcAdd(PsSrc *old, int oldN, void *src, int pin, int kind, int level) {
    if (!Alive(src) || sPsSrcN >= (int)(sizeof sPsSrc / sizeof sPsSrc[0])) return;
    for (int i = 0; i < sPsSrcN; i++) if (sPsSrc[i].src == src) return;
    PsSrc e = { src, 1.0f, (int8_t)pin, (int8_t)kind, (int8_t)level, false, false };
    bool known = false;
    for (int i = 0; i < oldN; i++) if (old[i].src == src) { e.orig = old[i].orig; e.down = old[i].down; known = true; break; }
    if (!known) e.orig = PsGetVolume(src);   // (never turned down yet: its own volume)
    sPsSrc[sPsSrcN++] = e;
}

// Which sources: each pin's three hit arrays (soft to hard), the ball's two, and the replay's copies of the ball's
static void PsSourcesFind() {
    static PsSrc old[192];
    int oldN = sPsSrcN;
    memcpy(old, sPsSrc, sizeof(PsSrc) * oldN);
    sPsSrcN = 0;
    static Il2CppObject *ksmType = sPsKsm ? TypeOf(sPsKsm) : nullptr;
    Il2CppArray *k = TurnKegels();
    static const char *const kFields[3] = { "hit_keg_wals", "hit_keg_road", "pin_to_pin_buttom" };
    static const int kKinds[3] = { pa::PIN_WALL, pa::PIN_DECK, pa::PIN_PIN };
    for (size_t p = 0; k && ksmType && p < Len(k) && p < 10; p++) {
        void *ksm = GetComp(Elem(k, p), ksmType);
        for (int f = 0; ksm && f < 3; f++) {
            int off = FieldOffset(sPsKsm, kFields[f]);
            Il2CppArray *arr = off >= 0 ? At<Il2CppArray *>(ksm, off) : nullptr;
            for (size_t j = 0; arr && j < Len(arr); j++) PsSrcAdd(old, oldN, Elem(arr, j), (int)p, kKinds[f], j > 2 ? 2 : (int)j);
        }
    }
    void *rpt = sRPT.get();
    void *ball = rpt && N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    static Il2CppClass *bsm = FindClass("", "BallSoundManager");
    static Il2CppObject *bsmType = bsm ? TypeOf(bsm) : nullptr;
    void *mgr = ball && bsmType ? GetComp(ball, bsmType) : nullptr;
    if (!mgr && bsmType) mgr = FirstAlive(FindAll(bsmType));
    void *clips[16]; int clipN = 0;
    for (const char *field : { "ball_hit_first_kegel", "ball_hit_next_kegel" }) {
        int off = mgr ? FieldOffset(bsm, field) : -1;
        Il2CppArray *arr = off >= 0 ? At<Il2CppArray *>(mgr, off) : nullptr;
        for (size_t j = 0; arr && j < Len(arr); j++) {
            void *src = Elem(arr, j);
            PsSrcAdd(old, oldN, src, -1, pa::BALL_PIN, 2);
            void *clip = Alive(src) && sPsSrcClip ? Invoke(sPsSrcClip, src, nullptr) : nullptr;
            if (clip && clipN < 16) clips[clipN++] = clip;
        }
    }
    static Il2CppClass *bsh = FindClass("", "BallSoundHolder");
    static Il2CppObject *bshType = bsh ? TypeOf(bsh) : nullptr;
    void *holder = ball && bshType ? GetComp(ball, bshType) : nullptr;
    if (!holder && bshType) holder = FirstAlive(FindAll(bshType));
    int offS = bsh ? FieldOffset(bsh, "_sources") : -1;
    Il2CppArray *hs = holder && offS >= 0 ? At<Il2CppArray *>(holder, offS) : nullptr;
    for (size_t j = 0; hs && j < Len(hs); j++) {
        void *src = Elem(hs, j);
        void *clip = Alive(src) && sPsSrcClip ? Invoke(sPsSrcClip, src, nullptr) : nullptr;
        for (int c = 0; clip && c < clipN; c++) if (clip == clips[c]) { PsSrcAdd(old, oldN, src, -1, pa::BALL_PIN, 2); break; }
    }
    // (any that went away while turned down have nothing to put back: they're gone)
}

// Down while ours play, back to their own volume when not
static void PsSourcesTick(bool down) {
    Il2CppArray *k = TurnKegels();
    void *key = k && Len(k) ? Elem(k, 0) : nullptr;
    if (down && (key != sPsSrcKey || sFrame - sPsSrcAt > 300)) { sPsSrcKey = key; sPsSrcAt = sFrame; PsSourcesFind(); }
    int n = 0;
    for (int i = 0; i < sPsSrcN; i++) {
        PsSrc &e = sPsSrc[i];
        if (e.down == down) { n += e.down; continue; }
        if (!Alive(e.src)) { e.down = false; continue; }
        PsSetVolume(e.src, down ? 0.0f : e.orig);
        e.down = down; n += down;
    }
    sPsSrcDown = n;
}

// ---- replays
static void PsReplayLook(void *rm) {
    if (sPsOffData != -1 || !rm) return;
    Il2CppClass *k = ClassOf(rm);
    sPsOffData = FieldOffset(k, "_data");
    sPsOffPlayed = FieldOffset(k, "_isPlayed");
    sPsOffRecorded = FieldOffset(k, "_isRecorded");
    sPsOffCur = FieldOffset(k, "<CurrentFrame>k__BackingField");
    sPsOffPlaySound = FieldOffset(k, "playSound");
    sPsOffCompress = FieldOffset(k, "_compressionRate");
    void *data = sPsOffData >= 0 ? At<void *>(rm, sPsOffData) : nullptr;
    if (data) sPsOffFrames = FieldOffset(ClassOf(data), "_frames");
}

static bool PsSrcPlaying(void *src) { return sPsSrcPlaying && Alive(src) && InvokeBool(sPsSrcPlaying, src, nullptr, false); }

// A replay playing: the last throw's kept hits as it reaches their frames; any other replay, the game's own sound
// events (its turned-down clips starting) as hits of that kind and strength
static void PsReplayTick() {
    void *rm = sPsReplayMan.get();
    if (rm) PsReplayLook(rm);
    bool play = rm && sPsOffPlayed >= 0 && At<bool>(rm, sPsOffPlayed);
    void *recData = PsRecordingData(rm);
    if (recData && !sPsWasRecording) { sPsRecData = recData; sPsRecN = 0; }   // a new throw is being recorded
    sPsWasRecording = recData != nullptr;
    bool sound = !(rm && sPsOffPlaySound >= 0 && !At<bool>(rm, sPsOffPlaySound));
    bool kept = play && sPsRecN > 0 && sPsOffData >= 0 && At<void *>(rm, sPsOffData) == sPsRecData && sPsOffCur >= 0;
    if (kept && sound) {
        int comp = sPsOffCompress >= 0 ? At<int>(rm, sPsOffCompress) : 1;
        if (comp < 1) comp = 1;
        int cur = At<int>(rm, sPsOffCur) * comp;
        if (sPsReplayLast < 0 || cur < sPsReplayLast) sPsReplayLast = cur - 1;   // started or rewound: from here on
        for (int i = 0; i < sPsRecN; i++) {
            const PsReplayHit &k = sPsRec[i];
            if (k.frame <= sPsReplayLast || k.frame > cur) continue;
            if (k.src) { if (sPsReal && PsPlayOneShot(k.src, k.clip, k.scale)) sPsReplayKept++; }
            else if (sPA) { sPA->Push(k.h); sPsReplayKept++; }
        }
        sPsReplayLast = cur;
    } else {
        sPsReplayLast = -1;
    }
    // any other replay (Old wood lanes): watch the game's own (turned-down) clips start
    bool watch = (play || sLoc == LOC_REPLAYER) && !kept && sPsActive;
    if (watch != sPsWatching) {
        sPsWatching = watch;
        for (int i = 0; i < sPsSrcN; i++) sPsSrc[i].was = watch && PsSrcPlaying(sPsSrc[i].src);   // (already playing: not new)
        return;
    }
    if (!watch) return;
    static const float kSpeed[3] = { 1.2f, 2.5f, 4.5f };   // soft / middle / hard
    for (int i = 0; i < sPsSrcN; i++) {
        PsSrc &e = sPsSrc[i];
        bool now = PsSrcPlaying(e.src);
        if (now && !e.was) {
            pa::Hit h;
            h.kind = (uint8_t)e.kind;
            h.pin = (int8_t)(e.pin >= 0 ? e.pin : 0);
            h.speed = e.kind == pa::BALL_PIN ? 5.0f : kSpeed[e.level];
            h.pan = e.kind == pa::PIN_WALL ? (pa::kPinX[h.pin] < 0 ? -1.0f : 1.0f) : pa::kPinX[h.pin] / 1.6f;
            sPA->Push(h);
            sPsReplayWatched++;
        }
        e.was = now;
    }
}

// The menu's settings into the engine; the game's own sound switch (off: silent) and being at a lane count too
static void PsParamsTick() {
    static int last[5] = { -9, -9, -9, -9, -9 };
    static int gameSound = -1;           // G_SOUNDS: 0 off (the game's own sound switch); -1 not read yet
    if (sFrame % 30 == 0 && sMode >= 0) gameSound = GameSettingGet(0);   // (twice a second; only in a mode: it's per mode)
    int now[5] = { gBF.pinSound * 4 + gBF.ballPit, (int)(gBF.pinSoundVol * 100), (int)(gBF.pinSoundRoom * 100), (int)(gBF.pinSoundLanes * 100), gameSound * 2 + (sLoc >= 0) };
    if (!memcmp(now, last, sizeof now)) return;
    memcpy(last, now, sizeof now);
    pa::Params p;
    p.preset = BPPinSoundEnginePreset(gBF.pinSound);   // (Real pins and the game's own: Bowling center's room for the ball and other lanes)
    p.volume = gameSound == 0 ? 0.0f : gBF.pinSoundVol;
    p.roomMul = gBF.pinSoundRoom;
    p.lanesMul = gBF.pinSoundLanes;
    p.lanesOn = sLoc >= 0 && gBF.pinSound > 0;   // (only the ball's thud with the game's own pins)
    sPA->SetParams(p);
}

// ---- the ball into the pit: the game's own sounds there, turned down unless "the game's"
// (BallSoundManager.ball_hit_table / ball_hit_wall, and the replay's copies of them in BallSoundHolder)
struct PsPitSrc { void *src; float orig; bool down; };
static PsPitSrc sPsPit[8];
static int sPsPitN = 0, sPsPitAt = -1000, sPsPitDown = 0;
static void PsPitFind() {
    if (!sPsBsm) sPsBsm = FindClass("", "BallSoundManager");
    static Il2CppObject *bsmType = sPsBsm ? TypeOf(sPsBsm) : nullptr;
    void *rpt = sRPT.get();
    void *ball = rpt && N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    void *mgr = ball && bsmType ? GetComp(ball, bsmType) : nullptr;
    if (!mgr && bsmType) mgr = FirstAlive(FindAll(bsmType));
    void *srcs[8]; int n = 0; void *clips[4]; int cn = 0;
    for (const char *f : { "ball_hit_table", "ball_hit_wall" }) {
        int off = mgr ? FieldOffset(sPsBsm, f) : -1;
        void *s = off >= 0 ? At<void *>(mgr, off) : nullptr;
        if (!Alive(s)) continue;
        srcs[n++] = s;
        void *c = sPsSrcClip ? Invoke(sPsSrcClip, s, nullptr) : nullptr;
        if (c) clips[cn++] = c;
    }
    static Il2CppClass *bsh = FindClass("", "BallSoundHolder");
    static Il2CppObject *bshType = bsh ? TypeOf(bsh) : nullptr;
    void *holder = ball && bshType ? GetComp(ball, bshType) : nullptr;
    if (!holder && bshType) holder = FirstAlive(FindAll(bshType));
    int offS = bsh ? FieldOffset(bsh, "_sources") : -1;
    Il2CppArray *hs = holder && offS >= 0 ? At<Il2CppArray *>(holder, offS) : nullptr;
    for (size_t j = 0; hs && j < Len(hs) && n < 8; j++) {
        void *s = Elem(hs, j);
        void *c = Alive(s) && sPsSrcClip ? Invoke(sPsSrcClip, s, nullptr) : nullptr;
        for (int k = 0; c && k < cn; k++) if (c == clips[k]) { srcs[n++] = s; break; }
    }
    PsPitSrc old[8]; int oldN = sPsPitN; memcpy(old, sPsPit, sizeof old);
    sPsPitN = 0;
    for (int i = 0; i < n; i++) {
        PsPitSrc e = { srcs[i], 1.0f, false };
        bool known = false;
        for (int k = 0; k < oldN; k++) if (old[k].src == srcs[i]) { e = old[k]; known = true; break; }
        if (!known) e.orig = PsGetVolume(srcs[i]);
        sPsPit[sPsPitN++] = e;
    }
}
static void PsPitTick(bool down) {
    if (down && sFrame - sPsPitAt > 300) { sPsPitAt = sFrame; PsPitFind(); }
    int n = 0;
    for (int i = 0; i < sPsPitN; i++) {
        PsPitSrc &e = sPsPit[i];
        if (e.down != down && Alive(e.src)) { PsSetVolume(e.src, down ? 0.0f : e.orig); e.down = down; }
        n += e.down;
    }
    sPsPitDown = n;
}

// Which of the ball's own sounds the game plays, and where the ball is then (Copy debug info: to tell which one is
// the "riser" at the back of the deck)
static const char *const kPsBallSnd[6] = { "ball_hit_table", "ball_hit_wall", "ball_hit_wall_borders", "ball_hit_gutters", "fall_on_approuch", "ball_roll_gutters" };
static int sPsBallSndN[6];
static bool sPsBallSndWas[6];
static char sPsBallSndLast[160] = "";
static void PsBallSoundsTick() {
    if (!sPsBsm) sPsBsm = FindClass("", "BallSoundManager");
    static Il2CppObject *bsmType = sPsBsm ? TypeOf(sPsBsm) : nullptr;
    static int offs[6] = { -2 };
    if (offs[0] == -2) for (int i = 0; i < 6; i++) offs[i] = sPsBsm ? FieldOffset(sPsBsm, kPsBallSnd[i]) : -1;
    void *rpt = sRPT.get();
    void *ball = rpt && N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    void *mgr = ball && bsmType ? GetComp(ball, bsmType) : nullptr;
    if (!mgr) return;
    for (int i = 0; i < 6; i++) {
        bool now = offs[i] >= 0 && PsSrcPlaying(At<void *>(mgr, offs[i]));
        if (now && !sPsBallSndWas[i]) {
            sPsBallSndN[i]++;
            Vec3 bp; float down = 0;
            if (sPsLayout && N.GO_getTransform && PsVec3(sPsTrPos, Invoke(N.GO_getTransform, ball, nullptr), &bp)) down = V3Dot(V3Sub(bp, sPsHead), sPsDown);
            char add[48]; snprintf(add, sizeof add, "%s @%.1f m; ", kPsBallSnd[i] + 9, down);   // (without "ball_hit_")
            size_t l = strlen(sPsBallSndLast), a = strlen(add);
            if (l + a >= sizeof sPsBallSndLast) { memmove(sPsBallSndLast, sPsBallSndLast + a, l - a + 1); l -= a; }
            memcpy(sPsBallSndLast + l, add, a + 1);
        }
        sPsBallSndWas[i] = now;
    }
}

static void PinSoundsTick() {
    bool on = gBF.pinSound > 0, synth = BPPinSoundSynth(gBF.pinSound), real = gBF.pinSound == BP_PACK_REAL;
    bool ballOurs = gBF.ballPit == BP_BALLPIT_OURS;
    bool engine = on || ballOurs;   // (Real pins: the engine for other lanes and the ball's thud)
    if (engine && !sPA) sPA = new pa::Engine();
    if (sPA) PsParamsTick();
    if (on || ballOurs) PsHookTry();
    if (real || ballOurs) PsBallHookTry();
    if (engine) BFAudioOutStart(); else BFAudioOutStop();
    bool audio = BFAudioOutRunning() || sPsTest;
    sPsActive = synth && sPsHook == 1 && audio;   // (no audio out: the game's own sounds, as before)
    sPsReal = real && sPsHook == 1;                // (the game's own players: no audio out needed)
    sPsBallOurs = ballOurs && sPsBallHook == 1 && audio;
    if (!sSettled) return;
    if (sPsActive || sPsSrcDown) PsSourcesTick(sPsActive);
    bool pitDown = gBF.ballPit == BP_BALLPIT_OFF || sPsBallOurs;   // (BowlingPlus's but no audio: the game's plays)
    if (pitDown || sPsPitDown) PsPitTick(pitDown);
    if (on || gBF.ballPit != BP_BALLPIT_GAME) PsBallSoundsTick();
    if (!sPsActive) sPsWatching = false;
    if (!sPsActive && !sPsReal && !sPsBallOurs) return;
    PsLayoutTick();
    PsReplayTick();
}

// The platform's audio output renders here (its own audio thread)
void BFPinSoundsRender(float *left, float *right, int frames, int rate) {
    pa::Engine *e = sPA;
    if (!e || rate <= 0) { memset(left, 0, frames * sizeof(float)); memset(right, 0, frames * sizeof(float)); return; }
    if (rate != sPAInitRate) { e->Init((float)rate); sPAInitRate = rate; }
    e->Render(left, right, frames);
}

void BFPinSoundsTest(bool on) { sPsTest = on; }   // the emulator trial (TestBridge "soundTest 1")
void BFPinSoundsKnock(void) { sPsKnockWant = true; }   // ...and "soundKnock": the head pin pushed down the lane

static void PsKnockTick() {
    if (!sPsKnockWant) return;
    sPsKnockWant = false;
    // the head pin down the lane into the others, the 7 pin out to the left wall, the 10 pin back into the pit
    Il2CppArray *k = TurnKegels();
    if (!k || Len(k) < 10 || !N.tRigidbody || !N.RB_setVel || !sPsLayout) { sPsKnock = "no pins or layout"; return; }
    struct { int pin; Vec3 dir; } pushes[3] = { { 0, sPsDown }, { 6, V3Scale(sPsAcross, -1) }, { 9, sPsDown } };
    int done = 0;
    for (auto &p : pushes) {
        void *rb = GetComp(Elem(k, p.pin), N.tRigidbody);
        if (!rb || (N.RB_isKinematic && InvokeBool(N.RB_isKinematic, rb, nullptr, false))) continue;
        Vec3 v = V3Scale(p.dir, 3.0f);
        v.z += 0.5f;
        void *a[] = { &v };
        Invoke(N.RB_setVel, rb, a);
        done++;
    }
    sPsKnock = done == 3 ? "pushed 3" : done ? "pushed some (others kinematic)" : "all kinematic";
}

// "Hear a strike" in the menu: a made-up strike through the engine
void BFPinSoundsDemo(void) { sPsDemoWant = true; }   // (any thread; played from the game's tick)

// Real pins' "Hear a strike": the same made-up strike, as the game's recordings on the lane's own pins (at a lane)
static bool sPsDemoReal = false;
static void *PsPinKsm(int pin) {
    static Il2CppObject *ksmType = nullptr;
    if (!ksmType && sPsKsm) ksmType = TypeOf(sPsKsm);
    Il2CppArray *k = TurnKegels();
    return k && ksmType && pin >= 0 && pin < (int)Len(k) ? GetComp(Elem(k, pin), ksmType) : nullptr;
}
static void PsDemoRealHit(const pa::Hit &h, bool firstBall) {
    float scale; int lvl;
    if (h.kind == pa::BALL_PIN) {
        static Il2CppObject *bsmType = nullptr;
        if (!bsmType && sPsBsm) bsmType = TypeOf(sPsBsm);
        void *rpt = sRPT.get();
        void *ball = rpt && N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
        void *mgr = ball && bsmType ? GetComp(ball, bsmType) : nullptr;
        if (!mgr && bsmType) mgr = FirstAlive(FindAll(bsmType));
        lvl = PsRealLevel(h.speed, true, &scale);
        if (mgr) PsRealPlay(mgr, sPsOffBallArr[firstBall ? 0 : 1], lvl, scale, true);
        return;
    }
    int arr = PsRealArray(h.kind);
    void *ksm = arr >= 0 ? PsPinKsm(h.pin) : nullptr;
    lvl = PsRealLevel(h.speed, false, &scale);
    if (ksm) PsRealPlay(ksm, sPsOffArr[arr], lvl, scale, false);
}
static bool PsDemoRealReady() { return sPsReal && sPsOffArr[2] >= 0 && PsPinKsm(0) && sLoc >= 0; }

static void PinSoundsDemoTick() {
    // (the sound may be starting up again, e.g. just back in the app: the strike waits for it, up to 3 s)
    static double askedAt = 0;
    static int ballHits = 0;
    if (sPsDemoWant) { sPsDemoWant = false; askedAt = BFNow(); sPsDemoAsked = true; }
    bool real = gBF.pinSound == BP_PACK_REAL;
    bool ready = real ? PsDemoRealReady() : (BFAudioOutRunning() || sPsTest) && sPA && gBF.pinSound > 0;
    if (sPsDemoAsked && ready) {
        sPsDemoAsked = false;
        static pa::Scripted s[128];
        sPsDemoN = pa::MakeStrike(s, 128, (uint32_t)(sFrame * 2654435761u) | 1);
        sPsDemoAt = BFNow(); sPsDemoNext = 0; sPsDemo = s; sPsDemos++; sPsDemoReal = real; ballHits = 0;
    } else if (sPsDemoAsked && (BFNow() - askedAt > 3 || gBF.pinSound <= 0)) {
        sPsDemoAsked = false; sPsDemoMissed++;
    }
    PsKnockTick();
    if (!sPsDemo || (!sPsDemoReal && !sPA)) return;
    double t = BFNow() - sPsDemoAt;
    while (sPsDemoNext < sPsDemoN && sPsDemo[sPsDemoNext].t <= t) {
        const pa::Hit &h = sPsDemo[sPsDemoNext++].h;
        if (sPsDemoReal) PsDemoRealHit(h, h.kind == pa::BALL_PIN && ballHits++ == 0);
        else sPA->Push(h);
    }
    if (sPsDemoNext >= sPsDemoN) sPsDemo = nullptr;
}

// The menu's line under the sound pack
Str BFPinSoundsStatus(void) {
    if (gBF.pinSound <= 0) return "The game's own pin sounds, as it always played them.";
    if (sPsHook < 0) return Fmt("Couldn't take over the pin sounds (%s): the game's own play.", sPsHookWhy);
    if (sPsHook == 0) return "Ready: takes over when the game has loaded.";
    if (gBF.pinSound == BP_PACK_REAL) {
        if (!strcmp(sPsOneShotHow, "none")) return "This game can't play extra recordings: the game's own play.";
        return Fmt("On: the game's recordings, %d hits it played and %d it would have dropped.", sPsRealGame + sPsRealBallGame, sPsRealExtra + sPsRealBallExtra);
    }
    if (!BFAudioOutRunning()) return "Starting the sound… (the game's own play until then)";
    int hits = 0;
    for (int i = 0; i < pa::KINDS; i++) hits += sPsHits[i];
    return Fmt("On: %d pin hits so far.", hits);
}

Str BFPinSoundsLine(void) {
    static const char *kNames[pa::KINDS] = { "pin-pin", "deck", "wall", "table", "ball-pin", "pit", "back", "ball-pit", "ball-back" };
    Str ballSnd;
    for (int i = 0; i < 6; i++) ballSnd += Fmt("%s%s %d", i ? ", " : "", kPsBallSnd[i] + (strncmp(kPsBallSnd[i], "ball_hit_", 9) ? 0 : 9), sPsBallSndN[i]);
    Str hits, where, recent;
    for (int i = 0; i < pa::KINDS; i++) hits += Fmt("%s%s %d", i ? ", " : "", kNames[i], sPsHits[i]);
    for (int i = 0; i < pa::KINDS; i++)
        if (sPsWhereN[i]) where += Fmt("%s%s %.2f/%.2f/%.2f", where.empty() ? "" : ", ", kNames[i], sPsWhere[i][0] / sPsWhereN[i],
                                       sPsWhere[i][1] / sPsWhereN[i], sPsWhere[i][2] / sPsWhereN[i]);
    for (int i = sPsRecentN > 8 ? sPsRecentN - 8 : 0; i < sPsRecentN; i++) {
        const PsRecent &r = sPsRecent[i % 8];
        recent += Fmt("%s%s p%d %.1f @%.2f/%.2f/%.2f", recent.empty() ? "" : "; ", kNames[r.kind], r.pin + 1, r.speed, r.down, r.across, r.up);
    }
    const char *pack = BP_PINSOUND_NAMES[gBF.pinSound >= 0 && gBF.pinSound <= BP_PINSOUND_PACKS ? gBF.pinSound : 0];
    Str engine = !sPA ? Str("off") : sPAInitRate ? Fmt("%d Hz, queued %u played %u dropped %u, peak %.2f, awake %d", sPAInitRate, sPA->qHead.load(),
                                                       sPA->played.load(), sPA->dropped.load(), sPA->peak, sPA->Awake())
                                                 : Str("made, no audio yet");
    return Fmt("pin sounds: %s (tones %d) vol %.2f room %.2f lanes %.2f, ball into the pit %s | real: game played %d + ball %d, ours %d + ball %d, capped %d, "
               "via %s, fails %d | ball hook %s (%d calls), pit thuds %d, backstop %d, game's pit clips down %d of %d | ball's own sounds: %s; last %s | active %d%s, hook %s (%d calls)%s%s | ours %d: %s | quiet %d, repeats %d, in the machine %d, racking %d, not a pin %d, unknown %d%s%s | "
               "top speed %.1f m/s, impulse %.2f N s, height raw %.2f..%.2f | layout %d | where (down/across/up m) %s | last hits %s | game clips down %d of %d | hear a strike %d (no sound to play it %d) | replay kept %d (lost %d), played kept %d, from the game's %d | "
               "engine %s | %s",
               pack, pa::kVoicing, gBF.pinSoundVol, gBF.pinSoundRoom, gBF.pinSoundLanes, BP_BALLPIT_NAMES[gBF.ballPit >= 0 && gBF.ballPit <= 2 ? gBF.ballPit : 2],
               sPsRealGame, sPsRealBallGame, sPsRealExtra, sPsRealBallExtra, sPsRealCapped, sPsOneShotHow, sPsOneShotFails, sPsBallHookWhy, sPsBallCalls,
               sPsBallPit, sPsBallBack, sPsPitDown, sPsPitN, ballSnd, *sPsBallSndLast ? sPsBallSndLast : "-", sPsActive, sPsTest ? " (test)" : "", sPsHookWhy, sPsHookCalls, *sPsKnock ? ", knock " : "", sPsKnock, sPsCalls, hits, sPsQuiet, sPsRepeats, sPsMachine, sPsSkippedRack, sPsNoPin,
               sPsUnknown, sPsUnknown ? " last " : "", sPsUnknown ? sPsUnknownTag : "", sPsMaxSpeed, sPsMaxImpulse, sPsHMin < 9 ? sPsHMin : 0.0f, sPsHMax > -9 ? sPsHMax : 0.0f,
               sPsLayout, where.empty() ? "-" : where.c_str(), recent.empty() ? "-" : recent.c_str(), sPsSrcDown, sPsSrcN, sPsDemos, sPsDemoMissed, sPsRecN, sPsRecLost, sPsReplayKept, sPsReplayWatched, engine, BFAudioOutLine());
}
