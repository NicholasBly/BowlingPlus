// How long BowlingPlus's own per-frame work takes (tools/tests/ticktime/run.py): src/TickTime.h, shown in Copy debug
// info so a device test says what the tweak costs each frame.
#include "TickTime.h"
#include <cstdio>
#include <cmath>
#include <cstring>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

int main() {
    BPTickWindow w;
    Check(w.frames == 0 && w.avgUs < 0 && w.maxUs < 0, "nothing measured yet: no numbers to show");
    for (int i = 0; i < BP_TICK_WINDOW - 1; i++) w.Add(i == 10 ? 900.0 : 40.0);
    Check(w.avgUs < 0, "the first window isn't shown until it's full");
    w.Add(40.0);
    Check(fabs(w.avgUs - (40.0 * (BP_TICK_WINDOW - 1) + 900.0) / BP_TICK_WINDOW) < 1e-6, "a full window: its average");
    Check(fabs(w.maxUs - 900.0) < 1e-9, "...and its slowest frame");
    Check(w.frames == BP_TICK_WINDOW, "...frames counted");
    for (int i = 0; i < BP_TICK_WINDOW; i++) w.Add(20.0);
    Check(fabs(w.avgUs - 20.0) < 1e-9 && fabs(w.maxUs - 20.0) < 1e-9, "the next window replaces it (an old slow frame drops out)");
    Check(fabs(w.worstUs - 900.0) < 1e-9, "the slowest frame since start is kept");
    w.Add(-5.0);
    Check(w.frames == 2 * BP_TICK_WINDOW, "a clock that went backwards isn't counted");
    // Each part of the frame timed on its own: the slowest parts name a spike.
    BPTickParts p;
    int a = p.Id("AlphaTick"), b = p.Id("BetaTick");
    Check(a != b && p.Id("AlphaTick") == a, "parts: one id per name, the same name the same id");
    for (int f = 0; f < BP_TICK_WINDOW; f++) {
        p.Add(a, f == 100 ? 24000.0 : 30.0, f);
        p.Add(b, 50.0, f);
        p.EndFrame();
    }
    char buf[400];
    p.Report(buf, sizeof(buf), 2);
    Check(strstr(buf, "AlphaTick 24.0 ms") != nullptr, "parts: the slowest part of the last window, in ms");
    Check(strstr(buf, "AlphaTick") < strstr(buf, "BetaTick"), "...slowest first");
    Check(strstr(buf, "frame 100") != nullptr, "...with the frame it happened on");
    for (int f = 0; f < BP_TICK_WINDOW; f++) { p.Add(a, 30.0, f); p.Add(b, 50.0, f); p.EndFrame(); }
    p.Report(buf, sizeof(buf), 2);
    Check(strstr(buf, "BetaTick 0.05 ms") != nullptr && strstr(buf, "since start: AlphaTick 24.0 ms") != nullptr,
          "parts: the next window forgets the spike, since start keeps it");
    // 2.0.3: what each part costs on average over the window (a part every frame at 2 ms is worse than one at 8 ms
    // twice a second, and the slowest list doesn't show it)
    BPTickParts q;
    int c = q.Id("EveryFrameTick"), d = q.Id("SpikyTick");
    for (int f = 0; f < BP_TICK_WINDOW; f++) {
        q.Add(c, 2000.0, f);
        q.Add(d, f % 60 == 0 ? 8000.0 : 0.0, f);
        q.EndFrame();
    }
    char avg[400];
    q.Report(avg, sizeof(avg), 2);
    Check(strstr(avg, "most time a frame") != nullptr, "parts: an average-a-frame list too");
    const char *m = strstr(avg, "most time a frame");
    Check(m && strstr(m, "EveryFrameTick 2.00 ms") != nullptr, "...the every-frame part at its average (2 ms a frame)");
    Check(m && strstr(m, "SpikyTick 0.13 ms") != nullptr, "...the spiky one at its average (8 ms every 60 frames: 0.13)");
    Check(m && strstr(m, "EveryFrameTick") < strstr(m, "SpikyTick"), "...the most time first");
    int many = 0;
    for (int i = 0; i < 200; i++) many = p.Id(i % 2 ? "X" : "Y");
    Check(many >= 0, "parts: asking again for known names doesn't use up the table");
    printf("tick time: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
