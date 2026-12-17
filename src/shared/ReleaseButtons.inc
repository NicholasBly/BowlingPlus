// Shared by src/Game.mm and android/native/Game.cpp (each includes it after PinTap.inc). 2.0.1: Drill and RG / diff
// inside the game's "Set up release" window for a custom ball (docs/superpowers/specs/2026-12-13-rack-presets-design.md).
// The window is ReleaseManager (a FloatinMenuWnd: _isWindowShow, ballItem, applyBtn, its 3D Ball; research run
// 49204244052). While it shows a live custom ball, its own Apply button is copied twice under the same parent
// (Object.Instantiate(original, parent, false): the game's look, font and place), the copies relabelled "Drill" and
// "RG / diff" and their UnityEngine.UI.Button switched off, so a tap on one can't Apply. The platforms' tap listener
// asks BFReleaseTapAt where a tap landed and opens BowlingPlus's drill screen or RG panel for that ball. The copies go
// when the window hides or shows another ball (AGENTS.md rule 11: the window is the game's). If the copies can't be
// made or aren't on screen, BFReleaseStateJson tells the platforms to put their own two buttons over the window
// instead (the window opens from the Arsenal's ball card, so it's looked for once a second anywhere in Practice).
static Ref sRbWnd, sRbCopy[2];
static int sRbFor = 0;                          // the library id the copies are for (0: none)
static std::mutex sRbMx;                        // the copies' rectangles, read by the platforms' tap listeners
static float sRbRect[2][4];
static bool sRbHas[2] = { false, false };
static int sRbId = 0;
static int sRbMade = 0, sRbRemoved = 0, sRbFinds = 0, sRbTaps = 0, sRbFoundLoc = -1;
static const char *sRbWhy = "";
static int sRbShownId = 0;                      // the window shows this live custom ball (0: hidden, or not ours)
static Str sRbShownName;
static float sRbAt[2];                          // 2.0.3: where the button goes (0..1, v up): the gap between the Axis
static bool sRbAtHas = false;                   // rotation slider and the Power dots, when both were measured
static bool sRbApplyUp = false;                 // the game's Apply shows (in that same gap): ours hides till it's gone
static float sRbCopyPos[2], sRbCopyH = 0;       // the copy's anchored place and its height (the canvas's units)
static float sRbCopyStart[2];                   // ...where it was made (Apply's spot): it never goes far from there
static float sRbGapS[4], sRbGapP[4];            // the last measures: the Axis rotation slider's box and the Power dots' (debug)
static int sRbFits = 0;                         // moves of the copy into the gap this showing (a few at most)
static int sRbShownFrames = 0;                  // ticks it has shown ours (the copies get a moment before the overlay; under sRbMx)
static int sRbFailFor = 0;                      // the copies failed for this ball: not tried again until the window hides

// A field of an object by name (null when it isn't there).
static void *RbField(void *obj, const char *name) { int o = obj ? CbOff(obj, name) : -1; return o >= 0 ? At<void *>(obj, o) : nullptr; }

// The window's own 3D ball (CbGripTick gives it our drill).
static void *RbWindowBall() { void *w = sRbWnd.get(); return w ? RbField(w, "Ball") : nullptr; }

// The copies taken away (the window hid, or shows another ball).
static void RbRemove() {
    for (Ref &c : sRbCopy) {
        if (void *go = c.get()) { if (X.obj_destroy) { void *a[] = { go }; Invoke(X.obj_destroy, nullptr, a); } sRbRemoved++; }
        c.set(nullptr);
    }
    sRbFor = 0;
    std::lock_guard<std::mutex> g(sRbMx);
    sRbHas[0] = sRbHas[1] = false;
    sRbId = 0;
}

// Two copies of the window's Apply button above it, side by side, "Drill" and "RG / diff". True when both were made.
static bool RbMake(void *wnd) {
    ExtraResolve();
    static const MethodInfo *inst = nullptr, *setName = nullptr, *getPos = nullptr, *setPos = nullptr, *getSize = nullptr, *setScale = nullptr,
                            *setText = nullptr, *setEnabled = nullptr, *inKids = nullptr;
    static Il2CppObject *tText = nullptr, *tButton = nullptr;
    if (!inst) {
        inst = XM(X.Object, "Instantiate", 3, "UnityEngine.Object", "UnityEngine.Transform", "System.Boolean");
        setName = XM(X.Object, "set_name", 1, "System.String");
        Il2CppClass *rt = FindClass("UnityEngine", "RectTransform");
        getPos = XM(rt, "get_anchoredPosition", 0); setPos = XM(rt, "set_anchoredPosition", 1, "UnityEngine.Vector2");
        getSize = XM(rt, "get_sizeDelta", 0);
        setScale = XM(X.Transform, "set_localScale", 1, "UnityEngine.Vector3");
        Il2CppClass *tk = FindClass("UnityEngine.UI", "Text"), *bk = FindClass("UnityEngine.UI", "Button");
        if (tk) { tText = TypeOf(tk); setText = XM(tk, "set_text", 1, "System.String"); }
        if (bk) tButton = TypeOf(bk);
        setEnabled = XM(FindClass("UnityEngine", "Behaviour"), "set_enabled", 1, "System.Boolean");
        inKids = N.GameObject ? FindMethod(N.GameObject, "GetComponentsInChildren", 2, nullptr, nullptr) : nullptr;
    }
    if (!inst || !getPos || !setPos || !getSize || !setText || !tText || !inKids || !N.GO_getTransform || !X.tr_parent) { sRbWhy = "a Unity method is missing"; return false; }
    void *apply = RbField(wnd, "applyBtn");
    if (!Alive(apply)) { sRbWhy = "no Apply button"; return false; }
    bool ok = false;
    void *tr = Invoke(N.GO_getTransform, apply, nullptr, &ok);
    void *parent = tr ? Invoke(X.tr_parent, tr, nullptr, &ok) : nullptr;
    Il2CppObject *pb = tr ? Invoke(getPos, tr, nullptr, &ok) : nullptr;
    Il2CppObject *sb = tr ? Invoke(getSize, tr, nullptr, &ok) : nullptr;
    if (!Alive(parent) || !pb || !sb) { sRbWhy = "the Apply button has no place"; return false; }
    float pos[2], size[2];
    memcpy(pos, Unbox(pb), 8);
    memcpy(size, Unbox(sb), 8);
    // one copy (2.0.1, after a device test: two crowded the game's own label): "Ball mods", just under Apply's spot
    const char *labels[1] = { "Ball mods" };
    for (int k = 0; k < 1; k++) {
        bool world = false;
        void *a[] = { apply, parent, &world };
        void *copy = Invoke(inst, nullptr, a, &ok);
        if (!ok || !Alive(copy)) { sRbWhy = "the copy wasn't made"; RbRemove(); return false; }
        sRbCopy[k].set(copy);
        if (setName) { void *na[] = { NewString("BowlingPlus Ball mods") }; Invoke(setName, copy, na); }
        void *ct = Invoke(N.GO_getTransform, copy, nullptr, &ok);
        float sc = 0.8f;
        // 2.0.3: at Apply's own spot first (in the gap under Axis rotation; it's hidden till you change something),
        // then moved into the middle of that gap once it's measured (ReleaseButtonsTick). Under Apply's spot it sat
        // on the Power dots (seen on a device), above it on the Axis rotation label.
        float p[2] = { pos[0], pos[1] };
        memcpy(sRbCopyPos, p, sizeof(p));
        memcpy(sRbCopyStart, p, sizeof(p));
        sRbCopyH = size[1] * sc;
        sRbFits = 0;
        void *pa[] = { p };
        if (ct) Invoke(setPos, ct, pa);
        float s3[3] = { sc, sc, 1 };
        void *sa[] = { s3 };
        if (ct && setScale) Invoke(setScale, ct, sa);
        bool incl = true;
        void *ta[] = { tText, &incl };
        Il2CppArray *texts = (Il2CppArray *)Invoke(inKids, copy, ta, &ok);
        for (size_t i = 0; texts && i < Len(texts) && i < 4; i++) {
            void *t = ((void **)Data(texts))[i];
            void *la[] = { NewString(labels[k]) };
            if (t) Invoke(setText, t, la);
        }
        void *ba[] = { tButton, &incl };
        Il2CppArray *buttons = tButton ? (Il2CppArray *)Invoke(inKids, copy, ba, &ok) : nullptr;
        for (size_t i = 0; buttons && setEnabled && i < Len(buttons) && i < 4; i++) {   // (a tap on the copy can't Apply)
            bool off = false;
            void *ea[] = { &off };
            if (void *b = ((void **)Data(buttons))[i]) Invoke(setEnabled, b, ea);
        }
        if (X.go_setActive) { bool on = true; void *oa[] = { &on }; Invoke(X.go_setActive, copy, oa); }
    }
    sRbMade++;
    sRbWhy = "";
    return true;
}

// What the platforms' overlay shows: none (the window hidden or not ours).
static void RbShownNone() {
    sRbFailFor = 0;
    std::lock_guard<std::mutex> g(sRbMx);
    sRbShownFrames = 0;
    sRbShownId = 0;
    sRbAtHas = false;
    sRbApplyUp = false;
}

// A component's or GameObject's rectangle on screen (0..1, v up).
static bool RbRectOf(void *obj, float r[4]) {
    if (!Alive(obj)) return false;
    void *go = ClassOf(obj) == N.GameObject || !X.comp_go ? obj : Invoke(X.comp_go, obj, nullptr);   // (a component: its GameObject)
    return UiRectOnScreen(Alive(go) ? go : obj, r);
}

// Where the button belongs: the middle of the gap between the Axis rotation slider and the Power dots (0..1, v up).
// A measured box that makes sense: on screen, and not most of it (a container measured instead of the control).
static bool RbSaneBox(const float r[4]) {
    return r[0] > -0.02f && r[1] > -0.02f && r[2] < 1.02f && r[3] < 1.02f && r[3] - r[1] > 0.004f && r[3] - r[1] < 0.45f;
}

static bool RbGapCentre(void *wnd, float at[2]) {
    float s[4], p[4];
    bool hs = RbRectOf(RbField(wnd, "axisRotation"), s), hp = RbRectOf(RbField(wnd, "power"), p);
    if (hs) memcpy(sRbGapS, s, sizeof(s));
    if (hp) memcpy(sRbGapP, p, sizeof(p));
    if (!hs || !hp || !RbSaneBox(s) || !RbSaneBox(p)) return false;
    if (s[1] <= p[3] + 0.01f || s[1] - p[3] > 0.3f) return false;   // (no gap, or one too big to be the one: a bad measure)
    at[1] = (s[1] + p[3]) * 0.5f;
    at[0] = (p[0] + p[2]) * 0.5f;                                   // (under the dots' middle: the window's)
    if (at[0] < 0.2f || at[0] > 0.8f) at[0] = 0.5f;
    return true;
}

// The copy into the middle of the gap (its anchored y moved by what's measured; a few tries a showing, as the
// window settles), and hidden while the game's Apply shows (in the same gap).
static void RbFit(void *wnd, bool applyUp, const float at[2], bool atHas) {
    void *copy = sRbCopy[0].get();
    if (!Alive(copy)) return;
    if (X.go_setActive) {
        bool want = !applyUp, now = N.GO_activeH && InvokeBool(N.GO_activeH, copy, nullptr, false);
        if (now != want) { void *oa[] = { &want }; Invoke(X.go_setActive, copy, oa); }
    }
    if (applyUp || sRbCopyH <= 0) return;
    float c[4];
    if (!UiRectOnScreen(copy, c) || c[3] <= c[1]) return;
    bool off = c[3] < 0.f || c[1] > 1.f;                     // (off the screen somehow: back where it was made)
    if (!off && (!atHas || sRbFits >= 6)) return;
    static const MethodInfo *setPos = nullptr;
    if (!setPos) setPos = XM(FindClass("UnityEngine", "RectTransform"), "set_anchoredPosition", 1, "UnityEngine.Vector2");
    void *ct = N.GO_getTransform ? Invoke(N.GO_getTransform, copy, nullptr) : nullptr;
    if (!setPos || !ct) return;
    if (off) {
        memcpy(sRbCopyPos, sRbCopyStart, sizeof(sRbCopyPos));
        sRbFits = 6;
    } else {
        float dv = at[1] - (c[1] + c[3]) * 0.5f;
        if (fabsf(dv) < 0.003f) { sRbFits = 6; return; }
        sRbCopyPos[1] += dv * sRbCopyH / (c[3] - c[1]);      // (screen fraction to the canvas's units, by the copy's own height)
        // never more than three of its heights from Apply's spot (a bad measure can't send it away)
        sRbCopyPos[1] = fminf(sRbCopyStart[1] + 3 * sRbCopyH, fmaxf(sRbCopyStart[1] - 3 * sRbCopyH, sRbCopyPos[1]));
        sRbFits++;
    }
    void *pa[] = { sRbCopyPos };
    Invoke(setPos, ct, pa);
}

// Four times a second: the window found (after taps in Practice until it is: WindowLookDue), shown with one of ours,
// the copy and its place, and what the platforms' overlay needs.
static void ReleaseButtonsTick() {
    if (!sSettled || sFrame % 15 != 3) return;
    bool practice = InPracticeOil();
    void *w = sRbWnd.get();
    if (w && !Alive(w)) { sRbWnd.set(nullptr); w = nullptr; }   // (a new scene: look again)
    if (!w) {
        if (sRbFor) RbRemove();
        RbShownNone();
        // (a search of the scene's active objects, once a second in Practice until it's found once; the Ref keeps
        // it after. A hidden window isn't found, so this finds it the first time it opens)
        // (2.0.3: after taps and every 5 s, not every second: each search cost ~1 ms on a phone, ~4 on the emulator)
        static int last = -100000;
        if (!practice || sLoc == LOC_THROWING || !WindowLookDue(last)) return;
        static Il2CppObject *type = nullptr;
        static bool tried = false;
        if (!type && !tried) { tried = true; Il2CppClass *k = FindClass("", "ReleaseManager"); type = k ? TypeOf(k) : nullptr; }
        if (!type) type = sReleaseType;
        if (!type && N.tFloatWnd) {                    // (iOS: FindClass doesn't find it; look among the open windows by name)
            Il2CppArray *all = FindAll(N.tFloatWnd);
            for (size_t i = 0; i < Len(all) && !sReleaseType; i++) if (Alive(Elem(all, i))) KeepWindowType(Elem(all, i));
            type = sReleaseType;
        }
        w = type ? FirstAlive(FindAll(type)) : nullptr;
        if (!w) return;
        sRbWnd.set(w);
        sRbFinds++;
        sRbFoundLoc = sLoc;
    }
    int so = CbOff(w, "_isWindowShow");
    void *go = X.comp_go ? Invoke(X.comp_go, w, nullptr) : nullptr;
    bool shown = practice && so >= 0 && At<bool>(w, so) && Alive(go) && N.GO_activeH && InvokeBool(N.GO_activeH, go, nullptr, false);
    void *item = shown ? RbField(w, "ballItem") : nullptr;
    CbLive *live = item && N.item_itemId >= 0 ? CbLiveByShopId(At<int>(item, N.item_itemId)) : nullptr;
    if (!live) { if (sRbFor) RbRemove(); RbShownNone(); return; }
    float at[2];
    bool atHas = RbGapCentre(w, at);
    void *apply = RbField(w, "applyBtn");
    bool applyUp = Alive(apply) && N.GO_activeH && InvokeBool(N.GO_activeH, apply, nullptr, false);
    {
        std::lock_guard<std::mutex> g(sRbMx);
        sRbShownFrames++;
        sRbShownId = live->id;
        sRbShownName = live->spec.name;
        sRbAtHas = atHas;
        if (atHas) memcpy(sRbAt, at, sizeof(at));
        sRbApplyUp = applyUp;
    }
    if (sRbFor != live->id || !sRbCopy[0].get()) {
        RbRemove();
        if (sRbFailFor == live->id) return;          // (the platforms' own buttons are up instead)
        if (!RbMake(w)) { sRbFailFor = live->id; return; }
        sRbFor = live->id;
    }
    RbFit(w, applyUp, at, atHas);
    float r[2][4];
    bool has[2];
    has[1] = false;
    has[0] = UiRectOnScreen(sRbCopy[0].get(), r[0]);
    std::lock_guard<std::mutex> g(sRbMx);
    memcpy(sRbRect, r, sizeof(r));
    sRbHas[0] = has[0]; sRbHas[1] = has[1];
    sRbId = sRbFor;
}

// The release window for the platforms' overlay (any thread): {show, id, name, at [u, v] (v up) when known}. show:
// the window shows one of your custom balls, the game-side copy couldn't be made (2.0.3: not merely unmeasured, which
// put a second, blue button over the window on a device) and the game's Apply isn't showing.
Str BFReleaseStateJson() {
    std::lock_guard<std::mutex> g(sRbMx);
    bool native = sRbId && sRbId == sRbShownId;
    Json j = Json::Obj();
    j.set("show", Json::Bool_(sRbShownId && !native && !sRbApplyUp && sRbShownFrames >= 2));
    j.set("id", (double)sRbShownId);
    j.set("name", sRbShownName);
    if (sRbAtHas) {
        Json a = Json::Arr();
        a.push(Json::Num_((double)sRbAt[0]));
        a.push(Json::Num_((double)sRbAt[1]));
        j.set("at", a);
    }
    return j.Dump();
}

// A tap (0..1 of the screen, v up) on the copy: "mods <id>" (the Ball mods screen), else "" (any thread).
Str BFReleaseTapAt(float u, float v) {
    sTapSeq++;                                   // (2.0.3: every tap on both platforms: the window looks key off it)
    sTapAt = BFNow();
    std::lock_guard<std::mutex> g(sRbMx);
    for (int k = 0; k < 2; k++)
        if (sRbHas[k] && sRbId && u >= sRbRect[k][0] && u <= sRbRect[k][2] && v >= sRbRect[k][1] && v <= sRbRect[k][3]) {
            sRbTaps++;
            return Fmt("mods %d", sRbId);
        }
    return "";
}

// Copy debug info's line.
static Str ReleaseButtonsLine() {
    std::lock_guard<std::mutex> g(sRbMx);
    return Fmt("2.0.1 release window: found %d (at loc %d), ours %d, copies made %d, removed %d, on screen %d, taps %d, shows %d | 2.0.3 gap %s (%.3f, %.3f), "
               "slider %.3f-%.3f, dots %.3f-%.3f, fitted %d, moved %.0f (height %.0f), Apply up %d%s%s", sRbFinds, sRbFoundLoc, sRbFor, sRbMade, sRbRemoved,
               sRbHas[0], sRbTaps, sRbShownId, sRbAtHas ? "measured" : "not measured", sRbAt[0], sRbAt[1], sRbGapS[1], sRbGapS[3], sRbGapP[1], sRbGapP[3],
               sRbFits, sRbCopyPos[1] - sRbCopyStart[1], sRbCopyH, sRbApplyUp, *sRbWhy ? ", last: " : "", sRbWhy);
}
