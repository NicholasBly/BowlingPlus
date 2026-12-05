// Checks for the pin sound engine (src/PinAudio.h), and the sample renders (`render <dir>`): built and run on a
// computer by run.py. Each check prints "ok" or "FAIL".
#include "PinAudio.h"
#include "PinSoundCfg.h"
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <string>

using namespace pa;
static int sChecks = 0, sBad = 0;
static void Check(bool ok, const char *what) { sChecks++; sBad += !ok; printf("  %s %s\n", ok ? "ok  " : "FAIL", what); }

static Engine *NewEngine(float fs, int preset, float lanes = 0) {
    Engine *e = new Engine();
    e->Init(fs);
    Params p; p.preset = preset; p.lanesMul = lanes; p.lanesOn = lanes > 0;
    e->SetParams(p);
    return e;
}
// renders `sec` seconds (blocks of 256), hits pushed at their times
static void Run(Engine *e, float sec, std::vector<float> &L, std::vector<float> &R, const Scripted *hits = nullptr, int nh = 0) {
    int frames = (int)(sec * e->fs), done = 0, next = 0;
    L.assign(frames, 0); R.assign(frames, 0);
    while (done < frames) {
        int n = frames - done < 256 ? frames - done : 256;
        while (next < nh && hits[next].t * e->fs <= done + n) e->Push(hits[next++].h);
        e->Render(&L[done], &R[done], n);
        done += n;
    }
}
static float Peak(const std::vector<float> &x, int a = 0, int b = -1) {
    if (b < 0) b = (int)x.size();
    float p = 0;
    for (int i = a; i < b; i++) p = fabsf(x[i]) > p ? fabsf(x[i]) : p;
    return p;
}
static double Energy(const std::vector<float> &x, int a, int b) { double s = 0; for (int i = a; i < b && i < (int)x.size(); i++) s += x[i] * x[i]; return s; }
// energy at one frequency (Goertzel), over [a, b)
static double Tone(const std::vector<float> &x, int a, int b, float f, float fs) {
    double w = 2 * M_PI * f / fs, c = 2 * cos(w), s1 = 0, s2 = 0;
    for (int i = a; i < b; i++) { double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}
// energy in a band (Goertzel every 20 Hz from lo to hi)
static double Band(const std::vector<float> &x, int a, int b, float lo, float hi, float fs) { double e = 0; for (float f = lo; f <= hi; f += 20) e += Tone(x, a, b, f, fs); return e; }
static double HighShare(const std::vector<float> &x, int a, int b, float fs) {   // energy above ~4 kHz / all
    double hi = 0, all = 0, prev = 0;
    for (int i = a; i < b; i++) { double d = x[i] - prev; prev = x[i]; hi += d * d; all += x[i] * x[i]; }
    (void)fs; return all > 0 ? hi / all : 0;
}
// Power spectrum of x[a, b) (Hann window, zero-padded to a power of two) and the share of it in [lo, hi) Hz
struct Spec { std::vector<double> p; float hz; };
static Spec Power(const std::vector<float> &x, int a, int b, float fs) {
    int n = 1; while (n < b - a) n <<= 1;
    std::vector<double> re(n, 0), im(n, 0);
    for (int i = a; i < b; i++) re[i - a] = x[i] * 0.5 * (1 - cos(2 * M_PI * (i - a) / (b - a)));
    for (int i = 1, j = 0; i < n; i++) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
    for (int len = 2; len <= n; len <<= 1) {
        double ang = -2 * M_PI / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; k++) {
                double wr = cos(ang * k), wi = sin(ang * k);
                double ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * wr - im[i + k + len / 2] * wi, vi = re[i + k + len / 2] * wi + im[i + k + len / 2] * wr;
                re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
            }
    }
    Spec s; s.hz = fs / n; s.p.resize(n / 2);
    for (int i = 0; i < n / 2; i++) s.p[i] = re[i] * re[i] + im[i] * im[i];
    return s;
}
static double Share(const Spec &s, float lo, float hi) {   // of 60 Hz-16 kHz
    double in = 0, all = 0;
    for (size_t i = 0; i < s.p.size(); i++) { float f = i * s.hz; if (f >= 60 && f < 16000) { all += s.p[i]; if (f >= lo && f < hi) in += s.p[i]; } }
    return all > 0 ? in / all : 0;
}
static float PeakHz(const Spec &s, float lo, float hi) {
    size_t best = 0; for (size_t i = 0; i < s.p.size(); i++) { float f = i * s.hz; if (f >= lo && f < hi && (!best || s.p[i] > s.p[best])) best = i; }
    return best * s.hz;
}
static int Onset(const std::vector<float> &x) { float pk = Peak(x); for (size_t i = 0; i < x.size(); i++) if (fabsf(x[i]) > 0.05f * pk) return (int)i; return 0; }
static Hit H(uint8_t kind, int pin, float speed, float height = 0.3f, int other = -1) { Hit h; h.kind = kind; h.pin = pin; h.other = other; h.speed = speed; h.height = height; return h; }

static void WriteWav(const char *path, const std::vector<float> &L, const std::vector<float> &R, int fs) {
    FILE *f = fopen(path, "wb"); if (!f) return;
    int n = (int)L.size(), data = n * 4;
    auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + data); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2); u32(fs); u32(fs * 4); u16(4); u16(16);
    fwrite("data", 1, 4, f); u32(data);
    for (int i = 0; i < n; i++) { int16_t a = (int16_t)(L[i] * 32000), b = (int16_t)(R[i] * 32000); fwrite(&a, 2, 1, f); fwrite(&b, 2, 1, f); }
    fclose(f);
}

int main(int argc, char **argv) {
    const float fs = 48000;
    std::vector<float> L, R;
    if (argc > 2 && std::string(argv[1]) == "render") {   // the sample files
        std::string dir = argv[2];
        Scripted s[128];
        for (int p = 0; p < kPresetCount; p++) {
            Engine *e = NewEngine(fs, p, 1.0f);
            e->nextLane = 3.2;                                  // (one other-lane strike in the sample)
            int n = MakeStrike(s, 128, 7);
            for (int i = 0; i < n; i++) s[i].t += 0.5f;
            Run(e, 7.0f, L, R, s, n);
            WriteWav((dir + "/strike-" + kPresets[p].id + ".wav").c_str(), L, R, (int)fs);
            delete e;
        }
        {   // a light 10-pin hit and a 7-10 split shot, TV mix
            Engine *e = NewEngine(fs, 0);
            Scripted h[8]; int n = 0;
            h[n++] = { 0.4f, H(BALL_PIN, 9, 6.5f, 0.3f) }; h[n - 1].h.pan = 0.95f;
            h[n++] = { 0.47f, H(PIN_WALL, 9, 3.0f) }; h[n - 1].h.pan = 1.0f;
            h[n++] = { 0.62f, H(PIN_DECK, 9, 1.8f, 0.02f) }; h[n - 1].h.pan = 0.9f;
            h[n++] = { 0.95f, H(PIN_PIT, 9, 1.2f) }; h[n - 1].h.pan = 0.9f;
            Run(e, 3.0f, L, R, h, n);
            WriteWav((dir + "/ten-pin.wav").c_str(), L, R, (int)fs);
            delete e;
        }
        {   // single hits, dry (no echo, no air): to measure against real pins (tools/dev/sound_report.py)
            struct { const char *name; Hit h; } one[] = {
                { "one-pin-pin", H(PIN_PIN, 0, 3.0f, 0.3f, 1) }, { "one-pin-pin-soft", H(PIN_PIN, 4, 1.2f, 0.4f, 7) },
                { "one-ball-pin", H(BALL_PIN, 0, 7.0f, 0.3f) }, { "one-pin-deck", H(PIN_DECK, 3, 2.0f, 0.02f) },
                { "one-pin-wall", H(PIN_WALL, 6, 3.0f, 0.5f) }, { "one-pin-pit", H(PIN_PIT, 5, 2.0f) } };
            for (auto &o : one) {
                Engine *e = new Engine(); e->Init(fs);
                Params p; p.preset = 3; p.roomMul = 0; p.lanesMul = 0; p.lanesOn = false; e->SetParams(p);
                Scripted h[1] = { { 0.05f, o.h } };
                Run(e, 1.2f, L, R, h, 1);
                WriteWav((dir + "/" + o.name + ".wav").c_str(), L, R, (int)fs);
                delete e;
            }
        }
        printf("rendered into %s\n", dir.c_str());
        return 0;
    }

    printf("== pin sound engine (src/PinAudio.h)\n");
    {   // silence in, silence out
        Engine *e = NewEngine(fs, 3); Run(e, 1.0f, L, R);
        Check(Peak(L) == 0 && Peak(R) == 0, "no hits (Close and dry: no air, no other lanes): silence, and no NaN"); delete e;
    }
    // The targets below come from the game's own recordings of real pins (Surlyn over maple), measured with
    // tools/dev/sound_report.py (tools/dev/audio_report.py in CI): pin_to_pin_* ring at 1.07-1.12 kHz with a cluster
    // from 850 Hz to 1.17 kHz, 2-4% to 25% of their energy at 250 Hz-1 kHz, well under 1% above 2 kHz; pin_fall_*
    // (a pin on the deck) thump at 150-550 Hz; ball_to_pin_* carry 26-40% at 500 Hz-1 kHz.
    {   // one pin on pin
        Engine *e = NewEngine(fs, 3); Scripted h[1] = { { 0.0f, H(PIN_PIN, 0, 3.0f, 0.3f, 1) } };
        Run(e, 1.0f, L, R, h, 1);
        float pk = Peak(L);
        Check(pk > 0.01f && pk < 1.0f, "a pin on pin: a clear sound, not clipped");
        int a = (int)(0.005f * fs), b = (int)(0.15f * fs);
        double ring = Band(L, a, b, 1040, 1300, fs), old = Band(L, a, b, 1500, 1700, fs), all = Band(L, a, b, 100, 8000, fs);
        double body = Band(L, a, b, 250, 1000, fs);
        Spec late = Power(L, (int)(0.03f * fs), (int)(0.15f * fs), fs);
        printf("    (ring 1.04-1.3 kHz %.0f%%, 1.5-1.7 kHz %.0f%%, body 250 Hz-1 kHz %.0f%%, above 2 kHz after 30 ms %.1f%%)\n",
               100 * ring / all, 100 * old / all, 100 * body / all, 100 * Share(late, 2000, 16000));
        Check(ring > 4 * old, "...rings at 1.05-1.3 kHz like real pins (not 1.6 kHz)");
        Check(Share(late, 2000, 16000) < 0.02, "...and nothing rings above 2 kHz (no metallic tink; a crack is over in a moment)");
        Check(body > 0.05 * all && body < 0.5 * all, "...and some body under the ring (250 Hz-1 kHz)");
        Check(Energy(L, (int)(0.6f * fs), (int)fs) < 0.01 * Energy(L, 0, (int)(0.05f * fs)), "...that dies away");
        delete e;
    }
    {   // no two of a pin's tones close enough to beat (a slow beat between two tones sounds like a rattle or a bell)
        bool apart = true;
        for (int i = 0; i < kPinModeCount; i++) for (int j = i + 1; j < kPinModeCount; j++) apart &= fabsf(kPinModes[i].f - kPinModes[j].f) >= 35;
        Check(apart, "a pin's tones are at least 35 Hz apart (no slow beating)");
    }
    {   // the surfaces: a pin on the deck thumps at 150-550 Hz; the ball's hit has weight at 500 Hz-1 kHz
        auto one = [&](Hit h, float lo, float hi, float lo2, float hi2) {
            Engine *e = NewEngine(fs, 3); Scripted s[1] = { { 0.0f, h } }; Run(e, 0.4f, L, R, s, 1);
            double r = Band(L, 0, (int)(0.15f * fs), lo, hi, fs) / Band(L, 0, (int)(0.15f * fs), lo2, hi2, fs); delete e; return r; };
        double deck = one(H(PIN_DECK, 3, 2.0f, 0.02f), 150, 550, 60, 140);
        double ball = one(H(BALL_PIN, 0, 7.0f, 0.3f), 450, 1000, 100, 2000);
        double wall = one(H(PIN_WALL, 6, 3.0f, 0.5f), 150, 500, 50, 140);
        printf("    (deck 150-550 / 60-140 Hz %.1f, ball 450 Hz-1 kHz share %.2f, kickback 150-500 / 50-140 Hz %.1f)\n", deck, ball, wall);
        Check(deck > 2, "a pin falling on the deck thumps at 150-550 Hz, not a low boom");
        Check(ball > 0.2, "the ball's hit carries weight at 500 Hz-1 kHz");
        Check(wall > 1.5, "a pin on a kickback: a knock at 150-500 Hz, not a low boom");
    }
    {   // harder hits are louder and brighter
        float last = 0; double lastHi = 0; bool louder = true, brighter = true;
        for (float v : { 1.0f, 3.0f, 7.0f }) {
            Engine *e = NewEngine(fs, 3); Scripted h[1] = { { 0.0f, H(PIN_PIN, 0, v) } };
            Run(e, 0.3f, L, R, h, 1);
            float pk = Peak(L); double hi = HighShare(L, 0, (int)(0.05f * fs), fs);
            printf("    (%.0f m/s: peak %.3f, high share %.3f)\n", v, pk, hi);
            louder &= pk > last; brighter &= hi > lastHi; last = pk; lastHi = hi; delete e;
        }
        Check(louder, "a faster hit is louder (1, 3, 7 m/s)");
        Check(brighter, "...and brighter (more of its sound up high)");
    }
    {   // where on the pin: a hit up on the head rings the main tone more than one on the belly (near its node)
        auto at = [&](float hh) { Engine *e = NewEngine(fs, 3); Scripted h[1] = { { 0.0f, H(PIN_PIN, 0, 5.0f, hh) } }; Run(e, 0.2f, L, R, h, 1);
                                  double r = Band(L, 0, (int)(0.08f * fs), 1000, 1200, fs); delete e; return r; };
        double head = at(0.9f), belly = at(0.3f);
        printf("    (main tone, same hit: head %.2f x the belly's)\n", head / belly);
        Check(head > belly * 1.5, "a hit on the head rings the main tone more than the same hit on the belly");
    }
    // A strike against a TV broadcast's (a PBA telecast's strike the user recorded, measured with tools/dev/sound_report
    // .py-style bands: the ball's impact, first 50 ms: 15.7% at 4-16 kHz, the crack; the crash, 0-400 ms: 1-2 kHz 55%,
    // 60-250 Hz 3.9%, 2-4 kHz 4.8%, 4-16 kHz 1.6%, ringing at 1215-1265 Hz; the rattle, 400-700 ms: 250-500 Hz 29%,
    // 2-16 kHz 12.8%, 60-250 Hz 8.4%). The TV broadcast pack aims there.
    {
        Scripted s[128]; int n = MakeStrike(s, 128, 7);
        Engine *e = NewEngine(fs, 0); Run(e, 2.0f, L, R, s, n); delete e;
        int o = Onset(L);
        Spec imp = Power(L, o, o + (int)(0.05f * fs), fs), crash = Power(L, o, o + (int)(0.4f * fs), fs), rat = Power(L, o + (int)(0.4f * fs), o + (int)(0.7f * fs), fs);
        printf("    (impact 4-16 kHz %.1f%% | crash 1-2 kHz %.0f%%, 60-250 Hz %.1f%%, 2-4 kHz %.1f%%, 4-16 kHz %.1f%%, rings at %.0f Hz | "
               "rattle 250-500 Hz %.0f%%, 2-16 kHz %.1f%%, 60-250 Hz %.1f%%)\n", 100 * Share(imp, 4000, 16000), 100 * Share(crash, 1000, 2000),
               100 * Share(crash, 60, 250), 100 * Share(crash, 2000, 4000), 100 * Share(crash, 4000, 16000), PeakHz(crash, 900, 1500),
               100 * Share(rat, 250, 500), 100 * Share(rat, 2000, 16000), 100 * Share(rat, 60, 250));
        Check(Share(imp, 4000, 16000) > 0.06 && Share(imp, 4000, 16000) < 0.35, "a strike (TV broadcast): the ball's impact cracks (4-16 kHz in its first 50 ms)");
        double c12 = Share(crash, 1000, 2000);
        Check(c12 > 0.35 && c12 > Share(crash, 500, 1000) && c12 > Share(crash, 250, 500) && c12 > Share(crash, 60, 250), "...the crash is mostly 1-2 kHz");
        Check(Share(crash, 60, 250) < 0.10, "...without a low boom (60-250 Hz)");
        Check(Share(crash, 2000, 4000) > 0.02 && Share(crash, 2000, 4000) < 0.15 && Share(crash, 4000, 16000) < 0.08, "...with some edge (2-4 kHz) but no hiss");
        float ringHz = PeakHz(crash, 900, 1500);
        Check(ringHz > 1150 && ringHz < 1320, "...ringing at 1.15-1.32 kHz like the broadcast's pins");
        Check(Share(rat, 250, 500) > 0.12 && Share(rat, 2000, 16000) > 0.04 && Share(rat, 60, 250) < 0.15, "...then a rattle: thuds at 250-500 Hz and clatter above 2 kHz");
    }
    {   // a strike: loud, never past full scale, an echo after
        Scripted s[128]; int n = MakeStrike(s, 128, 7);
        Check(n > 40, "a made-up strike has its cascade of hits");
        Engine *e = NewEngine(fs, 1); Run(e, 4.0f, L, R, s, n);
        Check(Peak(L) > 0.3f && Peak(L) <= 1.0f && Peak(R) <= 1.0f, "a strike: loud, never past full scale");
        Check(Energy(L, (int)(2.0f * fs), (int)(2.5f * fs)) > 0, "...with the room's echo after it");
        Check(Energy(L, (int)(3.6f * fs), (int)(4.0f * fs)) < Energy(L, (int)(0.1f * fs), (int)(0.5f * fs)) * 0.01, "...that fades out");
        delete e;
        double tail[2];
        for (int k = 0; k < 2; k++) { Engine *x = NewEngine(fs, k == 0 ? 3 : 1); Run(x, 3.0f, L, R, s, n); tail[k] = Energy(L, (int)(1.8f * fs), (int)(2.6f * fs)) / Energy(L, 0, (int)(0.6f * fs)); delete x; }
        Check(tail[0] < tail[1] * 0.5, "Close and dry has much less echo than Bowling center");
    }
    {   // every pack, two sample rates: finite, and the modes above what the rate carries are skipped
        bool fine = true;
        for (float rate : { 44100.0f, 48000.0f, 22050.0f })
            for (int p = 0; p < kPresetCount; p++) {
                Engine *e = NewEngine(rate, p, 1.0f); e->nextLane = 0.2; Scripted s[128]; int n = MakeStrike(s, 128, 3);
                Run(e, 3.0f, L, R, s, n);
                for (float v : L) fine &= v == v && fabsf(v) <= 1.0f;
                delete e;
            }
        Check(fine, "every pack at 22.05, 44.1 and 48 kHz: finite, within full scale (other lanes on)");
    }
    {   // other lanes: off is silent between hits, on adds something
        Engine *e = NewEngine(fs, 1, 0); Run(e, 12.0f, L, R); bool offQuiet = Peak(L) < 0.01f; delete e;   // (just the air)
        e = NewEngine(fs, 1, 1.0f); e->nextLane = 0.5; Run(e, 6.0f, L, R); bool onSound = Peak(L) > 0.001f; delete e;
        Check(offQuiet, "other lanes off: nothing between your hits");
        Check(onSound, "other lanes on: a distant ball and strike now and then");
    }
    {   // the queue: a flood of hits never crashes, extra ones are dropped and counted
        Engine *e = NewEngine(fs, 0);
        for (int i = 0; i < 5000; i++) e->Push(H(PIN_PIN, i % 10, 3.0f, 0.3f, (i + 1) % 10));
        Check(e->dropped.load() == 5000 - Engine::kQueue, "a flood of hits: the extra ones are dropped and counted");
        Run(e, 0.5f, L, R);
        bool fine = true; for (float v : L) fine &= v == v && fabsf(v) <= 1.0f;
        Check(fine && e->played.load() == (uint32_t)Engine::kQueue, "...and the queued ones play, within full scale");
        Run(e, 3.0f, L, R);
        Check(e->Awake() == 0, "...and everything goes quiet (bodies sleep) once the sound has died");
        delete e;
    }
    {   // changing pack while playing
        Engine *e = NewEngine(fs, 0); Scripted s[128]; int n = MakeStrike(s, 128, 11);
        std::vector<float> L2, R2;
        Run(e, 0.3f, L, R, s, n);
        Params p; p.preset = 2; e->SetParams(p);
        Run(e, 1.0f, L2, R2);
        bool fine = true; for (float v : L2) fine &= v == v && fabsf(v) <= 1.0f;
        Check(fine && e->P().id[0] == 'w', "a new pack mid-sound takes over cleanly");
        delete e;
    }
    {   // the ball into the pit and against the backstop: deep, short thuds (the game's ball_hits_table / _wall carry
        // 58-80% below 500 Hz with peaks at 80-270 Hz; a real pit cushion is a dull, heavy thump, not a boom)
        auto thud = [&](uint8_t kind, double *low, double *high, float *ring40) {
            Engine *e = NewEngine(fs, 1); Scripted s[1] = { { 0.0f, H(kind, -1, 7.0f, -1) } }; Run(e, 1.2f, L, R, s, 1); delete e;
            int o = Onset(L); Spec sp = Power(L, o, o + (int)(0.3f * fs), fs);
            *low = Share(sp, 60, 500); *high = Share(sp, 2000, 16000);
            float pk = 0; int at = o; for (int i = o; i < o + (int)(0.1f * fs); i++) if (fabsf(L[i]) > pk) { pk = fabsf(L[i]); at = i; }
            int k = at; for (int i = at; i < (int)L.size(); i++) if (fabsf(L[i]) > pk * 0.01f) k = i;   // last time above -40 dB
            *ring40 = (k - at) / fs;
        };
        double lowP, highP, lowB, highB; float rP, rB;
        thud(BALL_PIT, &lowP, &highP, &rP); thud(BALL_BACK, &lowB, &highB, &rB);
        printf("    (ball into the pit: below 500 Hz %.0f%%, above 2 kHz %.1f%%, to -40 dB %.2f s | backstop: %.0f%%, %.1f%%, %.2f s)\n",
               100 * lowP, 100 * highP, rP, 100 * lowB, 100 * highB, rB);
        Check(lowP > 0.6 && highP < 0.05 && lowB > 0.6 && highB < 0.05, "the ball into the pit and against the backstop: deep thuds");
        Check(rP > 0.05f && rP < 0.9f && rB > 0.05f && rB < 0.9f, "...short ones (gone well within a second; a cushion doesn't boom)");
    }
    {   // where a hit happened -> which sound, or none: positions from the iPhone's and the emulator's debug info
        // (metres from the head pin: down the lane, across, up)
        Check(Place(SURF_ROAD, true, 0.70f, 0.00f, 0.00f) == PIN_DECK, "a pin on the deck: the deck");
        Check(Place(SURF_ROAD, true, 1.40f, 0.10f, -0.20f) == PIN_PIT, "...below the deck's level: the pit");
        Check(Place(SURF_TABLE, true, 1.28f, 0.47f, -0.14f) == PIN_PIT, "the pit's floor: the pit");
        Check(Place(SURF_WALL, true, 0.80f, -0.60f, 0.10f) == PIN_WALL, "a wall beside the deck: a kickback");
        Check(Place(SURF_WALL, true, 2.23f, 0.77f, -0.19f) == PIN_BACK, "a wall behind the pit: the back");
        Check(Place(SURF_PIN, true, 0.50f, 0.10f, 0.25f) == PIN_PIN && Place(SURF_BALL, true, 0.30f, 0.0f, 0.1f) == BALL_PIN, "pins and the ball");
        Check(Place(SURF_PIN, true, 6.21f, -0.09f, -0.48f) < 0 && Place(SURF_PIN, true, 15.16f, -0.54f, -1.26f) < 0,
              "pins riding the pit's belt and elevator (6 and 15 m back): no sound");
        Check(Place(SURF_ROAD, true, 0.90f, 0.10f, 3.40f) < 0 && Place(SURF_WALL, true, 1.0f, 0.2f, 6.65f) < 0,
              "pins up in the pinsetter (3-7 m up): no sound");
        Check(Place(SURF_ROAD, true, 0.5f, 1.8f, 0.0f) < 0, "out past the lane's sides: no sound");
        Check(Place(SURF_ROAD, false, 15.0f, 0.0f, 6.0f) == PIN_DECK, "no layout yet: every hit plays (by its surface)");
    }
    {   // the menu's packs (src/PinSoundCfg.h): the game's own, Real pins (the game's recordings), Old wood lanes (made here)
        Check(BP_PINSOUND_PACKS == 2 && !strcmp(BP_PINSOUND_NAMES[0], "The game's own") && !strcmp(BP_PINSOUND_NAMES[1], "Real pins") &&
              !strcmp(BP_PINSOUND_NAMES[2], "Old wood lanes"), "the menu's packs: the game's own, Real pins, Old wood lanes");
        Check(!strcmp(kPresets[BPPinSoundEnginePreset(2)].name, "Old wood lanes") && !strcmp(kPresets[BPPinSoundEnginePreset(1)].name, "Bowling center"),
              "...Old wood lanes is the engine's own; Real pins' room and other lanes are Bowling center's");
        Check(BPPinSoundSynth(2) && !BPPinSoundSynth(1) && !BPPinSoundSynth(0), "...only Old wood lanes is made by the engine");
        int m[5] = { 0, 1, 2, 3, 4 };
        for (int &v : m) BPPinSoundMigrate(&v, 0);
        Check(m[0] == 0 && m[1] == 1 && m[2] == 1 && m[3] == 2 && m[4] == 1, "settings from before: TV, Bowling center and Close and dry become Real pins; Old wood lanes stays");
        int keep = 2; BPPinSoundMigrate(&keep, 2);
        Check(keep == 2, "...and settings saved since are left alone");
        int pk = 9; float v = NAN, r = 5, l = -1;
        BPPinSoundClamp(&pk, &v, &r, &l);
        int bp = 7; BPBallPitClamp(&bp);
        Check(bp == 2, "the ball-into-the-pit setting out of range comes back as BowlingPlus's");
        Check(pk == 1 && v == 1 && r == 2 && l == 1, "settings out of range (or NaN) come back sensible");
        pk = 0; v = 0.35f; r = 0; l = 2;
        BPPinSoundClamp(&pk, &v, &r, &l);
        Check(pk == 0 && v == 0.35f && r == 0 && l == 2, "...and ones in range stay as they are (the game's own: 0)");
    }
    printf("pin sound engine: %d/%d passed\n", sChecks - sBad, sChecks);
    return sBad ? 1 : 0;
}
