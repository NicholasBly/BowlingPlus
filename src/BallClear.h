// BowlingPlus - a clear ball (2.0.3): a see-through shell with its core inside, as Lane #1's Crystal Bomb (a clear
// polyester shell round a blue diamond core, its yellow pin running from the core's top to the surface).
//
// The game draws every ball with one shader (Legacy Shaders/Reflective/Diffuse, its sheet's alpha the shine) and has
// no core inside the ball mesh. A clear ball's sphere gets one of the game's see-through shaders instead
// (Reflective/Transparent/Diffuse, the game's glass, "Steklo 1"; VERIFIED_NOTES.md), its sheet's alpha then the
// shell's opacity: the maker's logo opaque, the rest nearly clear glass. Inside it, our own mesh: the core (a gem cut
// round the pin's axis: a flat table on the pin's side, a crown of facets down to the girdle, its widest part, and a
// long point away from the pin) and the pin's rod, both opaque, drawn before the shell.
// Pure: the tests (tools/tests/ballclear) and both platforms' builds use it.
#pragma once
#include "BallDrill.h"

// How a clear ball looks: its core's and its pin's colour (RGB 0..255), the glass's tint and opacity, how far from the
// photo's front its logo is kept (beyond that the photo only grazes the ball), and the photo's own pin (the core's,
// seen through the shell), which mustn't end up as a dot on the shell.
struct BPClearLook {
    float core[3] = { 52, 156, 204 };    // the Crystal Bomb's blue (its photos: 60,150,190 in shade, 93,153,189 lit)
    float pinRgb[3] = { 205, 228, 40 };  // its yellow-green pin
    float glass[3] = { 214, 226, 234 };  // a cold, faintly blue polyester
    float glassAlpha = 0.30f;            // (0.18 at first: on the emulator's rack only the core showed, the shell gone)
    float logoAlpha = 0.96f;
    float maxDeg = 58;                   // the logo kept within this of the photo's front
    bool pinKnown = false;
    float pin[3] = { 0, 0, -1 };         // the photo's pin (the base frame)
    float skipDeg = 7.5f;
};

// The look for a spec (its pin from the spec; the rest the Crystal Bomb's).
inline BPClearLook BPClearLookFor(const BPBallSpec &s) {
    BPClearLook l;
    l.pinKnown = s.pinKnown;
    for (int i = 0; i < 3; i++) l.pin[i] = s.pin[i];
    return l;
}

// The core's shape, in ball radii along its axis (+z, the pin): the table (z, radius), the girdle's top and bottom (z;
// its radius), the point. Measured off the photos (the side view: about 0.9 of the ball long, 0.7 wide; refraction
// makes it look bigger) and kept inside the ball (every corner under 0.85 of the radius).
static const float kBPGemTableZ = 0.64f, kBPGemTableR = 0.32f, kBPGemGirdleTop = 0.16f, kBPGemGirdleBot = 0.06f,
                   kBPGemGirdleR = 0.70f, kBPGemPointZ = -0.84f;
static const float kBPPinRodR = 0.05f, kBPPinRodFrom = 0.60f, kBPPinRodTo = 0.975f;

// The core's mesh and its pin's (radius R: the ball mesh's, 0.108), round +z, a vertex per triangle corner (cut
// facets), every triangle facing out (Unity's front face: (b - a) x (c - a) away from the inside). The table is turned
// half a step from the girdle, so the crown is 16 triangles (a cut stone's), the girdle 8 upright faces, the point 8.
inline void BPClearGem(BPPlugMesh &gem, BPPlugMesh &pin, float R) {
    gem = BPPlugMesh();
    pin = BPPlugMesh();
    auto emit = [](BPPlugMesh &m, const float *a, const float *b, const float *c, const float inside[3]) {
        const float *p[3] = { a, b, c };
        float e1[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, e2[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] }, n[3];
        BPV3Cross(e1, e2, n);
        float mid[3] = { (a[0] + b[0] + c[0]) / 3 - inside[0], (a[1] + b[1] + c[1]) / 3 - inside[1], (a[2] + b[2] + c[2]) / 3 - inside[2] };
        if (BPV3Dot(n, mid) < 0) { std::swap(p[1], p[2]); for (float &v : n) v = -v; }
        BPV3Norm(n);
        for (int k = 0; k < 3; k++) {
            m.tris.push_back((int)(m.pos.size() / 3));
            for (int q = 0; q < 3; q++) { m.pos.push_back(p[k][q]); m.nrm.push_back(n[q]); }
            m.uv.push_back(0); m.uv.push_back(0);
        }
    };
    const float step = 6.2831853f / 8;
    float T[8][3], G1[8][3], G0[8][3], tc[3] = { 0, 0, kBPGemTableZ * R }, pt[3] = { 0, 0, kBPGemPointZ * R }, o[3] = { 0, 0, 0 };
    for (int k = 0; k < 8; k++) {
        float at = step * (k + 0.5f), ag = step * k;
        T[k][0] = cosf(at) * kBPGemTableR * R; T[k][1] = sinf(at) * kBPGemTableR * R; T[k][2] = kBPGemTableZ * R;
        G1[k][0] = cosf(ag) * kBPGemGirdleR * R; G1[k][1] = sinf(ag) * kBPGemGirdleR * R; G1[k][2] = kBPGemGirdleTop * R;
        G0[k][0] = G1[k][0]; G0[k][1] = G1[k][1]; G0[k][2] = kBPGemGirdleBot * R;
    }
    for (int k = 0; k < 8; k++) {
        int n = (k + 1) % 8, p = (k + 7) % 8;
        emit(gem, tc, T[k], T[n], o);              // the table
        emit(gem, G1[k], G1[n], T[k], o);          // the crown: T[k] sits between G1[k] and G1[k + 1]
        emit(gem, T[p], T[k], G1[k], o);
        emit(gem, G0[k], G0[n], G1[n], o);         // the girdle
        emit(gem, G0[k], G1[n], G1[k], o);
        emit(gem, G0[k], G0[n], pt, o);            // the point
    }
    float B[8][3], U[8][3], top[3] = { 0, 0, kBPPinRodTo * R }, mid[3] = { 0, 0, (kBPPinRodFrom + kBPPinRodTo) * 0.5f * R };
    for (int k = 0; k < 8; k++) {
        float a = step * k;
        B[k][0] = U[k][0] = cosf(a) * kBPPinRodR * R;
        B[k][1] = U[k][1] = sinf(a) * kBPPinRodR * R;
        B[k][2] = kBPPinRodFrom * R; U[k][2] = kBPPinRodTo * R;
    }
    for (int k = 0; k < 8; k++) {
        int n = (k + 1) % 8;
        emit(pin, B[k], B[n], U[n], mid);
        emit(pin, B[k], U[n], U[k], mid);
        emit(pin, top, U[k], U[n], mid);
    }
}

// What a look through a clear ball meets inside it (BPClearSeen).
enum { BP_CLEAR_NONE = 0, BP_CLEAR_GEM = 1, BP_CLEAR_PIN = 2 };

// A face's plane (outward normal, n . p = d) and the core's faces as planes.
struct BPClearPlane { float n[3], d; };
struct BPClearPlanes { std::vector<BPClearPlane> gem, pin; };
// The gem's and the rod's faces as planes (ball radius 1), made once (the menu's picture and the drill screen may ask
// from different threads: a function's static is made once, safely).
inline const BPClearPlanes &BPClearPlanesOnce() {
    static const BPClearPlanes P = [] {
        BPClearPlanes r;
        BPPlugMesh g, p;
        BPClearGem(g, p, 1.f);
        auto planes = [](const BPPlugMesh &m, std::vector<BPClearPlane> &out) {
            for (size_t t = 0; t < m.tris.size(); t += 3) {
                BPClearPlane pl;
                const float *a = &m.pos[m.tris[t] * 3];
                for (int q = 0; q < 3; q++) pl.n[q] = m.nrm[m.tris[t] * 3 + q];
                pl.d = BPV3Dot(pl.n, a);
                out.push_back(pl);
            }
        };
        planes(g, r.gem);
        planes(p, r.pin);
        r.pin.push_back(BPClearPlane{ { 0, 0, -1 }, -kBPPinRodFrom });   // the rod's foot (inside the gem)
        return r;
    }();
    return P;
}

// A ray (from o, along dir; the OBJ frame, the ball radius 1) through a clear ball whose core turns round axis (the
// pin): what it meets first inside (BP_CLEAR_GEM, BP_CLEAR_PIN or BP_CLEAR_NONE), that part's colour and the facet's
// normal (OBJ frame). Both parts are convex: the slab test against their faces' planes.
inline int BPClearSeen(const float o[3], const float dir[3], const float axis[3], float rgb[3], float n[3],
                       const BPClearLook &look = BPClearLook()) {
    typedef BPClearPlane Plane;
    const std::vector<Plane> &gemP = BPClearPlanesOnce().gem, &pinP = BPClearPlanesOnce().pin;
    float e3[3] = { axis[0], axis[1], axis[2] }, e1[3], e2[3];
    BPV3Norm(e3);
    const float xr[3] = { 1, 0, 0 }, yr[3] = { 0, 1, 0 };
    const float *ref = fabsf(e3[0]) < 0.9f ? xr : yr;
    float r = BPV3Dot(ref, e3);
    for (int i = 0; i < 3; i++) e1[i] = ref[i] - r * e3[i];
    BPV3Norm(e1);
    BPV3Cross(e3, e1, e2);
    float lo[3] = { BPV3Dot(o, e1), BPV3Dot(o, e2), BPV3Dot(o, e3) }, ld[3] = { BPV3Dot(dir, e1), BPV3Dot(dir, e2), BPV3Dot(dir, e3) };
    auto hit = [&](const std::vector<Plane> &ps, float &tHit, const float *&nHit) {
        float tin = -1e9f, tout = 1e9f;
        const float *nin = nullptr;
        for (const Plane &p : ps) {
            float den = BPV3Dot(p.n, ld), num = p.d - BPV3Dot(p.n, lo);
            if (fabsf(den) < 1e-9f) { if (num < 0) return false; continue; }
            float t = num / den;
            if (den < 0) { if (t > tin) { tin = t; nin = p.n; } }
            else if (t < tout) tout = t;
            if (tin > tout) return false;
        }
        if (!nin || tout < 0) return false;
        tHit = tin;
        nHit = nin;
        return true;
    };
    float tg = 0, tp = 0;
    const float *ng = nullptr, *np = nullptr;
    bool g = hit(gemP, tg, ng), p = hit(pinP, tp, np);
    if (!g && !p) return BP_CLEAR_NONE;
    bool pinFirst = p && (!g || tp <= tg);
    const float *ln = pinFirst ? np : ng;
    for (int i = 0; i < 3; i++) {
        n[i] = ln[0] * e1[i] + ln[1] * e2[i] + ln[2] * e3[i];
        rgb[i] = pinFirst ? look.pinRgb[i] : look.core[i];
    }
    return pinFirst ? BP_CLEAR_PIN : BP_CLEAR_GEM;
}

// A clear ball's shell from its base sheet (the photo's front at (0, 0, -1)): the maker's logo kept and opaque, the rest
// glass. The logo is what's warmer than the cover (the sheet's middle colour: the core seen through the shell) and
// coloured: yellow to yellow-green, its red and green well over its blue, more than the cover's (the Crystal Bomb's
// BOMB, 213, 226, 184 on the photo, about 160, 176, 144 on the one-colour sheet the photo makes, where its thin strokes
// blend into the 74, 114, 140 cover); only within maxDeg of the photo's front. White, grey, the core's blue: glass; so
// is the photo's own pin (round look.pin), the core's, which the core's own pin shows in the game. The logo's colour is
// made livelier (its blend with the cover had dulled it). In place; alpha is the opacity.
inline void BPClearShell(BPImage &sheet, const BPClearLook &look) {
    auto c = [](float v) { return std::min(1.f, std::max(0.f, v)); };
    const float front[3] = { 0, 0, -1 };
    float cover[3] = { 0, 0, 0 };
    {   // the cover: each channel's median over the ball's texels
        std::vector<int> hist[3];
        for (auto &hh : hist) hh.assign(256, 0);
        int n = 0;
        for (int y = 0; y < sheet.h; y++)
            for (int x = sheet.w / 2; x < sheet.w; x++) {
                float u = (x + 0.5f) / sheet.w, v = 1.f - (y + 0.5f) / sheet.h, d[3];
                if (!BPBallDirAt(u, v, d)) continue;
                for (int q = 0; q < 3; q++) hist[q][sheet.at(x, y)[q]]++;
                n++;
            }
        for (int q = 0; q < 3 && n; q++) {
            int acc = 0, m = 0;
            for (; m < 255; m++) { acc += hist[q][m]; if (acc * 2 >= n) break; }
            cover[q] = (float)m;
        }
    }
    const float coverRB = cover[0] - cover[2], coverGB = cover[1] - cover[2];
    for (int y = 0; y < sheet.h; y++)
        for (int x = 0; x < sheet.w; x++) {
            uint8_t *p = sheet.at(x, y);
            float u = (x + 0.5f) / sheet.w, v = 1.f - (y + 0.5f) / sheet.h, d[3], k = 0;
            if (BPBallDirAt(u < 0.5f ? u + 0.504f : u, v, d)) {
                float R = p[0], G = p[1], B = p[2];
                float warm = std::min((G - B) - coverGB, (R - B) - coverRB);
                float chroma = std::max(R, std::max(G, B)) - std::min(R, std::min(G, B));
                k = c((warm - 20) / 30.f) * c((chroma - 10) / 16.f) * c((G - B + 5) / 15.f);
                float af = acosf(std::max(-1.f, std::min(1.f, BPV3Dot(d, front)))) * 57.29578f;
                k *= c((look.maxDeg - af) / 8.f);
                if (look.pinKnown) {
                    float ap = acosf(std::max(-1.f, std::min(1.f, BPV3Dot(d, look.pin)))) * 57.29578f;
                    k *= c((ap - look.skipDeg) / 1.5f);
                }
            }
            float mean = (p[0] + p[1] + p[2]) / 3.f;
            for (int q = 0; q < 3; q++) {
                float lively = std::min(255.f, std::max(0.f, (mean + (p[q] - mean) * 1.8f) * 1.15f));
                p[q] = (uint8_t)(look.glass[q] * (1 - k) + lively * k + 0.5f);
            }
            p[3] = (uint8_t)(255.f * (look.glassAlpha * (1 - k) + look.logoAlpha * k) + 0.5f);
        }
}

// The drill screen's and the menu's picture of a clear ball (BPDrillRender's, for a see-through shell): through the
// shell (the sheet: its alpha the opacity; the grip and the pin's ring drawn on it, the pin's dot left open so its
// rod shows), the core turned to grip's pin, lit as the ball is; nothing behind but a dark backdrop.
inline void BPClearDrillRender(const uint8_t *sheet, int size, const BPBallDrill *turn, const BPBallDrill &grip, const float fwd[3],
                               const float up[3], float R, const BPClearLook &look, uint8_t *out, int w, int h) {
    float ra[3];
    BPV3Cross(up, fwd, ra);
    const float cx = w * 0.5f, cy = h * 0.5f, L[3] = { -0.45f, 0.55f, 0.70f };
    float H[3] = { L[0], L[1], L[2] + 1 };
    BPV3Norm(H);
    const float into[3] = { -fwd[0], -fwd[1], -fwd[2] }, back[3] = { 34, 40, 50 };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = out + ((size_t)y * w + x) * 4;
            float nx = (x + 0.5f - cx) / R, ny = (cy - y - 0.5f) / R, rr = nx * nx + ny * ny;
            if (rr >= 1.f) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
            float nz = sqrtf(1.f - rr), d[3], b[3], t[4], g[3], base[3], cn[3], under[3];
            for (int q = 0; q < 3; q++) d[q] = nx * ra[q] + ny * up[q] + nz * fwd[q];
            // inside: the core, lit by its facet; else the backdrop
            if (BPClearSeen(d, into, grip.pin, base, cn, look)) {
                float vn[3] = { BPV3Dot(cn, ra), BPV3Dot(cn, up), BPV3Dot(cn, fwd) };
                float lam = std::max(0.f, BPV3Dot(vn, L)), sp = powf(std::max(0.f, BPV3Dot(vn, H)), 40.f) * 0.5f;
                for (int q = 0; q < 3; q++) under[q] = std::min(255.f, base[q] * (0.30f + 0.80f * lam) + 255.f * sp);
            } else for (int q = 0; q < 3; q++) under[q] = back[q] * (0.8f + 0.4f * nz);
            // the shell
            if (turn) BPDrillToBase(*turn, d, b);
            else for (int q = 0; q < 3; q++) b[q] = d[q];
            float u, v;
            BPBallUVAt(b, u, v);
            BPSampleRaw(sheet, size, u * size, (1.f - v) * size, t);
            float a = t[3] / 255.f, ga = BPDrillGripAt(d, grip, g);
            if (acosf(std::max(-1.f, std::min(1.f, BPV3Dot(d, grip.pin)))) * 57.29578f < 2.2f) ga = 0;   // (the rod shows)
            for (int q = 0; q < 3; q++) t[q] = t[q] * (1 - ga) + g[q] * ga;
            a = std::max(a, ga);
            float lam = std::max(0.f, nx * L[0] + ny * L[1] + nz * L[2]);
            float shade = 0.45f + 0.62f * lam, spec = powf(lam, 40.f) * 0.45f;
            for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, t[q] * shade * a + under[q] * (1 - a) + 255.f * spec);
            p[3] = (uint8_t)(255.f * std::min(1.f, (1.f - sqrtf(rr)) * R));
        }
}
