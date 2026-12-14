// Realistic oil (tools/tests/oil/run.py): src/OilWear.h against a fake house shot, thrown whole games at.
// Each throw is a 60 Hz sequence of frames along a hook-shaped line (out to the breakpoint, back to the pocket)
// with the ball spinning on a tilted, rotated axis, like the game hands BowlingPlus every frame.
#include "OilWear.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

static const int B = 39, R = 240;
static const float W = 1.0541f, L = 18.288f, RAD = 0.1085f, FT = 0.3048f;
static const int PATTERN_ROWS = 152;                     // 38 ft of oil

struct Sim {
    std::vector<float> cells;
    ow::Lane lane;
    ow::BallOil ball;
    Sim() : cells(B * R, 0.0f) {
        lane = { cells.data(), B, R, W, L };
        for (int b = 0; b < B; b++)
            for (int r = 0; r < PATTERN_ROWS; r++) cells[b * R + r] = (b >= 9 && b <= 29) ? 40.0f : 10.0f;
        ow::BallOilClear(ball);
    }
    double Sum(int r0, int r1, int b0, int b1) const {
        double s = 0;
        for (int b = b0; b <= b1; b++) for (int r = r0; r < r1; r++) if (b >= 0 && b < B) s += cells[b * R + r];
        return s;
    }
};

// the line, in boards (game cells, u = (x + W/2) / W * 39) at distance y (m): board 20 at the foul line, out to
// board 8 at 40 ft, back to 17.5 at the pins (a smooth curve with no kink at the breakpoint)
static float LineU(float y, float offset) {
    float yb = 40 * FT, yp = 60 * FT;
    float u;
    if (y < yb) { float t = y / yb; u = 20 - 12 * (2 * t - t * t); }
    else { float t = (y - yb) / (yp - yb); u = 8 + 9.5f * t * t; }
    return u + offset;
}
static float XOf(float u) { return u / B * W - W / 2; }

static void QuatMul(const float a[4], const float b[4], float o[4]) {   // (x, y, z, w)
    o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

struct ThrowOut { ow::Totals sum; int frames = 0, maxSub = 0; bool conserved = true, finite = true; float minGrip = 1, maxGripStep = 0; };

// One throw: speed in m/s, rpm, frame rate; mirror flips the lane side (x -> -x).
static ThrowOut Throw(Sim &s, int cover, float speed, float rpm, float hz, float offset, float wear = 1) {
    ThrowOut out;
    float dt = 1.0f / hz;
    float wmag = rpm * 6.2831853f / 60;
    // spin axis: 45 degrees of axis rotation, 15 degrees of tilt (a right-hander's hook)
    float a[3] = { -cosf(0.785f) * cosf(0.26f), sinf(0.785f) * cosf(0.26f), sinf(0.26f) };
    float q[4] = { 0, 0, 0, 1 };
    ow::Frame prev, cur;
    memset(&prev, 0, sizeof(prev));
    bool havePrev = false;
    float y = 0.3f;
    float gripPrev = s.ball.grip;
    while (y < 18.0f) {
        float v = speed * (1 - 0.1f * y / L);
        float u = LineU(y, offset), u2 = LineU(y + 0.05f, offset);
        float dxdy = (XOf(u2) - XOf(u)) / 0.05f;
        cur.pos[0] = XOf(u); cur.pos[1] = y; cur.pos[2] = RAD;
        float n = sqrtf(1 + dxdy * dxdy);
        cur.vel[0] = v * dxdy / n; cur.vel[1] = v / n; cur.vel[2] = 0;
        for (int i = 0; i < 3; i++) cur.omega[i] = a[i] * wmag;
        memcpy(cur.rot, q, sizeof(q));
        cur.dt = dt; cur.radius = RAD;
        if (havePrev) {
            double before = ow::LaneSum(s.lane) + ow::BallSum(s.ball) + s.ball.absorbed;
            ow::Totals t = ow::Step(s.lane, s.ball, cover, wear, prev, cur);
            double after = ow::LaneSum(s.lane) + ow::BallSum(s.ball) + s.ball.absorbed;
            if (fabs(after - before) > 1e-3 * fmax(1.0, before)) out.conserved = false;
            if (!std::isfinite(after) || !std::isfinite(s.ball.grip)) out.finite = false;
            out.sum.picked += t.picked; out.sum.absorbed += t.absorbed; out.sum.laid += t.laid; out.sum.steps += t.steps;
            if (t.subSteps > out.maxSub) out.maxSub = t.subSteps;
            out.minGrip = fminf(out.minGrip, s.ball.grip);
            out.maxGripStep = fmaxf(out.maxGripStep, fabsf(s.ball.grip - gripPrev));
            gripPrev = s.ball.grip;
            out.frames++;
        }
        prev = cur;
        havePrev = true;
        // the ball turns by omega * dt about its axis (world frame)
        float ang = wmag * dt, sh = sinf(ang / 2);
        float dq[4] = { a[0] * sh, a[1] * sh, a[2] * sh, cosf(ang / 2) }, nq[4];
        QuatMul(dq, q, nq);
        float qn = sqrtf(nq[0] * nq[0] + nq[1] * nq[1] + nq[2] * nq[2] + nq[3] * nq[3]);
        for (int i = 0; i < 4; i++) q[i] = nq[i] / qn;
        y += v * dt;
    }
    ow::BetweenThrows(s.ball, cover);
    return out;
}

static unsigned gSeed = 12345;
static float Rand() { gSeed = gSeed * 1103515245u + 12345u; return ((gSeed >> 8) & 0xFFFF) / 65535.0f; }

// keep-fraction of the track (+-2 boards around the line) between two distances, and of boards >= 6 away
static void Track(const Sim &fresh, const Sim &s, float ft0, float ft1, double &track, double &far) {
    double tb = 0, ta = 0, fb = 0, fa = 0;
    for (int r = (int)(ft0 * 4); r < (int)(ft1 * 4); r++) {
        float y = (r + 0.5f) / R * L;
        int c = (int)lroundf(LineU(y, 0));
        for (int b = 0; b < B; b++) {
            int d = abs(b - c);
            if (d <= 2) { tb += fresh.cells[b * R + r]; ta += s.cells[b * R + r]; }
            else if (d >= 6) { fb += fresh.cells[b * R + r]; fa += s.cells[b * R + r]; }
        }
    }
    track = tb > 0 ? ta / tb : 1;
    far = fb > 0 ? fa / fb : 1;
}

static double Games(Sim &s, int cover, float speed, float rpm, int throws, ThrowOut *agg = nullptr) {
    gSeed = 12345;
    for (int i = 0; i < throws; i++) {
        ThrowOut o = Throw(s, cover, speed, rpm, 60, (Rand() * 2 - 1) * 1.5f);
        if (agg) {
            agg->conserved &= o.conserved; agg->finite &= o.finite;
            agg->minGrip = fminf(agg->minGrip, o.minGrip); agg->maxGripStep = fmaxf(agg->maxGripStep, o.maxGripStep);
        }
    }
    return 0;
}

// --dump DIR: the lane after 0-4 games of 10 throws, each cover, as CSV (tools/dev/oilwear/render.py draws them)
static int Dump(const char *dir) {
    const float MPH = 0.44704f;
    const char *names[3] = { "reactive", "urethane", "plastic" };
    for (int c = 0; c < 3; c++) {
        Sim s;
        gSeed = 777;
        for (int g = 0; g <= 4; g++) {
            if (g) for (int i = 0; i < 10; i++) Throw(s, c, 17 * MPH, 350, 60, (Rand() * 2 - 1) * 1.5f);
            char path[512];
            snprintf(path, sizeof(path), "%s/%s_%d.csv", dir, names[c], g);
            FILE *f = fopen(path, "w");
            if (!f) return 1;
            for (int r = 0; r < R; r++) { for (int b = 0; b < B; b++) fprintf(f, b ? ",%.3f" : "%.3f", s.cells[b * R + r]); fprintf(f, "\n"); }
            fclose(f);
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--dump")) return Dump(argv[2]);
    const float MPH = 0.44704f;
    Sim fresh;

    printf("wear_reactive_three_games (30 throws, 17 mph, 350 rpm, +-1.5 boards):\n");
    Sim re;
    ThrowOut agg;
    Games(re, ow::REACTIVE, 17 * MPH, 350, 30, &agg);
    double track, far;
    Track(fresh, re, 10, 35, track, far);
    printf("    track 10-35 ft keeps %.0f %%, boards 6+ away keep %.1f %%\n", track * 100, far * 100);
    Check(track >= 0.30 && track <= 0.65, "the track area from 10 to 35 ft keeps 30-65 % of its oil");
    Check(far >= 0.95, "boards 6 or more away from the track keep 95 %+");
    double carry = 0; int carryN = 0;
    for (int r = 160; r < 220; r++) { int c = (int)lroundf(LineU((r + 0.5f) / R * L, 0)); for (int b = c - 2; b <= c + 2; b++) { carry += re.cells[b * R + r]; carryN++; } }
    printf("    carrydown 40-55 ft in the track: %.2f per cell\n", carry / carryN);
    Check(carry / carryN > 0.3, "oil carried down past the pattern (40-55 ft, in the track), even by reactive");
    Check(agg.conserved, "wear_conserved: lane + ball + absorbed stays the same, every frame");
    double mn = 1e9, mx = -1e9;
    for (float c : re.cells) { mn = fmin(mn, c); mx = fmax(mx, c); }
    Check(mn >= 0 && mx <= 99.99f, "no cell below 0 or above 99.99");

    printf("wear_cover_order (30 throws each):\n");
    Sim ur, pl;
    Games(ur, ow::URETHANE, 17 * MPH, 350, 30);
    Games(pl, ow::PLASTIC, 17 * MPH, 350, 30);
    double tot0 = fresh.Sum(0, R, 0, B - 1);
    double remR = tot0 - re.Sum(0, R, 0, B - 1), remU = tot0 - ur.Sum(0, R, 0, B - 1), remP = tot0 - pl.Sum(0, R, 0, B - 1);
    double cdR = re.Sum(PATTERN_ROWS, R, 0, B - 1), cdU = ur.Sum(PATTERN_ROWS, R, 0, B - 1), cdP = pl.Sum(PATTERN_ROWS, R, 0, B - 1);
    printf("    removed: reactive %.0f, urethane %.0f, plastic %.0f | carried past 38 ft: %.0f, %.0f, %.0f\n", remR, remU, remP, cdR, cdU, cdP);
    Check(remP < 0.5 * remR, "plastic removes less than half of what reactive removes");
    Check(remU < remR && remU > remP, "urethane is in between");
    Check(cdP > cdR, "plastic carries more oil down past the pattern than reactive");

    printf("wear_speed (20 throws):\n");
    Sim slow, fast;
    Games(slow, ow::REACTIVE, 14 * MPH, 350, 20);
    Games(fast, ow::REACTIVE, 20 * MPH, 350, 20);
    double f0 = fresh.Sum(0, 80, 0, B - 1);
    printf("    removed in the first 20 ft: 14 mph %.0f, 20 mph %.0f\n", f0 - slow.Sum(0, 80, 0, B - 1), f0 - fast.Sum(0, 80, 0, B - 1));
    Check(f0 - slow.Sum(0, 80, 0, B - 1) > f0 - fast.Sum(0, 80, 0, B - 1), "a slower ball removes more in the first 20 ft");

    printf("wear_revs (20 throws):\n");
    Sim lo, hi;
    Games(lo, ow::REACTIVE, 17 * MPH, 250, 20);
    Games(hi, ow::REACTIVE, 17 * MPH, 450, 20);
    printf("    removed: 250 rpm %.0f, 450 rpm %.0f\n", tot0 - lo.Sum(0, R, 0, B - 1), tot0 - hi.Sum(0, R, 0, B - 1));
    Check(hi.Sum(0, R, 0, B - 1) < lo.Sum(0, R, 0, B - 1), "more revs remove more");

    printf("wear_scale:\n");
    Sim x1, x4;
    gSeed = 1; for (int i = 0; i < 10; i++) Throw(x1, ow::REACTIVE, 17 * MPH, 350, 60, 0, 1);
    gSeed = 1; for (int i = 0; i < 10; i++) Throw(x4, ow::REACTIVE, 17 * MPH, 350, 60, 0, 4);
    Check(x4.Sum(0, R, 0, B - 1) < x1.Sum(0, R, 0, B - 1), "Fastest wear speed (x4) wears more than Real (x1)");

    printf("wear_extreme_spin (10,000 rpm at 30 Hz):\n");
    Sim ex;
    ThrowOut e = Throw(ex, ow::REACTIVE, 17 * MPH, 10000, 30, 0);
    Check(e.maxSub <= 36, "sub-steps per frame held to 36 (one full turn of 10-degree steps)");
    Check(e.conserved && e.finite, "conserved, no NaN");

    printf("wear_off_lane_and_airborne:\n");
    {
        Sim s;
        std::vector<float> keep = s.cells;
        ow::Frame a, b;
        memset(&a, 0, sizeof(a)); memset(&b, 0, sizeof(b));
        a.rot[3] = b.rot[3] = 1; a.radius = b.radius = RAD; a.dt = b.dt = 1 / 60.0f;
        a.vel[1] = b.vel[1] = 7; a.omega[0] = b.omega[0] = -30;
        bool ok = true;
        // flying (after a loft or a ramp)
        a.pos[1] = 3; b.pos[1] = 3.12f; a.pos[2] = b.pos[2] = RAD + 0.10f;
        ow::Totals t = ow::Step(s.lane, s.ball, ow::REACTIVE, 1, a, b); ok &= t.steps == 0;
        // in the gutter
        a.pos[0] = b.pos[0] = W / 2 + 0.06f; a.pos[2] = b.pos[2] = RAD;
        t = ow::Step(s.lane, s.ball, ow::REACTIVE, 1, a, b); ok &= t.steps == 0;
        // behind the foul line, and past the end of the lane
        a.pos[0] = b.pos[0] = 0; a.pos[1] = -0.5f; b.pos[1] = -0.38f;
        t = ow::Step(s.lane, s.ball, ow::REACTIVE, 1, a, b); ok &= t.steps == 0;
        a.pos[1] = L + 0.1f; b.pos[1] = L + 0.2f;
        t = ow::Step(s.lane, s.ball, ow::REACTIVE, 1, a, b); ok &= t.steps == 0;
        // a jump of 3 m in one frame (the ball put somewhere else): not a roll
        a.pos[1] = 2; b.pos[1] = 5;
        t = ow::Step(s.lane, s.ball, ow::REACTIVE, 1, a, b); ok &= t.steps == 0;
        Check(ok && s.cells == keep, "a ball in the air, in the gutter, off either end or moved by 3 m wears nothing");
    }

    printf("wear_grip:\n");
    {
        Sim s;
        for (float &c : s.ball.ring) c = ow::Params(ow::REACTIVE).capacity;   // a soaked ball
        ThrowOut o = Throw(s, ow::REACTIVE, 17 * MPH, 350, 60, 0);
        Check(o.minGrip >= 1 - ow::Params(ow::REACTIVE).gripLoss - 1e-4f && o.minGrip < 1, "an oily ball loses grip, never more than gripLoss");
        Check(o.maxGripStep <= 0.03f + 1e-5f, "grip changes at most 0.03 a frame (no jumps)");
        Sim c;
        ThrowOut d = Throw(c, ow::REACTIVE, 17 * MPH, 350, 60, 0);
        Check(d.minGrip > o.minGrip, "a clean ball keeps more grip than a soaked one");
        ow::BallOil w = s.ball;
        ow::BallOilClear(w);
        Check(ow::BallSum(w) == 0 && w.grip == 1, "wiping clears the ball");
    }

    printf("surface (grit):\n");
    {   // 2.0.1: a rough (sanded) cover reads the oil sooner, picks up and soaks more of it and grips through it better;
        // a polished one skids on it (Storm: "lower grit = earlier friction, polish = delayed response"); the tuning
        // above (a 1500-2000 grit reactive) is the middle
        const ow::CoverParams &P = ow::Params(ow::REACTIVE);
        ow::CoverParams m = ow::ParamsFor(ow::REACTIVE, 0.5f), r = ow::ParamsFor(ow::REACTIVE, 0.f), p = ow::ParamsFor(ow::REACTIVE, 1.f);
        Check(fabsf(m.pick - P.pick) < 1e-6f && fabsf(m.absorb - P.absorb) < 1e-6f && fabsf(m.gripLoss - P.gripLoss) < 1e-6f,
              "the middle surface is the tuned cover (nothing else changes)");
        Check(r.pick > m.pick && m.pick > p.pick, "a rough surface lifts more oil off the lane than a polished one");
        Check(r.absorb > m.absorb && m.absorb > p.absorb, "...and soaks more of it in");
        Check(r.gripLoss < m.gripLoss && m.gripLoss < p.gripLoss, "...and loses less grip when it's oily (its teeth cut through)");
        Check(r.capacity == P.capacity && p.soak == P.soak && p.flareDegPerRev == P.flareDegPerRev, "the cover's other numbers stay");
        Check(r.pick <= P.pick * 1.3f && p.pick >= P.pick * 0.7f, "within 30 % of the tuned cover either way");
        ow::CoverParams u = ow::ParamsFor(ow::URETHANE, 0.f);
        Check(u.pick > ow::Params(ow::URETHANE).pick, "the same for urethane");
    }

    printf("realistic oil: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
