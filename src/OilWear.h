// Realistic oil: how a ball wears the lane, and the oil it carries on its surface (plain C++, shared by iOS,
// Android and tools/tests/oil). Practice only; the game glue is the "realistic oil" block in Game.mm / Game.cpp.
//
// The game's own rule (BallSoundManager.redistributeOil) moves 20 % of the oil from the cell the ball left into the
// cell it's on, for every ball the same: oil is pushed down the lane but never taken away, so the heads never dry
// up. Here the ball has an oil map on its surface (RING_LON x RING_LAT cells in the ball's own frame, about 2 cm
// each, an oil track's width). Every frame on the lane, Step walks the contact from the last frame to this one:
//  - which part of the ball touches: the lowest point in the ball's frame, turned back by the spin, so the touched
//    cells trace the ball's track ring; flare (flareDegPerRev) moves it across the ball a little each revolution,
//    so fresh, dry rings keep coming into contact and the oil ends up in stripes, as on a real ball;
//  - pickup (lane -> ball): pick x speedFactor x revFactor x oil x (1 - ring / capacity), split between the two
//    nearest boards. A slow ball spends longer on each cell; more revs drag more fresh ring across it (both from
//    the real spin, so BowlingPlus's RPM boost counts); an oily ring takes up less;
//  - absorption (ball -> gone): the cover soaks up absorb per metre rolled. This is what dries the track;
//  - laydown (ball -> lane): each contact gives back lay x ring x dryness (dryness = 1 - oil / (oil + 10)), so the
//    oil the ball carries comes off where the lane is drier: past the pattern (carrydown) and on dry boards;
//  - grip: an oily ring slides a little (1 - gripLoss x ring / capacity), averaged over the frame and changed by at
//    most 0.03 a frame. The game glue multiplies the lane friction by it (InventaryData.rpmFactor).
// Oil is conserved: lane + ball + absorbed never changes. Lane cells use the game's own layout and mapping
// (cell [board * rows + row], board = round((x + W/2) / W x boards), row = round(y / L x rows)) so the friction the
// game reads is the oil this changes.
#pragma once
#include <math.h>
#include <string.h>

namespace ow {

enum Cover { REACTIVE = 0, URETHANE = 1, PLASTIC = 2 };

struct CoverParams {
    float pick;            // share of a cell's oil a dry ring lifts per row (3 in) of travel
    float absorb;          // share of the ball's surface oil soaked into the cover per metre rolled
    float lay;             // share of a ring cell's oil laid back down each time it touches a dry part of the lane
    float capacity;        // oil a ring cell holds before it stops taking more up
    float flareDegPerRev;  // how far the track moves across the ball each revolution (track flare)
    float soak;            // share of the surface oil soaked in between two throws
    float gripLoss;        // friction lost where the touching ring is full of oil
};

// Tuned so 30 reactive throws (3 games) at 17 mph / 350 rpm leave the track from 10 to 35 ft with about 60 % of
// its oil (tools/tests/oil). Reactive resin soaks oil up (the track dries fastest), urethane takes less and carries more down, plastic barely
// takes any and pushes what it takes down the lane.
inline const CoverParams &Params(int cover) {
    static const CoverParams k[3] = {
        { 0.140f, 0.120f, 0.10f, 50.0f, 2.0f, 0.35f, 0.20f },   // reactive
        { 0.090f, 0.030f, 0.16f, 35.0f, 1.2f, 0.10f, 0.15f },   // urethane
        { 0.040f, 0.005f, 0.22f, 20.0f, 0.3f, 0.02f, 0.10f },   // plastic
    };
    return k[cover >= 0 && cover <= 2 ? cover : 0];
}

// A cover with its surface (2.0.1's grit): smooth 0 a 500-grit sanding, 1 polished, 0.5 the middle the tuning above
// had (1500-2000 grit). A rougher surface lifts more oil off the lane and soaks more in (bigger "teeth", more surface)
// and grips through oil better; a polished one skids on it, carries less and loses more grip when it's oily (Storm:
// "lower grit = earlier friction, polish = delayed response"). Up to 25-30 % either way.
inline CoverParams ParamsFor(int cover, float smooth) {
    CoverParams p = Params(cover);
    float k = fminf(1.f, fmaxf(0.f, smooth)) - 0.5f;   // -0.5 rough .. +0.5 polished
    p.pick *= 1.f - 0.5f * k;                          // 1.25 .. 0.75
    p.absorb *= 1.f - 0.6f * k;                        // 1.3 .. 0.7
    p.gripLoss *= 1.f + 0.4f * k;                      // 0.8 .. 1.2
    return p;
}

enum { RING_LON = 32, RING_LAT = 16, RING_CELLS = RING_LON * RING_LAT, MAX_RING_STEPS = 36, MAX_SAMPLES = 128 };

struct Lane { float *cells; int boards, rows; float width, length; };   // cells: the game's OilMatrix data

struct BallOil {
    float ring[RING_CELLS];   // oil on the ball's surface, in its own frame (lon = atan2(y, x), lat = asin(z))
    double absorbed;          // oil soaked into the cover so far (for the books: lane + ball + absorbed is constant)
    float grip;               // friction factor from the oil on the touching ring (1 = clean)
    float flareDeg;           // how far flare has moved the track this throw
};

// One frame of the ball, relative to the lane: x across from its centre, y down from the foul line, z the ball
// centre's height above the lane surface. rot: ball -> world quaternion (x, y, z, w). omega: rad/s, world frame.
struct Frame { float pos[3], vel[3], omega[3], rot[4]; float dt, radius; };

struct Totals { double picked = 0, absorbed = 0, laid = 0; float grip = 1; int steps = 0, subSteps = 0; };

inline void BallOilClear(BallOil &b) {
    memset(b.ring, 0, sizeof(b.ring));
    b.absorbed = 0;
    b.grip = 1;
    b.flareDeg = 0;
}

inline double LaneSum(const Lane &l) {
    double s = 0;
    for (int i = 0; l.cells && i < l.boards * l.rows; i++) s += l.cells[i];
    return s;
}
inline double BallSum(const BallOil &b) {
    double s = 0;
    for (int i = 0; i < RING_CELLS; i++) s += b.ring[i];
    return s;
}

// ---- small vector helpers
inline float Len3(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
inline void Cross(const float a[3], const float b[3], float o[3]) {
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
// v by the inverse of q (world -> ball frame)
inline void RotInv(const float q[4], const float v[3], float o[3]) {
    float u[3] = { -q[0], -q[1], -q[2] }, w = q[3], t[3], c[3];
    Cross(u, v, t);
    for (int i = 0; i < 3; i++) t[i] *= 2;
    Cross(u, t, c);
    for (int i = 0; i < 3; i++) o[i] = v[i] + w * t[i] + c[i];
}
// p about the unit axis a by angle th (Rodrigues)
inline void Turn(const float p[3], const float a[3], float th, float o[3]) {
    float c = cosf(th), s = sinf(th), ap[3], d = a[0] * p[0] + a[1] * p[1] + a[2] * p[2];
    Cross(a, p, ap);
    for (int i = 0; i < 3; i++) o[i] = p[i] * c + ap[i] * s + a[i] * d * (1 - c);
}
// the surface cell for a direction in the ball's frame
inline int RingIndex(const float d[3]) {
    const float PI = 3.14159265f;
    float n = Len3(d);
    if (!(n > 1e-6f)) return 0;
    float lon = atan2f(d[1], d[0]), z = d[2] / n;
    float lat = asinf(z < -1 ? -1 : z > 1 ? 1 : z);
    int i = (int)floorf((lon + PI) / (2 * PI) * RING_LON), j = (int)floorf((lat + PI / 2) / PI * RING_LAT);
    i = ((i % RING_LON) + RING_LON) % RING_LON;
    j = j < 0 ? 0 : j >= RING_LAT ? RING_LAT - 1 : j;
    return j * RING_LON + i;
}
inline float Clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

inline bool OnLane(const Lane &l, const Frame &f, float r) {
    return f.pos[2] <= r + 0.02f && fabsf(f.pos[0]) <= l.width / 2 && f.pos[1] >= 0 && f.pos[1] <= l.length;
}

// The ball's contact from frame a to frame b: wears the lane and the ball (see the top of the file).
inline Totals Step(Lane &lane, BallOil &ball, int cover, float wearScale, const Frame &a, const Frame &b, float smooth = 0.5f) {
    Totals t;
    t.grip = ball.grip;
    if (!lane.cells || lane.boards <= 0 || lane.rows <= 0 || lane.width <= 0 || lane.length <= 0) return t;
    const CoverParams P = ParamsFor(cover, smooth);
    const float PI2 = 6.2831853f;
    float r = b.radius > 0.05f ? b.radius : 0.1085f;
    if (!OnLane(lane, a, r) || !OnLane(lane, b, r)) return t;       // in the air, in the gutter, off either end
    float dx = b.pos[0] - a.pos[0], dy = b.pos[1] - a.pos[1], seg = sqrtf(dx * dx + dy * dy);
    if (!(seg > 1e-5f) || seg > 2.0f) return t;                     // not moving, or put somewhere else
    float v = sqrtf(b.vel[0] * b.vel[0] + b.vel[1] * b.vel[1]);
    if (!(v > 0.3f)) return t;
    float w = Len3(a.omega);
    if (!(w >= 0) || !(w < 1e6f)) w = 0;
    float dt = a.dt > 0 ? a.dt : seg / v;
    float rowLen = lane.length / lane.rows, boardW = lane.width / lane.boards;

    float turn = w * dt, ringTurn = fminf(turn, PI2);                 // a full turn at most: the ring repeats
    int ringSteps = (int)ceilf(ringTurn / (PI2 / 36));
    if (ringSteps > MAX_RING_STEPS) ringSteps = MAX_RING_STEPS;
    int laneSteps = (int)ceilf(fmaxf(fabsf(dy) / rowLen, fabsf(dx) / boardW));
    int n = laneSteps > ringSteps ? laneSteps : ringSteps;
    if (n < 1) n = 1;
    if (n > MAX_SAMPLES) n = MAX_SAMPLES;
    t.steps = n;
    t.subSteps = ringSteps;

    // where the ball touches, in its own frame, at the start of the frame, and its spin axis there
    const float down[3] = { 0, 0, -1 };
    float p0[3], axis[3] = { 0, 0, 0 };
    RotInv(a.rot, down, p0);
    if (w > 1e-3f) {
        float wn[3] = { a.omega[0] / w, a.omega[1] / w, a.omega[2] / w };
        RotInv(a.rot, wn, axis);
    }
    float ds = seg / n, arc = ringTurn / n, cellArc = PI2 / RING_LON;
    float speedF = Clampf(sqrtf(7.6f / v), 0.6f, 1.6f);
    float revF = Clampf(sqrtf(w * r / v), 0.55f, 1.8f);
    float pickF = P.pick * (ds / rowLen) * speedF * revF * wearScale;
    float contact = Clampf(fmaxf(arc, ds / r) / cellArc, 0.0f, 1.0f);   // how much of a ring cell each sample is
    float layF = Clampf(P.lay * contact * wearScale, 0.0f, 0.9f);
    float flareNow = ball.flareDeg, flarePerRad = P.flareDegPerRev / PI2;
    double gripSum = 0;

    for (int k = 0; k < n; k++) {
        float tk = (k + 0.5f) / n;
        float x = a.pos[0] + dx * tk, y = a.pos[1] + dy * tk;
        float u = (x + lane.width / 2) / lane.width * lane.boards;
        int row = (int)lroundf(y / lane.length * lane.rows);
        row = row < 0 ? 0 : row >= lane.rows ? lane.rows - 1 : row;
        int c0 = (int)floorf(u);
        float fu = u - c0, w0 = 1 - fu, w1 = fu;
        int c1 = c0 + 1;
        if (c0 < 0) { c0 = 0; w0 = 1; w1 = 0; c1 = 0; }
        if (c1 >= lane.boards) { c1 = lane.boards - 1; if (c0 >= lane.boards) c0 = lane.boards - 1; }
        float *o0 = &lane.cells[c0 * lane.rows + row], *o1 = &lane.cells[c1 * lane.rows + row];

        // the touched ring cell: the contact turned back by the spin so far, then moved across by flare
        float p[3] = { p0[0], p0[1], p0[2] };
        if (w > 1e-3f) Turn(p0, axis, -ringTurn * tk, p);
        float fl = Clampf(flareNow + flarePerRad * turn * tk, 0, 60) * 0.017453293f;
        if (fl > 0) {
            float tang[3];
            Cross(axis, p, tang);
            float tl = Len3(tang);
            if (tl > 1e-4f) {
                for (int i = 0; i < 3; i++) tang[i] /= tl;
                float q[3];
                Turn(p, tang, fl, q);
                memcpy(p, q, sizeof(q));
            }
        }
        float &ring = ball.ring[RingIndex(p)];

        // pickup: lane -> ball
        float f = Clampf(pickF * fmaxf(0.0f, 1 - ring / P.capacity), 0.0f, 0.5f);
        float take0 = *o0 * w0 * f, take1 = (c1 != c0) ? *o1 * w1 * f : 0;
        *o0 -= take0;
        if (c1 != c0) *o1 -= take1;
        ring += take0 + take1;
        t.picked += take0 + take1;

        // laydown: ball -> lane, more where the lane is drier
        float o = w0 * *o0 + (c1 != c0 ? w1 * *o1 : 0);
        float dry = 1 - o / (o + 10);
        float dep = ring * layF * dry;
        float put0 = fminf(dep * (c1 != c0 ? w0 : 1), fmaxf(0.0f, 99.99f - *o0));
        float put1 = c1 != c0 ? fminf(dep * w1, fmaxf(0.0f, 99.99f - *o1)) : 0;
        *o0 += put0;
        if (c1 != c0) *o1 += put1;
        ring -= put0 + put1;
        t.laid += put0 + put1;

        gripSum += 1 - P.gripLoss * Clampf(ring / P.capacity, 0, 1);
    }

    // absorption: the whole surface, per metre rolled
    float keep = expf(-P.absorb * seg);
    double lost = 0;
    for (int i = 0; i < RING_CELLS; i++) { double l = ball.ring[i] * (1 - keep); ball.ring[i] -= (float)l; lost += l; }
    ball.absorbed += lost;
    t.absorbed = lost;

    ball.flareDeg = Clampf(flareNow + flarePerRad * turn, 0, 60);
    float target = (float)(gripSum / n);
    ball.grip += Clampf(target - ball.grip, -0.03f, 0.03f);
    t.grip = ball.grip;
    return t;
}

// Between two throws: some of the surface oil soaks in; the track starts from its place again.
inline void BetweenThrows(BallOil &ball, int cover) {
    float s = Params(cover).soak;
    double lost = 0;
    for (int i = 0; i < RING_CELLS; i++) { double l = ball.ring[i] * s; ball.ring[i] -= (float)l; lost += l; }
    ball.absorbed += lost;
    ball.flareDeg = 0;
}

// The oil on the ball as a picture for the ring overlay: w x h RGBA, the top row first, equirectangular in the ball's
// frame (x across: longitude, down: latitude from +z to -z), a dark oil sheen, more opaque where there's more oil,
// smoothed between cells (and round the seam), see-through where the ball is clean.
inline void RingTexture(const BallOil &b, int cover, unsigned char *rgba, int w, int h) {
    float cap = Params(cover).capacity;
    for (int y = 0; y < h; y++) {
        float fy = (float)(h - 1 - y + 0.5f) / h * RING_LAT - 0.5f;
        int j0 = (int)floorf(fy);
        float ty = fy - j0;
        int j1 = j0 + 1;
        j0 = j0 < 0 ? 0 : j0 >= RING_LAT ? RING_LAT - 1 : j0;
        j1 = j1 < 0 ? 0 : j1 >= RING_LAT ? RING_LAT - 1 : j1;
        for (int x = 0; x < w; x++) {
            float fx = (x + 0.5f) / w * RING_LON - 0.5f;
            int i0 = (int)floorf(fx);
            float tx = fx - i0;
            int i1 = ((i0 + 1) % RING_LON + RING_LON) % RING_LON;
            i0 = (i0 % RING_LON + RING_LON) % RING_LON;
            float v = (b.ring[j0 * RING_LON + i0] * (1 - tx) + b.ring[j0 * RING_LON + i1] * tx) * (1 - ty) +
                      (b.ring[j1 * RING_LON + i0] * (1 - tx) + b.ring[j1 * RING_LON + i1] * tx) * ty;
            float a = cap > 0 ? v / cap : 0;
            a = a < 0.02f ? 0 : a > 1 ? 1 : a;
            unsigned char *p = rgba + ((size_t)y * w + x) * 4;
            p[0] = 70; p[1] = 46; p[2] = 16;
            p[3] = (unsigned char)lroundf(a * 170);
        }
    }
}

}  // namespace ow
