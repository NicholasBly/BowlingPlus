// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Last resort for the Match Up skins: the right look on the ball in your hand only.
// ---- last resort, ball in your hand only: Pearl if its file can't be linked, BP if it has no skin ----
static void *LoadPearlFrom(void *bundle) {
    if (!Alive(bundle) || !N.AB_LoadAsset || !N.tTexture2D) return nullptr;
    void *a[] = { NewString(kPearlAsset), N.tTexture2D };
    void *t = Invoke(N.AB_LoadAsset, bundle, a);
    return Alive(t) ? t : nullptr;
}

static void *LoadPearlTexture() {
    Il2CppArray *bundles = FindAllLoaded(N.tAssetBundle);      // 1) bundle already open?
    for (size_t i = 0; i < Len(bundles); i++) {
        void *b = Elem(bundles, i);
        Str nm = NameOf(b);
        if (StrHas(nm, "fulltextures")) {
            void *t = LoadPearlFrom(b);
            if (t) return t;
        }
    }
    if (N.AB_LoadFromFile && N.AB_Unload) {                    // 2) open it, copy the texture, close it
        Str path = StreamingAssetsDir() + "/AssetBundles/balls/fulltextures";
        void *a[] = { NewString(path.c_str()) };
        void *b = Invoke(N.AB_LoadFromFile, nullptr, a);
        if (Alive(b)) {
            void *t = LoadPearlFrom(b);
            bool unloadEverything = false;
            void *u[] = { &unloadEverything };
            Invoke(N.AB_Unload, b, u);
            if (t) return t;
        }
    }
    Il2CppArray *texs = FindAllLoaded(N.tTexture2D);            // 3) already in memory?
    for (size_t i = 0; i < Len(texs); i++) {
        void *t = Elem(texs, i);
        if (NameOf(t) == kPearlTexName) return t;
    }
    return nullptr;
}

static void *PearlTexture() {
    void *t = sPearlTex ? Target(sPearlTex) : nullptr;
    if (Alive(t)) return t;
    if (sPearlTex) { Release(sPearlTex); sPearlTex = 0; }
    double now = BFNow();
    if (sPearlTries >= 5 || now < sPearlNextTry) return nullptr;
    sPearlTries++;
    sPearlNextTry = now + 4;
    t = LoadPearlTexture();
    if (t) { DontUnload(t); sPearlTex = Keep(t); BFLog("Match Up Pearl sheet loaded (last resort)"); }
    return t;
}

static void *BPTexture() {
    void *t = sBPTex ? Target(sBPTex) : nullptr;
    if (Alive(t)) return t;
    if (sBPTex) { Release(sBPTex); sBPTex = 0; }
    if (sBPTries >= 3 || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    sBPTries++;
    std::vector<uint8_t> png = BFMakeMatchUpBPTexturePNG(512);
    if (png.empty()) return nullptr;
    Il2CppObject *tex = NewObject(N.Texture2D);
    if (!tex) return nullptr;
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    Invoke(N.T2D_ctor, tex, ca, &ok);
    if (!ok) return nullptr;
    Il2CppArray *bytes = NewArray(N.Byte, png.size());
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    sBPTex = Keep(tex);
    BFLog("Match Up BP look-alike skin created (last resort)");
    return tex;
}

static void *MaterialOf(void *go) {
    void *r = GetComp(go, N.tRenderer);
    return (r && N.R_getMaterial) ? (void *)Invoke(N.R_getMaterial, r, nullptr) : nullptr;
}

// Hands a texture to the ball's own LoadDLCContentTexture.textureLoaded(), the code the game
// runs when a skin finishes loading. switchId (0/1, -1 = keep) is the same "which half" flag.
static void ApplySkinIfNeeded(void *comp, void *tex, int switchId) {
    if (!Alive(comp) || !tex || N.ldt_toChange < 0 || !N.LDT_textureLoaded) return;
    Il2CppArray *targets = At<Il2CppArray *>(comp, N.ldt_toChange);
    if (!Len(targets)) return;
    void *mat0 = MaterialOf(Elem(targets, 0));
    if (!mat0) return;
    if (N.M_getMainTex && (void *)Invoke(N.M_getMainTex, mat0, nullptr) == tex) return;   // already showing it
    if (switchId >= 0 && N.ldt_objectID >= 0) At<int>(comp, N.ldt_objectID) = switchId;
    void *a[] = { tex };
    Invoke(N.LDT_textureLoaded, comp, a);
}

static Ref sHandComp[2];

static void InHandFallbackTick() {           // every frame, so a wrong skin never flashes
    if (!gBF.textureFix || !sSettled || sPearlFail == PF_WAITING) return;
    bool pearl = sCurSkin == SKIN_PEARL && !sPearlFixed && (sPearlFail == PF_NO_SHEET || sPearlFail == PF_LINK_FAILED);
    bool bp = sCurSkin == SKIN_BP && !sBPHasSkin;
    if (!pearl && !bp) return;
    void *tex = bp ? BPTexture() : PearlTexture();
    if (!tex) return;
    if (sFrame % 30 == 0 || !sHandComp[0].get()) {
        void *rpt = sRPT.get();
        if (!rpt) return;
        int offs[2] = { N.rpt_sphereRender, N.rpt_sphere };
        for (int i = 0; i < 2; i++)
            sHandComp[i].set(offs[i] >= 0 ? GetCompInChildren(At<void *>(rpt, offs[i]), N.tLoadDLCTex) : nullptr);
    }
    int sw = bp ? -1 : 0;   // Pearl = left half (texc 0); the BP look-alike has the same art on both halves
    void *first = sHandComp[0].get();
    if (first) ApplySkinIfNeeded(first, tex, sw);
    void *second = sHandComp[1].get();
    if (second && second != first) ApplySkinIfNeeded(second, tex, sw);
}
