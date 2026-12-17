// BowlingPlus - drilling a custom ball: where its design sits under the game's finger holes and pin.
//
// The game draws the grip and the pin itself, the same on every ball: meshes of their own (ball_holes,
// ball_holes_thumbs, cut_holes, ball_pin1 / ball_pin2) at the ball's centre, the pin just below the two finger holes on
// the thumb's side (pin down). Measured from the game's files (VERIFIED_NOTES.md, the 3D ball's grip; directions in
// the OBJ frame of BPBallDirAt). A custom ball's sheet is made with its photo's front at (0, 0, -1) and up (0, 1, 0)
// (the "base" sheet); a drill turns it so the photo's front and up go where the player puts them, and says pin down
// (the game's pin, the box's numbers) or pin up (the pin drawn above the fingers, and the core's differential raised
// as Storm's layout model does: 0.051 to about 0.057 for a 15 lb core, so Hook follows it and Length doesn't).
// Pure: the tests (tools/tests/balltex) and both platforms' builds use it; CustomBalls.inc keeps it with each ball.
#pragma once
#include "BallImport.h"
#include "BallTexture.h"
#include <math.h>
#include <algorithm>

enum { BP_PIN_DOWN = 0, BP_PIN_UP = 1 };

// Where a ball's design sits: its photo's front and up on the ball (OBJ frame, unit, at right angles); where the pin is
// (the game's own spot, (0, 0, 1), pin down; anywhere the player drags it); and no thumb hole (two-handed bowlers
// don't drill one). Not set: a ball saved before drilling (it gets BPDrillDefault once); the canonical turn is the
// photo's own.
struct BPBallDrill {
    bool set = false;
    float front[3] = { 0, 0, -1 }, up[3] = { 0, 1, 0 };
    float pin[3] = { 0, 0, 1 };
    bool noThumb = false;
    int surface = 0;   // 2.0.1: 0 its box finish, a grit (360 to 5000, Abralon), or BP_SURFACE_POLISHED
};
enum { BP_SURFACE_BOX = 0, BP_SURFACE_POLISHED = -1 };

inline void BPV3Norm(float v[3]) {
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-9f) for (int i = 0; i < 3; i++) v[i] /= l;
}
inline void BPV3Cross(const float a[3], const float b[3], float o[3]) {
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
inline float BPV3Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The grip as the game draws it (the meshes' parts, measured): the two finger holes, their middle, the thumb hole, and
// the pin for a layout. Angular radii for drawing them: fingers 5.5 degrees, thumb 8, pin 2.8.
inline void BPGripFinger(int i, float o[3]) { o[0] = i ? -0.19f : 0.19f; o[1] = -0.19f; o[2] = 0.963f; BPV3Norm(o); }
inline void BPGripFingersMid(float o[3]) { o[0] = 0; o[1] = -0.19f; o[2] = 0.982f; BPV3Norm(o); }
inline void BPGripThumb(float o[3]) { o[0] = 0.03f; o[1] = 0.906f; o[2] = 0.423f; BPV3Norm(o); }

// No thumb hole: a patch of the ball's own surface over the thumb (the game cuts its holes with a mask the phone can't
// edit; drawn before it, the patch hides the hole). Unity's frame of the ball mesh (x = -OBJ x).
struct BPPlugMesh { std::vector<float> pos, nrm, uv; std::vector<int> tris; };

// Where a direction (OBJ frame, unit) is on one chosen disc of the sheet (side 0: x < 0's, 1: x > 0's; a direction
// just past the equator lands just outside that disc): BPBallUVAt with the disc picked.
inline void BPBallUVOn(const float d[3], int side, float &u, float &v) {
    const float R = 0.2467f, cu = 0.752f;
    float lon = atan2f(d[2], d[1]);
    float rho = acosf(std::max(-1.f, std::min(1.f, side ? d[0] : -d[0]))) / 1.5707963f * R;
    if (!side) { u = cu - rho * cosf(lon); v = 0.753f + rho * sinf(lon); }
    else { u = cu + rho * cosf(lon); v = 0.245f + rho * sinf(lon); }
}

// The plug: rings out to 15 degrees round the thumb (its mask is within 11) at radius 0.1082 (the ball's surface is
// 0.108, the thumb insert's rim 0.1084), one vertex per triangle corner; triangles crossing the sheet discs' seam
// (OBJ x = 0: the thumb sits on it) are cut there, so each piece takes its UVs from one disc; all face outwards (Unity's
// front face: (b - a) x (c - a) away from the centre).
inline void BPThumbPlug(BPPlugMesh &m) {
    const int NR = 6, NS = 36;
    const float R = 0.1082f, half = 15.f * 0.01745329f;
    float t[3];
    BPGripThumb(t);
    float tu[3] = { -t[0], t[1], t[2] };
    float ref[3] = { 1, 0, 0 }, e1[3], e2[3];
    BPV3Cross(tu, ref, e1); BPV3Norm(e1);
    BPV3Cross(tu, e1, e2); BPV3Norm(e2);
    auto at = [&](int i, int j, float o[3]) {
        float th = half * i / NR, ph = 6.2831853f * j / NS;
        for (int k = 0; k < 3; k++) o[k] = cosf(th) * tu[k] + sinf(th) * (cosf(ph) * e1[k] + sinf(ph) * e2[k]);
    };
    m = BPPlugMesh();
    auto emit = [&](const float *a, const float *b, const float *c, int side) {   // unit directions (Unity frame)
        const float *p[3] = { a, b, c };
        float e1v[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, e2v[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] }, n[3];
        BPV3Cross(e1v, e2v, n);
        float mid[3] = { a[0] + b[0] + c[0], a[1] + b[1] + c[1], a[2] + b[2] + c[2] };
        if (BPV3Dot(n, mid) < 0) std::swap(p[1], p[2]);
        for (int k = 0; k < 3; k++) {
            float d[3] = { p[k][0], p[k][1], p[k][2] };
            BPV3Norm(d);
            m.tris.push_back((int)(m.pos.size() / 3));
            for (int c2 = 0; c2 < 3; c2++) { m.pos.push_back(d[c2] * R); m.nrm.push_back(d[c2]); }
            float obj[3] = { -d[0], d[1], d[2] }, u, v;
            BPBallUVOn(obj, side, u, v);
            m.uv.push_back(u); m.uv.push_back(v);
        }
    };
    // a triangle, cut at x = 0 when it crosses (Unity x > 0 is OBJ x < 0: disc 0)
    auto tri = [&](const float *a, const float *b, const float *c) {
        const float *p[3] = { a, b, c };
        int pos = (a[0] > 0) + (b[0] > 0) + (c[0] > 0);
        if (pos == 3 || pos == 0) { emit(a, b, c, pos == 3 ? 0 : 1); return; }
        // the lone vertex (on its own side) and the two others
        int lone = 0;
        for (int k = 0; k < 3; k++) if ((p[k][0] > 0) == (pos == 1)) lone = k;
        const float *L = p[lone], *P1 = p[(lone + 1) % 3], *P2 = p[(lone + 2) % 3];
        float q1[3], q2[3];
        float s1 = L[0] / (L[0] - P1[0]), s2 = L[0] / (L[0] - P2[0]);
        for (int k = 0; k < 3; k++) { q1[k] = L[k] + (P1[k] - L[k]) * s1; q2[k] = L[k] + (P2[k] - L[k]) * s2; }
        q1[0] = q2[0] = 0;
        int loneSide = L[0] > 0 ? 0 : 1;
        emit(L, q1, q2, loneSide);
        emit(q1, P1, P2, 1 - loneSide);
        emit(q1, P2, q2, 1 - loneSide);
    };
    float c0[3];
    at(0, 0, c0);
    for (int j = 0; j < NS; j++) {
        float a[3], b[3];
        at(1, j, a); at(1, j + 1, b);
        tri(c0, a, b);
        for (int i = 1; i < NR; i++) {
            float p00[3], p01[3], p10[3], p11[3];
            at(i, j, p00); at(i, j + 1, p01); at(i + 1, j, p10); at(i + 1, j + 1, p11);
            tri(p00, p10, p11);
            tri(p00, p11, p01);
        }
    }
}
// pin down: the game's own pin, (0, 0, 1), about 11 degrees from the fingers' middle on the thumb's side; pin up: as
// far the other way, 24 degrees from it, past the fingers (about 1.7 inches from the game's pin on a real ball)
inline void BPGripPin(int layout, float o[3]) {
    float a = layout == BP_PIN_UP ? -24.f * 0.0174533f : 0.f;
    o[0] = 0; o[1] = sinf(a); o[2] = cosf(a);
}

// Every custom ball's starting place: its photo's front (the logo) just above the finger holes, away from the thumb
// (50 degrees from the pin, about 39 from the fingers' middle, so a big logo's letters clear the holes and pin up's
// pin), its top pointing away from the grip: as a ball is usually drilled with the logo above the fingers. Pin down,
// the game's own pin.
inline void BPDrillDefault(BPBallDrill &d) {
    const float a = 50.f * 0.0174533f;
    d.set = true;
    d.front[0] = 0; d.front[1] = -sinf(a); d.front[2] = cosf(a);
    d.up[0] = 0; d.up[1] = -cosf(a); d.up[2] = -sinf(a);
    BPGripPin(BP_PIN_DOWN, d.pin);
}

// 2.0.3: a ball whose own pin is known on its photo (BPBallSpec.pin, the base frame) starts with that pin on the game's
// pin (pin down), the photo's top toward the finger holes (its logo, under the pin on the photo, then lies toward the
// thumb, clear of the holes): the turn taking the photo's pin to the game's, its up to (0, -1, 0).
inline void BPDrillDefaultPin(BPBallDrill &d, const float basePin[3]) {
    float bp[3] = { basePin[0], basePin[1], basePin[2] };
    BPV3Norm(bp);
    const float yb[3] = { 0, 1, 0 }, xb[3] = { 1, 0, 0 };
    const float *ref = fabsf(BPV3Dot(bp, yb)) > 0.99f ? xb : yb;
    float ub[3], wb[3], r = BPV3Dot(ref, bp);
    for (int i = 0; i < 3; i++) ub[i] = ref[i] - r * bp[i];
    BPV3Norm(ub);
    BPV3Cross(bp, ub, wb);
    const float P[3] = { 0, 0, 1 }, Y[3] = { 0, -1, 0 }, W[3] = { 1, 0, 0 };   // (W = P x Y)
    auto turn = [&](const float v[3], float o[3]) {
        float a = BPV3Dot(v, bp), b = BPV3Dot(v, ub), c = BPV3Dot(v, wb);
        for (int i = 0; i < 3; i++) o[i] = a * P[i] + b * Y[i] + c * W[i];
    };
    const float zb[3] = { 0, 0, 1 };
    float fz[3];
    turn(zb, fz);
    turn(yb, d.up);
    for (int i = 0; i < 3; i++) d.front[i] = -fz[i];   // (the base's +z is the photo's back)
    d.set = true;
    BPGripPin(BP_PIN_DOWN, d.pin);
}

// Where a ball starts: at its own pin when its spec knows it, else where every ball does.
inline void BPDrillDefaultFor(BPBallDrill &d, const BPBallSpec &s) {
    if (s.pinKnown) BPDrillDefaultPin(d, s.pin);
    else BPDrillDefault(d);
}

// The pin put at a layout's spot (pin down: the game's own; pin up: past the fingers).
inline void BPDrillPinPreset(BPBallDrill &d, int layout) { BPGripPin(layout, d.pin); }

// How far the pin is past the finger holes' middle, away from the thumb (degrees; the game's spot about -11, pin up's
// +13): its distance from the thumb hole beyond the fingers'.
inline float BPDrillPinPast(const float pin[3]) {
    float m[3], t[3];
    BPGripFingersMid(m);
    BPGripThumb(t);
    auto ang = [](const float *a, const float *b) { return acosf(std::max(-1.f, std::min(1.f, BPV3Dot(a, b)))) * 57.29578f; };
    return ang(pin, t) - ang(m, t);
}

// A drill's layout, for its name: pin up once the pin is past the fingers' middle, pin down otherwise.
inline int BPDrillLayout(const BPBallDrill &d) { return BPDrillPinPast(d.pin) > 0 ? BP_PIN_UP : BP_PIN_DOWN; }

// A ball direction (OBJ frame) to the direction on the base sheet (the photo's own turn) that shows there.
inline void BPDrillToBase(const BPBallDrill &d, const float dir[3], float o[3]) {
    float rt[3];
    BPV3Cross(d.up, d.front, rt);   // as BPBallSheet: right = up x front
    float a = BPV3Dot(dir, d.front), b = BPV3Dot(dir, d.up), c = BPV3Dot(dir, rt);
    // base: front (0, 0, -1), up (0, 1, 0), right = up x front = (-1, 0, 0)
    o[0] = -c; o[1] = b; o[2] = -a;
}

// Turns the design (its front and up) about an axis (unit) by an angle (radians), keeping them at right angles.
inline void BPDrillTurn(BPBallDrill &d, const float axis[3], float angle) {
    auto rot = [&](float v[3]) {
        float k[3] = { axis[0], axis[1], axis[2] }, kv[3];
        BPV3Norm(k);
        BPV3Cross(k, v, kv);
        float kd = BPV3Dot(k, v), c = cosf(angle), s = sinf(angle), o[3];
        for (int i = 0; i < 3; i++) o[i] = v[i] * c + kv[i] * s + k[i] * kd * (1 - c);
        for (int i = 0; i < 3; i++) v[i] = o[i];
    };
    rot(d.front);
    rot(d.up);
    BPV3Norm(d.front);
    float fd = BPV3Dot(d.up, d.front);
    for (int i = 0; i < 3; i++) d.up[i] -= fd * d.front[i];
    BPV3Norm(d.up);
}

// The drill screen's two views: 0 looks straight at the grip (between the fingers and the thumb), the fingers at the
// top as a layout is drawn; 1 the other side of the ball. fwd: the ball direction facing you; up: the picture's up.
inline void BPDrillView(int side, float fwd[3], float up[3]) {
    float f[3], t[3];
    BPGripFingersMid(f);
    BPGripThumb(t);
    float g[3] = { f[0] + t[0], f[1] + t[1], f[2] + t[2] };
    BPV3Norm(g);
    float u[3] = { f[0] - t[0], f[1] - t[1], f[2] - t[2] };   // towards the fingers
    float gd = BPV3Dot(u, g);
    for (int i = 0; i < 3; i++) u[i] -= gd * g[i];
    BPV3Norm(u);
    for (int i = 0; i < 3; i++) { fwd[i] = side ? -g[i] : g[i]; up[i] = u[i]; }
}

// A drag on a view (dx right, dy down, in pixels; R the ball's radius there): the design under the grip goes with
// the finger.
inline void BPDrillDrag(BPBallDrill &d, int side, float dx, float dy, float R) {
    if (R <= 0) return;
    float fwd[3], up[3], ra[3];
    BPDrillView(side, fwd, up);
    BPV3Cross(up, fwd, ra);
    if (dx != 0) BPDrillTurn(d, up, dx / R);
    if (dy != 0) BPDrillTurn(d, ra, dy / R);
}

// A twist (degrees): the design turned round the pin.
inline void BPDrillTwist(BPBallDrill &d, float degrees) {
    float p[3] = { d.pin[0], d.pin[1], d.pin[2] };
    BPDrillTurn(d, p, degrees * 0.0174533f);
}

// A drag on a view moving the pin instead of the design: it goes with the finger, the design stays.
inline void BPDrillDragPin(BPBallDrill &d, int side, float dx, float dy, float R) {
    if (R <= 0) return;
    float fwd[3], up[3], ra[3];
    BPDrillView(side, fwd, up);
    BPV3Cross(up, fwd, ra);
    BPBallDrill p;   // the pin turned as a design's front would be
    for (int i = 0; i < 3; i++) p.front[i] = d.pin[i];
    float any[3] = { 1, 0, 0 };
    if (fabsf(BPV3Dot(any, d.pin)) > 0.9f) { any[0] = 0; any[1] = 1; }
    BPV3Cross(d.pin, any, p.up);
    BPV3Norm(p.up);
    if (dx != 0) BPDrillTurn(p, up, dx / R);
    if (dy != 0) BPDrillTurn(p, ra, dy / R);
    for (int i = 0; i < 3; i++) d.pin[i] = p.front[i];
}

// The sheet's colour (RGBA, blended) in a ball direction: its right half, as the game shows a ball.
inline void BPBallSheetSampleDir(const BPImage &sheet, const float d[3], float o[4]) {
    float u, v;
    BPBallUVAt(d, u, v);
    BPSample(sheet, u * sheet.w, (1.f - v) * sheet.h, o);
}

// The base sheet turned by a drill: each texel the base's colour where the drill puts it, alpha (the shine) kept.
inline BPImage BPDrillSheet(const BPImage &base, const BPBallDrill &d) {
    BPImage sheet;
    const int size = base.w;
    sheet.make(size, size);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float u = (x + 0.5f) / size, v = 1.f - (y + 0.5f) / size, dir[3], b[3], s[4];
            uint8_t *p = sheet.at(x, y);
            if (!BPBallDirAt(u < 0.5f ? u + 0.504f : u, v, dir)) { memcpy(p, base.at(x, y), 4); continue; }
            BPDrillToBase(d, dir, b);
            BPBallSheetSampleDir(base, b, s);
            for (int q = 0; q < 4; q++) p[q] = (uint8_t)std::min(255.f, std::max(0.f, s[q] + 0.5f));
        }
    return sheet;
}

// What the grip draws over a ball direction: the holes dark with a lighter rim (no thumb hole if the drill has none),
// the pin red where the drill has it; alpha 0 elsewhere.
inline float BPDrillGripAt(const float d[3], const BPBallDrill &grip, float rgb[3]) {
    auto ang = [&](const float *c) { return acosf(std::max(-1.f, std::min(1.f, BPV3Dot(d, c)))) * 57.29578f; };
    auto edge = [](float a, float r) { return std::min(1.f, std::max(0.f, (r - a) / 0.6f)); };
    float f0[3], f1[3], t[3];
    BPGripFinger(0, f0); BPGripFinger(1, f1); BPGripThumb(t);
    float ap = ang(grip.pin);
    if (ap < 3.4f) {   // red, with a dark ring so it shows on any cover (and on a red logo)
        bool ring = ap > 2.2f;
        rgb[0] = ring ? 20.f : 225.f; rgb[1] = ring ? 20.f : 38.f; rgb[2] = ring ? 24.f : 34.f;
        return edge(ap, 2.8f);
    }
    struct H { const float *c; float r; } holes[3] = { { f0, 5.5f }, { f1, 5.5f }, { t, grip.noThumb ? -1.f : 8.f } };
    for (const H &h : holes) {
        float a = ang(h.c);
        if (a >= h.r + 0.6f) continue;
        bool rim = a > h.r * 0.78f;
        rgb[0] = rim ? 70.f : 22.f; rgb[1] = rim ? 72.f : 22.f; rgb[2] = rim ? 78.f : 26.f;
        return edge(a, h.r);
    }
    return 0.f;
}

// The drill screen's picture: the sheet (RGBA, size x size) on a lit ball seen from fwd (up: the picture's up), turned
// by the drill when one is given (the sheet is then the base), with the game's grip and pin drawn over it as grip has
// them. out: RGBA (w x h), see-through round the ball.
inline void BPDrillRender(const uint8_t *sheet, int size, const BPBallDrill *turn, const BPBallDrill &grip, const float fwd[3], const float up[3], float R,
                          uint8_t *out, int w, int h) {
    float ra[3];
    BPV3Cross(up, fwd, ra);
    const float cx = w * 0.5f, cy = h * 0.5f, L[3] = { -0.45f, 0.55f, 0.70f };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = out + ((size_t)y * w + x) * 4;
            float nx = (x + 0.5f - cx) / R, ny = (cy - y - 0.5f) / R, rr = nx * nx + ny * ny;
            if (rr >= 1.f) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
            float nz = sqrtf(1.f - rr), d[3], b[3], t[4], g[3];
            for (int q = 0; q < 3; q++) d[q] = nx * ra[q] + ny * up[q] + nz * fwd[q];
            if (turn) BPDrillToBase(*turn, d, b);
            else for (int q = 0; q < 3; q++) b[q] = d[q];
            float u, v;
            BPBallUVAt(b, u, v);
            BPSampleRaw(sheet, size, u * size, (1.f - v) * size, t);
            float a = BPDrillGripAt(d, grip, g);
            for (int q = 0; q < 3; q++) t[q] = t[q] * (1 - a) + g[q] * a;
            float lam = std::max(0.f, nx * L[0] + ny * L[1] + nz * L[2]);
            float shade = 0.45f + 0.62f * lam, spec = powf(lam, 40.f) * 0.3f;
            for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, t[q] * shade + 255.f * spec);
            p[3] = (uint8_t)(255.f * std::min(1.f, (1.f - sqrtf(rr)) * R));
        }
}

// The spec the game's numbers come from with the pin there: pin up raises the core's differential by Storm's model
// (0.057 / 0.051, docs/BALL_LIBRARY.md); the game's own spot (pin down, where it draws every ball, whose numbers the
// import's fit matches to the box's) and anywhere nearer the thumb keep the box's; between them it rises evenly with
// how far past the fingers the pin is.
inline BPBallSpec BPBallLayoutSpec(const BPBallSpec &s, const float pin[3]) {
    float p0[3], p1[3];
    BPGripPin(BP_PIN_DOWN, p0);
    BPGripPin(BP_PIN_UP, p1);
    float s0 = BPDrillPinPast(p0), s1 = BPDrillPinPast(p1), k = std::min(1.f, std::max(0.f, (BPDrillPinPast(pin) - s0) / (s1 - s0)));
    BPBallSpec o = s;
    o.diff = s.diff * (1.f + k * (0.057f / 0.051f - 1.f));
    return o;
}

// Kept with each ball in balls.json: {"front": [x, y, z], "up": [...], "pin": [...], "layout": "down" | "up" (its
// name), "noThumb": true (only when so)}. A drill saved before the pin could move has only "layout".
// The spec a drilled ball rolls with: its pin's layout (BPBallLayoutSpec) and its surface in place of the box finish.
inline BPBallSpec BPBallDrillSpec(const BPBallSpec &spec, const BPBallDrill &d) {
    BPBallSpec s = BPBallLayoutSpec(spec, d.pin);
    if (d.surface == BP_SURFACE_POLISHED) s.finish = "Polished";
    else if (d.surface > 0) s.finish = Fmt("%d-grit Abralon", d.surface);
    return s;
}

// The drill screen's name for a surface ("Box (3000-grit Abralon)", "1000 grit", "Polished").
inline Str BPSurfaceName(int surface, const Str &boxFinish) {
    if (surface == BP_SURFACE_POLISHED) return "Polished";
    if (surface > 0) return Fmt("%d grit", surface);
    return boxFinish.empty() ? Str("Box finish") : "Box (" + boxFinish + ")";
}

inline Json BPDrillJson(const BPBallDrill &d) {
    Json j = Json::Obj(), f = Json::Arr(), u = Json::Arr(), p = Json::Arr();
    for (int i = 0; i < 3; i++) { f.push(Json::Num_(d.front[i])); u.push(Json::Num_(d.up[i])); p.push(Json::Num_(d.pin[i])); }
    j.set("front", f);
    j.set("up", u);
    j.set("pin", p);
    j.set("layout", BPDrillLayout(d) == BP_PIN_UP ? "up" : "down");
    if (d.noThumb) j.set("noThumb", Json::Bool_(true));
    if (d.surface) j.set("surface", (double)d.surface);
    return j;
}
inline BPBallDrill BPDrillFrom(const Json &j) {
    BPBallDrill d;
    if (!j.isObj() || j["front"].items().size() != 3 || j["up"].items().size() != 3) return d;
    for (int i = 0; i < 3; i++) { d.front[i] = j["front"].items()[i].f(); d.up[i] = j["up"].items()[i].f(); }
    BPV3Norm(d.front);
    float fd = BPV3Dot(d.up, d.front);
    for (int i = 0; i < 3; i++) d.up[i] -= fd * d.front[i];
    BPV3Norm(d.up);
    if (j["pin"].items().size() == 3) {
        for (int i = 0; i < 3; i++) d.pin[i] = j["pin"].items()[i].f();
        BPV3Norm(d.pin);
    } else BPGripPin(j["layout"].str() == "up" ? BP_PIN_UP : BP_PIN_DOWN, d.pin);
    d.noThumb = j["noThumb"].truthy();
    d.surface = j["surface"].i();
    if (d.surface != BP_SURFACE_POLISHED && (d.surface < 0 || (d.surface > 0 && (d.surface < 100 || d.surface > 10000)))) d.surface = 0;
    d.set = true;
    return d;
}
