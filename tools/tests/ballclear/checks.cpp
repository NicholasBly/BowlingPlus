// A clear ball (src/BallClear.h, 2.0.3): the core's mesh (a gem along the pin, and the pin's rod), the shell's sheet
// (the maker's logo kept, the rest glass), what a look through the ball meets, the menu's picture of it; and the
// spec's clear flag and pin, a ball's own pin as its default drill, the ready-made Crystal Bomb.
#include "BallClear.h"
#include "BallReadyMade.h"
#include <stdio.h>

static int fails = 0, checks = 0;
static void ok(bool c, const char *what) { checks++; if (!c) { fails++; printf("  FAIL %s\n", what); } }
static float len3(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// Paints the base sheet's texels within deg of a direction (OBJ frame) with a colour.
static void Paint(BPImage &sheet, const float at[3], float deg, const uint8_t c[4]) {
    for (int y = 0; y < sheet.h; y++)
        for (int x = 0; x < sheet.w; x++) {
            float u = (x + 0.5f) / sheet.w, v = 1.f - (y + 0.5f) / sheet.h, d[3];
            if (!BPBallDirAt(u < 0.5f ? u + 0.504f : u, v, d)) continue;
            if (acosf(std::max(-1.f, std::min(1.f, BPV3Dot(d, at)))) * 57.29578f <= deg) memcpy(sheet.at(x, y), c, 4);
        }
}
// The sheet's texel in a direction (the right half, as the game shows it).
static const uint8_t *At(const BPImage &sheet, const float d[3]) {
    float u, v;
    BPBallUVAt(d, u, v);
    int x = std::min(sheet.w - 1, (int)(u * sheet.w)), y = std::min(sheet.h - 1, (int)((1.f - v) * sheet.h));
    return sheet.at(x, y);
}

int main() {
    // ---- the core's mesh: a gem round +z (Unity frame), its pin a rod from the table to just under the shell
    {
        BPPlugMesh gem, pin;
        BPClearGem(gem, pin, 1.f);
        ok(gem.tris.size() == 48 * 3 && gem.pos.size() == gem.tris.size() * 3 && gem.nrm.size() == gem.pos.size() &&
           gem.uv.size() == gem.tris.size() * 2, "the gem: 48 triangles, a vertex each corner (flat facets), normals and UVs");
        ok(pin.tris.size() == 24 * 3 && pin.pos.size() == pin.tris.size() * 3, "the pin: 24 triangles");
        bool inside = true, outward = true, flat = true;
        float zmax = -9, zmin = 9;
        for (size_t t = 0; t < gem.tris.size(); t += 3) {
            const float *a = &gem.pos[gem.tris[t] * 3], *b = &gem.pos[gem.tris[t + 1] * 3], *c = &gem.pos[gem.tris[t + 2] * 3];
            float e1[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, e2[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] }, n[3];
            BPV3Cross(e1, e2, n);
            BPV3Norm(n);
            float mid[3] = { (a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3, (a[2] + b[2] + c[2]) / 3 };
            if (BPV3Dot(n, mid) <= 0) outward = false;   // (the centre is inside the gem: every face looks away from it)
            for (int k = 0; k < 3; k++) {
                const float *p = &gem.pos[gem.tris[t + k] * 3];
                if (len3(p) > 0.99f) inside = false;
                zmax = std::max(zmax, p[2]); zmin = std::min(zmin, p[2]);
                if (BPV3Dot(&gem.nrm[gem.tris[t + k] * 3], n) < 0.999f) flat = false;
            }
        }
        ok(inside, "the gem is inside the ball");
        ok(outward, "every facet faces out (Unity's front face: (b - a) x (c - a) away from the centre)");
        ok(flat, "each corner's normal is its facet's (cut facets, not a smooth blob)");
        ok(fabsf(zmax - 0.64f) < 0.005f && fabsf(zmin + 0.84f) < 0.005f, "the table at 0.64 of the radius (the pin's side), the point at -0.84");
        bool pinOut = true, pinIn = true;
        float top = 0;
        for (size_t t = 0; t < pin.tris.size(); t += 3) {
            const float *a = &pin.pos[pin.tris[t] * 3], *b = &pin.pos[pin.tris[t + 1] * 3], *c = &pin.pos[pin.tris[t + 2] * 3];
            float e1[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, e2[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] }, n[3];
            BPV3Cross(e1, e2, n);
            BPV3Norm(n);
            float mid[3] = { (a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3, (a[2] + b[2] + c[2]) / 3 };
            bool cap = fabsf(n[2]) > 0.9f;
            if (cap ? n[2] < 0 : n[0] * mid[0] + n[1] * mid[1] <= 0) pinOut = false;
            for (int k = 0; k < 3; k++) { const float *p = &pin.pos[pin.tris[t + k] * 3]; top = std::max(top, p[2]); if (len3(p) > 0.99f) pinIn = false; }
        }
        ok(pinOut, "the pin's sides face away from its axis, its cap up");
        ok(pinIn && top > 0.95f, "the pin reaches just under the shell");
        BPPlugMesh g2, p2;
        BPClearGem(g2, p2, 0.108f);
        float far = 0;
        for (size_t i = 0; i < g2.pos.size(); i += 3) far = std::max(far, len3(&g2.pos[i]));
        ok(far > 0.06f && far < 0.108f * 0.99f, "sized to the game's ball mesh (radius 0.108)");
    }

    // ---- what a look through the ball meets (OBJ frame, the core along the pin)
    {
        float rgb[3], n[3];
        const float ax[3] = { 0, 0, 1 }, down[3] = { 0, 0, -1 };
        const float o1[3] = { 0, 0, 1 };
        ok(BPClearSeen(o1, down, ax, rgb, n) == BP_CLEAR_PIN && n[2] > 0.99f, "down the pin: its rod's end");
        const float o2[3] = { 0.3f, 0, 0.954f };
        ok(BPClearSeen(o2, down, ax, rgb, n) == BP_CLEAR_GEM && n[2] > 0.5f, "beside it: the gem's top");
        ok(rgb[2] > rgb[0] + 60, "the gem is blue");
        const float o3[3] = { 0.95f, 0, 0.312f };
        ok(BPClearSeen(o3, down, ax, rgb, n) == BP_CLEAR_NONE, "near the edge: nothing (glass)");
        const float side[3] = { 1, 0, 0 };
        const float o4[3] = { 1, 0, 0 }, left[3] = { -1, 0, 0 };
        ok(BPClearSeen(o4, left, side, rgb, n) == BP_CLEAR_PIN && rgb[0] > rgb[2] + 60 && rgb[1] > rgb[2] + 60, "the pin turned to +x: its rod (yellow) there");
        const float o5[3] = { 0.11f, 0, 0.9939f };
        ok(BPClearSeen(o5, down, side, rgb, n) == BP_CLEAR_GEM && n[2] > 0.9f, "seen from the side at its widest: the girdle faces you");
    }

    // ---- the shell: the logo kept (opaque), the rest glass
    {
        BPClearLook look;
        BPImage s;
        s.make(512, 512);
        const uint8_t blue[4] = { 60, 150, 190, 255 }, logo[4] = { 213, 226, 184, 255 }, white[4] = { 240, 236, 230, 255 };
        Paint(s, (const float[3]){ 0, 0, -1 }, 181, blue);
        float a20[3] = { sinf(20 * 0.0174533f), 0, -cosf(20 * 0.0174533f) }, back[3] = { 0, 0, 1 }, w10[3] = { 0, sinf(10 * 0.0174533f), -cosf(10 * 0.0174533f) };
        Paint(s, a20, 4, logo);
        Paint(s, back, 4, logo);
        Paint(s, w10, 4, white);
        BPImage keep = s;
        BPClearShell(s, look);
        const uint8_t *g = At(s, (const float[3]){ 0.5f, 0.5f, -0.7071f });
        int glassA = (int)(look.glassAlpha * 255 + 0.5f);
        ok(abs(g[3] - glassA) <= 1 && abs(g[0] - (int)look.glass[0]) <= 2, "the cover's colour (the core seen through) becomes glass");
        const uint8_t *l = At(s, a20);
        ok(l[3] >= 230 && l[1] >= 200, "a pale yellow-green logo near the front stays, opaque");
        ok(At(s, back)[3] <= glassA + 2, "the same colours far from the photo's front: glass (the photo doesn't see there)");
        ok(At(s, w10)[3] <= glassA + 2, "a white highlight: glass");
        look.pinKnown = true;
        for (int k = 0; k < 3; k++) look.pin[k] = a20[k];
        BPImage s2 = keep;
        BPClearShell(s2, look);
        ok(At(s2, a20)[3] <= glassA + 2, "the photo's pin (the core's, seen through): glass, not a dot on the shell");
    }

    // ---- the shell straight from the photo (2.0.3's second build: the one-colour sheet had painted out LANE #1's bold
    // letters as cover, seen on a device): its warm marks kept where the photo shows them, a warm white highlight and
    // the photo's pin left glass, the back glass
    {
        BPClearLook look;
        BPImage ph;
        ph.make(200, 200);
        const float cx = 100, cy = 100, r = 96;
        for (int y = 0; y < 200; y++)
            for (int x = 0; x < 200; x++) {
                uint8_t *p = ph.at(x, y);
                float dx = (x + 0.5f - cx) / r, dy = (y + 0.5f - cy) / r;
                bool in = dx * dx + dy * dy < 1;
                const uint8_t blue[4] = { 90, 140, 170, 255 }, none[4] = { 0, 0, 0, 0 };
                memcpy(p, in ? blue : none, 4);
                if (fabsf(dx + 0.3f) < 0.06f && fabsf(dy + 0.2f) < 0.06f) { p[0] = 205; p[1] = 215; p[2] = 40; }    // bold yellow letters, upper left
                if (fabsf(dx - 0.3f) < 0.06f && fabsf(dy + 0.3f) < 0.06f) { p[0] = 249; p[1] = 227; p[2] = 221; }   // a warm studio highlight
                if (fabsf(dx) < 0.05f && fabsf(dy + 0.12f) < 0.05f) { p[0] = 171; p[1] = 205; p[2] = 14; }         // the pin
            }
        look.pinKnown = true;
        look.pin[0] = 0; look.pin[1] = 0.12f; look.pin[2] = -sqrtf(1 - 0.0144f);
        BPImage s = BPClearSheetFromPhoto(ph, look);
        int glassA = (int)(look.glassAlpha * 255 + 0.5f);
        float yl[3] = { 0.3f, 0.2f, -sqrtf(1 - 0.13f) };   // (the photo's left is the base's +x, its top +y)
        const uint8_t *l = At(s, yl);
        ok(s.w == 512 && l[3] >= 230 && l[0] > l[2] + 80, "the photo's bold yellow letters on the shell where the photo has them, opaque");
        float hl[3] = { -0.3f, 0.3f, -sqrtf(1 - 0.18f) };
        ok(At(s, hl)[3] <= glassA + 2, "a warm white highlight: glass");
        ok(At(s, look.pin)[3] <= glassA + 2, "the photo's pin: glass");
        ok(At(s, (const float[3]){ 0, 0, 1 })[3] <= glassA + 2 && At(s, (const float[3]){ 0, 0.5f, -0.866f })[3] <= glassA + 2, "the back and the plain cover: glass");
    }

    // ---- the menu's picture: the core through the glass
    {
        BPClearLook look;
        BPImage s;
        s.make(512, 512);
        const uint8_t blue[4] = { 60, 150, 190, 255 };
        Paint(s, (const float[3]){ 0, 0, -1 }, 181, blue);
        BPClearShell(s, look);
        BPBallDrill grip;
        BPDrillDefault(grip);
        const float fwd[3] = { 0, 0, 1 }, up[3] = { 0, 1, 0 };
        const int W = 101;
        std::vector<uint8_t> out(W * W * 4);
        BPClearDrillRender(s.px.data(), 512, nullptr, grip, fwd, up, 46.f, look, out.data(), W, W);
        auto px = [&](int x, int y) { return &out[((size_t)y * W + x) * 4]; };
        const uint8_t *c = px(50, 50), *g = px(50 + 16, 50), *e = px(50 + 43, 50), *o = px(1, 1);
        ok(c[0] > c[2] + 30 && c[1] > c[2] + 30, "straight at the pin: its rod (yellow), the game's pin dot only a ring");
        ok(g[2] > g[0] + 30, "beside it: the blue gem");
        ok(e[3] == 255 && !(e[2] > e[0] + 30), "near the edge: glass, not the gem");
        ok(o[3] == 0, "round the ball: see-through");
        // the menu keeps its own light glass (liked on a device) whatever the game's is: the same picture with the game's
        // glass at another opacity
        BPClearLook l2 = look;
        l2.glassAlpha = 0.6f;
        BPImage s2;
        s2.make(512, 512);
        Paint(s2, (const float[3]){ 0, 0, -1 }, 181, blue);
        BPClearShell(s2, l2);
        std::vector<uint8_t> out2(W * W * 4);
        BPClearDrillRender(s2.px.data(), 512, nullptr, grip, fwd, up, 46.f, l2, out2.data(), W, W);
        const uint8_t *g2 = &out2[((size_t)50 * W + 66) * 4], *e2 = &out2[((size_t)50 * W + 93) * 4];
        ok(abs(g2[2] - g[2]) <= 3 && abs(e2[0] - e[0]) <= 3, "the menu's glass doesn't follow the game's opacity");
    }

    // ---- the spec: clear, and where its pin is in its photo
    {
        BPBallSpec s;
        s.name = "X"; s.clear = true; s.pinKnown = true; s.pin[0] = 0; s.pin[1] = 0.122f; s.pin[2] = -0.9925f;
        BPBallSpec r = BPBallSpecFrom(BPBallSpecJson(s));
        ok(r.clear && r.pinKnown && fabsf(r.pin[1] - 0.122f) < 1e-4f && fabsf(r.pin[2] + 0.9925f) < 1e-4f, "clear and the pin saved and read back");
        BPBallSpec plain;
        plain.name = "Y";
        BPBallSpec r2 = BPBallSpecFrom(BPBallSpecJson(plain));
        ok(!r2.clear && !r2.pinKnown, "a ball without them: not clear, no pin");
    }

    // ---- a ball's own pin as its starting drill: its photo's pin on the game's pin, the photo's top toward the fingers
    {
        const float bp[3] = { 0, 0.122f, -0.9925f }, gp[3] = { 0, 0, 1 };
        BPBallDrill d;
        BPDrillDefaultPin(d, bp);
        float b[3];
        BPDrillToBase(d, gp, b);
        ok(d.set && fabsf(b[0] - bp[0]) < 1e-3f && fabsf(b[1] - bp[1]) < 1e-3f && fabsf(b[2] - bp[2]) < 1e-3f, "the game's pin shows the photo's pin");
        ok(fabsf(BPV3Dot(d.front, d.up)) < 1e-4f && fabsf(len3(d.front) - 1) < 1e-4f && fabsf(len3(d.up) - 1) < 1e-4f, "front and up at right angles");
        ok(d.up[1] < -0.9f, "the photo's top toward the finger holes (its logo under the pin, toward the thumb, clear of the holes)");
        float pd[3] = { 0, 0, 1 };
        ok(fabsf(d.pin[0] - pd[0]) < 1e-5f && fabsf(d.pin[2] - 1) < 1e-5f, "pin down: the game's own spot");
        BPBallSpec sp;
        sp.pinKnown = true;
        for (int k = 0; k < 3; k++) sp.pin[k] = bp[k];
        BPBallDrill d2;
        BPDrillDefaultFor(d2, sp);
        ok(fabsf(d2.front[2] - d.front[2]) < 1e-5f, "a spec with its pin starts there");
        BPBallSpec none;
        BPBallDrill d3, d4;
        BPDrillDefaultFor(d3, none);
        BPDrillDefault(d4);
        ok(fabsf(d3.front[1] - d4.front[1]) < 1e-6f && fabsf(d3.front[2] - d4.front[2]) < 1e-6f, "else every ball's default");
    }

    // ---- the ready-made Crystal Bomb
    {
        const BPReadyMade *cb = nullptr;
        for (const BPReadyMade &r : kBPReadyMade) if (strstr(r.name, "Crystal Bomb")) cb = &r;
        ok(cb != nullptr, "Lane #1 Crystal Bomb is in the ready-made list");
        BPBallSpec s;
        if (cb) {
            ok(BPReadyMadeSpec(*cb, s), "it carries its own numbers");
            ok(s.clear && s.pinKnown, "clear, with its pin");
            ok(fabsf(s.rg - 2.665f) < 1e-4f && fabsf(s.diff - 0.010f) < 1e-4f && s.specLb == 15 && !s.asymmetric, "RG 2.665, differential 0.010 (15 lb), symmetric");
            ok(s.coverstock.find("Polyester") != Str::npos && s.finish == "Polished", "polyester, polished");
            ok(cb->photo && strstr(cb->photo, "bowwwl.com"), "its photo: bowwwl.com's (the phone fetches it)");
            BPBallGame g = BPBallMap(s);
            ok(g.cover == BP_PLASTIC, "it plays as a plastic (polyester) ball");
        }
    }

    printf("%d/%d ball clear checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
