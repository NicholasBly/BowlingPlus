// How long BowlingPlus's own per-frame work takes (BFEngineTick), for Copy debug info: the average and slowest frame of
// the last full window, and the slowest since start. Plain C++, shared with Android and tools/tests/ticktime.
#pragma once
#include <cstdio>
#include <cstring>

enum { BP_TICK_WINDOW = 600 };   // frames per window (10 s at 60 a second)

struct BPTickWindow {
    double sumUs = 0, curMaxUs = 0;   // the window being filled
    int inWindow = 0, frames = 0;
    double avgUs = -1, maxUs = -1;    // the last full window (-1: none yet)
    double worstUs = 0;               // the slowest frame since start

    // One frame's time in microseconds (a negative one, from a clock that went backwards, isn't counted).
    void Add(double us) {
        if (us < 0) return;
        frames++;
        sumUs += us;
        if (us > curMaxUs) curMaxUs = us;
        if (us > worstUs) worstUs = us;
        if (++inWindow < BP_TICK_WINDOW) return;
        avgUs = sumUs / inWindow;
        maxUs = curMaxUs;
        sumUs = curMaxUs = 0;
        inWindow = 0;
    }
};

// Each part of the frame (one tick) timed on its own, so a spike in the "tick:" line has a name: the slowest of the last
// full window (with the frame it happened on) and the slowest since start. Ids come from Id(name) once per call site.
enum { BP_TICK_PARTS = 96 };
struct BPTickParts {
    const char *name[BP_TICK_PARTS] = {};
    double curMax[BP_TICK_PARTS] = {}, shownMax[BP_TICK_PARTS] = {}, worst[BP_TICK_PARTS] = {};
    double curSum[BP_TICK_PARTS] = {}, shownAvg[BP_TICK_PARTS] = {};   // (2.0.3: each part's time a frame, on average)
    int curFrame[BP_TICK_PARTS] = {}, shownFrame[BP_TICK_PARTS] = {}, worstFrame[BP_TICK_PARTS] = {};
    int count = 0, inWindow = 0;

    int Id(const char *n) {
        for (int i = 0; i < count; i++) if (!strcmp(name[i], n)) return i;
        if (count >= BP_TICK_PARTS) return BP_TICK_PARTS - 1;
        name[count] = n;
        return count++;
    }
    void Add(int id, double us, int frame) {
        if (id < 0 || id >= BP_TICK_PARTS || us < 0) return;
        curSum[id] += us;
        if (us > curMax[id]) { curMax[id] = us; curFrame[id] = frame; }
        if (us > worst[id]) { worst[id] = us; worstFrame[id] = frame; }
    }
    void EndFrame() {                    // once a frame: a full window becomes the one shown
        if (++inWindow < BP_TICK_WINDOW) return;
        inWindow = 0;
        for (int i = 0; i < count; i++) {
            shownMax[i] = curMax[i]; shownFrame[i] = curFrame[i]; curMax[i] = 0;
            shownAvg[i] = curSum[i] / BP_TICK_WINDOW; curSum[i] = 0;
        }
    }
    // "slowest parts (last 600 frames): A 24.0 ms (frame 100), B 0.05 ms (frame 3) | since start: A 24.0 ms (frame 100), ..."
    void Report(char *out, size_t size, int top) const {
        size_t n = 0;
        auto put = [&](const char *fmt, auto... a) {
            if (n < size) { int w = snprintf(out + n, size - n, fmt, a...); if (w > 0) n += (size_t)w; }
        };
        for (int pass = 0; pass < 2; pass++) {
            const double *v = pass ? worst : shownMax;
            const int *fr = pass ? worstFrame : shownFrame;
            put(pass ? " | since start:" : "slowest parts (last %d frames):", (int)BP_TICK_WINDOW);
            bool used[BP_TICK_PARTS] = {};
            for (int k = 0; k < top; k++) {
                int best = -1;
                for (int i = 0; i < count; i++) if (!used[i] && v[i] > 0 && (best < 0 || v[i] > v[best])) best = i;
                if (best < 0) break;
                used[best] = true;
                put("%s %s %.*f ms (frame %d)", k ? "," : "", name[best], v[best] < 1000 ? 2 : 1, v[best] / 1000.0, fr[best]);
            }
        }
        // the most time a frame, on average over the last window (a part every frame adds up where a spike doesn't)
        put("%s", " | most time a frame:");
        bool usedA[BP_TICK_PARTS] = {};
        for (int k = 0; k < top; k++) {
            int best = -1;
            for (int i = 0; i < count; i++) if (!usedA[i] && shownAvg[i] > 0 && (best < 0 || shownAvg[i] > shownAvg[best])) best = i;
            if (best < 0) break;
            usedA[best] = true;
            put("%s %s %.2f ms", k ? "," : "", name[best], shownAvg[best] / 1000.0);
        }
        if (size) out[n < size ? n : size - 1] = 0;
    }
};
