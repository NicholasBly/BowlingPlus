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
    printf("ball texture: %d/%d passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
