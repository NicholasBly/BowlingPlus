// The phone's own audio output for BowlingPlus's pin sounds (Android, 1.8.2): an AAudio stream (Android 8 and up,
// opened through dlopen so nothing changes on older phones, which keep the game's own pin sounds) whose callback
// asks the shared engine (BFPinSoundsRender, src/shared/PinSounds.inc) for sound on the audio thread. A disconnect
// (headphones in or out) closes it; the game's tick opens it again (BFAudioOutStart, at most every 2 s).
#include "BFShared.h"
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <atomic>

typedef void AAStreamBuilder;
typedef void AAStream;
typedef int32_t (*AADataCb)(AAStream *, void *user, void *data, int32_t frames);
typedef void (*AAErrorCb)(AAStream *, void *user, int32_t error);
static struct {
    int32_t (*createBuilder)(AAStreamBuilder **);
    void (*setFormat)(AAStreamBuilder *, int32_t);
    void (*setChannels)(AAStreamBuilder *, int32_t);
    void (*setPerformance)(AAStreamBuilder *, int32_t);
    void (*setSharing)(AAStreamBuilder *, int32_t);
    void (*setUsage)(AAStreamBuilder *, int32_t);           // Android 9+ (optional)
    void (*setDataCb)(AAStreamBuilder *, AADataCb, void *);
    void (*setErrorCb)(AAStreamBuilder *, AAErrorCb, void *);
    int32_t (*open)(AAStreamBuilder *, AAStream **);
    int32_t (*deleteBuilder)(AAStreamBuilder *);
    int32_t (*start)(AAStream *);
    int32_t (*pause)(AAStream *);
    int32_t (*close)(AAStream *);
    int32_t (*rate)(AAStream *);
    int32_t (*state)(AAStream *);
} A;
enum { AA_FORMAT_FLOAT = 2, AA_PERF_LOW_LATENCY = 12, AA_SHARING_SHARED = 1, AA_USAGE_GAME = 14, AA_STATE_STARTED = 4, AA_STATE_STARTING = 3 };

static int sLoaded = 0;                 // 0 not tried, 1 ok, -1 no AAudio
static AAStream *sStream = nullptr;
static std::atomic<bool> sLost{false};
static int sRate = 0, sStarts = 0, sFails = 0, sStops = 0, sLosts = 0;
static std::atomic<int> sCallbacks{0};
static double sTryAt = -10;
static float sL[1024], sR[1024];

static bool Load() {
    if (sLoaded) return sLoaded > 0;
    void *h = dlopen("libaaudio.so", RTLD_NOW);
    sLoaded = -1;
    if (!h) return false;
#define AA(f, n) *(void **)&A.f = dlsym(h, n)
    AA(createBuilder, "AAudio_createStreamBuilder"); AA(setFormat, "AAudioStreamBuilder_setFormat");
    AA(setChannels, "AAudioStreamBuilder_setChannelCount"); AA(setPerformance, "AAudioStreamBuilder_setPerformanceMode");
    AA(setSharing, "AAudioStreamBuilder_setSharingMode"); AA(setUsage, "AAudioStreamBuilder_setUsage");
    AA(setDataCb, "AAudioStreamBuilder_setDataCallback"); AA(setErrorCb, "AAudioStreamBuilder_setErrorCallback");
    AA(open, "AAudioStreamBuilder_openStream"); AA(deleteBuilder, "AAudioStreamBuilder_delete");
    AA(start, "AAudioStream_requestStart"); AA(pause, "AAudioStream_requestPause"); AA(close, "AAudioStream_close");
    AA(rate, "AAudioStream_getSampleRate"); AA(state, "AAudioStream_getState");
#undef AA
    if (!A.createBuilder || !A.setFormat || !A.setChannels || !A.setDataCb || !A.open || !A.deleteBuilder || !A.start || !A.close || !A.rate || !A.state) return false;
    sLoaded = 1;
    return true;
}

static int32_t OnData(AAStream *, void *, void *data, int32_t frames) {
    sCallbacks++;
    float *out = (float *)data;
    int rate = sRate;
    for (int32_t done = 0; done < frames;) {
        int n = frames - done > 1024 ? 1024 : frames - done;
        BFPinSoundsRender(sL, sR, n, rate);
        for (int i = 0; i < n; i++) { out[2 * (done + i)] = sL[i]; out[2 * (done + i) + 1] = sR[i]; }
        done += n;
    }
    return 0;   // continue
}

static void OnError(AAStream *, void *, int32_t) { sLost = true; }   // (closed from the game thread, not from here)

void BFAudioOutStart(void) {
    if (sLost.exchange(false) && sStream) { A.close(sStream); sStream = nullptr; sLosts++; }
    if (sStream && A.state(sStream) == AA_STATE_STARTED) return;
    double now = BFNow();
    if (now - sTryAt < 2) return;
    sTryAt = now;
    if (!Load()) return;
    if (!sStream) {
        AAStreamBuilder *b = nullptr;
        if (A.createBuilder(&b) != 0 || !b) { sFails++; return; }
        A.setFormat(b, AA_FORMAT_FLOAT);
        A.setChannels(b, 2);
        if (A.setPerformance) A.setPerformance(b, AA_PERF_LOW_LATENCY);
        if (A.setSharing) A.setSharing(b, AA_SHARING_SHARED);
        if (A.setUsage) A.setUsage(b, AA_USAGE_GAME);
        A.setDataCb(b, OnData, nullptr);
        if (A.setErrorCb) A.setErrorCb(b, OnError, nullptr);
        int32_t r = A.open(b, &sStream);
        A.deleteBuilder(b);
        if (r != 0 || !sStream) { sStream = nullptr; sFails++; if (sFails <= 3) BFLog("pin sounds: audio out didn't open (AAudio %d)", r); return; }
        sRate = A.rate(sStream);
    }
    int s = A.state(sStream);
    if (s == AA_STATE_STARTED || s == AA_STATE_STARTING) return;
    if (A.start(sStream) == 0) { sStarts++; if (sStarts == 1) BFLog("pin sounds: audio out started (%d Hz)", sRate); }
    else sFails++;
}

void BFAudioOutStop(void) {
    if (sStream && A.pause && A.state(sStream) == AA_STATE_STARTED) { A.pause(sStream); sStops++; }
}

bool BFAudioOutRunning(void) { return sStream && sLoaded > 0 && A.state(sStream) == AA_STATE_STARTED; }

Str BFAudioOutLine(void) {
    return Fmt("audio out: %s %d Hz, started %d, stopped %d, lost %d, failed %d, callbacks %d",
               sLoaded < 0 ? "no AAudio (Android 7 or older: the game's own pin sounds)" : BFAudioOutRunning() ? "running" : sStream ? "idle" : "none",
               sRate, sStarts, sStops, sLosts, sFails, sCallbacks.load());
}
