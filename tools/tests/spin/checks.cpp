// Typed RPM (tools/tests/spin/run.py): src/SpinInput.h, the one parser and label both menus use.
#include "SpinInput.h"
#include <cmath>
#include <cstdio>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}
static bool Near(float a, float b) { return fabsf(a - b) < 1e-4f; }
static bool Parses(const char *t, float want) { float m = -1; return BPSpinFromText(t, &m) && Near(m, want); }
static bool Rejects(const char *t) { float m = 123; return !BPSpinFromText(t, &m) && m == 123; }

int main() {
    printf("rpm_input_basic:\n");
    Check(Parses("750", 1.25f), "\"750\" -> 1.25x (750 rpm for a full-spin throw)");
    Check(Parses("300 rpm", 0.5f), "\"300 rpm\" -> 0.5x");
    Check(Parses(" 450RPM ", 0.75f), "\" 450RPM \" -> 0.75x (case and spaces ignored)");
    Check(Parses("2x", 2.0f), "\"2x\" -> 2x (a multiplier)");
    Check(Parses("2,5x", 2.5f), "\"2,5x\" -> 2.5x (decimal comma)");
    Check(Parses("1.75 X", 1.75f), "\"1.75 X\" -> 1.75x");
    Check(Parses("1,000", 1000.0f / 600.0f), "\"1,000\" -> 1000 rpm (thousands comma)");
    Check(Parses("600", 1.0f), "\"600\" -> 1x");
    printf("rpm_input_garbage:\n");
    Check(Rejects(""), "empty: ignored");
    Check(Rejects("   "), "spaces: ignored");
    Check(Rejects("abc"), "text: ignored");
    Check(Rejects("0"), "0: ignored");
    Check(Rejects("-300"), "negative: ignored");
    Check(Rejects("12abc"), "trailing junk: ignored");
    Check(Rejects("nan"), "nan: ignored");
    Check(Rejects("inf"), "inf: ignored");
    Check(Rejects(nullptr), "no text at all: ignored");
    Check(Parses("99999", BF_MAX_SPIN), "99999 -> the top (BF_MAX_SPIN)");
    Check(Parses("50", BF_MIN_SPIN), "50 -> the bottom (BF_MIN_SPIN, 100 rpm)");
    Check(Parses("100x", BF_MAX_SPIN), "100x -> the top");
    printf("labels:\n");
    Check(BPSpinRpm(1.25f) == 750, "1.25x is 750 rpm");
    Check(BPSpinLabel(1.0f) == "1x", "1x label");
    Check(BPSpinLabel(2.0f) == "2.0x (600 \xE2\x86\x92 1200)", "a slider step keeps one decimal");
    Check(BPSpinLabel(1.25f) == "1.25x (600 \xE2\x86\x92 750)", "a typed value shows two decimals");
    Check(BPSpinLabel(0.5f) == "0.5x (600 \xE2\x86\x92 300)", "under 1x");
    printf("typed rpm: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
