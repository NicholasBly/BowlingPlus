// BowlingPlus's pin sounds, made as they play (modal synthesis). Plain C++, shared by iOS and Android, checked on a
// computer (tools/tests/pinaudio). The game side hands over each hit (pin on pin, pin on the deck, the side walls, the
// pinsetter's table, the pit, the back curtain, ball on pin) with its speed, impulse, where on the pin and where across
// the lane; this rings that pin's own vibration modes, rings the surface it hit (each with its own modes), adds the
// short knock of the contact, the room's echo, and, if asked, other lanes in the distance. The tones and how long
// they ring are matched to the game's own recordings of real pins (Surlyn over maple; measured, never copied:
// tools/dev/audio_report.py and sound_report.py): a pin rings at about 1.1 kHz with a cluster from 850 Hz to 1.17 kHz
// over a body at 250 Hz-1 kHz, and its Surlyn coat soaks up nearly everything above 2 kHz. The game thread only queues hits (Push); one audio thread renders
// (Render). No memory is allocated while rendering.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <atomic>
#include <initializer_list>

namespace pa {

// ---- what happened -------------------------------------------------------------------------------------------------
enum Kind { PIN_PIN, PIN_DECK, PIN_WALL, PIN_TABLE, BALL_PIN, PIN_PIT, PIN_BACK, BALL_PIT, BALL_BACK, KINDS };

// What a pin hit, and where (metres from the head pin's base: down the lane, across, up), -> the sound to play, or -1
// for none. The game's surfaces (seen in the emulator and on an iPhone, 1.8.2): "Road" is the lane and the pin deck,
// "Table" the pit's floor, "Wall" the kickbacks beside the deck and the pit's walls behind it; "Gutter" counts as Road.
// Pins also keep colliding inside the pinsetter, out of sight: on the pit's belt (4-6 m back), in the elevator (15 m
// back, a metre down) and up in the machine (3-7 m up): those make no sound. Without the lane's layout yet, every hit
// plays by its surface.
enum Surface { SURF_PIN, SURF_BALL, SURF_ROAD, SURF_TABLE, SURF_WALL };
static inline int Place(int surface, bool layout, float down, float across, float up) {
    if (layout && (down > 2.6f || up > 0.8f || up < -0.8f || across > 1.3f || across < -1.3f)) return -1;
    switch (surface) {
        case SURF_PIN: return PIN_PIN;
        case SURF_BALL: return BALL_PIN;
        case SURF_ROAD: return layout && up < -0.12f ? PIN_PIT : PIN_DECK;
        case SURF_TABLE: return PIN_PIT;
        case SURF_WALL: return !layout || down < 1.1f ? PIN_WALL : PIN_BACK;
    }
    return -1;
}

struct Hit {
    uint8_t kind = PIN_PIN;
    int8_t pin = 0, other = -1;   // 0..9 (other: the second pin of a pin-on-pin hit)
    float speed = 0;              // m/s, the two bodies' speed toward each other
    float impulse = 0;            // N s (0: worked out from the speed)
    float height = -1;            // where on the pin, 0 base .. 1 head (-1: not known)
    float pan = 0;                // -1 left .. 1 right across the lane
};

// ---- the sound packs -----------------------------------------------------------------------------------------------
struct Preset {
    const char *id, *name;
    float gain;       // overall level
    float pinDecay;   // x how long the pins ring
    float bright;     // contact sharpness: shorter contacts reach the higher modes
    float click;      // the plastic coat's click
    float deck, wall, table, ball;   // each surface's level (ball: the ball-on-pin knock)
    float room;       // how much room echo
    float roomSize;   // the room's echo time (s)
    float predelay;   // before the echo starts (s)
    float width;      // stereo spread 0..1
    float punch;      // compression, like a TV mix 0..1
    float lanes;      // other lanes in the distance 0..1
    float air;        // the building's air noise 0..1
    float tone;       // -1 warm .. 1 bright
};

static const Preset kPresets[] = {
    //  id       name              gain  decay bright click deck  wall  table ball  room  size  pre    width punch lanes air   tone
    { "tv",    "TV broadcast",    1.00f, 1.00f, 1.15f, 1.00f, 0.85f, 1.00f, 0.55f, 1.00f, 0.22f, 1.10f, 0.020f, 0.75f, 0.70f, 0.30f, 0.12f, 0.20f },
    { "house", "Bowling center",  0.95f, 1.10f, 1.00f, 0.80f, 1.00f, 1.05f, 0.70f, 1.00f, 0.48f, 1.90f, 0.045f, 0.35f, 0.30f, 0.65f, 0.30f, 0.00f },
    { "wood",  "Old wood lanes",  0.95f, 1.40f, 0.85f, 0.60f, 1.40f, 1.25f, 0.60f, 1.10f, 0.38f, 1.60f, 0.040f, 0.40f, 0.25f, 0.30f, 0.20f, -0.35f },
    { "dry",   "Close and dry",   0.90f, 0.90f, 1.05f, 0.90f, 0.80f, 0.90f, 0.50f, 1.00f, 0.06f, 0.60f, 0.010f, 0.50f, 0.15f, 0.00f, 0.00f, 0.05f },
};
static const int kPresetCount = (int)(sizeof kPresets / sizeof kPresets[0]);

// What the menu sets (volume, echo and other lanes scale the pack's own)
struct Params {
    int preset = 0;
    float volume = 1.0f;   // 0..1.5
    float roomMul = 1.0f;  // 0..2
    float lanesMul = 1.0f; // 0..2
    bool lanesOn = true;   // other lanes only while you're at a lane
};

// ---- a pin's vibration. 1.8.2 had a bare maple beam's modes (tools/dev/pinmodes.py: 1.6, 5.7, 6.8, 12.4 kHz, each
// bending mode a near pair): a real pin's Surlyn coat and hollow core bring them down and damp the high ones away, so
// those sounded like a struck metal rod, and the pairs beat like a rattle. These follow the game's recorded pins
// (pin_to_pin_*, ball_to_pin_*): the ring at ~1.1 kHz with its neighbours, a body at 300-900 Hz, a faint, short
// overtone; no two closer than 35 Hz. Shapes: how much a hit at each height moves that mode.
struct ModeDef { float f, weight, t60; int shape; };   // shape: 0 bend1, 1 bend2, 2 bend3, 3 lengthwise, 4 flat, 5 the ring
// Tones 3 move the ring up a little, to a TV broadcast's strike (1215 and 1265 Hz, with 1176 and 1099 Hz; the game's
// recordings ring at 1.07-1.12 kHz), with the broadcast's 400-900 Hz body under it.
static const int kVoicing = 3;   // which set of tones (Copy debug info): 1 a maple beam's, 2 the game's recorded pins', 3 a broadcast's
static const ModeDef kPinModes[] = {
    { 1215, 1.00f, 0.30f, 5 }, { 1265, 0.85f, 0.28f, 5 }, { 1176, 0.55f, 0.26f, 5 }, { 1099, 0.50f, 0.24f, 1 },
    { 884, 0.40f, 0.20f, 4 }, { 700, 0.30f, 0.24f, 4 }, { 570, 0.22f, 0.24f, 4 }, { 400, 0.18f, 0.16f, 4 },
};
static const int kPinModeCount = 8;
// mode shape at heights 0, 2, 4.5, 7, 10, 13.5 in (of 15)
static const float kShapeH[6] = { 0.0f, 0.133f, 0.30f, 0.467f, 0.667f, 0.90f };
static const float kShape[3][6] = {
    { 0.41f, 0.20f, 0.04f, 0.27f, 0.35f, 0.53f },
    { 0.48f, 0.14f, 0.14f, 0.16f, 0.57f, 0.10f },
    { 0.95f, 0.07f, 0.27f, 0.19f, 0.33f, 0.04f },
};
static inline float ShapeAt(int s, float h);
static inline float ShapeAt(int s, float h) {
    if (s == 4) return 0.6f;
    if (s == 5) return 0.6f + 0.4f * ShapeAt(0, h) / 0.53f;   // the ring: strongest from the head, weaker from the belly
    if (s == 3) return 0.3f + 0.7f * fabsf(2 * h - 1);        // lengthwise: strongest hit on an end
    if (h <= 0) return kShape[s][0];
    for (int i = 1; i < 6; i++)
        if (h <= kShapeH[i]) { float t = (h - kShapeH[i - 1]) / (kShapeH[i] - kShapeH[i - 1]); return kShape[s][i - 1] + t * (kShape[s][i] - kShape[s][i - 1]); }
    return kShape[s][5];
}

// The surfaces, from the game's recordings too: the pin deck (pin_fall_*: 150-550 Hz), the kickbacks and back
// (pin_to_side_and_back_*: 75-450 Hz), the ball's own shell (ball_to_pin_*: 490-640 Hz), the pinsetter's metal table
// (tones 3: up a little, toward the broadcast's thuds at 290-650 Hz)
static const ModeDef kDeckModes[] = { { 211, 0.2f, 0.26f, 4 }, { 290, 0.5f, 0.24f, 4 }, { 330, 0.7f, 0.22f, 4 }, { 365, 0.8f, 0.20f, 4 },
                                      { 455, 0.7f, 0.18f, 4 }, { 520, 0.6f, 0.16f, 4 }, { 600, 0.5f, 0.14f, 4 } };
static const ModeDef kWallModes[] = { { 75, 0.1f, 0.25f, 4 }, { 111, 0.12f, 0.25f, 4 }, { 174, 0.3f, 0.24f, 4 }, { 200, 0.35f, 0.24f, 4 },
                                      { 256, 0.6f, 0.22f, 4 }, { 302, 0.8f, 0.20f, 4 }, { 347, 0.7f, 0.18f, 4 }, { 446, 0.6f, 0.15f, 4 } };
// The ball dropping off the deck into the pit (a heavy wooden floor under a belt) and hitting the backstop (a padded
// cushion): deep, short thuds; the game's ball_hits_table / ball_hits_wall sit at 80-270 Hz
static const ModeDef kPitFloorModes[] = { { 62, 0.8f, 0.16f, 4 }, { 88, 1.0f, 0.14f, 4 }, { 124, 0.9f, 0.12f, 4 }, { 170, 0.7f, 0.10f, 4 }, { 240, 0.5f, 0.08f, 4 } };
static const ModeDef kCushionModes[] = { { 48, 0.7f, 0.20f, 4 }, { 70, 1.0f, 0.17f, 4 }, { 96, 0.9f, 0.14f, 4 }, { 132, 0.7f, 0.11f, 4 }, { 180, 0.5f, 0.09f, 4 } };
static const ModeDef kBallModes[] = { { 490, 0.8f, 0.20f, 4 }, { 535, 0.8f, 0.18f, 4 }, { 580, 1.0f, 0.18f, 4 }, { 640, 1.0f, 0.16f, 4 } };
static const ModeDef kTableModes[] = { { 412, 0.8f, 0.50f, 4 }, { 827, 1.0f, 0.42f, 4 }, { 1366, 0.7f, 0.35f, 4 }, { 2081, 0.5f, 0.28f, 4 },
                                       { 2894, 0.35f, 0.22f, 4 }, { 3810, 0.25f, 0.17f, 4 } };

// ---- building blocks -----------------------------------------------------------------------------------------------
struct Rng {
    uint32_t s = 0x12345678u;
    inline uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float Uni() { return (Next() >> 8) * (1.0f / 16777216.0f); }          // 0..1
    inline float Bi() { return Uni() * 2 - 1; }                                    // -1..1
};

// A two-pole resonator: one vibration mode
struct Mode {
    float a1 = 0, a2 = 0, b = 0, y1 = 0, y2 = 0, gain = 0, f = 0, t60 = 0;
    void Set(float freq, float t60s, float fs) {
        f = freq; t60 = t60s;
        if (freq >= 0.45f * fs) { a1 = a2 = b = 0; return; }   // above what this sample rate can carry
        float w = 2 * (float)M_PI * freq / fs, r = expf(-6.9078f / (t60s * fs));
        a1 = 2 * r * cosf(w); a2 = r * r; b = sinf(w);           // a unit impulse rings at about amplitude 1
    }
    inline float Tick(float x) { float y = a1 * y1 - a2 * y2 + b * x; y2 = y1; y1 = y; return y; }
};

// A body that rings: its modes, set going by a hit, a pan, and a sleep when quiet. A hit is a short force pulse
// (a half-sine `dur` long carrying the impulse): each mode starts at the impulse x the hit position's weight x the
// pulse's spectrum at that mode's frequency (a longer, softer contact reaches fewer high modes).
static const int kMaxModes = 8;
static inline float PulseSpectrum(float f, float dur) { float x = f * dur / 0.6f; return 1.0f / sqrtf(1 + x * x * x * x); }
struct Body {
    Mode m[kMaxModes];
    float wt[kMaxModes] = {};   // a surface's modes' own weights (its table's)
    int n = 0;
    float pan = 0;
    float energy = 0; bool awake = false;
    void Clear() { for (int i = 0; i < n; i++) m[i].y1 = m[i].y2 = 0; awake = false; energy = 0; }
    void Strike(float impulse, float dur, const float *weights) {
        for (int i = 0; i < n; i++) m[i].y1 += m[i].b * impulse * weights[i] * PulseSpectrum(m[i].f, dur);
        awake = true; energy += 1;
    }
    inline float Tick() {
        float y = 0;
        for (int i = 0; i < n; i++) y += m[i].Tick(0);
        energy = 0.999f * energy + fabsf(y);
        return y;
    }
    void MaybeSleep() { if (awake && energy < 1e-4f) Clear(); }
};

// A noise burst: the coat's click, the deck's slap, a soft thud. Band-passed noise with a fast decay.
struct Burst {
    bool on = false; float amp = 0, decay = 0, pan = 0; int far = 0;
    float b0 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0, lp = 0, lpk = 1;
    void Start(float a, float fc, float q, float tau, float fs, float lowpass, float p, int isFar) {
        on = true; amp = a; pan = p; far = isFar;
        decay = expf(-1.0f / (tau * fs));
        float w = 2 * (float)M_PI * fc / fs, alpha = sinf(w) / (2 * q), a0 = 1 + alpha;
        b0 = alpha / a0; a1 = -2 * cosf(w) / a0; a2 = (1 - alpha) / a0; z1 = z2 = 0;
        lpk = lowpass > 0 ? 1 - expf(-2 * (float)M_PI * lowpass / fs) : 1; lp = 0;
    }
    inline float Tick(Rng &r) {
        float x = r.Bi() * amp;
        float y = b0 * x + z1; z1 = -a1 * y + z2; z2 = -a2 * y - b0 * x;   // band-pass (b1 = 0, b2 = -b0)
        lp += lpk * (y - lp);
        amp *= decay; if (amp < 1e-5f) on = false;
        return lp;
    }
};

// The room: a feedback delay network (8 lines), the echo time set from the room size, highs dying first
struct Reverb {
    static const int kLines = 8, kMax = 16384, kPre = 8192;
    float buf[kLines][kMax]; int len[kLines] = {}, pos[kLines] = {};
    float g[kLines] = {}, lp[kLines] = {}, damp = 0.3f;
    float pre[kPre]; int preLen = 1, prePos = 0;
    float fs = 48000, size = -1, preSec = -1;
    void Setup(float sampleRate, float rt60, float predelay) {
        if (sampleRate == fs && rt60 == size && predelay == preSec) return;
        fs = sampleRate; size = rt60; preSec = predelay;
        static const float ms[kLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.1f, 59.3f, 67.3f, 79.9f };
        float scale = sqrtf(rt60 / 1.5f); if (scale < 0.6f) scale = 0.6f; if (scale > 1.4f) scale = 1.4f;
        for (int i = 0; i < kLines; i++) {
            int l = (int)(ms[i] * scale * 0.001f * fs); if (l >= kMax) l = kMax - 1; if (l < 16) l = 16;
            len[i] = l; if (pos[i] >= l) pos[i] = 0;
            g[i] = powf(10.0f, -3.0f * (l / fs) / rt60);
        }
        preLen = (int)(predelay * fs); if (preLen < 1) preLen = 1; if (preLen >= kPre) preLen = kPre - 1;
        damp = 0.25f + 0.1f * (rt60 > 1.5f);
    }
    void Clear() { memset(buf, 0, sizeof buf); memset(pre, 0, sizeof pre); memset(lp, 0, sizeof lp); }
    inline void Tick(float in, float &outL, float &outR) {
        pre[prePos] = in; int rp = prePos - preLen; if (rp < 0) rp += kPre; float x = pre[rp]; prePos = (prePos + 1) % kPre;
        float o[kLines], sum = 0;
        for (int i = 0; i < kLines; i++) { o[i] = buf[i][pos[i]]; sum += o[i]; }
        float h = sum * (2.0f / kLines);
        outL = (o[0] + o[2] + o[4] + o[6]) * 0.35f; outR = (o[1] + o[3] + o[5] + o[7]) * 0.35f;
        for (int i = 0; i < kLines; i++) {
            float v = (o[i] - h) * g[i];
            lp[i] += (1 - damp) * (v - lp[i]);                 // highs die first
            buf[i][pos[i]] = lp[i] + ((i & 1) ? -x : x) * 0.5f;
            if (++pos[i] >= len[i]) pos[i] = 0;
        }
    }
};

// ---- the engine ----------------------------------------------------------------------------------------------------
struct Set {           // one lane's bodies: the near lane (yours), or a lane in the distance
    Body pins[10], deck, wall[2], table, ball, pitFloor, cushion;
};

struct Engine {
    float fs = 48000;
    Set near, far;
    static const int kBursts = 96;
    Burst bursts[kBursts];
    Reverb rev;
    Rng rng;
    // the queue: game thread -> audio thread (one writer, one reader)
    static const int kQueue = 512;
    Hit queue[kQueue];
    std::atomic<uint32_t> qHead{0}, qTail{0};
    std::atomic<uint32_t> dropped{0}, played{0};
    // settings: the game thread writes `pending` and bumps `pendingVer`; the audio thread copies at a block start
    Params pending, cur;
    std::atomic<uint32_t> pendingVer{0}; uint32_t curVer = 0;
    // other lanes: hits waiting for their moment, a ball rolling, the next one's time
    struct Timed { double at; Hit h; };
    static const int kTimed = 96;
    Timed timed[kTimed]; int timedCount = 0;
    double now = 0, nextLane = 6;
    float rollAmp = 0, rollTarget = 0, rollLp = 0, rollLp2 = 0; double rollUntil = 0;
    // the mix
    float airL = 0, airR = 0, toneLpL = 0, toneLpR = 0;
    float compEnv = 0, limEnv = 0, farLp[4] = {};
    int sleepTick = 0;
    float peak = 0;   // the loudest sample out since the last look (Copy debug info)

    void Init(float sampleRate) {
        fs = sampleRate;
        for (Set *s : { &near, &far }) {
            for (int p = 0; p < 10; p++) {
                Body &b = s->pins[p]; b.n = kPinModeCount;
                float detune = 1 + 0.03f * ((float)((p * 7919) % 101) / 100.0f - 0.5f);   // no two pins quite alike (+-1.5%)
                for (int i = 0; i < kPinModeCount; i++) b.m[i].Set(kPinModes[i].f * detune, kPinModes[i].t60, fs);
            }
            SetModes(s->deck, kDeckModes, 7, 1.0f);
            SetModes(s->wall[0], kWallModes, 8, 1.0f);
            SetModes(s->wall[1], kWallModes, 8, 1.03f);
            SetModes(s->table, kTableModes, 6, 1.0f);
            SetModes(s->ball, kBallModes, 4, 1.0f);
            SetModes(s->pitFloor, kPitFloorModes, 5, 1.0f);
            SetModes(s->cushion, kCushionModes, 5, 1.0f);
        }
        rev.Clear();
        ApplyDecay(1.0f);
    }
    void SetModes(Body &b, const ModeDef *d, int n, float detune) {
        b.n = n; for (int i = 0; i < n; i++) { b.m[i].Set(d[i].f * detune, d[i].t60, fs); b.wt[i] = d[i].weight; }
    }
    void ApplyDecay(float mul) {
        for (Set *s : { &near, &far })
            for (int p = 0; p < 10; p++)
                for (int i = 0; i < kPinModeCount; i++) { Mode &m = s->pins[p].m[i]; float y1 = m.y1, y2 = m.y2; m.Set(m.f, kPinModes[i].t60 * mul, fs); m.y1 = y1; m.y2 = y2; }
    }
    const Preset &P() const { return kPresets[cur.preset >= 0 && cur.preset < kPresetCount ? cur.preset : 0]; }

    // ---- game thread
    bool Push(const Hit &h) {
        uint32_t head = qHead.load(std::memory_order_relaxed), tail = qTail.load(std::memory_order_acquire);
        if (head - tail >= (uint32_t)kQueue) { dropped++; return false; }
        queue[head % kQueue] = h;
        qHead.store(head + 1, std::memory_order_release);
        return true;
    }
    void SetParams(const Params &p) { pending = p; pendingVer.fetch_add(1, std::memory_order_release); }

    // ---- audio thread
    void Play(Set &s, const Hit &h, bool isFar) {
        const Preset &pr = P();
        float v = h.speed > 0 ? h.speed : 1.0f;
        float meff = h.kind == BALL_PIN ? 1.3f : 0.8f;
        float J = h.impulse > 0 ? h.impulse : meff * v;
        float L = powf(J / 1.6f, 0.8f); if (L > 5) L = 5;
        float soft = powf(v / 3.0f, -0.2f) / pr.bright;            // a slower hit is a longer, duller contact
        float height = h.height >= 0 ? h.height : 0.30f;
        float pan = h.pan * (isFar ? 0.4f : pr.width);
        float w[kMaxModes];
        auto pinStrike = [&](int p, float amp, float hh, float dur) {
            if (p < 0 || p > 9) return;
            Body &b = s.pins[p];
            for (int i = 0; i < kPinModeCount; i++) w[i] = kPinModes[i].weight * ShapeAt(kPinModes[i].shape, hh);
            b.pan = pan;
            b.Strike(amp, dur, w);
        };
        auto surface = [&](Body &b, float amp, float dur, float p) {
            for (int i = 0; i < b.n; i++) w[i] = b.wt[i];
            b.pan = p; b.Strike(amp, dur, w);
        };
        auto burst = [&](float a, float fc, float q, float tau, float lowpass) {
            for (Burst &x : bursts) if (!x.on) { x.Start(a, fc, q, tau, fs, lowpass, pan, isFar); return; }
        };
        float click = pr.click * powf(L, 1.2f) * 0.10f;
        // The crack: wood and Surlyn meeting hard, a few milliseconds of broadband noise (the broadcast's impact: 16% of
        // its first 50 ms at 4-16 kHz). Loudest for the ball, a tick for each pin's hit (the rattle's clatter).
        // (it grows faster than the ring: a soft touch barely cracks, a hard hit does)
        float crack = pr.click * pr.bright * powf(L, 1.7f) * 0.6f;
        auto cracks = [&](float a) { burst(a * 0.5f, 6000, 0.5f, 0.0022f, 0); burst(a * 1.1f, 3000, 0.6f, 0.0035f, 0); };
        // ...and every hit's tick, which grows only with the hit (the rattle's clatter: the broadcast's 2-5 kHz sits
        // 17-22 dB under its ring all through the rattle)
        float tick = pr.click * L * 0.045f;
        switch (h.kind) {
        // Contact times: the pins' Surlyn coat makes them longer than bare wood's (a longer contact reaches fewer high
        // tones): about 0.7 ms pin on pin at 3 m/s, longer when slower.
        case PIN_PIN:
            pinStrike(h.pin, L, height, 0.0007f * soft);
            if (h.other >= 0) pinStrike(h.other, L * 0.45f, 0.25f + 0.2f * rng.Uni(), 0.0007f * soft);   // (less: two equal pins beat)
            burst(click * 1.6f, 1500 * pr.bright, 0.7f, 0.003f, 3000);
            cracks(crack * 0.10f);
            burst(tick, 2600, 0.6f, 0.002f, 0);
            break;
        case BALL_PIN:
            pinStrike(h.pin, L * 0.6f * pr.ball, height, 0.0009f * soft);
            surface(s.ball, L * pr.ball * 0.5f, 0.0009f * soft, pan);              // the ball's shell
            burst(click * 1.4f, 1300 * pr.bright, 0.7f, 0.004f, 2800);
            cracks(crack * 0.13f);   // (more and its peak meets the limiter, which then ducks the ring after it)
            burst(pr.ball * powf(L, 1.1f) * 0.05f, 105, 0.7f, 0.030f, 300);   // the heavy ball's knock
            break;
        case PIN_DECK:
            pinStrike(h.pin, L * 0.9f, h.height >= 0 ? h.height : (rng.Uni() < 0.5f ? 0.02f : 0.6f), 0.0008f * soft);
            surface(s.deck, L * pr.deck * 0.7f, 0.0012f * soft, pan);
            burst(pr.deck * powf(L, 1.1f) * 0.08f, 900, 0.6f, 0.012f, 1600);
            cracks(crack * 0.04f);
            burst(tick, 2600, 0.6f, 0.002f, 0);
            break;
        case PIN_WALL:
            pinStrike(h.pin, L * 0.9f, height, 0.0008f * soft);
            surface(s.wall[h.pan < 0 ? 0 : 1], L * pr.wall * 0.45f, 0.0014f * soft, (h.pan < 0 ? -0.85f : 0.85f) * (isFar ? 0.4f : pr.width));
            burst(pr.wall * powf(L, 1.1f) * 0.08f, 700, 0.6f, 0.015f, 1400);
            cracks(crack * 0.04f);
            break;
        case PIN_TABLE:
            pinStrike(h.pin, L * 0.5f, height, 0.0007f * soft);
            surface(s.table, L * pr.table * 0.6f, 0.00015f * soft, pan);
            break;
        case PIN_PIT:          // into the pit: soft, low, no click
            pinStrike(h.pin, L * 0.25f, height, 0.0016f);
            burst(powf(L, 1.1f) * 0.07f, 420, 0.5f, 0.030f, 900);
            cracks(crack * 0.02f);
            burst(tick * 0.7f, 2600, 0.6f, 0.002f, 0);
            break;
        case PIN_BACK:         // the back curtain: a muffled thud
            pinStrike(h.pin, L * 0.2f, height, 0.0016f);
            burst(powf(L, 1.1f) * 0.08f, 450, 0.6f, 0.040f, 700);
            break;
        // The ball (7 kg) off the back of the deck: onto the pit's floor, then into the backstop's padded cushion.
        // Long, soft contacts (the belt, the padding): nothing bright, just weight.
        case BALL_PIT:
            surface(s.pitFloor, L * pr.ball * 1.2f, 0.006f, pan);
            burst(powf(L, 1.1f) * 0.06f, 220, 0.6f, 0.045f, 520);
            break;
        case BALL_BACK:
            surface(s.cushion, L * pr.ball * 1.2f, 0.010f, pan);
            burst(powf(L, 1.1f) * 0.06f, 160, 0.6f, 0.060f, 380);
            burst(powf(L, 1.1f) * 0.012f, 650, 0.7f, 0.015f, 1200);   // the cushion's face
            break;
        default: break;
        }
    }

    // A strike on another lane: a short cascade of hits, scheduled from `at`
    void QueueLaneStrike(double at) {
        Hit h; h.kind = BALL_PIN; h.pin = 0; h.speed = 7 + 2 * rng.Uni(); h.pan = rng.Bi();
        auto add = [&](double t, const Hit &x) { if (timedCount < kTimed) timed[timedCount++] = { t, x }; };
        add(at, h);
        int hits = 14 + (int)(rng.Uni() * 14);
        for (int i = 0; i < hits; i++) {
            Hit x; float t = (float)i / hits;
            float r = rng.Uni();
            x.kind = r < 0.55f ? PIN_PIN : r < 0.8f ? PIN_DECK : r < 0.92f ? PIN_WALL : PIN_PIT;
            x.pin = (int8_t)(rng.Next() % 10); x.other = x.kind == PIN_PIN ? (int8_t)((x.pin + 1 + rng.Next() % 9) % 10) : -1;
            x.speed = (5.5f - 4.5f * t) * (0.6f + 0.6f * rng.Uni()); x.pan = h.pan + 0.2f * rng.Bi();
            add(at + 0.01 + 0.9 * t * t + 0.03 * rng.Uni(), x);
        }
    }

    void Render(float *outL, float *outR, int frames) {
        // settings
        uint32_t ver = pendingVer.load(std::memory_order_acquire);
        if (ver != curVer) {
            curVer = ver; Params np = pending;
            bool decayChanged = np.preset != cur.preset || ver == 1;
            cur = np;
            if (decayChanged) ApplyDecay(P().pinDecay);
        }
        const Preset &pr = P();
        rev.Setup(fs, pr.roomSize, pr.predelay);
        // new hits
        uint32_t head = qHead.load(std::memory_order_acquire), tail = qTail.load(std::memory_order_relaxed);
        while (tail != head) { Play(near, queue[tail % kQueue], false); tail++; played++; }
        qTail.store(tail, std::memory_order_release);
        // other lanes
        float lanes = pr.lanes * cur.lanesMul * (cur.lanesOn ? 1.0f : 0.0f);
        double blockEnd = now + frames / fs;
        if (lanes > 0.001f && now >= nextLane) {
            // a ball rolls for ~2.5 s, then its strike
            rollTarget = (0.5f + 0.5f * rng.Uni()); rollUntil = now + 2.3 + rng.Uni();
            QueueLaneStrike(rollUntil);
            nextLane = rollUntil + 3 + 9 * rng.Uni();
        }
        for (int i = 0; i < timedCount;) {
            if (timed[i].at < blockEnd) { Play(far, timed[i].h, true); timed[i] = timed[--timedCount]; }
            else i++;
        }
        float volume = pr.gain * cur.volume;
        float roomSend = pr.room * cur.roomMul;
        float air = pr.air * 0.0025f;
        // (a TV mix squeezes a strike into a roar that holds for a second: the broadcast stays within 3-7 dB of its
        // peak for its first second, so the more punch, the lower the threshold and the more make-up gain)
        float compThresh = 0.25f * (1 - 0.8f * pr.punch), compRatio = 1 + 3 * pr.punch;
        float attack = 1 - expf(-1 / (0.003f * fs)), release = 1 - expf(-1 / (0.12f * fs));
        float limRelease = 1 - expf(-1 / (0.08f * fs));
        float toneK = 1 - expf(-2 * (float)M_PI * 900 / fs);
        float rollK = 1 - expf(-2 * (float)M_PI * 180 / fs);
        float farK = 1 - expf(-2 * (float)M_PI * 1400 / fs);
        for (int n = 0; n < frames; n++) {
            float nl = 0, nr = 0, fl = 0, fr = 0;
            auto mix = [](float y, float pan, float &l, float &r) { float a = 0.5f + 0.5f * pan; l += y * sqrtf(1 - a); r += y * sqrtf(a); };
            for (int s = 0; s < 2; s++) {
                Set &set = s ? far : near;
                float &L = s ? fl : nl, &R = s ? fr : nr;
                // (levels: a single hit about as loud as 1.8.2's, whose tones sat higher, where a hit's pulse reaches less)
                for (int p = 0; p < 10; p++) if (set.pins[p].awake) mix(set.pins[p].Tick() * 0.055f, set.pins[p].pan, L, R);
                if (set.deck.awake) mix(set.deck.Tick() * 0.08f, set.deck.pan, L, R);
                for (int w = 0; w < 2; w++) if (set.wall[w].awake) mix(set.wall[w].Tick() * 0.08f, set.wall[w].pan, L, R);
                if (set.table.awake) mix(set.table.Tick() * 0.10f, set.table.pan, L, R);
                if (set.ball.awake) mix(set.ball.Tick() * 0.06f, set.ball.pan, L, R);
                if (set.pitFloor.awake) mix(set.pitFloor.Tick() * 0.10f, set.pitFloor.pan, L, R);
                if (set.cushion.awake) mix(set.cushion.Tick() * 0.10f, set.cushion.pan, L, R);
            }
            for (Burst &b : bursts) if (b.on) { float y = b.Tick(rng); if (b.far) mix(y, b.pan, fl, fr); else mix(y, b.pan, nl, nr); }
            // a ball rolling on another lane: low rumble
            if (lanes > 0.001f) {
                float target = now + n / fs < rollUntil ? rollTarget : 0;
                rollAmp += (target - rollAmp) * 0.00005f;
                rollLp += rollK * (rng.Bi() - rollLp); rollLp2 += rollK * (rollLp - rollLp2);
                float rr = rollLp2 * rollAmp * 0.05f; fl += rr; fr += rr;
            }
            // tone: tilt around 900 Hz
            toneLpL += toneK * (nl - toneLpL); toneLpR += toneK * (nr - toneLpR);
            nl += pr.tone * 0.5f * ((nl - toneLpL) - toneLpL); nr += pr.tone * 0.5f * ((nr - toneLpR) - toneLpR);
            // punch: compress your lane
            float lvl = fabsf(nl) > fabsf(nr) ? fabsf(nl) : fabsf(nr);
            compEnv += (lvl > compEnv ? attack : release) * (lvl - compEnv);
            float cg = compEnv > compThresh ? powf(compEnv / compThresh, 1 / compRatio - 1) : 1;
            float mk = 1 + 1.4f * pr.punch;
            nl *= cg * mk; nr *= cg * mk;
            // other lanes: far (quiet), dull (the air and distance take the highs: two low-passes at ~1.4 kHz), mostly echo
            farLp[0] += farK * (fl - farLp[0]); farLp[1] += farK * (farLp[0] - farLp[1]);
            farLp[2] += farK * (fr - farLp[2]); farLp[3] += farK * (farLp[2] - farLp[3]);
            float farL = farLp[1] * 0.10f * lanes, farR = farLp[3] * 0.10f * lanes;
            // room
            float rl, rrv;
            rev.Tick((nl + nr) * 0.5f * roomSend + (farL + farR) * 0.8f, rl, rrv);
            // the building's air
            airL += 0.02f * (rng.Bi() - airL); airR += 0.02f * (rng.Bi() - airR);
            float l = (nl + farL * 0.25f + rl) * volume + airL * air * 6, r = (nr + farR * 0.25f + rrv) * volume + airR * air * 6;
            // limiter, then a soft clip so nothing ever goes past full scale
            float pk = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r);
            limEnv = pk > limEnv ? pk : limEnv + limRelease * (pk - limEnv);
            float lg = limEnv > 0.85f ? 0.85f / limEnv : 1;
            l = tanhf(l * lg); r = tanhf(r * lg);
            if (!(l == l)) l = 0;   // (never a NaN out)
            if (!(r == r)) r = 0;
            outL[n] = l; outR[n] = r;
            if (pk * lg > peak) peak = pk * lg;
        }
        now = blockEnd;
        if (++sleepTick >= 4) {
            sleepTick = 0;
            for (Set *s : { &near, &far }) { for (Body &b : s->pins) b.MaybeSleep(); s->deck.MaybeSleep(); s->wall[0].MaybeSleep(); s->wall[1].MaybeSleep(); s->table.MaybeSleep(); }
        }
    }
    int Awake() const {
        int a = 0;
        for (const Body &b : near.pins) a += b.awake;
        return a + near.deck.awake + near.wall[0].awake + near.wall[1].awake + near.table.awake;
    }
};

// ---- a strike, made up: for "Hear a strike" in the menu and the sample files. Pins in the standard triangle
// (0 head pin; rows 1-2, 3-5, 6-9; x across the lane in feet / 2), ball in the pocket.
static const float kPinX[10] = { 0, -0.5f, 0.5f, -1, 0, 1, -1.5f, -0.5f, 0.5f, 1.5f };
struct Scripted { float t; Hit h; };
static inline int MakeStrike(Scripted *out, int max, uint32_t seed, float ballSpeed = 8.0f) {
    Rng r; r.s = seed ? seed : 1;
    int n = 0;
    auto add = [&](float t, uint8_t kind, int pin, int other, float speed, float height) {
        if (n >= max) return;
        Hit h; h.kind = kind; h.pin = (int8_t)pin; h.other = (int8_t)other; h.speed = speed; h.height = height;
        h.pan = pin >= 0 ? kPinX[pin] / 1.6f : 0;
        out[n++] = { t, h };
    };
    // the ball through the pocket: 1, 3, 5, 9 (a right-hander)
    add(0.000f, BALL_PIN, 0, -1, ballSpeed, 0.30f);
    add(0.012f, BALL_PIN, 2, -1, ballSpeed * 0.92f, 0.28f);
    add(0.045f, BALL_PIN, 4, -1, ballSpeed * 0.85f, 0.30f);
    add(0.095f, BALL_PIN, 8, -1, ballSpeed * 0.78f, 0.27f);
    // pins taking out pins (the "domino" chain), then the scatter
    static const int chain[][2] = { {0,1}, {1,3}, {3,6}, {2,5}, {5,9}, {4,7}, {1,4}, {3,7}, {2,4}, {4,8}, {6,7}, {8,9}, {5,8}, {7,8} };
    float t = 0.008f;
    for (int i = 0; i < (int)(sizeof chain / sizeof chain[0]); i++) {
        t += 0.006f + 0.012f * r.Uni();
        add(t, PIN_PIN, chain[i][0], chain[i][1], (5.5f - 0.25f * i) * (0.8f + 0.4f * r.Uni()), 0.2f + 0.25f * r.Uni());
    }
    // the scatter: pins on pins, on the deck, the kickbacks, then more and more into the pit, through about a second
    // (a real strike keeps clattering that long: the broadcast's holds for its first second)
    for (int i = 0; i < 70; i++) {
        float u = r.Uni(); t = 0.05f + 1.1f * powf(r.Uni(), 1.15f);
        int p = (int)(r.Next() % 10);
        float sp = (4.5f - 3.6f * t) * (0.6f + 0.6f * r.Uni()); if (sp < 0.5f) sp = 0.5f;
        float pit = t * 0.45f;                // (later, more of them land in the pit)
        uint8_t k = u < 0.34f - pit * 0.3f ? PIN_PIN : u < 0.62f - pit * 0.4f ? PIN_DECK : u < 0.76f - pit * 0.4f ? PIN_WALL : u < 0.93f ? PIN_PIT : PIN_BACK;
        add(t, k, p, k == PIN_PIN ? (p + 1 + (int)(r.Next() % 9)) % 10 : -1, sp, -1);
        if (k == PIN_WALL) out[n - 1].h.pan = kPinX[p] < 0 ? -1.0f : 1.0f;
    }
    for (int i = 0; i < 14; i++) {          // last rattles as pins settle
        t = 0.9f + 0.8f * r.Uni();
        add(t, r.Uni() < 0.7f ? PIN_DECK : PIN_PIN, (int)(r.Next() % 10), (int)(r.Next() % 10), 0.3f + 0.6f * r.Uni(), -1);
    }
    // in time order
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && out[j].t < out[j - 1].t; j--) { Scripted s = out[j]; out[j] = out[j - 1]; out[j - 1] = s; }
    return n;
}

}  // namespace pa
