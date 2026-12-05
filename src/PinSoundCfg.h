// The pin sound settings (1.8.2): the packs, their limits and the menu's names, shared by both platforms' settings code
// (Engine.mm / Engine.cpp), menus and the game side (src/shared/PinSounds.inc). Checked by tools/tests/pinaudio.
#pragma once
#include <math.h>

// The packs: 0 the game's own (as it always was); 1 Real pins: the game's own recordings, plus every hit the game used
// to drop (it plays a clip only if that one isn't already playing), each at the strength of the hit; 2 Old wood lanes:
// made by BowlingPlus's engine (src/PinAudio.h). Real pins keeps the engine for other lanes in the distance and the
// ball's thud into the pit, with Bowling center's room.
enum { BP_PACK_GAME = 0, BP_PACK_REAL = 1, BP_PACK_WOOD = 2 };
static const int BP_PINSOUND_PACKS = 2;
static const char *const BP_PINSOUND_NAMES[BP_PINSOUND_PACKS + 1] = { "The game's own", "Real pins", "Old wood lanes" };
static inline int BPPinSoundEnginePreset(int pack) { return pack == BP_PACK_WOOD ? 2 : 1; }   // src/PinAudio.h kPresets
static inline bool BPPinSoundSynth(int pack) { return pack == BP_PACK_WOOD; }                 // pins made by the engine

// Saved with the settings as "pinSoundV". Before 2 (the first 1.8.2 test builds) the packs were 1 TV broadcast,
// 2 Bowling center, 3 Old wood lanes, 4 Close and dry, all made by the engine: Old wood lanes stays, the rest become
// Real pins.
static const int BP_PINSOUND_VERSION = 2;
static inline void BPPinSoundMigrate(int *pack, int version) {
    if (version >= 2) return;
    if (*pack == 3) *pack = BP_PACK_WOOD;
    else if (*pack >= 1) *pack = BP_PACK_REAL;
}

static inline void BPPinSoundClamp(int *pack, float *vol, float *room, float *lanes) {
    if (*pack < 0 || *pack > BP_PINSOUND_PACKS) *pack = BP_PACK_REAL;
    *vol = !(*vol >= 0) ? 1 : *vol > 1.5f ? 1.5f : *vol;          // (NaN: back to 1)
    *room = !(*room >= 0) ? 1 : *room > 2 ? 2 : *room;
    *lanes = !(*lanes >= 0) ? 1 : *lanes > 2 ? 2 : *lanes;
}

// The ball into the pit (the game's sound when the ball drops off the back of the deck into the pit and hits the
// backstop: BallSoundManager.ball_hit_table / ball_hit_wall): 0 the game's, 1 off, 2 BowlingPlus's (a deep thud,
// src/PinAudio.h BALL_PIT / BALL_BACK; needs a pack on and the phone's audio).
enum { BP_BALLPIT_GAME = 0, BP_BALLPIT_OFF = 1, BP_BALLPIT_OURS = 2 };
static const char *const BP_BALLPIT_NAMES[3] = { "The game's", "Off", "BowlingPlus's" };
static inline void BPBallPitClamp(int *v) { if (*v < 0 || *v > 2) *v = BP_BALLPIT_OURS; }
