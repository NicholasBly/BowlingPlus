// How long BowlingPlus's own per-frame work takes (BFEngineTick), for Copy debug info: the average and slowest frame of
// the last full window, and the slowest since start. Plain C++, shared with Android and tools/tests/ticktime.
#pragma once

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
