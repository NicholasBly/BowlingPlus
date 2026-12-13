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
#include <array>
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
    bool allRound = false;     // the clean picture is the cover's colour times a pattern to wrap all round (BPBallLookFaint)
    BPImage backClean, backLogo;   // a photo of the ball's back too (BPBallLookSetBack): its clean picture and logos, n x n
    int backLogoPixels = 0;
    uint8_t backColor[3] = { 128, 128, 128 };
    uint8_t color[3] = { 128, 128, 128 };   // that colour (or the cover's median)
    int logoPixels = 0;
    float spread = 0;          // the hue's spread (one colour under 0.16)
};

// The photo's ball as an n x n picture (inside = on the ball), its studio light evened out (even = false: as it is).
inline bool BPBallDiscEven(const BPImage &photo, int n, BPImage &w, std::vector<uint8_t> &inside, bool even = true) {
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
    if (!even) return true;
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
    {   // a bold logo, too thick for the median (Motiv's solid snake and lettering): a strong colour far round the colour
        // wheel from the cover's (whose hue the outer ring shows, where logos aren't; more than 70 degrees: orange on
        // purple, not the cover's own lighter swirls), gathered in the middle; a second colour that's as much in the
        // outer ring is the pattern's, and stays
        auto hueOf = [](const uint8_t *p, float &sat) {
            int mx = std::max(p[0], std::max(p[1], p[2])), mn = std::min(p[0], std::min(p[1], p[2]));
            sat = mx > 0 ? (float)(mx - mn) / mx : 0;
            if (mx == mn) return 0.f;
            float d = (float)(mx - mn), h;
            if (mx == p[0]) h = fmodf((p[1] - p[2]) / d + 6.f, 6.f);
            else if (mx == p[1]) h = (p[2] - p[0]) / d + 2.f;
            else h = (p[0] - p[1]) / d + 4.f;
            return h * 60.f;
        };
        double sx = 0, sy = 0;
        int rimN = 0;
        for (int y = 0; y < n; y += 2)
            for (int x = 0; x < n; x += 2) {
                float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half, rr = dx * dx + dy * dy, sat;
                if (!inside[y * n + x] || rr < 0.72f || rr > 0.92f) continue;
                float h = hueOf(w.at(x, y), sat) * 0.0174533f;
                sx += sat * cos(h); sy += sat * sin(h); rimN++;   // the cover's hue: the outer ring's, weighted by how strong
            }
        if (rimN > 50 && sx * sx + sy * sy > 1e-6 * rimN * rimN) {
            float coverHue = (float)atan2(sy, sx) * 57.29578f;
            std::vector<uint8_t> foreign((size_t)n * n, 0);
            int inMid = 0, midArea = 0, inRim = 0, rimArea = 0;
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++) {
                    if (!inside[y * n + x]) continue;
                    float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half, rr = dx * dx + dy * dy, sat;
                    const uint8_t *p = w.at(x, y);
                    float dh = fabsf(fmodf(hueOf(p, sat) - coverHue + 540.f, 360.f) - 180.f);
                    bool f = std::max(p[0], std::max(p[1], p[2])) > 60 && sat > 0.45f && dh > 70.f;
                    if (rr <= 0.72f) { midArea++; if (f) { inMid++; foreign[y * n + x] = 1; } }
                    else if (rr <= 0.92f) { rimArea++; inRim += f; }
                }
            float midShare = midArea ? (float)inMid / midArea : 0, rimShare = rimArea ? (float)inRim / rimArea : 1;
            if (midShare > 0.015f && midShare < 0.45f && rimShare < 0.2f * midShare)
                for (int i = 0; i < n * n; i++) if (foreign[i]) mask[i] = 1;
        }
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
// A pattern wrapped all round the ball (L.allRound: the clean picture is the cover's colour times the pattern), in a
// direction (f, u, rt as BPBallLookAt's): the picture seen straight along each of the ball's three axes (the front
// as the photo, the side and the top turned a quarter so they don't repeat it), blended by how squarely each one
// faces this way, keeping the pattern's strength where they blend. Each one's mirror line, where its two halves meet,
// is where it doesn't count, so the pattern runs on everywhere without a seam or a plain band.
inline void BPBallPatternAround(const BPBallLook &L, float f, float u, float rt, float s[3]) {
    const float half = L.n * 0.5f, k = 0.85f;
    const bool two = L.backClean.w == L.n;
    const float pos[3][2] = { { half + (f < 0 && two ? -rt : rt) * k * half, half - u * k * half },   // from the front (the photo itself; the back's from behind)
                              { half + u * k * half, half + f * k * half },      // from the side
                              { half - f * k * half, half - rt * k * half } };   // from the top
    // with a back photo: the back from it, and one side, the bottom too, so the front's pattern isn't seen three times
    const bool fromBack[3] = { two && f < 0, two && rt < 0, two && u < 0 };
    float a[3] = { f * f * f * f, rt * rt * rt * rt, u * u * u * u }, sum = a[0] + a[1] + a[2] + 1e-9f, q = 0;
    for (float &w : a) { w /= sum; q += w * w; }
    q = 1.f / sqrtf(q);
    float r[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++) {
        if (a[i] < 1e-4f) continue;
        float smp[4];
        BPSample(fromBack[i] ? L.backClean : L.clean, pos[i][0], pos[i][1], smp);
        const uint8_t *col = fromBack[i] ? L.backColor : L.color;
        for (int c = 0; c < 3; c++) r[c] += a[i] * (smp[c] / std::max(1.f, (float)col[c]) - 1.f);
    }
    for (int c = 0; c < 3; c++) s[c] = L.color[c] * std::max(0.f, 1.f + r[c] * q);
}

inline void BPBallLookAt(const BPBallLook &L, float f, float u, float rt, uint8_t out[4]) {
    float s[4];
    float half = L.n * 0.5f, k = 0.85f;   // (the photo's outer rim is dark and squeezed: never used)
    float x = half + rt * k * half, y = half - u * k * half;
    const bool back = f < 0 && L.backClean.w == L.n;   // the back's own photo, seen from behind (its right is the ball's left)
    float xb = half - rt * k * half;
    if (L.solid) { s[0] = L.color[0]; s[1] = L.color[1]; s[2] = L.color[2]; }
    else if (L.allRound) BPBallPatternAround(L, f, u, rt, s);
    else if (back) {
        BPSample(L.backClean, xb, y, s);
        for (int c = 0; c < 3; c++) s[c] *= L.color[c] / std::max(1.f, (float)L.backColor[c]);   // the front's cover colour
    } else BPSample(L.clean, x, y, s);
    const BPImage &logo = back ? L.backLogo : L.logo;
    float af = back ? -f : f;
    if (af > 0.05f && (back ? L.backLogoPixels : L.logoPixels) > 0 && logo.w == L.n) {
        float g[4];
        BPSample(logo, back ? xb : x, y, g);
        float a = g[3] / 255.f * std::min(1.f, (af - 0.05f) * 6.f);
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

// The arsenal's picture from a photo whose ball is at (cx, cy), radius r (pixels): square, size x size, off the ball
// see-through (a seller's photo has a cloth round it).
inline BPImage BPBallIconAt(const BPImage &photo, float cx, float cy, float r, int size = 256) {
    BPImage out;
    out.make(size, size);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float u = (x + 0.5f) / size * 2 - 1, v = (y + 0.5f) / size * 2 - 1, d = sqrtf(u * u + v * v), s[4];
            BPSample(photo, cx + u * r, cy + v * r, s);
            uint8_t *p = out.at(x, y);
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)(s[k] + 0.5f);
            p[3] = (uint8_t)(255 * std::min(1.f, std::max(0.f, (1.f - d) * size * 0.5f)));   // a soft edge, a pixel wide
        }
    return out;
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

// A turntable (Storm's 30 frames: frame k is the ball turned by k x 360/n degrees about its up axis, what faced you
// sliding left). Measured on Storm's frames (Ion Max Pearl, !Q Tour Sapphire; tools/dev/balls/ballkit fit, docs/
// BALL_LIBRARY.md): the camera is close (5 ball radii from the centre, so the middle of the ball moves faster than its
// rim and less than half of it shows), a little above it (4 degrees), and the ball's outline is 0.985 of the disc
// BPFindBallDisc finds (the soft edge). The studio's light and reflections stay where they are while the ball turns,
// so each place in the picture has its own brightness and reflection: the sheet is solved for the ball's colours
// and those together (BPBallSheetFromTurntable).
struct BPTurntableCam { float dist = 5.f, elev = 0.0698f, scale = 0.985f; };

struct BPBallTurntable {
    int n = 0;
    std::vector<BPImage> frames;   // all n x n, as photographed (the light isn't evened: the sheet solves for it)
    std::vector<float> angles;     // each frame's turn, radians
    BPTurntableCam cam;
};

// Frame `index` of `count` (frame 0 faces you).
inline bool BPTurntableAdd(BPBallTurntable &T, const BPImage &frame, int index, int count, int n = 320) {
    BPImage w;
    std::vector<uint8_t> inside;
    if (count <= 0 || !BPBallDiscEven(frame, n, w, inside, false)) return false;
    T.n = n;
    T.frames.push_back(w);
    T.angles.push_back(6.2831853f * index / count);
    return true;
}

// Where a place in a frame (u, v: -1..1 across the ball's outline, v up) is on the ball, before the ball's turn:
// lonw (radians: what faces the camera is 0, its right +pi/2; the ball's own longitude in frame k is lonw + angle k),
// lat (radians, up +), and how squarely the camera sees it (cosv). False off the ball.
inline bool BPTurntablePlace(const BPTurntableCam &cam, float u, float v, float &lonw, float &lat, float &cosv) {
    float D = cam.dist, k = 1.f / sqrtf(D * D - 1), dx = u * k, dy = v * k, dz = -1;   // the ray from the camera (0, 0, D)
    float a = dx * dx + dy * dy + dz * dz, b = 2 * D * dz, c = D * D - 1, disc = b * b - 4 * a * c;
    if (disc < 0) return false;
    float t = (-b - sqrtf(disc)) / (2 * a);
    float xc = dx * t, yc = dy * t, zc = D + dz * t;   // on the ball, in the camera's terms (z toward it)
    float len = sqrtf(xc * xc + yc * yc + (D - zc) * (D - zc));
    cosv = (D * zc - 1) / std::max(len, 1e-6f);   // the normal (the point itself) . toward the camera
    float ce = cosf(cam.elev), se = sinf(cam.elev);
    float X = xc, Y = yc * ce + zc * se, Z = -yc * se + zc * ce;   // the camera's height undone: the ball's up is Y
    lonw = atan2f(X, Z);
    lat = asinf(std::max(-1.f, std::min(1.f, Y)));
    return true;
}

// Where a point (the camera's height undone: up = Y, unit) shows in a frame (u, v as in BPTurntablePlace), and how
// squarely the camera sees it. False if it's on the far side.
inline bool BPTurntableSpot(const BPTurntableCam &cam, float X, float Y, float Z, float &u, float &v, float &cosv) {
    float ce = cosf(cam.elev), se = sinf(cam.elev), D = cam.dist;
    float xc = X, yc = Y * ce - Z * se, zc = Y * se + Z * ce;
    if (zc <= 1.f / D) return false;
    float k = sqrtf(D * D - 1) / (D - zc);
    u = xc * k; v = yc * k;
    float len = sqrtf(xc * xc + yc * yc + (D - zc) * (D - zc));
    cosv = (D * zc - 1) / std::max(len, 1e-6f);
    return true;
}

// The camera of this turntable (Storm's rigs differ a little from ball to ball): the distance, height and outline
// size that make the frames agree with each other best when one is turned onto another through the ball. The light
// and reflections, which stay put, are taken out first (each pixel's median over the frames). Sets T.cam; returns
// how far apart the frames still are with it (mean difference, 0..255).
inline float BPTurntableFit(BPBallTurntable &T) {
    int m = (int)T.frames.size();
    if (m < 6 || T.n < 32) return -1;
    const int n = 128;  // the frames at a small size
    std::vector<float> g((size_t)m * n * n * 3);
    for (int i = 0; i < m; i++)
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                float smp[4];
                BPSample(T.frames[i], (x + 0.5f) / n * T.n, (y + 0.5f) / n * T.n, smp);
                for (int q = 0; q < 3; q++) g[(((size_t)i * n + y) * n + x) * 3 + q] = smp[q];
            }
    std::vector<float> tmp(m);
    for (int p = 0; p < n * n * 3; p++) {   // each pixel's median over the frames, taken out
        for (int i = 0; i < m; i++) tmp[i] = g[(size_t)i * n * n * 3 + p];
        std::nth_element(tmp.begin(), tmp.begin() + m / 2, tmp.end());
        float md = tmp[m / 2];
        for (int i = 0; i < m; i++) g[(size_t)i * n * n * 3 + p] -= md;
    }
    // frame i's index from its angle (frames may be missing)
    auto err = [&](const BPTurntableCam &cam) {
        // the places once for this camera (every other pixel): where on the ball, as sines and cosines
        struct Pl { int x, y; float sl, cl, slo, clo; };
        std::vector<Pl> pl;
        for (int y = 1; y < n; y += 2)
            for (int x = 1; x < n; x += 2) {
                float u = ((x + 0.5f) / n * 2 - 1) / cam.scale, v = (1 - (y + 0.5f) / n * 2) / cam.scale, lonw, lat, cv;
                if (u * u + v * v > 0.85f || !BPTurntablePlace(cam, u, v, lonw, lat, cv) || cv < 0.4f) continue;
                pl.push_back({ x, y, sinf(lat), cosf(lat), sinf(lonw), cosf(lonw) });
            }
        double e = 0;
        long k = 0;
        for (int i = 0; i < m; i++)
            for (int j = i + 1; j < m && j <= i + 2; j++) {
                float dth = T.angles[i] - T.angles[j], cd = cosf(dth), sd = sinf(dth);
                for (const Pl &p : pl) {
                    float sl = p.slo * cd + p.clo * sd, cl2 = p.clo * cd - p.slo * sd, u2, v2, cv2;   // the longitude turned by dth
                    if (!BPTurntableSpot(cam, p.cl * sl, p.sl, p.cl * cl2, u2, v2, cv2) || cv2 < 0.4f) continue;
                    float fx = (u2 * cam.scale + 1) * 0.5f * n - 0.5f, fy = (1 - v2 * cam.scale) * 0.5f * n - 0.5f;
                    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
                    if (x0 < 0 || y0 < 0 || x0 + 1 >= n || y0 + 1 >= n) continue;
                    float ax = fx - x0, ay = fy - y0;
                    const float *a = &g[(((size_t)i * n + p.y) * n + p.x) * 3];
                    const float *b00 = &g[(((size_t)j * n + y0) * n + x0) * 3], *b01 = b00 + 3, *b10 = b00 + (size_t)n * 3, *b11 = b10 + 3;
                    for (int q = 0; q < 3; q++) {
                        float b = (b00[q] * (1 - ax) + b01[q] * ax) * (1 - ay) + (b10[q] * (1 - ax) + b11[q] * ax) * ay;
                        e += fabsf(a[q] - b);
                    }
                    k += 3;
                }
            }
        return k ? (float)(e / k) : 1e9f;
    };
    BPTurntableCam best = T.cam;
    float be = err(best);
    for (float dist : { 4.f, 4.5f, 5.f, 5.5f, 6.f, 7.f })
        for (float eld : { 0.f, 2.5f, 5.f, 7.5f })
            for (float sc : { 0.96f, 0.975f, 0.99f, 1.005f }) {
                BPTurntableCam c;
                c.dist = dist; c.elev = eld * 0.0174533f; c.scale = sc;
                float e = err(c);
                if (e < be) { be = e; best = c; }
            }
    // then finer round the best: each of the three a half step either way, the steps halved twice
    float sd = 0.25f, se = 1.25f * 0.0174533f, ss = 0.0075f;
    for (int round = 0; round < 3; round++, sd *= 0.5f, se *= 0.5f, ss *= 0.5f)
        for (int k = -1; k <= 1; k++)
            for (int l = -1; l <= 1; l++)
                for (int q = -1; q <= 1; q++) {
                    if (!k && !l && !q) continue;
                    BPTurntableCam c = best;
                    c.dist = std::max(2.f, best.dist + k * sd); c.elev = best.elev + l * se; c.scale = best.scale + q * ss;
                    float e = err(c);
                    if (e < be) { be = e; best = c; }
                }
    T.cam = best;
    return be;
}

// The sheet from the frames. Each place p in the picture shows the ball's colour at the point there (which moves
// round as the ball turns) under the light there, plus the reflection there (the softbox on the rim, the floor under
// the ball); light and reflection belong to the place, not the ball. Over the 30 frames a place sees 30 points of
// the ball, so its median is the ball's typical colour under that light and reflection, and how much it varies is
// the light's strength there: each frame's colour at the place, less that median and divided by that strength, plus
// the typical colour where the camera sees the ball best (the middle of the picture) is the ball's own colour at the
// point. (A ball whose rings differ in colour, top against bottom, comes out more even than it is: one assumption.)
// The colours are kept on a longitude x latitude grid, each from the frames that see the point most squarely; the
// top and bottom, which the camera only sees edge-on, take the colour of the ball just below them.
inline BPImage BPBallSheetFromTurntable(const BPBallTurntable &T, const float front[3], const float up[3], bool mirror) {
    float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    if (mirror) for (float &c : rt) c = -c;
    int m = (int)T.frames.size();
    if (m < 1 || T.n < 16) return BPImage();
    const BPTurntableCam &cam = T.cam;
    // the places: every pixel of the frames where the camera sees the ball squarely enough
    const int G = T.n;
    const float minCos = 0.3f;
    struct Place { float fx, fy, lonw, lat, w; bool mid; };
    std::vector<Place> P;
    std::vector<int> placeAt((size_t)G * G, -1);
    for (int gy = 0; gy < G; gy++)
        for (int gx = 0; gx < G; gx++) {
            float u = ((gx + 0.5f) / G * 2 - 1) / cam.scale, v = (1 - (gy + 0.5f) / G * 2) / cam.scale;
            float lonw, lat, cv;
            if (!BPTurntablePlace(cam, u, v, lonw, lat, cv) || cv < minCos) continue;
            placeAt[gy * G + gx] = (int)P.size();
            P.push_back({ (gx + 0.5f) / G * T.n, (gy + 0.5f) / G * T.n, lonw, lat, cv * cv, u * u + v * v < 0.3f });
        }
    int np = (int)P.size();
    if (!np) return BPImage();
    std::vector<uint8_t> F((size_t)m * np * 3);   // each frame at each place
    for (int i = 0; i < m; i++)
        for (int j = 0; j < np; j++) {
            float smp[4];
            BPSample(T.frames[i], P[j].fx, P[j].fy, smp);
            for (int q = 0; q < 3; q++) F[((size_t)i * np + j) * 3 + q] = (uint8_t)(smp[q] + 0.5f);
        }
    // each place's median colour over the frames and how much its brightness varies (median distance from its median)
    std::vector<float> med((size_t)np * 3), spread(np);
    std::vector<int> tmp(m);
    for (int j = 0; j < np; j++) {
        for (int q = 0; q < 3; q++) {
            for (int i = 0; i < m; i++) tmp[i] = F[((size_t)i * np + j) * 3 + q];
            std::nth_element(tmp.begin(), tmp.begin() + m / 2, tmp.end());
            med[j * 3 + q] = (float)tmp[m / 2];
        }
        float lm = 0.299f * med[j * 3] + 0.587f * med[j * 3 + 1] + 0.114f * med[j * 3 + 2];
        for (int i = 0; i < m; i++) {
            const uint8_t *f = &F[((size_t)i * np + j) * 3];
            tmp[i] = (int)(fabsf(0.299f * f[0] + 0.587f * f[1] + 0.114f * f[2] - lm) * 16);
        }
        std::nth_element(tmp.begin(), tmp.begin() + m / 2, tmp.end());
        spread[j] = tmp[m / 2] / 16.f;
    }
    // the typical colour and spread in the middle of the picture
    float ref[3], refSpread;
    {
        std::vector<float> c[3], sp;
        for (int j = 0; j < np; j++) if (P[j].mid) { for (int q = 0; q < 3; q++) c[q].push_back(med[j * 3 + q]); sp.push_back(spread[j]); }
        if (sp.empty()) for (int j = 0; j < np; j++) { for (int q = 0; q < 3; q++) c[q].push_back(med[j * 3 + q]); sp.push_back(spread[j]); }
        for (int q = 0; q < 3; q++) { std::nth_element(c[q].begin(), c[q].begin() + c[q].size() / 2, c[q].end()); ref[q] = c[q][c[q].size() / 2]; }
        std::nth_element(sp.begin(), sp.begin() + sp.size() / 2, sp.end());
        refSpread = sp[sp.size() / 2];
    }
    // the light's strength at each place: its spread against the middle's, smoothed across the picture (a one-colour
    // ball hardly varies anywhere: then 1)
    std::vector<float> gain(np, 1.f);
    if (refSpread >= 2.f) {
        std::vector<float> sv((size_t)G * G, 0), sw((size_t)G * G, 0);
        for (int g = 0; g < G * G; g++) if (placeAt[g] >= 0) { sv[g] = spread[placeAt[g]] / refSpread; sw[g] = 1; }
        BPBoxBlur(sv, sw, G, G, std::max(1, G / 24));
        for (int g = 0; g < G * G; g++) if (placeAt[g] >= 0) gain[placeAt[g]] = std::min(2.5f, std::max(0.4f, sw[g] > 0 ? sv[g] / sw[g] : 1.f));
    }
    // the ball's colours: W x H cells of longitude (from the front, toward its right) and latitude (top row = up),
    // half a degree each (finer than the game's sheet, 0.7 degrees a pixel)
    const int W = 720, H = 360;
    std::vector<float> A((size_t)W * H * 3, 0), Aw((size_t)W * H, 0);
    auto cell = [&](float lon, float lat, float &cx, float &cy) {
        cx = lon / 6.2831853f * W; cx -= floorf(cx / W) * W;
        cy = (0.5f - lat / 3.1415927f) * H - 0.5f;
    };
    auto sampleA = [&](float lon, float lat, float out[3]) {
        float cx, cy;
        cell(lon, lat, cx, cy);
        int x0 = (int)floorf(cx), y0 = (int)floorf(cy);
        float fx = cx - x0, fy = cy - y0, acc[3] = { 0, 0, 0 }, ws = 0;
        for (int dy = 0; dy < 2; dy++)
            for (int dx = 0; dx < 2; dx++) {
                int xx = ((x0 + dx) % W + W) % W, yy = std::min(std::max(y0 + dy, 0), H - 1);
                float w = (dx ? fx : 1 - fx) * (dy ? fy : 1 - fy);
                if (Aw[yy * W + xx] <= 0) continue;
                for (int q = 0; q < 3; q++) acc[q] += A[((size_t)yy * W + xx) * 3 + q] * w;
                ws += w;
            }
        for (int q = 0; q < 3; q++) out[q] = ws > 0 ? acc[q] / ws : -1;
    };
    for (int i = 0; i < m; i++)
        for (int j = 0; j < np; j++) {
            float cx, cy;
            cell(P[j].lonw + T.angles[i], P[j].lat, cx, cy);
            int x0 = (int)floorf(cx), y0 = (int)floorf(cy);
            float fx = cx - x0, fy = cy - y0, own[3];
            const uint8_t *f = &F[((size_t)i * np + j) * 3];
            for (int q = 0; q < 3; q++) own[q] = (f[q] - med[j * 3 + q]) / gain[j] + ref[q];
            for (int dy = 0; dy < 2; dy++)
                for (int dx = 0; dx < 2; dx++) {
                    int xx = ((x0 + dx) % W + W) % W, yy = y0 + dy;
                    if (yy < 0 || yy >= H) continue;
                    float w = P[j].w * (dx ? fx : 1 - fx) * (dy ? fy : 1 - fy);
                    for (int q = 0; q < 3; q++) A[((size_t)yy * W + xx) * 3 + q] += w * own[q];
                    Aw[yy * W + xx] += w;
                }
        }
    for (int c = 0; c < W * H; c++)
        if (Aw[c] > 1e-3f) for (int q = 0; q < 3; q++) A[(size_t)c * 3 + q] /= Aw[c];
        else Aw[c] = 0;
    // rows the camera never saw well enough (round the top and bottom, which it only sees edge-on): the ball's own
    // pattern carried on. The rows just inside the edge are mirrored out into the cap (so it meets the part the
    // camera saw without a seam), and smoothed round the ring toward the very pole, where every longitude meets: by
    // a size on the ball that grows mostly near the pole (up to 8 degrees of arc), so the pole itself is the ring's
    // average and the pattern doesn't pinch into a star there.
    std::vector<float> rowW(H, 0);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) rowW[y] += Aw[y * W + x] > 0 ? 1.f : 0.f;
    int top = 0, bot = H - 1;
    while (top < H / 2 && rowW[top] < W * 0.98f) top++;
    while (bot > H / 2 && rowW[bot] < W * 0.98f) bot--;
    for (int y = top; y <= bot; y++) {   // the few cells a good row is missing: the one before it in the row
        int x0 = 0;
        while (x0 < W && Aw[y * W + x0] <= 0) x0++;
        if (x0 == W) continue;
        for (int k = 1; k <= W; k++) {
            int x = (x0 + k) % W, px = (x0 + k - 1) % W;
            if (Aw[y * W + x] > 0) continue;
            for (int q = 0; q < 3; q++) A[((size_t)y * W + x) * 3 + q] = A[((size_t)y * W + px) * 3 + q];
            Aw[y * W + x] = 1e-3f;
        }
    }
    auto ringMean = [&](int y0, int y1, float out[3]) {
        double acc[3] = { 0, 0, 0 }; int k = 0;
        for (int y = std::max(0, y0); y <= std::min(H - 1, y1); y++)
            for (int x = 0; x < W; x++) if (Aw[y * W + x] > 0) { for (int q = 0; q < 3; q++) acc[q] += A[((size_t)y * W + x) * 3 + q]; k++; }
        for (int q = 0; q < 3; q++) out[q] = k ? (float)(acc[q] / k) : 128;
    };
    float topC[3], botC[3];
    ringMean(top, top + H / 36, topC);
    ringMean(bot - H / 36, bot, botC);
    std::vector<double> pre((size_t)(3 * W + 1) * 3);
    std::vector<float> row((size_t)W * 3);
    for (int cap = 0; cap < 2 && top <= bot; cap++) {
        int edge = cap == 0 ? top : bot, n = cap == 0 ? top : H - 1 - bot;
        for (int k = 1; k <= n; k++) {
            int y = cap == 0 ? edge - k : edge + k;
            int ys = std::min(bot, std::max(top, cap == 0 ? edge + k - 1 : edge - k + 1));   // its mirror inside the edge
            float lat = (0.5f - (y + 0.5f) / H) * 3.1415927f;
            float fr = (float)k / n, arc = 8.f * fr * fr * fr;                                // degrees of arc on the ball
            float lonDeg = cosf(lat) > 1e-4f ? arc / cosf(lat) : 360.f;
            int r = std::min(W / 2, (int)(lonDeg / (360.f / W) + 0.5f));
            for (int x = 0; x < W; x++) for (int q = 0; q < 3; q++) row[x * 3 + q] = A[((size_t)ys * W + x) * 3 + q];
            for (int pass = 0; pass < 2 && r > 0; pass++) {   // a box blur round the ring (it wraps), twice
                for (int q = 0; q < 3; q++) pre[q] = 0;
                for (int x = 0; x < 3 * W; x++) for (int q = 0; q < 3; q++) pre[(x + 1) * 3 + q] = pre[x * 3 + q] + row[(x % W) * 3 + q];
                for (int x = 0; x < W; x++) {
                    int a = x + W - r, b = x + W + r;   // the window in the row three times over (r <= W / 2)
                    for (int q = 0; q < 3; q++) row[x * 3 + q] = (float)((pre[(b + 1) * 3 + q] - pre[a * 3 + q]) / (b - a + 1));
                }
            }
            for (int x = 0; x < W; x++) for (int q = 0; q < 3; q++) A[((size_t)y * W + x) * 3 + q] = row[x * 3 + q];
        }
    }
    std::fill(Aw.begin(), Aw.end(), 1.f);
    uint8_t fill[3];
    for (int q = 0; q < 3; q++) fill[q] = (uint8_t)std::min(255.f, std::max(0.f, (topC[q] + botC[q]) * 0.5f));
    return BPBallSheetBy([&](const float d[3], uint8_t *out) {
        float f0 = d[0] * front[0] + d[1] * front[1] + d[2] * front[2];
        float r0 = d[0] * rt[0] + d[1] * rt[1] + d[2] * rt[2];
        float u0 = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        float c3[3];
        sampleA(atan2f(r0, f0), asinf(std::max(-1.f, std::min(1.f, u0))), c3);
        for (int q = 0; q < 3; q++) out[q] = (uint8_t)std::min(255.f, std::max(0.f, c3[q] + 0.5f));
    }, fill);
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

// ---- a ball from a few photos of its sides: a seller's photos rather than a studio's (a phone's camera, close; the
// room's light; a cloth under the ball). For each photo, where the ball is in it and which side of the ball faces the
// camera are given (worked out once and kept with a ready-made ball: docs/BALL_LIBRARY.md); the photos are put round
// the ball, their light evened, their reflections let go, and blended where they meet. Built for Storm's Lucid, four
// photos a quarter turn apart that don't share enough of the ball to be lined up exactly by their patterns.
// (A pure white mark is taken for a reflection and painted out: the Lucid's pale swirls are cream, and stay.)
struct BPBallView {
    BPImage photo;                            // empty: the photo didn't come (left out)
    float cx = 0.5f, cy = 0.5f, r = 0.45f;    // the ball's outline: its centre (fractions of the photo's width, height), radius (of its width)
    float yaw = 0, pitch = 0, roll = 0;       // degrees: the ball turned so its longitude yaw faces the camera, tipped up by pitch, the photo turned by roll
    float dist = 6;                           // the camera's distance from the ball's centre, in ball radii
    std::vector<std::array<float, 3>> erase;  // marks to paint out (a mark another photo also shows): x, y (fractions of width, height), radius (of width)
};

// A float plane (or several, interleaved) blurred where wt says (BPBoxBlur), divided back: the weighted mean round each place.
inline void BPBlurMasked(std::vector<float> &v, int ch, const std::vector<float> &wt, int W, int H, int rad) {
    std::vector<float> one((size_t)W * H), w;
    for (int c = 0; c < ch; c++) {
        for (size_t i = 0; i < one.size(); i++) one[i] = v[i * ch + c] * wt[i];
        w = wt;
        BPBoxBlur(one, w, W, H, rad);
        for (size_t i = 0; i < one.size(); i++) v[i * ch + c] = w[i] > 1e-6f ? one[i] / w[i] : 0;
    }
}

// A nearly one-colour ball whose faint pattern is kept (a ready-made ball checked so: Venom Shock's marbling), from
// its photo (L from BPBallLookFrom on it): the clean picture becomes the cover's colour times the photo's fine detail
// (each pixel against the photo round it within about a twelfth of the ball), so the photo's broad light needn't be
// evened (evening it round a bright logo left a dark halo). The studio's white light (greyer and brighter than round
// it) and the logo with a margin round it are left out and filled with the pattern from round them (piece by piece,
// matched to what's next to each piece), and the detail fades out towards the rim, seen edge-on and washed out. (The back is the front
// seen through the ball: these showed there as a pale ring, a white arc and a ghost of the logo.)
inline void BPBallLookFaint(const BPImage &photo, BPBallLook &L) {
    const int n = L.n;
    BPImage w;
    std::vector<uint8_t> in;
    if (n <= 0 || !BPBallDiscEven(photo, n, w, in, false)) return;
    const size_t N = (size_t)n * n;
    const float half = n * 0.5f;
    auto sat = [](const float *p) { float mx = std::max(p[0], std::max(p[1], p[2])); return mx > 1 ? (mx - std::min(p[0], std::min(p[1], p[2]))) / mx : 0.f; };
    auto lum = [](const float *p) { return 0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]; };
    const float cov[3] = { (float)L.color[0], (float)L.color[1], (float)L.color[2] };
    const float satC = sat(cov);
    std::vector<uint8_t> hole(N, 0);   // the logo, a margin round it, then the studio's light
    const int mr = std::max(3, n / 64), wr = std::max(3, n / 64);
    auto disc = [&](int x, int y, int r) {
        for (int yy = std::max(0, y - r); yy <= std::min(n - 1, y + r); yy++)
            for (int xx = std::max(0, x - r); xx <= std::min(n - 1, x + r); xx++)
                if ((xx - x) * (xx - x) + (yy - y) * (yy - y) <= r * r) hole[(size_t)yy * n + xx] = 1;
    };
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            size_t i = (size_t)y * n + x;
            float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half;
            if (dx * dx + dy * dy > 0.94f) in[i] = 0;
            if (L.logo.w == n && L.logo.at(x, y)[3]) disc(x, y, mr);
        }
    std::vector<float> v(N * 3), wt(N, 0), base;
    for (size_t i = 0; i < N; i++)
        for (int c = 0; c < 3; c++) v[i * 3 + c] = w.px[i * 4 + c];
    for (int pass = 0; pass < 2; pass++) {   // the second time without the studio's light found the first
        for (size_t i = 0; i < N; i++) wt[i] = in[i] && !hole[i] ? 1.f : 0.f;
        base = v;
        BPBlurMasked(base, 3, wt, n, n, std::max(3, n / 12));
        if (pass || satC < 0.25f) break;   // (a grey cover: white light can't be told from it)
        std::vector<uint8_t> white(N, 0);
        for (size_t i = 0; i < N; i++)
            white[i] = in[i] && !hole[i] && sat(&v[i * 3]) < 0.8f * std::max(sat(&base[i * 3]), 0.8f * satC) && lum(&v[i * 3]) > 1.08f * lum(&base[i * 3]);
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                if (white[(size_t)y * n + x]) disc(x, y, wr);
    }
    std::vector<float> det(N * 3, 1);   // the fine detail: this pixel against round it
    for (size_t i = 0; i < N; i++)
        if (wt[i] > 0)
            for (int c = 0; c < 3; c++) det[i * 3 + c] = std::min(1.6f, std::max(0.5f, (v[i * 3 + c] + 2) / (base[i * 3 + c] + 2)));
    // a hole: filled from its edge inwards, each pixel taken from the pattern outside where its neighbourhood (7 x 7,
    // what's known or already filled) matches best: candidates are where its filled neighbours' pixels came from,
    // moved along, and a few at random, so the pattern runs on into the hole in pieces as it is, with no seam
    std::vector<float> fill(det);
    std::vector<float> dist(N, 0);   // how far into the hole (pixels; chamfer): the order
    for (size_t i = 0; i < N; i++) dist[i] = hole[i] && in[i] ? 1e9f : 0;
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < n * n; k++) {
            int i = pass ? n * n - 1 - k : k, x = i % n, y = i / n, sg = pass ? 1 : -1;
            if (dist[i] == 0) continue;
            const int nb[4][2] = { { sg, 0 }, { 0, sg }, { sg, sg }, { -sg, sg } };
            for (auto &o : nb) {
                int xx = x + o[0], yy = y + o[1];
                if (xx < 0 || yy < 0 || xx >= n || yy >= n) continue;
                dist[i] = std::min(dist[i], dist[(size_t)yy * n + xx] + (o[0] && o[1] ? 1.41f : 1.f));
            }
        }
    std::vector<int> order, pool, src(N, -1);
    std::vector<uint8_t> have(N, 0);   // known, or filled already
    for (size_t i = 0; i < N; i++) {
        if (wt[i] > 0) { have[i] = 1; src[i] = (int)i; }
        if (hole[i] && in[i]) order.push_back((int)i);
        float dx = ((int)(i % n) + 0.5f - half) / half, dy = ((int)(i / n) + 0.5f - half) / half;
        if (wt[i] > 0 && dx * dx + dy * dy < 0.56f) pool.push_back((int)i);   // random picks: well inside the rim
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return dist[a] < dist[b]; });
    uint32_t rng = 0x9e3779b9u;
    const int R = 3;
    auto cost = [&](int x, int y, int cx, int cy) {   // the two neighbourhoods' difference (mean square), or -1
        float e = 0;
        int m = 0;
        for (int oy = -R; oy <= R; oy++)
            for (int ox = -R; ox <= R; ox++) {
                int ax = x + ox, ay = y + oy, bx = cx + ox, by = cy + oy;
                if (ax < 0 || ay < 0 || ax >= n || ay >= n || bx < 0 || by < 0 || bx >= n || by >= n) continue;
                size_t ia = (size_t)ay * n + ax, ib = (size_t)by * n + bx;
                if (!have[ia] || wt[ib] <= 0) continue;
                for (int c = 0; c < 3; c++) { float d = fill[ia * 3 + c] - det[ib * 3 + c]; e += d * d; }
                m++;
            }
        return m >= 6 ? e / m : -1.f;
    };
    for (int i : order) {
        int x = i % n, y = i / n, best = -1;
        float bestE = 1e30f;
        auto tryCand = [&](int c) {
            if (c < 0 || c >= (int)N || wt[c] <= 0) return;
            float e = cost(x, y, c % n, c / n);
            if (e >= 0 && e < bestE) { bestE = e; best = c; }
        };
        for (int oy = -1; oy <= 1; oy++)
            for (int ox = -1; ox <= 1; ox++) {
                int nx = x + ox, ny = y + oy;
                if ((!ox && !oy) || nx < 0 || ny < 0 || nx >= n || ny >= n) continue;
                int sn = src[(size_t)ny * n + nx];
                if (sn < 0) continue;
                int sx = sn % n - ox, sy = sn / n - oy;   // where that neighbour came from, moved to this pixel
                if (sx >= 0 && sy >= 0 && sx < n && sy < n) tryCand(sy * n + sx);
            }
        for (int t = 0; t < 12 && !pool.empty(); t++) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            tryCand(pool[rng % pool.size()]);
        }
        if (best < 0) continue;   // (nothing known round it yet: the cover's colour)
        for (int c = 0; c < 3; c++) fill[(size_t)i * 3 + c] = det[(size_t)best * 3 + c];
        src[i] = best;
        have[i] = 1;
    }
    L.clean.make(n, n);
    for (size_t i = 0; i < N; i++) {
        uint8_t *p = &L.clean.px[i * 4];
        float dx = ((int)(i % n) + 0.5f - half) / half, dy = ((int)(i / n) + 0.5f - half) / half;
        float rim = std::min(1.f, std::max(0.f, (0.86f - sqrtf(dx * dx + dy * dy)) / 0.14f));
        const float *d = hole[i] ? &fill[i * 3] : &det[i * 3];
        for (int c = 0; c < 3; c++) p[c] = (uint8_t)std::min(255.f, std::max(0.f, cov[c] * (1 + rim * (d[c] - 1)) + 0.5f));
        p[3] = 255;
    }
    L.solid = false;
    L.allRound = true;
}

// A photo of the ball's back too (B from BPBallLookFrom, and BPBallLookFaint if L had it): each half of the ball then
// shows its own photo and logos (Venom Shock: the snake and VENOM on the front, Motiv's M and MOTIV on the back), the
// back in the front's cover colour, rather than the front seen through the ball. A wrapped pattern takes from both.
inline bool BPBallLookSetBack(BPBallLook &L, const BPBallLook &B) {
    if (B.n != L.n || B.clean.w != B.n) return false;
    L.backClean = B.clean;
    L.backLogo = B.logo;
    L.backLogoPixels = B.logoPixels;
    for (int c = 0; c < 3; c++) L.backColor[c] = B.color[c];
    if (B.solid && !L.allRound) {   // a one-colour back: its cover colour all over it
        for (size_t i = 0; i + 3 < L.backClean.px.size(); i += 4)
            for (int c = 0; c < 3; c++) L.backClean.px[i + c] = B.color[c];
    }
    return true;
}

// A ball kept for its faint pattern, from a ready-made ball's photos of its front and back (the views turned 0 and 180:
// Venom Shock's two from bowling.com): each one's look (BPBallLookFrom, BPBallLookFaint), the back's set on the
// front's (BPBallLookSetBack). False unless both came and the ball was found in each.
inline bool BPBallLookFrontBack(const std::vector<BPBallView> &views, BPBallLook &L) {
    const BPBallView *f = nullptr, *b = nullptr;
    for (const BPBallView &v : views) {
        if (!v.photo.w) continue;
        if (fabsf(v.yaw) < 1 || fabsf(v.yaw - 360) < 1) f = &v;
        else if (fabsf(v.yaw - 180) < 1) b = &v;
    }
    BPBallLook F, B;
    if (!f || !b || !BPBallLookFrom(f->photo, F) || !BPBallLookFrom(b->photo, B)) return false;
    BPBallLookFaint(f->photo, F);
    BPBallLookFaint(b->photo, B);
    if (!F.allRound || !B.allRound || !BPBallLookSetBack(F, B)) return false;
    L = F;
    return true;
}

// A photo's ball as an n x n picture of the cover's own colours (0..1), split into its broad colour (lo) and its fine
// pattern (hi), and how much of each place is a reflection (spec, 0..1); ref: its typical brightness. The photo's
// light (a smooth fit of the log brightness against how squarely each place faces the camera and where it is,
// fitted round the cover's own colours) is divided out; reflections (bright and grey, or a small light far
// brighter than round it) and the marks to paint out take the colour round them.
inline bool BPBallViewPrep(const BPBallView &v, int n, std::vector<float> &lo, std::vector<float> &hi, std::vector<float> &spec, float &ref) {
    if (v.photo.w < 16 || v.photo.h < 16 || v.r <= 0) return false;
    const float PW = (float)v.photo.w, PH = (float)v.photo.h, cx = v.cx * PW, cy = v.cy * PH, r = v.r * PW, D = std::max(v.dist, 1.5f);
    const size_t N = (size_t)n * n;
    const float sc = n / 256.f;
    std::vector<float> col(N * 3, 0), cosv(N, 0), U(N), V(N), on(N, 0), lum(N, 0), sat(N, 0);
    spec.assign(N, 0);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            size_t i = (size_t)y * n + x;
            float u = (x + 0.5f) / n * 2 - 1, w = 1 - (y + 0.5f) / n * 2;
            U[i] = u; V[i] = w;
            float s[4];
            BPSample(v.photo, cx + u * r, cy - w * r, s);
            for (int c = 0; c < 3; c++) col[i * 3 + c] = s[c] / 255.f;
            if (u * u + w * w >= 0.985f) continue;
            on[i] = 1;
            float k = 1.f / sqrtf(D * D - 1), dx = u * k, dy = w * k, a = dx * dx + dy * dy + 1, b = -2 * D, c2 = D * D - 1;
            float disc = b * b - 4 * a * c2;
            if (disc < 0) continue;
            float t = (-b - sqrtf(disc)) / (2 * a), z = D - t, len = sqrtf(dx * t * dx * t + dy * t * dy * t + (D - z) * (D - z));
            cosv[i] = std::min(1.f, std::max(0.f, (D * z - 1) / std::max(len, 1e-6f)));
        }
    float sumOn = 0;
    for (size_t i = 0; i < N; i++) sumOn += on[i];
    if (sumOn < N * 0.5f) return false;
    for (size_t i = 0; i < N; i++) {
        const float *p = &col[i * 3];
        float mn = std::min(p[0], std::min(p[1], p[2])), mx = std::max(p[0], std::max(p[1], p[2]));
        sat[i] = (mx - mn) / std::max(mx, 1e-3f);
        lum[i] = (p[0] + p[1] + p[2]) / 3;
        spec[i] = std::min(1.f, std::max(0.f, (mn - 0.38f) / 0.25f)) * std::min(1.f, std::max(0.f, (0.30f - sat[i]) / 0.15f));
    }
    {   // a small light far brighter than round it
        std::vector<float> loc = lum, w = on;
        BPBlurMasked(loc, 1, on, n, n, std::max(1, (int)(6 * sc)));
        std::vector<float> spot(N, 0);
        for (size_t i = 0; i < N; i++)
            spot[i] = std::min(1.f, std::max(0.f, (lum[i] - loc[i] - 0.10f) / 0.10f)) * std::min(1.f, std::max(0.f, (0.45f - sat[i]) / 0.2f));
        std::vector<float> ones(N, 1.f);
        BPBlurMasked(spot, 1, ones, n, n, std::max(1, (int)(1.5f * sc)));
        for (size_t i = 0; i < N; i++) spec[i] = std::max(spec[i], spot[i]);
        (void)w;
    }
    for (const auto &e : v.erase) {   // marks painted out
        float ux = (e[0] * PW - cx) / r, vy = -(e[1] * PH - cy) / r, rr = std::max(e[2] * PW / r, 1e-3f);
        for (size_t i = 0; i < N; i++) {
            float d = sqrtf((U[i] - ux) * (U[i] - ux) + (V[i] - vy) * (V[i] - vy)) / rr;
            spec[i] = std::max(spec[i], std::min(1.f, std::max(0.f, 1.5f - d)));
        }
    }
    // the light: log brightness ~ 1, c, c^2, u, v, uv (c: how squarely the place faces the camera), fitted robustly
    // (the cover's own colours are what doesn't fit a smooth light, so they count less each round)
    std::vector<size_t> fit;
    for (size_t i = 0; i < N; i++) if (on[i] > 0 && cosv[i] > 0.08f && spec[i] < 0.05f) fit.push_back(i);
    if (fit.size() < 200) return false;
    auto basis = [&](size_t i, double b[6]) { float c = cosv[i]; b[0] = 1; b[1] = c; b[2] = c * c; b[3] = U[i]; b[4] = V[i]; b[5] = U[i] * V[i]; };
    std::vector<float> L(N);
    for (size_t i = 0; i < N; i++) L[i] = logf(std::max(lum[i], 0.01f));
    std::vector<double> wgt(fit.size(), 1.0);
    double coef[6] = { 0, 0, 0, 0, 0, 0 };
    std::vector<float> res(fit.size());
    for (int it = 0; it < 6; it++) {
        double M[6][7] = {};
        for (size_t k = 0; k < fit.size(); k++) {
            double b[6], w2 = wgt[k] * wgt[k];
            basis(fit[k], b);
            for (int a = 0; a < 6; a++) { for (int c = 0; c < 6; c++) M[a][c] += w2 * b[a] * b[c]; M[a][6] += w2 * b[a] * L[fit[k]]; }
        }
        for (int a = 0; a < 6; a++) M[a][a] += 1e-6;
        for (int c = 0; c < 6; c++) {   // Gaussian elimination with the largest pivot
            int pv = c;
            for (int a = c + 1; a < 6; a++) if (fabs(M[a][c]) > fabs(M[pv][c])) pv = a;
            for (int k = 0; k < 7; k++) std::swap(M[c][k], M[pv][k]);
            if (fabs(M[c][c]) < 1e-12) continue;
            for (int a = 0; a < 6; a++) {
                if (a == c) continue;
                double f = M[a][c] / M[c][c];
                for (int k = c; k < 7; k++) M[a][k] -= f * M[c][k];
            }
        }
        for (int a = 0; a < 6; a++) coef[a] = fabs(M[a][a]) > 1e-12 ? M[a][6] / M[a][a] : 0;
        for (size_t k = 0; k < fit.size(); k++) {
            double b[6], e = 0;
            basis(fit[k], b);
            for (int a = 0; a < 6; a++) e += b[a] * coef[a];
            res[k] = fabsf(L[fit[k]] - (float)e);
        }
        std::vector<float> tmp = res;
        std::nth_element(tmp.begin(), tmp.begin() + tmp.size() / 2, tmp.end());
        double sres = tmp[tmp.size() / 2] * 1.5 + 1e-3;
        for (size_t k = 0; k < fit.size(); k++) wgt[k] = 1.0 / std::max(1.0, res[k] / sres);
    }
    {
        std::vector<float> mid;
        for (size_t i : fit) if (cosv[i] > 0.6f) mid.push_back(L[i]);
        if (mid.empty()) return false;
        std::nth_element(mid.begin(), mid.begin() + mid.size() / 2, mid.end());
        ref = expf(mid[mid.size() / 2]);
    }
    std::vector<float> flat(N * 3);
    for (size_t i = 0; i < N; i++) {
        double b[6], e = 0;
        basis(i, b);
        for (int a = 0; a < 6; a++) e += b[a] * coef[a];
        float g = ref / std::max((float)exp(e), 1e-3f);
        for (int c = 0; c < 3; c++) flat[i * 3 + c] = std::min(1.f, std::max(0.f, col[i * 3 + c] * g));
    }
    {   // reflections and painted-out marks: the colour round them (the cover under the light)
        std::vector<float> base = flat, keep(N);
        for (size_t i = 0; i < N; i++) keep[i] = (1 - spec[i]) * on[i];
        BPBlurMasked(base, 3, keep, n, n, std::max(2, (int)(14 * sc)));
        for (size_t i = 0; i < N; i++)
            for (int c = 0; c < 3; c++) flat[i * 3 + c] = flat[i * 3 + c] * (1 - spec[i]) + std::min(1.f, std::max(0.f, base[i * 3 + c])) * spec[i];
    }
    lo = flat;
    BPBlurMasked(lo, 3, on, n, n, std::max(2, (int)(14 * sc)));
    hi.resize(N * 3);
    for (size_t i = 0; i < N * 3; i++) hi[i] = flat[i] - lo[i];
    return true;
}

// The game's 512 sheet from photos of the ball's sides (BPBallView). Each place on the ball takes its broad colour
// from every photo that sees it, weighted by how squarely (so photos meet without a line), and its fine pattern
// from the one that sees it best (so a mark isn't doubled where they meet); each photo brought to the same
// brightness. Places no photo sees well (round the top and bottom, and where a photo didn't come) carry on the
// pattern next to them: in each row from the side, and into the caps the band just inside the edge reflected back
// and forth outward with its orange marks (logos, the pin) painted out, smoothed round the ring toward the pole.
inline BPImage BPBallSheetFromViews(const std::vector<BPBallView> &views, const float front[3], const float up[3], bool mirror) {
    const int n = 256, W = 720, H = 360;
    struct Prep { std::vector<float> lo, hi, spec; float ref = 1; float R[9]; float D = 6; };
    std::vector<Prep> ps;
    for (const BPBallView &v : views) {
        Prep p;
        if (!BPBallViewPrep(v, n, p.lo, p.hi, p.spec, p.ref)) continue;
        float y = -v.yaw * 0.0174533f, pt = v.pitch * 0.0174533f, rl = v.roll * 0.0174533f;
        float Ry[9] = { cosf(y), 0, sinf(y), 0, 1, 0, -sinf(y), 0, cosf(y) };
        float Rx[9] = { 1, 0, 0, 0, cosf(pt), -sinf(pt), 0, sinf(pt), cosf(pt) };
        float Rz[9] = { cosf(rl), -sinf(rl), 0, sinf(rl), cosf(rl), 0, 0, 0, 1 };
        auto mul = [](const float *a, const float *b, float *o) {
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
        };
        float t[9];
        mul(Rx, Ry, t);
        mul(Rz, t, p.R);   // camera = R ball
        p.D = std::max(v.dist, 1.5f);
        ps.push_back(std::move(p));
    }
    uint8_t fill[3] = { 128, 128, 128 };
    if (ps.empty()) return BPBallSheetBy([&](const float *, uint8_t *o) { o[0] = o[1] = o[2] = 128; }, fill);
    {   // the same brightness for all: each to the photos' median
        std::vector<float> refs;
        for (auto &p : ps) refs.push_back(p.ref);
        std::nth_element(refs.begin(), refs.begin() + refs.size() / 2, refs.end());
        float g0 = refs[refs.size() / 2];
        for (auto &p : ps) { float g = g0 / std::max(p.ref, 1e-3f); for (float &q : p.lo) q *= g; for (float &q : p.hi) q *= g; }
    }
    auto bil = [&](const std::vector<float> &pl, int ch, float x, float y, float *out) {
        x = std::min(std::max(x, 0.f), n - 1.001f); y = std::min(std::max(y, 0.f), n - 1.001f);
        int ix = (int)x, iy = (int)y;
        float fx = x - ix, fy = y - iy;
        for (int c = 0; c < ch; c++) {
            float a = pl[((size_t)iy * n + ix) * ch + c], b = pl[((size_t)iy * n + ix + 1) * ch + c];
            float d = pl[((size_t)(iy + 1) * n + ix) * ch + c], e = pl[((size_t)(iy + 1) * n + ix + 1) * ch + c];
            out[c] = (a * (1 - fx) + b * fx) * (1 - fy) + (d * (1 - fx) + e * fx) * fy;
        }
    };
    std::vector<float> A((size_t)W * H * 3, 0), cmax((size_t)W * H, 0);
    std::vector<uint8_t> has((size_t)W * H, 0);
    for (int y = 0; y < H; y++) {
        float lat = 1.5707963f - (y + 0.5f) / H * 3.1415927f, cl = cosf(lat), sl = sinf(lat);
        for (int x = 0; x < W; x++) {
            float lon = (x + 0.5f) / W * 6.2831853f - 3.1415927f;
            float P[3] = { cl * sinf(lon), sl, cl * cosf(lon) };
            float lo[3] = { 0, 0, 0 }, hi[3] = { 0, 0, 0 }, lw = 0, hw = 0, cm = 0;
            for (const Prep &p : ps) {
                float X = p.R[0] * P[0] + p.R[1] * P[1] + p.R[2] * P[2], Y = p.R[3] * P[0] + p.R[4] * P[1] + p.R[5] * P[2];
                float Z = p.R[6] * P[0] + p.R[7] * P[1] + p.R[8] * P[2], D = p.D;
                if (Z <= 1.f / D) continue;
                float k = sqrtf(D * D - 1) / (D - Z), u = X * k, v = Y * k;
                if (u * u + v * v >= 0.96f) continue;
                float len = sqrtf(X * X + Y * Y + (D - Z) * (D - Z)), c = std::min(1.f, std::max(0.f, (D * Z - 1) / std::max(len, 1e-6f)));
                float px = (u + 1) * 0.5f * n - 0.5f, py = (1 - v) * 0.5f * n - 0.5f, l3[3], h3[3], sp;
                bil(p.lo, 3, px, py, l3); bil(p.hi, 3, px, py, h3); bil(p.spec, 1, px, py, &sp);
                float wl = c * c * c, c4 = c * c * c * c, wh = c4 * c4 * c4 * c4 * (1 - 0.8f * sp);
                for (int q = 0; q < 3; q++) { lo[q] += l3[q] * wl; hi[q] += h3[q] * wh; }
                lw += wl; hw += wh; cm = std::max(cm, c);
            }
            size_t i = (size_t)y * W + x;
            cmax[i] = cm;
            if (lw <= 1e-9f) continue;
            has[i] = 1;
            for (int q = 0; q < 3; q++) A[i * 3 + q] = std::min(1.f, std::max(0.f, lo[q] / lw + (hw > 1e-12f ? hi[q] / hw : 0)));
        }
    }
    // in each row, places no photo saw (a photo that didn't come): the nearest seen colour on each side, blended
    for (int y = 0; y < H; y++) {
        int first = -1;
        for (int x = 0; x < W && first < 0; x++) if (has[(size_t)y * W + x]) first = x;
        if (first < 0) continue;
        for (int x = 0; x < W; x++) {
            size_t i = (size_t)y * W + x;
            if (has[i]) continue;
            int l = 1, rr = 1;
            while (!has[(size_t)y * W + ((x - l) % W + W) % W]) l++;
            while (!has[(size_t)y * W + (x + rr) % W]) rr++;
            const float *a = &A[((size_t)y * W + ((x - l) % W + W) % W) * 3], *b = &A[((size_t)y * W + (x + rr) % W) * 3];
            float f = (float)l / (l + rr);
            for (int q = 0; q < 3; q++) A[i * 3 + q] = a[q] * (1 - f) + b[q] * f;
        }
    }
    {   // and blur those across, so a missing photo's place is a soft carry-on, not streaks
        std::vector<float> B = A, wt((size_t)W * H);
        for (size_t i = 0; i < wt.size(); i++) wt[i] = 1;
        BPBlurMasked(B, 3, wt, W, H, 6);
        for (size_t i = 0; i < wt.size(); i++) if (!has[i]) for (int q = 0; q < 3; q++) A[i * 3 + q] = B[i * 3 + q];
    }
    // the caps: per column, the rows some photo sees within about 70 degrees
    std::vector<int> topc(W, -1), botc(W, -1);
    for (int x = 0; x < W; x++) {
        for (int y = 0; y < H; y++) if (cmax[(size_t)y * W + x] > 0.34f) { if (topc[x] < 0) topc[x] = y; botc[x] = y; }
    }
    {   // columns no photo saw well: their neighbours' edges, in between
        std::vector<int> known;
        for (int x = 0; x < W; x++) if (topc[x] >= 0) known.push_back(x);
        if (known.empty()) for (int x = 0; x < W; x++) { topc[x] = H / 4; botc[x] = H * 3 / 4; }
        else for (int x = 0; x < W; x++) {
            if (topc[x] >= 0) continue;
            int a = -1, b = -1;
            for (int k = 1; k < W && (a < 0 || b < 0); k++) {
                if (a < 0 && topc[((x - k) % W + W) % W] >= 0 && std::find(known.begin(), known.end(), ((x - k) % W + W) % W) != known.end()) a = k;
                if (b < 0 && std::find(known.begin(), known.end(), (x + k) % W) != known.end()) b = k;
            }
            int xa = ((x - a) % W + W) % W, xb = (x + b) % W;
            float f = (float)a / (a + b);
            topc[x] = (int)(topc[xa] * (1 - f) + topc[xb] * f + 0.5f);
            botc[x] = (int)(botc[xa] * (1 - f) + botc[xb] * f + 0.5f);
        }
        std::vector<int> t2(W), b2(W);
        const int R = 20;
        for (int x = 0; x < W; x++) {
            int st = 0, sb = 0;
            for (int k = -R; k <= R; k++) { st += topc[((x + k) % W + W) % W]; sb += botc[((x + k) % W + W) % W]; }
            t2[x] = (st + R) / (2 * R + 1); b2[x] = (sb + R) / (2 * R + 1);
        }
        topc = t2; botc = b2;
    }
    // the band the caps are made from, its orange marks (logos, the pin) painted out
    std::vector<float> clean = A;
    {
        std::vector<float> keep((size_t)W * H, 1.f);
        std::vector<uint8_t> org((size_t)W * H, 0);
        for (size_t i = 0; i < keep.size(); i++) {
            const float *p = &A[i * 3];
            float mx = std::max(p[0], std::max(p[1], p[2])), mn = std::min(p[0], std::min(p[1], p[2]));
            if (mx < 0.43f || (mx - mn) / std::max(mx, 1e-3f) < 0.43f || p[0] < mx) continue;   // bright, saturated, red the strongest
            float hue = 60.f * (p[1] - p[2]) / std::max(mx - mn, 1e-3f);                     // red's side of the wheel
            if (hue <= 32.f && hue >= -16.f) org[i] = 1;
        }
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (org[(size_t)y * W + x])
                    for (int dy = -2; dy <= 2; dy++)
                        for (int dx = -2; dx <= 2; dx++) {
                            int yy = y + dy;
                            if (yy >= 0 && yy < H) keep[(size_t)yy * W + ((x + dx) % W + W) % W] = 0;
                        }
        std::vector<float> bg = A;
        BPBlurMasked(bg, 3, keep, W, H, 6);
        for (size_t i = 0; i < keep.size(); i++) if (keep[i] == 0) for (int q = 0; q < 3; q++) clean[i * 3 + q] = bg[i * 3 + q];
    }
    const int band = std::max(4, H * 26 / 360);
    auto pingpong = [&](int d) { d %= 2 * band; return d < band ? d : 2 * band - 1 - d; };
    std::vector<float> F = A;
    for (int x = 0; x < W; x++) {
        int t = std::max(0, topc[x]), b = std::min(H - 1, botc[x]);
        if (b < t) { t = H / 4; b = H * 3 / 4; }
        for (int y = 0; y < t; y++) {
            int ys = std::min(b, t + pingpong(t - 1 - y));
            for (int q = 0; q < 3; q++) F[((size_t)y * W + x) * 3 + q] = clean[((size_t)ys * W + x) * 3 + q];
        }
        for (int y = b + 1; y < H; y++) {
            int ys = std::max(t, b - pingpong(y - b - 1));
            for (int q = 0; q < 3; q++) F[((size_t)y * W + x) * 3 + q] = clean[((size_t)ys * W + x) * 3 + q];
        }
    }
    std::vector<double> pre((size_t)(3 * W + 1) * 3);
    std::vector<float> row((size_t)W * 3);
    for (int y = 0; y < H; y++) {
        bool any = false;
        for (int x = 0; x < W && !any; x++) any = y < topc[x] || y > botc[x];
        if (!any) continue;
        float latDeg = fabsf(90.f - (y + 0.5f) / H * 180.f), fr = std::min(1.f, std::max(0.f, (latDeg - 40.f) / 50.f));
        int rad = std::min(W / 2, (int)(powf(fr, 2.5f) * W / 10.f));
        for (int x = 0; x < W; x++) for (int q = 0; q < 3; q++) row[x * 3 + q] = F[((size_t)y * W + x) * 3 + q];
        for (int pass = 0; pass < 2 && rad > 0; pass++) {   // round the ring (it wraps), twice
            for (int q = 0; q < 3; q++) pre[q] = 0;
            for (int x = 0; x < 3 * W; x++) for (int q = 0; q < 3; q++) pre[(x + 1) * 3 + q] = pre[x * 3 + q] + row[(x % W) * 3 + q];
            for (int x = 0; x < W; x++) {
                int a = x + W - rad, b = x + W + rad;
                for (int q = 0; q < 3; q++) row[x * 3 + q] = (float)((pre[(b + 1) * 3 + q] - pre[a * 3 + q]) / (b - a + 1));
            }
        }
        for (int x = 0; x < W; x++) {
            if (y >= topc[x] && y <= botc[x]) continue;
            size_t i = (size_t)y * W + x;
            int d = y < topc[x] ? topc[x] - y : y - botc[x];
            float a = has[i] ? std::min(1.f, d / 6.f) : 1.f;   // a soft join with what the photos saw, over a few rows
            for (int q = 0; q < 3; q++) A[i * 3 + q] = row[x * 3 + q] * a + A[i * 3 + q] * (1 - a);
        }
    }
    double acc[3] = { 0, 0, 0 };
    for (size_t i = 0; i < (size_t)W * H; i++) for (int q = 0; q < 3; q++) acc[q] += A[i * 3 + q];
    for (int q = 0; q < 3; q++) fill[q] = (uint8_t)std::min(255.0, acc[q] / ((double)W * H) * 255 + 0.5);
    float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    if (mirror) for (float &c : rt) c = -c;
    return BPBallSheetBy([&](const float d[3], uint8_t *out) {
        float f0 = d[0] * front[0] + d[1] * front[1] + d[2] * front[2];
        float r0 = d[0] * rt[0] + d[1] * rt[1] + d[2] * rt[2];
        float u0 = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        float lon = atan2f(r0, f0), lat = asinf(std::max(-1.f, std::min(1.f, u0)));
        float gx = (lon + 3.1415927f) / 6.2831853f * W - 0.5f, gy = (1.5707963f - lat) / 3.1415927f * H - 0.5f;
        gy = std::min(std::max(gy, 0.f), H - 1.001f);
        int x0 = (int)floorf(gx), y0 = (int)gy;
        float fx = gx - x0, fy = gy - y0;
        for (int q = 0; q < 3; q++) {
            auto at = [&](int xx, int yy) { return A[((size_t)yy * W + ((xx % W) + W) % W) * 3 + q]; };
            float v = (at(x0, y0) * (1 - fx) + at(x0 + 1, y0) * fx) * (1 - fy) + (at(x0, y0 + 1) * (1 - fx) + at(x0 + 1, y0 + 1) * fx) * fy;
            out[q] = (uint8_t)std::min(255.f, std::max(0.f, v * 255 + 0.5f));
        }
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

// How shiny the ball is (0..1, BPBallShine) into the sheet's alpha: the game's ball shader multiplies its
// reflection by it (Legacy Reflective/Diffuse), and the menu's preview its highlight.
inline void BPSheetSetShine(BPImage &sheet, float shine) {
    uint8_t a = (uint8_t)std::min(255.f, std::max(0.f, shine * 255.f + 0.5f));
    for (size_t i = 3; i < sheet.px.size(); i += 4) sheet.px[i] = a;
}

// Bilinear RGBA sample of a square RGBA picture (size x size; x, y in pixels, clamped).
inline void BPSampleRaw(const uint8_t *img, int size, float x, float y, float out[4]) {
    x = std::min(std::max(x - 0.5f, 0.f), size - 1.001f);
    y = std::min(std::max(y - 0.5f, 0.f), size - 1.001f);
    int ix = (int)x, iy = (int)y, jx = std::min(ix + 1, size - 1), jy = std::min(iy + 1, size - 1);
    float fx = x - ix, fy = y - iy;
    const uint8_t *a = img + ((size_t)iy * size + ix) * 4, *b = img + ((size_t)iy * size + jx) * 4;
    const uint8_t *c = img + ((size_t)jy * size + ix) * 4, *d = img + ((size_t)jy * size + jx) * 4;
    for (int k = 0; k < 4; k++) out[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy;
}

// The sheet (RGBA, size x size) on a sphere of radius R pixels in the middle of out (RGBA, w x h, see-through around
// it), seen with the ball's direction fwd (OBJ frame, unit) facing you and up at the top of the picture (at right
// angles to fwd); what's on the picture's right is up x fwd, as in the sheet builders. lit: the menu's light (a lamp
// at the upper left and a highlight); else the sheet's colours as they are (to set against a photo).
inline void BPBallRenderView(const uint8_t *sheet, int size, const float fwd[3], const float up[3], float R, bool lit,
                             uint8_t *out, int w, int h) {
    const float ra[3] = { up[1] * fwd[2] - up[2] * fwd[1], up[2] * fwd[0] - up[0] * fwd[2], up[0] * fwd[1] - up[1] * fwd[0] };
    float cx = w * 0.5f, cy = h * 0.5f;
    const float L[3] = { -0.45f, 0.55f, 0.70f };   // light from the upper left, in front
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = out + ((size_t)y * w + x) * 4;
            float nx = (x + 0.5f - cx) / R, ny = (cy - y - 0.5f) / R, rr = nx * nx + ny * ny;
            if (rr >= 1.f) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
            float nz = sqrtf(1.f - rr);
            float d[3];
            for (int q = 0; q < 3; q++) d[q] = nx * ra[q] + ny * up[q] + nz * fwd[q];
            float u, v, t[4];
            BPBallUVAt(d, u, v);
            BPSampleRaw(sheet, size, u * size, (1.f - v) * size, t);   // blended, as the game's texture is
            float lam = std::max(0.f, nx * L[0] + ny * L[1] + nz * L[2]);
            float spec = lit ? powf(lam, 40.f) * 0.35f * (0.25f + 0.75f * t[3] / 255.f) : 0.f;   // a duller finish, a softer highlight
            float shade = lit ? 0.38f + 0.70f * lam : 1.f;
            for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, t[q] * shade + 255.f * spec);
            float edge = std::min(1.f, (1.f - sqrtf(rr)) * R);   // a soft edge, one pixel wide
            p[3] = (uint8_t)(255.f * edge);
        }
}

// One frame of the menu's spinning ball: the sheet (RGBA, size x size) on a lit sphere turned by angle (radians) round
// its up axis, the photo's front facing you at 0. out: RGBA (w x h), see-through around the ball.
inline void BPBallPreviewRender(const uint8_t *sheet, int size, float angle, uint8_t *out, int w, int h) {
    static const float front[3] = { 0, 0, -1 }, up[3] = { 0, 1, 0 };
    const float rt[3] = { up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2], up[0] * front[1] - up[1] * front[0] };
    float c = cosf(angle), s = sinf(angle);
    float fa[3];
    for (int q = 0; q < 3; q++) fa[q] = c * front[q] + s * rt[q];
    BPBallRenderView(sheet, size, fa, up, std::min(w, h) * 0.46f, true, out, w, h);
}
