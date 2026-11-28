// Oil rings on the ball (tools/tests/rings/run.py): the ring picture (ow::RingTexture in src/OilWear.h) and the PNG
// writer (src/TinyPng.h) that hands it to the game. Writes ring.png for run.py to decode with Python's own zlib.
#include "OilWear.h"
#include "TinyPng.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

int main(int argc, char **argv) {
    const int W = 128, H = 64;
    std::vector<uint8_t> px(W * H * 4);
    ow::BallOil b;
    ow::BallOilClear(b);
    ow::RingTexture(b, ow::REACTIVE, px.data(), W, H);
    bool clear = true;
    for (int i = 0; i < W * H; i++) clear &= px[i * 4 + 3] == 0;
    Check(clear, "a clean ball: the picture is fully see-through");
    // oil on one ring: the equator band (lat cells 7 and 8 of 16)
    for (int i = 0; i < ow::RING_LON; i++) { b.ring[7 * ow::RING_LON + i] = 40; b.ring[8 * ow::RING_LON + i] = 40; }
    ow::RingTexture(b, ow::REACTIVE, px.data(), W, H);
    int mid = px[((H / 2) * W + 10) * 4 + 3], top = px[(2 * W + 10) * 4 + 3];
    Check(mid > 60 && top == 0, "an oily ring shows (the middle rows), the rest stays see-through");
    bool same = true;
    for (int x = 0; x < W; x++) same &= px[((H / 2) * W + x) * 4 + 3] == mid;
    Check(same, "a ring all the way round shows all the way round (no seam)");
    std::vector<uint8_t> png = BPPngRGBA(px.data(), W, H);
    Check(png.size() > 8 && memcmp(png.data(), "\x89PNG\r\n\x1a\n", 8) == 0, "a PNG comes out");
    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb");
        fwrite(png.data(), 1, png.size(), f);
        fclose(f);
        FILE *g = fopen((std::string(argv[1]) + ".rgba").c_str(), "wb");
        fwrite(px.data(), 1, px.size(), g);
        fclose(g);
    }
    printf("rings (C++ part): %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
