// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.8.2: custom balls (imported from a maker's product page) and Real core.
// Research: docs/BALL_IMPORT.md, VERIFIED_NOTES.md 11c; design: docs/superpowers/specs/2026-12-07-custom-ball-import-design.md.
//  - The library: BFDataDir()/balls/balls.json (each ball's spec sheet) plus <id>_sheet.png and <id>_icon.png. The menu
//    imports on its own thread (the platform fetches the page and the photo; BFBallParse / BFBallBuild here do the rest).
//  - In Practice only, each library ball is a device-only ball in your arsenal: a copy of a store entry under its own
//    id (900000 + its number, not for sale, no skin file) holding the mapped numbers, owned the way the game's own custom
//    ball inventory owns one (InventoryItemHolder.CloneShopBall + AddItem). They leave the inventory when you leave
//    Practice (and the game's local copy is saved without them), and any left over from a crash go at the next start.
//  - Its look: our sheet handed to the ball in your hand and to its ball on the rack (LoadDLCContentTexture.textureLoaded),
//    and our picture on its arsenal cell (BallCell's LoadDLCIconuGUI RawImage); its store entry has no skin ids of its own.
//  - Real core (gBF.realCore, Practice): the ball in play gets its real RG / differential in the store entry's
//    RGmin / RGmax (the game rebuilds the inertia from them on every reset), and an asymmetric core its third axis in
//    the Rigidbody's inertia tensor (the game never sets one). Store entries are put back when you leave or turn it off.
#include "BallCores.h"
#include "BallImport.h"
#include "BallTexture.h"
#include <atomic>
#include <map>
#include <mutex>

enum { CB_SHOP_BASE = 900000, CB_MAX = 24 };

struct CbEntry { int id = 0; BPBallSpec spec; BPBallGame game; };

static std::mutex sCbMx;                      // the library, shared with the menu's thread
static std::vector<CbEntry> sCbList;
static bool sCbListRead = false;
static std::atomic<int> sCbVersion{ 1 };     // bumped by every change to the library
static BPBallSpec sCbPending;                 // the page read last (BFBallParse), waiting for its photo
static bool sCbHavePending = false;

static Str CbDir() { return BFDataDir() + "/balls"; }
static Str CbFile(int id, const char *what) { return Fmt("%s/%d_%s.png", CbDir(), id, what); }

static void CbReadLocked() {                  // balls.json -> sCbList (once)
    if (sCbListRead) return;
    sCbListRead = true;
    std::vector<uint8_t> raw;
    if (!ReadFile(CbDir() + "/balls.json", raw)) return;
    bool ok = false;
    Json j = Json::Parse(Str(raw.begin(), raw.end()), &ok);
    for (const Json &b : j["balls"].items()) {
        CbEntry e;
        e.id = b["id"].i();
        e.spec = BPBallSpecFrom(b["spec"]);
        e.game = BPBallMap(e.spec);
        if (e.id > 0 && e.id < 1000) sCbList.push_back(e);
    }
}

static bool CbWriteLocked() {
    Json j = Json::Obj(), arr = Json::Arr();
    for (const CbEntry &e : sCbList) {
        Json b = Json::Obj();
        b.set("id", e.id);
        b.set("spec", BPBallSpecJson(e.spec));
        arr.push(b);
    }
    j.set("balls", arr);
    MakeDirs(CbDir());
    Str t = j.Dump();
    return WriteFile(CbDir() + "/balls.json", t.data(), t.size());
}

static Json CbSummary(const BPBallSpec &s, const BPBallGame &g) {   // what the menu shows for a ball
    static const char *grits[] = { "500", "1000", "2000", "3000", "4000" };
    Json j = Json::Obj();
    j.set("name", s.name); j.set("brand", s.brand); j.set("url", s.url);
    j.set("coverstock", s.coverstock); j.set("coverType", s.coverType); j.set("finish", s.finish); j.set("core", s.core);
    j.set("rg", s.rg); j.set("diff", s.diff); j.set("asym", s.asym);
    j.set("hook", g.hook); j.set("length", g.length); j.set("power", g.power);
    j.set("grit", grits[g.polishing < 0 || g.polishing > 4 ? 2 : g.polishing]);
    j.set("cover", BPCoverName(g.cover));
    j.set("line", Fmt("Hook %g, Length %g, Power %d, %s grit | RG %.3f, diff %.3f%s | %s", g.hook, g.length, g.power,
                      grits[g.polishing < 0 || g.polishing > 4 ? 2 : g.polishing], s.rg, s.diff,
                      s.asym > 0 ? Fmt(", asym %.3f", s.asym).c_str() : "", BPCoverName(g.cover)));
    return j;
}

// ---- the menu's side (any thread)

// The address to fetch for a product link (a Shopify store's product: its .json).
Str BFBallFetchUrl(const Str &link) { return BPBallFetchUrl(link); }

// Reads a fetched page; on success it waits for its photo (BFBallBuild). JSON: ok, error, image, and the summary.
Str BFBallParse(const Str &url, const Str &body) {
    BPBallSpec s;
    bool ok = BPParseBallPage(body, url, s);
    Json j = ok ? CbSummary(s, BPBallMap(s)) : Json::Obj();
    j.set("ok", Json::Bool_(ok));
    j.set("error", s.error);
    j.set("image", s.image);
    std::lock_guard<std::mutex> g(sCbMx);
    sCbPending = s;
    sCbHavePending = ok;
    return j.Dump();
}

// The photo of the page read last (RGBA, rows top to bottom): builds the ball's sheet and icon, adds it to the library.
Str BFBallBuild(const uint8_t *rgba, int w, int h) {
    Json j = Json::Obj();
    BPBallSpec s;
    {
        std::lock_guard<std::mutex> g(sCbMx);
        if (!sCbHavePending) { j.set("ok", Json::Bool_(false)); j.set("error", "read a ball's page first"); return j.Dump(); }
        s = sCbPending;
    }
    BPImage photo;
    if (rgba && w > 16 && h > 16 && (size_t)w * h <= 4096u * 4096u) {
        photo.make(w, h);
        memcpy(photo.px.data(), rgba, photo.px.size());
    }
    BPBallLook look;
    if (photo.w == 0 || !BPBallLookFrom(photo, look)) {
        j.set("ok", Json::Bool_(false));
        j.set("error", "couldn't find the ball in its picture");
        return j.Dump();
    }
    const float front[3] = { 0, 0, -1 }, up[3] = { 0, 1, 0 };   // the photo's front opposite the finger holes
    BPImage sheet = BPBallSheet(look, front, up, false);
    BPImage icon = BPBallIcon(photo);
    std::vector<uint8_t> sp = BPPngRGBA(sheet.px.data(), sheet.w, sheet.h), ip = BPPngRGBA(icon.px.data(), icon.w, icon.h);
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    int id = 0;
    for (const CbEntry &e : sCbList) {
        if (e.spec.url == s.url) id = e.id;   // the same page again: replaced
    }
    if (!id) {
        if ((int)sCbList.size() >= CB_MAX) { j.set("ok", Json::Bool_(false)); j.set("error", Fmt("the library holds %d balls; remove one first", (int)CB_MAX)); return j.Dump(); }
        for (const CbEntry &e : sCbList) id = std::max(id, e.id);
        id++;
    }
    MakeDirs(CbDir());
    if (!WriteFile(CbFile(id, "sheet"), sp.data(), sp.size()) || !WriteFile(CbFile(id, "icon"), ip.data(), ip.size())) {
        j.set("ok", Json::Bool_(false));
        j.set("error", "couldn't save the ball's picture");
        return j.Dump();
    }
    CbEntry e;
    e.id = id;
    e.spec = s;
    e.game = BPBallMap(s);
    bool replaced = false;
    for (CbEntry &o : sCbList) if (o.id == id) { o = e; replaced = true; }
    if (!replaced) sCbList.push_back(e);
    CbWriteLocked();
    sCbHavePending = false;
    sCbVersion++;
    j = CbSummary(e.spec, e.game);
    j.set("ok", Json::Bool_(true));
    j.set("id", id);
    j.set("solid", Json::Bool_(look.solid));
    j.set("logo", look.logoPixels);
    BFLog("custom ball %d: %s (%s), %s; look: %s, logo %d px", id, e.spec.name.c_str(), e.spec.brand.c_str(),
          CbSummary(e.spec, e.game)["line"].str().c_str(), look.solid ? "one colour" : "pattern", look.logoPixels);
    return j.Dump();
}

// The library for the menu: [{id, name, brand, line, ...}].
Str BFBallListJson() {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    Json arr = Json::Arr();
    for (const CbEntry &e : sCbList) {
        Json j = CbSummary(e.spec, e.game);
        j.set("id", e.id);
        arr.push(j);
    }
    return arr.Dump();
}

void BFBallRemove(int id) {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    for (size_t i = 0; i < sCbList.size(); i++)
        if (sCbList[i].id == id) {
            sCbList.erase(sCbList.begin() + i);
            remove(CbFile(id, "sheet").c_str());
            remove(CbFile(id, "icon").c_str());
            CbWriteLocked();
            sCbVersion++;
            BFLog("custom ball %d removed", id);
            return;
        }
}

// ---- the game's side (Unity's thread)

struct CbLive {                // a library ball in the game
    int id = 0;
    BPBallSpec spec;
    BPBallGame game;
    ObjRef shop, item;         // our store entry and our owned ball
    Ref tex, icon;             // its sheet and its arsenal picture as Texture2Ds
    int texTries = 0, iconTries = 0;
};
static std::vector<CbLive> sCbLive;
static int sCbLiveVersion = 0;
static bool sCbCleaned = false;
static bool sCbPresent = false;               // our balls are in the inventory now
static int sCbAdds = 0, sCbRemovals = 0, sCbLeftovers = 0, sCbSkins = 0, sCbIcons = 0, sCbFails = 0;
static Str sCbLastError;

static void *CbHolder() { return ReadStaticObj(N.ih_instance, N.ItemHolder, "_instance"); }
static void *CbInventory(void *holder) {      // ItemHolder._inventory (InventoryItemHolder)
    static int off = -2;
    if (off == -2) off = holder ? FieldOffset(ClassOf(holder), "_inventory") : -2;
    return holder && off >= 0 ? At<void *>(holder, off) : nullptr;
}

static int CbOff(void *obj, const char *name) { return obj ? FieldOffset(ClassOf(obj), name) : -1; }
static void CbSetF(void *obj, const char *name, float v) { int o = CbOff(obj, name); if (o >= 0) At<float>(obj, o) = v; }
static void CbSetI(void *obj, const char *name, int v) { int o = CbOff(obj, name); if (o >= 0) At<int>(obj, o) = v; }

// The item the game holds for a store id (or null).
static void *CbItemByShop(void *holder, int shopId) {
    static const MethodInfo *m = nullptr;
    if (!m && holder) m = FindMethod(ClassOf(holder), "GetItemByShopId", 1, nullptr, nullptr);
    if (!m) return nullptr;
    void *a[] = { &shopId };
    return Invoke(m, holder, a);
}

static void CbInventoryChanged(void *holder, bool save) {   // the rack and arsenal refresh; the local copy saved
    bool ok = false;
    if (save) if (const MethodInfo *s = FindMethod(ClassOf(holder), "Save", 0, nullptr, nullptr)) Invoke(s, holder, nullptr, &ok);
    if (const MethodInfo *u = FindMethod(ClassOf(holder), "HandleInventoryItemUpdated", 0, nullptr, nullptr)) Invoke(u, holder, nullptr, &ok);
}

// The ball in your hand isn't ours any more: the game's current ball becomes another owned ball.
static void CbLeaveCurrent(void *holder) {
    void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (!cur || N.item_itemId < 0) return;
    int sid = At<int>(cur, N.item_itemId);
    if (sid <= CB_SHOP_BASE || sid > CB_SHOP_BASE + 999) return;
    void *inv = CbInventory(holder);
    int io = inv ? CbOff(inv, "_items") : -1;
    void *dict = io >= 0 ? At<void *>(inv, io) : nullptr;
    int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
    Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
    void *other = nullptr;
    for (int i = 0; ents && co >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents) && !other; i++) {
        const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;   // Entry<int, mdl_Item>
        void *v = *(const int *)e >= 0 ? *(void *const *)(e + 16) : nullptr;
        if (!v || Str(ClassName(ClassOf(v)) ? ClassName(ClassOf(v)) : "") != "mdl_Item_Ball") continue;
        int s2 = At<int>(v, N.item_itemId);
        if (s2 <= CB_SHOP_BASE || s2 > CB_SHOP_BASE + 999) other = v;
    }
    typedef void (*SetFn)(void *, void *);
    SetFn set = (SetFn)Api("il2cpp_field_static_set_value");
    if (set && N.inv_currentBall) set(N.inv_currentBall, other);
}

// Takes our balls out (leaving Practice) or any left over from an earlier run.
static void CbRemoveAll(bool leftovers) {
    void *holder = CbHolder(), *inv = CbInventory(holder);
    if (!holder || !inv) return;
    const MethodInfo *rem = FindMethod(ClassOf(inv), "TryRemoveItem", 1, nullptr, nullptr);
    if (!rem) return;
    CbLeaveCurrent(holder);
    int n = 0;
    for (int id = 1; id <= (leftovers ? 64 : 999); id++) {
        if (!leftovers) {
            bool ours = false;
            for (CbLive &l : sCbLive) ours |= l.id == id && l.item.get();
            if (!ours) continue;
        }
        void *it = CbItemByShop(holder, CB_SHOP_BASE + id);
        if (!it) continue;
        void *a[] = { it };
        if (InvokeBool(rem, inv, a, false)) n++;
    }
    void *list = ShopItemsList();   // and our store entries
    const MethodInfo *lrem = list ? FindMethod(ClassOf(list), "Remove", 1, nullptr, nullptr) : nullptr;
    for (CbLive &l : sCbLive) {
        void *s = l.shop.get();
        if (s && lrem) { void *a[] = { s }; Invoke(lrem, list, a); }
        l.shop.set(nullptr);
        l.item.set(nullptr);
    }
    if (n) CbInventoryChanged(holder, true);
    if (leftovers) sCbLeftovers += n; else sCbRemovals += n;
    if (n) BFLog("custom balls: %d %s", n, leftovers ? "left over from an earlier run taken out" : "taken out (left Practice)");
}

// A store ball to copy: Ion Max if it's there (power 7, 2000 grit, like every ball since 2021), else one like it.
static void *CbTemplate() {
    void *list = ShopItemsList();
    ListView lv;
    if (!list || !ReadList(list, lv)) return nullptr;
    void *best = nullptr;
    for (int i = 0; i < lv.size; i++) {
        void *it = lv.items[i];
        if (!it || Str(ClassName(ClassOf(it)) ? ClassName(ClassOf(it)) : "") != "mdl_Shop_Item_Ball") continue;
        int io = CbOff(it, "itm_id");
        int sid = io >= 0 ? At<int>(it, io) : 0;
        if (sid > CB_SHOP_BASE) continue;
        if (sid == 301) return it;
        int po = CbOff(it, "power");
        if (!best && po >= 0 && At<float>(it, po) == 7.f) best = it;
    }
    return best;
}

static void CbApplyNumbers(CbLive &l, void *shop) {   // our store entry's numbers (Real core decides the RG)
    CbSetF(shop, "hook", l.game.hook);
    CbSetF(shop, "lenght", l.game.length);
    CbSetF(shop, "power", (float)l.game.power);
    CbSetI(shop, "polishing", l.game.polishing);
    bool real = gBF.realCore;
    CbSetF(shop, "RGmin", real ? l.game.rgMin : 2.53f);
    CbSetF(shop, "RGmax", real ? l.game.rgMax : 2.57f);
    CbSetF(shop, "RGmax1", real ? l.game.rgInt : 2.57f);
}

// Our store entry and owned ball for a library ball (Practice, at the rack or the screens above it).
static bool CbAdd(CbLive &l, void *tmpl) {
    void *holder = CbHolder(), *inv = CbInventory(holder), *list = ShopItemsList();
    typedef int32_t (*SizeFn)(void *);
    SizeFn instSize = (SizeFn)Api("il2cpp_class_instance_size");
    if (!holder || !inv || !list || !tmpl || !instSize) { sCbLastError = "the game's inventory isn't ready"; return false; }
    Il2CppClass *k = ClassOf(tmpl);
    void *shop = NewObject(k);
    int sz = instSize(k);
    if (!shop || sz <= 16) { sCbLastError = "couldn't make a store entry"; return false; }
    memcpy((char *)shop + 16, (char *)tmpl + 16, sz - 16);   // every field after the object header
    int sid = CB_SHOP_BASE + l.id;
    CbSetI(shop, "itm_id", sid);
    int no = CbOff(shop, "itm_name");
    if (no >= 0) At<void *>(shop, no) = NewString(l.spec.name.c_str());
    CbSetI(shop, "ifs", 0);   // not for sale
    // its own, empty skin list: the game loads no sheet and no icon for it (ours go on in CbSkinTick)
    void *links = N.si_dlcLink >= 0 ? At<void *>(tmpl, N.si_dlcLink) : nullptr;
    if (links) {
        Il2CppClass *lk = ClassOf(links);
        void *mine = NewObject(lk);
        const MethodInfo *ctor = FindMethod(lk, ".ctor", 0, nullptr, nullptr);
        bool made = false;
        if (mine && ctor) Invoke(ctor, mine, nullptr, &made);
        if (made) At<void *>(shop, N.si_dlcLink) = mine;
    }
    CbApplyNumbers(l, shop);
    const MethodInfo *ladd = FindMethod(ClassOf(list), "Add", 1, nullptr, nullptr);
    bool ok = false;
    void *a1[] = { shop };
    if (ladd) Invoke(ladd, list, a1, &ok);
    if (!ok) { sCbLastError = "couldn't add the store entry"; return false; }
    l.shop.set(shop);
    const MethodInfo *clone = FindMethod(ClassOf(inv), "CloneShopBall", 2, nullptr, nullptr);
    const MethodInfo *addItem = FindMethod(ClassOf(inv), "AddItem", 1, nullptr, nullptr);
    int pid = 0;
    void *a2[] = { shop, &pid };
    void *item = clone ? (void *)Invoke(clone, inv, a2, &ok) : nullptr;
    if (!item || !addItem) { sCbLastError = "CloneShopBall failed"; return false; }
    void *a3[] = { item };
    Invoke(addItem, inv, a3, &ok);
    if (!ok) { sCbLastError = "AddItem failed"; return false; }
    l.item.set(item);
    sCbAdds++;
    return true;
}

static void *CbLoadPng(const Str &path) {   // a PNG file as a Texture2D (the game's own LoadImage)
    if (!N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    std::vector<uint8_t> png;
    if (!ReadFile(path, png) || png.empty()) return nullptr;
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
    return tex;
}

static void *CbTexture(CbLive &l) {           // the ball's sheet, made once from its PNG
    void *t = l.tex.get();
    if (t || l.texTries >= 3) return t;
    l.texTries++;
    t = CbLoadPng(CbFile(l.id, "sheet"));
    l.tex.set(t);
    return t;
}

static void *CbIcon(CbLive &l) {              // its arsenal picture
    void *t = l.icon.get();
    if (t || l.iconTries >= 3) return t;
    l.iconTries++;
    t = CbLoadPng(CbFile(l.id, "icon"));
    l.icon.set(t);
    return t;
}

static CbLive *CbLiveForShopId(int sid) {
    for (CbLive &l : sCbLive) if (CB_SHOP_BASE + l.id == sid) return &l;
    return nullptr;
}

// The realistic-oil cover of a library ball by its name, or -1 (RealisticOil.inc asks this first).
static int CbCoverFor(const Str &name) {
    for (CbLive &l : sCbLive) if (l.spec.name == name) return l.game.cover;
    return -1;
}

// Our sheet on the ball in your hand and on our balls on the rack.
static void CbSkinTick() {
    if (sFrame % 10 != 0) return;
    void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    CbLive *mine = (cur && N.item_itemId >= 0) ? CbLiveForShopId(At<int>(cur, N.item_itemId)) : nullptr;
    if (mine) {
        void *tex = CbTexture(*mine), *rpt = sRPT.get();
        int offs[2] = { N.rpt_sphereRender, N.rpt_sphere };
        for (int i = 0; tex && rpt && i < 2; i++) {
            void *comp = offs[i] >= 0 ? GetCompInChildren(At<void *>(rpt, offs[i]), N.tLoadDLCTex) : nullptr;
            if (comp) { ApplySkinIfNeeded(comp, tex, -1); sCbSkins++; }
        }
    }
    // the arsenal's cells (Bowling.GUI.BallCell: Id = the owned ball's id, its LoadDLCIconuGUI's RawImage)
    static Il2CppClass *cellK = nullptr;
    static const MethodInfo *setTex = nullptr, *setEnabled = nullptr, *setActive = nullptr;
    static bool looked = false;
    if (!looked) {
        looked = true;
        setEnabled = Meth(FindClass("UnityEngine", "Behaviour"), "set_enabled", 1);
        setActive = Meth(N.GameObject, "SetActive", 1);
        cellK = FindClass("Bowling.GUI", "BallCell");
        if (!cellK) cellK = FindClass("", "BallCell");
        Il2CppClass *raw = FindClass("UnityEngine.UI", "RawImage");
        setTex = raw ? Meth(raw, "set_texture", 1) : nullptr;
    }
    if (cellK && setTex && sFrame % 30 == 0) {
        Il2CppArray *cells = FindAll(TypeOf(cellK));
        for (size_t i = 0; i < Len(cells); i++) {
            void *cell = Elem(cells, i);
            if (!Alive(cell)) continue;
            int io = CbOff(cell, "<Id>k__BackingField"), lo = CbOff(cell, "_loadedIcon");
            if (io < 0 || lo < 0) break;
            int id = At<int>(cell, io);
            for (CbLive &l : sCbLive) {
                void *it = l.item.get();
                if (!it || (id != At<int>(it, N.item_baseId) && id != CB_SHOP_BASE + l.id)) continue;
                void *icon = At<void *>(cell, lo), *pic = Alive(icon) ? At<void *>(icon, CbOff(icon, "picture")) : nullptr, *tex = CbIcon(l);
                if (!Alive(pic) || !tex) continue;
                void *a[] = { tex };
                Invoke(setTex, pic, a);   // our picture, shown (the game's loader would wait for a file it has none of)
                bool on = true, off = false;
                void *e[] = { &on };
                if (setEnabled) Invoke(setEnabled, pic, e);
                int go = CbOff(icon, "loading");
                void *spin = go >= 0 ? At<void *>(icon, go) : nullptr;
                void *f[] = { &off };
                if (setActive && Alive(spin)) Invoke(setActive, spin, f);
                sCbIcons++;
            }
        }
    }
    void *invd = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    int ro = invd ? CbOff(invd, "_ballRenderersOnReturner") : -1;
    void *dict = ro >= 0 ? At<void *>(invd, ro) : nullptr;   // Dictionary<int, GameObject>: by the owned ball's id
    int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
    Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
    for (int i = 0; ents && co >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents); i++) {
        const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;
        if (*(const int *)e < 0) continue;
        int key = *(const int *)(e + 8);
        void *go = *(void *const *)(e + 16);
        for (CbLive &l : sCbLive) {
            void *it = l.item.get();
            if (!it || !Alive(go)) continue;
            if (key != At<int>(it, N.item_baseId) && key != CB_SHOP_BASE + l.id) continue;
            void *comp = GetCompInChildren(go, N.tLoadDLCTex), *tex = CbTexture(l);
            if (comp && tex) { ApplySkinIfNeeded(comp, tex, -1); sCbSkins++; }
        }
    }
}

// ---- Real core

struct CbOrig { float rgMin, rgMax, rgMax1; };
static std::map<void *, CbOrig> sCbCoreOrig;   // store entries Real core changed, with what they had
static ObjRef sCbCoreShops[64];
static int sCbCoreWrites = 0, sCbTensorSets = 0;
static Str sCbCoreLine = "-";

static void CbCoreRestore() {
    for (auto &kv : sCbCoreOrig) {
        CbSetF(kv.first, "RGmin", kv.second.rgMin);
        CbSetF(kv.first, "RGmax", kv.second.rgMax);
        CbSetF(kv.first, "RGmax1", kv.second.rgMax1);
    }
    if (!sCbCoreOrig.empty()) BFLog("real core: %d store entries put back", (int)sCbCoreOrig.size());
    sCbCoreOrig.clear();
    for (ObjRef &r : sCbCoreShops) r.set(nullptr);
}

static void CbCoreTick(bool practice) {
    if (!practice || !gBF.realCore) { if (!sCbCoreOrig.empty()) CbCoreRestore(); return; }
    void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    void *shop = cur ? ShopItemOf(cur) : nullptr;
    if (!shop) return;
    float rgMin, rgMax, rgInt;
    CbLive *mine = N.item_itemId >= 0 ? CbLiveForShopId(At<int>(cur, N.item_itemId)) : nullptr;
    Str name = Text(At<void *>(shop, N.shop_name));
    if (mine) { rgMin = mine->game.rgMin; rgMax = mine->game.rgMax; rgInt = mine->game.rgInt; }
    else if (const BPBallCore *c = BPBallCoreFor(name.c_str())) { rgMin = c->rg; rgMax = c->rg + c->diff; rgInt = rgMax - c->asym; }
    else { sCbCoreLine = name + ": no real core known (the game's 2.53 / 2.57)"; return; }
    if (!mine && !sCbCoreOrig.count(shop)) {
        int a = CbOff(shop, "RGmin"), b = CbOff(shop, "RGmax"), c1 = CbOff(shop, "RGmax1");
        if (a < 0 || b < 0 || c1 < 0 || sCbCoreOrig.size() >= 64) return;
        sCbCoreOrig[shop] = { At<float>(shop, a), At<float>(shop, b), At<float>(shop, c1) };
        sCbCoreShops[sCbCoreOrig.size() - 1].set(shop);   // kept alive while changed
        sCbCoreWrites++;
    }
    if (!mine) { CbSetF(shop, "RGmin", rgMin); CbSetF(shop, "RGmax", rgMax); CbSetF(shop, "RGmax1", rgInt); }
    sCbCoreLine = Fmt("%s: RG %.3f / %.3f / %.3f", name.c_str(), rgMin, rgMax, rgInt);
    // the intermediate axis: the game sets (Imax, Imax, Imin); an asymmetric core gets (Imax, Iint, Imin)
    if (rgMax - rgInt < 0.0005f) return;
    static const MethodInfo *getT = nullptr, *setT = nullptr, *getM = nullptr;
    if (!getT) { getT = Meth(N.Rigidbody, "get_inertiaTensor", 0); setT = Meth(N.Rigidbody, "set_inertiaTensor", 1); getM = Meth(N.Rigidbody, "get_mass", 0); }
    void *rb = BallBody();
    if (!rb || !getT || !setT || !getM) return;
    bool ok = false;
    Il2CppObject *bt = Invoke(getT, rb, nullptr, &ok);
    if (!ok || !bt) return;
    float t[3];
    memcpy(t, Unbox(bt), sizeof(t));
    Il2CppObject *bm = Invoke(getM, rb, nullptr, &ok);
    float m = (ok && bm) ? *(float *)Unbox(bm) : -1.f;
    if (m <= 0) return;
    float iInt = m * powf(rgInt * 0.0254f, 2.f);
    if (fabsf(t[0] - t[1]) > t[0] * 1e-4f) return;   // not the game's fresh (Imax, Imax, Imin): set already
    t[1] = iInt;
    void *a[] = { t };
    Invoke(setT, rb, a, &ok);
    if (ok) sCbTensorSets++;
}

// Every frame: the library into the game in Practice, out of it otherwise; the look; Real core.
static void CustomBallsTick() {
    if (!sSettled) return;
    void *holder = CbHolder();
    if (!holder) return;
    if (!sCbCleaned) { sCbCleaned = true; CbRemoveAll(true); }   // a crash in Practice can leave ours in the local copy
    bool practice = InPracticeOil();
    CbCoreTick(practice);
    int ver = sCbVersion.load();
    if (ver != sCbLiveVersion) {                   // the library changed: take ours out, read it again
        if (sCbPresent) { CbRemoveAll(false); sCbPresent = false; }
        std::lock_guard<std::mutex> g(sCbMx);
        CbReadLocked();
        sCbLive.clear();
        for (const CbEntry &e : sCbList) { CbLive l; l.id = e.id; l.spec = e.spec; l.game = e.game; sCbLive.push_back(l); }
        sCbLiveVersion = ver;
    }
    if (!practice) {
        if (sCbPresent) { CbRemoveAll(false); sCbPresent = false; }
        return;
    }
    if (!sCbPresent && !sCbLive.empty() && (sLoc == LOC_UPPER_SCREEN || sLoc == LOC_BALL_RETURNER) && sFrame % 30 == 0) {
        void *tmpl = CbTemplate();
        int added = 0;
        for (CbLive &l : sCbLive) {
            if (CbItemByShop(holder, CB_SHOP_BASE + l.id)) continue;
            if (CbAdd(l, tmpl)) added++;
            else { sCbFails++; BFLog("custom ball %d: %s", l.id, sCbLastError.c_str()); }
        }
        sCbPresent = true;
        if (added) { CbInventoryChanged(holder, false); BFLog("custom balls: %d in the arsenal (Practice)", added); }
    }
    if (sCbPresent) {
        for (CbLive &l : sCbLive) if (void *s = l.shop.get()) CbApplyNumbers(l, s);   // follows Real core
        CbSkinTick();
    }
}

// Copy debug info's line.
static Str CustomBallsLine() {
    return Fmt("1.8.2 custom balls: library %d, in the arsenal %d (added %d, taken out %d, left over %d, fails %d%s%s) | "
               "look checks %d, arsenal pictures %d | real core %s: %s, entries changed %d (writes %d), tensor axes set %d",
               (int)sCbLive.size(), sCbPresent ? (int)sCbLive.size() : 0, sCbAdds, sCbRemovals, sCbLeftovers, sCbFails,
               sCbLastError.empty() ? "" : ", last: ", sCbLastError.c_str(), sCbSkins, sCbIcons, gBF.realCore ? "on" : "off",
               sCbCoreLine.c_str(), (int)sCbCoreOrig.size(), sCbCoreWrites, sCbTensorSets);
}
