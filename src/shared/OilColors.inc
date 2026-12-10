// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Show oil thickness: the oil drawn in colors by how thick it is (display only), and the oil report.
// ---- 5) show oil thickness (display only) ----
// GenerateRG16Texture bakes each cell's color from OilColorData: Gradient.Evaluate(oil / MaxHeight) ->
// RGBToHSV -> texture R = brightness, G = tint. The lane shader then does wood x mix(white, your oil
// color, G) x R. The game's gradient gives every cell above ~6 units the same tint (MaxHeight 100), so
// real patterns (about 10-70 units) all look one color. This swaps in a thickness scale over 0-75
// units (thicker = more tint and darker), redraws every pattern's picture, and puts the original back
// when turned off. Physics never reads the gradient.
static bool sThickSaved = false, sThickApplied = false;
static uint8_t sThickOrigKeys[8 * 20];
static int sThickOrigCount = 0, sThickRedrawNext = -1;
static float sThickOrigMax = 100;

static void HsvToRgb(float h, float s, float v, float out[3]) {
    float r = fabsf(h * 6 - 3) - 1, g = 2 - fabsf(h * 6 - 2), b = 2 - fabsf(h * 6 - 4);
    float c[3] = { fminf(fmaxf(r, 0), 1), fminf(fmaxf(g, 0), 1), fminf(fmaxf(b, 0), 1) };
    for (int i = 0; i < 3; i++) out[i] = v * (1 - s + s * c[i]);
}

static bool ThickApply(bool on) {
    void *cd = N.OG_colorData ? Invoke(N.OG_colorData, nullptr, nullptr) : nullptr;
    if (!Alive(cd) || !N.G_getKeys || !N.G_setKeys) return false;
    static int offG = -2, offM = -2;
    if (offG == -2) { offG = FieldOffset(ClassOf(cd), "OilGradient"); offM = FieldOffset(ClassOf(cd), "MaxHeight"); }
    if (offG < 0 || offM < 0) return false;
    void *grad = At<void *>(cd, offG);
    if (!grad) return false;
    Il2CppArray *keys = (Il2CppArray *)Invoke(N.G_getKeys, grad, nullptr);
    size_t n = Len(keys);
    if (n < 5 || n > 8) return false;             // this game's gradient has 5 color keys
    uint8_t *data = (uint8_t *)keys + 0x20;       // GradientColorKey { Color color; float time } = 20 bytes
    if (!sThickSaved) {
        memcpy(sThickOrigKeys, data, n * 20);
        sThickOrigCount = (int)n;
        sThickOrigMax = At<float>(cd, offM);
        sThickSaved = true;
    }
    if (on) {
        // { time, tint (S), brightness (V) }; hue doesn't matter, the shader uses your oil color
        static const float k[5][3] = { {0.00f, 0.00f, 1.00f}, {0.01f, 0.20f, 1.00f}, {0.25f, 0.45f, 0.97f},
                                       {0.55f, 0.75f, 0.85f}, {1.00f, 1.00f, 0.65f} };
        for (size_t i = 0; i < n; i++) {
            const float *kk = k[i < 5 ? i : 4];
            float rgb[3];
            HsvToRgb(0.6f, kk[1], kk[2], rgb);
            float *e = (float *)(data + i * 20);
            e[0] = rgb[0]; e[1] = rgb[1]; e[2] = rgb[2]; e[3] = 1; e[4] = kk[0];
        }
        At<float>(cd, offM) = 75.f;
    } else {
        if (sThickOrigCount != (int)n) return false;
        memcpy(data, sThickOrigKeys, n * 20);
        At<float>(cd, offM) = sThickOrigMax;
    }
    void *a[] = { keys };
    bool ok = false;
    Invoke(N.G_setKeys, grad, a, &ok);
    return ok;
}

static void ThickRedrawIndex(int idx) {          // redraw one pattern's cached picture with the current colors
    void *d = OilDescAt(idx);
    if (!d || !N.OG_genRG16 || !N.OG_texForId) return;
    OilDescOffsets(d);
    void *m = sOdMatrix >= 0 ? At<void *>(d, sOdMatrix) : nullptr;
    void *a1[] = { &idx };
    void *tex = Invoke(N.OG_texForId, nullptr, a1);
    if (!m || !Alive(tex)) return;
    void *a2[] = { m, &tex };                     // (float[,] oilMap, ref Texture2D tex): redrawn in place
    Invoke(N.OG_genRG16, nullptr, a2);
    SetOilWrap(tex);
}

static void OilThicknessTick() {                  // every 30 frames
    if (!sSettled) return;
    if (gBF.oilThickness != sThickApplied && ThickApply(gBF.oilThickness)) {
        sThickApplied = gBF.oilThickness;
        ThickRedrawIndex(OilSelected() - 1);      // the lane you're looking at first
        sThickRedrawNext = 0;                     // then every pattern, a few at a time
        BFLog("oil thickness colors %s", sThickApplied ? "on" : "off");
    }
    ListView lv;
    if (sThickRedrawNext < 0 || !OilList(lv)) return;
    for (int n = 0; n < 6 && sThickRedrawNext < lv.size; n++) ThickRedrawIndex(sThickRedrawNext++);
    if (sThickRedrawNext >= lv.size) sThickRedrawNext = -1;
}

// "Copy debug info" oil report: what the engine computed for the custom pattern next to what is on the
// lane right now, sampled every 5 ft on an outside (3), mid (10) and center (20) board.
static Str OilReport(bool live) {
    Str s;
    Json r = sLastKegel;
    sOilReportSource = !sCustomAppliedId.empty() ? "custom pattern, Kegel-accurate model" : "";
    int w = r["w"].i(), h = r["h"].i();
    const float *eg = r["grid"].fl ? r["grid"].fl->data() : nullptr;
    OilGrid lane = {};
    void *d = live ? CurrentOilDesc() : nullptr;
    if (d) { OilDescOffsets(d); if (sOdMatrix >= 0) GridOf(At<void *>(d, sOdMatrix), lane); }
    if (r.isNull() && !lane.data) return "";
    int lw = lane.data ? lane.w : w, lh = lane.data ? lane.h : h;
    s += Fmt("oil report: map %dx%d (%.2f rows/ft) | custom template #%d brush drop used %s (template %s) | %s | lane = pattern %d\n",
        lw, lh, lh / 60.0, sLastKegelBase, r.has("drop") ? r["drop"].str() : Str("-"), r.has("tdrop") ? r["tdrop"].str() : Str("-"),
        sOilReportSource, live ? OilSelected() : -1);
    std::vector<Str> fe, re;
    for (const Json &st : r["fwd"].items()) fe.push_back(Fmt("%.1f", st[4].f()));
    for (const Json &st : r["rev"].items()) re.push_back(Fmt("%.1f", st[4].f()));
    if (!r.isNull()) s += Fmt("  engine step ends: fwd %s | rev %s\n", StrJoin(fe, " "), StrJoin(re, " "));
    if (live) s += Fmt("  %s\n", KegelSelfCheck(OilSelected() - 1));
    s += "  ft: engine c3/c10/c20 | lane c3/c10/c20 (lane columns, 1 = bowler's right)\n";
    int b[3] = { 3, 10, 20 };
    for (int ft = 0; ft <= 45; ft += 5) {
        s += Fmt("  %2d:", ft);
        for (int k = 0; k < 3; k++) {
            int x = b[k] - 1, y = h > 0 ? (int)((ft + 0.5) * h / 60.0) : 0;
            s += Fmt(" %5.1f", (eg && x < w && y < h) ? eg[(size_t)x * h + y] : -1.f);
        }
        s += " |";
        for (int k = 0; k < 3; k++) {
            int x = b[k] - 1, y = (int)((ft + 0.5) * lh / 60.0);
            s += Fmt(" %5.1f", (lane.data && x < lane.w && y < lane.h) ? lane.data[(size_t)x * lane.h + y] : -1.f);
        }
        s += "\n";
    }
    return s;
}

void BFOilApplyHue(void) {                         // called by the color picker: the next frame shows it
    if (gBF.oilHue >= 0) sHueShown = gBF.oilHue;
}
