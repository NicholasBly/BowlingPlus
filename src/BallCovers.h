// Ball types for realistic oil: reactive, urethane or plastic (polyester), from each ball's real counterpart (plain
// C++, shared by iOS, Android and tools/tests/balls). The game has no cover field (a ball has power, hook, length,
// RPM and condition), and its balls are Storm, Roto Grip and 900 Global products, so the type comes from the
// makers' spec sheets: tools/dev/balls/BALL_TYPES.md lists the sources, and tools/dev/balls/list_balls.py checks
// the game's whole ball list against this file.
//
// Most of those balls are reactive resin; only a few lines are urethane or plastic, so: a table of product lines
// (the longest match wins, so "Honey Badger Urethane" beats "Honey Badger"), then words only one kind uses, then
// reactive. Names are matched as whole words, case and punctuation ignored ("PITCH-BLACK" is "pitch black").
// Traps found in the research: "UC" in Roto Grip names means Ultimate Concept (Rubicon UC2 is pearl reactive, UC3
// is urethane); Storm's Mix is urethane (U1S); "Match Up" is Storm's reactive line; "Icon" isn't "Ice".
#pragma once
#include <ctype.h>
#include <string.h>
#include <string>

enum { BP_REACTIVE = 0, BP_URETHANE = 1, BP_PLASTIC = 2 };              // the same values as ow::Cover (OilWear.h)
enum { BP_HOW_TABLE = 0, BP_HOW_KEYWORD = 1, BP_HOW_DEFAULT = 2 };      // how the type was decided

struct BPCoverLine { const char *phrase; int cover; };

// Product lines, as whole words. Sources: tools/dev/balls/BALL_TYPES.md.
static const BPCoverLine kBPCoverLines[] = {
    // urethane
    { "pitch black", BP_URETHANE }, { "pitch purple", BP_URETHANE }, { "pitch blue", BP_URETHANE },
    { "fast pitch", BP_URETHANE }, { "fever pitch", BP_URETHANE },               // Storm Thunder line urethanes
    { "mix", BP_URETHANE },                                                    // Storm Mix: U1S urethane
    { "rubicon uc3", BP_URETHANE },                                            // Roto Grip Tour-ethane pearl
    { "bullseye", BP_URETHANE },                                               // Roto Grip Trusty Pearl Urethane
    { "honey badger urethane", BP_URETHANE },                                  // 900 Global S20 urethane
    { "zen u", BP_URETHANE }, { "78/u", BP_URETHANE }, { "78u", BP_URETHANE },  // 900 Global Zen U, Storm IQ Tour 78/U
    { "purple pearl urethane", BP_URETHANE }, { "purple hammer", BP_URETHANE }, { "black widow urethane", BP_URETHANE },
    // plastic (polyester)
    { "ice storm", BP_PLASTIC }, { "storm ice", BP_PLASTIC }, { "clear storm", BP_PLASTIC }, { "polar ice", BP_PLASTIC },
    { "honey badger yellow poly", BP_PLASTIC }, { "onyx", BP_PLASTIC },          // 900 Global polyester spare balls
    { "spare tire", BP_PLASTIC }, { "squad rg", BP_PLASTIC }, { "clear poly", BP_PLASTIC }, { "retro rg spare", BP_PLASTIC },
    { "viz a ball", BP_PLASTIC }, { "house ball", BP_PLASTIC },
    // reactive lines whose names could look like the others
    { "rubicon uc2", BP_REACTIVE }, { "rubicon", BP_REACTIVE }, { "honey badger", BP_REACTIVE },
    { "match up", BP_REACTIVE }, { "matchup", BP_REACTIVE }, { "tropical surge", BP_REACTIVE }, { "tropical storm", BP_REACTIVE },
    { "tropical breeze", BP_REACTIVE },
};

// Words that only one kind uses (after the table).
static const BPCoverLine kBPCoverWords[] = {
    { "urethane", BP_URETHANE }, { "pitch", BP_URETHANE },
    { "polyester", BP_PLASTIC }, { "poly", BP_PLASTIC }, { "plastic", BP_PLASTIC }, { "clear", BP_PLASTIC },
    { "ice", BP_PLASTIC }, { "spare", BP_PLASTIC },
};

// " pitch black " for "PITCH-BLACK": lower case, anything but letters, digits and '/' is a space, padded.
inline std::string BPBallKey(const char *name) {
    std::string k = " ";
    for (const char *p = name; p && *p; p++) {
        unsigned char c = (unsigned char)*p;
        char o = (isalnum(c) || c == '/') ? (char)tolower(c) : ' ';
        if (o == ' ' && k.back() == ' ') continue;
        k += o;
    }
    if (k.back() != ' ') k += ' ';
    return k;
}

// The cover for a ball name (BP_REACTIVE / BP_URETHANE / BP_PLASTIC); *how says why (BP_HOW_*).
inline int BPBallCover(const char *name, int *how) {
    std::string k = BPBallKey(name);
    int best = -1;
    size_t bestLen = 0;
    for (const BPCoverLine &l : kBPCoverLines) {
        std::string ph = std::string(" ") + l.phrase + " ";
        if (ph.size() > bestLen && k.find(ph) != std::string::npos) { best = l.cover; bestLen = ph.size(); }
    }
    if (best >= 0) { if (how) *how = BP_HOW_TABLE; return best; }
    for (const BPCoverLine &w : kBPCoverWords)
        if (k.find(std::string(" ") + w.phrase + " ") != std::string::npos) { if (how) *how = BP_HOW_KEYWORD; return w.cover; }
    if (how) *how = BP_HOW_DEFAULT;
    return BP_REACTIVE;
}

inline const char *BPCoverName(int cover) {
    return cover == BP_URETHANE ? "urethane" : cover == BP_PLASTIC ? "plastic" : "reactive";
}
inline const char *BPCoverHow(int how) {
    return how == BP_HOW_TABLE ? "from its spec sheet" : how == BP_HOW_KEYWORD ? "from its name" : "not listed: reactive";
}
