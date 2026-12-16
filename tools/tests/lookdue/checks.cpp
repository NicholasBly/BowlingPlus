// When to search the scene for a game window (src/LookDue.h): soon after a tap, else rarely; whatever the caller's
// own cadence (2.0.3's first build matched frame numbers to a pattern its callers never hit: never found).
#include "LookDue.h"
#include <stdio.h>
#include <vector>

static int fails = 0, checks = 0;
static void ok(bool c, const char *what) { checks++; if (!c) { fails++; printf("  FAIL %s\n", what); } }

// A caller that runs every `every` frames at offset `phase`; a tap at frame `tap` (or none: -1). Returns the frames
// it looked at, from frame 0 to `until`.
static std::vector<int> Looks(int every, int phase, int tap, int until) {
    std::vector<int> at;
    int last = -100000, tapFrame = -100000;
    for (int f = 0; f <= until; f++) {
        if (f % every != phase) continue;
        if (tap >= 0 && f >= tap && tapFrame < tap) tapFrame = f;   // the tap noticed at this caller's next run
        if (BPLookDue(f, last, tapFrame)) { last = f; at.push_back(f); }
    }
    return at;
}

int main() {
    for (int every : { 1, 6, 15, 30 })
        for (int phase : { 0, 2, 3, 11 }) {
            if (phase >= every) continue;
            char what[120];
            // a tap at an awkward frame: a look within ~0.25 s after it (the window opens a few frames later), and
            // more of them for 2 s
            int tap = 10007;
            std::vector<int> l = Looks(every, phase, tap, 12400);
            int first = -1, during = 0;
            for (int f : l) { if (f >= tap && first < 0) first = f; if (f >= tap && f <= tap + 240) during++; }
            snprintf(what, sizeof what, "every %d (phase %d): a look within 30 frames of a tap", every, phase);
            ok(first >= tap && first - tap <= 30 + every, what);
            snprintf(what, sizeof what, "every %d (phase %d): several looks in the 2 s after it", every, phase);
            ok(during >= 4, what);
            // never more often than every 24 frames
            bool spaced = true;
            for (size_t i = 1; i < l.size(); i++) if (l[i] - l[i - 1] < 24) spaced = false;
            snprintf(what, sizeof what, "every %d (phase %d): looks at least 24 frames apart", every, phase);
            ok(spaced, what);
            // no tap: a look every 5 s or so, not more
            std::vector<int> q = Looks(every, phase, -1, 6000);
            bool rare = q.size() >= 9 && q.size() <= 11;
            for (size_t i = 1; i < q.size(); i++) if (q[i] - q[i - 1] < 600) rare = false;
            snprintf(what, sizeof what, "every %d (phase %d): with no tap, about every 600 frames", every, phase);
            ok(rare, what);
        }
    printf("look due: %d/%d checks pass\n", checks - fails, checks);
    return fails ? 1 : 0;
}
