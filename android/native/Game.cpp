// BowlingPlus's game side on Android. The game logic is the shared code in src/shared (the same files iOS runs, in the
// same order); this file adds what only Android has. Runs on Unity's main thread (Jni.cpp).
#include "BFShared.h"
#include "Il2Cpp.h"
#include <atomic>

#include "shared/Core.inc"
#include "shared/PinTurn.inc"
#include "shared/PinImage.inc"
#include "shared/SpeedSpinSpare.inc"
#include "shared/Skins.inc"
#include "shared/EngineMethods.inc"
#include "shared/Banner.inc"
#include "shared/PinPhysics.inc"
#include "shared/GameModes.inc"
#include "shared/BPTexture.inc"
#include "shared/SkinInHand.inc"
#include "shared/Startup.inc"
#include "shared/HighFps.inc"
#include "shared/ArsenalOrder.inc"
#include "shared/ArsenalSearch.inc"
#include "shared/OilLane.inc"
#include "shared/OilMirror.inc"
#include "shared/OilInvisible.inc"
#include "shared/OilCustom.inc"
#include "shared/OilColors.inc"
#include "shared/PlayTools.inc"
#include "shared/RealisticOil.inc"
#include "shared/Trajectory.inc"
#include "shared/YourShot.inc"
#include "shared/OilLibrary.inc"
#include "shared/PinTap.inc"
#include "shared/MainLoop.inc"
#include "shared/DebugInfo.inc"

// ===========================================================================
// Android only: what the shared code asks each platform for (declared at the top of src/shared/Core.inc)
// ===========================================================================
static Str PictureDir() { return BFDataDir(); }     // files/BowlingPlus

// The APK's assets folder, as Unity reads it: "jar:file://<apk>!/assets"
static Str StreamingAssetsDir() { return N.App_streaming ? Text(Invoke(N.App_streaming, nullptr, nullptr)) : Str(); }

// Android has no Info.plist switch: a screen with a fast mode can use it (BP.java asks the window for it)
static const char *FpsBlocked() { return nullptr; }

// Runs on Unity's thread while the app is in front; Android has no "protected data" lock
static void AppState(bool *foreground, bool *dataLocked) { *foreground = true; *dataLocked = false; }

static void RunGuarded(void (*body)()) { body(); }

// iOS watches the game's saved data being emptied (SavedDataWatch.mm); Android's game data isn't shared with ours
Str BFSavedDataLine(void) { return Str(); }
Str BFRingerLine(void) { return Str(); }     // (Android's ringer doesn't mute media sound)

bool BFGamePinToFile(const Str &path) {           // the game's current pin picture (for the pin library), Unity's thread
    std::vector<uint8_t> png;
    if (!sSettled || !GamePinPNG(png)) return false;
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(png.data(), 1, png.size(), f) == png.size();
    fclose(f);
    return ok;
}


// The camera cut-out's safe top and the screen's height in dp,
// sent by the Java side (BP.reportInsets) through Jni.cpp "insets"; 0 without a cut-out (or when the game doesn't
// draw under it)
static std::atomic<float> sNtTopDp{ 0 }, sNtHeightDp{ 0 };
void BFSetTopInset(float top, float height) { sNtTopDp = top; sNtHeightDp = height; }
static bool NtTopInset(float *top, float *height) {
    *top = sNtTopDp.load();
    *height = sNtHeightDp.load();
    return *height > 0;
}


// ---- the emulator trial's menu tools (Android only; TestBridge: "ui" lists the buttons on screen with their labels,
// "click <name or label>" presses one through its own onClick, as a tap on it would). Nothing calls them on a phone.
static struct {
    bool looked;
    Il2CppClass *btn, *txt, *tmp;
    const MethodInfo *go, *txtGet, *tmpGet, *onClick, *invoke, *interact;
} sTU;

// The UI names, looked up until they're all found (an early call, at the login screen, used to latch a miss forever:
// every later ui / click answered "names missing").
static void TestUiLook() {
    if (sTU.looked) return;
    sTU.btn = FindClass("UnityEngine.UI", "Button");
    sTU.txt = FindClass("UnityEngine.UI", "Text");
    sTU.tmp = FindClass("TMPro", "TMP_Text");
    sTU.go = Meth(FindClass("UnityEngine", "Component"), "get_gameObject", 0);
    sTU.txtGet = sTU.txt ? Meth(sTU.txt, "get_text", 0) : nullptr;
    sTU.tmpGet = sTU.tmp ? Meth(sTU.tmp, "get_text", 0) : nullptr;
    sTU.onClick = sTU.btn ? Meth(sTU.btn, "get_onClick", 0) : nullptr;
    sTU.invoke = Meth(FindClass("UnityEngine.Events", "UnityEvent"), "Invoke", 0);
    Il2CppClass *sel = FindClass("UnityEngine.UI", "Selectable");
    sTU.interact = sel ? Meth(sel, "IsInteractable", 0) : nullptr;
    sTU.looked = sTU.btn && sTU.go && sTU.onClick && sTU.invoke;
}

static Str TestUiLabel(void *go) {
    if (sTU.txt && sTU.txtGet) {
        void *t = GetCompInChildren(go, TypeOf(sTU.txt));
        Str s = t ? Text(Invoke(sTU.txtGet, t, nullptr)) : Str();
        if (!s.empty()) return s;
    }
    if (sTU.tmp && sTU.tmpGet) {
        void *t = GetCompInChildren(go, TypeOf(sTU.tmp));
        if (t) return Text(Invoke(sTU.tmpGet, t, nullptr));
    }
    return Str();
}

// Each active button on screen: "name | label" (one per line).
Str BFTestUi() {
    TestUiLook();
    if (!sTU.btn || !sTU.go || !N.GO_activeInHierarchy) return "no UnityEngine.UI.Button";
    Il2CppArray *all = FindAll(TypeOf(sTU.btn));
    Str out;
    int n = 0;
    for (size_t i = 0; i < Len(all) && n < 120; i++) {
        void *b = Elem(all, i);
        void *go = Alive(b) ? (void *)Invoke(sTU.go, b, nullptr) : nullptr;
        if (!Alive(go) || !InvokeBool(N.GO_activeInHierarchy, go, nullptr, false)) continue;
        bool can = !sTU.interact || InvokeBool(sTU.interact, b, nullptr, true);
        Str label = TestUiLabel(go);
        for (char &c : label) if (c == '\n' || c == '\r') c = ' ';
        out += NameOf(go) + " | " + label + (can ? "" : " (not interactable)") + "\n";
        n++;
    }
    return Fmt("%d buttons on screen\n", n) + out;
}

// The game's tutorial through its own methods (Bowling.GUI.TutorialManager.Instance): "state" (in it, stage, step),
// "popup" (PopupClick: Jason's "Tap to continue"), "close" (closeTutorial), "skip" (SkipTutorial).
Str BFTestTutorial(const Str &what) {
    Il2CppClass *k = FindClass("Bowling.GUI", "TutorialManager");
    if (!k) return "no TutorialManager";
    void *tm = nullptr;
    if (FieldInfo *inst = StaticField(k, "Instance")) StaticRead(inst, &tm);
    if (!Alive(tm)) return "no TutorialManager.Instance";
    auto state = [&]() -> Str {
        const MethodInfo *in = Meth(k, "IsInTutorial", 0), *sg = Meth(k, "get_Stage", 0), *sp = Meth(k, "get_Step", 0);
        int stage = -99, step = -99;
        bool ok = false;
        Il2CppObject *b = sg ? Invoke(sg, tm, nullptr, &ok) : nullptr;
        if (ok && b) stage = *(int *)Unbox(b);
        b = sp ? Invoke(sp, tm, nullptr, &ok) : nullptr;
        if (ok && b) step = *(int *)Unbox(b);
        return Fmt("in tutorial %d, stage %d, step %d", in ? (int)InvokeBool(in, tm, nullptr, false) : -1, stage, step);
    };
    const char *m = what == "popup" ? "PopupClick" : what == "close" ? "closeTutorial" : what == "skip" ? "SkipTutorial" : nullptr;
    if (!m) return state();
    const MethodInfo *mi = Meth(k, m, 0);
    if (!mi) return Str("no TutorialManager.") + m;
    bool ok = false;
    Invoke(mi, tm, nullptr, &ok);
    return Str(m) + (ok ? " done" : " failed") + "; " + state();
}

// Press the first active button with that name (or label).
Str BFTestClick(const Str &want) {
    TestUiLook();
    if (!sTU.btn || !sTU.go || !sTU.onClick || !sTU.invoke || !N.GO_activeInHierarchy) return "can't click: names missing";
    Il2CppArray *all = FindAll(TypeOf(sTU.btn));
    for (size_t i = 0; i < Len(all); i++) {
        void *b = Elem(all, i);
        void *go = Alive(b) ? (void *)Invoke(sTU.go, b, nullptr) : nullptr;
        if (!Alive(go) || !InvokeBool(N.GO_activeInHierarchy, go, nullptr, false)) continue;
        Str name = NameOf(go), label = TestUiLabel(go);
        if (name != want && label != want) continue;
        bool ok = false;
        void *ev = Invoke(sTU.onClick, b, nullptr, &ok);
        if (!ok || !Alive(ev)) return "no onClick on " + name;
        Invoke(sTU.invoke, ev, nullptr, &ok);
        return "clicked " + name + " (" + label + ")" + (ok ? "" : " - failed");
    }
    return "no button on screen called " + want;
}

// ---- the emulator trial's ball data (TestBridge "storeBalls"; nothing calls it on a phone): every store ball with every
// field the game keeps for it (the catalog comes from the game's server), the friction tables the game builds from its
// text assets (GameParams' BallOilHeight[]), and the Client.Core.Constants numbers its physics uses. Research for the
// custom ball import: the same balls' spec sheets against what the game made of them.
typedef void *(*TfFieldsFn)(void *, void **);
typedef const char *(*TfNameFn)(void *);
typedef size_t (*TfOffsetFn)(void *);
typedef const void *(*TfTypeFn)(void *);
typedef char *(*TfTypeNameFn)(const void *);
typedef int (*TfFlagsFn)(void *);
typedef void *(*TfParentFn)(void *);
typedef void (*TfFreeFn)(void *);
typedef void (*TfStaticFn)(void *, void *);
typedef void *(*TfClassFromTypeFn)(const void *);
typedef bool (*TfIsEnumFn)(const void *);
static struct { bool looked; TfFieldsFn fields; TfNameFn name; TfOffsetFn offset; TfTypeFn type; TfTypeNameFn typeName; TfFlagsFn flags;
                TfParentFn parent; TfFreeFn freeFn; TfStaticFn staticGet; TfClassFromTypeFn classFromType; TfIsEnumFn isEnum; } sTf;

static bool TestFieldsLook() {
    if (!sTf.looked) {
        sTf.looked = true;
        sTf.fields = (TfFieldsFn)Api("il2cpp_class_get_fields");
        sTf.name = (TfNameFn)Api("il2cpp_field_get_name");
        sTf.offset = (TfOffsetFn)Api("il2cpp_field_get_offset");
        sTf.type = (TfTypeFn)Api("il2cpp_field_get_type");
        sTf.typeName = (TfTypeNameFn)Api("il2cpp_type_get_name");
        sTf.flags = (TfFlagsFn)Api("il2cpp_field_get_flags");
        sTf.parent = (TfParentFn)Api("il2cpp_class_get_parent");
        sTf.freeFn = (TfFreeFn)Api("il2cpp_free");
        sTf.staticGet = (TfStaticFn)Api("il2cpp_field_static_get_value");
        sTf.classFromType = (TfClassFromTypeFn)Api("il2cpp_class_from_type");
        sTf.isEnum = (TfIsEnumFn)Api("il2cpp_class_is_enum");
    }
    return sTf.fields && sTf.name && sTf.offset && sTf.type && sTf.typeName && sTf.flags;
}

static Str TestFields(void *obj, Il2CppClass *k, bool statics);

static Str TestValue(const Str &t, const unsigned char *p) {   // one field's value, by its C# type name
    auto vec = [&](int n, const unsigned char *q) {
        Str s = "(";
        for (int i = 0; i < n; i++) s += Fmt(i ? ",%.4g" : "%.4g", ((const float *)q)[i]);
        return s + ")";
    };
    if (t == "System.Single") return Fmt("%.6g", *(const float *)p);
    if (t == "System.Double") return Fmt("%.6g", *(const double *)p);
    if (t == "System.Int32" || t == "System.UInt32") return Fmt("%d", *(const int *)p);
    if (t == "System.Int64") return Fmt("%lld", (long long)*(const int64_t *)p);
    if (t == "System.Boolean" || t == "System.Byte") return Fmt("%d", (int)*p);
    if (t == "System.String") return "\"" + Text(*(void *const *)p) + "\"";
    if (t == "UnityEngine.Vector2") return vec(2, p);
    if (t == "UnityEngine.Vector3") return vec(3, p);
    if (t == "UnityEngine.Color" || t == "UnityEngine.Vector4" || t == "UnityEngine.Quaternion") return vec(4, p);
    if (t == "UnityEngine.Vector3[]" || t == "System.Single[]" || t == "System.Int32[]") {
        Il2CppArray *a = *(Il2CppArray *const *)p;
        if (!a) return "null";
        Str s = "[";
        size_t n = Len(a);
        for (size_t i = 0; i < n && i < 40; i++) {
            const unsigned char *e = (const unsigned char *)Data(a);
            if (i) s += " ";
            if (t == "UnityEngine.Vector3[]") s += vec(3, e + 12 * i);
            else if (t == "System.Single[]") s += Fmt("%.4g", ((const float *)e)[i]);
            else s += Fmt("%d", ((const int *)e)[i]);
        }
        return s + (n > 40 ? " ...]" : "]");
    }
    if (t.find("List`1[System.Int32]") != Str::npos || t.find("List<System.Int32>") != Str::npos) {
        void *l = *(void *const *)p;
        if (!l) return "null";
        int io = FieldOffset(ClassOf(l), "_items"), so = FieldOffset(ClassOf(l), "_size");
        Il2CppArray *a = io >= 0 ? At<Il2CppArray *>(l, io) : nullptr;
        int n = so >= 0 ? At<int>(l, so) : 0;
        Str s = "[";
        for (int i = 0; a && i < n && (size_t)i < Len(a); i++) s += Fmt(i ? " %d" : "%d", ((int *)Data(a))[i]);
        return s + "]";
    }
    if (t.find("Trajectory[]") != Str::npos) {   // a store ball's mdl_Ball_Trajectory[]: each one's fields, in braces
        Il2CppArray *a = *(Il2CppArray *const *)p;
        if (!a) return "null";
        Str s = "[";
        for (size_t i = 0; i < Len(a) && i < 8; i++) {
            void *e = ((void **)Data(a))[i];
            s += Str(i ? " {" : "{") + (e ? TestFields(e, ClassOf(e), false) : Str("null")) + "}";
        }
        return s + "]";
    }
    if (t.size() && t.back() == ']') { Il2CppArray *a = *(Il2CppArray *const *)p; return a ? Fmt("array(%d)", (int)Len(a)) : Str("null"); }
    return *(void *const *)p ? "obj" : "null";   // (other classes and structs: only whether it's set)
}

// "name=value ..." for every instance field of obj (parents first), or of k's static fields when obj is null.
static Str TestFields(void *obj, Il2CppClass *k, bool statics) {
    if (!TestFieldsLook() || !k) return "(no field api)";
    std::vector<Il2CppClass *> chain;
    for (Il2CppClass *c = k; c && sTf.parent && chain.size() < 8; c = (Il2CppClass *)sTf.parent(c)) chain.insert(chain.begin(), c);
    if (chain.empty()) chain.push_back(k);
    Str out;
    for (Il2CppClass *c : chain) {
        void *iter = nullptr;
        while (void *f = sTf.fields(c, &iter)) {
            int fl = sTf.flags(f);
            bool st = (fl & 0x10) != 0, literal = (fl & 0x40) != 0;
            if (literal || st != statics) continue;
            const void *ty = sTf.type(f);
            char *tn = sTf.typeName(ty);
            Str t = tn ? tn : "?";
            if (tn && sTf.freeFn) sTf.freeFn(tn);
            if (sTf.classFromType && sTf.isEnum) { void *fc = sTf.classFromType(ty); if (fc && sTf.isEnum(fc)) t = "System.Int32"; }   // the game's enums: 4-byte ints
            alignas(8) unsigned char buf[512] = { 0 };   // a static struct is copied whole
            const unsigned char *p;
            if (st) { if (!sTf.staticGet) continue; sTf.staticGet(f, buf); p = buf; }
            else p = (const unsigned char *)obj + sTf.offset(f);
            out += Str(out.empty() ? "" : " ") + sTf.name(f) + "=" + TestValue(t, p);
        }
    }
    return out;
}

Str BFTestStoreBalls() {
    Str out;
    void *list = ShopItemsList();
    ListView lv;
    int balls = 0, styles = 0;
    if (list && ReadList(list, lv)) {
        for (int i = 0; i < lv.size; i++) {
            void *it = lv.items[i];
            if (!it) continue;
            Il2CppClass *k = ClassOf(it);
            Str cn = ClassName(k) ? ClassName(k) : "";
            bool ball = cn == "mdl_Shop_Item_Ball", style = cn.find("Style") != Str::npos;
            if (!ball && !style) continue;
            (ball ? balls : styles)++;
            out += Str(ball ? "ball " : "style ") + TestFields(it, k, false) + "\n";
        }
    } else out += "no store list yet\n";
    out = Fmt("%d store balls, %d styles\n", balls, styles) + out;
    // the friction tables: GameParams' static BallOilHeight[] (one per ball type, each a table per polish)
    Il2CppClass *gp = N.GameParams;
    if (gp && TestFieldsLook()) {
        void *iter = nullptr;
        while (void *f = sTf.fields(gp, &iter)) {
            char *tn = sTf.typeName(sTf.type(f));
            Str t = tn ? tn : "";
            if (tn && sTf.freeFn) sTf.freeFn(tn);
            if (t != "BallOilHeight[]" || !(sTf.flags(f) & 0x10) || !sTf.staticGet) continue;
            Il2CppArray *arr = nullptr;
            sTf.staticGet(f, &arr);
            out += Fmt("GameParams.%s: %d ball types\n", sTf.name(f), (int)Len(arr));
            for (size_t b = 0; arr && b < Len(arr); b++) {
                void *boh = ((void **)Data(arr))[b];
                if (!boh) continue;
                int typeOff = FieldOffset(ClassOf(boh), "ballType"), tabOff = FieldOffset(ClassOf(boh), "oilToFriction");
                Il2CppArray *tabs = tabOff >= 0 ? At<Il2CppArray *>(boh, tabOff) : nullptr;
                for (size_t j = 0; tabs && j < Len(tabs); j++) {
                    void *o = ((void **)Data(tabs))[j];
                    if (o) out += Fmt("  ballType %d: %s\n", typeOff >= 0 ? At<int>(boh, typeOff) : -1, TestFields(o, ClassOf(o), false));
                }
            }
        }
    }
    out += "Client.Core.Constants (statics): " + TestFields(nullptr, N.Constants, true) + "\n";
    // The power table: BallDescription.GetMass reads Parser.StatsParser's Dictionary<int, mdl_Stats_Data> at the row
    // power + extra power + the player's strength. Every int-keyed dictionary among its statics (or its instance's
    // fields, if it keeps one), row by row, then the player's strength now.
    auto dict = [&](const char *name, const Str &t, void *d) {
        if (!d || t.find("Dictionary<System.Int32,") == Str::npos) return;
        Il2CppClass *dk = ClassOf(d);
        int eo = FieldOffset(dk, "_entries"), co = FieldOffset(dk, "_count");
        if (eo < 0) eo = FieldOffset(dk, "entries");
        if (co < 0) co = FieldOffset(dk, "count");
        Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(d, eo) : nullptr;
        int n = co >= 0 ? At<int>(d, co) : 0;
        out += Fmt("  %s: %d rows (%s)\n", name, n, t.c_str());
        bool objects = t.find(",System.") == Str::npos;   // Entry<int, a class>: hashCode, next, key, (pad), value
        for (int i = 0; objects && ents && i < n && (size_t)i < Len(ents); i++) {
            const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;
            if (*(const int *)e < 0) continue;   // a freed slot
            void *v = *(void *const *)(e + 16);
            out += Fmt("  [%d] ", *(const int *)(e + 8)) + (v ? TestFields(v, ClassOf(v), false) : Str("null")) + "\n";
        }
    };
    auto dicts = [&](Il2CppClass *k, void *obj) {
        void *iter = nullptr;
        while (void *f = sTf.fields(k, &iter)) {
            bool st = (sTf.flags(f) & 0x10) != 0;
            if (st != !obj || (st && !sTf.staticGet)) continue;
            char *tn = sTf.typeName(sTf.type(f));
            Str t = tn ? tn : "";
            if (tn && sTf.freeFn) sTf.freeFn(tn);
            void *v = nullptr;
            if (st) sTf.staticGet(f, &v);
            else v = At<void *>(obj, (int)sTf.offset(f));
            dict(sTf.name(f), t, v);
        }
    };
    if (Il2CppClass *sp = TestFieldsLook() ? FindClass("Parser", "StatsParser") : nullptr) {
        out += "Parser.StatsParser (statics): " + TestFields(nullptr, sp, true) + "\n";
        dicts(sp, nullptr);
        void *iter = nullptr;
        while (void *f = sTf.fields(sp, &iter)) {   // a singleton keeps the table in its instance
            if (!(sTf.flags(f) & 0x10) || !sTf.staticGet) continue;
            const void *ty = sTf.type(f);
            void *one = nullptr;
            if (sTf.classFromType && sTf.classFromType(ty) == (void *)sp) sTf.staticGet(f, &one);
            if (one) dicts(sp, one);
        }
    } else out += "no Parser.StatsParser\n";
    if (Il2CppClass *pm = FindClass("Managers", "PlayerManager")) {
        typedef uint32_t (*MFlagsFn)(const MethodInfo *, uint32_t *);
        MFlagsFn mflags = (MFlagsFn)Api("il2cpp_method_get_flags");
        const MethodInfo *gs = FindMethod(pm, "getCurrentStrength", 0, nullptr, nullptr);
        uint32_t iflags = 0;
        if (gs && mflags && (mflags(gs, &iflags) & 0x10)) out += Fmt("player strength now: %.4g\n", InvokeFloat(gs, nullptr, -1.f));
        else out += Str("player strength: ") + (gs ? "not a static method, not called" : "no getCurrentStrength") + "\n";
    }
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (inv) {
        Str all = TestFields(inv, ClassOf(inv), false), keep;
        for (const Str &w : StrSplit(all, " "))
            if (w.find("=obj") == Str::npos && w.find("=null") == Str::npos && w.find("=array(") == Str::npos) keep += w + " ";
        out += "InventaryData: " + keep + "\n";
    }
    return out;
}

// ---- the emulator trial's device-only ball (TestBridge "localBall [shop id]"; nothing calls it on a phone): a spike
// for the custom ball import. A copy of a store ball under a new id goes into the store list (not for sale), and an
// owned copy of it into the inventory the way the game's own custom ball inventory makes one (CloneShopBall, then
// AddItem). Answers what the game then finds by those ids, so the trial can go on to pick it and throw it.
static void *sTestLocalShop = nullptr, *sTestLocalItem = nullptr;
Str BFTestLocalBall(const Str &arg) {
    int tid = arg.empty() ? 301 : atoi(arg.c_str());
    void *holder = ReadStaticObj(N.ih_instance, N.ItemHolder, "_instance");
    void *list = ShopItemsList();
    if (!holder || !list) return "no ItemHolder / store list yet";
    ListView lv;
    if (!ReadList(list, lv)) return "store list unreadable";
    void *tmpl = nullptr;
    int idOff = -1, nameOff = -1, sellOff = -1;
    for (int i = 0; i < lv.size && !tmpl; i++) {
        void *it = lv.items[i];
        if (!it || Str(ClassName(ClassOf(it)) ? ClassName(ClassOf(it)) : "") != "mdl_Shop_Item_Ball") continue;
        idOff = FieldOffset(ClassOf(it), "itm_id");
        if (idOff >= 0 && At<int>(it, idOff) == tid) tmpl = it;
    }
    if (!tmpl) return Fmt("no store ball %d", tid);
    Il2CppClass *k = ClassOf(tmpl);
    nameOff = FieldOffset(k, "itm_name");
    sellOff = FieldOffset(k, "ifs");
    typedef void *(*NewFn)(void *);
    typedef int32_t (*SizeFn)(void *);
    NewFn objNew = (NewFn)Api("il2cpp_object_new");
    SizeFn instSize = (SizeFn)Api("il2cpp_class_instance_size");
    if (!objNew || !instSize) return "no il2cpp_object_new";
    Str out;
    if (!sTestLocalShop) {
        void *shop = objNew(k);
        int sz = instSize(k);
        memcpy((char *)shop + 16, (char *)tmpl + 16, sz - 16);   // every field after the object header
        At<int>(shop, idOff) = 900001;
        if (nameOff >= 0) At<void *>(shop, nameOff) = NewString("Zero Mercy (device only)");
        if (sellOff >= 0) At<int>(shop, sellOff) = 0;
        const MethodInfo *add = Meth(ClassOf(list), "Add", 1);
        void *a1[] = { shop };
        bool ok = false;
        if (add) Invoke(add, list, a1, &ok);
        out += Fmt("store copy of %d added as 900001: %s (size %d)\n", tid, ok ? "ok" : "FAILED", sz);
        if (ok) sTestLocalShop = shop;
    }
    int invOff = FieldOffset(N.ItemHolder, "_inventory");
    void *inv = invOff >= 0 ? At<void *>(holder, invOff) : nullptr;
    if (inv && sTestLocalShop && !sTestLocalItem) {
        const MethodInfo *clone = Meth(ClassOf(inv), "CloneShopBall", 2), *addItem = Meth(ClassOf(inv), "AddItem", 1);
        int pid = 0;
        void *a2[] = { sTestLocalShop, &pid };
        bool ok = false;
        void *item = clone ? (void *)Invoke(clone, inv, a2, &ok) : nullptr;
        out += Fmt("CloneShopBall: %s\n", item ? "ok" : "FAILED");
        if (item && addItem) {
            void *a3[] = { item };
            Invoke(addItem, inv, a3, &ok);
            out += Fmt("AddItem: %s\n", ok ? "ok" : "FAILED");
            if (ok) sTestLocalItem = item;
        }
        if (const MethodInfo *upd = Meth(N.ItemHolder, "HandleInventoryItemUpdated", 0)) Invoke(upd, holder, nullptr, &ok);
    }
    if (sTestLocalItem) out += "item: " + TestFields(sTestLocalItem, ClassOf(sTestLocalItem), false) + "\n";
    // what the game finds by those ids now
    if (const MethodInfo *byShop = Meth(N.ItemHolder, "GetShopItemById", 1)) {
        int sid = 900001;
        void *a[] = { &sid };
        out += Fmt("GetShopItemById(900001): %s\n", Invoke(byShop, holder, a) ? "found" : "null");
    }
    if (sTestLocalItem) {
        int iid = At<int>(sTestLocalItem, 0x10);
        if (const MethodInfo *byId = Meth(N.ItemHolder, "GetItemById", 1)) {
            void *a[] = { &iid };
            out += Fmt("GetItemById(%d): %s\n", iid, Invoke(byId, holder, a) ? "found" : "null");
        }
    }
    return out;
}
