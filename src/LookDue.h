// When to search the game's scene for a window (2.0.3; pure, shared by both platforms and the host tests).
// A search costs ~1 ms on a phone (~4 ms on the emulator), and the game opens its windows on taps: so a look every
// 24 frames or more in the 2 s (240 frames) after a tap, and every 600 frames (5 s) besides. Each caller keeps its
// own last look, so its own cadence (every frame, every 6, every 15...) never misses one: 2.0.3's first build matched
// frame numbers to a pattern its callers' cadences never hit, and the release window was never found.
#pragma once

// Whether a caller that last looked at frame `last` should look now (frame `now`); `tapFrame`: when the last tap was
// noticed (far in the past if none).
inline bool BPLookDue(int now, int last, int tapFrame) {
    bool afterTap = now >= tapFrame && now - tapFrame <= 240;
    return now - last >= (afterTap ? 24 : 600);
}
