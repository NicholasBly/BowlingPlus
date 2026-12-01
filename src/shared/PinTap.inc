// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Tap the game's pin layouts to pick pins (Practice).
// ---- tap the game's pin layouts to pick pins (Practice) ----
// Holding the ball, the top-right pin layout (MainMenuButtonMan.pinObj) shows which pins stand; in the overhead
// view of the ball return, the little screen under it (the "MonitorCollider" box) does. A tap on either opens
// the pin picker for this shot only.
static Ref sMmbm, sMonCol;
static Str sTapNote = "no tap yet";

static uint16_t StandingMask() {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return BF_ALL_PINS;
    Il2CppArray *kegs = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    size_t n = Len(kegs);
    if (!n || n > 32) return BF_ALL_PINS;
    bool *k = (bool *)Data(kegs);
    uint16_t m = 0;
    for (size_t i = 0; i < 10 && i < n; i++) if (k[i]) m |= (uint16_t)(1u << i);
    return m ? m : BF_ALL_PINS;
}
uint16_t BFStandingMask(void) { return StandingMask(); }   // for the Quick bar's Pick pins (game thread)

static bool ScreenWH(float &w, float &h) {
    if (!N.Scr_w || !N.Scr_h) return false;
    w = (float)InvokeInt(N.Scr_w, nullptr, nullptr, 0);
    h = (float)InvokeInt(N.Scr_h, nullptr, nullptr, 0);
    return w > 1 && h > 1;
}

static bool ProjectPoint(void *cam, Vec3 p, float &x, float &y) {      // world -> screen pixels (y up); false when behind the camera
    if (!Alive(cam) || !N.Cam_w2s) return false;
    void *a[] = { &p };
    bool ok = false;
    Il2CppObject *b = Invoke(N.Cam_w2s, cam, a, &ok);
    if (!ok || !b) return false;
    Vec3 q = *(Vec3 *)Unbox(b);
    if (q.z <= 0) return false;
    x = q.x; y = q.y;
    return true;
}

static void *WorldCameraFor(int layer) {           // the enabled camera that draws this layer to the screen, highest depth
    Il2CppArray *cams = N.Cam_all ? (Il2CppArray *)Invoke(N.Cam_all, nullptr, nullptr) : nullptr;
    void *best = nullptr;
    float bestDepth = -1e9f;
    for (size_t i = 0; i < Len(cams); i++) {
        void *c = Elem(cams, i);
        if (!Alive(c)) continue;
        if (N.Beh_enabled && !InvokeBool(N.Beh_enabled, c, nullptr, true)) continue;
        if (N.Cam_target && Invoke(N.Cam_target, c, nullptr)) continue;                    // draws into a texture, not the screen
        int mask = N.Cam_mask ? InvokeInt(N.Cam_mask, c, nullptr, -1) : -1;
        if (layer >= 0 && layer < 32 && !((mask >> layer) & 1)) continue;
        Il2CppObject *db = N.Cam_depth ? Invoke(N.Cam_depth, c, nullptr) : nullptr;
        float d = db ? *(float *)Unbox(db) : 0;
        if (d > bestDepth) { bestDepth = d; best = c; }
    }
    if (!best && N.Cam_main) { void *m = Invoke(N.Cam_main, nullptr, nullptr); if (Alive(m)) best = m; }
    return best;
}

// a UI object's rectangle on screen, as 0..1 of the screen with y up: {minU, minV, maxU, maxV}
static bool UiRectOnScreen(void *go, float r[4]) {
    if (!Alive(go) || !N.GO_getTransform || !N.RT_corners || !N.Vec3Cls || !N.GO_activeH) return false;
    if (!InvokeBool(N.GO_activeH, go, nullptr, false)) return false;
    void *tr = Invoke(N.GO_getTransform, go, nullptr);
    float sw, sh;
    if (!Alive(tr) || !ScreenWH(sw, sh)) return false;
    Il2CppArray *arr = NewArray(N.Vec3Cls, 4);
    if (!arr) return false;
    void *a[] = { arr };
    Invoke(N.RT_corners, tr, a);
    Vec3 *c = (Vec3 *)Data(arr);
    int mode = 0;
    void *cam = nullptr;
    void *cv = nullptr;
    if (N.GO_inParent && N.tCanvas) { void *ca[] = { N.tCanvas }; cv = Invoke(N.GO_inParent, go, ca); }
    if (Alive(cv)) {
        void *root = N.Cv_root ? Invoke(N.Cv_root, cv, nullptr) : cv;
        if (Alive(root)) cv = root;
        mode = N.Cv_mode ? InvokeInt(N.Cv_mode, cv, nullptr, 0) : 0;
        cam = (mode != 0 && N.Cv_cam) ? Invoke(N.Cv_cam, cv, nullptr) : nullptr;
    }
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < 4; i++) {
        float x = c[i].x, y = c[i].y;
        if (mode != 0 && Alive(cam) && !ProjectPoint(cam, c[i], x, y)) return false;      // overlay canvas: already pixels
        mnx = fminf(mnx, x); mxx = fmaxf(mxx, x); mny = fminf(mny, y); mxy = fmaxf(mxy, y);
    }
    r[0] = mnx / sw; r[1] = mny / sh; r[2] = mxx / sw; r[3] = mxy / sh;
    return r[2] > r[0] && r[3] > r[1];
}

// a collider's box on screen (the little screen under the ball return)
static bool ColliderRectOnScreen(void *col, float r[4]) {
    if (!Alive(col) || !N.Col_bounds) return false;
    void *go = GameObjectOf(col);
    float sw, sh;
    if (!Alive(go) || !ScreenWH(sw, sh)) return false;
    if (N.GO_activeH && !InvokeBool(N.GO_activeH, go, nullptr, false)) return false;
    bool ok = false;
    Il2CppObject *b = Invoke(N.Col_bounds, col, nullptr, &ok);
    if (!ok || !b) return false;
    const float *f = (const float *)Unbox(b);                       // Bounds: center xyz, extents xyz
    int layer = N.GO_layer ? InvokeInt(N.GO_layer, go, nullptr, -1) : -1;
    void *cam = WorldCameraFor(layer);
    if (!Alive(cam)) return false;
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < 8; i++) {
        Vec3 p = { f[0] + ((i & 1) ? f[3] : -f[3]), f[1] + ((i & 2) ? f[4] : -f[4]), f[2] + ((i & 4) ? f[5] : -f[5]) };
        float x, y;
        if (!ProjectPoint(cam, p, x, y)) return false;
        mnx = fminf(mnx, x); mxx = fmaxf(mxx, x); mny = fminf(mny, y); mxy = fmaxf(mxy, y);
    }
    r[0] = mnx / sw; r[1] = mny / sh; r[2] = mxx / sw; r[3] = mxy / sh;
    return r[2] > r[0] && r[3] > r[1];
}

static bool Inside(const float r[4], float u, float v) {            // with a little extra room for a fingertip
    float mx = (r[2] - r[0]) * 0.12f + 0.012f, my = (r[3] - r[1]) * 0.12f + 0.012f;
    return u >= r[0] - mx && u <= r[2] + mx && v >= r[1] - my && v <= r[3] + my;
}

// u, v: the tap as 0..1 of the screen, v up. Returns true when it opened the pin picker.
bool BFPinTapAt(float u, float v) {
    BFShotKeepTap();                                                 // 1.8.1: tap to skip with the camera at the line
    if (!N.ok || !sSettled || gBFSafeMode || !gBFStatus.offline || sMode != MODE_FUN || sInTutorial) return false;
    if (BFMenuPickerVisible() || BFMenuVisible()) return false;
    const char *what = nullptr;
    float r[4] = {};
    if (sLoc == LOC_START_POS) {                                     // holding the ball: the top-right layout
        void *m = sMmbm.get();
        if (!m && N.tMMBM) { m = FirstAlive(FindAll(N.tMMBM)); sMmbm.set(m); }
        if (m && N.mmbm_pinBack >= 0 && UiRectOnScreen(At<void *>(m, N.mmbm_pinBack), r) && Inside(r, u, v)) what = "top-right pin layout";
        else if (m && N.mmbm_pinObj >= 0 && UiRectOnScreen(At<void *>(m, N.mmbm_pinObj), r) && Inside(r, u, v)) what = "top-right pin layout";
    } else if (sLoc == LOC_BALL_RETURNER || sLoc == LOC_BOTTOM_MONITOR) {   // overhead of the ball return: the screen under it
        void *c = sMonCol.get();
        if (!c && N.tBoxCollider) {
            Il2CppArray *all = FindAll(N.tBoxCollider);
            for (size_t i = 0; i < Len(all) && !c; i++) {
                void *o = Elem(all, i);
                if (Alive(o) && NameOf(o) == "MonitorCollider") c = o;
            }
            sMonCol.set(c);
        }
        if (c && ColliderRectOnScreen(c, r) && Inside(r, u, v)) what = "screen under the ball return";
    }
    sTapNote = Fmt("loc=%d tap u=%.3f v=%.3f rect=%.2f,%.2f-%.2f,%.2f -> %s", sLoc, u, v, r[0], r[1], r[2], r[3], what ? what : "not on a pin layout");
    if (!what) return false;
    BFLog("pin layout tapped (%s): opening the pin picker for this shot", what);
    BFMenuShowPinPickerOneShot(StandingMask());
    return true;
}
