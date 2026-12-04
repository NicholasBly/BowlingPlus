// The pin sound settings' limits (1.8.2), shared by both platforms' settings code (Engine.mm / Engine.cpp).
#pragma once
#include <math.h>

static const int BP_PINSOUND_PACKS = 4;   // src/PinAudio.h kPresets (0 = the game's own)
// The menu's names: 0 the game's own, then kPresets' names in order (tools/tests/pinaudio checks they match)
static const char *const BP_PINSOUND_NAMES[BP_PINSOUND_PACKS + 1] = { "The game's own", "TV broadcast", "Bowling center", "Old wood lanes", "Close and dry" };
static inline void BPPinSoundClamp(int *pack, float *vol, float *room, float *lanes) {
    if (*pack < 0 || *pack > BP_PINSOUND_PACKS) *pack = 1;
    *vol = !(*vol >= 0) ? 1 : *vol > 1.5f ? 1.5f : *vol;          // (NaN: back to 1)
    *room = !(*room >= 0) ? 1 : *room > 2 ? 2 : *room;
    *lanes = !(*lanes >= 0) ? 1 : *lanes > 2 ? 2 : *lanes;
}
