// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). The sweeper's banner stays in front of the bar (looks only).
// ---- the sweeper's banner stays in front of the bar (everywhere, looks only) ----
// After 1.6.8 put the banner in front of every part of the bar (as the scene data has it), a device still showed the
// bar's frame over both ends of it: blue and letters cut by the same straight lines, at the same place as before.
// Nothing in the scene's geometry, masks, materials or cameras explains it, and the bar (opaque) is drawn before the
// banner (world-space UI), so it can only hide it through the depth test. So while the sweeper is down in front of
// the pins (the banner less than 0.30 m above the lane; nothing is in front of it then), the banner's images draw
// without the depth test: a copy of the UI material with unity_GUIZTestMode = Always (8). Raised, they go back to
// the game's own material, so the banner can't show through anything above.
static bool RoOnLane();                          // obstacles on the lane (Ramps & obstacles, below)
static Ref sTopMat;
static Ref sTopImg[6];
static int sTopCount = 0, sTopOn = -1, sTopSets = 0;

static void BannerTopFind(void *logo, void *bar) {
    sTopCount = 0;
    bool ok = false;
    void *tr = Alive(logo) && N.GO_getTransform ? (void *)Invoke(N.GO_getTransform, logo, nullptr, &ok) : nullptr;
    int n = ok && tr ? InvokeInt(X.tr_childCount, tr, nullptr, 0) : 0;
    for (int i = 0; i < n && i < 5; i++) {                   // Fan, H2H, Text
        void *ia[] = { &i };
        void *ch = (void *)Invoke(X.tr_child, tr, ia, &ok);
        void *go = ok && ch ? (void *)Invoke(X.comp_go, ch, nullptr, &ok) : nullptr;
        void *ga[] = { TypeOf(X.Image) };
        void *img = ok && go ? (void *)Invoke(X.go_getComponent, go, ga, &ok) : nullptr;
        if (ok && Alive(img)) sTopImg[sTopCount++].set(img);
    }
    if (Alive(bar)) sTopImg[sTopCount++].set(bar);
}

static void BannerTopTick() {
    if (!sSettled) return;
    // The sweeper's banner only moves around a throw (the sweep, the pinsetter after it): every frame then, and
    // for 10 s after; a few times a second the rest of the time.
    static int lastPlay = -100000;
    if (sLoc == LOC_THROWING || sLoc == LOC_ON_PINDECK) lastPlay = sFrame;
    if (sFrame - lastPlay > 600 && sFrame % 10 != 0) return;
    void *panel = sBannerPanel.get();
    if (!Alive(panel) || sBannerLogoOff < 0x10) return;
    ExtraResolve();
    if (!X.gr_setMat || !X.mat_ctor || !X.mat_setInt || !X.gr_defaultMat || !X.tr_getPos || !X.tr_child || !X.go_getComponent || !X.comp_go) return;
    bool ok = false;
    void *tr = (void *)Invoke(N.Comp_getTransform, panel, nullptr, &ok);
    Il2CppObject *pb = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return;
    float height = ((BFVec3 *)Unbox(pb))->z;                // world up is +Z
    // Not while there are obstacles on the lane: a barstool, its pin or a gate stands in front of the banner, and
    // without the depth test the banner was drawn over them (1.7.6; giving the obstacles a later render queue didn't
    // help). The bar's frame may then cut the banner's ends again, as before 1.6.9, in that mode only.
    int want = height < 0.30f && !RoOnLane() ? 1 : 0;
    if (want == sTopOn && sFrame % 120 != 0) return;
    if (!sTopCount || sFrame % 120 == 0) {
        void *logo = At<void *>(panel, sBannerLogoOff);
        void *bar = sBannerBarOff >= 0x10 ? At<void *>(panel, sBannerBarOff) : nullptr;
        BannerTopFind(logo, bar);
    }
    void *mat = sTopMat.get();
    if (want && !Alive(mat)) {
        void *base = (void *)Invoke(X.gr_defaultMat, nullptr, nullptr, &ok);
        Il2CppObject *m = ok && base ? NewObject(X.Material) : nullptr;
        void *ma[] = { base };
        ok = false;
        if (m) Invoke(X.mat_ctor, m, ma, &ok);
        if (!ok) return;
        int always = 8;                                       // CompareFunction.Always
        void *sa[] = { NewString("unity_GUIZTestMode"), &always };
        Invoke(X.mat_setInt, m, sa);
        DontUnload(m);
        sTopMat.set(m);
        mat = m;
    }
    for (int i = 0; i < sTopCount; i++) {
        void *img = sTopImg[i].get();
        if (!Alive(img)) continue;
        void *cur = X.gr_getMat ? (void *)Invoke(X.gr_getMat, img, nullptr) : nullptr;
        bool isTop = cur && cur == mat;
        if (want && !isTop) { void *a[] = { mat }; Invoke(X.gr_setMat, img, a); sTopSets++; }
        else if (!want && isTop) { void *a[] = { nullptr }; Invoke(X.gr_setMat, img, a); sTopSets++; }
    }
    sTopOn = want;
}
