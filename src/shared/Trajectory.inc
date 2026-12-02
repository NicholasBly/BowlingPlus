// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.7.9: the custom trajectory line, the replay below the notch.
// ---- 1.7.9: custom trajectory line, replay below the notch ----
// (NtTopInset, the screen's top safe area, comes from each platform's Game file.) Looks only, so they run
// everywhere (online too). The numbers are src/Trajectory.h (tools/tests/traj).
//  - Custom trajectory line (gBF.trajCustom): the game draws its aim line with two LineRenderers under TrajectoryHolder
//    (_ballThrow: release to pins, _ballRunUp: the run-up), in one of its two looks (_data: the purple "Simple" material
//    0.02 wide, the light blue "Star" 0.05). From the game's code (decompiled, 1.907): SetupNormalTrajectory sets a
//    look with set_material + set_startWidth / set_endWidth on both lines, ClearNormalTrajectory hides them with
//    set_material(null), the Show... calls only set points; there are no getters for width, points or texture mode,
//    the lines tile their picture once per meter, and the line materials draw at render queue 3100 (after the oil
//    overlay, 3000). So: while it's on, whenever a line wears the game's look (BPTrajDecide) it gets a material of ours
//    (Mobile/Particles/Alpha Blended, queue 3100) with a BPTrajPixels picture (color, opacity; on the throw line also
//    fade and length, tiled 1/18.3 so it spans the lane) and our width (start and end); a line the game hid stays
//    hidden; switching off puts back the game's material and its width from _data.
//  - Replay scoreboard placement fix (gBF.replayNotch): in the replayer, the top of Panel/Main/Canvas (the scoreboard and
//    Select shot) and of Panel/Fullscreen/Table_main (the fullscreen scoreboard) comes down by the top safe area, but
//    only when that's taller than a status bar (BPNotchFraction; an iPhone 8 is left alone). Off: put back as it was.
#include "Trajectory.h"

static Il2CppClass *sTjHolderK = nullptr, *sTjLineK = nullptr;
static const MethodInfo *sTjGetMat = nullptr, *sTjSetMat = nullptr, *sTjSetW0 = nullptr, *sTjSetW1 = nullptr, *sTjShFind = nullptr,
                        *sTjMatSh = nullptr, *sTjQueue = nullptr, *sTjSetVec = nullptr;
static int sTjOff[2] = { -1, -1 };          // TrajectoryHolder._ballThrow, _ballRunUp
static int sTjDataOff = -1;                 // TrajectoryHolder._data: TrajectoryData[] { int Type; float Width; Material }
static bool sTjLooked = false;
static char sTjWhy[160] = "not tried yet";
static Ref sTjHolder, sTjShader, sTjMat[2];
static GCHandle sTjTex[2] = { 0, 0 };
static Seek sTjSeek;
struct TjLine { Ref gameMat; BPTrajLineState st; };
static TjLine sTjLine[2];                   // 0 the throw line, 1 the run-up line
static int sTjDrawn = -1;                   // the look the textures were made for (TjLook)
static int sTjPut = 0, sTjBack = 0, sTjHidden = 0;   // times our material went on / the game's went back / the game hid a line
static int sTjFails = 0;                    // looks that couldn't be made (it stops trying after a few)

// The Unity pieces the game still has (it has no line getters at all; Renderer.set_sharedMaterial is gone too).
static bool TjResolve() {
    if (sTjLooked) return sTjShader.get() && sTjSetMat && sTjGetMat && sTjOff[0] >= 0 && sTjMatSh;
    sTjLooked = true;
    ExtraResolve();
    sTjHolderK = FindClass("", "TrajectoryHolder");
    sTjLineK = FindClass("UnityEngine", "LineRenderer");
    Il2CppClass *rend = FindClass("UnityEngine", "Renderer"), *sh = FindClass("UnityEngine", "Shader");
    if (sTjHolderK) {
        sTjOff[0] = FieldOffset(sTjHolderK, "_ballThrow");
        sTjOff[1] = FieldOffset(sTjHolderK, "_ballRunUp");
        sTjDataOff = FieldOffset(sTjHolderK, "_data");
    }
    sTjGetMat = XM(rend, "get_sharedMaterial", 0);
    if (!sTjGetMat) sTjGetMat = N.R_getSharedMat;
    sTjSetMat = XM(rend, "set_sharedMaterial", 1, "UnityEngine.Material");
    if (!sTjSetMat) sTjSetMat = XM(rend, "set_material", 1, "UnityEngine.Material");   // (it assigns; it doesn't copy)
    sTjSetW0 = XM(sTjLineK, "set_startWidth", 1, "System.Single");
    sTjSetW1 = XM(sTjLineK, "set_endWidth", 1, "System.Single");
    sTjShFind = XM(sh, "Find", 1, "System.String");
    sTjMatSh = XM(X.Material, ".ctor", 1, "UnityEngine.Shader");
    sTjQueue = XM(X.Material, "set_renderQueue", 1, "System.Int32");
    sTjSetVec = XM(X.Material, "SetVector", 2, "System.String");
    if (!sTjHolderK || sTjOff[0] < 0) snprintf(sTjWhy, sizeof(sTjWhy), "no TrajectoryHolder._ballThrow in the game");
    else if (!sTjGetMat || !sTjSetMat || !sTjMatSh || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte || !X.mat_setTex)
        snprintf(sTjWhy, sizeof(sTjWhy), "missing:%s%s%s%s%s%s%s%s", sTjGetMat ? "" : " get_sharedMaterial", sTjSetMat ? "" : " set_material",
                 sTjMatSh ? "" : " Material(Shader)", N.Texture2D ? "" : " Texture2D", N.T2D_ctor ? "" : " Texture2D()",
                 N.LoadImage ? "" : " LoadImage", N.Byte ? "" : " Byte", X.mat_setTex ? "" : " set_mainTexture");
    else {
        static const char *const kShaders[] = { "Mobile/Particles/Alpha Blended", "Particles/Alpha Blended", "Sprites/Default", "UI/Default", nullptr };
        for (int i = 0; kShaders[i] && sTjShFind; i++) {
            void *a[] = { NewString(kShaders[i]) };
            void *s = (void *)Invoke(sTjShFind, nullptr, a);
            if (Alive(s)) {
                sTjShader.set(s);
                snprintf(sTjWhy, sizeof(sTjWhy), "shader %s, queue %s, width %s, tiling %s", kShaders[i], sTjQueue ? "3100" : "(no setter)",
                         sTjSetW0 && sTjSetW1 ? "start/end" : "(no setter)", sTjSetVec ? "yes" : "(no setter)");
                break;
            }
        }
        if (!sTjShader.get()) snprintf(sTjWhy, sizeof(sTjWhy), "no see-through shader found");
    }
    OwLog("trajectory line: %s", sTjWhy);
    return sTjShader.get() && sTjSetMat && sTjGetMat && sTjOff[0] >= 0 && sTjMatSh;
}

// What the textures show: the settings that change the picture, in one number.
static int TjLook() {
    return gBF.trajColor + 16 * (int)lroundf(gBF.trajAlpha * 100) + 2048 * (gBF.trajFade ? 1 : 0) + 4096 * (int)lroundf(gBF.trajLength * 100);
}

// A texture from RGBA pixels (as a PNG through the game's own LoadImage), clamped at its ends.
static void *TjTexture(const unsigned char *px, int w, int h) {
    std::vector<uint8_t> png = BPPngRGBA(px, w, h);
    Il2CppObject *tex = NewObject(N.Texture2D);
    static const MethodInfo *noMips = XM(N.Texture2D, ".ctor", 4, "System.Int32", "System.Int32", nullptr, "System.Boolean");
    int a = 2, b = 2, rgba32 = 4;
    bool ok = false, mips = false;
    void *na[] = { &a, &b, &rgba32, &mips };              // no mipmaps where the game has that constructor: far down the
    if (tex && noMips) Invoke(noMips, tex, na, &ok);      // lane a thin line would otherwise blur into the boards
    void *ca[] = { &a, &b };
    if (tex && !ok) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    if (N.T_setWrap) { int clamp = 1; void *wa[] = { &clamp }; Invoke(N.T_setWrap, tex, wa); }   // past its end: its last column
    return tex;
}

// Our two materials (made once: queue 3100; the throw line's picture spans the lane) wearing the current look.
static bool TjMakeLook() {
    static unsigned char px[128 * 16 * 4];
    for (int i = 0; i < 2; i++) {
        if (i == 0) BPTrajPixels(gBF.trajColor, gBF.trajAlpha, gBF.trajFade, gBF.trajLength, px, 128, 16);
        else BPTrajPixels(gBF.trajColor, gBF.trajAlpha, false, 1.0f, px, 128, 16);
        void *mat = sTjMat[i].get();
        if (!mat) {
            mat = NewObject(X.Material);
            bool ok = false;
            void *ma[] = { sTjShader.get() };
            if (mat) Invoke(sTjMatSh, mat, ma, &ok);
            if (!ok) { snprintf(sTjWhy, sizeof(sTjWhy), "couldn't make the line's material"); return false; }
            DontUnload(mat);
            if (sTjQueue) { int q = BP_TRAJ_QUEUE; void *qa[] = { &q }; Invoke(sTjQueue, mat, qa); }
            if (i == 0 && sTjSetVec) {                    // _MainTex_ST: x tiling, y tiling, x offset, y offset
                float st[4] = { BPTrajTileX(0), 1, 0, 0 };
                void *va[] = { NewString("_MainTex_ST"), st };
                Invoke(sTjSetVec, mat, va);
            }
            sTjMat[i].set(mat);
        }
        void *tex = TjTexture(px, 128, 16);
        if (!tex) { snprintf(sTjWhy, sizeof(sTjWhy), "couldn't make the line's texture"); return false; }
        void *ta[] = { tex };
        Invoke(X.mat_setTex, mat, ta);
        void *old = sTjTex[i] ? Target(sTjTex[i]) : nullptr;
        if (sTjTex[i]) Release(sTjTex[i]);
        sTjTex[i] = Keep(tex);
        if (Alive(old) && old != tex && X.obj_destroy) { void *da[] = { old }; Invoke(X.obj_destroy, nullptr, da); }
    }
    sTjDrawn = TjLook();
    return true;
}

// A line's width: start and end (the game's own way; it has no multiplier setter).
static void TjWidth(void *lr, float w) {
    void *a[] = { &w };
    if (sTjSetW0) Invoke(sTjSetW0, lr, a);
    if (sTjSetW1) Invoke(sTjSetW1, lr, a);
}

// The game's width for one of its materials, from TrajectoryHolder._data; -1 if it isn't there.
static float TjGameWidth(void *holder, void *mat) {
    Il2CppArray *arr = sTjDataOff >= 0 ? At<Il2CppArray *>(holder, sTjDataOff) : nullptr;
    if (!arr || !mat) return -1;
    int n = (int)Len(arr);
    if (n > 8) n = 8;
    const void *mats[8];
    float widths[8];
    const uint8_t *e = (const uint8_t *)Data(arr);
    for (int k = 0; k < n; k++) {                        // TrajectoryData: Type at 0, Width at 4, Material at 8 (16 bytes)
        widths[k] = *(const float *)(e + 16 * k + 4);
        mats[k] = *(void *const *)(e + 16 * k + 8);
    }
    return BPTrajWidthFor(mats, widths, n, mat);
}

// One line while it's on: BPTrajDecide on what it wears now, then do what it says.
static void TjApply(int i, void *lr) {
    TjLine &L = sTjLine[i];
    void *mat = sTjMat[i].get();
    if (!mat) return;
    bool ok = false;
    void *cur = (void *)Invoke(sTjGetMat, lr, nullptr, &ok);
    if (!ok) return;
    bool hadOurs = L.st.ours;
    BPTrajPlan p = BPTrajDecide(L.st, !Alive(cur), cur == mat, BPTrajWidth(gBF.trajWidth));
    if (hadOurs && !L.st.ours) sTjHidden++;
    if (p.noteGame) L.gameMat.set(cur);
    if (p.putOurs) { void *a[] = { mat }; Invoke(sTjSetMat, lr, a); sTjPut++; }
    if (p.writeWidth) TjWidth(lr, L.st.ourWidth);
}

// Switching off: the game's material and its width back on a line wearing ours (a hidden line stays hidden).
static void TjRestore(int i, void *lr, void *holder) {
    TjLine &L = sTjLine[i];
    bool ok = false;
    void *cur = (void *)Invoke(sTjGetMat, lr, nullptr, &ok);
    void *g = L.gameMat.get();
    if (ok && cur && cur == sTjMat[i].get() && g) {
        void *a[] = { g };
        Invoke(sTjSetMat, lr, a);
        float w = TjGameWidth(holder, g);
        if (w > 0) TjWidth(lr, w);
        sTjBack++;
    }
    L.gameMat.set(nullptr);
    L.st = BPTrajLineState();
}

// Custom trajectory line: our look on the game's two aim lines while it's on, the game's back when it's switched off.
static void TrajTick() {
    bool want = gBF.trajCustom && sSettled;
    if (!want && !sTjLine[0].gameMat.get() && !sTjLine[1].gameMat.get()) return;
    if (!TjResolve()) return;
    void *h = sTjHolder.get();
    if (!h) {
        for (TjLine &L : sTjLine) { L.gameMat.set(nullptr); L.st = BPTrajLineState(); }
        if (!want) return;                                // the lines went with their holder
        h = SeekFirst(sTjSeek, TypeOf(sTjHolderK), 30, 900);
        if (!h) return;
        sTjHolder.set(h);
    }
    if (want && sTjDrawn != TjLook()) {               // a new look (a slider being dragged: every 6th frame)
        if (sTjFails > 3 || sFrame % 6 != 0) return;
        if (!TjMakeLook()) { sTjFails++; return; }
    }
    for (int i = 0; i < 2; i++) {
        if (sTjOff[i] < 0) continue;
        void *lr = At<void *>(h, sTjOff[i]);
        if (!Alive(lr)) continue;
        if (want) TjApply(i, lr);
        else TjRestore(i, lr, h);
    }
}

// ---- replay below the notch
static const MethodInfo *sNtGoFind = nullptr, *sNtGetPos = nullptr, *sNtSetPos = nullptr, *sNtGetSize = nullptr, *sNtSetSize = nullptr,
                        *sNtGetPivot = nullptr, *sNtGetRect = nullptr;
static bool sNtLooked = false;
struct NtSpot { const char *path; bool have; float pos, size, wantPos, wantSize; };
static NtSpot sNtSpot[2] = { { "Main/Canvas", false, 0, 0, 0, 0 }, { "Fullscreen/Table_main", false, 0, 0, 0, 0 } };
static float sNtInset = 0, sNtScreen = 0, sNtShift = 0;   // last read: top safe area, screen height (pt / dp), the move (canvas units)
static int sNtMoved = 0, sNtFound = 0;

// GameObject.Find and the RectTransform accessors.
static bool NtResolve() {
    if (sNtLooked) return sNtGoFind && sNtGetPos && sNtSetPos && sNtGetSize && sNtSetSize && sNtGetPivot && sNtGetRect && X.tr_find && N.GO_getTransform;
    sNtLooked = true;
    ExtraResolve();
    Il2CppClass *rt = FindClass("UnityEngine", "RectTransform");
    sNtGoFind = XM(X.GameObject, "Find", 1, "System.String");
    sNtGetPos = XM(rt, "get_anchoredPosition", 0);
    sNtSetPos = XM(rt, "set_anchoredPosition", 1, "UnityEngine.Vector2");
    sNtGetSize = XM(rt, "get_sizeDelta", 0);
    sNtSetSize = XM(rt, "set_sizeDelta", 1, "UnityEngine.Vector2");
    sNtGetPivot = XM(rt, "get_pivot", 0);
    sNtGetRect = XM(rt, "get_rect", 0);
    bool ok = sNtGoFind && sNtGetPos && sNtSetPos && sNtGetSize && sNtSetSize && sNtGetPivot && sNtGetRect && X.tr_find && N.GO_getTransform;
    if (!ok) OwLog("replay notch: a Unity method is missing (GameObject.Find or RectTransform)");
    return ok;
}

// n floats from a getter that returns a struct (Vector2: 2, Rect: 4).
static bool NtFloats(const MethodInfo *m, void *o, float *out, int n) {
    bool ok = false;
    Il2CppObject *b = Invoke(m, o, nullptr, &ok);
    if (!ok || !b) return false;
    memcpy(out, Unbox(b), sizeof(float) * n);
    return true;
}

// Replay scoreboard placement fix: brings the replayer's top bar down below a notch / Dynamic Island, and back when it's off.
static void NotchTick() {
    if (sLoc != LOC_REPLAYER || !sSettled || sFrame % 10 != 0 || !NtResolve()) return;
    float frac = 0;
    if (gBF.replayNotch && NtTopInset(&sNtInset, &sNtScreen)) frac = BPNotchFraction(sNtInset, sNtScreen);
    if (frac <= 0 && !sNtSpot[0].have && !sNtSpot[1].have) { sNtShift = 0; return; }
    void *fa[] = { NewString("GUI/Replayer/Canvas/Panel") };
    void *go = (void *)Invoke(sNtGoFind, nullptr, fa);
    bool ok = false;
    void *panel = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    float r[4];
    if (!ok || !Alive(panel) || !NtFloats(sNtGetRect, panel, r, 4) || r[3] <= 1) return;
    sNtShift = BPNotchShift(frac, r[3]);
    for (int i = 0; i < 2; i++) {
        NtSpot &s = sNtSpot[i];
        void *ta[] = { NewString(s.path) };
        void *t = (void *)Invoke(X.tr_find, panel, ta);
        float p[2], z[2], pv[2];
        if (!Alive(t) || !NtFloats(sNtGetPos, t, p, 2) || !NtFloats(sNtGetSize, t, z, 2) || !NtFloats(sNtGetPivot, t, pv, 2)) continue;
        sNtFound |= 1 << i;
        if (!s.have) {
            if (sNtShift <= 0) continue;
            s.pos = p[1]; s.size = z[1]; s.have = true;
        } else if (fabsf(p[1] - s.wantPos) > 0.5f || fabsf(z[1] - s.wantSize) > 0.5f) {
            s.pos = p[1]; s.size = z[1];                  // set again by the game (or a new copy of the screen): its own values now
        }
        float wp = s.pos, ws = s.size;
        BPNotchApply(sNtShift, pv[1], &wp, &ws);
        s.wantPos = wp; s.wantSize = ws;
        if (fabsf(p[1] - wp) > 0.01f || fabsf(z[1] - ws) > 0.01f) {
            BFVec2 np = { p[0], wp }, nz = { z[0], ws };
            void *za[] = { &nz }, *pa[] = { &np };
            Invoke(sNtSetSize, t, za);
            Invoke(sNtSetPos, t, pa);
            if (sNtShift > 0) sNtMoved++;
        }
        if (sNtShift <= 0) s.have = false;
    }
}

static void Bp179Tick() {                          // after Bp177Tick
    TIMED(TrajTick());
    TIMED(NotchTick());
}

// Copy debug info's 1.7.9 line (the game's thread).
void BFTrajText(char *out, size_t n) {
    snprintf(out, n, "1.7.9 trajectory: on=%d (%s) holder=%d lines ours=%d/%d put=%d hidden by the game=%d back=%d | replay notch: on=%d inset %.0f of %.0f, shift %.1f, found %d, moved %d",
             gBF.trajCustom, sTjWhy, sTjHolder.get() != nullptr, sTjLine[0].st.ours, sTjLine[1].st.ours, sTjPut, sTjHidden, sTjBack,
             gBF.replayNotch, sNtInset, sNtScreen, sNtShift, sNtFound, sNtMoved);
}
