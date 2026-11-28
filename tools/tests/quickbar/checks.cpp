// The Quick bar (tools/tests/quickbar/run.py): src/QuickBar.h, which both platforms ask which buttons to show.
#include "QuickBar.h"
#include <cstdio>
#include <cstring>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

int main() {
    Check(BP_QB_DEFAULT == (BP_QB_LOFT | BP_QB_STATS | BP_QB_BACKUP | BP_QB_REOIL | BP_QB_WIPE), "qb_default: Loft, Stats, Backup, Re-oil and Wipe (Pick pins off)");
    Check(BPQuickShown(BP_QB_DEFAULT, true) == BP_QB_DEFAULT, "with Realistic oil on, every chosen button shows");
    Check(BPQuickShown(BP_QB_DEFAULT, false) == (BP_QB_DEFAULT & ~BP_QB_WIPE), "qb_wipe_needs_oil: Wipe hides while Realistic oil is off");
    Check(BPQuickShown(0, true) == 0, "qb_nothing_to_show: nothing chosen, no bar");
    Check(BPQuickShown(BP_QB_WIPE, false) == 0, "qb_nothing_to_show: only Wipe, Realistic oil off: no bar");
    Check(BPQuickShown(0xFFC0 | BP_QB_LOFT, false) == BP_QB_LOFT, "qb_unknown_bits: bits from a newer version are ignored");
    Check(BPQuickShown(-1, true) == BP_QB_ALL, "everything chosen: all six");
    Check(BPQuickShown(BP_QB_PINS | BP_QB_REOIL, false) == (BP_QB_PINS | BP_QB_REOIL), "Pick pins and Re-oil don't need Realistic oil");
    bool names = true;
    for (int b = 1; b <= BP_QB_PINS; b <<= 1) names &= BPQuickName(b) && strlen(BPQuickName(b)) > 0;
    Check(names && !strcmp(BPQuickName(BP_QB_REOIL), "Re-oil now") && BPQuickName(128) == nullptr, "every button has a name, unknown ones none");
    printf("quick bar: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
