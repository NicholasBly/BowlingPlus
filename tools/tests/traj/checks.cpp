// Trajectory line and replay notch (tools/tests/traj/run.py): src/Trajectory.h, shared by both platforms.
#include "Trajectory.h"
#include <cmath>
#include <cstdio>
#include <cstring>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

int main() {
    static unsigned char px[64 * 16 * 4];
    auto A = [&](int x, int y) { return (int)px[(y * 64 + x) * 4 + 3]; };
    BPTrajPixels(BP_TRAJ_RED, 1.0f, false, 1.0f, px, 64, 16);
    int mid = (8 * 64) * 4;
    Check(px[mid] == 230 && px[mid + 1] == 57 && px[mid + 2] == 70 && A(0, 8) == 255 && A(63, 8) == 255, "solid red, fully opaque down the middle, end to end");
    Check(A(10, 0) < 40 && A(10, 15) < 40 && A(10, 4) > A(10, 0) && A(10, 7) == 255, "soft edges across the line (like the game's own), full in the middle");
    Check(A(10, 3) == 255 && A(10, 12) == 255 && A(10, 1) > A(10, 0), "solid across most of its width (only the outer rows soften), so it doesn't wash out far away");
    BPTrajPixels(BP_TRAJ_CYAN, 0.5f, false, 1.0f, px, 64, 16);
    Check(A(0, 8) == 128 && A(63, 7) == 128, "opacity 50 % all along the line");
    BPTrajPixels(BP_TRAJ_WHITE, 1.0f, true, 1.0f, px, 64, 16);
    Check(A(0, 8) == 255 && A(63, 8) < 60 && A(32, 8) < A(0, 8) && A(32, 8) > A(63, 8), "fade: opaque at the start, faint at the pins, in between in the middle");
    BPTrajPixels(BP_TRAJ_GREEN, 1.0f, false, 0.5f, px, 64, 16);
    Check(A(16, 8) == 255 && A(40, 8) == 0 && A(63, 8) == 0 && A(31, 8) > 0, "length 50 %: the first half shows, the rest is clear");
    BPTrajPixels(BP_TRAJ_GREEN, 1.0f, true, 0.5f, px, 64, 16);
    Check(A(0, 8) == 255 && A(28, 8) < 128 && A(28, 8) > 0 && A(40, 8) == 0, "fade over a short line ends where the line ends");
    BPTrajPixels(99, 2.0f, false, 7.0f, px, 64, 16);
    Check(A(0, 8) == 255 && A(63, 8) == 255, "an unknown color, opacity over 1 or length over 1 is held in range");
    bool named = true;
    for (int i = 0; i < BP_TRAJ_COLORS; i++) named &= BPTrajColorName(i) && strlen(BPTrajColorName(i)) > 0;
    Check(named && BPTrajColorName(BP_TRAJ_COLORS) == nullptr, "every color has a name");
    Check(fabsf(BPTrajWidth(1) - 0.05f) < 1e-6f && fabsf(BPTrajWidth(2) - 0.10f) < 1e-6f, "width: 1x is the game's 0.05, 2x is 0.10");
    Check(fabsf(BPTrajWidth(0.01f) - 0.005f) < 1e-6f && fabsf(BPTrajWidth(9) - 0.15f) < 1e-6f && fabsf(BPTrajWidth(NAN) - BPTrajWidth(BP_TRAJ_WIDTH_DEFAULT)) < 1e-6f,
          "width held to 0.1x-3x (and the default for nonsense)");
    Check(fabsf(BP_TRAJ_WIDTH_DEFAULT - 0.25f) < 1e-6f, "default width 0.25x: as wide as the game's own lines look (tested on a phone)");
    printf("on the game's line (the game's calls as decompiled from 1.907):\n");
    {
        // A fake line driven like TrajectoryHolder: Setup = set_material + set_startWidth/endWidth (the look's width),
        // Clear = set_material(null). Each frame our tick runs BPTrajDecide on what it sees and does what it says.
        struct Line { int mat; float width; } line = { 1, 0.05f };                  // 1, 2: the game's looks; 9: ours
        BPTrajLineState st;
        int puts = 0, widthWrites = 0;
        auto tick = [&](float want) {
            BPTrajPlan p = BPTrajDecide(st, line.mat == 0, line.mat == 9, want);
            if (p.putOurs) { line.mat = 9; puts++; }
            if (p.writeWidth) { line.width = want; widthWrites++; }
        };
        tick(0.10f);
        Check(line.mat == 9 && fabsf(line.width - 0.10f) < 1e-6f, "first frame: our material on, our width written (the game's width can't be read back)");
        tick(0.10f); tick(0.10f);
        Check(puts == 1 && widthWrites == 1, "then left alone while nothing changes");
        line = { 2, 0.02f };                                                        // Setup: the purple look, 0.02 wide
        tick(0.10f);
        Check(line.mat == 9 && fabsf(line.width - 0.10f) < 1e-6f, "the game putting its look back (its own width too): ours again, with our width");
        tick(0.15f);
        Check(fabsf(line.width - 0.15f) < 1e-6f && line.mat == 9, "a new width from the slider is written");
        line.mat = 0;                                                               // Clear: the game hides the line
        tick(0.15f); tick(0.15f);
        Check(line.mat == 0, "the game hiding the line (material null) is left hidden");
        line = { 1, 0.05f };                                                        // Setup again
        tick(0.15f);
        Check(line.mat == 9 && fabsf(line.width - 0.15f) < 1e-6f, "shown again by the game: ours again");
    }
    {
        const void *mats[2] = { (void *)0x10, (void *)0x20 };
        const float widths[2] = { 0.02f, 0.05f };
        Check(fabsf(BPTrajWidthFor(mats, widths, 2, (void *)0x20) - 0.05f) < 1e-6f && BPTrajWidthFor(mats, widths, 2, (void *)0x30) < 0,
              "switching off: the game's width for its material comes from its own _data (none for an unknown material)");
    }
    Check(fabsf(BPTrajTileX(18.3f) - 1 / 18.3f) < 1e-6f && fabsf(BPTrajTileX(0) - 1 / 18.3f) < 1e-6f,
          "the picture spans the lane (the game tiles it every meter: tiling 1/18.3)");
    Check(BP_TRAJ_QUEUE == 3100, "drawn after the oil overlay, like the game's own line materials (render queue 3100)");
    printf("replay below the notch:\n");
    Check(BPNotchFraction(20, 667) == 0 && BPNotchFraction(0, 667) == 0, "iPhone 8 (20 pt status bar, or none): left alone");
    Check(fabsf(BPNotchFraction(47, 844) - 47.f / 844) < 1e-6f, "notch iPhone (47 pt of 844): moved by that share of the screen");
    Check(fabsf(BPNotchFraction(62, 874) - 62.f / 874) < 1e-6f, "Dynamic Island iPhone (62 pt of 874): moved by that share");
    Check(BPNotchFraction(400, 874) <= 0.12f + 1e-6f && BPNotchFraction(50, 0) == 0, "never more than 12 % of the screen; no screen height, no move");
    Check(fabsf(BPNotchShift(0.06f, 1334) - 80.04f) < 0.01f && BPNotchShift(0, 1334) == 0, "the shift in the canvas's own units");
    float pos = 0, size = 0;
    BPNotchApply(80, 0.5f, &pos, &size);
    Check(fabsf(size + 80) < 1e-4f && fabsf(pos + 40) < 1e-4f, "a stretched panel (pivot in the middle): 80 off its top, its bottom stays");
    pos = -10; size = 103;
    BPNotchApply(80, 1.0f, &pos, &size);
    Check(fabsf(size - 23) < 1e-4f && fabsf(pos + 90) < 1e-4f, "pivot at the top: the pivot moves down with the top edge");
    pos = 5; size = 0;
    BPNotchApply(80, 0.0f, &pos, &size);
    Check(fabsf(size + 80) < 1e-4f && fabsf(pos - 5) < 1e-4f, "pivot at the bottom: the position stays, only the top comes down");
    printf("trajectory: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
