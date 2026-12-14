// Custom ball import: src/BallTexture.h on drawn photos: the ball found in its cut-out, the light evened, a thin logo
// found and painted out, one colour against a pattern, the logo only on the front of the sheet, both sheet halves.
#include "BallTexture.h"
#include "BallDrill.h"
#include "TinyPng.h"
#include <stdio.h>

static int fails = 0, checks = 0;
static void ok(bool c, const char *what) { checks++; if (!c) { fails++; printf("  FAIL %s\n", what); } }

// A 300 x 300 photo: a ball of radius 140 (two colours left / right when two), lit from the top, a thin yellow cross.
static BPImage Photo(bool two) {
    BPImage im;
    im.make(300, 300);
    for (int y = 0; y < 300; y++)
        for (int x = 0; x < 300; x++) {
            float dx = x + 0.5f - 150, dy = y + 0.5f - 150;
            if (dx * dx + dy * dy > 140 * 140) continue;
            float light = 1.25f - 0.5f * (y / 300.f);
            uint8_t *p = im.at(x, y);
            bool blue = two && dx < 0;
            p[0] = (uint8_t)std::min(255.f, (blue ? 40 : 190) * light);
            p[1] = (uint8_t)std::min(255.f, (blue ? 60 : 30) * light);
            p[2] = (uint8_t)std::min(255.f, (blue ? 200 : 60) * light);
            p[3] = 255;
            if ((fabsf(dx) < 1.5f && fabsf(dy) < 40) || (fabsf(dy) < 1.5f && fabsf(dx) < 40)) { p[0] = 250; p[1] = 230; p[2] = 20; }
        }
    return im;
}

static bool Yellow(const uint8_t *p) { return p[0] > 180 && p[1] > 150 && p[2] < 110; }
// yellow or half yellow (a thin stroke drawn small and blended with the ball round it, as the game's texture is)
static bool Yellowish(const uint8_t *p) { return p[0] > 150 && p[1] > 100 && p[2] < 90; }

int main() {
    BPImage ph = Photo(false);
    float cx, cy, r;
    ok(BPFindBallDisc(ph, cx, cy, r) && fabsf(cx - 150) < 2 && fabsf(cy - 150) < 2 && fabsf(r - 140) < 2, "ball found from its cut-out");
    BPBallLook L;
    ok(BPBallLookFrom(ph, L), "look made");
    ok(L.solid, "one colour (the light doesn't make it a pattern)");
    ok(abs(L.color[0] - 190) < 45 && L.color[1] < 70 && L.color[2] < 110, "its colour is the ball's red");
    ok(L.logoPixels > 100, "the thin logo found");
    int left = 0;
    for (int y = 0; y < L.n; y++) for (int x = 0; x < L.n; x++) if (Yellow(L.clean.at(x, y))) left++;
    ok(left == 0, "the logo painted out of the clean picture");

    float front[3] = { 0, 0, -1 }, up[3] = { 0, 1, 0 };
    BPImage s = BPBallSheet(L, front, up, false);
    ok(s.w == 512 && s.h == 512, "a 512 sheet");
    int onFront = 0, onBack = 0, halfDiff = 0;
    for (int y = 0; y < 512; y++)
        for (int x = 0; x < 512; x++) {
            float u = (x + 0.5f) / 512, v = 1.f - (y + 0.5f) / 512, d[3];
            if (!BPBallDirAt(u < 0.5f ? u + 0.504f : u, v, d)) continue;
            if (Yellow(s.at(x, y))) (d[2] < 0 ? onFront : onBack)++;
            if (x >= 256 && x - 258 >= 0 && memcmp(s.at(x, y), s.at(x - 258, y), 3) != 0) halfDiff++;
        }
    ok(onFront > 50, "the logo on the front");
    ok(onBack == 0, "...and not on the back (shown once)");
    ok(halfDiff < 512 * 40, "both halves hold the same ball (the left one shifted by the game's offset)");

    BPBallLook P;
    ok(BPBallLookFrom(Photo(true), P) && !P.solid, "two colours: a pattern");
    float d[3];
    ok(BPBallDirAt(0.752f, 0.753f, d) && d[0] < -0.99f, "disc centre (u 0.752, v 0.753) is the -x pole");
    ok(BPBallDirAt(0.752f, 0.245f, d) && d[0] > 0.99f, "disc centre (u 0.752, v 0.245) is the +x pole");
    ok(BPBallDirAt(0.552f, 0.753f, d) && fabsf(d[0] + 0.259f) < 0.05f && d[1] > 0.9f, "lat -15, lon 0 where the mesh has it (0.552, 0.753)");
    ok(BPBallDirAt(0.753f, 0.447f, d) && d[0] > 0.2f && d[2] > 0.9f, "lat 15, lon 90 where the mesh has it (0.753, 0.447)");
    ok(!BPBallDirAt(0.52f, 0.5f, d), "between the discs: nothing");
    BPImage icon = BPBallIcon(ph);
    ok(icon.w == 256 && icon.at(128, 128)[3] == 255 && icon.at(2, 2)[3] == 0, "icon: the ball, square, cut-out kept");
    // the reverse mapping and the preview
    float worst = 0;
    for (int i = 0; i < 2000; i++) {
        float t = i * 0.37f, z = -1.f + 2.f * ((i * 7919) % 2000) / 1999.f, rr = sqrtf(std::max(0.f, 1 - z * z));
        float dd[3] = { rr * cosf(t), rr * sinf(t), z }, back[3], uu, vv;
        BPBallUVAt(dd, uu, vv);
        if (!BPBallDirAt(uu, vv, back)) { worst = 9; break; }
        worst = std::max(worst, fabsf(back[0] - dd[0]) + fabsf(back[1] - dd[1]) + fabsf(back[2] - dd[2]));
    }
    ok(worst < 0.01f, "a direction's place on the sheet maps back to it");
    std::vector<uint8_t> pv(120 * 120 * 4);
    BPBallPreviewRender(s.px.data(), 512, 0.f, pv.data(), 120, 120);
    const uint8_t *mid = &pv[(60 * 120 + 60) * 4], *corner = &pv[0];
    ok(mid[3] == 255 && corner[3] == 0, "preview: the ball in the middle, see-through corners");
    int yel = 0;
    for (int y = 40; y < 80; y++) for (int x = 40; x < 80; x++) yel += Yellowish(&pv[(y * 120 + x) * 4]);
    ok(yel > 10, "preview at 0: the logo faces you");
    BPBallPreviewRender(s.px.data(), 512, 3.1415927f, pv.data(), 120, 120);
    yel = 0;
    for (int y = 40; y < 80; y++) for (int x = 40; x < 80; x++) yel += Yellowish(&pv[(y * 120 + x) * 4]);
    ok(yel == 0, "...and turned half round, it's on the back");

    // shine: the sheet's alpha (the game's reflection strength) and the preview's highlight follow it
    {
        BPImage dull = s, shiny = s;
        BPSheetSetShine(dull, 0.2f);
        BPSheetSetShine(shiny, 1.f);
        bool even = true;
        for (size_t i = 3; i < dull.px.size(); i += 4) even &= dull.px[i] == 51 && shiny.px[i] == 255;
        ok(even, "shine: every texel's alpha (0.2 -> 51, 1 -> 255)");
        std::vector<uint8_t> a(120 * 120 * 4), b(120 * 120 * 4);
        BPBallPreviewRender(dull.px.data(), 512, 1.f, a.data(), 120, 120);
        BPBallPreviewRender(shiny.px.data(), 512, 1.f, b.data(), 120, 120);
        int brighter = 0;
        for (int y = 20; y < 60; y++) for (int x = 20; x < 60; x++) brighter += b[(y * 120 + x) * 4] > a[(y * 120 + x) * 4] + 10;   // the highlight (upper left)
        ok(brighter > 20, "...a polished ball's highlight brighter than a sanded one's in the preview");
    }

    // a turntable: frames of a ball red on its front half, blue behind (as seen turning): the sheet follows
    BPBallTurntable T;
    for (int k = 0; k < 30; k++) {
        BPImage fr;
        fr.make(200, 200);
        float th = 6.2831853f * k / 30;
        for (int y = 0; y < 200; y++)
            for (int x = 0; x < 200; x++) {
                float nx = (x + 0.5f - 100) / 90, ny = (100 - y - 0.5f) / 90, rr = nx * nx + ny * ny;
                if (rr > 1) continue;
                float nz = sqrtf(1 - rr);
                float f0 = cosf(th) * nz - sinf(th) * nx;   // the point's facing in frame 0's terms
                uint8_t *p = fr.at(x, y);
                p[0] = f0 > 0 ? 200 : 20; p[1] = 30; p[2] = f0 > 0 ? 30 : 200; p[3] = 255;
            }
        ok(BPTurntableAdd(T, fr, k, 30, 160), k == 0 ? "turntable frame read" : "");
    }
    BPImage ts = BPBallSheetFromTurntable(T, front, up, false);
    int good = 0, all = 0;
    for (int y = 0; y < 512; y += 4)
        for (int x = 256; x < 512; x += 4) {
            float d[3];
            if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
            float f = -d[2];
            if (fabsf(f) < 0.3f) continue;
            all++;
            const uint8_t *p = ts.at(x, y);
            good += (f > 0) == (p[0] > p[2]);
        }
    ok(all > 100 && good > all * 0.95, "turntable: the front red and the back blue where they really are");

    // ---- Storm's real turntable (measured from Ion Max Pearl's and !Q Tour Sapphire's 30 frames with
    // tools/dev/balls/ballkit fit): 12 degrees a frame (what faced you slides left), the camera 5 ball radii away and
    // a little above (4 degrees), the outline 0.985 of the found disc; the studio's light and reflections stay put
    // while the ball turns. A teal ball with a yellow cross on its front and a stripe on its right side.
    {
        const float D = 5.f, el = 4.f * 0.0174533f, sc = 0.985f;
        auto albedo = [](float lon, float lat, float out[3]) {   // degrees; lon 0 = the front, +90 = its right
            bool cross = (fabsf(lat - 10) < 3 && fabsf(lon) < 22) || (fabsf(lon) < 3 && fabsf(lat - 10) < 22);
            bool stripe = fabsf(lon - 90) < 3 && fabsf(lat) < 35;
            out[0] = cross || stripe ? 235 : 30; out[1] = cross || stripe ? 205 : 95; out[2] = cross || stripe ? 30 : 135;
        };
        BPBallTurntable S;
        const int N = 300;
        const float Rs = 110;   // the outline's radius in the picture
        for (int k = 0; k < 30; k++) {
            BPImage fr;
            fr.make(N, N);
            float th = 6.2831853f * k / 30, c = cosf(th), s = sinf(th);
            for (int y = 0; y < N; y++)
                for (int x = 0; x < N; x++) {
                    float u = (x + 0.5f - N / 2) / Rs, v = (N / 2 - y - 0.5f) / Rs;
                    float rr = u * u + v * v;
                    uint8_t *p = fr.at(x, y);
                    if (rr >= 1) { if (rr < 1.f / (sc * sc)) { p[0] = p[1] = p[2] = 200; p[3] = 255; } continue; }   // the soft edge
                    // the ray from the camera (0, 0, D) through (u, v) onto the ball (unit sphere), camera's terms
                    float kk = 1.f / sqrtf(D * D - 1), dx = u * kk, dy = v * kk, dz = -1;
                    float a = dx * dx + dy * dy + dz * dz, b = 2 * D * dz, cc = D * D - 1, t = (-b - sqrtf(b * b - 4 * a * cc)) / (2 * a);
                    float xc = dx * t, yc = dy * t, zc = D + dz * t;
                    float X = xc, Y = yc * cosf(el) + zc * sinf(el), Z = -yc * sinf(el) + zc * cosf(el);   // undo the camera's height
                    float f0 = c * Z - s * X, r0 = c * X + s * Z;   // the ball's own terms (front, right, up = Y)
                    float A[3];
                    albedo(atan2f(r0, f0) * 57.29578f, asinf(std::max(-1.f, std::min(1.f, Y))) * 57.29578f, A);
                    float lam = std::max(0.f, -0.45f * xc + 0.55f * yc + 0.70f * zc);
                    float sh = 0.55f + 0.6f * lam;
                    float refl = 170 * expf(-((u + 0.72f) * (u + 0.72f) + (v - 0.45f) * (v - 0.45f)) / 0.015f) + (v < -0.55f ? 80 * std::min(1.f, (-0.55f - v) * 4) : 0);
                    for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, A[q] * sh + refl);
                    p[3] = 255;
                }
            ok(BPTurntableAdd(S, fr, k, 30), k == 0 ? "Storm-like turntable frame read" : "");
        }
        S.cam = BPTurntableCam();
        S.cam.dist = 7; S.cam.elev = 0; S.cam.scale = 1.005f;   // start away from the truth: the fit finds it
        float apart = BPTurntableFit(S);
        printf("  (fitted camera: %.1f radii, %.1f deg up, outline %.3f; frames apart %.1f)\n", S.cam.dist, S.cam.elev * 57.29578f, S.cam.scale, apart);
        ok(fabsf(S.cam.dist - D) <= 0.75f && fabsf(S.cam.elev - el) <= 0.06f && fabsf(S.cam.scale - sc) <= 0.02f,
           "the turntable's camera fitted from its frames (distance, height, outline)");
        BPImage sh = BPBallSheetFromTurntable(S, front, up, false);
        double err = 0;
        int n = 0, ghosts = 0, capBad = 0, caps = 0, glare = 0, stripeSeen = 0;
        for (int y = 0; y < 512; y += 2)
            for (int x = 256; x < 512; x += 2) {
                float dd[3];
                if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, dd)) continue;
                float f0 = -dd[2], r0 = -dd[0], u0 = dd[1];   // front (0,0,-1), right up x front = (-1,0,0), up (0,1,0)
                float lon = atan2f(r0, f0) * 57.29578f, lat = asinf(std::max(-1.f, std::min(1.f, u0))) * 57.29578f, A[3];
                albedo(lon, lat, A);
                const uint8_t *p = sh.at(x, y);
                bool yellow = p[0] > 150 && p[1] > 130 && p[2] < 110;
                if (fabsf(lat) < 55) { for (int q = 0; q < 3; q++) err += fabsf(p[q] - A[q]); n += 3; }
                // a copy of the stripe or cross where there's none (more than 5 degrees from either)
                bool nearMark = (fabsf(lat - 10) < 8 && fabsf(lon) < 27) || (fabsf(lon) < 8 && fabsf(lat - 10) < 27) || (fabsf(lon - 90) < 8 && fabsf(lat) < 40);
                if (yellow && !nearMark) ghosts++;
                if (yellow && fabsf(lon - 90) < 3 && fabsf(lat) < 30) stripeSeen++;
                if (!nearMark && 0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2] > 0.299f * 30 + 0.587f * 95 + 0.114f * 135 + 45) glare++;
                if (fabsf(lat) > 78) { caps++; if (abs(p[0] - 30) + abs(p[1] - 95) + abs(p[2] - 135) > 60) capBad++; }
            }
        err /= std::max(n, 1);
        printf("  (Storm-like turntable: mean error %.1f, ghost texels %d, stripe texels %d, glare texels %d, cap texels off %d of %d)\n",
               err, ghosts, stripeSeen, glare, capBad, caps);
        ok(err < 14, "Storm-like turntable: the sheet is the ball's own colours (mean error under 14 of 255)");
        ok(stripeSeen > 40 && ghosts < 20, "...the marks where they are, once (no copies beside them)");
        ok(glare < 40, "...the studio's reflections aren't painted on the ball");
        ok(caps > 50 && capBad < caps / 20, "...and the top and bottom are the ball's colour (no grey circle)");
    }

    // ---- the top and bottom (never seen squarely) carry on the ball's own pattern instead of one flat colour: a
    // ball striped from pole to pole (dark and light blue, 12 stripes round), shot like Storm's turntable
    {
        const float D = 5.f, el = 0.f, sc = 0.985f;
        auto striped = [](float lon, float, float out[3]) {
            bool dark = sinf(lon * 6 * 0.0174533f) > 0;
            out[0] = dark ? 20 : 90; out[1] = dark ? 40 : 160; out[2] = dark ? 110 : 220;
        };
        BPBallTurntable S;
        const int N = 300;
        const float Rs = 110;
        for (int k = 0; k < 30; k++) {
            BPImage fr;
            fr.make(N, N);
            float th = 6.2831853f * k / 30, c = cosf(th), s = sinf(th);
            for (int y = 0; y < N; y++)
                for (int x = 0; x < N; x++) {
                    float u = (x + 0.5f - N / 2) / Rs, v = (N / 2 - y - 0.5f) / Rs, rr = u * u + v * v;
                    uint8_t *p = fr.at(x, y);
                    if (rr >= 1) { if (rr < 1.f / (sc * sc)) { p[0] = p[1] = p[2] = 200; p[3] = 255; } continue; }
                    float kk = 1.f / sqrtf(D * D - 1), dx = u * kk, dy = v * kk, dz = -1;
                    float a = dx * dx + dy * dy + dz * dz, b = 2 * D * dz, cc = D * D - 1, t = (-b - sqrtf(b * b - 4 * a * cc)) / (2 * a);
                    float X = dx * t, Y = dy * t, Z = D + dz * t;
                    float f0 = c * Z - s * X, r0 = c * X + s * Z, A[3];
                    striped(atan2f(r0, f0) * 57.29578f, 0, A);
                    float sh = 0.6f + 0.5f * std::max(0.f, -0.45f * X + 0.55f * Y + 0.70f * Z);
                    for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, A[q] * sh);
                    p[3] = 255;
                }
            BPTurntableAdd(S, fr, k, 30);
        }
        S.cam.dist = D; S.cam.elev = el; S.cam.scale = sc;
        BPImage sh = BPBallSheetFromTurntable(S, front, up, false);
        int right = 0, all = 0, edgeDiff = 0, edgeN = 0;
        for (int y = 0; y < 512; y++)
            for (int x = 256; x < 512; x++) {
                float dd[3];
                if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, dd)) continue;
                float f0 = -dd[2], r0 = -dd[0], lat = asinf(std::max(-1.f, std::min(1.f, dd[1]))) * 57.29578f, lon = atan2f(r0, f0) * 57.29578f, A[3];
                striped(lon, lat, A);
                if (fabsf(fmodf(lon + 720, 30.f) - 15) > 12 || fabsf(fmodf(lon + 720, 30.f)) < 3) continue;   // away from stripe edges
                const uint8_t *p = sh.at(x, y);
                if (fabsf(lat) > 76 && fabsf(lat) < 82) { all++; right += (p[2] > 165) == (A[2] > 165); }
            }
        printf("  (striped ball: %d of %d texels in the top and bottom caps (76..82 degrees) have the right stripe)\n", right, all);
        ok(all > 100 && right > all * 0.85, "the top and bottom carry on the ball's pattern (stripes reach into the caps)");
        (void)edgeDiff; (void)edgeN;
    }

    // ---- a bold logo (Motiv's Venom Shock: a big solid orange snake and lettering on a purple marbled ball): too
    // thick for the thin-stroke search, found as a strong colour the cover doesn't otherwise have, gathered in the
    // middle; on the front once, not mirrored onto the back. A ball whose second colour is all over it keeps it.
    {
        auto bold = [](bool swirl) {
            BPImage im;
            im.make(300, 300);
            for (int y = 0; y < 300; y++)
                for (int x = 0; x < 300; x++) {
                    float dx = x + 0.5f - 150, dy = y + 0.5f - 150;
                    if (dx * dx + dy * dy > 140 * 140) continue;
                    float light = 1.2f - 0.4f * (y / 300.f), m = 0.5f + 0.5f * sinf(dx * 0.05f + 3 * sinf(dy * 0.03f));   // marbled
                    uint8_t *p = im.at(x, y);
                    float c[3] = { 70 + 30 * m, 30 + 20 * m, 140 + 60 * m };   // purple / blue
                    bool orange = swirl ? sinf(dx * 0.03f + dy * 0.02f) > 0.55f                                         // a swirl all over
                                        : (fabsf(dy + 25) < 28 && fabsf(dx) < 50 && !(fabsf(dx) < 14 && fabsf(dy + 25) < 10)) ||   // a solid shape
                                          (fabsf(dy - 35) < 12 && fabsf(dx) < 60 && fmodf(fabsf(dx) + 100, 24) < 18);              // block letters
                    if (orange) { c[0] = 240; c[1] = 95; c[2] = 35; }
                    for (int k = 0; k < 3; k++) p[k] = (uint8_t)std::min(255.f, c[k] * light);
                    p[3] = 255;
                }
            return im;
        };
        auto isOrange = [](const uint8_t *p) { return p[0] > 170 && p[1] > 55 && p[1] < 150 && p[2] < 90; };
        float fr[3] = { 0, 0, -1 }, upv[3] = { 0, 1, 0 };
        BPBallLook B;
        ok(BPBallLookFrom(bold(false), B) && B.logoPixels > 2000, "a bold logo found (too thick for the thin-stroke search)");
        BPImage sb = BPBallSheet(B, fr, upv, false);
        int fOr = 0, bOr = 0;
        for (int y = 0; y < 512; y++)
            for (int x = 256; x < 512; x++) {
                float d[3];
                if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
                if (isOrange(sb.at(x, y))) (d[2] < 0 ? fOr : bOr)++;
            }
        printf("  (bold logo: orange texels on the front %d, on the back %d)\n", fOr, bOr);
        ok(fOr > 500 && bOr < 30, "...on the front once, not mirrored onto the back");
        BPBallLook S;
        ok(BPBallLookFrom(bold(true), S), "a ball with an orange swirl all over it");
        BPImage ss = BPBallSheet(S, fr, upv, false);
        int sbOr = 0;
        for (int y = 0; y < 512; y++)
            for (int x = 256; x < 512; x++) {
                float d[3];
                if (BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d) && d[2] >= 0 && isOrange(ss.at(x, y))) sbOr++;
            }
        ok(sbOr > 500, "...keeps its swirl on the back too (a pattern, not a logo)");
    }

    // ---- a faint pattern kept on a nearly one-colour ball (a ready-made ball checked so: Venom Shock): the photo's
    // broad light, its washed-out rim and a bold logo's outline don't come through (on the back they showed as a pale
    // ring where the halves meet and a ghost of the logo); the marbling does
    {
        BPImage im;
        im.make(300, 300);
        for (int y = 0; y < 300; y++)
            for (int x = 0; x < 300; x++) {
                float dx = x + 0.5f - 150, dy = y + 0.5f - 150, rr = sqrtf(dx * dx + dy * dy) / 140;
                if (rr > 1) continue;
                float m = 0.5f + 0.5f * sinf(dx * 0.11f + 2 * sinf(dy * 0.07f));                      // fine marbling
                float c[3] = { 60 + 14 * m, 35 + 10 * m, 120 + 28 * m };
                // the logo: a block with a hole, its edge soft over a few pixels (as a photo's is)
                float out = std::max(fabsf(dy + 20) - 26, fabsf(dx) - 46), hole = std::max(fabsf(dy + 20) - 12, fabsf(dx) - 16);
                float a = std::min(1.f, std::max(0.f, 0.5f - std::max(out, -hole) / 3));
                const float orange[3] = { 235, 95, 35 };
                for (int k = 0; k < 3; k++) c[k] += a * (orange[k] - c[k]);
                float veil = 120 * std::max(0.f, rr - 0.55f) / 0.45f * (dx > 0 ? 1.f : 0.5f);              // a pale, washed-out rim
                if (dx < 0 && dy < 0 && rr > 0.58f && rr < 0.66f) veil += 90;                               // and the studio's light: a thin white arc
                uint8_t *p = im.at(x, y);
                for (int k = 0; k < 3; k++) p[k] = (uint8_t)std::min(255.f, c[k] + veil);
                p[3] = 255;
            }
        BPBallLook F;
        ok(BPBallLookFrom(im, F) && F.solid, "a nearly one-colour ball with a bold logo and a pale rim: read as one colour");
        BPBallLookFaint(im, F);
        printf("  (faint pattern: cover %d %d %d)\n", F.color[0], F.color[1], F.color[2]);
        if (getenv("BALLTEX_DUMP")) { std::vector<uint8_t> png = BPPngRGBA(F.clean.px.data(), F.clean.w, F.clean.h); FILE *df = fopen(getenv("BALLTEX_DUMP"), "wb"); fwrite(png.data(), 1, png.size(), df); fclose(df); }
        ok(!F.solid, "...its faint pattern kept (BPBallLookFaint)");
        float fr[3] = { 0, 0, -1 }, upv[3] = { 0, 1, 0 };
        BPImage sf = BPBallSheet(F, fr, upv, false);
        // the back and the ring where the halves meet: within the cover's own colours (no pale ring, no orange ghost)
        float lum0 = 0.299f * F.color[0] + 0.587f * F.color[1] + 0.114f * F.color[2];
        float sat0 = (std::max(F.color[0], std::max(F.color[1], F.color[2])) - std::min(F.color[0], std::min(F.color[1], F.color[2]))) / (float)std::max(F.color[0], std::max(F.color[1], F.color[2]));
        int ring = 0, ringPale = 0, back = 0, ghost = 0, varied = 0, white = 0;
        float lmin = 1e9f, lmax = -1e9f;
        double si[3] = { 0, 0, 0 }, so[3] = { 0, 0, 0 };   // the back's brightness where the logo was / round it: n, sum, sum²
        for (int y = 0; y < 512; y++)
            for (int x = 256; x < 512; x++) {
                float d[3];
                if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
                const uint8_t *p = sf.at(x, y);
                float l = 0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2];
                float mn = std::min(p[0], std::min(p[1], p[2])), mx = std::max(p[0], std::max(p[1], p[2]));
                float sp = mx > 0 ? (mx - mn) / mx : 0;
                if (fabsf(d[2]) < 0.12f) { ring++; if (l > lum0 + 25 || sp < 0.6f * sat0) ringPale++; }
                if (d[2] > 0.3f) {
                    back++;
                    if (p[0] > p[2] + 20) ghost++;   // reddish: the logo's colour come through
                    if (sp < 0.75f * sat0 && l > lum0 + 15) white++;   // the studio's white light come through
                    lmin = std::min(lmin, l); lmax = std::max(lmax, l);
                    // where on the photo this texel came from (the back is the front seen through the ball)
                    float px = 150 - d[0] * 0.85f * 140, py = 150 - d[1] * 0.85f * 140;
                    float out = std::max(fabsf(py - 150 + 20) - 26, fabsf(px - 150) - 46), hole = std::max(fabsf(py - 150 + 20) - 12, fabsf(px - 150) - 16);
                    double *acc = std::max(out, -hole) < -4 ? si : (std::max(out, -hole) > 12 && d[2] > 0.6f ? so : nullptr);
                    if (acc) { acc[0]++; acc[1] += l; acc[2] += l * l; }
                }
            }
        varied = lmax - lmin > 6;
        float sdIn = si[0] > 0 ? sqrtf(std::max(0.0, si[2] / si[0] - (si[1] / si[0]) * (si[1] / si[0]))) : 0;
        float sdOut = so[0] > 0 ? sqrtf(std::max(0.0, so[2] / so[0] - (so[1] / so[0]) * (so[1] / so[0]))) : 0;
        printf("  (faint pattern: ring texels %d, pale %d; back %d, reddish %d, white %d, brightness %.0f..%.0f; spread where the logo was %.1f (%.0f texels), round it %.1f)\n",
               ring, ringPale, back, ghost, white, lmin, lmax, sdIn, si[0], sdOut);
        ok(ring > 200 && ringPale < ring / 50, "...no pale ring where the halves meet (the photo's washed-out rim)");
        ok(back > 500 && white < back / 200, "...no white arc of the studio's light on the back");
        ok(back > 500 && ghost < back / 100, "...no ghost of the logo on the back");
        ok(si[0] > 200 && sdIn > 0.5f * sdOut, "...nor a smooth patch of its shape: the marbling carries on there");
        ok(varied, "...and the marbling is there");
        // all the way round: the pattern as strong at the sides (where the two halves meet) and on the back as on the
        // front, in bands by the angle from the front (not plain at the sides, nor fading towards them)
        {
            double bn[6] = {}, bs[6] = {}, bq[6] = {};
            for (int y = 0; y < 512; y++)
                for (int x = 0; x < 512; x++) {
                    float d[3];
                    if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
                    const uint8_t *p = sf.at(x, y);
                    if (p[0] > p[2] + 20) continue;   // the logo
                    float th = acosf(std::max(-1.f, std::min(1.f, -d[2]))) * 57.29578f;   // the angle from the front (0, 0, -1)
                    int b = std::min(5, (int)(th / 30));
                    double l = 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2];
                    bn[b]++; bs[b] += l; bq[b] += l * l;
                }
            float sd[6];
            bool all = true;
            printf("  (faint pattern all round: brightness spread by angle from the front, 30 degree bands:");
            for (int b = 0; b < 6; b++) {
                sd[b] = bn[b] > 0 ? sqrtf(std::max(0.0, bq[b] / bn[b] - (bs[b] / bn[b]) * (bs[b] / bn[b]))) : 0;
                printf(" %.1f", sd[b]);
            }
            printf(")\n");
            for (int b = 1; b < 6; b++) all = all && sd[b] > 0.6f * sd[0] && sd[b] < 1.6f * sd[0];
            ok(sd[0] > 1 && all, "...the pattern all the way round: as strong at the sides and the back as on the front");
        }
    }

    // ---- drilling a custom ball (BallDrill.h): the game's grip and pin are fixed (VERIFIED_NOTES: ball_holes, ball_pin);
    // the design turns under them
    {
        auto ang = [](const float *a, const float *b) {
            float d = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / sqrtf((a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) * (b[0] * b[0] + b[1] * b[1] + b[2] * b[2]));
            return acosf(std::max(-1.f, std::min(1.f, d))) * 57.29578f;
        };
        float fingers[3], thumb[3], pinDown[3], pinUp[3];
        BPGripFingersMid(fingers);
        BPGripThumb(thumb);
        BPGripPin(BP_PIN_DOWN, pinDown);
        BPGripPin(BP_PIN_UP, pinUp);
        const float zp[3] = { 0, 0, 1 };
        ok(ang(pinDown, zp) < 0.5f, "drill: pin down is the game's own pin, at (0, 0, 1)");
        ok(ang(pinDown, fingers) > 5 && ang(pinDown, fingers) < 15 && ang(pinDown, thumb) < ang(fingers, thumb),
           "...just below the finger holes, on the thumb's side (the game draws every ball pin down)");
        ok(ang(pinUp, fingers) > 5 && ang(pinUp, fingers) < 20 && ang(pinUp, thumb) > ang(fingers, thumb) + 5,
           "...pin up: just above the finger holes, away from the thumb");
        BPBallDrill d;
        BPDrillDefault(d);
        printf("  (drill default: the logo %.0f deg from the fingers, %.0f from the thumb, %.0f from the pin)\n", ang(d.front, fingers), ang(d.front, thumb), ang(d.front, pinDown));
        ok(d.set && BPDrillLayout(d) == BP_PIN_DOWN && ang(d.pin, pinDown) < 0.1f && !d.noThumb && ang(d.front, fingers) > 30 && ang(d.front, fingers) < 50 && ang(d.front, thumb) > ang(fingers, thumb) &&
           fabsf(ang(d.front, d.up) - 90) < 0.5f, "...by default the logo just above the finger holes (away from the thumb), the pin down");
        // the canonical turn (the photo's front at (0, 0, -1), up (0, 1, 0)) changes nothing
        BPBallDrill c;
        float probe[3] = { 0.3f, -0.5f, 0.81f }, back[3];
        BPDrillToBase(c, probe, back);
        ok(ang(probe, back) < 0.01f, "...the photo's own turn maps every direction to itself");
        // a dot at the photo's front of the canonical sheet lands at the drill's front
        const uint8_t grey[3] = { 120, 120, 120 };
        BPImage base = BPBallSheetBy([&](const float *dd, uint8_t *o) {
            const float f0[3] = { 0, 0, -1 };
            bool red = ang(dd, f0) < 10;
            o[0] = red ? 230 : 120; o[1] = red ? 20 : 120; o[2] = red ? 20 : 120; o[3] = 200;
        }, grey);
        for (size_t i = 3; i < base.px.size(); i += 4) base.px[i] = 200;   // a finish's shine
        BPImage turned = BPDrillSheet(base, d);
        float at[4], old[4];
        BPBallSheetSampleDir(turned, d.front, at);
        const float f0[3] = { 0, 0, -1 };
        BPBallSheetSampleDir(turned, f0, old);
        ok(at[0] > 200 && at[1] < 60 && old[0] < 160, "...the turned sheet has the photo's front where the drill puts it");
        ok(fabsf(at[3] - 200) < 3, "...its shine (alpha) kept");
        // dragging right moves the design under the grip to the right (the point facing you goes right)
        float fwd[3], vu[3], ra[3];
        BPDrillView(0, fwd, vu);
        ra[0] = vu[1] * fwd[2] - vu[2] * fwd[1]; ra[1] = vu[2] * fwd[0] - vu[0] * fwd[2]; ra[2] = vu[0] * fwd[1] - vu[1] * fwd[0];
        float before[3], after[3], moved[3];
        BPDrillToBase(d, fwd, before);
        BPBallDrill dr = d;
        const float R = 100, dx = 30;
        BPDrillDrag(dr, 0, dx, 0, R);
        float th = dx / R;
        for (int q = 0; q < 3; q++) moved[q] = cosf(th) * fwd[q] + sinf(th) * ra[q];
        BPDrillToBase(dr, moved, after);
        ok(ang(before, after) < 0.5f, "...dragging right takes the design the same way, under the holes");
        BPBallDrill dv = d;
        BPDrillDrag(dv, 0, 0, dx, R);
        for (int q = 0; q < 3; q++) moved[q] = cosf(th) * fwd[q] - sinf(th) * vu[q];
        BPDrillToBase(dv, moved, after);
        ok(ang(before, after) < 0.5f, "...and dragging down takes it down");
        // a twist turns the design round the pin: the design point under the pin stays
        BPBallDrill dt = d;
        float underPin[3], underPin2[3];
        BPDrillToBase(dt, pinDown, underPin);
        BPDrillTwist(dt, 30);
        BPDrillToBase(dt, pinDown, underPin2);
        ok(ang(underPin, underPin2) < 0.5f && ang(dt.front, d.front) > 5, "...a twist turns it round the pin");
        // the drill screen's picture: the finger holes dark, the pin red, the design turned
        const int W = 200;
        std::vector<uint8_t> px((size_t)W * W * 4);
        auto pixelOf = [&](const float *dd, const float *fw, const float *up_, float Rr, int &x, int &y) {
            float r_[3] = { up_[1] * fw[2] - up_[2] * fw[1], up_[2] * fw[0] - up_[0] * fw[2], up_[0] * fw[1] - up_[1] * fw[0] };
            float nx = dd[0] * r_[0] + dd[1] * r_[1] + dd[2] * r_[2], ny = dd[0] * up_[0] + dd[1] * up_[1] + dd[2] * up_[2];
            x = (int)(W * 0.5f + nx * Rr); y = (int)(W * 0.5f - ny * Rr);
            return dd[0] * fw[0] + dd[1] * fw[1] + dd[2] * fw[2] > 0.2f;
        };
        float Rr = W * 0.46f;
        BPDrillRender(base.px.data(), base.w, &d, d, fwd, vu, Rr, px.data(), W, W);
        float f1[3], f2[3];
        BPGripFinger(0, f1);
        BPGripFinger(1, f2);
        int x, y;
        bool vis = pixelOf(f1, fwd, vu, Rr, x, y);
        const uint8_t *q1 = &px[((size_t)y * W + x) * 4];
        vis = vis && pixelOf(pinDown, fwd, vu, Rr, x, y);
        const uint8_t *qp = &px[((size_t)y * W + x) * 4];
        bool vis2 = pixelOf(pinUp, fwd, vu, Rr, x, y);
        const uint8_t *qu = &px[((size_t)y * W + x) * 4];
        ok(vis && vis2 && q1[0] < 60 && q1[1] < 60 && q1[2] < 60, "...the drill screen's picture shows the finger holes (dark)");
        ok(qp[0] > 150 && qp[1] < 90 && qu[0] < 160, "...and the pin, red, where pin down puts it");
        BPBallDrill dup = d;
        BPDrillPinPreset(dup, BP_PIN_UP);
        BPDrillRender(base.px.data(), base.w, &d, dup, fwd, vu, Rr, px.data(), W, W);
        pixelOf(pinUp, fwd, vu, Rr, x, y);
        const uint8_t *qu2 = &px[((size_t)y * W + x) * 4];
        pixelOf(pinDown, fwd, vu, Rr, x, y);
        const uint8_t *qd2 = &px[((size_t)y * W + x) * 4];
        ok(qu2[0] > 150 && qu2[1] < 90 && !(qd2[0] > 150 && qd2[1] < 90), "...pin up: the pin above the fingers instead");
        // pin up raises the core's differential (Storm's model: 0.051 to about 0.057), and Hook with it
        BPBallSpec sp;
        sp.rg = 2.50f; sp.diff = 0.045f; sp.coverType = "Solid Reactive"; sp.coverstock = "reactive"; sp.finish = "1500 grit"; sp.name = "Test";
        BPBallSpec up = BPBallLayoutSpec(sp, pinUp), down = BPBallLayoutSpec(sp, pinDown);
        printf("  (pin up: diff %.4f, Hook %g -> %g)\n", up.diff, BPBallMap(down).hook, BPBallMap(up).hook);
        ok(fabsf(down.diff - sp.diff) < 1e-6f && fabsf(up.diff - sp.diff * 0.057f / 0.051f) < 1e-5f, "...pin up raises the differential by Storm's 0.057 / 0.051, pin down keeps the box's");
        ok(BPBallMap(up).hook >= BPBallMap(down).hook && BPBallMap(up).length == BPBallMap(down).length, "...Hook follows it, Length doesn't move");
        // kept with the ball
        BPBallDrill j = dt;
        BPDrillPinPreset(j, BP_PIN_UP);
        j.noThumb = true;
        BPBallDrill k = BPDrillFrom(BPDrillJson(j));
        ok(k.set && BPDrillLayout(k) == BP_PIN_UP && ang(k.pin, pinUp) < 0.1f && k.noThumb && ang(k.front, j.front) < 0.1f && ang(k.up, j.up) < 0.1f,
           "...and it's saved and read back (the pin, no thumb hole)");
        Json oldJ = Json::Parse("{\"front\": [0, 0, -1], \"up\": [0, 1, 0], \"layout\": \"up\"}");
        BPBallDrill o = BPDrillFrom(oldJ);
        ok(o.set && ang(o.pin, pinUp) < 0.1f && !o.noThumb, "...a drill saved with only a layout gets that layout's pin");
        // the pin anywhere: dragged with the finger (moving it, not the design), Hook from where it ends up
        BPBallDrill pm = d;
        float pinBefore[3] = { pm.pin[0], pm.pin[1], pm.pin[2] }, frontBefore[3] = { pm.front[0], pm.front[1], pm.front[2] };
        BPDrillDragPin(pm, 0, 0, -dx, R);   // up the picture: towards the fingers, past them
        float moved_ = ang(pm.pin, pinBefore), upBy = BPV3Dot(pm.pin, vu) - BPV3Dot(pinBefore, vu);
        ok(fabsf(moved_ - th * 57.29578f) < 1.f && upBy > 0.1f && ang(pm.front, frontBefore) < 0.01f,
           "...the pin dragged on its own (up the picture, by the drag's angle), the design staying put");
        auto factor = [&](const float *pdir) { return BPBallLayoutSpec(sp, pdir).diff / sp.diff; };
        float mid[3] = { pinDown[0] + pinUp[0], pinDown[1] + pinUp[1], pinDown[2] + pinUp[2] };
        BPV3Norm(mid);
        float below[3] = { 0, sinf(0.25f), cosf(0.25f) };   // further down, towards the thumb
        printf("  (pin's differential factor: the game's spot %.3f, halfway %.3f, pin up %.3f, nearer the thumb %.3f)\n", factor(pinDown), factor(mid), factor(pinUp), factor(below));
        ok(fabsf(factor(pinDown) - 1) < 1e-4f && fabsf(factor(pinUp) - 0.057f / 0.051f) < 1e-4f && factor(mid) > 1.03f && factor(mid) < 1.09f &&
           fabsf(factor(below) - 1) < 1e-4f, "...its differential: the box's at the game's spot and nearer the thumb, rising to Storm's pin up past the fingers");
        ok(BPDrillLayout(pm) == BP_PIN_UP, "...and past the fingers it counts as pin up");
        // no thumb hole (two-handed): the thumb isn't drawn
        BPBallDrill nt = d;
        nt.noThumb = true;
        BPDrillRender(base.px.data(), base.w, &d, nt, fwd, vu, Rr, px.data(), W, W);
        bool tv = pixelOf(thumb, fwd, vu, Rr, x, y);
        uint8_t qt[4];
        memcpy(qt, &px[((size_t)y * W + x) * 4], 4);
        BPDrillRender(base.px.data(), base.w, &d, d, fwd, vu, Rr, px.data(), W, W);
        const uint8_t *qt2 = &px[((size_t)y * W + x) * 4];
        ok(tv && qt2[0] < 60 && !(qt[0] < 60 && qt[1] < 60 && qt[2] < 60), "...no thumb hole: the thumb's not drawn (it is otherwise)");
        BPBallDrill none = BPDrillFrom(Json::Obj());
        ok(!none.set, "...a ball saved before drilling has none (it gets the default once)");
    }

    // ---- a faint-pattern ball with a photo of its back too (Venom Shock: the snake and VENOM on the front, Motiv's M
    // and a green MOTIV on the back): each half shows its own photo's logos, the pattern runs all round between them
    {
        auto photo = [](float phase, int logo) {   // logo 0: an orange block (front), 1: a green ring (back)
            BPImage im;
            im.make(300, 300);
            for (int y = 0; y < 300; y++)
                for (int x = 0; x < 300; x++) {
                    float dx = x + 0.5f - 150, dy = y + 0.5f - 150, rr = sqrtf(dx * dx + dy * dy) / 140;
                    if (rr > 1) continue;
                    float m = 0.5f + 0.5f * sinf(dx * 0.11f + phase + 2 * sinf(dy * 0.07f + phase));
                    float c[3] = { 60 + 14 * m, 35 + 10 * m, 120 + 28 * m };
                    float a = 0;
                    if (logo == 0) a = std::min(1.f, std::max(0.f, 0.5f - std::max(fabsf(dy + 20) - 26, fabsf(dx) - 46) / 3));
                    else { float rl = sqrtf(dx * dx + (dy + 10) * (dy + 10)); a = std::min(1.f, std::max(0.f, 0.5f - (fabsf(rl - 34) - 9) / 3)); }
                    const float ink[2][3] = { { 235, 95, 35 }, { 70, 190, 70 } };
                    for (int k = 0; k < 3; k++) c[k] += a * (ink[logo][k] - c[k]);
                    uint8_t *p = im.at(x, y);
                    for (int k = 0; k < 3; k++) p[k] = (uint8_t)std::min(255.f, c[k]);
                    p[3] = 255;
                }
            return im;
        };
        BPImage pf = photo(0, 0), pb = photo(1.7f, 1);
        BPBallLook F, B;
        bool okF = BPBallLookFrom(pf, F), okB = BPBallLookFrom(pb, B);
        BPBallLookFaint(pf, F);
        BPBallLookFaint(pb, B);
        BPBallLookSetBack(F, B);
        ok(okF && okB && F.logoPixels > 0 && B.logoPixels > 0, "two photos (front and back): a logo found on each");
        float fr[3] = { 0, 0, -1 }, upv[3] = { 0, 1, 0 };
        BPImage sh = BPBallSheet(F, fr, upv, false);
        int frontN = 0, frontOrange = 0, frontGreen = 0, backN = 0, backOrange = 0, backGreen = 0;
        double bn[6] = {}, bs[6] = {}, bq[6] = {};
        for (int y = 0; y < 512; y++)
            for (int x = 0; x < 512; x++) {
                float d[3];
                if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
                const uint8_t *p = sh.at(x, y);
                bool orange = p[0] > p[2] + 20, green = p[1] > p[0] + 30 && p[1] > p[2];
                if (d[2] < -0.3f) { frontN++; frontOrange += orange; frontGreen += green; }
                if (d[2] > 0.3f) { backN++; backOrange += orange; backGreen += green; }
                if (orange || green) continue;
                float th = acosf(std::max(-1.f, std::min(1.f, -d[2]))) * 57.29578f;
                int b = std::min(5, (int)(th / 30));
                double l = 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2];
                bn[b]++; bs[b] += l; bq[b] += l * l;
            }
        float sd[6];
        bool all = true;
        for (int b = 0; b < 6; b++) sd[b] = bn[b] > 0 ? sqrtf(std::max(0.0, bq[b] / bn[b] - (bs[b] / bn[b]) * (bs[b] / bn[b]))) : 0;
        for (int b = 1; b < 6; b++) all = all && sd[b] > 0.6f * sd[0] && sd[b] < 1.6f * sd[0];
        printf("  (two photos: front %d texels, orange %d green %d; back %d, orange %d green %d; spread by angle %.1f %.1f %.1f %.1f %.1f %.1f)\n",
               frontN, frontOrange, frontGreen, backN, backOrange, backGreen, sd[0], sd[1], sd[2], sd[3], sd[4], sd[5]);
        ok(frontOrange > 300 && frontGreen < frontN / 200, "...the front shows the front photo's logo (and not the back's)");
        ok(backGreen > 300 && backOrange < backN / 200, "...the back shows the back photo's logo (and not the front's)");
        ok(sd[0] > 1 && all, "...and the pattern runs all round between them");
        // as the phone gets them: a ready-made ball's photos, picked by which side faces the camera
        std::vector<BPBallView> vs(2);
        vs[0].photo = pb; vs[0].yaw = 180;
        vs[1].photo = pf; vs[1].yaw = 0;
        BPBallLook T;
        ok(BPBallLookFrontBack(vs, T) && T.logoPixels > 0 && T.backLogoPixels > 0 && T.allRound && !T.solid,
           "...picked from a ready-made ball's photos by their turn (front 0, back 180)");
        vs.resize(1);
        BPBallLook T1;
        ok(!BPBallLookFrontBack(vs, T1), "...and not with only one of them");
    }

    // ---- a ball from a few photos of its sides (a seller's photos: the Storm Lucid's four, on a blanket): each photo
    // a quarter turn from the last, the camera close (6 radii), the light falling off to the rim, a white reflection;
    // one photo has a mark to paint out (the pin seen twice). A teal ball: a yellow cross on its front, a red block on
    // its right, a cream ring on its back (pale, as the Lucid's swirls: a pure white mark would be read as a reflection,
    // a known limit of BPBallSheetFromViews), a green bar on its left; an orange dot (the extra pin) on the left side.
    {
        const float D = 6.f;
        auto albedo = [](float lon, float lat, float out[3]) {   // degrees; lon 0 = the front, +90 = its right
            float c[3] = { 30, 95, 135 };
            if ((fabsf(lat) < 3 && fabsf(lon) < 20) || (fabsf(lon) < 3 && fabsf(lat) < 20)) { c[0] = 235; c[1] = 205; c[2] = 30; }
            if (fabsf(lon - 90) < 12 && fabsf(lat) < 12) { c[0] = 200; c[1] = 30; c[2] = 40; }
            float db = fabsf(fabsf(lon) - 180);
            if (fabsf(sqrtf(db * db + lat * lat) - 14) < 3) { c[0] = 235; c[1] = 215; c[2] = 140; }
            if (fabsf(lon + 90) < 3 && fabsf(lat) < 25) { c[0] = 40; c[1] = 170; c[2] = 60; }
            for (int q = 0; q < 3; q++) out[q] = c[q];
        };
        auto pinAt = [](float lon, float lat) { return fabsf(lon + 90) < 6 && fabsf(lat - 40) < 6; };   // on the left, high
        std::vector<BPBallView> views;
        const int PW = 320, PH = 400;
        for (int k = 0; k < 4; k++) {
            BPBallView v;
            v.photo.make(PW, PH);
            v.cx = 0.5f; v.cy = 0.52f; v.r = 0.45f; v.yaw = 90.f * k; v.dist = D;
            float cxp = v.cx * PW, cyp = v.cy * PH, rp = v.r * PW;
            float th = v.yaw * 0.0174533f, c = cosf(th), sn = sinf(th);
            for (int y = 0; y < PH; y++)
                for (int x = 0; x < PW; x++) {
                    uint8_t *p = v.photo.at(x, y);
                    float u = (x + 0.5f - cxp) / rp, vv = (cyp - y - 0.5f) / rp;
                    p[3] = 255;
                    if (u * u + vv * vv >= 1) { int g = 185 + ((x / 7 + y / 5) % 3) * 8; p[0] = p[1] = p[2] = (uint8_t)g; continue; }   // the blanket
                    float kk = 1.f / sqrtf(D * D - 1), dx = u * kk, dy = vv * kk, dz = -1;
                    float a = dx * dx + dy * dy + dz * dz, b = 2 * D * dz, cc = D * D - 1, t = (-b - sqrtf(b * b - 4 * a * cc)) / (2 * a);
                    float xc = dx * t, yc = dy * t, zc = D + dz * t;   // camera's terms
                    // the ball turned so its longitude yaw faces the camera: ball = Ry(yaw) camera
                    float X = c * xc + sn * zc, Z = -sn * xc + c * zc, Y = yc;
                    float lon = atan2f(X, Z) * 57.29578f, lat = asinf(std::max(-1.f, std::min(1.f, Y))) * 57.29578f, A[3];
                    albedo(lon, lat, A);
                    if (k == 3 && pinAt(lon, lat)) { A[0] = 235; A[1] = 90; A[2] = 20; }   // the extra pin: only in this photo
                    float sh = 0.45f + 0.6f * zc;   // darker toward the rim
                    float refl = 200 * expf(-((u + 0.45f) * (u + 0.45f) + (vv - 0.5f) * (vv - 0.5f)) / 0.01f);
                    for (int q = 0; q < 3; q++) p[q] = (uint8_t)std::min(255.f, A[q] * sh + refl);
                }
            if (k == 3) {   // where the extra pin shows in that photo: the left side faces the camera there, 40 up
                float lat = 40 * 0.0174533f, zc0 = cosf(lat), yc0 = sinf(lat);
                float kk = sqrtf(D * D - 1) / (D - zc0);
                v.erase.push_back({ v.cx, v.cy - yc0 * kk * v.r * PW / PH, 0.07f });
            }
            views.push_back(v);
        }
        BPImage sh = BPBallSheetFromViews(views, front, up, false);
        ok(sh.w == 512 && sh.h == 512, "a sheet from four photos of the ball's sides");
        double err = 0;
        int n = 0, marks[4] = { 0, 0, 0, 0 }, ghosts = 0, glare = 0, pins = 0, caps = 0, capBad = 0;
        for (int y = 0; y < 512; y += 2)
            for (int x = 256; x < 512; x += 2) {
                float dd[3];
                if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, dd)) continue;
                float f0 = -dd[2], r0 = -dd[0], u0 = dd[1];
                float lon = atan2f(r0, f0) * 57.29578f, lat = asinf(std::max(-1.f, std::min(1.f, u0))) * 57.29578f, A[3];
                albedo(lon, lat, A);
                const uint8_t *p = sh.at(x, y);
                bool base = A[0] == 30 && A[1] == 95;
                if (fabsf(lat) < 45) { for (int q = 0; q < 3; q++) err += fabsf(p[q] - A[q]); n += 3; }
                bool yel = p[0] > 150 && p[1] > 130 && p[2] < 110, red = p[0] > 140 && p[1] < 90 && p[2] < 100;
                bool cream = p[0] > 170 && p[1] > 150 && p[2] > 95 && p[2] < 190, green = p[1] > 130 && p[0] < 110 && p[2] < 120;
                bool orange = p[0] > 170 && p[1] > 60 && p[1] < 140 && p[2] < 80;
                if (yel && !base) marks[0]++;
                if (red && !base) marks[1]++;
                if (cream && !base && !yel) marks[2]++;
                if (green && !base) marks[3]++;
                bool near = false;   // within 8 degrees of any mark
                for (float dl = -8; dl <= 8 && !near; dl += 4)
                    for (float dt = -8; dt <= 8 && !near; dt += 4) { float B[3]; albedo(lon + dl, lat + dt, B); near = !(B[0] == 30 && B[1] == 95); }
                if ((yel || red || green) && !near) ghosts++;
                if (p[0] > 175 && p[1] > 175 && p[2] > 175 && !near) glare++;
                if (orange) pins++;
                if (fabsf(lat) > 75) { caps++; if (abs(p[0] - 30) + abs(p[1] - 95) + abs(p[2] - 135) > 70) capBad++; }
            }
        err /= std::max(n, 1);
        printf("  (four photos: mean error %.1f; marks yellow %d red %d cream %d green %d; ghosts %d, glare %d, pin %d, caps off %d of %d)\n",
               err, marks[0], marks[1], marks[2], marks[3], ghosts, glare, pins, capBad, caps);
        ok(err < 22, "four photos: the sheet is the ball's own colours round its middle (mean error under 22 of 255)");
        ok(marks[0] > 30 && marks[1] > 30 && marks[2] > 15 && marks[3] > 15, "...each side's mark is on the ball");
        ok(ghosts < 25, "...once each (no copies of a mark beside it)");
        ok(glare < 25, "...the photos' reflections aren't painted on the ball");
        ok(pins < 5, "...a mark painted out is gone");
        ok(caps > 50 && capBad < caps / 10, "...and the top and bottom are the ball's colour");
        std::vector<BPBallView> three(views.begin(), views.begin() + 3);
        three.push_back(BPBallView());   // a photo that didn't come: the others still make the ball
        BPImage sh3 = BPBallSheetFromViews(three, front, up, false);
        int dark = 0;
        for (size_t i = 0; i < sh3.px.size(); i += 4) dark += sh3.px[i] + sh3.px[i + 1] + sh3.px[i + 2] < 30;
        ok(sh3.w == 512 && dark < 200, "...a photo that didn't come is left out (no black where it would have been)");
    }

    {   // the surface (grit) a drilled ball has: the box finish, a grit, or polished (2.0.1)
        BPBallSpec s;
        s.name = "Test"; s.coverType = "Solid Reactive"; s.coverstock = "Solid Reactive"; s.finish = "3000-grit Abralon";
        s.rg = 2.50f; s.diff = 0.050f;
        BPBallDrill d;
        BPDrillDefault(d);
        BPBallSpec box = BPBallDrillSpec(s, d);
        ok(box.finish == "3000-grit Abralon", "surface: the box finish when none is set");
        d.surface = 500;
        BPBallSpec rough = BPBallDrillSpec(s, d);
        ok(rough.finish == "500-grit Abralon", "surface: 500 grit replaces the box finish");
        d.surface = BP_SURFACE_POLISHED;
        BPBallSpec pol = BPBallDrillSpec(s, d);
        ok(StrLower(pol.finish).find("polish") != Str::npos, "surface: polished");
        BPBallGame gr = BPBallMap(rough), gb = BPBallMap(box), gp = BPBallMap(pol);
        ok(gr.polishing == 0 && gb.polishing == 3 && gp.polishing == 4, "surface: the game's friction column follows (500: 0, 3000: 3, polished: 4)");
        ok(gr.lengthRaw < gb.lengthRaw && gb.lengthRaw < gp.lengthRaw, "surface: rough is shorter, polished longer (the game's own Length fit)");
        ok(fabsf(gr.hookRaw - gb.hookRaw) < 1e-5f, "surface: Hook stays the core's (the game's own Hook doesn't follow the surface)");
        ok(BPBallShine(rough) < BPBallShine(box) && BPBallShine(box) < BPBallShine(pol), "surface: a rougher ball shines less");
        ok(BPBallSmooth(rough) < BPBallSmooth(box) && BPBallSmooth(box) < BPBallSmooth(pol) && BPBallSmooth(pol) == 1.f && BPBallSmooth(rough) == 0.f,
           "surface: how smooth it is, 0 (500 grit) to 1 (polished)");
        d.pin[0] = 0; d.pin[1] = -0.38f; d.pin[2] = 0.925f; BPV3Norm(d.pin);
        ok(BPBallDrillSpec(s, d).diff > s.diff && BPBallDrillSpec(s, d).finish == pol.finish, "surface: kept with a moved pin's layout");
        BPBallDrill back = BPDrillFrom(Json::Parse(BPDrillJson(d).Dump()));
        ok(back.surface == BP_SURFACE_POLISHED, "surface: saved and read back");
        d.surface = 1500;
        ok(BPDrillFrom(Json::Parse(BPDrillJson(d).Dump())).surface == 1500 && BPDrillFrom(Json::Parse("{}")).surface == 0, "surface: a grit kept; none is the box's");
        ok(BPSurfaceName(0, "3000-grit Abralon") == "Box (3000-grit Abralon)" && BPSurfaceName(1000, "") == "1000 grit" && BPSurfaceName(BP_SURFACE_POLISHED, "") == "Polished",
           "surface: its name for the drill screen");
    }

    {   // no thumb hole: the plug over the thumb (BPThumbPlug), in Unity's frame of the ball mesh (x = -OBJ x)
        BPPlugMesh pm;
        BPThumbPlug(pm);
        float t[3];
        BPGripThumb(t);
        float tu[3] = { -t[0], t[1], t[2] };
        size_t nv = pm.pos.size() / 3;
        ok(nv >= 300 && pm.tris.size() == nv && pm.uv.size() == nv * 2 && pm.nrm.size() == nv * 3,
           "plug: one vertex per triangle corner (each triangle on one sheet disc), with normals and UVs");
        float maxA = 0, rMin = 9, rMax = 0, uvErr = 0, nErr = 0;
        int outward = 0, both[2] = { 0, 0 };
        for (size_t k = 0; k + 2 < pm.tris.size(); k += 3) {
            const float *a = &pm.pos[3 * pm.tris[k]], *b = &pm.pos[3 * pm.tris[k + 1]], *c = &pm.pos[3 * pm.tris[k + 2]];
            float e1[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, e2[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            float n[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
            float m[3] = { a[0] + b[0] + c[0], a[1] + b[1] + c[1], a[2] + b[2] + c[2] };
            if (n[0] * m[0] + n[1] * m[1] + n[2] * m[2] > 0) outward++;   // Unity's front face (its own Quad's triangles give this)
            both[m[0] > 0]++;
        }
        for (size_t i = 0; i < nv; i++) {
            const float *q = &pm.pos[3 * i];
            float r = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
            rMin = std::min(rMin, r); rMax = std::max(rMax, r);
            float d[3] = { q[0] / r, q[1] / r, q[2] / r };
            maxA = std::max(maxA, acosf(std::min(1.f, d[0] * tu[0] + d[1] * tu[1] + d[2] * tu[2])) * 57.29578f);
            nErr = std::max(nErr, fabsf(pm.nrm[3 * i] - d[0]) + fabsf(pm.nrm[3 * i + 1] - d[1]) + fabsf(pm.nrm[3 * i + 2] - d[2]));
            float back[3], obj[3] = { -d[0], d[1], d[2] };
            if (BPBallDirAt(pm.uv[2 * i], pm.uv[2 * i + 1], back))   // the sheet shows this vertex's own spot of the ball
                uvErr = std::max(uvErr, acosf(std::min(1.f, back[0] * obj[0] + back[1] * obj[1] + back[2] * obj[2])) * 57.29578f);
            else uvErr = 99;
        }
        printf("  (plug: %zu vertices, %.1f deg round the thumb, radius %.4f..%.4f, UV off by %.2f deg, %d of %zu outward, %d / %d per disc)\n",
               nv, maxA, rMin, rMax, uvErr, outward, pm.tris.size() / 3, both[0], both[1]);
        ok(maxA > 14.5f && maxA < 15.5f, "plug: covers 15 degrees round the thumb (the thumb's mask is within 11)");
        ok(rMin > 0.1080f && rMax < 0.1085f, "plug: just outside the ball's surface (0.108), inside the thumb insert's rim");
        ok(uvErr < 1.5f, "plug: each corner's UV is its own spot on the sheet, across the two discs' seam too");
        ok(nErr < 0.01f, "plug: normals point out from the ball's centre (lit like the ball)");
        ok(outward == (int)(pm.tris.size() / 3), "plug: every triangle faces out (seen from outside the ball)");
        ok(both[0] > 20 && both[1] > 20, "plug: the thumb sits on the seam, so both discs are used");
    }

    printf("ball texture: %d/%d passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
