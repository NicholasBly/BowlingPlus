// The Quick bar (plain C++, shared by iOS, Android and tools/tests/quickbar): the panel on the right edge while you
// hold the ball in Practice (it was the LOFT panel up to 1.7.7). Its buttons are chosen in the menu (gBF.quickItems,
// a bitmask), only things that make sense just before a throw. This decides which of them show right now and names
// them; src/OilUI.mm (BFLoftHud) and android/java/com/bowlingplus/OilTab.java draw them.
#pragma once
#include <stddef.h>

enum {
    BP_QB_LOFT = 1,     // the LOFT slider
    BP_QB_STATS = 2,    // ball stats on / off
    BP_QB_BACKUP = 4,   // the game's left / right hand (was backup ball; the bit kept for saved settings)
    BP_QB_REOIL = 8,    // fresh oil now (realistic oil, Don't re-oil)
    BP_QB_WIPE = 16,    // wipe the ball in your hand (realistic oil)
    BP_QB_PINS = 32,    // pick pins for this shot
    BP_QB_ALL = 63,
    BP_QB_DEFAULT = BP_QB_LOFT | BP_QB_STATS | BP_QB_BACKUP | BP_QB_REOIL | BP_QB_WIPE,
};

// The chosen buttons that can show now: unknown bits dropped, Wipe only while Realistic oil is on (there's no oil on
// the ball without it). 0: no bar at all.
inline int BPQuickShown(int chosen, bool oilReal) {
    int m = chosen & BP_QB_ALL;
    if (!oilReal) m &= ~BP_QB_WIPE;
    return m;
}

// The name of one button (for the menu); nullptr for an unknown one.
inline const char *BPQuickName(int bit) {
    switch (bit) {
    case BP_QB_LOFT: return "Loft slider";
    case BP_QB_STATS: return "Ball stats";
    case BP_QB_BACKUP: return "Left / right hand";
    case BP_QB_REOIL: return "Re-oil now";
    case BP_QB_WIPE: return "Wipe ball";
    case BP_QB_PINS: return "Pick pins";
    default: return nullptr;
    }
}
