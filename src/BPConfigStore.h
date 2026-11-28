// Where BowlingPlus's settings are loaded from, and when they may be saved (plain C++, shared by iOS, Android
// and tools/tests/config). The one rule: settings that exist are never saved over before they've been read.
//
// Candidates, in order: the settings file (config.json), its backup (config.bak.json, the last file that loaded
// fine), and the old store (iOS: the NSUserDefaults key used up to 1.7.6; Android: none). Each one is missing,
// unreadable (it's there but can't be read, e.g. the phone's data is still locked), bad (it doesn't parse) or
// good. The first good one wins. If none is good but one is unreadable, nothing is loaded and nothing may be
// saved (the settings are there, just not readable yet). If all are missing or bad, it's a first launch (or the
// settings are lost anyway): the defaults load and saving is allowed.
#pragma once
#include <stdio.h>
#include <string>

enum { BPCFG_MISSING = 0, BPCFG_UNREADABLE = 1, BPCFG_BAD = 2, BPCFG_GOOD = 3 };   // what a candidate is
enum { BPCFG_NONE = 0, BPCFG_FILE = 1, BPCFG_BACKUP = 2, BPCFG_OLD = 3 };          // where the settings came from

struct BPCfgState {
    bool loaded = false;   // a load finished: saving is allowed
    int source = BPCFG_NONE;
    int keys = 0;          // keys in what was loaded
    int saves = 0;         // saves written this launch
    int early = 0;         // saves refused because nothing was loaded yet
    int writeFails = 0;    // saves that couldn't be written
    bool locked = false;   // the last load found settings it couldn't read
};

// Which candidate to load (BPCFG_*), and whether that counts as loaded (saving allowed).
inline int BPCfgPick(int file, int backup, int old, bool *loaded) {
    const int c[3] = { file, backup, old };
    for (int i = 0; i < 3; i++)
        if (c[i] == BPCFG_GOOD) { *loaded = true; return BPCFG_FILE + i; }
    for (int i = 0; i < 3; i++)
        if (c[i] == BPCFG_UNREADABLE) { *loaded = false; return BPCFG_NONE; }
    *loaded = true;
    return BPCFG_NONE;
}

// Called at the top of every save: false (and counted) until a load has finished.
inline bool BPCfgMaySave(BPCfgState &s) {
    if (s.loaded) return true;
    s.early++;
    return false;
}

// The "settings:" line for Copy debug info.
inline std::string BPCfgLine(const BPCfgState &s, bool active, bool dataLocked) {
    static const char *const kFrom[4] = { "none (first launch or defaults)", "file", "backup", "old store" };
    char b[256];
    snprintf(b, sizeof(b), "settings: %s, from %s, keys %d, saves %d, refused early %d, write fails %d, launch %s, data locked %d",
             s.loaded ? "loaded" : (s.locked ? "NOT loaded (couldn't read them)" : "not loaded yet"),
             kFrom[s.source >= 0 && s.source < 4 ? s.source : 0], s.keys, s.saves, s.early, s.writeFails,
             active ? "active" : "background", dataLocked ? 1 : 0);
    return b;
}
