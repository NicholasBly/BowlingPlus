// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). What the oil pattern library and editor ask the game side for.
// ---- for the pattern library UI ----
bool BFOilReady(void) { ListView lv; return N.ok && sSettled && OilList(lv); }

Json BFOilBuiltins(void) {
    Json out = Json::Arr();
    ListView lv;
    if (!OilList(lv)) return out;
    for (int i = 0; i < lv.size; i++) {
        void *d = lv.items[i];
        if (!d) continue;
        OilDescOffsets(d);
        Str nm = sOdName >= 0 ? Text(At<void *>(d, sOdName)) : Str();
        nm = StrStripTags(nm);                     // the game's names can carry rich-text tags: "<size=50>2011 USBC Masters</size>"
        Json e = Json::Obj();
        e.set("index", i);
        e.set("name", nm.empty() ? Fmt("Pattern %d", i + 1) : nm);
        e.set("feet", sOdDist >= 0 ? At<float>(d, sOdDist) : 0);
        e.set("ml", sOdVol >= 0 ? At<float>(d, sOdVol) : 0);
        out.push(e);
    }
    return out;
}

// fwd and rev null: the game's own pattern at templateIndex (its steps, as the game reads them, and its drop).
// Otherwise: our copy of the engine draws the given steps.
Json BFOilCompute(int templateIndex, const Json *fwd, const Json *rev, int drop, bool exact, int feet, bool precise) {
    try {
        if (!fwd && !rev) {                        // one of the game's own patterns: its real Kegel file (microliters, exact ends)
            Json spec = BFOilBuiltinSpec(templateIndex);
            if (!spec.isNull()) return KegelDrawPattern(&spec["fwd"], &spec["rev"], spec["drop"].i(), true, true, spec["feet"].i(), true);
            return KegelRun(templateIndex, nullptr, nullptr, 0);
        }
        return KegelDrawPattern(fwd, rev, drop, exact, true, feet, precise);
    } catch (...) { return Json(); }
}



void BFOilSetCustom(const Json *pattern) { sCustomPattern = pattern ? *pattern : Json(); }

bool BFPracticeLobbyOpen(void) {
    if (!N.ok || !sSettled || !N.tFloatWnd) return false;
    static Ref lobby;
    static double lastSearch = 0;
    void *w = lobby.get();
    double now = BFNow();
    // (called from the UI timer, so time-based, not frame-based. 2.0.3: a search of the scene costs ~1 ms on a phone;
    // it ran every 0.45 s whenever the screen wasn't open, which is most of the time. The screen opens on a tap, or
    // after a game: quickly for 2.5 s after a tap, else every 2 s)
    bool soonAfterTap = now - sTapAt.load() < 2.5;
    if (w && !Alive(w)) { lobby.set(nullptr); w = nullptr; }
    if (!w && now - lastSearch > (soonAfterTap ? 0.3 : 2.0)) {
        lastSearch = now;
        Il2CppArray *all = FindAll(N.tFloatWnd);
        for (size_t i = 0; i < Len(all); i++) {
            void *x = Elem(all, i);
            if (Alive(x) && strcmp(ClassName(ClassOf(x)), "PracticeOil") == 0) { w = x; break; }
        }
        lobby.set(w);
    }
    return w && GOActive(GameObjectOf(w));
}

Str BFOilStatusLine(void) {
    std::vector<Str> parts;
    if (gBF.oilMirrorFix && sMirrorLanes) parts.push_back("oil drawn on the correct side");
    if (gBF.oilInvisible) parts.push_back("invisible oil " + (sInvisNote.empty() ? Str() : "(" + sInvisNote + ")"));
    if (!sCustomPattern.isNull()) {
        Str nm = sCustomPattern["name"].str();
        parts.push_back(!sCustomAppliedId.empty() && sCustomNote.empty() ? Fmt("custom \"%s\" on the lane", nm)
                        : Fmt("custom \"%s\" %s", nm, sCustomNote.empty() ? Str("(starts in practice)") : sCustomNote));
    }
    return StrJoin(parts, " \u00B7 ");
}
