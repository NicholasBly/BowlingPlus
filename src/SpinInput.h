// Typed RPM for the Ball spin setting (plain C++, shared by both menus and tools/tests/spin).
// You type the rev rate a full-spin throw should have, "750" or "750 rpm", or a multiplier, "1.5x". The game's
// controls top out near 600 rpm (BF_SPIN_REF_RPM), so 750 is 1.25x and 300 is 0.5x. The multiplier is held to
// BF_MIN_SPIN..BF_MAX_SPIN (100 to 10,200 rpm).
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string>

#ifndef BF_MAX_SPIN
#define BF_MAX_SPIN 17.0f              // also in BFShared.h
#endif
#ifndef BF_MIN_SPIN
#define BF_MIN_SPIN (100.0f / 600.0f)  // also in BFShared.h: 100 rpm
#endif
#define BF_SPIN_REF_RPM 600            // the game's top spin from a swipe

// Reads what was typed; false (and *mult untouched) for anything that isn't a positive number.
inline bool BPSpinFromText(const char *text, float *mult) {
    if (!text) return false;
    std::string t;
    for (const char *p = text; *p; p++) if (!isspace((unsigned char)*p)) t += (char)tolower((unsigned char)*p);
    bool times = false;
    if (t.size() >= 3 && t.compare(t.size() - 3, 3, "rpm") == 0) t.resize(t.size() - 3);
    else if (!t.empty() && t.back() == 'x') { times = true; t.pop_back(); }
    if (t.empty()) return false;
    size_t comma = t.find(',');
    if (comma != std::string::npos) {
        // "1,000" is a thousands comma (an rpm), "2,5" a decimal comma
        bool thousands = !times && t.find(',', comma + 1) == std::string::npos && t.size() - comma - 1 == 3 && t.find('.') == std::string::npos;
        if (thousands) t.erase(comma, 1);
        else t[comma] = '.';
    }
    for (char c : t) if (!isdigit((unsigned char)c) && c != '.') return false;   // no signs, no nan / inf, no junk
    char *end = nullptr;
    double v = strtod(t.c_str(), &end);
    if (!end || *end || !(v > 0) || !isfinite(v)) return false;
    double m = times ? v : v / BF_SPIN_REF_RPM;
    *mult = (float)fmin(fmax(m, (double)BF_MIN_SPIN), (double)BF_MAX_SPIN);
    return true;
}

// The rpm a full-spin throw gets with this multiplier.
inline int BPSpinRpm(float mult) { return (int)lroundf(BF_SPIN_REF_RPM * mult); }

// The label next to the slider: "1x", "2.0x (600 -> 1200)" on a 0.5 step, "1.25x (600 -> 750)" between steps.
inline std::string BPSpinLabel(float mult) {
    if (fabsf(mult - 1.0f) < 0.005f) return "1x";
    bool step = fabsf(mult * 2 - roundf(mult * 2)) < 0.001f;
    char b[64];
    snprintf(b, sizeof(b), step ? "%.1fx (%d \xE2\x86\x92 %d)" : "%.2fx (%d \xE2\x86\x92 %d)", mult, BF_SPIN_REF_RPM, BPSpinRpm(mult));
    return b;
}
