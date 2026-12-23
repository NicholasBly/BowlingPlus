// src/PinWake.h (the live code): which pins are kept awake. Sleeping pins nothing comes near must sleep on (awake, they
// shiver at the game's step), and one that's about to be touched, or rocking, must be awake.
#include "../../../src/PinWake.h"
#include <cstdio>
#include <cstring>
static int passed = 0, total = 0;
static void Check(bool ok, const char *what) { total++; if (ok) passed++; printf("  %s   %s\n", ok ? "ok" : "FAIL", what); }

static const float kSpot[10][2] = { { 0, 0 }, { 1, 1 }, { -1, 1 }, { 2, 2 }, { 0, 2 }, { -2, 2 }, { 3, 3 }, { 1, 3 }, { -1, 3 }, { -3, 3 } };
static PWPin At(int i) { PWPin p = { true, true, { 0.1524f * kSpot[i][0], 18.263f + 0.26396f * kSpot[i][1], -0.0005f }, { 0, 0, 1 }, { 0, 0, 0 }, { 0, 0, 0 } }; return p; }
static void Rack(PWPin *p) { for (int i = 0; i < 10; i++) p[i] = At(i); }
static const PWBall kNoBall = { false, { 0, 0, 0 }, { 0, 0, 0 } };
// pin tipped `deg` toward (dx, dy) (a unit vector), turning over at w rad/s
static void Tip(PWPin &p, float deg, float dx, float dy, float w) {
    float t = deg * 0.0174533f;
    p.up = { sinf(t) * dx, sinf(t) * dy, cosf(t) };
    p.spin = { -dy * w, dx * w, 0 };
    p.vel = { dx * w * 0.15f * cosf(t), dy * w * 0.15f * cosf(t), -w * 0.15f * sinf(t) };
    p.asleep = false;
}

int main() {
    PWPin p[10];
    const float look = PinWakeLook(1.0f / 60.0f);
    Rack(p);
    Check(PinWakePick(p, 10, kNoBall, look) == 0, "a full rack left alone: every pin sleeps on");
    PWBall b = { true, { -0.1f, 17.0f, 0.108f }, { 0.3f, 8.0f, 0 } };
    Check(PinWakePick(p, 10, b, look) == 0, "the ball 1.2 m before the pins: every pin sleeps on");
    // the ball comes in at 60 frames a second: the head pin has to be awake before it's touched
    bool woke = false, touched = false;
    for (float y = 17.0f; !touched; y += 8.0f / 60.0f) {
        b.pos.y = y;
        float dx = b.pos.x - p[0].base.x, dy = y - p[0].base.y;
        touched = sqrtf(dx * dx + dy * dy) < kPWPinR + kPWBallR;
        if (!touched && (PinWakePick(p, 10, b, look) & 1)) woke = true;
    }
    Check(woke, "the ball at 8 m/s: the head pin is woken before the ball touches it");
    b.pos = { -0.1f, 17.9f, 0.108f };
    unsigned k = PinWakePick(p, 10, b, look);
    Check((k & 1) && !(k & (1u << 6 | 1u << 9)), "...and the 7 and 10 pins still sleep");
    b.vel = { 0, 0, 0 };
    b.pos.y = 18.05f;
    Check(PinWakePick(p, 10, b, look) == 0, "a ball lying still beside a pin keeps nothing awake");

    // the 4 pin falls toward the 2 (the player's video): the 2 is woken before it's reached, the 1 and 3 aren't
    Rack(p);
    float dx = -0.5f, dy = -0.866f;
    int wokeAt = -1;
    float gapThen = 0;
    for (int t = 12; t <= 50; t++) {
        Tip(p[3], (float)t, dx, dy, 1.2f + (t - 12) * 0.11f);
        k = PinWakePick(p, 10, kNoBall, look);
        float gap = PWSegGap(PWAt(p[1], kPWLow), PWAt(p[1], kPWHigh), PWAt(p[3], kPWLow), PWAt(p[3], kPWHigh)) - 2 * kPWPinR;
        if ((k >> 1 & 1) && wokeAt < 0) { wokeAt = t; gapThen = gap; }
    }
    Check(wokeAt > 0 && gapThen > 0.0f, "the 4 pin falling at the 2: the 2 is woken before they touch");
    Tip(p[3], 30, dx, dy, 3.3f);
    k = PinWakePick(p, 10, kNoBall, look);
    Check(!(k & (1u << 0 | 1u << 2 | 1u << 5 | 1u << 9)), "...and the pins far from it (1, 3, 6, 10) sleep on");
    Tip(p[3], 30, 1.0f, 0, 3.3f);                                       // falling away, toward the wall
    Check(!(PinWakePick(p, 10, kNoBall, look) >> 0 & 1), "a pin falling the other way wakes nobody up the lane");

    // rocking pins
    Rack(p);
    Tip(p[1], 1.2f, 1, 0, 0.3f);
    Check(PinWakePick(p, 10, kNoBall, look) == 0, "a pin shivering by 1.2 degrees (the game's own rest wobble) may fall asleep");
    Tip(p[1], 5.0f, 1, 0, 0.1f);
    Check(PinWakePick(p, 10, kNoBall, look) == 1u << 1, "a pin leaning 5 degrees, nearly still at the top of its rock, is kept awake");
    p[1].asleep = true;
    Check(PinWakePick(p, 10, kNoBall, look) == 1u << 1, "...and one that was put to sleep leaning is woken again");
    Tip(p[1], 85.0f, 1, 0, 0.0f);
    Check(!(PinWakePick(p, 10, kNoBall, look) >> 1 & 1), "a pin lying down is left alone");
    Rack(p);
    Tip(p[1], 40.0f, 1, 0, 5.0f);
    p[1].ok = false;                                                    // in the pit, or couldn't be read
    Check(PinWakePick(p, 10, kNoBall, look) == 0, "a pin that's off the deck neither wakes others nor is woken");

    Rack(p);
    Tip(p[1], 8.0f, 1, 0, 1.0f);
    p[1].base.z = 0.3f;                                                 // held up by the pinsetter, or flying
    Check(PinWakePick(p, 10, kNoBall, look) == 0, "a pin in the air isn't kept awake (the pinsetter's, or on its way)");
    Tip(p[1], 85.0f, 0.5f, 0.866f, 6.0f);                               // flying at the 4 pin, 30 cm up
    Check(PinWakePick(p, 10, kNoBall, look) >> 3 & 1, "...but one flying at a standing pin wakes it");

    // slow phones: at 15 frames a second it looks further ahead
    Check(PinWakeLook(1.0f / 60.0f) == kPWLookMin && PinWakeLook(1.0f / 15.0f) > 0.13f && PinWakeLook(3.0f) == kPWLookMax && PinWakeLook(-1.0f) == kPWLookMin && PinWakeLook(0.0f / 0.0f) == kPWLookMin,
          "how far ahead it looks follows the frame time, between 40 and 150 ms (nonsense: 40)");
    Rack(p);
    woke = touched = false;
    b = { true, { -0.1f, 15.0f, 0.108f }, { 0.3f, 13.0f, 0 } };
    for (float y = 15.0f; !touched; y += 13.0f / 20.0f) {
        b.pos.y = y;
        touched = y > p[0].base.y - 0.13f;
        if (!touched && (PinWakePick(p, 10, b, PinWakeLook(1.0f / 20.0f)) & 1)) woke = true;
    }
    Check(woke, "20 frames a second and a 13 m/s ball (boosted): the head pin is still woken first");

    // the closest points of two segments, against brute force
    float worst = 0;
    unsigned r = 7;
    auto rnd = [&r]() { r = r * 1103515245u + 12345u; return ((r >> 16) & 0x7FFF) / 32767.0f - 0.5f; };
    for (int n = 0; n < 400; n++) {
        PWVec a = { rnd(), rnd(), rnd() }, c = { rnd(), rnd(), rnd() }, d = { rnd(), rnd(), rnd() }, e = { rnd(), rnd(), rnd() };
        if (n % 10 == 0) e = d;                                          // a point (the ball)
        float best = 9;
        for (int i = 0; i <= 60; i++) for (int j = 0; j <= 60; j++) {
            float s = i / 60.0f, t = j / 60.0f;
            PWVec v = { a.x + (c.x - a.x) * s - d.x - (e.x - d.x) * t, a.y + (c.y - a.y) * s - d.y - (e.y - d.y) * t, a.z + (c.z - a.z) * s - d.z - (e.z - d.z) * t };
            best = fminf(best, PWLen(v));
        }
        float g = PWSegGap(a, c, d, e);
        worst = fmaxf(worst, fmaxf(g - best, best - g > 0.03f ? best - g : 0));
    }
    Check(worst < 0.003f, "the gap between two pins' axes matches brute force (400 random pairs)");
    printf("pin wake: %d/%d passed\n", passed, total);
    return passed == total ? 0 : 1;
}
