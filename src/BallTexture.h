// Custom ball import: the game's ball texture from a maker's product photo (plain C++, shared by iOS, Android and
// tools/tests/balltex). The photo shows one side of the ball with the studio light baked in; this evens out the light,
// finds the logo (thin strokes a median filter removes) and paints it out, then covers the whole ball:
//  - a one-colour ball (after the logo is gone the cover barely varies): that colour everywhere;
//  - a patterned ball: the front from the photo, the back the same picture mirrored through the ball's edge (no seam);
// and puts the logo back once, on the front.
// The sheet is the game's layout (VERIFIED_NOTES.md 11c / docs/BALL_IMPORT.md, measured on the mesh "bowling_ball"):
// 512x512, a ball in each half, each as two hemisphere discs (azimuthal equidistant, radius 0.2467 in UV) centred
// at u 0.752 and v 0.753 (the -x half of the mesh, as the measuring tool's OBJ export has it) and v 0.245 (+x), the
// longitude atan2(z, y); the left half is the same shifted by -0.504 (LoadDLCContentTexture's offset).
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <utility>
#include <vector>

struct BPImage {
    int w = 0, h = 0;
    std::vector<uint8_t> px;   // RGBA, rows top to bottom
    uint8_t *at(int x, int y) { return &px[((size_t)y * w + x) * 4]; }
    const uint8_t *at(int x, int y) const { return &px[((size_t)y * w + x) * 4]; }
    void make(int W, int H) { w = W; h = H; px.assign((size_t)W * H * 4, 0); }
};

// Where the ball is in the photo: from its cut-out (alpha), else from the colour that differs from the corners.
inline bool BPFindBallDisc(const BPImage &im, float &cx, float &cy, float &r) {
    if (im.w < 16 || im.h < 16) return false;
    bool alpha = false;
    for (size_t i = 3; i < im.px.size() && !alpha; i += 4 * 7) alpha = im.px[i] < 200;
    const uint8_t *c0 = im.at(0, 0);
    int x0 = im.w, y0 = im.h, x1 = -1, y1 = -1;
    for (int y = 0; y < im.h; y++)
        for (int x = 0; x < im.w; x++) {
            const uint8_t *p = im.at(x, y);
            bool in = alpha ? p[3] > 128 : (abs(p[0] - c0[0]) + abs(p[1] - c0[1]) + abs(p[2] - c0[2]) > 40);
            if (!in) continue;
            x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
        }
    if (x1 < x0 + 8 || y1 < y0 + 8) return false;
    // the ball's width is its size; its top places it (a shadow under it, as Storm's turntable frames have,
    // only makes the shape taller)
    r = (x1 - x0 + 1) * 0.5f;
    cx = (x0 + x1 + 1) * 0.5f;
    cy = y0 + r;
    return true;
}

// Bilinear RGBA sample (x, y in pixels, clamped).
inline void BPSample(const BPImage &im, float x, float y, float out[4]) {
    x = std::min(std::max(x - 0.5f, 0.f), im.w - 1.001f);
    y = std::min(std::max(y - 0.5f, 0.f), im.h - 1.001f);
    int ix = (int)x, iy = (int)y;
    float fx = x - ix, fy = y - iy;
    const uint8_t *a = im.at(ix, iy), *b = im.at(std::min(ix + 1, im.w - 1), iy);
    const uint8_t *c = im.at(ix, std::min(iy + 1, im.h - 1)), *d = im.at(std::min(ix + 1, im.w - 1), std::min(iy + 1, im.h - 1));
    for (int k = 0; k < 4; k++) out[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy;
}

// A box blur of a float plane, of radius rad (three passes approximate a Gaussian); weights let masked pixels out.
inline void BPBoxBlur(std::vector<float> &v, std::vector<float> &wt, int W, int H, int rad) {
    std::vector<float> tv(v.size()), tw(v.size());
    for (int pass = 0; pass < 3; pass++) {
        for (int y = 0; y < H; y++) {   // rows
            float sv = 0, sw = 0;
            for (int x = -rad; x <= rad; x++) { int xx = std::min(std::max(x, 0), W - 1); sv += v[y * W + xx]; sw += wt[y * W + xx]; }
            for (int x = 0; x < W; x++) {
                tv[y * W + x] = sv; tw[y * W + x] = sw;
                int a = std::min(std::max(x - rad, 0), W - 1), b = std::min(x + rad + 1, W - 1);
                sv += v[y * W + b] - v[y * W + a]; sw += wt[y * W + b] - wt[y * W + a];
            }
        }
        for (int x = 0; x < W; x++) {   // columns
            float sv = 0, sw = 0;
            for (int y = -rad; y <= rad; y++) { int yy = std::min(std::max(y, 0), H - 1); sv += tv[yy * W + x]; sw += tw[yy * W + x]; }
            for (int y = 0; y < H; y++) {
                v[y * W + x] = sv; wt[y * W + x] = sw;
                int a = std::min(std::max(y - rad, 0), H - 1), b = std::min(y + rad + 1, H - 1);
                sv += tv[b * W + x] - tv[a * W + x]; sw += tw[b * W + x] - tw[a * W + x];
            }
        }
    }
}

struct BPBallLook {
    int n = 0;                 // the work picture: the photo's disc, n x n
    BPImage clean;             // light evened, logo painted out
    BPImage logo;              // the logo alone (alpha = where it is)
    bool solid = false;        // one colour all over
    uint8_t color[3] = { 128, 128, 128 };   // that colour (or the cover's median)
    int logoPixels = 0;
    float spread = 0;          // the hue's spread (one colour under 0.16)
};

// The photo's ball as an n x n picture (inside = on the ball), its studio light evened out.
inline bool BPBallDiscEven(const BPImage &photo, int n, BPImage &w, std::vector<uint8_t> &inside) {
    float cx, cy, r;
    if (!BPFindBallDisc(photo, cx, cy, r)) return false;
    w.make(n, n);
    inside.assign((size_t)n * n, 0);
    float half = n * 0.5f;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half;
            if (dx * dx + dy * dy > 0.985f) continue;
            float s[4];
            BPSample(photo, cx + dx * r, cy + dy * r, s);
            uint8_t *p = w.at(x, y);
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)(s[k] + 0.5f);
            p[3] = 255;
            inside[y * n + x] = 1;
        }
    // the light: the luminance blurred over a sixth of the ball, divided out (towards the ball's mean)
    std::vector<float> lum((size_t)n * n, 0), wt((size_t)n * n, 0);
    double sum = 0; int cnt = 0;
    for (int i = 0; i < n * n; i++)
        if (inside[i]) {
            const uint8_t *p = &w.px[(size_t)i * 4];
            lum[i] = 0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2];
            wt[i] = 1;
            sum += lum[i]; cnt++;
        }
    if (!cnt) return false;
    float mean = (float)(sum / cnt);
    std::vector<float> blur = lum, bw = wt;
    BPBoxBlur(blur, bw, n, n, std::max(2, n / 7));
    for (int i = 0; i < n * n; i++) {
        if (!inside[i]) continue;
        float b = bw[i] > 0 ? blur[i] / bw[i] : mean;
        float g = std::min(std::max(mean / std::max(b, 1.f), 0.5f), 2.5f);
        uint8_t *p = &w.px[(size_t)i * 4];
        for (int k = 0; k < 3; k++) p[k] = (uint8_t)std::min(255.f, p[k] * g + 0.5f);
    }
    return true;
}

// The photo's ball, light evened and the logo found (work size n).
inline bool BPBallLookFrom(const BPImage &photo, BPBallLook &L, int n = 384) {
    L = BPBallLook();
    L.n = n;
    BPImage w;
    std::vector<uint8_t> inside;
    if (!BPBallDiscEven(photo, n, w, inside)) return false;
    float half = n * 0.5f;
    // the logo: thin strokes that a median filter (9 x 9) takes away; within the middle of the ball
    const int mr = std::max(2, n / 96);
    std::vector<uint8_t> mask((size_t)n * n, 0);
    std::vector<int> hist(256);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            if (!inside[y * n + x]) continue;
            float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half;
            if (dx * dx + dy * dy > 0.72f) continue;
            int worst = 0;
            for (int k = 0; k < 3; k++) {
                std::fill(hist.begin(), hist.end(), 0);
                int m = 0;
                for (int yy = std::max(0, y - mr); yy <= std::min(n - 1, y + mr); yy++)
                    for (int xx = std::max(0, x - mr); xx <= std::min(n - 1, x + mr); xx++)
                        if (inside[yy * n + xx]) { hist[w.at(xx, yy)[k]]++; m++; }
                int acc = 0, med = 0;
                for (; med < 256; med++) { acc += hist[med]; if (acc * 2 >= m) break; }
                worst = std::max(worst, abs((int)w.at(x, y)[k] - med));
            }
            if (worst > 48) mask[y * n + x] = 1;
        }
    std::vector<uint8_t> grown = mask;   // grown by two pixels (a stroke's soft edge)
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            if (mask[y * n + x])
                for (int yy = std::max(0, y - 2); yy <= std::min(n - 1, y + 2); yy++)
                    for (int xx = std::max(0, x - 2); xx <= std::min(n - 1, x + 2); xx++) grown[yy * n + xx] = 1;
    L.logo.make(n, n);
    L.clean = w;
    for (int i = 0; i < n * n; i++)
        if (grown[i] && inside[i]) {
            L.logoPixels += mask[i];
            uint8_t *d = &L.logo.px[(size_t)i * 4];
            memcpy(d, &w.px[(size_t)i * 4], 3);
            d[3] = mask[i] ? 255 : 110;
        }
    // paint the logo out: each pass fills the masked pixels next to known ones with their average
    std::vector<uint8_t> known((size_t)n * n);
    for (int i = 0; i < n * n; i++) known[i] = inside[i] && !grown[i];
    for (int pass = 0; pass < n; pass++) {
        bool any = false;
        std::vector<uint8_t> next = known;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int i = y * n + x;
                if (known[i] || !inside[i]) continue;
                int s[3] = { 0, 0, 0 }, m = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= n || yy >= n || !known[yy * n + xx]) continue;
                        const uint8_t *q = L.clean.at(xx, yy);
                        s[0] += q[0]; s[1] += q[1]; s[2] += q[2]; m++;
                    }
                if (!m) { any = true; continue; }
                uint8_t *p = L.clean.at(x, y);
                for (int k = 0; k < 3; k++) p[k] = (uint8_t)(s[k] / m);
                next[i] = 1;
            }
        known.swap(next);
        if (!any) break;
    }
    // one colour or a pattern: the spread of the cover's hue (r, g, b over their sum, so the light left over
    // doesn't count) after the logo is gone, and its median colour
    std::vector<int> ch[3];
    std::vector<float> chroma[2];
    for (int i = 0; i < n * n; i += 3) {
        float dx = (i % n + 0.5f - half) / half, dy = (i / n + 0.5f - half) / half;
        if (!inside[i] || dx * dx + dy * dy > 0.64f) continue;   // the middle 80 %: the rim keeps some of the light
        const uint8_t *p = &L.clean.px[(size_t)i * 4];
        for (int k = 0; k < 3; k++) ch[k].push_back(p[k]);
        float t = p[0] + p[1] + p[2] + 1.f;
        chroma[0].push_back(p[0] / t); chroma[1].push_back(p[1] / t);
    }
    double spread = 0;
    for (int k = 0; k < 3; k++) {
        std::vector<int> &v = ch[k];
        if (v.empty()) return false;
        std::sort(v.begin(), v.end());
        L.color[k] = (uint8_t)v[v.size() / 2];
    }
    for (auto &v : chroma) {
        std::sort(v.begin(), v.end());
        spread = std::max(spread, (double)(v[v.size() * 19 / 20] - v[v.size() / 20]));
    }
    L.spread = (float)spread;
    L.solid = spread < 0.16;   // (Zero Mercy Tour 0.10 with the light left over; the pour 0.30)
    return true;
}

// The ball's colour in a direction (unit; f = towards the photo's front, u = its up, rt = its right): the photo on
// the front half, the same picture mirrored on the back; the logo on the front only.
inline void BPBallLookAt(const BPBallLook &L, float f, float u, float rt, uint8_t out[4]) {
    float s[4];
    float half = L.n * 0.5f, k = 0.85f;   // (the photo's outer rim is dark and squeezed: never used)
    float x = half + rt * k * half, y = half - u * k * half;
    if (L.solid) { s[0] = L.color[0]; s[1] = L.color[1]; s[2] = L.color[2]; }
    else BPSample(L.clean, x, y, s);
    if (f > 0.05f && L.logoPixels > 0) {
        float g[4];
        BPSample(L.logo, x, y, g);
        float a = g[3] / 255.f * std::min(1.f, (f - 0.05f) * 6.f);
        for (int c = 0; c < 3; c++) s[c] = s[c] * (1 - a) + g[c] * a;
    }
    for (int c = 0; c < 3; c++) out[c] = (uint8_t)std::min(255.f, std::max(0.f, s[c] + 0.5f));
    out[3] = 255;
}

// The direction (in the measuring tool's OBJ frame) a texel of one ball half shows, or false off both discs.
// uMesh, v: the mesh's UV (u in 0.5..1).
inline bool BPBallDirAt(float uMesh, float v, float d[3]) {
    const float R = 0.2467f, cu = 0.752f;
    float dxa = uMesh - cu, dya = v - 0.753f, dyb = v - 0.245f;
    float ra = sqrtf(dxa * dxa + dya * dya), rb = sqrtf(dxa * dxa + dyb * dyb);
    if (std::min(ra, rb) > R * 1.06f) return false;
    bool a = ra < rb;
    float rho = std::min(a ? ra : rb, R) / R * 1.5707963f;   // the angle from that disc's pole
    float lon = a ? atan2f(dya, -dxa) : atan2f(dyb, dxa);
    d[0] = a ? -cosf(rho) : cosf(rho);
    d[1] = sinf(rho) * cosf(lon);
    d[2] = sinf(rho) * sinf(lon);
    return true;
}

// The game's 512 sheet for the look, both halves the same ball. front / up: where the photo's front and up go on the
// ball (OBJ frame, unit, at right angles); mirror flips the picture left to right (in case the game's frame is the
// other hand from the measuring tool's).
inline BPImage BPBallSheet(const BPBallLook &L, const float front[3], const float up[3], bool mirror, int size = 512) {
    BPImage sheet;
    sheet.make(size, size);
    float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    if (mirror) for (float &c : rt) c = -c;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float u = (x + 0.5f) / size, v = 1.f - (y + 0.5f) / size;   // texture v runs up from the bottom row
            float um = u < 0.5f ? u + 0.504f : u;
            float d[3];
            uint8_t *p = sheet.at(x, y);
            if (!BPBallDirAt(um, v, d)) { p[0] = L.color[0]; p[1] = L.color[1]; p[2] = L.color[2]; p[3] = 255; continue; }
            float f = d[0] * front[0] + d[1] * front[1] + d[2] * front[2];
            float uu = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
            float rr = d[0] * rt[0] + d[1] * rt[1] + d[2] * rt[2];
            BPBallLookAt(L, f, uu, rr, p);
        }
    return sheet;
}

// The arsenal's picture: the photo's ball, square, size x size, with its cut-out kept.
inline BPImage BPBallIcon(const BPImage &photo, int size = 256) {
    BPImage out;
    out.make(size, size);
    float cx, cy, r;
    if (!BPFindBallDisc(photo, cx, cy, r)) return out;
    r *= 1.04f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float s[4];
            BPSample(photo, cx + ((x + 0.5f) / size * 2 - 1) * r, cy + ((y + 0.5f) / size * 2 - 1) * r, s);
            uint8_t *p = out.at(x, y);
            for (int k = 0; k < 4; k++) p[k] = (uint8_t)(s[k] + 0.5f);
        }
    return out;
}

// ---- the sheet from other sources (a turntable, a flat design), and the menu's spinning preview

// The game's 512 sheet painted by fn(direction d (OBJ frame, unit), out RGBA): both halves the same ball.
template <typename F> inline BPImage BPBallSheetBy(F fn, const uint8_t fill[3], int size = 512) {
    BPImage sheet;
    sheet.make(size, size);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float u = (x + 0.5f) / size, v = 1.f - (y + 0.5f) / size, d[3];
            uint8_t *p = sheet.at(x, y);
            if (!BPBallDirAt(u < 0.5f ? u + 0.504f : u, v, d)) { p[0] = fill[0]; p[1] = fill[1]; p[2] = fill[2]; p[3] = 255; continue; }
            fn(d, p);
            p[3] = 255;
        }
    return sheet;
}

// A turntable (Storm's 30 frames: frame k is the ball turned by k x 360/n degrees, the camera going round to the
// ball's right, so what faced you slides left): each frame's ball, light evened. Every point of the ball comes from
// the frames that see it most squarely (blended), so the logo is where it really is and shows once.
struct BPBallTurntable {
    int n = 0;
    std::vector<BPImage> frames;   // all n x n
    std::vector<float> angles;     // each frame's turn, radians
};

// Frame `index` of `count` (frame 0 faces you).
inline bool BPTurntableAdd(BPBallTurntable &T, const BPImage &frame, int index, int count, int n = 320) {
    BPImage w;
    std::vector<uint8_t> inside;
    if (count <= 0 || !BPBallDiscEven(frame, n, w, inside)) return false;
    T.n = n;
    T.frames.push_back(w);
    T.angles.push_back(6.2831853f * index / count);
    return true;
}

inline BPImage BPBallSheetFromTurntable(const BPBallTurntable &T, const float front[3], const float up[3], bool mirror) {
    float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    if (mirror) for (float &c : rt) c = -c;
    int m = (int)T.frames.size();
    if (m < 1) return BPImage();

    // Storm's viewer can be indexed in either direction. Compare adjacent frames at corresponding surface points
    // (normalised colour ignores exposure changes) and use the direction with the better image agreement.
    // A plain/symmetric ball has no useful direction signal, so it keeps the documented clockwise default.
    float turnSign = 1.f;
    if (m >= 2 && T.angles.size() >= (size_t)m && T.n >= 64) {
        double forwardError = 0, reverseError = 0;
        int compared = 0;
        const float frameHalf = T.n * 0.5f, frameScale = 0.9f;
        const int stride = std::max(4, T.n / 24);
        for (int i = 0; i < m; i++) {
            int j = (i + 1) % m;
            float delta = T.angles[j] - T.angles[i];
            while (delta < 0) delta += 6.2831853f;
            while (delta >= 6.2831853f) delta -= 6.2831853f;
            if (delta < 0.02f || delta > 0.8f) continue;
            const BPImage &a = T.frames[i], &b = T.frames[j];
            if (a.w != T.n || a.h != T.n || b.w != T.n || b.h != T.n) continue;
            float c = cosf(delta), s = sinf(delta);
            for (int y = T.n / 4; y < T.n * 3 / 4; y += stride) {
                float ny = (frameHalf - y - 0.5f) / (frameScale * frameHalf);
                for (int x = T.n / 4; x < T.n * 3 / 4; x += stride) {
                    float nx = (x + 0.5f - frameHalf) / (frameScale * frameHalf);
                    float rr = nx * nx + ny * ny;
                    if (rr > 0.65f) continue;
                    float z = sqrtf(1.f - rr);
                    float forwardDepth = c * z + s * nx;
                    float reverseDepth = c * z - s * nx;
                    if (forwardDepth < 0.35f || reverseDepth < 0.35f) continue;
                    float forwardX = c * nx - s * z;
                    float reverseX = c * nx + s * z;
                    float fwd[4], rev[4];
                    BPSample(b, frameHalf + forwardX * frameScale * frameHalf, frameHalf - ny * frameScale * frameHalf, fwd);
                    BPSample(b, frameHalf + reverseX * frameScale * frameHalf, frameHalf - ny * frameScale * frameHalf, rev);
                    const uint8_t *p = a.at(x, y);
                    float pSum = p[0] + p[1] + p[2] + 1.f;
                    float fSum = fwd[0] + fwd[1] + fwd[2] + 1.f;
                    float rSum = rev[0] + rev[1] + rev[2] + 1.f;
                    for (int q = 0; q < 3; q++) {
                        forwardError += fabs((float)p[q] / pSum - fwd[q] / fSum);
                        reverseError += fabs((float)p[q] / pSum - rev[q] / rSum);
                    }
                    compared++;
                }
            }
        }
        if (compared >= 64) {
            double fwd = forwardError / compared, rev = reverseError / compared;
            if (rev + 0.01 < fwd && rev < fwd * 0.9) turnSign = -1.f;
        }
    }

    // Camera-fixed studio reflections move over the ball as it turns. A weighted median rejects those highlights;
    // actual surface markings remain aligned and keep their colour across the facing frames.
    const uint8_t grey[3] = { 128, 128, 128 };
    std::vector<std::pair<float, float>> channelSamples[3];
    for (auto &v : channelSamples) v.reserve((size_t)m);
    return BPBallSheetBy([&](const float d[3], uint8_t *out) {
        float f0 = d[0] * front[0] + d[1] * front[1] + d[2] * front[2];
        float r0 = d[0] * rt[0] + d[1] * rt[1] + d[2] * rt[2];
        float uu = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        float wsum = 0;
        float half = T.n * 0.5f, k = 0.9f;
        for (auto &v : channelSamples) v.clear();
        for (int i = 0; i < m; i++) {
            float th = T.angles[i] * turnSign, c = cosf(th), s = sinf(th);
            float f = c * f0 + s * r0;
            if (f < 0.25f) continue;
            float x = c * r0 - s * f0;
            float w = f * f * f * f;
            float smp[4];
            BPSample(T.frames[i], half + x * k * half, half - uu * k * half, smp);
            for (int q = 0; q < 3; q++) channelSamples[q].emplace_back(smp[q], w);
            wsum += w;
        }
        for (int q = 0; q < 3; q++) {
            auto &v = channelSamples[q];
            if (v.empty() || wsum <= 0) { out[q] = grey[q]; continue; }
            std::sort(v.begin(), v.end(), [](const std::pair<float, float> &a, const std::pair<float, float> &b) {
                return a.first < b.first;
            });
            float target = wsum * 0.5f, accumulated = 0, value = v.back().first;
            for (const auto &sample : v) {
                accumulated += sample.second;
                if (accumulated >= target) { value = sample.first; break; }
            }
            out[q] = (uint8_t)std::min(255.f, std::max(0.f, value + 0.5f));
        }
    }, grey);
}

// A flat design wrapped round the ball (your own picture that isn't a ball photo): longitude across, latitude down.
inline BPImage BPBallSheetFromWrap(const BPImage &img, const float front[3], const float up[3]) {
    float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    const uint8_t *c0 = img.at(img.w / 2, img.h / 2);
    uint8_t fill[3] = { c0[0], c0[1], c0[2] };
    return BPBallSheetBy([&](const float d[3], uint8_t *out) {
        float f = d[0] * front[0] + d[1] * front[1] + d[2] * front[2];
        float r = d[0] * rt[0] + d[1] * rt[1] + d[2] * rt[2];
        float u = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        float lon = atan2f(r, f), lat = asinf(std::max(-1.f, std::min(1.f, u)));
        float s[4];
        BPSample(img, (lon / 6.2831853f + 0.5f) * img.w, (0.5f - lat / 3.1415927f) * img.h, s);
        for (int q = 0; q < 3; q++) out[q] = (uint8_t)(s[q] + 0.5f);
    }, fill);
}

// Where a direction (OBJ frame, unit) is on one ball half of the sheet (u in 0.5..1, v up): BPBallDirAt the other way.
inline void BPBallUVAt(const float d[3], float &u, float &v) {
    const float R = 0.2467f, cu = 0.752f;
    float lon = atan2f(d[2], d[1]);
    if (d[0] < 0) {
        float rho = acosf(std::max(-1.f, std::min(1.f, -d[0]))) / 1.5707963f * R;
        u = cu - rho * cosf(lon); v = 0.753f + rho * sinf(lon);
    } else {
        float rho = acosf(std::max(-1.f, std::min(1.f, d[0]))) / 1.5707963f * R;
        u = cu + rho * cosf(lon); v = 0.245f + rho * sinf(lon);
    }
}

// One frame of the menu's spinning ball: the sheet (RGBA, size x size) on a lit sphere turned by angle (radians) round
// its up axis, the photo's front facing you at 0. out: RGBA (w x h), see-through around the ball.
inline void BPBallPreviewRender(const uint8_t *sheet, int size, float angle, uint8_t *out, int w, int h) {
    static const float front[3] = { 0, 0, -1 }, up[3] = { 0, 1, 0 };
    const float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    float c = cosf(angle), s = sinf(angle);
    float fa[3], ra[3];
    for (int q = 0; q < 3; q++) { fa[q] = c * front[q] + s * rt[q]; ra[q] = c * rt[q] - s * front[q]; }
    float R = std::min(w, h) * 0.46f, cx = w * 0.5f, cy = h * 0.5f;
    const float L[3] = { -0.45f, 0.55f, 0.70f };   // light from the upper left, in front
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = out + ((size_t)y * w + x) * 4;
            float nx = (x + 0.5f - cx) / R, ny = (cy - y - 0.5f) / R, rr = nx * nx + ny * ny;
            if (rr >= 1.f) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
            float nz = sqrtf(1.f - rr);
            float d[3];
            for (int q = 0; q < 3; q++) d[q] = nx * ra[q] + ny * up[q] + nz * fa[q];
            float u, v;
            BPBallUVAt(d, u, v);
            float tx = u * size - 0.5f, ty = (1.f - v) * size - 0.5f;
            int ix = std::min(std::max((int)tx, 0), size - 1), iy = std::min(std::max((int)ty, 0), size - 1);
            const uint8_t *t = sheet + ((size_t)iy * size + ix) * 4;
            float lam = std::max(0.f, nx * L[0] + ny * L[1] + nz * L[2]);
            float spec = powf(std::max(0.f, nx * L[0] + ny * L[1] + nz * L[2]), 40.f) * 0.35f;
            float shade = 0.38f + 0.70f * lam;
            for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, t[q] * shade + 255.f * spec);
            float edge = std::min(1.f, (1.f - sqrtf(rr)) * R);   // a soft edge, one pixel wide
            p[3] = (uint8_t)(255.f * edge);
        }
}
