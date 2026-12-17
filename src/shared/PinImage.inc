// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Your own pin image: a picture on every pin (looks only).
// ---- your own pin image (looks only) ----
// Every pin (all lanes) shares one material, "pin_diff" (Legacy Shaders/Reflective/Diffuse), and the
// lane reflection uses "keg_d"; both show the pin image as _MainTex (the game's own is "pins1", 512 x
// 512, from the pins/fulltextures bundle; Pin Arsenal designs swap it). The player's square PNG is
// loaded into a Texture2D and set as those materials' main texture; whatever the game had is kept per
// material and put back when the switch goes off. If the game changes pins (Pin Arsenal), the new
// texture becomes the one to put back and the player's image goes on again.
// Besides the 10 real pins, the scene has more pin models: the ones the pinsetter carries down for a new
// rack (pinspotter joints), the pin deck, reflections and the Arsenal display. They all share
// InventaryData.pinMaterial / mirrorPinMaterial (InventaryData.ApplyTexturePins assigns them), so those
// two get the image too; otherwise every new rack came down with the game's pins and then popped.
// Materials already changed are re-checked every frame, so a reset by the game never shows.
Str BFPinImagePath(void) { return PictureDir() + "/pin_image.png"; }   // the picture the pin menu saved

static uintptr_t sPinImgTex = 0;
static double sPinImgStamp = -1;
static int sPinImgSize = 0, sPinImgFails = 0, sPinImgMats = 0;
static const int kPinMatMax = 16;
// (sInvData is declared with the pin-turn code above)
static ObjRef sPinMat[kPinMatMax];                // materials we changed
static uintptr_t sPinMatOrig[kPinMatMax];         // what each one showed before (strong handles)
static int sPinMatCount = 0;

static void *PinImageTexture() {
    Str path = BFPinImagePath();
    double stamp = 0;
    bool have = FileMTime(path, stamp);
    void *t = sPinImgTex ? Target(sPinImgTex) : nullptr;
    if (Alive(t) && have && stamp == sPinImgStamp) return t;
    if (!have || sPinImgFails >= 3 || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    std::vector<uint8_t> png;
    if (!ReadFile(path, png) || png.empty()) return nullptr;
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (bytes) memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!bytes || !InvokeBool(N.LoadImage, nullptr, la, false)) { sPinImgFails++; BFLog("pin image: couldn't load it"); return nullptr; }
    DontUnload(tex);
    if (sPinImgTex) Release(sPinImgTex);
    sPinImgTex = Keep(tex);
    sPinImgStamp = stamp;
    sPinImgFails = 0;
    bool isPng = png.size() > 24 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G';
    sPinImgSize = isPng ? (int)((uint32_t)png[16] << 24 | (uint32_t)png[17] << 16 | (uint32_t)png[18] << 8 | png[19]) : 0;   // its width
    BFLog("pin image loaded (%d px)", sPinImgSize);
    return tex;
}

static int PinMatIndex(void *mat) {
    for (int i = 0; i < sPinMatCount; i++) if (sPinMat[i].get() == mat) return i;
    return -1;
}

static void PinImageOn(void *mat, void *tex) {
    if (!Alive(mat)) return;
    void *cur = (void *)Invoke(N.M_getMainTex, mat, nullptr);
    if (cur == tex) return;
    int i = PinMatIndex(mat);
    if (i < 0) {
        if (sPinMatCount >= kPinMatMax) return;
        i = sPinMatCount++;
        sPinMat[i].set(mat);
        sPinMatOrig[i] = 0;
    }
    if (sPinMatOrig[i]) Release(sPinMatOrig[i]);  // the game's texture (it may have just changed pins)
    sPinMatOrig[i] = Alive(cur) ? Keep(cur) : 0;
    void *a[] = { tex };
    Invoke(N.M_setMainTex, mat, a);
}

static void PinImageRestore() {
    void *mine = sPinImgTex ? Target(sPinImgTex) : nullptr;
    for (int i = 0; i < sPinMatCount; i++) {
        void *mat = sPinMat[i].get();
        void *orig = sPinMatOrig[i] ? Target(sPinMatOrig[i]) : nullptr;
        if (Alive(mat) && Alive(orig) && (void *)Invoke(N.M_getMainTex, mat, nullptr) == mine) {
            void *a[] = { orig };
            Invoke(N.M_setMainTex, mat, a);
        }
        if (sPinMatOrig[i]) Release(sPinMatOrig[i]);
        sPinMatOrig[i] = 0;
        sPinMat[i].set(nullptr);
    }
    sPinMatCount = 0;
}

static Seek sInvDataSeek;                  // (InventaryData searches for the pin image, below)
static void PinImageTick() {
    if (!sSettled || !N.M_getMainTex || !N.M_setMainTex || !N.R_getSharedMat) return;
    bool full = sFrame % 30 == 10;   // (2.0.3: frame 10 of each half second, not 0 where the oil passes run)
    void *tex = nullptr;
    if (gBF.pinImage) tex = full ? PinImageTexture() : (sPinImgTex ? Target(sPinImgTex) : nullptr);
    if (!Alive(tex)) {
        if (full && sPinMatCount) { PinImageRestore(); BFLog("pin image off: the game's pins are back"); }
        if (full) sPinImgMats = 0;
        return;
    }
    for (int i = 0; i < sPinMatCount; i++) {      // every frame: the materials already showing it
        void *mat = sPinMat[i].get();
        if (Alive(mat) && (void *)Invoke(N.M_getMainTex, mat, nullptr) != tex) PinImageOn(mat, tex);
    }
    if (!full) return;
    void *inv = sInvData.get();                   // the pinsetter / pin deck / reflection / Arsenal pins
    if (!inv) { inv = SeekFirst(sInvDataSeek, N.tInvData, 120, 600); sInvData.set(inv); }
    if (inv) {
        if (N.inv_pinMat >= 0) PinImageOn(At<void *>(inv, N.inv_pinMat), tex);
        if (N.inv_mirrorMat >= 0) PinImageOn(At<void *>(inv, N.inv_mirrorMat), tex);
    }
    if (N.PinHolder && N.ph_pins >= 0) {          // the real pins
        for (int i = 0; i < 4; i++) {
            void *holder = sHolders[i].get();
            ListView lv;
            if (!holder || !ReadList(At<void *>(holder, N.ph_pins), lv)) continue;
            for (int p = 0; p < lv.size; p++) {
                void *pin = lv.items[p];
                if (!Alive(pin)) continue;
                int offs[3] = { N.pin_hq, N.pin_lq, N.pin_mirror };
                for (int k = 0; k < 3; k++) {
                    void *r = offs[k] >= 0 ? At<void *>(pin, offs[k]) : nullptr;
                    if (!Alive(r)) continue;
                    void *mat = (void *)Invoke(N.R_getSharedMat, r, nullptr);
                    if (Alive(mat)) PinImageOn(mat, tex);
                }
            }
        }
    }
    sPinImgMats = sPinMatCount;
}

Str BFPinImageStatus(void) {
    double m = 0;
    bool have = FileMTime(BFPinImagePath(), m);
    if (!have) return "No image yet. Get the wrap template, draw your design on it (2:1), then pick it.";
    if (!gBF.pinImage) return "Your image is saved. Turn the switch on to use it.";
    if (sPinImgFails >= 3) return "Couldn't load that image. Try picking it again (PNG or JPEG).";
    if (sPinImgMats > 0) return Fmt("On the pins now (%d px image).", sPinImgSize);
    return "Shows on the pins when a lane is on screen.";
}
