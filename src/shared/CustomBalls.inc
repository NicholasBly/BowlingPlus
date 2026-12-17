// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). 1.8.2: custom balls (imported from a maker's product page) and Real core.
// Research: docs/BALL_IMPORT.md, VERIFIED_NOTES.md 11c; design: docs/superpowers/specs/2026-12-07-custom-ball-import-design.md.
//  - The library: BFDataDir()/balls/balls.json (each ball's spec sheet, which one is in use, its release settings)
//    plus <id>_sheet.png / .rgba (the game's sheet; .rgba for the menu's preview), <id>_icon.png,
//    <id>_site.png / .rgba (the website's sheet, kept while your own picture is on), and <id>_base.rgba (the sheet
//    shown before it's drilled: the photo's front at (0, 0, -1); the game's sheet is it turned by the ball's drill,
//    BallDrill.h, so the design sits under the game's finger holes where the player put it). The menu imports on its own
//    thread: the platform fetches the page, the photo and (Storm) the turntable's frames; BFBallParse /
//    BFBallAddFrame / BFBallBuild here do the rest.
//  - One slot: the ball in use (BFBallSelect) is a device-only ball in your arsenal in Practice only: a copy of a
//    store entry under its own id (900000 + its number, not for sale) holding the mapped numbers, owned the way the
//    game's own custom ball inventory owns one (InventoryItemHolder.CloneShopBall + AddItem). It leaves the inventory
//    when you leave Practice (the game's local copy saved without it); one left over from a crash goes at the next
//    start. If the rack has no room for it, it waits in the arsenal (not on the rack) and the menu says so.
//  - Its look comes through the game's own loading: its sheet and picture are in the game's catalog
//    (ItemsVisualData) and texture cache (DLCMemoryCash) under ids 991000+, and its store entry's skin list names
//    them, so every renderer (rack, hand, the release screen, replays) gets ours at once, the way it gets any skin.
//  - Its release settings (style, axis tilt and rotation, RPM) are kept with it, so it comes back as you left it.
//  - Real core (gBF.realCore, Practice): the ball in play gets its real RG / differential in the store entry's
//    RGmin / RGmax (the game rebuilds the inertia from them on every reset), and an asymmetric core its third axis in
//    the Rigidbody's inertia tensor (the game never sets one). Store entries are put back when you leave or turn it off.
#include "BallClear.h"
#include "BallCores.h"
#include "BallDrill.h"
#include "BallImport.h"
#include "BallReadyMade.h"
#include "BallStoreNames.h"
#include "BallTexture.h"
#include <atomic>
#include <map>
#include <mutex>

enum { CB_SHOP_BASE = 900000, CB_MAX = 24, CB_DLC_BASE = 991000 };

struct CbRelease { bool set = false; int spin = 0; float tilt = 0, rot = 0, rpm = 0; };
struct CbEntry { int id = 0; BPBallSpec spec; BPBallGame game; bool custom = false, turntable = false; CbRelease rel; BPBallDrill drill; };

// The spec a ball rolls with: its pin's layout (the core's differential, BallDrill.h) and its surface (2.0.1's grit, in
// place of the box finish: the game's friction column, Length, the shine, realistic oil's grip).
static BPBallSpec CbSpecOf(const CbEntry &e) { return BPBallDrillSpec(e.spec, e.drill); }
// A ball's game numbers: from that spec.
static BPBallGame CbGameOf(const CbEntry &e) { return BPBallMap(CbSpecOf(e)); }

static std::mutex sCbMx;                      // the library, shared with the menu's thread
static std::vector<CbEntry> sCbList;
static int sCbActive = 0;                     // the ball in use (0 = none)
static std::atomic<int> sCbHeld{ 0 };        // 2.0.1: the custom ball the game has as your current ball (Practice; 0 none)
static int sCbNextId = 0;                     // the next library id (never one handed out before: BPNextBallId)
static bool sCbListRead = false;
static std::atomic<int> sCbVersion{ 1 };     // bumped by every change to the library
static std::atomic<int> sCbLookVersion{ 1 }; // bumped when a sheet changes (the game reloads its texture)
static BPBallSpec sCbPending;                 // the page read last (BFBallParse), waiting for its photo
static bool sCbHavePending = false;
static BPBallTurntable sCbFrames;             // its turntable frames, as they come
static int sCbFramesWanted = 0;
static std::vector<BPBallView> sCbViews;      // a ready-made ball's photos of its sides (BFBallReadyMade), as they come
static Str sCbStatus;                         // the menu's line about the ball in use (rack full...)
static std::vector<uint8_t> sCbPrev;          // the menu preview's sheet (RGBA 512) and whose it is
static int sCbPrevId = -1, sCbPrevLook = 0;
static std::vector<Str> sCbStoreLive;         // the game's store ball names (read on its thread), with the built-in list
static int sCbRefused = 0;                    // imports and picks refused: the game has that ball

// The store's name for the ball when the game already has it (else ""): such a ball isn't imported or used, since
// the player might not have it unlocked. The built-in list (BallStoreNames.h) and the game's own store as it loaded.
static Str CbInGameLocked(const BPBallSpec &s) {
    static const std::vector<Str> builtIn = BPStoreBallNames();
    Str m = BPBallInGame(s, builtIn);
    return m.empty() ? BPBallInGame(s, sCbStoreLive) : m;
}
// What the menu says when a ball is refused for being in the game.
static Str CbInGameText(const BPBallSpec &s, const Str &match) {
    return s.name + " is already in the game (the store's " + match + "), so it can't be a custom ball: custom balls are for balls the game doesn't have.";
}

static Str CbDir() { return BFDataDir() + "/balls"; }
static Str CbFile(int id, const char *what) { return Fmt("%s/%d_%s", CbDir(), id, what); }

static void CbReadLocked() {                  // balls.json -> sCbList (once)
    if (sCbListRead) return;
    sCbListRead = true;
    std::vector<uint8_t> raw;
    if (!ReadFile(CbDir() + "/balls.json", raw)) return;
    bool ok = false;
    Json j = Json::Parse(Str(raw.begin(), raw.end()), &ok);
    sCbActive = j["active"].i();
    sCbNextId = j["next"].i();
    bool activeFound = false;
    for (const Json &b : j["balls"].items()) {
        CbEntry e;
        e.id = b["id"].i();
        e.spec = BPBallSpecFrom(b["spec"]);
        e.drill = BPDrillFrom(b["drill"]);
        e.game = CbGameOf(e);
        e.custom = b["custom"].truthy();
        e.turntable = b["turntable"].truthy();
        const Json &r = b["release"];
        if (r.isObj()) { e.rel.set = true; e.rel.spin = r["spin"].i(); e.rel.tilt = r["tilt"].f(); e.rel.rot = r["rot"].f(); e.rel.rpm = r["rpm"].f(); }
        if (e.id > 0 && e.id < 1000) { sCbList.push_back(e); activeFound |= e.id == sCbActive; }
    }
    if (!j.has("active") && !sCbList.empty()) sCbActive = sCbList.back().id;   // 1.8.2 test builds: no choice saved yet
    else if (!activeFound) sCbActive = 0;
    for (const CbEntry &e : sCbList)            // imported before the game's balls were refused
        if (e.id == sCbActive && !CbInGameLocked(e.spec).empty()) sCbActive = 0;
}

static bool CbWriteLocked() {
    Json j = Json::Obj(), arr = Json::Arr();
    j.set("active", sCbActive);
    j.set("next", sCbNextId);
    for (const CbEntry &e : sCbList) {
        Json b = Json::Obj();
        b.set("id", e.id);
        b.set("spec", BPBallSpecJson(e.spec));
        if (e.custom) b.set("custom", Json::Bool_(true));
        if (e.turntable) b.set("turntable", Json::Bool_(true));
        if (e.drill.set) b.set("drill", BPDrillJson(e.drill));
        if (e.rel.set) {
            Json r = Json::Obj();
            r.set("spin", e.rel.spin); r.set("tilt", e.rel.tilt); r.set("rot", e.rel.rot); r.set("rpm", e.rel.rpm);
            b.set("release", r);
        }
        arr.push(b);
    }
    j.set("balls", arr);
    MakeDirs(CbDir());
    Str t = j.Dump();
    return WriteFile(CbDir() + "/balls.json", t.data(), t.size());
}

static CbEntry *CbFindLocked(int id) {
    for (CbEntry &e : sCbList) if (e.id == id) return &e;
    return nullptr;
}

static const char *CbGrit(int polishing) {
    static const char *grits[] = { "500", "1000", "2000", "3000", "4000" };
    return grits[polishing < 0 || polishing > 4 ? 2 : polishing];
}

static Json CbSummary(const BPBallSpec &s, const BPBallGame &g) {   // what the menu shows for a ball
    Json j = Json::Obj();
    j.set("name", s.name); j.set("brand", s.brand); j.set("url", s.url);
    j.set("coverstock", s.coverstock); j.set("coverType", s.coverType); j.set("finish", s.finish); j.set("core", s.core);
    j.set("durometer", s.durometer); j.set("flare", s.flare); j.set("lane", s.lane); j.set("reaction", s.reaction);
    j.set("rg", s.rg); j.set("diff", s.diff); j.set("asym", s.asym); j.set("rgAssumed", Json::Bool_(s.rgAssumed));
    j.set("rgAsk", Json::Bool_(BPBallAskRg(s)));   // ask for the 15 lb numbers: none on the page, or a light ball's
    if (BPBallAskRg(s))   // why, for the panel that opens after the import
        j.set("rgWhy", s.rgAssumed ? s.name + "'s page doesn't list them, so it has the game's usual 2.530 / 0.040 for now. Type the 15 lb numbers from its box or a review, or Cancel to keep those."
                                   : s.name + Fmt("'s page gives them for a %d lb ball (%.3f / %.3f). A 15 lb ball's RG is usually lower, which means a bit less hook and length. Type the 15 lb numbers from its box or a review, or Cancel to keep these.", s.specLb, s.rg, s.diff));
    j.set("hook", g.hook); j.set("length", g.length); j.set("power", g.power);
    j.set("grit", CbGrit(g.polishing));
    j.set("cover", BPCoverName(g.cover));
    j.set("line", Fmt("Hook %g, Length %g, Power %d, %s grit | RG %.3f, diff %.3f%s | %s", g.hook, g.length, g.power,
                      CbGrit(g.polishing), s.rg, s.diff, s.asym > 0 ? Fmt(", asym %.3f", s.asym).c_str() : "", BPCoverName(g.cover)));
    // the spec sheet as read, one "Label: value" per line, then what the game gets
    Str d;
    auto add = [&](const char *k, const Str &v) { if (!v.empty()) d += Str(k) + ": " + v + "\n"; };
    add("Coverstock", s.coverstock);
    add("Cover type", s.coverType);
    add("Finish", s.finish);
    add("Core", s.core);
    add("RG / differential", s.rgAssumed ? Fmt("%.3f / %.3f: the game's usual (the page has none; tap RG / diff to set them from the box)", s.rg, s.diff)
                                         : BPBallAskRg(s) ? Fmt("%.3f / %.3f, for a %d lb ball (a 15 lb ball's RG is usually lower; tap RG / diff to set its numbers)", s.rg, s.diff, s.specLb)
                                         : Fmt("%.3f / %.3f (15 lb)", s.rg, s.diff));
    add("Intermediate differential", s.asym > 0 ? Fmt("%.3f", s.asym) : Str());
    add("Durometer", s.durometer);
    add("Flare potential", s.flare);
    add("Lane condition", s.lane);
    add("Reaction", s.reaction);
    d += Fmt("In the game: Hook %g (%.2f), Length %g (%.2f), Power %d, %s grit column, %s for realistic oil\n",
             g.hook, g.hookRaw, g.length, g.lengthRaw, g.power, CbGrit(g.polishing), BPCoverName(g.cover));
    d += Fmt("Shine in the game: %d%% of a polished ball's reflection (from the finish)\n", (int)(BPBallShine(s) * 100 + 0.5f));
    d += Fmt("Real core: RG %.3f / %.3f / %.3f (low / high / intermediate axis)", g.rgMin, g.rgMax, g.rgInt);
    j.set("details", d);
    return j;
}

// ---- the menu's side (any thread)

// Ready-made: balls run through the texture pipeline and found good (src/BallReadyMade.h: links, and for a ball
// whose page can't be read its numbers and photo links; nothing of theirs ships with BowlingPlus). JSON [{name, url}].
Str BFBallPresetsJson() {
    Json a = Json::Arr();
    for (const BPReadyMade &p : kBPReadyMade) { Json j = Json::Obj(); j.set("name", p.name); j.set("url", p.url); a.push(j); }
    return a.Dump();
}

// RG and differential you type in for a library ball (the page had none, or you have better numbers): its game
// numbers follow, and the game gets them the next time it's in your arsenal. JSON {ok, error, line}.
Str BFBallSetRg(int id, float rg, float diff) {
    Json j = Json::Obj();
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    CbEntry *e = CbFindLocked(id);
    if (!e) { j.set("ok", Json::Bool_(false)); j.set("error", "that ball isn't in the library"); return j.Dump(); }
    if (!BPBallSetRg(e->spec, rg, diff)) {
        j.set("ok", Json::Bool_(false)); j.set("error", "RG goes from 2.300 to 2.900 and differential from 0.000 to 0.080"); return j.Dump();
    }
    e->game = CbGameOf(*e);
    CbWriteLocked();
    sCbVersion++;   // the game takes the ball out and puts it back with its new numbers
    Json sm = CbSummary(e->spec, e->game);
    j.set("ok", Json::Bool_(true)); j.set("line", sm["line"].str());
    return j.Dump();
}

// "Find a ball" in the menu (no browser needed): the brands in the built-in list (src/BallCatalog.h), as
// [{brand, count, turntables}], and a brand's balls or a search ("" brand: every brand) as [{brand, name, url,
// turntable, checked, exact (the search is its name)}], best first, without any ball the game has (the built-in list leaves them out; the store as
// it loaded catches new ones).
Str BFBallBrandsJson() {
    Json a = Json::Arr();
    for (const BPCatalogBrand &b : BPCatalogBrands()) {
        Json j = Json::Obj();
        j.set("brand", b.name); j.set("count", b.count); j.set("turntables", b.turntables);
        a.push(j);
    }
    return a.Dump();
}

Str BFBallFindJson(const Str &brand, const Str &query) {
    std::vector<BPFoundBall> found = BPCatalogFind(brand, query, 600);
    Json a = Json::Arr();
    std::lock_guard<std::mutex> g(sCbMx);
    for (const BPFoundBall &f : found) {
        BPBallSpec sp;
        sp.brand = f.brand; sp.name = f.name; sp.url = f.url;
        if (!sCbStoreLive.empty() && !BPBallInGame(sp, sCbStoreLive).empty()) continue;
        Json j = Json::Obj();
        j.set("brand", f.brand); j.set("name", f.name); j.set("url", f.url);
        j.set("turntable", Json::Bool_(f.turntable)); j.set("checked", Json::Bool_(f.checked)); j.set("exact", Json::Bool_(f.exact));
        a.push(j);
    }
    return a.Dump();
}

// The address to fetch for a product link (a Shopify store's product: its .json).
Str BFBallFetchUrl(const Str &link) { return BPBallFetchUrl(link); }

// Reads a fetched page; on success it waits for its photo (BFBallBuild), and its turntable frames if it has one
// (BFBallAddFrame first). JSON: ok, error, image, spin (frame address up to the number; "" if none), frames, summary.
Str BFBallParse(const Str &url, const Str &body) {
    BPBallSpec s;
    bool ok = BPParseBallPage(body, url, s);
    if (ok) {
        std::lock_guard<std::mutex> g(sCbMx);
        Str m = CbInGameLocked(s);
        if (!m.empty()) { ok = false; s.error = CbInGameText(s, m); sCbRefused++; BFLog("custom ball import refused: %s is the store's %s", s.name.c_str(), m.c_str()); }
    }
    Json j = ok ? CbSummary(s, BPBallMap(s)) : Json::Obj();
    j.set("ok", Json::Bool_(ok));
    j.set("error", s.error);
    j.set("image", s.image);
    j.set("spin", s.spinBase);
    j.set("frames", s.spinBase.empty() ? 0 : 30);   // Storm's viewer: 30 frames, <spin>00000.png ..
    if (ok && !BPStormWeightsUrl(s).empty()) {   // Storm-family: POST this for every weight's RG (then BFBallWeights)
        j.set("weightsUrl", BPStormWeightsUrl(s));
        j.set("weightsBody", BPStormWeightsBody(s));
    }
    std::vector<BPBallView> views;   // a ready-made ball whose page is read can have photos of its own (Venom Shock's front and back)
    if (ok && s.spinBase.empty() && !BPReadyMadeViewsInto(url, j, views)) BPReadyMadeViewsInto(s.url, j, views);
    std::lock_guard<std::mutex> g(sCbMx);
    sCbPending = s;
    sCbHavePending = ok;
    sCbFrames = BPBallTurntable();
    sCbFramesWanted = 0;
    sCbViews = views;
    return j.Dump();
}

// A ready-made ball that carries its own numbers (src/BallReadyMade.h: its page can't be read): what BFBallParse
// would give, without the page, and its photos to fetch (frameUrls: BFBallAddFrame each, in order; then BFBallBuild
// with its fallback photo, image). "" for any other link (fetch the page and BFBallParse it).
Str BFBallReadyMade(const Str &url) {
    const BPReadyMade *r = BPReadyMadeFor(url);
    BPBallSpec s;
    if (!r || !BPReadyMadeSpec(*r, s)) return Str();
    std::vector<BPBallView> views;
    Json fj = Json::Obj();
    int nViews = BPReadyMadeViewsInto(url, fj, views);
    bool ok = true;
    {
        std::lock_guard<std::mutex> g(sCbMx);
        Str m = CbInGameLocked(s);
        if (!m.empty()) { ok = false; s.error = CbInGameText(s, m); sCbRefused++; }
    }
    Json j = ok ? CbSummary(s, BPBallMap(s)) : Json::Obj();
    j.set("ok", Json::Bool_(ok));
    j.set("error", s.error);
    j.set("image", s.image);
    j.set("spin", "");
    j.set("frameUrls", nViews ? fj["frameUrls"] : Json::Arr());
    j.set("frames", nViews);
    std::lock_guard<std::mutex> g(sCbMx);
    sCbPending = s;
    sCbHavePending = ok;
    sCbFrames = BPBallTurntable();
    sCbFramesWanted = 0;
    sCbViews = views;
    BFLog("custom ball import: %s ready-made (its own numbers, %d photos to fetch)", r->name, nViews);
    return j.Dump();
}

// The store's product search reply for the page read last (its weightsUrl): the 15 lb ball's RG / differential
// replace the page's. JSON: ok (used), lb (the weight used), line (the ball's numbers now).
Str BFBallWeights(const Str &reply) {
    std::lock_guard<std::mutex> g(sCbMx);
    Json j = Json::Obj();
    bool ok = sCbHavePending && BPStormWeightsApply(sCbPending, reply);
    j.set("ok", Json::Bool_(ok));
    if (ok) {
        Json sum = CbSummary(sCbPending, BPBallMap(sCbPending));
        j.set("lb", sCbPending.specLb); j.set("line", sum["line"].str());
        BFLog("custom ball import: %s's %d lb RG %.3f / diff %.3f from the store", sCbPending.name.c_str(), sCbPending.specLb, sCbPending.rg, sCbPending.diff);
    } else if (sCbHavePending) {
        BFLog("custom ball import: no weights in the store's reply for %s (%d bytes): the page's numbers", sCbPending.name.c_str(), (int)reply.size());
    }
    return j.Dump();
}

// A turntable frame (index of count) of the page read last. False if its ball couldn't be found.
bool BFBallAddFrame(int index, int count, const uint8_t *rgba, int w, int h) {
    if (!rgba || w < 16 || h < 16 || (size_t)w * h > 4096u * 4096u) return false;
    BPImage im;
    im.make(w, h);
    memcpy(im.px.data(), rgba, im.px.size());
    {   // a ready-made ball's photo of one side (BFBallReadyMade): kept whole, for BPBallSheetFromViews
        std::lock_guard<std::mutex> g(sCbMx);
        if (!sCbViews.empty()) {
            if (!sCbHavePending || index < 0 || index >= (int)sCbViews.size()) return false;
            sCbViews[index].photo = std::move(im);
            return true;
        }
    }
    BPBallTurntable one;
    if (!BPTurntableAdd(one, im, index, count)) return false;   // (the work outside the lock)
    std::lock_guard<std::mutex> g(sCbMx);
    if (!sCbHavePending) return false;
    sCbFramesWanted = count;
    sCbFrames.n = one.n;
    sCbFrames.frames.push_back(one.frames[0]);
    sCbFrames.angles.push_back(one.angles[0]);
    return true;
}

// A ball imported before the shine followed the finish (1.8.2's test builds up to 0026) has a fully opaque sheet,
// which the game's ball shader reads as fully shiny: its sheet (and the website's copy) get the finish's shine, once
// per ball per run. True if a file changed.
static std::vector<int> sCbShineChecked;
static int sCbShineFixes = 0;
static bool CbShineCheckLocked(int id) {
    for (int c : sCbShineChecked) if (c == id) return false;
    sCbShineChecked.push_back(id);
    const CbEntry *e = nullptr;
    for (const CbEntry &x : sCbList) if (x.id == id) e = &x;
    if (!e || e->spec.clear) return false;   // (2.0.3: a clear ball's alpha is its shell's opacity)
    uint8_t want = (uint8_t)std::min(255.f, std::max(0.f, BPBallShine(CbSpecOf(*e)) * 255.f + 0.5f));
    bool changed = false;
    for (const char *base : { "sheet", "site", "base" }) {
        std::vector<uint8_t> raw;
        if (!ReadFile(CbFile(id, (Str(base) + ".rgba").c_str()), raw) || raw.size() != 512u * 512u * 4u || raw[3] == want) continue;
        for (size_t i = 3; i < raw.size(); i += 4) raw[i] = want;
        if (Str(base) != "base") {   // (the base is kept as .rgba only)
            std::vector<uint8_t> png = BPPngRGBA(raw.data(), 512, 512);
            WriteFile(CbFile(id, (Str(base) + ".png").c_str()), png.data(), png.size());
        }
        WriteFile(CbFile(id, (Str(base) + ".rgba").c_str()), raw.data(), raw.size());
        changed = true;
    }
    if (changed) { sCbShineFixes++; BFLog("custom ball %d: its sheet's shine set from its finish (%d)", id, (int)want); }
    return changed;
}

static bool CbSaveSheetLocked(int id, const BPImage &sheet, const char *base) {   // <id>_<base>.png and .rgba
    std::vector<uint8_t> png = BPPngRGBA(sheet.px.data(), sheet.w, sheet.h);
    MakeDirs(CbDir());
    return WriteFile(CbFile(id, (Str(base) + ".png").c_str()), png.data(), png.size()) &&
           WriteFile(CbFile(id, (Str(base) + ".rgba").c_str()), sheet.px.data(), sheet.px.size());
}

// A game sheet's alpha: its surface's shine (the game's ball shader reads alpha as the reflection), except a clear
// ball's (2.0.3), whose alpha is its shell's opacity, made with its base (BPClearShell) and turned with it.
static void CbSheetAlpha(BPImage &sheet, const BPBallSpec &s) {
    if (!s.clear) BPSheetSetShine(sheet, BPBallShine(s));
}

// A new undrilled sheet for a ball (its import, your own picture, back to the website's): kept as its base, and the
// game's sheet made from it turned by the ball's drill (BallDrill.h; a ball whose pin its photo shows starts there).
static bool CbSetBaseLocked(CbEntry &e, const BPImage &base) {
    if (!e.drill.set) BPDrillDefaultFor(e.drill, e.spec);
    if (base.w != 512 || base.h != 512) return false;
    if (!WriteFile(CbFile(e.id, "base.rgba"), base.px.data(), base.px.size())) return false;
    BPImage sheet = BPDrillSheet(base, e.drill);
    CbSheetAlpha(sheet, CbSpecOf(e));   // (its surface's shine)
    return CbSaveSheetLocked(e.id, sheet, "sheet");
}

// A ball imported before drilling (2.0.1's builds up to 41701ec): its sheet becomes its base and it gets the default
// drill (the logo just above the finger holes, pin down), once. True if its sheet changed.
static std::vector<int> sCbDrillChecked;
static int sCbDrillFixes = 0;
static bool CbDrillCheckLocked(int id) {
    for (int c : sCbDrillChecked) if (c == id) return false;
    sCbDrillChecked.push_back(id);
    CbEntry *e = CbFindLocked(id);
    if (!e || e->drill.set) return false;
    std::vector<uint8_t> raw;
    if (!ReadFile(CbFile(id, "base.rgba"), raw) || raw.size() != 512u * 512u * 4u)
        if (!ReadFile(CbFile(id, "sheet.rgba"), raw) || raw.size() != 512u * 512u * 4u) return false;
    BPImage base;
    base.make(512, 512);
    memcpy(base.px.data(), raw.data(), raw.size());
    if (!CbSetBaseLocked(*e, base)) return false;
    CbWriteLocked();
    sCbDrillFixes++;
    BFLog("custom ball %d: drilled where every ball starts (its logo just above the finger holes, pin down)", id);
    return true;
}

static const float kCbFront[3] = { 0, 0, -1 }, kCbUp[3] = { 0, 1, 0 };   // the photo's front: opposite the finger holes

// The photo of the page read last (RGBA, rows top to bottom): builds the ball's sheet (from its turntable when all
// its frames came, else from the photo) and icon, adds it to the library and puts it in use.
Str BFBallBuild(const uint8_t *rgba, int w, int h) {
    Json j = Json::Obj();
    BPBallSpec s;
    BPBallTurntable frames;
    std::vector<BPBallView> views;
    int wanted = 0;
    {
        std::lock_guard<std::mutex> g(sCbMx);
        if (!sCbHavePending) { j.set("ok", Json::Bool_(false)); j.set("error", "read a ball's page first"); return j.Dump(); }
        s = sCbPending;
        frames = sCbFrames;
        wanted = sCbFramesWanted;
        views = sCbViews;
    }
    int viewsCame = 0;
    for (const BPBallView &v : views) viewsCame += v.photo.w > 0;
    BPBallLook look;
    // a ball kept for its faint pattern with photos of its front and back (Venom Shock): each half its own photo
    bool frontBack = BPReadyMadePattern(s.url) && BPBallLookFrontBack(views, look);
    bool fromViews = viewsCame >= 2 && !frontBack;   // a ready-made ball's sides (one alone: its fallback photo is the better ball)
    BPImage photo;
    if (rgba && w > 16 && h > 16 && (size_t)w * h <= 4096u * 4096u) {
        photo.make(w, h);
        memcpy(photo.px.data(), rgba, photo.px.size());
    }
    bool turn = !fromViews && !frontBack && wanted > 0 && (int)frames.frames.size() >= wanted * 9 / 10;   // a frame or two missing is fine
    bool havePhoto = photo.w > 0 && (frontBack || BPBallLookFrom(photo, look));
    if (havePhoto && !frontBack && look.solid && BPReadyMadePattern(s.url)) BPBallLookFaint(photo, look);   // checked: its faint pattern kept
    if (!turn && !havePhoto && !fromViews && !frontBack) {
        j.set("ok", Json::Bool_(false));
        j.set("error", "couldn't find the ball in its picture");
        return j.Dump();
    }
    float apart = turn ? BPTurntableFit(frames) : -1;   // this turntable's camera, from its frames
    BPImage sheet = fromViews ? BPBallSheetFromViews(views, kCbFront, kCbUp, false)
                  : turn ? BPBallSheetFromTurntable(frames, kCbFront, kCbUp, false) : BPBallSheet(look, kCbFront, kCbUp, false);
    if (s.clear) {   // 2.0.3: a clear ball: its logo on glass (alpha its opacity), straight from its photo when there is one
        BPImage direct = havePhoto ? BPClearSheetFromPhoto(photo, BPClearLookFor(s)) : BPImage();
        if (direct.w) sheet = direct;
        else BPClearShell(sheet, BPClearLookFor(s));
    } else BPSheetSetShine(sheet, BPBallShine(s));   // a sanded ball doesn't mirror the lanes like a polished one
    BPImage icon = havePhoto ? BPBallIcon(photo) : BPImage();
    if (!icon.w && (fromViews || frontBack))   // no fallback photo: the first side's ball, from its outline
        for (const BPBallView &v : views)
            if (v.photo.w) { icon = BPBallIconAt(v.photo, v.cx * v.photo.w, v.cy * v.photo.h, v.r * v.photo.w); break; }
    std::vector<uint8_t> ip = icon.w ? BPPngRGBA(icon.px.data(), icon.w, icon.h) : std::vector<uint8_t>();
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    int id = 0;
    for (const CbEntry &e : sCbList) if (e.spec.url == s.url) id = e.id;   // the same page again: replaced
    if (!id) {
        if ((int)sCbList.size() >= CB_MAX) { j.set("ok", Json::Bool_(false)); j.set("error", Fmt("the library holds %d balls; remove one first", (int)CB_MAX)); return j.Dump(); }
        std::vector<int> used;
        for (const CbEntry &e : sCbList) used.push_back(e.id);
        id = BPNextBallId(used, sCbNextId);   // a removed ball's id isn't handed out again (its name and oil stay with it)
        if (!id) { j.set("ok", Json::Bool_(false)); j.set("error", "no ids left in the library; remove a ball first"); return j.Dump(); }
        sCbNextId = id + 1;
    }
    CbEntry e;
    if (CbEntry *old = CbFindLocked(id)) e = *old;   // a re-import keeps its release settings and its drill
    e.id = id;
    e.spec = s;
    if (!CbSaveSheetLocked(id, sheet, "site") || !CbSetBaseLocked(e, sheet) ||
        (!ip.empty() && !WriteFile(CbFile(id, "icon.png"), ip.data(), ip.size()))) {
        j.set("ok", Json::Bool_(false));
        j.set("error", "couldn't save the ball's picture");
        return j.Dump();
    }
    sCbDrillChecked.push_back(id);
    e.game = CbGameOf(e);
    e.custom = false;
    e.turntable = turn;
    bool replaced = false;
    for (CbEntry &o : sCbList) if (o.id == id) { o = e; replaced = true; }
    if (!replaced) sCbList.push_back(e);
    sCbActive = id;
    CbWriteLocked();
    sCbHavePending = false;
    sCbFrames = BPBallTurntable();
    sCbViews.clear();
    sCbVersion++;
    sCbLookVersion++;
    j = CbSummary(e.spec, e.game);
    j.set("ok", Json::Bool_(true));
    j.set("id", id);
    j.set("solid", Json::Bool_(!turn && look.solid));
    j.set("turntable", Json::Bool_(turn));
    j.set("views", fromViews || frontBack ? viewsCame : 0);
    j.set("frontBack", Json::Bool_(frontBack));
    j.set("shine", BPBallShine(s));
    BFLog("custom ball %d: %s (%s), %s; look: %s", id, e.spec.name.c_str(), e.spec.brand.c_str(), CbSummary(e.spec, e.game)["line"].str().c_str(),
          turn ? Fmt("turntable, %d frames, camera %.1f radii away, %.1f deg up, outline %.3f, frames apart %.1f", (int)frames.frames.size(),
                     frames.cam.dist, frames.cam.elev * 57.29578f, frames.cam.scale, apart).c_str()
               : fromViews ? Fmt("%d photos of its sides (of %d)", viewsCame, (int)views.size()).c_str()
               : frontBack ? "pattern, photos of its front and back" : look.solid ? "one colour" : "pattern");
    return j.Dump();
}

// Your own picture for a library ball: a ball photo (a round ball on a plain or see-through background) goes through
// the same look as a website's photo; anything else is wrapped round the ball as a flat design. JSON: ok, error, how.
Str BFBallUsePicture(int id, const uint8_t *rgba, int w, int h) {
    Json j = Json::Obj();
    BPImage im;
    if (!rgba || w < 16 || h < 16 || (size_t)w * h > 4096u * 4096u) { j.set("ok", Json::Bool_(false)); j.set("error", "that picture couldn't be read"); return j.Dump(); }
    im.make(w, h);
    memcpy(im.px.data(), rgba, im.px.size());
    float cx, cy, r;
    bool round = fabsf((float)w / h - 1.f) < 0.25f && BPFindBallDisc(im, cx, cy, r) && r * 2 < w * 0.99f && r * 2 > w * 0.4f;
    BPBallLook look;
    bool photo = round && BPBallLookFrom(im, look);
    BPImage sheet = photo ? BPBallSheet(look, kCbFront, kCbUp, false) : BPBallSheetFromWrap(im, kCbFront, kCbUp);
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    CbEntry *e = CbFindLocked(id);
    if (!e) { j.set("ok", Json::Bool_(false)); j.set("error", "that ball isn't in the library"); return j.Dump(); }
    if (e->spec.clear) {   // (a clear ball: the picture's logo on glass, straight from a ball photo)
        BPImage direct = photo ? BPClearSheetFromPhoto(im, BPClearLookFor(e->spec)) : BPImage();
        if (direct.w) sheet = direct;
        else BPClearShell(sheet, BPClearLookFor(e->spec));
    } else BPSheetSetShine(sheet, BPBallShine(e->spec));   // the ball's own finish
    if (!CbSetBaseLocked(*e, sheet)) { j.set("ok", Json::Bool_(false)); j.set("error", "couldn't save it"); return j.Dump(); }
    if (photo) {
        BPImage icon = BPBallIcon(im);
        std::vector<uint8_t> ip = BPPngRGBA(icon.px.data(), icon.w, icon.h);
        WriteFile(CbFile(id, "icon.png"), ip.data(), ip.size());
    }
    e->custom = true;
    CbWriteLocked();
    sCbLookVersion++;
    j.set("ok", Json::Bool_(true));
    j.set("how", photo ? "a ball photo" : "wrapped round the ball");
    return j.Dump();
}

// Back to the sheet made from the website.
void BFBallUseSitePicture(int id) {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    CbEntry *e = CbFindLocked(id);
    std::vector<uint8_t> raw;
    if (!e || !ReadFile(CbFile(id, "site.rgba"), raw) || raw.size() != 512u * 512u * 4u) return;
    BPImage site;
    site.make(512, 512);
    memcpy(site.px.data(), raw.data(), raw.size());
    if (!CbSetBaseLocked(*e, site)) return;
    e->custom = false;
    CbWriteLocked();
    sCbLookVersion++;
}

// The library for the menu: [{id, active, custom, turntable, name, brand, line, details, ...}].
Str BFBallListJson() {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    Json arr = Json::Arr();
    for (const CbEntry &e : sCbList) {
        Json j = CbSummary(e.spec, e.game);
        j.set("id", e.id);
        j.set("active", Json::Bool_(e.id == sCbActive));
        j.set("held", Json::Bool_(e.id == sCbHeld.load()));   // the menu shows this one first
        int onRack = BFRackHasCustom(e.id);                   // (lock order sCbMx, then sRkMx)
        j.set("onRack", Json::Bool_(onRack < 0 ? e.id == sCbActive : onRack == 1));   // the menu's Add to / Remove from rack
        j.set("custom", Json::Bool_(e.custom));
        j.set("turntable", Json::Bool_(e.turntable));
        j.set("layout", Str(BPDrillLayout(e.drill) == BP_PIN_UP ? "pin up" : "pin down") + (e.drill.noThumb ? ", no thumb" : "") +
                        (e.drill.surface ? ", " + BPSurfaceName(e.drill.surface, e.spec.finish) : Str()));
        Str m = CbInGameLocked(e.spec);
        if (!m.empty()) j.set("inGame", m);
        arr.push(j);
    }
    return arr.Dump();
}

void BFBallSelect(int id) {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    CbEntry *e = id ? CbFindLocked(id) : nullptr;
    Str m = e ? CbInGameLocked(e->spec) : Str();
    if (!m.empty()) { sCbStatus = CbInGameText(e->spec, m); sCbRefused++; return; }
    sCbActive = e ? id : 0;
    CbWriteLocked();
    sCbVersion++;
}

void BFBallRemove(int id) {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    for (size_t i = 0; i < sCbList.size(); i++)
        if (sCbList[i].id == id) {
            sCbList.erase(sCbList.begin() + i);
            for (const char *f : { "sheet.png", "sheet.rgba", "site.png", "site.rgba", "base.rgba", "icon.png" }) remove(CbFile(id, f).c_str());
            if (sCbActive == id) sCbActive = 0;
            CbWriteLocked();
            sCbVersion++;
            BFLog("custom ball %d removed", id);
            return;
        }
}

Str BFBallStatus() {
    std::lock_guard<std::mutex> g(sCbMx);
    return sCbStatus;
}

// The ball the menu shows first: the custom ball in your hand (Practice), else the one in use; 0 none.
static int CbShownIdLocked() {
    int h = sCbHeld.load();
    return h && CbFindLocked(h) ? h : sCbActive;
}

// One frame of the menu's spinning ball (the one in your hand, else the one in use; RGBA, w x h). False if none.
bool BFBallPreview(float angle, uint8_t *out, int w, int h) {
    std::vector<uint8_t> sheet;
    BPBallDrill drill;
    BPDrillDefault(drill);
    bool clear = false;
    BPClearLook look;
    {
        std::lock_guard<std::mutex> g(sCbMx);
        CbReadLocked();
        int id = CbShownIdLocked();
        if (!id || !out || w <= 0 || h <= 0) return false;
        if (CbShineCheckLocked(id)) sCbLookVersion++;   // an older import: the game reloads it too
        if (CbDrillCheckLocked(id)) sCbLookVersion++;
        const CbEntry *pe = CbFindLocked(id);
        if (pe && pe->drill.set) drill = pe->drill;
        if (pe && pe->spec.clear) { clear = true; look = BPClearLookFor(pe->spec); }
        if (sCbPrevId != id || sCbPrevLook != sCbLookVersion.load()) {
            sCbPrevId = id;
            sCbPrevLook = sCbLookVersion.load();
            if (!ReadFile(CbFile(id, "sheet.rgba"), sCbPrev) || sCbPrev.size() != 512u * 512u * 4u) sCbPrev.clear();
        }
        if (sCbPrev.empty()) return false;
        sheet = sCbPrev;
    }
    // turning round its design's own up, from the logo (upright, the finger holes just under it), the game's holes
    // and pin drawn on it (round the game's up, the logo was sideways and upside down: it's tilted with the drill)
    float side[3], fwd[3];
    BPV3Cross(drill.up, drill.front, side);
    for (int i = 0; i < 3; i++) fwd[i] = drill.front[i] * cosf(angle) + side[i] * sinf(angle);
    if (clear) BPClearDrillRender(sheet.data(), 512, nullptr, drill, fwd, drill.up, std::min(w, h) * 0.46f, look, out, w, h);
    else BPDrillRender(sheet.data(), 512, nullptr, drill, fwd, drill.up, std::min(w, h) * 0.46f, out, w, h);
    return true;
}

// ---- the drill screen (the menu): where a library ball's design sits under the game's finger holes and pin, and
// its layout (BallDrill.h). The work stays here until Save; both platforms' screens show it and pass the drags on.
static std::mutex sCbDrillMx;
float BFBallDrillRadius(int w, int h);
static int sCbDrillId = 0;
static BPBallDrill sCbDrillD;
static BPImage sCbDrillBase;
static bool sCbDrillClear = false;     // 2.0.3: the open ball is clear (its pictures: BPClearDrillRender)
static BPClearLook sCbDrillLook;
static int sCbDrillSaves = 0;

// What the screen shows about the work: {ok, id, name, layout ("down" | "up"), movePin, noThumb, hook, hookDown,
// hookUp, line}.
static bool sCbDrillMovePin = false;   // drags move the pin (not the design)
static Str CbDrillStateLocked(const CbEntry &e, const BPBallDrill &d) {
    Json j = Json::Obj();
    CbEntry now = e, down = e, up = e;
    now.drill = d;
    BPDrillPinPreset(down.drill, BP_PIN_DOWN);
    BPDrillPinPreset(up.drill, BP_PIN_UP);
    float h = CbGameOf(now).hook, hd = CbGameOf(down).hook, hu = CbGameOf(up).hook;
    float past = BPDrillPinPast(d.pin), diff = BPBallLayoutSpec(e.spec, d.pin).diff;
    bool isUp = BPDrillLayout(d) == BP_PIN_UP;
    j.set("ok", Json::Bool_(true));
    j.set("id", e.id);
    j.set("name", e.spec.name);
    j.set("layout", isUp ? "up" : "down");
    j.set("movePin", Json::Bool_(sCbDrillMovePin));
    j.set("noThumb", Json::Bool_(d.noThumb));
    j.set("hook", h);
    j.set("hookDown", hd);
    j.set("hookUp", hu);
    // the surface (2.0.1): its name, the choices, and what it does (Length and the game's grit column; Hook is the core's)
    CbEntry boxE = e;
    boxE.drill = d;
    boxE.drill.surface = 0;
    BPBallGame gNow = CbGameOf(now), gBox = CbGameOf(boxE);
    j.set("surface", (double)d.surface);
    j.set("surfaceName", BPSurfaceName(d.surface, e.spec.finish));
    Json sl = Json::Arr();
    for (int v : { 0, 500, 1000, 1500, 2000, 3000, 4000, (int)BP_SURFACE_POLISHED }) {
        Json o = Json::Obj();
        o.set("v", (double)v);
        o.set("name", BPSurfaceName(v, e.spec.finish));
        sl.push(o);
    }
    j.set("surfaces", sl);
    static const char *const kCols[] = { "500", "1000", "2000", "3000", "4000" };
    j.set("surfaceLine", Fmt("Surface %s: Length %g (box %g), the game's %s-grit friction, shine %d%%.", BPSurfaceName(d.surface, e.spec.finish).c_str(),
                             gNow.length, gBox.length, kCols[gNow.polishing >= 0 && gNow.polishing <= 4 ? gNow.polishing : 2],
                             (int)(BPBallShine(BPBallDrillSpec(e.spec, d)) * 100 + 0.5f)));
    Str where = fabsf(past - BPDrillPinPast(down.drill.pin)) < 1.f ? "the pin where the game draws it, just below the fingers: the box's numbers"
              : Fmt("the pin %.1f in %s the fingers", fabsf(past) * 0.0174533f * 4.25f, past > 0 ? "past" : "below");
    j.set("line", Fmt("%s: %s; differential %.3f (box %.3f), Hook %g (pin down %g, pin up %g).%s", isUp ? "Pin up" : "Pin down", where.c_str(),
                      diff, e.spec.diff, h, hd, hu, d.noThumb ? " No thumb hole." : ""));
    return j.Dump();
}

// Opens the work on a library ball: its drill as saved and its undrilled sheet. JSON state, or {ok false, error}.
Str BFBallDrillOpen(int id) {
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    CbShineCheckLocked(id);
    if (CbDrillCheckLocked(id)) sCbLookVersion++;
    CbEntry *e = CbFindLocked(id);
    std::vector<uint8_t> raw;
    if (!e || !ReadFile(CbFile(id, "base.rgba"), raw) || raw.size() != 512u * 512u * 4u) {
        Json j = Json::Obj();
        j.set("ok", Json::Bool_(false));
        j.set("error", e ? "its picture couldn't be read; import it again" : "that ball isn't in the library");
        return j.Dump();
    }
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    sCbDrillId = id;
    sCbDrillD = e->drill;
    if (!sCbDrillD.set) BPDrillDefaultFor(sCbDrillD, e->spec);
    sCbDrillClear = e->spec.clear;
    sCbDrillLook = BPClearLookFor(e->spec);
    sCbDrillBase.make(512, 512);
    memcpy(sCbDrillBase.px.data(), raw.data(), raw.size());
    return CbDrillStateLocked(*e, sCbDrillD);
}

// One picture of the work (RGBA, w x h): side 0 the grip (fingers at the top), 1 the other side. False if none open.
bool BFBallDrillRender(int side, uint8_t *out, int w, int h) {
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    if (!sCbDrillId || !out || w <= 0 || h <= 0 || sCbDrillBase.w != 512) return false;
    float fwd[3], up[3];
    BPDrillView(side, fwd, up);
    if (sCbDrillClear) BPClearDrillRender(sCbDrillBase.px.data(), 512, &sCbDrillD, sCbDrillD, fwd, up, BFBallDrillRadius(w, h), sCbDrillLook, out, w, h);
    else BPDrillRender(sCbDrillBase.px.data(), 512, &sCbDrillD, sCbDrillD, fwd, up, BFBallDrillRadius(w, h), out, w, h);
    return true;
}
float BFBallDrillRadius(int w, int h) { return std::min(w, h) * 0.46f; }   // the ball's radius in a picture that size

// A drag on a picture (dx right, dy down, pixels; R: BFBallDrillRadius): the design goes with the finger, or the pin
// (BFBallDrillMovePin).
void BFBallDrillDrag(int side, float dx, float dy, float R) {
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    if (!sCbDrillId) return;
    if (sCbDrillMovePin) BPDrillDragPin(sCbDrillD, side, dx, dy, R);
    else BPDrillDrag(sCbDrillD, side, dx, dy, R);
}

// What drags move: the pin (true) or the design. JSON state (the line names where the pin is).
Str BFBallDrillMovePin(bool pin) {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    sCbDrillMovePin = pin;
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    return e ? CbDrillStateLocked(*e, sCbDrillD) : "{\"ok\": false, \"error\": \"no ball open\"}";
}

// No thumb hole (two-handed) or the game's. JSON state.
Str BFBallDrillThumb(bool none) {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    sCbDrillD.noThumb = none;
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    return e ? CbDrillStateLocked(*e, sCbDrillD) : "{\"ok\": false, \"error\": \"no ball open\"}";
}

// The state as it is (after drags: the line follows the pin). JSON state.
// The surface (2.0.1's grit): 0 the box finish, a grit, or -1 polished. JSON state.
Str BFBallDrillSurface(int surface) {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    if (!e) return "{\"ok\": false, \"error\": \"no ball open\"}";
    sCbDrillD.surface = surface == BP_SURFACE_POLISHED || (surface >= 100 && surface <= 10000) ? surface : 0;
    return CbDrillStateLocked(*e, sCbDrillD);
}

Str BFBallDrillState() {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    return e ? CbDrillStateLocked(*e, sCbDrillD) : "{\"ok\": false, \"error\": \"no ball open\"}";
}

// The design turned round the pin (degrees).
void BFBallDrillTwist(float degrees) {
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    if (sCbDrillId) BPDrillTwist(sCbDrillD, degrees);
}

// The pin put at pin down's spot (0: the game's own) or pin up's (1). JSON state.
Str BFBallDrillLayout(int layout) {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    if (!e) return "{\"ok\": false, \"error\": \"no ball open\"}";
    BPDrillPinPreset(sCbDrillD, layout == BP_PIN_UP ? BP_PIN_UP : BP_PIN_DOWN);
    return CbDrillStateLocked(*e, sCbDrillD);
}

// The design back to where every ball starts (the logo just above the finger holes), the pin and thumb kept. JSON state.
Str BFBallDrillReset() {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    if (!e) return "{\"ok\": false, \"error\": \"no ball open\"}";
    BPBallDrill kept = sCbDrillD;
    BPDrillDefaultFor(sCbDrillD, e->spec);
    for (int i = 0; i < 3; i++) sCbDrillD.pin[i] = kept.pin[i];
    sCbDrillD.noThumb = kept.noThumb;
    return CbDrillStateLocked(*e, sCbDrillD);
}

// Keeps the work: the ball's drill, its game sheet turned to it, its numbers for the layout; the game reloads its look
// (and, if the layout changed, takes it out and puts it back with the new numbers). JSON {ok, error, line}.
Str BFBallDrillSave() {
    std::lock_guard<std::mutex> g(sCbMx);
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    Json j = Json::Obj();
    CbEntry *e = sCbDrillId ? CbFindLocked(sCbDrillId) : nullptr;
    if (!e || sCbDrillBase.w != 512) { j.set("ok", Json::Bool_(false)); j.set("error", "no ball open"); return j.Dump(); }
    bool gripChanged = BPV3Dot(e->drill.pin, sCbDrillD.pin) < 0.99999f || e->drill.noThumb != sCbDrillD.noThumb ||
                       e->drill.surface != sCbDrillD.surface;
    e->drill = sCbDrillD;
    e->drill.set = true;
    BPImage turned = BPDrillSheet(sCbDrillBase, e->drill);
    CbSheetAlpha(turned, CbSpecOf(*e));   // (its surface's shine)
    if (!CbSaveSheetLocked(e->id, turned, "sheet")) {
        j.set("ok", Json::Bool_(false)); j.set("error", "couldn't save its picture"); return j.Dump();
    }
    e->game = CbGameOf(*e);
    CbWriteLocked();
    sCbLookVersion++;
    if (gripChanged) sCbVersion++;   // the game takes it out and puts it back: its numbers, its pin and thumb
    sCbDrillSaves++;
    BFLog("custom ball %d drilled: pin %s (%.1f deg past the fingers)%s, surface %s, its logo toward (%.2f, %.2f, %.2f), Hook %g, Length %g, grit column %d", e->id,
          BPDrillLayout(e->drill) == BP_PIN_UP ? "up" : "down", BPDrillPinPast(e->drill.pin), e->drill.noThumb ? ", no thumb hole" : "",
          BPSurfaceName(e->drill.surface, e->spec.finish).c_str(), e->drill.front[0], e->drill.front[1], e->drill.front[2], e->game.hook,
          e->game.length, e->game.polishing);
    j.set("ok", Json::Bool_(true));
    j.set("line", CbSummary(CbSpecOf(*e), e->game)["line"].str());
    sCbDrillId = 0;
    return j.Dump();
}

// Leaves the work without keeping it.
void BFBallDrillClose() {
    std::lock_guard<std::mutex> dg(sCbDrillMx);
    sCbDrillId = 0;
}

// ---- the game's side (Unity's thread)

struct CbLive {                // a custom ball in the game (the ball in use, or a rack preset's)
    int id = 0;
    BPBallSpec spec;
    BPBallGame game;
    CbRelease rel;
    ObjRef shop, item;         // our store entry and our owned ball
    Ref tex, icon;             // its sheet and its arsenal picture as Texture2Ds
    int addedAt = 0;           // the frame it went in (the rack check comes a moment later)
    bool rackChecked = false, onRack = false, cached = false;
    float pin[3] = { 0, 0, 1 };   // its drill's pin (the game's own spot unless moved) and no thumb hole: on its renderers (CbGripTick)
    bool pinMoved = false, noThumb = false;
    bool added = false;           // in the game's store and inventory now (Practice)
    int waits = 0;                // half-seconds waited for its sheet to be in the game's cache before adding it
};
enum { CB_LIVE_MAX = 10 };
static std::vector<CbLive> sCbLives;   // the custom balls in the game in Practice (2.0.1: a rack preset's, else the ball in use)
// The live ball with this library id, store id or sheet (or null).
static CbLive *CbLiveById(int id) { for (CbLive &l : sCbLives) if (id && l.id == id) return &l; return nullptr; }
static CbLive *CbLiveByShopId(int sid) { return CbLiveById(sid - CB_SHOP_BASE); }
static CbLive *CbLiveByTex(void *tex) { for (CbLive &l : sCbLives) if (tex && l.tex.get() == tex) return &l; return nullptr; }
// The ball in use's live entry, or the first live one (debug info, the look probe).
static CbLive *CbLiveInUse() { if (CbLive *l = CbLiveById(sCbActive)) return l; return sCbLives.empty() ? nullptr : &sCbLives[0]; }
static int sCbLiveVersion = 0, sCbLiveLook = 0;
static bool sCbCleaned = false, sCbPresent = false, sCbLastReal = false;
static int sCbAdds = 0, sCbRemovals = 0, sCbLeftovers = 0, sCbFails = 0, sCbCacheSets = 0, sCbRackFulls = 0;
static Str sCbLastError;

static void CbSetStatus(const Str &s) { std::lock_guard<std::mutex> g(sCbMx); sCbStatus = s; }

static void *CbHolder() { return ReadStaticObj(N.ih_instance, N.ItemHolder, "_instance"); }
static void *CbInventory(void *holder) {      // ItemHolder._inventory (InventoryItemHolder)
    static int off = -2;
    if (off == -2 && holder) off = FieldOffset(ClassOf(holder), "_inventory");
    return holder && off >= 0 ? At<void *>(holder, off) : nullptr;
}

// A field's offset by name, looked up once per class (these classes don't change while the game runs).
static int CbOff(void *obj, const char *name) {
    if (!obj) return -1;
    static std::map<std::pair<void *, Str>, int> cache;
    auto key = std::make_pair((void *)ClassOf(obj), Str(name));
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    int o = FieldOffset(ClassOf(obj), name);
    cache[key] = o;
    return o;
}
static void CbSetF(void *obj, const char *name, float v) { int o = CbOff(obj, name); if (o >= 0) At<float>(obj, o) = v; }
static void CbSetI(void *obj, const char *name, int v) { int o = CbOff(obj, name); if (o >= 0) At<int>(obj, o) = v; }

static void *CbItemByShop(void *holder, int shopId) {   // the item the game holds for a store id (or null)
    static const MethodInfo *m = nullptr;
    if (!m && holder) m = FindMethod(ClassOf(holder), "GetItemByShopId", 1, nullptr, nullptr);
    if (!m) return nullptr;
    void *a[] = { &shopId };
    return Invoke(m, holder, a);
}

static void CbInventoryChanged(void *holder, bool save) {   // the rack and arsenal refresh; the local copy saved
    if (!holder) return;
    bool ok = false;
    static const MethodInfo *s = nullptr, *u = nullptr;
    if (!s) s = FindMethod(ClassOf(holder), "Save", 0, nullptr, nullptr);
    if (!u) u = FindMethod(ClassOf(holder), "HandleInventoryItemUpdated", 0, nullptr, nullptr);
    if (save && s) Invoke(s, holder, nullptr, &ok);
    if (u) Invoke(u, holder, nullptr, &ok);
}

static bool CbIsOursId(int sid) { return sid > CB_SHOP_BASE && sid <= CB_SHOP_BASE + 999; }

// The ball in your hand isn't ours any more: the game's current ball becomes another owned ball.
static void CbLeaveCurrent(void *holder) {
    void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (!cur || N.item_itemId < 0 || !CbIsOursId(At<int>(cur, N.item_itemId))) return;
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
        if (!CbIsOursId(At<int>(v, N.item_itemId))) other = v;
    }
    typedef void (*SetFn)(void *, void *);
    SetFn set = (SetFn)Api("il2cpp_field_static_set_value");
    if (set && N.inv_currentBall) set(N.inv_currentBall, other);
}

// Every ball of ours in the game's inventory (ids 900001..900999), from its own list.
static std::vector<void *> CbOurItems(void *holder) {
    std::vector<void *> out;
    void *inv = CbInventory(holder);
    int io = inv ? CbOff(inv, "_items") : -1;
    void *dict = io >= 0 ? At<void *>(inv, io) : nullptr;
    int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
    Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
    for (int i = 0; ents && co >= 0 && N.item_itemId >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents); i++) {
        const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;   // Entry<int, mdl_Item>
        void *v = *(const int *)e >= 0 ? *(void *const *)(e + 16) : nullptr;
        if (v && CbIsOursId(At<int>(v, N.item_itemId))) out.push_back(v);
    }
    return out;
}

// Takes live balls out (one, or all: leaving Practice) or any left over from an earlier run.
static void CbRemove(bool leftovers, CbLive *only) {
    void *holder = CbHolder(), *inv = CbInventory(holder);
    if (!holder || !inv) return;
    static const MethodInfo *rem = nullptr;
    if (!rem) rem = FindMethod(ClassOf(inv), "TryRemoveItem", 1, nullptr, nullptr);
    if (!rem) return;
    void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (!only || (cur && N.item_itemId >= 0 && At<int>(cur, N.item_itemId) == CB_SHOP_BASE + only->id)) CbLeaveCurrent(holder);
    int n = 0;
    std::vector<void *> items = leftovers ? CbOurItems(holder) : std::vector<void *>();
    std::vector<CbLive *> which;
    if (!leftovers) { if (only) which.push_back(only); else for (CbLive &l : sCbLives) which.push_back(&l); }
    for (CbLive *l : which) if (void *it = CbItemByShop(holder, CB_SHOP_BASE + l->id)) items.push_back(it);
    for (void *it : items) {   // (a list first: removing changes the inventory's own)
        void *a[] = { it };
        if (InvokeBool(rem, inv, a, false)) n++;
    }
    void *list = ShopItemsList();   // and their store entries
    static const MethodInfo *lrem = nullptr;
    if (!lrem && list) lrem = FindMethod(ClassOf(list), "Remove", 1, nullptr, nullptr);
    for (CbLive *l : which) {
        void *s = l->shop.get();
        if (s && list && lrem) { void *a[] = { s }; Invoke(lrem, list, a); }
        l->shop.set(nullptr);
        l->item.set(nullptr);
        l->added = false;
        l->rackChecked = false;
    }
    if (n) CbInventoryChanged(holder, true);
    if (leftovers) sCbLeftovers += n; else sCbRemovals += n;
    if (n) BFLog("custom balls: %d %s", n, leftovers ? "left over from an earlier run taken out" : "taken out");
}
static void CbRemoveAll(bool leftovers) { CbRemove(leftovers, nullptr); }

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
        if (CbIsOursId(sid)) continue;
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

// ---- the look through the game's own skin loading

static void *CbLoadPng(const Str &path) {     // a PNG file as a Texture2D (the game's own LoadImage)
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

static int CbTexDlc(int id) { return CB_DLC_BASE + id * 8; }   // its sheet; +1..+7 its picture for each icon kind

// The game's catalog record for one of our skin ids (ItemsVisualData: TEXTURE 3 or ICON 2, by subtype).
static bool CbCatalogEnsure(int dlc, int type, int sub) {
    void *vd = VisualData();
    static Il2CppClass *dls = nullptr;
    static const MethodInfo *exists = nullptr, *add = nullptr;
    if (!dls) dls = FindClass("Models", "mdl_DLS_Item");
    if (!vd || !dls || N.ivd_items < 0) return false;
    void *list = At<void *>(vd, N.ivd_items);
    if (!list) return false;
    if (!exists) exists = FindMethod(ClassOf(vd), "IsItemDataExist", 1, nullptr, nullptr);
    if (!add) add = FindMethod(ClassOf(list), "Add", 1, nullptr, nullptr);
    if (!exists || !add) return false;
    void *ea[] = { &dlc };
    if (InvokeBool(exists, vd, ea, false)) return true;
    void *rec = NewObject(dls);
    if (!rec) return false;
    CbSetI(rec, "dlc_id", dlc);
    CbSetI(rec, "dlc_type", type);
    CbSetI(rec, "dlc_sub_type", sub);
    CbSetI(rec, "dlc_version", 1);
    int uo = CbOff(rec, "dlc_url");
    if (uo >= 0) At<void *>(rec, uo) = NewString(Fmt("bowlingplus/custom_ball_%d", dlc).c_str());
    struct { void *item; int id; int pad; } data = { rec, dlc, 0 };   // ItemsVisualData.ItemData { Item; ID }
    void *aa[] = { &data };
    bool ok = false;
    Invoke(add, list, aa, &ok);
    return ok;
}

// DLCMemoryCash's two dictionaries (static; null until the game first loads a skin).
static bool CbCacheDicts(void *&texD, void *&verD) {
    static Il2CppClass *dmc = nullptr;
    static FieldInfo *texF = nullptr, *verF = nullptr;
    if (!dmc) { dmc = FindClass("", "DLCMemoryCash"); if (dmc) { texF = StaticField(dmc, "loadedTextures"); verF = StaticField(dmc, "loadedVersions"); } }
    texD = verD = nullptr;
    if (!texF || !verF) return false;
    StaticRead(texF, &texD);
    StaticRead(verF, &verD);
    return texD && verD;
}

// DLCMemoryCash: the loaded texture and its version for a skin id, so the game finds it already loaded.
static bool CbCacheSet(int dlc, void *tex) {
    void *texD, *verD;
    if (!tex || !CbCacheDicts(texD, verD)) return false;
    static const MethodInfo *setT = nullptr, *setV = nullptr;
    if (!setT) setT = FindMethod(ClassOf(texD), "set_Item", 2, nullptr, nullptr);
    if (!setV) setV = FindMethod(ClassOf(verD), "set_Item", 2, nullptr, nullptr);
    if (!setT || !setV) return false;
    int one = 1;
    bool ok1 = false, ok2 = false;
    void *at[] = { &dlc, tex }, *av[] = { &dlc, &one };
    Invoke(setT, texD, at, &ok1);
    Invoke(setV, verD, av, &ok2);
    if (ok1 && ok2) sCbCacheSets++;
    return ok1 && ok2;
}

static bool CbCacheHas(int dlc) {             // still in the cache (the game can clear it)
    void *texD, *verD;
    if (!CbCacheDicts(texD, verD)) return false;
    static const MethodInfo *has = nullptr;
    if (!has) has = FindMethod(ClassOf(texD), "ContainsKey", 1, nullptr, nullptr);
    if (!has) return true;                    // can't tell: leave it
    void *a[] = { &dlc };
    return InvokeBool(has, texD, a, false);
}

// Our sheet and picture loaded and in the catalog and cache (again if the game freed them).
static bool CbLookEnsure(CbLive &l, bool force) {
    if (force) { l.tex.set(nullptr); l.icon.set(nullptr); l.cached = false; }
    if (!l.tex.get()) { std::lock_guard<std::mutex> g(sCbMx); CbShineCheckLocked(l.id); CbDrillCheckLocked(l.id); }   // an older import's shine and drill first
    void *tex = l.tex.get(), *icon = l.icon.get();
    if (!tex) { tex = CbLoadPng(CbFile(l.id, "sheet.png")); l.tex.set(tex); l.cached = false; }
    if (!icon) { icon = CbLoadPng(CbFile(l.id, "icon.png")); l.icon.set(icon); l.cached = false; }
    if (!tex) return false;
    int t = CbTexDlc(l.id);
    if (!CbCatalogEnsure(t, 3, 0)) return false;
    for (int sub = 0; sub <= 6; sub++) CbCatalogEnsure(t + 1 + sub, 2, sub);
    if (l.cached && !CbCacheHas(t)) l.cached = false;
    if (!l.cached) {
        bool ok = CbCacheSet(t, tex);
        for (int sub = 0; sub <= 6; sub++) ok = CbCacheSet(t + 1 + sub, icon ? icon : tex) && ok;
        l.cached = ok;
    }
    return true;
}

// ---- adding it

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
    CbSetI(shop, "itm_id", CB_SHOP_BASE + l.id);
    sNames.erase(CB_SHOP_BASE + l.id);   // (Skins.inc's names by id: an older library might have had another ball at this id)
    int no = CbOff(shop, "itm_name");
    if (no >= 0) At<void *>(shop, no) = NewString(l.spec.name.c_str());
    CbSetI(shop, "ifs", 0);   // not for sale
    // its own skin list: our sheet and our picture (catalog ids 991000+)
    void *links = N.si_dlcLink >= 0 ? At<void *>(tmpl, N.si_dlcLink) : nullptr;
    if (links) {
        Il2CppClass *lk = ClassOf(links);
        void *mine = NewObject(lk);
        const MethodInfo *ctor = FindMethod(lk, ".ctor", 0, nullptr, nullptr), *add = FindMethod(lk, "Add", 1, nullptr, nullptr);
        bool made = false;
        if (mine && ctor) Invoke(ctor, mine, nullptr, &made);
        if (made) {
            for (int i = 0; add && i < 8; i++) { int id = CbTexDlc(l.id) + i; void *a[] = { &id }; Invoke(add, mine, a); }
            At<void *>(shop, N.si_dlcLink) = mine;
        }
    }
    CbApplyNumbers(l, shop);
    static const MethodInfo *ladd = nullptr, *clone = nullptr, *addItem = nullptr;
    if (!ladd) ladd = FindMethod(ClassOf(list), "Add", 1, nullptr, nullptr);
    if (!clone) clone = FindMethod(ClassOf(inv), "CloneShopBall", 2, nullptr, nullptr);
    if (!addItem) addItem = FindMethod(ClassOf(inv), "AddItem", 1, nullptr, nullptr);
    bool ok = false;
    void *a1[] = { shop };
    if (ladd) Invoke(ladd, list, a1, &ok);
    if (!ok) { sCbLastError = "couldn't add the store entry"; return false; }
    l.shop.set(shop);
    int pid = 0;
    void *a2[] = { shop, &pid };
    void *item = clone ? (void *)Invoke(clone, inv, a2, &ok) : nullptr;
    if (!item || !addItem) { sCbLastError = "CloneShopBall failed"; return false; }
    if (l.rel.set) {   // as you left it
        CbSetI(item, "spinType", l.rel.spin);
        CbSetF(item, "axisTilt", l.rel.tilt);
        CbSetF(item, "axisRotation", l.rel.rot);
        CbSetF(item, "RPM", l.rel.rpm);
    }
    void *a3[] = { item };
    Invoke(addItem, inv, a3, &ok);
    if (!ok) { sCbLastError = "AddItem failed"; return false; }
    l.item.set(item);
    l.addedAt = sFrame;
    l.rackChecked = false;
    sCbAdds++;
    return true;
}

// Is our ball on the rack? (InventaryData._ballRenderersOnReturner, by the owned ball's id.)
static bool CbOnRack(void *item) {
    void *invd = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    int ro = invd ? CbOff(invd, "_ballRenderersOnReturner") : -1;
    void *dict = ro >= 0 ? At<void *>(invd, ro) : nullptr;
    int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
    Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
    int base = At<int>(item, N.item_baseId), sid = At<int>(item, N.item_itemId);
    for (int i = 0; ents && co >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents); i++) {
        const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;
        if (*(const int *)e < 0) continue;
        int key = *(const int *)(e + 8);
        if (key == base || key == sid) return true;
    }
    return false;
}

// Its release settings, kept when you change them (the release screen writes them on the owned ball).
static void CbKeepRelease(CbLive &l) {
    void *it = l.item.get();
    if (!it) return;
    int so = CbOff(it, "spinType"), to = CbOff(it, "axisTilt"), ro = CbOff(it, "axisRotation"), po = CbOff(it, "RPM");
    if (so < 0 || to < 0 || ro < 0 || po < 0) return;
    CbRelease now;
    now.set = true;
    now.spin = At<int>(it, so); now.tilt = At<float>(it, to); now.rot = At<float>(it, ro); now.rpm = At<float>(it, po);
    if (l.rel.set && now.spin == l.rel.spin && now.tilt == l.rel.tilt && now.rot == l.rel.rot && now.rpm == l.rel.rpm) return;
    l.rel = now;
    std::lock_guard<std::mutex> g(sCbMx);
    if (CbEntry *e = CbFindLocked(l.id)) { e->rel = now; CbWriteLocked(); }
}

// The realistic-oil cover of a live custom ball by its name, or -1 (RealisticOil.inc asks this first).
static int CbCoverFor(const Str &name) { for (CbLive &l : sCbLives) if (l.spec.name == name) return l.game.cover; return -1; }

// ---- Real core

struct CbOrig { float rgMin, rgMax, rgMax1; };
static std::map<void *, CbOrig> sCbCoreOrig;   // store entries Real core changed, with what they had
static ObjRef sCbCoreShops[64];
static int sCbCoreWrites = 0, sCbTensorSets = 0;
static Str sCbCoreLine = "-";
static void *sCbCoreItem = nullptr;            // the ball the core was set for
static float sCbCoreInt = 0;                   // ...its intermediate RG (0: symmetric)

static void CbCoreRestore() {
    for (auto &kv : sCbCoreOrig) {
        CbSetF(kv.first, "RGmin", kv.second.rgMin);
        CbSetF(kv.first, "RGmax", kv.second.rgMax);
        CbSetF(kv.first, "RGmax1", kv.second.rgMax1);
    }
    if (!sCbCoreOrig.empty()) BFLog("real core: %d store entries put back", (int)sCbCoreOrig.size());
    sCbCoreOrig.clear();
    for (ObjRef &r : sCbCoreShops) r.set(nullptr);
    sCbCoreItem = nullptr;
    sCbCoreInt = 0;
}

static void CbCoreTick(bool practice) {
    if (!practice || !gBF.realCore) { if (!sCbCoreOrig.empty() || sCbCoreItem) CbCoreRestore(); return; }
    if (sFrame % 10 == 0) {
        void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
        if (cur != sCbCoreItem) {                  // a new ball in play: its store entry gets its core
            sCbCoreItem = cur;
            sCbCoreInt = 0;
            void *shop = cur ? ShopItemOf(cur) : nullptr;
            if (!shop) { sCbCoreItem = nullptr; return; }
            float rgMin, rgMax, rgInt;
            CbLive *ml = N.item_itemId >= 0 ? CbLiveByShopId(At<int>(cur, N.item_itemId)) : nullptr;
            bool mine = ml != nullptr;
            Str name = Text(At<void *>(shop, N.shop_name));
            if (mine) { rgMin = ml->game.rgMin; rgMax = ml->game.rgMax; rgInt = ml->game.rgInt; }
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
            if (rgMax - rgInt >= 0.0005f) sCbCoreInt = rgInt;
        }
    }
    // the intermediate axis: the game sets (Imax, Imax, Imin) on each reset; an asymmetric core gets (Imax, Iint, Imin)
    if (!sCbCoreInt || sFrame % 5 != 0 || (sLoc != LOC_START_POS && sLoc != LOC_BALL_RETURNER)) return;
    static const MethodInfo *getT = nullptr, *setT = nullptr, *getM = nullptr;
    if (!getT) { getT = Meth(N.Rigidbody, "get_inertiaTensor", 0); setT = Meth(N.Rigidbody, "set_inertiaTensor", 1); getM = Meth(N.Rigidbody, "get_mass", 0); }
    void *rb = BallBody();
    if (!rb || !getT || !setT || !getM) return;
    bool ok = false;
    Il2CppObject *bt = Invoke(getT, rb, nullptr, &ok);
    if (!ok || !bt) return;
    float t[3];
    memcpy(t, Unbox(bt), sizeof(t));
    if (fabsf(t[0] - t[1]) > t[0] * 1e-4f) return;   // not the game's fresh (Imax, Imax, Imin): set already
    Il2CppObject *bm = Invoke(getM, rb, nullptr, &ok);
    float m = (ok && bm) ? *(float *)Unbox(bm) : -1.f;
    if (m <= 0) return;
    t[1] = m * powf(sCbCoreInt * 0.0254f, 2.f);
    void *a[] = { t };
    Invoke(setT, rb, a, &ok);
    if (ok) sCbTensorSets++;
}

static bool CbPresetOn();   // (RackPresets.inc: a rack preset decides the rack, so no "rack full" check)
static void CbProbeTick();   // (below: what the game draws the ball in use with)
static void CbGripTick();    // (below: our drill's pin and thumb hole on our ball's renderers)

// The game rebuilds its store (ItemHolder.SetShopItems: a new list from its server, as when it reconnects coming back
// from the background) and can rebuild its inventory: ours is in neither then, and the physics finds no store entry
// for the ball in your hand (RunPsycsTest.setBallPhysParams -> BallDescription.getCenterMass throws every step: the
// ball stops at the line). Our entry, and our ball if it went too, are put back. True when anything was.
static int sCbStorePutBacks = 0, sCbItemPutBacks = 0;
static double sCbRepairHold = 0;               // (emulator trial: no putting back until then, to see the bug)
static bool CbKeepOneInGame(CbLive &L) {
    void *holder = CbHolder(), *inv = CbInventory(holder), *list = ShopItemsList(), *shop = L.shop.get();
    if (!holder || !inv || !list || !shop || !L.id || !L.added) return false;
    int sid = CB_SHOP_BASE + L.id;
    bool fixed = false, ok = false;
    if (!FindShopItem(sid)) {
        static const MethodInfo *ladd = nullptr;
        if (!ladd) ladd = FindMethod(ClassOf(list), "Add", 1, nullptr, nullptr);
        void *a[] = { shop };
        if (ladd) Invoke(ladd, list, a, &ok);
        if (ok && FindShopItem(sid)) {
            sCbStorePutBacks++; fixed = true;
            BFLog("custom ball %d (%s): the game rebuilt its store (back from the background?): its entry put back", L.id, L.spec.name.c_str());
        }
    }
    if (!CbItemByShop(holder, sid)) {
        static const MethodInfo *clone = nullptr, *addItem = nullptr;
        if (!clone) clone = FindMethod(ClassOf(inv), "CloneShopBall", 2, nullptr, nullptr);
        if (!addItem) addItem = FindMethod(ClassOf(inv), "AddItem", 1, nullptr, nullptr);
        int pid = 0;
        void *a2[] = { shop, &pid };
        void *item = clone ? (void *)Invoke(clone, inv, a2, &ok) : nullptr;
        if (item && addItem) {
            CbKeepRelease(L);   // (its release settings, from the old one)
            if (L.rel.set) {
                CbSetI(item, "spinType", L.rel.spin); CbSetF(item, "axisTilt", L.rel.tilt);
                CbSetF(item, "axisRotation", L.rel.rot); CbSetF(item, "RPM", L.rel.rpm);
            }
            void *a3[] = { item };
            Invoke(addItem, inv, a3, &ok);
            if (ok) {
                L.item.set(item);
                sCbItemPutBacks++; fixed = true;
                CbInventoryChanged(holder, false);
                BFLog("custom ball %d (%s): the game rebuilt its inventory: the ball put back", L.id, L.spec.name.c_str());
            }
        }
    }
    return fixed;
}
static bool CbKeepInGame() {   // every live ball
    if (BFNow() < sCbRepairHold) return false;
    bool fixed = false;
    for (CbLive &l : sCbLives) fixed = CbKeepOneInGame(l) || fixed;
    return fixed;
}

// Emulator trial: the game's own store rebuild (SetShopItems with its list less ours), as when it reconnects, on the
// game's thread; no putting back for holdSeconds (to see what it did). BFBallTestStoreRebuild asks for it.
static std::atomic<int> sCbTestRebuild{ -1 };
static void CbTestRebuildTick() {
    int hold = sCbTestRebuild.exchange(-1);
    if (hold < 0) return;
    void *holder = CbHolder(), *list = ShopItemsList();
    static const MethodInfo *setItems = nullptr;
    if (!setItems && holder) setItems = FindMethod(ClassOf(holder), "SetShopItems", 1, nullptr, nullptr);
    ListView lv;
    if (!holder || !list || !setItems || !ReadList(list, lv)) { BFLog("store rebuild test: the game's store isn't ready"); return; }
    Il2CppClass *lk = ClassOf(list);
    void *fresh = NewObject(lk);
    const MethodInfo *ctor = FindMethod(lk, ".ctor", 0, nullptr, nullptr), *add = FindMethod(lk, "Add", 1, nullptr, nullptr);
    bool ok = false;
    if (fresh && ctor) Invoke(ctor, fresh, nullptr, &ok);
    if (!ok || !add) { BFLog("store rebuild test: couldn't make a list"); return; }
    int kept = 0;
    for (int i = 0; i < lv.size; i++) {
        void *it = lv.items[i];
        int io = it ? CbOff(it, "itm_id") : -1;
        if (!it || (io >= 0 && CbIsOursId(At<int>(it, io)))) continue;
        void *a[] = { it };
        Invoke(add, fresh, a);
        kept++;
    }
    void *a[] = { fresh };
    Invoke(setItems, holder, a, &ok);
    sCbRepairHold = BFNow() + hold;
    BFLog("store rebuild test: SetShopItems with %d entries (ours left out) %s; putting back held %d s", kept, ok ? "done" : "failed", hold);
}
Str BFBallTestStoreRebuild(int holdSeconds) {
    sCbTestRebuild = holdSeconds < 0 ? 0 : holdSeconds;
    return "asked";
}

// The library ids that should be in the game (with sCbMx held): a rack preset's custom balls when one is on
// (RackPresets.inc), else the ball in use.
static bool RkWantedCustomLocked(std::vector<int> &ids);
static std::vector<int> CbWantedIdsLocked() {
    std::vector<int> ids;
    if (RkWantedCustomLocked(ids)) return ids;
    if (sCbActive) ids.push_back(sCbActive);
    return ids;
}

// A library entry's numbers and drill into a live ball (the game objects it has stay).
static void CbLiveFrom(CbLive &l, const CbEntry &e) {
    l.id = e.id; l.spec = CbSpecOf(e); l.game = e.game; l.rel = e.rel;
    for (int q = 0; q < 3; q++) l.pin[q] = e.drill.pin[q];
    l.pinMoved = e.drill.pin[2] < 0.99999f;   // (the game's own spot is (0, 0, 1))
    l.noThumb = e.drill.noThumb;
}

static void CbClearKeep();   // (below, with a clear ball's shell)

// Every frame: the live custom balls into the game in Practice, out of it otherwise; their looks; Real core.
static void CustomBallsTick() {
    if (!sSettled) return;
    if (!sCbCleaned) { void *h = CbHolder(); if (!h) return; sCbCleaned = true; CbRemoveAll(true); }   // a crash in Practice can leave ours in the local copy
    bool practice = InPracticeOil();
    CbClearKeep();
    CbTestRebuildTick();
    CbCoreTick(practice);
    if (sFrame % 15 == 7) {                        // which custom ball is your current ball (the menu shows it first)
        int held = 0;
        if (practice && N.item_itemId >= 0) {
            void *item = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
            int sid = item ? At<int>(item, N.item_itemId) : 0;
            if (CbLive *l = sid ? CbLiveByShopId(sid) : nullptr) held = l->id;
        }
        sCbHeld = held;
    }
    int ver = sCbVersion.load(), look = sCbLookVersion.load();
    if (ver != sCbLiveVersion) {                   // the library changed: which balls are live, and their numbers
        std::vector<CbLive> want;
        Str refused;
        {
            std::lock_guard<std::mutex> g(sCbMx);
            CbReadLocked();
            for (int id : CbWantedIdsLocked()) {
                const CbEntry *e = CbFindLocked(id);
                if (!e || (int)want.size() >= CB_LIVE_MAX) continue;
                Str m = CbInGameLocked(e->spec);
                if (!m.empty()) { if (id == sCbActive) refused = CbInGameText(e->spec, m); continue; }
                CbLive l;
                CbLiveFrom(l, *e);
                want.push_back(l);
            }
        }
        // balls no longer wanted come out; the ones staying keep their game objects with the new numbers
        for (CbLive &old : sCbLives) {
            bool stays = false;
            for (CbLive &w : want) if (w.id == old.id) stays = true;
            if (!stays && old.added) CbRemove(false, &old);
        }
        for (CbLive &w : want)
            if (CbLive *old = CbLiveById(w.id)) {
                w.shop = old->shop; w.item = old->item; w.tex = old->tex; w.icon = old->icon;
                w.added = old->added; w.addedAt = old->addedAt; w.cached = old->cached;
                w.rackChecked = old->rackChecked; w.onRack = old->onRack;
                if (void *shop = w.shop.get()) CbApplyNumbers(w, shop);   // (a drill's Hook, a new RG)
            }
        sCbLives.swap(want);
        for (CbLive &gone : want)   // (the old list: a ball no longer live lets go of its sheet and picture)
            if (!CbLiveById(gone.id)) { gone.tex.set(nullptr); gone.icon.set(nullptr); gone.shop.set(nullptr); gone.item.set(nullptr); }
        sCbPresent = false;
        for (CbLive &l : sCbLives) sCbPresent = sCbPresent || l.added;
        sCbLiveVersion = ver;
        sCbLiveLook = look;
        CbSetStatus(CbLiveById(sCbActive) ? Str("It joins your arsenal in Practice.") : refused);
    }
    if (sCbStoreLive.empty() ? sFrame % 120 == 0 : sFrame % 3600 == 0) {   // the game's store names (new balls from its server)
        void *list = ShopItemsList();
        ListView lv;
        std::vector<Str> names;
        if (list && N.shop_name >= 0 && ReadList(list, lv))
            for (int i = 0; i < lv.size; i++) {
                void *it = lv.items[i];
                if (!it || Str(ClassName(ClassOf(it)) ? ClassName(ClassOf(it)) : "") != "mdl_Shop_Item_Ball") continue;
                int io = CbOff(it, "itm_id");
                if (io < 0 || CbIsOursId(At<int>(it, io))) continue;
                Str n = Text(At<void *>(it, N.shop_name));
                if (!n.empty()) names.push_back(n);
            }
        if (!names.empty()) { std::lock_guard<std::mutex> g(sCbMx); sCbStoreLive.swap(names); }
    }
    if (!practice || sCbLives.empty()) {
        if (sCbPresent) { CbRemoveAll(false); sCbPresent = false; }
        CbGripTick();   // (puts the game's pin and thumb hole back)
        return;
    }
    // each live ball not in the game yet goes in, at the rack or the screen above it, once its sheet is in the game's
    // cache (no white flash; ~5 s at most each)
    // (2.0.3: on frame 20 of each half second, not 0 where the oil and pin passes run)
    if ((sLoc == LOC_UPPER_SCREEN || sLoc == LOC_BALL_RETURNER) && sFrame % 30 == 20) {
        void *holder = CbHolder();
        bool changed = false;
        for (CbLive &l : sCbLives) {
            if (l.added || !holder) continue;
            if (!CbLookEnsure(l, false)) continue;
            if (!l.cached && ++l.waits < 10) continue;
            l.waits = 0;
            if (!CbItemByShop(holder, CB_SHOP_BASE + l.id)) {
                if (CbAdd(l, CbTemplate())) {
                    changed = true;
                    BFLog("custom ball %d (%s) in the arsenal (Practice)", l.id, l.spec.name.c_str());
                } else {
                    sCbFails++;
                    BFLog("custom ball %d: %s", l.id, sCbLastError.c_str());
                    if (l.id == sCbActive) CbSetStatus("Couldn't add it: " + sCbLastError);
                    continue;
                }
            }
            l.added = true;
            if (!sCbPresent) sCbLastReal = gBF.realCore;
            sCbPresent = true;
        }
        if (changed) CbInventoryChanged(holder, false);
    }
    if (!sCbPresent) return;
    if (sFrame % 15 == 0 && CbKeepInGame()) {   // the game rebuilt its store / inventory: ours back in both
        sNeedRackRefresh = true;
        if (sCbCoreItem) CbCoreRestore();          // (Real core: the rebuilt store's entries get theirs again)
    }
    bool realChanged = gBF.realCore != sCbLastReal;
    sCbLastReal = gBF.realCore;
    bool lookChanged = look != sCbLiveLook;
    sCbLiveLook = look;
    int k = -1;                                    // (2.0.3: each ball's checks on its own frames: 10 balls at once
    for (CbLive &l : sCbLives) {                   //  made one frame do ten of each)
        k++;
        if (!l.added) continue;
        void *shop = l.shop.get(), *item = l.item.get();
        if (shop && realChanged) CbApplyNumbers(l, shop);   // follows Real core
        if (lookChanged) {                         // your own picture or the website's again: the game reloads it
            if (CbLookEnsure(l, true)) { sNeedRackRefresh = true; ReloadInHand(shop); }
        } else if ((sFrame + k * 11) % 120 == 0 || (!l.cached && sFrame % 15 == 0)) CbLookEnsure(l, false);   // still loaded and cached
        if (item && !l.rackChecked && !CbPresetOn() && sFrame - l.addedAt > 90 && (sLoc == LOC_UPPER_SCREEN || sLoc == LOC_BALL_RETURNER)) {
            l.rackChecked = true;
            l.onRack = CbOnRack(item);
            int eq = CbOff(item, "isEquip");
            if (!l.onRack && eq >= 0) {            // no room: it waits in the arsenal, not on the rack
                At<bool>(item, eq) = false;
                sCbRackFulls++;
                CbInventoryChanged(CbHolder(), false);
                if (l.id == sCbActive)
                    CbSetStatus(l.spec.name + " is in your arsenal, but your ball rack is full: take a ball off the rack in the Arsenal, then put " + l.spec.name + " on it.");
            } else if (l.id == sCbActive) CbSetStatus(l.spec.name + " is in your arsenal and on the ball rack (Practice).");
        }
        if (item && (sFrame + k * 5 + 3) % 60 == 0) CbKeepRelease(l);
    }
    CbProbeTick();
    CbGripTick();
}

// What the game draws the ball in use with (Copy debug info, every 5 s in Practice): the sheet's alpha as the game
// loaded it (its shader reflects by it) against the finish's, and for the ball you see and our ball on the rack
// whether they show our sheet and with which shader.
static Str sCbProbe;
static void *RgBallGo();   // (RealisticOil.inc, included after this file: the ball you see)
static void CbProbeTick() {
    CbLive *L = CbLiveInUse();
    if (!sCbPresent || !L || sFrame % 300 != 150) return;
    void *tex = L->tex.get();
    Str line = Fmt("finish shine %.2f", BPBallShine(L->spec));
    static const MethodInfo *getPixel = nullptr, *getShader = nullptr;
    if (!getPixel && N.Texture2D) getPixel = FindMethod(N.Texture2D, "GetPixel", 2, nullptr, nullptr);
    if (!getShader && N.Material) getShader = Meth(N.Material, "get_shader", 0);
    if (tex && getPixel) {
        int x = 0, y = 0;
        void *a[] = { &x, &y };
        bool ok = false;
        Il2CppObject *c = Invoke(getPixel, tex, a, &ok);
        if (ok && c) line += Fmt(", sheet alpha %.2f in the game", ((float *)Unbox(c))[3]);
    }
    // every renderer under the object (the ball, its finger-hole inserts, the stat arcs...): the one wearing our sheet
    static const MethodInfo *inKids = nullptr;
    if (!inKids && N.GameObject) inKids = FindMethod(N.GameObject, "GetComponentsInChildren", 2, nullptr, nullptr);
    auto shows = [&](void *go, const char *what) {
        bool ok = false, incl = true;
        void *a[] = { N.tRenderer, &incl };
        Il2CppArray *rs = Alive(go) && inKids ? (Il2CppArray *)Invoke(inKids, go, a, &ok) : nullptr;
        Str others;
        for (size_t i = 0; rs && i < Len(rs) && i < 16; i++) {
            void *r = ((void **)Data(rs))[i];
            void *mat = r && N.R_getSharedMat ? (void *)Invoke(N.R_getSharedMat, r, nullptr, &ok) : nullptr;
            if (!mat) continue;
            void *mt = N.M_getMainTex ? (void *)Invoke(N.M_getMainTex, mat, nullptr, &ok) : nullptr;
            void *sh = getShader ? (void *)Invoke(getShader, mat, nullptr, &ok) : nullptr;
            if (mt == tex) { line += Fmt(" | %s: ours (%s), shader %s", what, NameOf(r).c_str(), sh ? NameOf(sh).c_str() : "?"); return; }
            if (others.size() < 120) others += Fmt("%s%s", others.empty() ? "" : ", ", sh ? NameOf(sh).c_str() : "?");
        }
        line += Fmt(" | %s: not ours (%d parts: %s)", what, rs ? (int)Len(rs) : 0, others.c_str());
    };
    void *see = RgBallGo();
    void *cur = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (see && cur && N.item_itemId >= 0 && At<int>(cur, N.item_itemId) == CB_SHOP_BASE + L->id) shows(see, "in your hand");
    void *invd = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance"), *item = L->item.get();
    int ro = invd ? CbOff(invd, "_ballRenderersOnReturner") : -1;
    void *dict = ro >= 0 ? At<void *>(invd, ro) : nullptr;
    int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
    Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
    for (int i = 0; item && ents && co >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents); i++) {
        const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;   // Entry<int, GameObject>
        int key = *(const int *)(e + 8);
        if (*(const int *)e < 0 || (key != At<int>(item, N.item_baseId) && key != At<int>(item, N.item_itemId))) continue;
        shows(*(void *const *)(e + 16), "on the rack");
        break;
    }
    sCbProbe = line;
}

// Our ball's drill on the game's grip (BallDrill.h; VERIFIED_NOTES: the 3D ball's grip). The game draws its pin
// (ball_pin1 / ball_pin2) at (0, 0, 1), just below the finger holes, and its holes the same on every ball: the sphere
// (bowling_ball) is whole, and a mask drawn before it (cut_holes, queue 1999) keeps it from drawing over the holes'
// insides (ball_holes 1998: their bottoms; the inserts, the thumb's ball_holes_thumbs_one). On the renderers showing
// our ball (in your hand, our rack slot): the pin turned to where the drill has it (about the ball mesh's centre, from
// (0, 0, 1)); with no thumb hole, a plug (BPThumbPlug: a patch of the ball's own surface, our own mesh with a copy of
// the ball's material) drawn before the mask (queue 1997) covers the thumb, and the thumb's insert is turned off. The
// phone can't read or cut the game's hole meshes (2.0.1's first build tried: none copied, and the insert off showed a
// see-through hole, seen on a device), so nothing of the game's is changed but the insert's switch and the pin's turn.
// The game reuses the hand's renderer for every ball, so all of it goes back when another ball is shown; checked twice
// a second (AGENTS.md: the game replaces its own things).
struct CbGripOwn { Quat rot, set; float to[3] = { 0, 0, 1 }; };
static std::map<void *, CbGripOwn> sCbPinOwn;     // each pin transform turned: its own rotation, ours, and where it's turned to
struct CbPlug { Ref go, mat; void *srcMat = nullptr, *srcTex = nullptr; };
static std::map<void *, CbPlug> sCbPlugs;         // each sphere renderer (bowling_ball) -> its thumb plug
static Ref sCbPlugMesh;                           // the plug's mesh (the same under every sphere: the thumb is the same)
static std::vector<Ref> sCbThumbOff;              // the thumb inserts turned off
static int sCbPinSets = 0, sCbPinBacks = 0, sCbPlugsMade = 0, sCbPlugsOn = 0, sCbPlugsOff = 0;
static const char *sCbPlugWhy = "";               // why a plug couldn't be made (debug info)

// A new Mesh from a BPPlugMesh (its vertices, normals, UVs and triangles), kept loaded; null with why. (The thumb
// plug's and a clear ball's core.)
static void *CbMeshMake(const BPPlugMesh &pm, const char **why) {
    static Il2CppClass *meshK = nullptr, *v3 = nullptr, *v2 = nullptr, *i32 = nullptr;
    static const MethodInfo *ctor, *sv, *sn, *su, *st, *rb;
    if (!meshK) {
        meshK = FindClass("UnityEngine", "Mesh");
        v3 = FindClass("UnityEngine", "Vector3"); v2 = FindClass("UnityEngine", "Vector2"); i32 = FindClass("System", "Int32");
        ctor = XM(meshK, ".ctor", 0);
        sv = XM(meshK, "set_vertices", 1, "UnityEngine.Vector3[]");
        sn = XM(meshK, "set_normals", 1, "UnityEngine.Vector3[]");
        su = XM(meshK, "set_uv", 1, "UnityEngine.Vector2[]");
        st = XM(meshK, "set_triangles", 1, "System.Int32[]");
        rb = XM(meshK, "RecalculateBounds", 0);
    }
    if (!meshK || !v3 || !v2 || !i32 || !ctor || !sv || !sn || !su || !st) { *why = "no Mesh methods"; return nullptr; }
    size_t nv = pm.pos.size() / 3;
    Il2CppObject *mesh = NewObject(meshK);
    bool ok = false;
    if (mesh) Invoke(ctor, mesh, nullptr, &ok);
    Il2CppArray *pv = ok ? NewArray(v3, nv) : nullptr, *pn = pv ? NewArray(v3, nv) : nullptr, *pu = pn ? NewArray(v2, nv) : nullptr,
                *pt = pu ? NewArray(i32, pm.tris.size()) : nullptr;
    if (!pt) { *why = "the mesh or its arrays weren't made"; return nullptr; }
    memcpy(Data(pv), pm.pos.data(), nv * 12);
    memcpy(Data(pn), pm.nrm.data(), nv * 12);
    memcpy(Data(pu), pm.uv.data(), nv * 8);
    memcpy(Data(pt), pm.tris.data(), pm.tris.size() * 4);
    bool a1 = false, a2 = false, a3 = false, a4 = false;
    void *x1[] = { pv }, *x2[] = { pn }, *x3[] = { pu }, *x4[] = { pt };
    Invoke(sv, mesh, x1, &a1); Invoke(sn, mesh, x2, &a2); Invoke(su, mesh, x3, &a3); Invoke(st, mesh, x4, &a4);
    if (!a1 || !a2 || !a3 || !a4) { *why = "the mesh's arrays weren't taken"; return nullptr; }
    if (rb) Invoke(rb, mesh, nullptr);
    DontUnload(mesh);
    return mesh;
}

// The plug's mesh, made once: BPThumbPlug's vertices, normals, UVs and triangles in a new Mesh.
static void *CbPlugMesh() {
    if (void *m = sCbPlugMesh.get()) return m;
    BPPlugMesh pm;
    BPThumbPlug(pm);
    void *mesh = CbMeshMake(pm, &sCbPlugWhy);
    if (!mesh) return nullptr;
    sCbPlugMesh.set(mesh);
    BFLog("custom balls: thumb plug mesh made, %zu vertices, %zu triangles", pm.pos.size() / 3, pm.tris.size() / 3);
    return mesh;
}

// What a child renderer of a ball needs, resolved once (the game's build keeps only some of these: SetParent(p)
// without worldPositionStays, MeshFilter.set_mesh and Renderer.set_material without their shared forms; research run
// 49196650637); missing names what isn't there.
struct CbChildApi {
    const MethodInfo *goCtor = nullptr, *addComp = nullptr, *setParent = nullptr, *setLocalPos = nullptr, *setLocalScale = nullptr,
                     *getLayer = nullptr, *setLayer = nullptr, *sharedMat = nullptr, *setMat = nullptr, *setQueue = nullptr,
                     *copyProps = nullptr, *mainTex = nullptr, *mfSet = nullptr, *shadows = nullptr, *receive = nullptr;
    Il2CppClass *mfK = nullptr, *mrK = nullptr;
    char missing[160] = "";
};
static CbChildApi &CbChild() {
    ExtraResolve();
    static CbChildApi A;
    static bool done = false;
    if (done) return A;
    done = true;
    A.mfK = FindClass("UnityEngine", "MeshFilter"); A.mrK = FindClass("UnityEngine", "MeshRenderer");
    A.goCtor = XM(X.GameObject, ".ctor", 1, "System.String");
    A.addComp = XM(X.GameObject, "AddComponent", 1, "System.Type");
    A.setParent = XM(X.Transform, "SetParent", 1, "UnityEngine.Transform");
    if (!A.setParent) A.setParent = XM(X.Transform, "set_parent", 1, "UnityEngine.Transform");
    A.setLocalPos = XM(X.Transform, "set_localPosition", 1, "UnityEngine.Vector3");
    A.setLocalScale = XM(X.Transform, "set_localScale", 1, "UnityEngine.Vector3");
    A.getLayer = XM(X.GameObject, "get_layer", 0); A.setLayer = XM(X.GameObject, "set_layer", 1, "System.Int32");
    A.sharedMat = XM(N.Renderer, "get_sharedMaterial", 0); A.setMat = XM(N.Renderer, "set_sharedMaterial", 1, "UnityEngine.Material");
    if (!A.setMat) A.setMat = XM(N.Renderer, "set_material", 1, "UnityEngine.Material");
    A.setQueue = XM(X.Material, "set_renderQueue", 1, "System.Int32");
    A.copyProps = XM(X.Material, "CopyPropertiesFromMaterial", 1, "UnityEngine.Material");
    A.mainTex = XM(X.Material, "get_mainTexture", 0);
    A.mfSet = A.mfK ? XM(A.mfK, "set_sharedMesh", 1, "UnityEngine.Mesh") : nullptr;
    if (!A.mfSet && A.mfK) A.mfSet = XM(A.mfK, "set_mesh", 1, "UnityEngine.Mesh");
    const struct { const MethodInfo *m; const char *n; } need[] = {
        { A.goCtor, "GameObject(name)" }, { A.addComp, "AddComponent" }, { A.setParent, "SetParent" }, { A.setLocalPos, "localPosition" },
        { A.setLocalScale, "localScale" }, { A.sharedMat, "sharedMaterial" }, { A.setMat, "set_material" }, { A.setQueue, "renderQueue" },
        { A.mfSet, "MeshFilter.mesh" }, { X.mat_ctor, "Material(Material)" }, { N.Comp_getTransform, "Component.transform" },
        { N.GO_getTransform, "GameObject.transform" }, { N.GetGameObject, "gameObject" }, { X.go_setActive, "SetActive" },
        { N.Tr_setLocalRot, "localRotation" } };
    for (const auto &n : need)
        if (!n.m) snprintf(A.missing + strlen(A.missing), sizeof(A.missing) - strlen(A.missing), "%s%s", *A.missing ? ", " : "no ", n.n);
    A.shadows = XM(N.Renderer, "set_shadowCastingMode", 1); A.receive = XM(N.Renderer, "set_receiveShadows", 1, "System.Boolean");
    return A;
}

// A new child of a sphere renderer's transform (its frame: centred, turned and sized as it is) drawing mesh with a new
// material copied from src (the sphere's) at queue, on the sphere's layer, casting and taking no shadows: its
// GameObject (and the material in matOut), or null with why. (The thumb plug and a clear ball's core.)
static void *CbChildMake(void *sphere, const char *name, void *mesh, void *src, int queue, void **matOut, const char **why) {
    CbChildApi &A = CbChild();
    if (*A.missing) { *why = A.missing; return nullptr; }
    bool ok = false;
    Il2CppObject *g = NewObject(X.GameObject);
    void *na[] = { NewString(name) };
    if (g) Invoke(A.goCtor, g, na, &ok);
    if (!ok || !Alive(g)) { *why = "no GameObject"; return nullptr; }
    void *ta1[] = { TypeOf(A.mfK) }, *ta2[] = { TypeOf(A.mrK) };
    void *mf = Invoke(A.addComp, g, ta1, &ok);
    void *mr = ok ? Invoke(A.addComp, g, ta2, &ok) : nullptr;
    Il2CppObject *mat = NewObject(X.Material);
    void *ma[] = { src };
    bool okm = false;
    if (mat) Invoke(X.mat_ctor, mat, ma, &okm);
    if (!Alive(mf) || !Alive(mr) || !okm) {
        *why = "its parts weren't made";
        if (X.obj_destroy) { void *d[] = { g }; Invoke(X.obj_destroy, nullptr, d); }
        return nullptr;
    }
    void *qa[] = { &queue };
    Invoke(A.setQueue, mat, qa);
    void *sm[] = { mesh }, *sa[] = { mat };
    Invoke(A.mfSet, mf, sm);
    Invoke(A.setMat, mr, sa);
    if (A.shadows) { int none = 0; void *a[] = { &none }; Invoke(A.shadows, mr, a); }
    if (A.receive) { bool no = false; void *a[] = { &no }; Invoke(A.receive, mr, a); }
    void *sgo = Invoke(N.GetGameObject, sphere, nullptr, &ok);
    if (sgo && A.getLayer && A.setLayer) { Il2CppObject *l = Invoke(A.getLayer, sgo, nullptr, &ok); if (ok && l) { int li = *(int *)Unbox(l); void *la[] = { &li }; Invoke(A.setLayer, g, la); } }
    void *str = Invoke(N.Comp_getTransform, sphere, nullptr, &ok), *gtr = Invoke(N.GO_getTransform, g, nullptr, &ok);
    void *pa[] = { str };
    if (str && gtr) Invoke(A.setParent, gtr, pa, &ok);
    if (!ok || !str || !gtr) { *why = "not put under the ball"; void *d[] = { g }; if (X.obj_destroy) Invoke(X.obj_destroy, nullptr, d); return nullptr; }
    // SetParent keeps the world place: the child goes to the sphere's own frame (its centre, turned and sized as it is)
    BFVec3 zero = { 0, 0, 0 }, one = { 1, 1, 1 };
    Quat id = { 0, 0, 0, 1 };
    void *za[] = { &zero }, *oa[] = { &one }, *ia[] = { &id };
    Invoke(A.setLocalPos, gtr, za); Invoke(N.Tr_setLocalRot, gtr, ia); Invoke(A.setLocalScale, gtr, oa);
    if (matOut) *matOut = mat;
    return g;
}

// The plug under a sphere renderer, made if it isn't there, shown or hidden; its material kept a copy of the sphere's
// (our sheet, its offset, the reflection) drawn at queue 1997. True when it's there and showing as asked.
static bool CbPlugShow(void *sphere, bool on) {
    CbChildApi &A = CbChild();
    auto it = sCbPlugs.find(sphere);
    void *go = it != sCbPlugs.end() ? it->second.go.get() : nullptr;
    if (!on) {
        if (go && X.go_setActive && X.go_activeSelf && InvokeBool(X.go_activeSelf, go, nullptr, false)) {
            bool off = false; void *a[] = { &off }; Invoke(X.go_setActive, go, a); sCbPlugsOff++;
        }
        return true;
    }
    if (*A.missing) { sCbPlugWhy = A.missing; return false; }
    bool ok = false;
    void *src = Invoke(A.sharedMat, sphere, nullptr, &ok);
    if (!ok || !Alive(src)) { sCbPlugWhy = "the ball has no material"; return false; }
    if (!go) {   // a new plug: a child of the sphere's transform (its frame), on its layer
        void *mesh = CbPlugMesh();
        if (!mesh) return false;
        void *mat = nullptr;
        void *g = CbChildMake(sphere, "BowlingPlus thumb plug", mesh, src, 1997, &mat, &sCbPlugWhy);
        if (!g) return false;
        CbPlug &p = sCbPlugs[sphere];
        p.go.set(g); p.mat.set(mat); p.srcMat = src; p.srcTex = A.mainTex ? Invoke(A.mainTex, src, nullptr) : nullptr;
        go = g;
        sCbPlugsMade++;
        BFLog("custom balls: thumb plug made under %s (layer from the ball)", NameOf(sphere).c_str());
    } else {     // the ball's material or its sheet changed since: ours follows (our look, the game's reload)
        CbPlug &p = it->second;
        void *tex = A.mainTex ? Invoke(A.mainTex, src, nullptr) : nullptr, *mat = p.mat.get();
        if (mat && (src != p.srcMat || tex != p.srcTex)) {
            if (A.copyProps) { void *a[] = { src }; Invoke(A.copyProps, mat, a); }
            else if (X.mat_setTex) { void *a[] = { tex }; Invoke(X.mat_setTex, mat, a); }
            int q = 1997;
            void *qa[] = { &q };
            Invoke(A.setQueue, mat, qa);
            p.srcMat = src; p.srcTex = tex;
        }
    }
    if (X.go_activeSelf && !InvokeBool(X.go_activeSelf, go, nullptr, true)) { bool t = true; void *a[] = { &t }; Invoke(X.go_setActive, go, a); sCbPlugsOn++; }
    return true;
}

// The turn from the game's pin spot (0, 0, 1) to a pin (OBJ frame), in Unity's frame (the OBJ frame with x flipped):
// about (0, 0, 1) x pin.
static Quat CbArcTo(const float pin[3]) {
    float p[3] = { -pin[0], pin[1], pin[2] };
    float ax[3] = { -p[1], p[0], 0 }, s2 = sqrtf(ax[0] * ax[0] + ax[1] * ax[1]);
    float ang = acosf(std::max(-1.f, std::min(1.f, p[2])));
    Quat q = { 0, 0, 0, 1 };
    if (s2 > 1e-6f) { float sh = sinf(ang * 0.5f) / s2; q = { ax[0] * sh, ax[1] * sh, 0, cosf(ang * 0.5f) }; }
    else if (p[2] < 0) q = { 1, 0, 0, 0 };   // (straight opposite: half a turn about x)
    return q;
}

// ---- 2.0.3: a clear ball (BallClear.h) wherever the game draws it. Its sphere's material goes on one of the game's
// see-through shaders (the sheet's alpha then the shell's opacity; _Color's alpha 1, the game's balls have 0), drawn
// after everything solid (queue 3000); inside, the core: our gem and its pin's rod, each a child of the sphere (its
// frame, as the thumb plug), a copy of the ball's material (its reflection) with no sheet and the core's colour,
// opaque at queue 2001 (after the holes and their mask, 1998 and 1999: hidden where you look into a hole), turned to
// the ball's pin. The game reuses the hand's renderer and material for every ball: a material we changed goes back
// the frame it wears another sheet (CbClearKeep), the core hidden (CbGripShow, twice a second).
struct CbClearMat { Ref mat; void *sphere = nullptr, *shader0 = nullptr, *tex = nullptr; BFColor color0 = { 1, 1, 1, 1 }; };
static std::vector<CbClearMat> sCbClearMats;      // sphere materials made see-through, and what they had
struct CbCore { Ref gem, pin; float to[3] = { 0, 0, 0 }; };
static std::map<void *, CbCore> sCbCores;         // each sphere renderer -> its core (the gem and its pin's rod)
static Ref sCbGemMesh, sCbRodMesh, sCbClearShader;
static const char *sCbClearShaderName = "", *sCbClearWhy = "";
static int sCbClearSets = 0, sCbClearBacks = 0, sCbCoresMade = 0, sCbClearSought = -100000;

// The Shader and Material methods a clear ball needs (all in the game's build: research run 49887670322).
struct CbClearApi { const MethodInfo *find = nullptr, *getShader = nullptr, *setShader = nullptr, *getColor = nullptr, *setColor = nullptr; };
static CbClearApi &CbClearM() {
    static CbClearApi A;
    static bool done = false;
    if (done) return A;
    done = true;
    Il2CppClass *sh = FindClass("UnityEngine", "Shader");
    A.find = sh ? XM(sh, "Find", 1, "System.String") : nullptr;
    A.getShader = XM(X.Material, "get_shader", 0);
    A.setShader = XM(X.Material, "set_shader", 1, "UnityEngine.Shader");
    A.getColor = XM(X.Material, "get_color", 0);
    A.setColor = XM(X.Material, "set_color", 1, "UnityEngine.Color");
    return A;
}

// The see-through shader for a clear shell: the game's glass ("Steklo 1": a reflection cubemap as the balls' own shader
// has, so the ball's _Cube and _ReflectColor carry over), else its specular glass, else Unity's legacy ones its files
// carry; looked for again every 10 seconds while none is loaded (they come with the lanes' scene).
static void *CbClearShader() {
    if (void *s = sCbClearShader.get()) return s;
    CbClearApi &A = CbClearM();
    if (!A.find) { sCbClearWhy = "no Shader.Find"; return nullptr; }
    if (sFrame - sCbClearSought < 600) return nullptr;
    sCbClearSought = sFrame;
    static const char *const names[] = { "Reflective/Transparent/Diffuse", "Reflective/Cubemapper/Transparent Specular",
                                         "Legacy Shaders/Transparent/Specular", "Legacy Shaders/Transparent/Diffuse" };
    for (const char *n : names) {
        bool ok = false;
        void *a[] = { NewString(n) };
        void *s = Invoke(A.find, nullptr, a, &ok);
        if (ok && Alive(s)) {
            sCbClearShader.set(s);
            sCbClearShaderName = n;
            BFLog("custom balls: a clear ball's shell is drawn with %s", n);
            return s;
        }
    }
    sCbClearWhy = "none of the game's see-through shaders is loaded";
    return nullptr;
}

// A see-through material back as it was (its shader, colour and the shader's own queue).
static void CbClearBack(CbClearMat &m) {
    CbClearApi &A = CbClearM();
    CbChildApi &C = CbChild();
    if (void *mat = m.mat.get()) {
        if (m.shader0 && A.setShader) { void *a[] = { m.shader0 }; Invoke(A.setShader, mat, a); }
        if (A.setColor) { void *a[] = { &m.color0 }; Invoke(A.setColor, mat, a); }
        if (C.setQueue) { int q = -1; void *a[] = { &q }; Invoke(C.setQueue, mat, a); }
        sCbClearBacks++;
    }
    m.mat.set(nullptr);
}

// The shell: a sphere's material see-through while it wears a clear ball's sheet (on), else back as it was.
static void CbClearShell(void *sphere, void *mat, bool on) {
    size_t i = 0;
    while (i < sCbClearMats.size() && sCbClearMats[i].mat.get() != mat) i++;
    bool mine = i < sCbClearMats.size();
    if (!on) {
        if (mine) { CbClearBack(sCbClearMats[i]); sCbClearMats.erase(sCbClearMats.begin() + i); }
        return;
    }
    if (mine || !mat) return;
    CbClearApi &A = CbClearM();
    CbChildApi &C = CbChild();
    if (!A.getShader || !A.setShader || !A.setColor || !C.setQueue) { sCbClearWhy = "no Material.shader / color / renderQueue"; return; }
    void *sh = CbClearShader();
    if (!sh) return;
    bool ok = false;
    CbClearMat m;
    m.sphere = sphere;
    m.shader0 = Invoke(A.getShader, mat, nullptr, &ok);
    if (!ok || !m.shader0) { sCbClearWhy = "the ball's shader wasn't read"; return; }
    if (A.getColor) { Il2CppObject *b = Invoke(A.getColor, mat, nullptr, &ok); if (ok && b) m.color0 = *(BFColor *)Unbox(b); }
    m.tex = C.mainTex ? Invoke(C.mainTex, mat, nullptr) : nullptr;
    void *sa[] = { sh };
    Invoke(A.setShader, mat, sa, &ok);
    if (!ok) { sCbClearWhy = "the shader wasn't taken"; return; }
    BFColor white = { 1, 1, 1, 1 };
    int q = 3000;
    void *ca[] = { &white }, *qa[] = { &q };
    Invoke(A.setColor, mat, ca);
    Invoke(C.setQueue, mat, qa);
    m.mat.set(mat);
    sCbClearMats.push_back(m);   // (the vector's copy holds the handle now)
    sCbClearSets++;
}

// Each frame: a see-through material that wears another sheet now (the game put the next ball in your hand), or whose
// ball isn't in the game any more (Practice left), back as it was at once, its core hidden.
static void CbClearKeep() {
    if (sCbClearMats.empty()) return;
    CbChildApi &C = CbChild();
    for (size_t i = 0; i < sCbClearMats.size();) {
        CbClearMat &m = sCbClearMats[i];
        void *mat = m.mat.get(), *tex = mat && C.mainTex ? Invoke(C.mainTex, mat, nullptr) : nullptr;
        CbLive *L = mat ? CbLiveByTex(tex) : nullptr;
        if (L && L->spec.clear) { m.tex = tex; i++; continue; }   // (still a clear ball's)
        auto c = sCbCores.find(m.sphere);
        if (c != sCbCores.end())
            for (Ref *r : { &c->second.gem, &c->second.pin })
                if (void *go = r->get()) { bool off = false; void *a[] = { &off }; if (X.go_setActive) Invoke(X.go_setActive, go, a); }
        CbClearBack(m);
        sCbClearMats.erase(sCbClearMats.begin() + i);
    }
}

// A core child's material: the ball's own (its reflection) on the shader it had, no sheet (white), the part's colour.
static void CbCoreLook(void *mat, void *src, const float rgb[3]) {
    CbClearApi &A = CbClearM();
    for (CbClearMat &m : sCbClearMats)   // (copied from a sphere already see-through: its own shader again)
        if (m.mat.get() == src && m.shader0 && A.setShader) { void *a[] = { m.shader0 }; Invoke(A.setShader, mat, a); }
    if (X.mat_setTex) { void *a[] = { nullptr }; Invoke(X.mat_setTex, mat, a); }
    BFColor c = { rgb[0] / 255.f, rgb[1] / 255.f, rgb[2] / 255.f, 1 };
    if (A.setColor) { void *a[] = { &c }; Invoke(A.setColor, mat, a); }
}

// A clear ball's core under a sphere renderer (L: the clear ball it wears, or null to hide it): made if it isn't there
// (or taken over from the game's copy of a tree: a replay's ghost), turned to the ball's pin, shown.
static void CbCoreShow(void *sphere, const CbLive *L, void *copiedGem, void *copiedPin) {
    auto it = sCbCores.find(sphere);
    void *gem = it != sCbCores.end() ? it->second.gem.get() : nullptr, *pin = it != sCbCores.end() ? it->second.pin.get() : nullptr;
    bool ok = false;
    if ((!gem || !pin) && copiedGem && copiedPin && N.GetGameObject) {
        gem = Invoke(N.GetGameObject, copiedGem, nullptr, &ok);
        pin = gem ? Invoke(N.GetGameObject, copiedPin, nullptr, &ok) : nullptr;
        if (gem && pin) { CbCore &c = sCbCores[sphere]; c.gem.set(gem); c.pin.set(pin); for (float &v : c.to) v = 0; }
    }
    auto show = [&](void *go, bool on) {
        if (go && X.go_setActive && X.go_activeSelf && InvokeBool(X.go_activeSelf, go, nullptr, !on) != on) {
            void *a[] = { &on };
            Invoke(X.go_setActive, go, a);
        }
    };
    if (!L) { show(gem, false); show(pin, false); return; }
    CbChildApi &C = CbChild();
    if (*C.missing) { sCbClearWhy = C.missing; return; }
    if (!gem || !pin) {
        void *src = Invoke(C.sharedMat, sphere, nullptr, &ok);
        if (!ok || !Alive(src)) { sCbClearWhy = "the ball has no material"; return; }
        if (!sCbGemMesh.get() || !sCbRodMesh.get()) {
            BPPlugMesh g, p;
            BPClearGem(g, p, 0.108f);   // (the ball mesh's radius, as the thumb plug's)
            void *gm = CbMeshMake(g, &sCbClearWhy), *pm = gm ? CbMeshMake(p, &sCbClearWhy) : nullptr;
            if (!gm || !pm) return;
            sCbGemMesh.set(gm);
            sCbRodMesh.set(pm);
        }
        if (gem && X.obj_destroy) { void *d[] = { gem }; Invoke(X.obj_destroy, nullptr, d); }   // (half a core left: made again)
        if (pin && X.obj_destroy) { void *d[] = { pin }; Invoke(X.obj_destroy, nullptr, d); }
        void *gmat = nullptr, *pmat = nullptr;
        gem = CbChildMake(sphere, "BowlingPlus core", sCbGemMesh.get(), src, 2001, &gmat, &sCbClearWhy);
        pin = gem ? CbChildMake(sphere, "BowlingPlus core pin", sCbRodMesh.get(), src, 2001, &pmat, &sCbClearWhy) : nullptr;
        if (!gem || !pin) { if (gem && X.obj_destroy) { void *d[] = { gem }; Invoke(X.obj_destroy, nullptr, d); } return; }
        BPClearLook look;
        CbCoreLook(gmat, src, look.core);
        CbCoreLook(pmat, src, look.pinRgb);
        CbCore &c = sCbCores[sphere];
        c.gem.set(gem); c.pin.set(pin);
        for (float &v : c.to) v = 0;
        sCbCoresMade++;
        BFLog("custom balls: a clear ball's core made under %s", NameOf(sphere).c_str());
    }
    CbCore &c = sCbCores[sphere];
    if (BPV3Dot(c.to, L->pin) < 0.99999f) {   // turned to the pin (the gem's axis, +z, is the pin's)
        Quat q = CbArcTo(L->pin);
        void *qa[] = { &q };
        for (void *go : { gem, pin })
            if (void *tr = Invoke(N.GO_getTransform, go, nullptr, &ok)) Invoke(N.Tr_setLocalRot, tr, qa, &ok);
        for (int k = 0; k < 3; k++) c.to[k] = L->pin[k];
    }
    show(gem, true);
    show(pin, true);
}

// Our drill on one ball's renderers when its sphere wears a live ball's sheet, else the game's own back. The sheet
// says whose ball it is wherever the game draws it: in your hand, on the rack, rolling, in its mirror and in a replay.
static int sCbGripOurs = 0;                        // trees seen wearing our sheet (debug info)
static void CbGripShow(void *go) {
    static const MethodInfo *inKids = nullptr, *enabled = nullptr, *isOn = nullptr;
    if (!inKids && N.GameObject) {
        inKids = FindMethod(N.GameObject, "GetComponentsInChildren", 2, nullptr, nullptr);
        if (N.Renderer) {
            enabled = FindMethod(N.Renderer, "set_enabled", 1, nullptr, nullptr);
            isOn = FindMethod(N.Renderer, "get_enabled", 0, nullptr, nullptr);
        }
    }
    if (!Alive(go) || !inKids || !N.Comp_getTransform || !N.Tr_getLocalRot || !N.Tr_setLocalRot) return;
    bool ok = false, incl = true;
    void *a[] = { N.tRenderer, &incl };
    Il2CppArray *rs = (Il2CppArray *)Invoke(inKids, go, a, &ok);
    void *sphere = nullptr, *ring = nullptr, *pins[4], *plugs[4], *coreGem = nullptr, *corePin = nullptr;
    int np = 0, nplug = 0;
    for (size_t i = 0; rs && i < Len(rs) && i < 24; i++) {
        void *r = ((void **)Data(rs))[i];
        Str n = r ? NameOf(r) : Str();
        if (n == "bowling_ball" && !sphere) sphere = r;
        else if (n == "ball_holes_thumbs_one" && !ring) ring = r;
        else if ((n == "ball_pin1" || n == "ball_pin2") && np < 4) pins[np++] = r;
        else if (n == "BowlingPlus thumb plug" && nplug < 4) plugs[nplug++] = r;
        else if (n == "BowlingPlus core" && !coreGem) coreGem = r;
        else if (n == "BowlingPlus core pin" && !corePin) corePin = r;
    }
    CbLive *L = nullptr;
    void *sphereMat = nullptr;
    if (sphere && N.R_getSharedMat && N.M_getMainTex) {
        sphereMat = Invoke(N.R_getSharedMat, sphere, nullptr, &ok);
        if (ok && sphereMat) L = CbLiveByTex(Invoke(N.M_getMainTex, sphereMat, nullptr, &ok));
        else sphereMat = nullptr;
    }
    if (sphere) {   // 2.0.3: a clear ball: its core (first: copied from the ball's own material), then its see-through shell
        CbLive *C = L && L->spec.clear ? L : nullptr;
        if (C || sCbCores.count(sphere) || coreGem) CbCoreShow(sphere, C, coreGem, corePin);
        CbClearShell(sphere, sphereMat, C != nullptr);
    }
    if (L && !(L->pinMoved || L->noThumb)) L = nullptr;   // drilled as the game's: nothing to change
    if (L) sCbGripOurs++;
    const bool movePin = L && L->pinMoved;
    bool noThumb = L && L->noThumb;
    for (int i = 0; i < np; i++) {
        void *tr = Invoke(N.Comp_getTransform, pins[i], nullptr, &ok);
        if (!ok || !tr) continue;
        auto it = sCbPinOwn.find(tr);
        if (movePin) {
            Il2CppObject *b = Invoke(N.Tr_getLocalRot, tr, nullptr, &ok);
            if (!ok || !b) continue;
            Quat now = *(Quat *)Unbox(b);
            CbGripOwn own;
            if (it != sCbPinOwn.end()) {
                own = it->second;
                float d = fabsf(now.x * own.set.x + now.y * own.set.y + now.z * own.set.z + now.w * own.set.w);
                if (d < 0.9999f) own.rot = now;   // the game set its own since: that's its own now
                else if (BPV3Dot(own.to, L->pin) > 0.99999f) continue;   // there already
            } else own.rot = now;
            Quat set = QMul(own.rot, CbArcTo(L->pin));   // from (0, 0, 1) to the pin
            void *qa[] = { &set };
            Invoke(N.Tr_setLocalRot, tr, qa, &ok);
            if (ok) { own.set = set; for (int k = 0; k < 3; k++) own.to[k] = L->pin[k]; sCbPinOwn[tr] = own; sCbPinSets++; }
        } else if (it != sCbPinOwn.end()) {
            Quat q = it->second.rot;
            void *qa[] = { &q };
            Invoke(N.Tr_setLocalRot, tr, qa, &ok);
            sCbPinOwn.erase(it);
            sCbPinBacks++;
        }
    }
    // a plug the game copied with the ball (a replay's ghost copy) isn't ours to keep: off
    auto mine = sphere ? sCbPlugs.find(sphere) : sCbPlugs.end();
    void *myPlug = mine != sCbPlugs.end() ? mine->second.go.get() : nullptr;
    for (int i = 0; i < nplug; i++) {
        void *pg = N.GetGameObject ? Invoke(N.GetGameObject, plugs[i], nullptr, &ok) : nullptr;
        if (ok && pg && pg != myPlug && X.go_setActive && X.go_activeSelf && InvokeBool(X.go_activeSelf, pg, nullptr, false)) {
            bool off = false; void *oa[] = { &off }; Invoke(X.go_setActive, pg, oa);
        }
    }
    // the thumb: plug first; the insert goes off only with the plug there (never a see-through hole)
    if (sphere) { if (!CbPlugShow(sphere, noThumb)) noThumb = false; }
    else noThumb = false;
    if (ring && enabled) {
        size_t at = sCbThumbOff.size();
        for (size_t k = 0; k < sCbThumbOff.size(); k++) if (sCbThumbOff[k].get() == ring) at = k;
        if (noThumb) {
            if (at == sCbThumbOff.size() || (isOn && InvokeBool(isOn, ring, nullptr, false))) {   // (the game may turn it on again)
                bool off = false;
                void *ea[] = { &off };
                Invoke(enabled, ring, ea, &ok);
                if (at == sCbThumbOff.size()) { Ref k; k.set(ring); sCbThumbOff.push_back(k); }
            }
        } else if (at < sCbThumbOff.size()) {   // on again only if we turned it off
            bool on = true;
            void *ea[] = { &on };
            Invoke(enabled, ring, ea, &ok);
            sCbThumbOff[at].set(nullptr);
            sCbThumbOff.erase(sCbThumbOff.begin() + at);
        }
    }
}

static void *RbWindowBall();   // (ReleaseButtons.inc: the "Set up release" window's own 3D ball)

// Every ball the game draws, twice a second: in your hand (RunPsycsTest.sphere_render, which the replay plays too),
// rolling (sphere), InventaryData's ballRenderer / roolOutRenderer / mirrorRenderer (the lane's reflection), the
// rack's balls and the replay's ghost copies (ReplayerInterfaceManager.clones / clonesSecond). Each gets our drill
// when it wears our sheet, the game's own back when it doesn't (2.0.1's first build looked only at the ball in your
// hand by its item and the rack's slot by its id: the replay still showed the game's pin and thumb, seen on a device).
static void CbGripTick() {
    if (sFrame % 30 != 7) return;
    bool ours = false;
    for (CbLive &l : sCbLives) ours = ours || (l.added && (l.pinMoved || l.noThumb || l.spec.clear));
    if (sCbPinOwn.empty() && sCbPlugs.empty() && sCbThumbOff.empty() && sCbClearMats.empty() && sCbCores.empty() && !ours) return;   // nothing changed, nothing to change
    void *trees[48];
    int nt = 0;
    auto add = [&](void *g) {
        if (!Alive(g) || nt >= 48) return;
        for (int i = 0; i < nt; i++) if (trees[i] == g) return;
        trees[nt++] = g;
    };
    auto field = [&](void *obj, const char *name) -> void * { int o = CbOff(obj, name); return o >= 0 ? At<void *>(obj, o) : nullptr; };
    auto list = [&](void *lst) {   // List<Clone>: each clone's GameObject (g)
        Il2CppArray *items = lst ? (Il2CppArray *)field(lst, "_items") : nullptr;
        int so = lst ? CbOff(lst, "_size") : -1, n = so >= 0 ? At<int>(lst, so) : 0;
        for (int i = 0; items && i < n && (size_t)i < Len(items) && i < 16; i++)
            if (void *c = ((void **)Data(items))[i]) add(field(c, "g"));
    };
    if (void *rpt = sRPT.get()) {
        if (N.rpt_sphereRender >= 0) add(At<void *>(rpt, N.rpt_sphereRender));
        if (N.rpt_sphere >= 0) add(At<void *>(rpt, N.rpt_sphere));
        if (void *rim = field(rpt, "manReplayInterface")) { list(field(rim, "clones")); list(field(rim, "clonesSecond")); }
    }
    void *invd = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (invd) {
        add(field(invd, "ballRenderer")); add(field(invd, "roolOutRenderer")); add(field(invd, "mirrorRenderer"));
        add(RbWindowBall());
        void *dict = field(invd, "_ballRenderersOnReturner");
        int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
        Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
        for (int i = 0; ents && co >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents) && i < 16; i++) {
            const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;   // Entry<int, GameObject>
            if (*(const int *)e >= 0) add(*(void *const *)(e + 16));
        }
    }
    sCbGripOurs = 0;
    for (int i = 0; i < nt; i++) CbGripShow(trees[i]);
    if (!ours) {   // the thumb rings turned off, back on wherever they are
        static const MethodInfo *enabled = N.Renderer ? FindMethod(N.Renderer, "set_enabled", 1, nullptr, nullptr) : nullptr;
        bool on = true, ok = false;
        for (Ref &k : sCbThumbOff) {
            if (void *r = k.get()) { void *ea[] = { &on }; if (enabled) Invoke(enabled, r, ea, &ok); }
            k.set(nullptr);
        }
        sCbThumbOff.clear();
    }
    if (!ours && sFrame % 600 == 7) {   // (left Practice: the rack's renderers are the game's again; plugs hidden above)
        sCbPinOwn.clear();
        for (auto it = sCbPlugs.begin(); it != sCbPlugs.end();) {   // a plug whose ball the game destroyed went with it
            if (!it->second.go.get()) { it->second.mat.set(nullptr); it = sCbPlugs.erase(it); } else ++it;
        }
        for (auto it = sCbCores.begin(); it != sCbCores.end();) {   // so did a core
            if (!it->second.gem.get() || !it->second.pin.get()) { it->second.gem.set(nullptr); it->second.pin.set(nullptr); it = sCbCores.erase(it); } else ++it;
        }
    }
}

// Copy debug info's line.
static Str CustomBallsLine() {
    // the drill of the ball in use (the library's: the one in the arsenal is only read again in Practice)
    BPBallDrill dr;
    CbLive *L = CbLiveInUse();
    if (L) { for (int k = 0; k < 3; k++) dr.pin[k] = L->pin[k]; dr.noThumb = L->noThumb; }
    Str lives;
    int added = 0;
    for (CbLive &l : sCbLives) { lives += Fmt("%s%d %s", lives.empty() ? "" : ", ", l.id, l.spec.name.c_str()); added += l.added; }
    {
        std::unique_lock<std::mutex> lk(sCbMx, std::try_to_lock);
        if (lk.owns_lock()) if (const CbEntry *e = sCbActive ? CbFindLocked(sCbActive) : nullptr) if (e->drill.set) dr = e->drill;
    }
    return Fmt("1.8.2 custom balls: in use %d (%s) %s, rack %s | live %d [%s], %d in the game | added %d, taken out %d, left over %d, rack full %d, fails %d%s%s | "
               "put back after the game rebuilt its store %d, its inventory %d | in-game balls refused %d, store names %d, shine fixes %d | look: %s | "
               "skin cache sets %d | drill: %s, saves %d, older balls given the default %d, pin turned %d / back %d, thumb plugs made %d, on %d / off %d%s%s, balls drawn ours %d, surface %s, in your hand %d | real core %s: %s, entries changed %d (writes %d), tensor axes set %d | %s",
               L ? L->id : 0, L ? L->spec.name.c_str() : "-", sCbPresent ? "in the arsenal" : "not in the arsenal",
               !L || !L->rackChecked ? "not checked" : L->onRack ? "on it" : "full", (int)sCbLives.size(), lives.c_str(), added, sCbAdds, sCbRemovals, sCbLeftovers, sCbRackFulls,
               sCbFails, sCbLastError.empty() ? "" : ", last: ", sCbLastError.c_str(), sCbStorePutBacks, sCbItemPutBacks, sCbRefused, (int)sCbStoreLive.size(), sCbShineFixes, sCbProbe.empty() ? "-" : sCbProbe.c_str(), sCbCacheSets,
               Fmt("pin %.1f deg past the fingers%s", BPDrillPinPast(dr.pin), dr.noThumb ? ", no thumb hole" : "").c_str(),
               sCbDrillSaves, sCbDrillFixes, sCbPinSets, sCbPinBacks, sCbPlugsMade, sCbPlugsOn, sCbPlugsOff, *sCbPlugWhy ? ", last: " : "", sCbPlugWhy, sCbGripOurs,
               dr.surface == BP_SURFACE_BOX ? "box" : dr.surface == BP_SURFACE_POLISHED ? "polished" : Fmt("%d grit", dr.surface).c_str(), sCbHeld.load(),
               gBF.realCore ? "on" : "off",
               sCbCoreLine.c_str(), (int)sCbCoreOrig.size(), sCbCoreWrites, sCbTensorSets,
               Fmt("2.0.3 clear balls: shader %s, shells made clear %d / back %d (now %d), cores made %d (now %d)%s%s", *sCbClearShaderName ? sCbClearShaderName : "not found yet",
                   sCbClearSets, sCbClearBacks, (int)sCbClearMats.size(), sCbCoresMade, (int)sCbCores.size(), *sCbClearWhy ? ", last: " : "", sCbClearWhy).c_str());
}
