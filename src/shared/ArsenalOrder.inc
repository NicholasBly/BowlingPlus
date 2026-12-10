// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Arsenal order (1.7.5): the Arsenal list sorted by a ball stat.
static void ArsNameC(void *item, char *buf, size_t size) {   // (for the shared Arsenal order block below)
    Str n = ItemName(item);
    snprintf(buf, size, "%s", n.c_str());
}
// ---- Arsenal order (1.7.5) ----
// ArsenalBallManager._ballsData holds the player's balls (mdl_Item_Ball). Their stats are plain fields: power (and
// extraPower from upgrades), hook, lenght (sic), RPM, conditionCurrent. BowlingPlus sorts that list in place, after
// the search filter and the same way the filter edits it, so the game's own scroll view shows the new order each time
// the Arsenal builds its list. ArsNameC (just above) gives a ball's name.
enum { ARS_GAME = 0, ARS_NAME, ARS_POWER, ARS_HOOK, ARS_LENGTH, ARS_RPM, ARS_COND, ARS_KEYS };
static const char *const kArsKeyName[ARS_KEYS] = { "the game's order", "name", "power", "hook", "length", "RPM", "condition" };
static Il2CppClass *sArsItemClass = nullptr;
static int sArsOff[6] = { -1, -1, -1, -1, -1, -1 };   // power, extraPower, hook, lenght, RPM, conditionCurrent
static int sArsKind[6] = { 0, 0, 0, 0, 0, 0 };        // 1 float, 2 int

static void ArsResolve(void *it) {
    Il2CppClass *k = ClassOf(it);
    if (k == sArsItemClass) return;
    static const char *const names[6] = { "power", "extraPower", "hook", "lenght", "RPM", "conditionCurrent" };
    for (int i = 0; i < 6; i++) {
        char tn[64];
        sArsOff[i] = -1;
        sArsKind[i] = 0;
        if (!FieldTypeName(k, names[i], tn, sizeof(tn))) continue;
        if (!strcmp(tn, "System.Single")) sArsKind[i] = 1;
        else if (!strcmp(tn, "System.Int32")) sArsKind[i] = 2;
        else continue;
        sArsOff[i] = FieldOffset(k, names[i]);
    }
    sArsItemClass = k;
}

static float ArsField(void *it, int i) {
    if (sArsOff[i] < 0) return 0;
    return sArsKind[i] == 1 ? At<float>(it, sArsOff[i]) : (float)At<int>(it, sArsOff[i]);
}

static float ArsValue(void *it, int key) {
    ArsResolve(it);
    switch (key) {
        case ARS_POWER: return ArsField(it, 0) + ArsField(it, 1);
        case ARS_HOOK: return ArsField(it, 2);
        case ARS_LENGTH: return ArsField(it, 3);
        case ARS_RPM: return ArsField(it, 4);
        case ARS_COND: return ArsField(it, 5);
    }
    return 0;
}

#include <algorithm>

static int ArsSortWanted() {                      // key | 0x100 for high to low (Z to A); 0 = the game's order
    int k = gBF.arsSort;
    if (k <= ARS_GAME || k >= ARS_KEYS) return 0;
    return k | (gBF.arsDesc ? 0x100 : 0);
}

static void ArsSortItems(void **items, int n, int sort) {
    int key = sort & 0xff;
    bool desc = (sort & 0x100) != 0;
    if (key <= ARS_GAME || key >= ARS_KEYS || n < 2) return;
    struct E { void *it; float v; std::string name; };
    std::vector<E> e((size_t)n);
    for (int i = 0; i < n; i++) {
        e[i].it = items[i];
        e[i].v = 0;
        if (!items[i]) continue;
        if (key == ARS_NAME) {
            char b[160];
            ArsNameC(items[i], b, sizeof(b));
            for (char *c = b; *c; c++) *c = (char)tolower((unsigned char)*c);
            e[i].name = b;
        } else e[i].v = ArsValue(items[i], key);
    }
    std::stable_sort(e.begin(), e.end(), [&](const E &a, const E &b) {
        if (!a.it || !b.it) return a.it != nullptr && b.it == nullptr;     // empty slots last
        int c = key == ARS_NAME ? a.name.compare(b.name) : (a.v < b.v ? -1 : a.v > b.v ? 1 : 0);
        return desc ? c > 0 : c < 0;
    });
    for (int i = 0; i < n; i++) items[i] = e[i].it;
}

static void ArsSortDebug(char *buf, size_t size) {
    snprintf(buf, size, "arsenal order: %s%s (fields %d/%d/%d/%d/%d/%d)", kArsKeyName[gBF.arsSort > 0 && gBF.arsSort < ARS_KEYS ? gBF.arsSort : 0],
             gBF.arsSort > 0 && gBF.arsSort < ARS_KEYS ? (gBF.arsDesc ? ", high to low" : ", low to high") : "",
             sArsOff[0], sArsOff[1], sArsOff[2], sArsOff[3], sArsOff[4], sArsOff[5]);
}

// ---------------------------------------------------------------------------
