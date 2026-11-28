// The trajectory line and the replay's notch fix (plain C++, shared by iOS, Android and tools/tests/traj).
//
// Trajectory line: the game draws the aim line with LineRenderers under TrajectoryHolder (BallThrow, BallRunUp,
// BallStrike), 0.05 wide, its look (purple or light blue) coming from the material the game picks. With "Custom
// trajectory line" on, Game.mm / Game.cpp (TrajTick) give those lines a texture made here: one color, an opacity,
// optionally a fade toward the pins, and how much of the line shows (to aim at the arrows); and a width (the game's
// 0.05 times a scale).
//
// Replay notch fix: the replay screen's top bar (the scoreboard, "Select shot") sits at the very top of the screen,
// under a notch or Dynamic Island on newer phones. The fix moves its top edge down by the screen's top safe area,
// but only when that area is taller than a plain status bar (an iPhone 8 has 20 pt: left alone).
#pragma once
#include <math.h>

enum {
    BP_TRAJ_RED, BP_TRAJ_ORANGE, BP_TRAJ_YELLOW, BP_TRAJ_GREEN, BP_TRAJ_CYAN, BP_TRAJ_BLUE, BP_TRAJ_PURPLE,
    BP_TRAJ_PINK, BP_TRAJ_WHITE,
    BP_TRAJ_COLORS
};

struct BPTrajRGB { unsigned char r, g, b; };

inline BPTrajRGB BPTrajColor(int i) {
    static const BPTrajRGB k[BP_TRAJ_COLORS] = {
        { 230, 57, 70 }, { 255, 140, 0 }, { 255, 214, 10 }, { 46, 204, 113 }, { 0, 200, 255 },
        { 52, 120, 246 }, { 155, 89, 182 }, { 255, 105, 180 }, { 255, 255, 255 },
    };
    return k[(i >= 0 && i < BP_TRAJ_COLORS) ? i : 0];
}

// The menu's names, in the same order; nullptr past the last one.
inline const char *BPTrajColorName(int i) {
    static const char *const k[BP_TRAJ_COLORS] = { "Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Purple",
                                                    "Pink", "White" };
    return (i >= 0 && i < BP_TRAJ_COLORS) ? k[i] : nullptr;
}

// The line's texture, w x h RGBA (rows of w pixels; x runs along the line, start to pins, as the LineRenderer
// stretches it; y across it, soft at both edges like the game's own). alpha 0..1. fade: the opacity drops to 15 %
// toward the end of the line. length 0.25..1: how much of the line shows (the rest is clear; a short line tapers off).
inline void BPTrajPixels(int color, float alpha, bool fade, float length, unsigned char *px, int w, int h) {
    if (!px || w <= 0 || h <= 0) return;
    if (!(alpha >= 0)) alpha = 0;
    if (alpha > 1) alpha = 1;
    if (!(length > 0.25f)) length = 0.25f;
    if (length > 1) length = 1;
    BPTrajRGB c = BPTrajColor(color);
    float mid = (h - 1) * 0.5f;
    for (int x = 0; x < w; x++) {
        float t = w > 1 ? (float)x / (float)(w - 1) : 0;
        float a = 0;
        if (t <= length) {
            a = alpha * (fade ? 1.0f - 0.85f * (t / length) : 1.0f);
            float taper = 0.06f * length;
            if (length < 0.999f && t > length - taper) a *= (length - t) / taper;
        }
        for (int y = 0; y < h; y++) {
            float s = mid > 0 ? fabsf(y - mid) / mid : 0;
            float k = (s - 0.75f) / 0.25f;               // solid over the middle 75 %, like the game's own
            if (k < 0) k = 0;
            if (k > 1) k = 1;
            float edge = 0.05f + 0.95f * (1 - k * k * (3 - 2 * k));
            unsigned char *p = px + ((size_t)y * w + x) * 4;
            p[0] = c.r; p[1] = c.g; p[2] = c.b;
            p[3] = (unsigned char)lroundf(a * edge * 255.0f);
        }
    }
}

// The same picture left to right, for a line whose points run from the pins back toward the bowler.
inline void BPTrajMirror(unsigned char *px, int w, int h) {
    if (!px || w <= 1 || h <= 0) return;
    for (int y = 0; y < h; y++) {
        unsigned char *row = px + (size_t)y * w * 4;
        for (int a = 0, b = w - 1; a < b; a++, b--)
            for (int k = 0; k < 4; k++) { unsigned char c = row[a * 4 + k]; row[a * 4 + k] = row[b * 4 + k]; row[b * 4 + k] = c; }
    }
}

// The line's world width for a menu scale (1 = the game's own 0.05), held to 0.25x..3x.
inline float BPTrajWidth(float scale) {
    if (!(scale == scale)) scale = 1;
    if (scale < 0.25f) scale = 0.25f;
    if (scale > 3.0f) scale = 3.0f;
    return 0.05f * scale;
}

// The trajectory settings held in range (Engine.mm / Engine.cpp, after loading and after every change): a color
// out of range is the first one, opacity 0.1-1, width 0.25x-3x, length 0.25-1 (nonsense: the defaults).
inline void BPTrajClampCfg(int *color, float *alpha, float *width, float *length) {
    if (*color < 0 || *color >= BP_TRAJ_COLORS) *color = 0;
    if (!(*alpha == *alpha)) *alpha = 0.85f;
    if (*alpha < 0.1f) *alpha = 0.1f;
    if (*alpha > 1) *alpha = 1;
    if (!(*width == *width)) *width = 1;
    if (*width < 0.25f) *width = 0.25f;
    if (*width > 3) *width = 3;
    if (!(*length == *length)) *length = 1;
    if (*length < 0.25f) *length = 0.25f;
    if (*length > 1) *length = 1;
}

// How much of the screen's height the replay's top bar moves down: the top safe area (points on iOS, dp on Android)
// over the screen's height, when it's taller than a status bar (24); never more than 12 %. 0: leave it alone.
inline float BPNotchFraction(float insetTop, float screenHeight) {
    if (!(screenHeight > 0) || !(insetTop > 24)) return 0;
    float f = insetTop / screenHeight;
    return f > 0.12f ? 0.12f : f;
}

// That fraction in the canvas's own units (the height of the canvas the bar is drawn on).
inline float BPNotchShift(float fraction, float canvasHeight) {
    if (!(fraction > 0) || !(canvasHeight > 0)) return 0;
    return fraction * canvasHeight;
}

// Bring the top edge of a RectTransform stretched to its parent's height down by shift, its bottom edge staying
// where it is (Unity: offsetMax.y -= shift). pos and size are anchoredPosition.y and sizeDelta.y; pivotY its pivot.
inline void BPNotchApply(float shift, float pivotY, float *posY, float *sizeY) {
    if (!posY || !sizeY) return;
    *sizeY -= shift;
    *posY -= shift * pivotY;
}
