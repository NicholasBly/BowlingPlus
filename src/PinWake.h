// Soft hits on sleeping pins (2.0.4, Practice, part of Realistic pin physics): which pins to keep awake this frame.
// Plain C++ with plain arguments: used by the game (src/shared/PinPhysics.inc) and by tools/dev/pinlab, which measured it.
//
// The game puts every pin to sleep when it racks them (RunPsycsTest.UpdatePinPositions calls Rigidbody.Sleep). PhysX wakes a
// sleeping body that gets touched, but leaves its wake counter at 0, so in any step where the pin moves slowly (under about
// 0.14 m/s) it's put straight back to sleep and its speed is thrown away: a pin that's touched softly doesn't rock or fall
// over like it should, and one that's rocking can stop dead, leaning. A body given a velocity gets the full 0.4 s wake counter.
// So: a sleeping pin with something moving about to reach it is woken just before, and a pin that's rocking stays awake.
// Not simply "keep them all awake": at the game's 7.5 ms step a pin that's awake never quite stands still (it shivers by
// about 1.2 degrees for ever; 0.3 at the double rate, none at 0.5 ms). Pins nothing comes near sleep on.
#pragma once
#include <cmath>

struct PWVec { float x, y, z; };
struct PWPin {
    bool ok, asleep;     // ok: read this frame and not in the pit
    PWVec base, up;      // the middle of its bottom, and its axis (unit)
    PWVec vel, spin;     // its centre of mass's speed (m/s) and its turning (rad/s)
};
struct PWBall { bool ok; PWVec pos, vel; };

static const float kPWPinR = 0.061f, kPWBallR = 0.108f, kPWLow = 0.03f, kPWHigh = 0.341f, kPWCom = 0.1498f;
static const float kPWLookMin = 0.040f, kPWLookMax = 0.150f;   // how far ahead it looks (s): PinWakeLook
static const float kPWNear = 0.015f;      // and this close anyway (m)
static const float kPWMoving = 0.12f;     // a pin's fastest point moves at least this fast: it can push another (m/s)
static const float kPWLean = 2.0f;        // a pin leaning more than this isn't left to fall asleep (degrees; the rest wobble is 1.3)
static const float kPWDown = 60.0f;       // ...until it's this far over: it's fallen
static const float kPWDeck = 0.05f;       // only a pin on the deck (m): one in the air is on its way, or held by the game

// How far ahead to look, from the time between looks: two frames and a bit, so nothing gets there between two of them.
static inline float PinWakeLook(float frame) {
    float l = 2.2f * frame;
    return !(l > kPWLookMin) ? kPWLookMin : l > kPWLookMax ? kPWLookMax : l;
}

static inline float PWDot(PWVec a, PWVec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline PWVec PWAt(const PWPin &p, float h) { PWVec r = { p.base.x + p.up.x * h, p.base.y + p.up.y * h, p.base.z + p.up.z * h }; return r; }
static inline float PWLen(PWVec a) { return sqrtf(PWDot(a, a)); }

// How far a pin leans, in degrees (0 upright).
static inline float PWLean(const PWPin &p) { float z = p.up.z > 1 ? 1 : p.up.z < -1 ? -1 : p.up.z; return acosf(z) * 57.29578f; }

// The shortest distance between two segments (Ericson's closest points; the second may be a point).
static inline float PWSegGap(PWVec p1, PWVec q1, PWVec p2, PWVec q2) {
    PWVec d1 = { q1.x - p1.x, q1.y - p1.y, q1.z - p1.z }, d2 = { q2.x - p2.x, q2.y - p2.y, q2.z - p2.z }, r = { p1.x - p2.x, p1.y - p2.y, p1.z - p2.z };
    float a = PWDot(d1, d1), e = PWDot(d2, d2), f = PWDot(d2, r), c = PWDot(d1, r), s = 0, t = 0;
    if (e < 1e-9f) { s = a > 1e-9f ? -c / a : 0; }
    else {
        float b = PWDot(d1, d2), den = a * e - b * b;
        s = den > 1e-9f ? (b * f - c * e) / den : 0;
        s = s < 0 ? 0 : s > 1 ? 1 : s;
        t = (b * s + f) / e;
        if (t < 0) { t = 0; s = a > 1e-9f ? -c / a : 0; } else if (t > 1) { t = 1; s = a > 1e-9f ? (b - c) / a : 0; }
    }
    s = s < 0 ? 0 : s > 1 ? 1 : s;
    PWVec w = { r.x + d1.x * s - d2.x * t, r.y + d1.y * s - d2.y * t, r.z + d1.z * s - d2.z * t };
    return PWLen(w);
}

// The speed of a pin's fastest point: its centre's, plus what its turning adds at the ends (spinning on its axis adds little).
static inline float PWSpeed(const PWPin &p) {
    float ax = PWDot(p.spin, p.up);
    PWVec tip = { p.spin.x - p.up.x * ax, p.spin.y - p.up.y * ax, p.spin.z - p.up.z * ax };
    return PWLen(p.vel) + PWLen(tip) * (0.38f - kPWCom);
}

// The pins to keep awake this frame (bit i = pin i): the ones to give their own velocity back. look: PinWakeLook.
static unsigned PinWakePick(const PWPin *pin, int n, const PWBall &ball, float look) {
    unsigned keep = 0;
    float speed[10] = { 0 };
    if (n > 10) n = 10;
    for (int j = 0; j < n; j++) speed[j] = pin[j].ok && !pin[j].asleep ? PWSpeed(pin[j]) : 0;
    float ballSpeed = ball.ok ? PWLen(ball.vel) : 0;
    for (int i = 0; i < n; i++) {
        if (!pin[i].ok || fabsf(pin[i].base.z) > kPWDeck) continue;
        float lean = PWLean(pin[i]);
        if (lean > kPWDown) continue;                                   // it's down: its own business
        bool want = lean > kPWLean;                                     // rocking: never left asleep leaning
        PWVec a = PWAt(pin[i], kPWLow), b = PWAt(pin[i], kPWHigh);
        if (!want && ballSpeed > kPWMoving)
            want = PWSegGap(a, b, ball.pos, ball.pos) - kPWPinR - kPWBallR < kPWNear + ballSpeed * look;
        for (int j = 0; j < n && !want; j++) {
            if (j == i || speed[j] < kPWMoving) continue;
            float reach = kPWNear + speed[j] * look;
            PWVec c = { pin[j].base.x - pin[i].base.x, pin[j].base.y - pin[i].base.y, pin[j].base.z - pin[i].base.z };
            if (PWLen(c) > 0.76f + 2 * kPWPinR + reach) continue;        // too far whichever way they lie
            want = PWSegGap(a, b, PWAt(pin[j], kPWLow), PWAt(pin[j], kPWHigh)) - 2 * kPWPinR < reach;
        }
        if (want) keep |= 1u << i;
    }
    return keep;
}
