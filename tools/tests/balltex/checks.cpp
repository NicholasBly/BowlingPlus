// Custom ball import: src/BallTexture.h on drawn photos: the ball found in its cut-out, the light evened, a thin logo
// found and painted out, one colour against a pattern, the logo only on the front of the sheet, both sheet halves.
#include "BallTexture.h"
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
    for (int y = 40; y < 80; y++) for (int x = 40; x < 80; x++) yel += Yellow(&pv[(y * 120 + x) * 4]);
    ok(yel > 10, "preview at 0: the logo faces you");
    BPBallPreviewRender(s.px.data(), 512, 3.1415927f, pv.data(), 120, 120);
    yel = 0;
    for (int y = 40; y < 80; y++) for (int x = 40; x < 80; x++) yel += Yellow(&pv[(y * 120 + x) * 4]);
    ok(yel == 0, "...and turned half round, it's on the back");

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

    // Same turntable in reverse: infer its direction instead of smearing the images across the sphere.
    BPBallTurntable reverse;
    for (int k = 0; k < 30; k++) {
        BPImage fr;
        fr.make(200, 200);
        float th = 6.2831853f * k / 30;
        for (int y = 0; y < 200; y++)
            for (int x = 0; x < 200; x++) {
                float nx = (x + 0.5f - 100) / 90, ny = (100 - y - 0.5f) / 90, rr = nx * nx + ny * ny;
                if (rr > 1) continue;
                float nz = sqrtf(1 - rr);
                float f0 = cosf(th) * nz + sinf(th) * nx;
                uint8_t *p = fr.at(x, y);
                p[0] = f0 > 0 ? 200 : 20; p[1] = 30; p[2] = f0 > 0 ? 30 : 200; p[3] = 255;
            }
        BPTurntableAdd(reverse, fr, k, 30, 160);
    }
    BPImage rs = BPBallSheetFromTurntable(reverse, front, up, false);
    good = 0; all = 0;
    for (int y = 0; y < 512; y += 4)
        for (int x = 256; x < 512; x += 4) {
            float d[3];
            if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
            float f = -d[2];
            if (fabsf(f) < 0.3f) continue;
            all++;
            const uint8_t *p = rs.at(x, y);
            good += (f > 0) == (p[0] > p[2]);
        }
    ok(all > 100 && good > all * 0.95, "turntable: reverse direction is detected and mapped correctly");

    // A reflection fixed to the camera moves over the rotating ball and must not become a white ring in the texture.
    BPBallTurntable glare;
    for (int k = 0; k < 30; k++) {
        BPImage fr;
        fr.make(200, 200);
        for (int y = 0; y < 200; y++)
            for (int x = 0; x < 200; x++) {
                float nx = (x + 0.5f - 100) / 90, ny = (100 - y - 0.5f) / 90, rr = nx * nx + ny * ny;
                if (rr > 1) continue;
                uint8_t *p = fr.at(x, y);
                p[0] = 30; p[1] = 90; p[2] = 190; p[3] = 255;
                float gx = nx, gy = ny - 0.45f;
                if (gx * gx + gy * gy < 0.10f * 0.10f) p[0] = p[1] = p[2] = 255;
            }
        BPTurntableAdd(glare, fr, k, 30, 160);
    }
    BPImage gs = BPBallSheetFromTurntable(glare, front, up, false);
    int white = 0, insideBall = 0;
    for (int y = 0; y < 512; y += 2)
        for (int x = 256; x < 512; x += 2) {
            float d[3];
            if (!BPBallDirAt((x + 0.5f) / 512, 1.f - (y + 0.5f) / 512, d)) continue;
            const uint8_t *p = gs.at(x, y);
            insideBall++;
            if (p[0] > 220 && p[1] > 220 && p[2] > 220) white++;
        }
    ok(insideBall > 100 && white < insideBall / 100, "turntable: camera-fixed highlights do not become white marks");

    printf("ball texture: %d/%d passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
