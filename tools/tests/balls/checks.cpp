// Ball types (tools/tests/balls/run.py): src/BallCovers.h, the table and rules that give every ball in the game its
// cover from its real counterpart's spec sheet (tools/dev/balls/BALL_TYPES.md has the sources).
#include "BallCovers.h"
#include <cstdio>

static int gChecks = 0, gBad = 0;
static void Is(const char *name, int want, const char *why = "") {
    int how = -1, got = BPBallCover(name, &how);
    gChecks++;
    bool ok = got == want;
    if (!ok) gBad++;
    static const char *k[3] = { "reactive", "urethane", "plastic" };
    printf("  %s %-32s -> %-8s %s\n", ok ? "ok  " : "FAIL", name, got >= 0 && got < 3 ? k[got] : "?", why);
}

int main() {
    printf("urethane:\n");
    Is("Pitch Black", BP_URETHANE); Is("Pitch Purple", BP_URETHANE); Is("Pitch Blue", BP_URETHANE);
    Is("Fast Pitch", BP_URETHANE); Is("Fever Pitch", BP_URETHANE);
    Is("Storm Mix", BP_URETHANE, "(U1S urethane)"); Is("Mix Blackout", BP_URETHANE); Is("MIX Purple/Jade/Steel", BP_URETHANE);
    Is("Rubicon UC3", BP_URETHANE, "(Tour-ethane)"); Is("Honey Badger Urethane", BP_URETHANE); Is("IQ Tour 78/U", BP_URETHANE);
    Is("Zen U", BP_URETHANE); Is("Purple Pearl Urethane", BP_URETHANE); Is("Bullseye", BP_URETHANE, "(Roto Grip Trusty Pearl Urethane)");
    printf("plastic:\n");
    Is("Ice Storm", BP_PLASTIC); Is("Storm Ice Teal/Silver/Graphite", BP_PLASTIC); Is("Clear Storm", BP_PLASTIC);
    Is("Polar Ice", BP_PLASTIC); Is("Honey Badger Yellow Poly", BP_PLASTIC); Is("Onyx Clear", BP_PLASTIC);
    Is("Onyx Polyester", BP_PLASTIC); Is("Spare Tire", BP_PLASTIC); Is("Squad RG Clear Polyester", BP_PLASTIC);
    Is("RG Clear Poly", BP_PLASTIC); Is("House Ball", BP_PLASTIC); Is("Spare ball", BP_PLASTIC);
    printf("reactive:\n");
    Is("Rubicon UC2", BP_REACTIVE, "(eTrax pearl: UC is Ultimate Concept, not urethane)");
    Is("Honey Badger", BP_REACTIVE); Is("Match Up Pearl", BP_REACTIVE); Is("Match Up BP", BP_REACTIVE, "(Reactor Pearl Reactive)");
    Is("Tropical Surge", BP_REACTIVE); Is("Phaze II", BP_REACTIVE); Is("Hy-Road", BP_REACTIVE); Is("IQ Tour", BP_REACTIVE);
    Is("Icon", BP_REACTIVE, "(\"ice\" only as a whole word)"); Is("Iceman Pro", BP_REACTIVE); Is("Trend 2", BP_REACTIVE);
    Is("Mixer", BP_REACTIVE, "(\"mix\" only as a whole word)"); Is("Hustle INK", BP_REACTIVE); Is("Polaris", BP_REACTIVE, "(\"polar ice\" needs both words)");
    printf("names written differently:\n");
    Is("PITCH-BLACK", BP_URETHANE); Is("  ice  storm ", BP_PLASTIC); Is("Match-Up BP", BP_REACTIVE);
    int how = -1;
    BPBallCover("Pitch Black", &how);
    gChecks++; if (how != BP_HOW_TABLE) gBad++; printf("  %s a listed ball says it came from the table\n", how == BP_HOW_TABLE ? "ok  " : "FAIL");
    BPBallCover("Some New Ball 2030", &how);
    gChecks++; if (how != BP_HOW_DEFAULT) gBad++; printf("  %s an unknown ball is reactive by default, and says so\n", how == BP_HOW_DEFAULT ? "ok  " : "FAIL");
    BPBallCover(nullptr, &how);
    gChecks++; if (how != BP_HOW_DEFAULT) gBad++; printf("  %s no name: reactive by default\n", how == BP_HOW_DEFAULT ? "ok  " : "FAIL");
    printf("ball types: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
