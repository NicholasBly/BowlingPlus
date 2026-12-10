// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Arsenal search: only the balls whose name matches, in the game's own Arsenal list.
// Arsenal search
// The Arsenal list draws from ArsenalBallManager._ballsData (a List of your balls).
// We keep only the matching balls in that list and tell the scroll view to reload.
// InitScrollData() puts the full list back.
// ---------------------------------------------------------------------------
static Str sQuery, sAppliedQuery;   // "" = none
static Ref sArsenal;
static void *sFilteredList = nullptr;
static int sFilteredVersion = 0, sShown = -1, sTotal = -1;
static bool sArsenalDirty = false;

void BFSetArsenalQuery(const Str &q) {
    sQuery = StrTrim(q);
    sArsenalDirty = true;
}

// The game itself calls ResetScroll() after building the list: it re-counts the items and
// resizes the scroll area. (v1.0 called ReloadData(), which only redraws the cells already on
// screen, so the list kept the old size: empty space and missing balls when scrolling.)
static void ResetArsenalScroll(void *ars) {
    if (N.ars_scroll < 0) return;
    void *scroll = At<void *>(ars, N.ars_scroll);
    if (!Alive(scroll)) return;
    Il2CppClass *k = ClassOf(scroll);
    const MethodInfo *m = FindMethod(k, "ResetScroll", 0);
    if (!m) m = FindMethod(k, "ReloadData", 0);
    if (m) Invoke(m, scroll, nullptr);
}

static int sAppliedSort = 0;

static void ArsenalTick() {
    if (!N.Arsenal || N.ars_ballsData < 0 || !sSettled) return;
    if (!sArsenalDirty && sFrame % 15 != 0) return;
    int sort = ArsSortWanted();
    if (sQuery.empty() && sAppliedQuery.empty() && !sort && !sAppliedSort) { sArsenalDirty = false; return; }
    void *ars = sArsenal.get();
    if (!ars && (sArsenalDirty || sFrame % 30 == 0)) {
        ars = FirstAlive(FindAll(N.tArsenal));
        sArsenal.set(ars);
    }
    sArsenalDirty = false;
    if (!ars) { sFilteredList = nullptr; sAppliedQuery.clear(); sAppliedSort = 0; sShown = sTotal = -1; return; }

    if (sQuery.empty() && !sort) {                    // search cleared, no order: put the game's full list back
        if (N.Ars_InitScrollData) { Invoke(N.Ars_InitScrollData, ars, nullptr); ResetArsenalScroll(ars); }
        sAppliedQuery.clear(); sAppliedSort = 0; sFilteredList = nullptr; sShown = sTotal = -1;
        return;
    }
    void *list = At<void *>(ars, N.ars_ballsData);
    ListView lv;
    if (!ReadList(list, lv)) return;
    bool rebuilt = list != sFilteredList || lv.version != sFilteredVersion;   // the game refreshed the list
    if (!rebuilt && sQuery == sAppliedQuery && sort == sAppliedSort) return;
    if (!rebuilt) {                                    // new search or order on an already-changed list
        if (!N.Ars_InitScrollData) return;
        Invoke(N.Ars_InitScrollData, ars, nullptr);
        list = At<void *>(ars, N.ars_ballsData);
        if (!ReadList(list, lv)) return;
    }
    int keep = lv.size;
    if (!sQuery.empty()) {
        std::vector<Str> words;
        for (const Str &w : StrSplitWS(sQuery)) {
            Str s = Squash(w);
            if (!s.empty()) words.push_back(s);
        }
        keep = 0;
        for (int i = 0; i < lv.size; i++) {
            void *it = lv.items[i];
            if (!it) continue;
            Str name = Squash(ItemName(it));
            bool match = true;
            for (const Str &w : words) if (!StrHas(name, w)) { match = false; break; }
            if (match) lv.items[keep++] = it;
        }
    }
    ArsSortItems(lv.items, keep, sort);
    sTotal = lv.size;
    sShown = keep;
    At<int>(list, lv.sizeOff) = keep;
    if (lv.versionOff >= 0) At<int>(list, lv.versionOff) += 1;
    ResetArsenalScroll(ars);
    sFilteredList = list;
    sFilteredVersion = lv.versionOff >= 0 ? At<int>(list, lv.versionOff) : 0;
    sAppliedQuery = sQuery;
    sAppliedSort = sort;
    if (!sQuery.empty()) BFLog("arsenal search '%s': %d of %d balls%s", sQuery, sShown, sTotal, sort ? ", sorted" : "");
    if (sort) BFLog("arsenal sorted by %s, %s", kArsKeyName[sort & 0xff], (sort & 0x100) ? "high to low" : "low to high");
}
