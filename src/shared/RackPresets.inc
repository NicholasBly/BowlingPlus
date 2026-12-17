// Shared by src/Game.mm and android/native/Game.cpp (each includes it right after CustomBalls.inc). 2.0.1: rack
// presets, Practice only (docs/superpowers/specs/2026-12-13-rack-presets-design.md; pure logic src/RackPresets.h).
// The game's rack is your owned balls with isEquip set, as many as your unlocked slots
// (InventoryHelper.GetAvailableRackspotSlotCount; VERIFIED_NOTES section 8). Entering Practice, the game's own flags
// are recorded (and saved, for a crash); a preset writes the flags of every owned ball and makes its custom balls the
// live ones (CustomBalls.inc), then the rack is rebuilt (sNeedRackRefresh). No request goes to the game's server
// (never ItemManager.EquipItem). Leaving Practice, or turning the dial to Your rack, puts the game's flags back on the
// balls still as BowlingPlus set them (your own change in the Arsenal stays). A rebuilt inventory (the game reconnects:
// new item objects) gets the preset again (AGENTS.md rule 11).
#include "RackPresets.h"

static std::mutex sRkMx;                        // the presets and the snapshot, shared with the menu's threads
static BPRacks sRk;
static bool sRkLoaded = false;
static std::atomic<int> sRkWantPos{ -1 };       // a position asked for from the menu / the dial (game thread applies)
static std::atomic<bool> sRkShow{ false };      // the dial shows: the RACKS moment and the toggle on (debug info)
static std::atomic<bool> sRkBar{ false };       // the RACKS moment, worked out on the game's thread (RkBarCheck)
static bool RkBarCheck();
struct RkBallInfo { int id; Str name; bool on; };
static std::vector<RkBallInfo> sRkOwnedSnap;    // your owned game balls with names (the menu's picker), every 2 s
static std::vector<int> sRkLiveSnap;            // the live custom balls on the rack now
static int sRkSlots = 10;                       // your unlocked rack slots (the snapshot's)
static bool sRkSnapReady = false;
static Str sRkNote;                             // the bar's line: left off, missing, changed
// game thread only
static bool sRkInPractice = false, sRkEnforce = false, sRkNeedApply = false, sRkStarted = false;
static std::vector<BPRackOwned> sRkWeSet;       // the flags BowlingPlus wrote last
static std::vector<void *> sRkGen;              // the owned item objects then (new objects: the game rebuilt its inventory)
static int sRkApplied = 0, sRkPutBack = 0, sRkRebuilds = 0, sRkChangedSeen = 0, sRkOn = 0, sRkOver = 0, sRkMissing = 0;

static Str RkFile() { return CbDir() + "/racks.json"; }
// racks.json into sRk once (with sRkMx held).
static void RkLoadLocked() {
    if (sRkLoaded) return;
    sRkLoaded = true;
    std::vector<uint8_t> bytes;
    if (ReadFile(RkFile(), bytes) && !bytes.empty()) sRk = BPRacksFrom(Json::Parse(Str(bytes.begin(), bytes.end())));
}
// sRk to racks.json (with sRkMx held).
static void RkSaveLocked() { MakeDirs(CbDir()); Str t = BPRacksJson(sRk).Dump(); WriteFile(RkFile(), t.data(), t.size()); }
// The bar's note (shared with the menu's threads).
static void RkNote(const Str &n) { std::lock_guard<std::mutex> g(sRkMx); sRkNote = n; }

// Is a preset on (not your rack)? CustomBalls.inc asks (no "rack full" check then).
static bool CbPresetOn() { std::lock_guard<std::mutex> g(sRkMx); RkLoadLocked(); return sRk.active > 0; }

// The active preset's custom balls (with sCbMx held by the caller; true when a preset is on).
static bool RkWantedCustomLocked(std::vector<int> &ids) {
    std::lock_guard<std::mutex> g(sRkMx);
    RkLoadLocked();
    if (sRk.active <= 0 || sRk.active > (int)sRk.racks.size()) return false;
    for (const BPRackBall &b : sRk.racks[sRk.active - 1].balls)
        if (b.kind == BP_RACK_CUSTOM && (int)ids.size() < CB_LIVE_MAX) ids.push_back(b.id);
    return true;
}

// Your owned game balls (not ours) with their isEquip, and their item objects.
static std::vector<BPRackOwned> RkOwned(std::vector<void *> *items = nullptr, std::vector<Str> *names = nullptr) {
    std::vector<BPRackOwned> out;
    void *inv = CbInventory(CbHolder());
    int io = inv ? CbOff(inv, "_items") : -1;
    void *dict = io >= 0 ? At<void *>(inv, io) : nullptr;
    int eo = dict ? CbOff(dict, "_entries") : -1, co = dict ? CbOff(dict, "_count") : -1;
    Il2CppArray *ents = eo >= 0 ? At<Il2CppArray *>(dict, eo) : nullptr;
    for (int i = 0; ents && co >= 0 && N.item_itemId >= 0 && N.item_baseId >= 0 && i < At<int>(dict, co) && (size_t)i < Len(ents); i++) {
        const unsigned char *e = (const unsigned char *)Data(ents) + 24 * i;   // Entry<int, mdl_Item>
        void *v = *(const int *)e >= 0 ? *(void *const *)(e + 16) : nullptr;
        if (!v || Str(ClassName(ClassOf(v)) ? ClassName(ClassOf(v)) : "") != "mdl_Item_Ball") continue;
        if (CbIsOursId(At<int>(v, N.item_itemId))) continue;
        int eq = CbOff(v, "isEquip");
        if (eq < 0) continue;
        out.push_back({ At<int>(v, N.item_baseId), At<bool>(v, eq) });
        if (items) items->push_back(v);
        if (names) names->push_back(ItemName(v));
    }
    return out;
}

// Writes isEquip on owned balls by id (true when any changed).
static bool RkWrite(const std::vector<BPRackOwned> &flags) {
    std::vector<void *> items;
    std::vector<BPRackOwned> now = RkOwned(&items);
    bool changed = false;
    for (const BPRackOwned &f : flags)
        for (size_t i = 0; i < now.size(); i++)
            if (now[i].id == f.id && now[i].equip != f.equip) { At<bool>(items[i], CbOff(items[i], "isEquip")) = f.equip; changed = true; }
    return changed;
}

// Your unlocked rack slots (InventoryHelper.GetAvailableRackspotSlotCount; 10 if it can't be asked).
static int RkSlots() {
    static const MethodInfo *m = nullptr;
    if (!m && N.InvHelper) m = FindMethod(N.InvHelper, "GetAvailableRackspotSlotCount", 0, nullptr, nullptr);
    bool ok = false;
    Il2CppObject *b = m ? Invoke(m, nullptr, nullptr, &ok) : nullptr;
    int n = ok && b ? *(int *)Unbox(b) : 10;
    return n > 0 && n <= 20 ? n : 10;
}

// The active preset on the rack now: owned balls' flags, its custom balls on (the rest of ours off), a re-rack.
static void RkApply() {
    BPRack r;
    int active;
    {
        std::lock_guard<std::mutex> g(sRkMx);
        active = sRk.active;
        if (active > 0 && active <= (int)sRk.racks.size()) r = sRk.racks[active - 1];
    }
    std::vector<void *> items;
    std::vector<BPRackOwned> now = RkOwned(&items);
    if (active <= 0) {                           // your rack: the game's own flags back
        std::vector<BPRackOwned> restore;
        { std::lock_guard<std::mutex> g(sRkMx); restore = sRk.restore; }
        std::vector<BPRackOwned> back = BPRackRestorePlan(restore, now, sRkWeSet);
        if (RkWrite(back)) sRkPutBack++;
        sRkWeSet.clear();
        sRkEnforce = false;
        RkNote("");
    } else {
        std::vector<int> library;
        { std::lock_guard<std::mutex> g(sCbMx); for (const CbEntry &e : sCbList) library.push_back(e.id); }
        BPRackPlan p = BPRackPlanFor(r, now, library, RkSlots());
        RkWrite(p.set);
        for (CbLive &l : sCbLives) {            // our balls: the preset's on, any other off
            void *it = l.item.get();
            int eq = it ? CbOff(it, "isEquip") : -1;
            bool on = false;
            for (int id : p.custom) on = on || id == l.id;
            if (eq >= 0) At<bool>(it, eq) = on;
        }
        sRkWeSet = p.set;
        sRkEnforce = true;
        sRkOn = 0;
        for (const BPRackOwned &o : p.set) sRkOn += o.equip;
        sRkOn += (int)p.custom.size();
        sRkOver = p.over; sRkMissing = p.missing;
        RkNote(p.over || p.missing ? Fmt("%s%s%s", p.over ? Fmt("%d left off (rack full)", p.over).c_str() : "",
                                           p.over && p.missing ? ", " : "", p.missing ? Fmt("%d not found", p.missing).c_str() : "")
                                      : "");
        sRkApplied++;
    }
    sRkGen.clear();
    RkOwned(&sRkGen);
    CbInventoryChanged(CbHolder(), false);
    sNeedRackRefresh = true;
    BFLog("rack presets: %s on the rack (%d balls, %d left off, %d not found)", active > 0 ? r.name.c_str() : "your rack", sRkOn, sRkOver, sRkMissing);
}

// The snapshot the menu reads: your owned balls with names, the live custom balls on the rack, the slots.
static void RkSnapshot() {
    std::vector<void *> items;
    std::vector<Str> names;
    std::vector<BPRackOwned> now = RkOwned(&items, &names);
    std::vector<RkBallInfo> snap;
    for (size_t i = 0; i < now.size(); i++) snap.push_back({ now[i].id, names[i], now[i].equip });
    std::vector<int> live;
    for (CbLive &l : sCbLives) {
        void *it = l.item.get();
        int eq = it ? CbOff(it, "isEquip") : -1;
        if (l.added && eq >= 0 && At<bool>(it, eq)) live.push_back(l.id);
    }
    int slots = RkSlots();
    std::lock_guard<std::mutex> g(sRkMx);
    sRkOwnedSnap.swap(snap);
    sRkLiveSnap.swap(live);
    sRkSlots = slots;
    sRkSnapReady = true;
}

// Every frame: Practice in and out, a position asked for, the rack kept as the preset has it.
static void RackPresetsTick() {
    if (sFrame % 6 == 2) { bool bar = RkBarCheck(); sRkBar = bar; sRkShow = bar && gBF.rackDial; }   // (the dial: quick to go)
    if (!sSettled || !CbHolder()) return;
    bool practice = InPracticeOil();
    if (!sRkStarted) {                           // a crash in Practice left the game's flags changed: put them back
        sRkStarted = true;
        std::vector<BPRackOwned> restore;
        { std::lock_guard<std::mutex> g(sRkMx); RkLoadLocked(); restore = sRk.restore; }
        if (!restore.empty() && !practice) {
            if (RkWrite(restore)) { sRkPutBack++; CbInventoryChanged(CbHolder(), true); BFLog("rack presets: the game's own rack put back (left from an earlier run)"); }
            std::lock_guard<std::mutex> g(sRkMx);
            sRk.restore.clear();
            RkSaveLocked();
        }
    }
    if (practice && !sRkInPractice) {            // entering Practice: the game's own flags recorded (and saved)
        std::vector<BPRackOwned> now = RkOwned();
        if (now.empty()) return;                 // (the inventory isn't ready yet)
        sRkInPractice = true;
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (sRk.restore.empty()) sRk.restore = now;   // (non-empty: a crash in Practice; those are the game's own)
        RkSaveLocked();
        sRkNeedApply = sRk.active > 0;
        sRkWeSet.clear();
    }
    if (!practice && sRkInPractice) {            // leaving: the game's flags back (not on balls you changed yourself)
        sRkInPractice = false;
        std::vector<BPRackOwned> restore;
        { std::lock_guard<std::mutex> g(sRkMx); restore = sRk.restore; }
        std::vector<BPRackOwned> back = BPRackRestorePlan(restore, RkOwned(), sRkWeSet);
        if (RkWrite(back)) { sRkPutBack++; CbInventoryChanged(CbHolder(), true); }
        { std::lock_guard<std::mutex> g(sRkMx); sRk.restore.clear(); RkSaveLocked(); }
        sRkWeSet.clear();
        sRkEnforce = false;
        sRkShow = false;
        BFLog("rack presets: left Practice, %d flags put back", (int)back.size());
    }
    if (!practice) return;
    int want = sRkWantPos.exchange(-1);
    if (want >= 0) {
        bool customsChanged = false;
        {
            std::lock_guard<std::mutex> g(sRkMx);
            if (want > (int)sRk.racks.size()) want = 0;
            customsChanged = true;
            sRk.active = want;
            RkSaveLocked();
        }
        if (customsChanged) sCbVersion++;        // (the live custom balls follow the preset)
        sRkNeedApply = true;
    }
    if (sRkNeedApply && (sLoc == LOC_UPPER_SCREEN || sLoc == LOC_BALL_RETURNER)) {
        bool ready = true;                       // the preset's custom balls in the game first (a few seconds at most)
        static int waited = 0;
        for (CbLive &l : sCbLives) ready = ready && l.added;
        if (ready || ++waited > 600) { waited = 0; sRkNeedApply = false; RkApply(); }
    }
    if (sFrame % 120 == 37) {                    // every 2 s: the snapshot; a rebuilt inventory; your own change
        RkSnapshot();
        std::vector<void *> items;
        std::vector<BPRackOwned> now = RkOwned(&items);
        bool presetOn;
        { std::lock_guard<std::mutex> g(sRkMx); presetOn = sRk.active > 0; }
        if (presetOn && sRkEnforce && !sRkGen.empty() && items != sRkGen) {   // new item objects: the game rebuilt it
            sRkRebuilds++;
            sRkNeedApply = true;
        } else if (presetOn && sRkEnforce && BPRackChanged(now, sRkWeSet)) {
            sRkChangedSeen++;
            sRkEnforce = false;
            RkNote("changed in the Arsenal");
        } else if (presetOn && sRkEnforce) {     // a custom ball added since (its rack flag): the preset's again
            for (CbLive &l : sCbLives) {
                void *it = l.item.get();
                int eq = it ? CbOff(it, "isEquip") : -1;
                if (eq >= 0 && !At<bool>(it, eq) && sRkOn <= RkSlots()) { sRkNeedApply = true; break; }
            }
        }
    }
}

// The Quick bar's RACKS moment, worked out (the game's thread: the pattern screen check reads the game): Practice, at
// the rack (not the oil pattern screen over it), presets saved.
static bool RkBarCheck() {
    static bool windowUp = false, wasHere = false;   // (2.0.3: the windows' answer, kept between looks)
    if (!N.ok || !InPracticeOil() || sLoc != LOC_BALL_RETURNER) { wasHere = false; return false; }
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (sRk.racks.empty()) return false;
    }
    // (not the home screen: the game's mode and place stay as they were in Practice there, seen on a device; nor the
    // oil pattern screen over the rack. Both are windows, looked for on arriving here and after taps, not 20 times
    // a second: each search of the scene cost ~1 ms on a phone)
    static int last = -100000;
    if (!wasHere || WindowLookDue(last)) windowUp = MainLobbyUp() || BFPracticeLobbyOpen();
    wasHere = true;
    return !windowUp;
}

// The Quick bar's RACKS moment (any thread: the game's tick keeps it up to date, every tenth of a second).
bool BFRackBarVisible(void) { return sRkBar.load(); }

// The RACKS toggle: the dial at the rack on or off (saved with the settings).
void BFRackDialToggle(void) { gBF.rackDial = !gBF.rackDial; BFSaveConfig(); }

// The overlay's state: shown or not (the RACKS moment and the toggle on), the position, the names (Your rack first),
// the note; bar: the RACKS moment, dial: the toggle.
Str BFRackStateJson() {
    bool bar = sRkBar.load();
    std::lock_guard<std::mutex> g(sRkMx);
    RkLoadLocked();
    Json j = Json::Obj(), names = Json::Arr();
    names.push(Json::Str_("Your rack"));
    for (const BPRack &k : sRk.racks) names.push(Json::Str_(k.name));
    int pos = sRkWantPos.load();
    j.set("show", Json::Bool_(bar && gBF.rackDial));
    j.set("bar", Json::Bool_(bar));
    j.set("dial", Json::Bool_(gBF.rackDial));
    j.set("active", (double)(pos >= 0 ? pos : sRk.active));
    j.set("names", names);
    j.set("note", sRkNote);
    return j.Dump();
}

// Puts a position on the rack (0: your rack; n: preset n); the game applies it at its next frame.
Str BFRackSelect(int pos) {
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (pos < 0 || pos > (int)sRk.racks.size()) pos = 0;
    }
    sRkWantPos = pos;
    return BFRackStateJson();
}

// The next (dir 1) or previous (-1) position, round the dial.
Str BFRackStep(int dir) {
    int n, cur;
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        n = (int)sRk.racks.size() + 1;
        int pos = sRkWantPos.load();
        cur = pos >= 0 ? pos : sRk.active;
    }
    return BFRackSelect(((cur + dir) % n + n) % n);
}

// A ball's name for the menu: a game ball from the snapshot, a custom ball from the library (sRkMx held).
static Str RkNameLocked(const BPRackBall &b, const std::vector<std::pair<int, Str>> &custom) {
    if (b.kind == BP_RACK_CUSTOM) { for (auto &c : custom) if (c.first == b.id) return c.second; return Fmt("custom ball %d (removed)", b.id); }
    for (const RkBallInfo &o : sRkOwnedSnap) if (o.id == b.id) return o.name.empty() ? Fmt("ball %d", b.id) : o.name;
    return Fmt("ball %d", b.id);
}
static std::vector<std::pair<int, Str>> RkCustomNames() {
    std::vector<std::pair<int, Str>> out;
    std::lock_guard<std::mutex> g(sCbMx);
    CbReadLocked();
    for (const CbEntry &e : sCbList) out.push_back({ e.id, e.spec.name });
    return out;
}

// The presets for the menu: index, name, balls with their names, which is on.
Str BFRackListJson() {
    std::vector<std::pair<int, Str>> custom = RkCustomNames();
    std::lock_guard<std::mutex> g(sRkMx);
    RkLoadLocked();
    Json list = Json::Arr();
    for (size_t i = 0; i < sRk.racks.size(); i++) {
        Json o = Json::Obj(), balls = Json::Arr();
        o.set("index", (double)i);
        o.set("name", sRk.racks[i].name);
        o.set("on", Json::Bool_(sRk.active == (int)i + 1));
        for (const BPRackBall &b : sRk.racks[i].balls) {
            Json e = Json::Obj();
            e.set("kind", b.kind == BP_RACK_CUSTOM ? "custom" : "game");
            e.set("id", (double)b.id);
            e.set("name", RkNameLocked(b, custom));
            balls.push(e);
        }
        o.set("balls", balls);
        list.push(o);
    }
    Json j = Json::Obj();
    j.set("racks", list);
    j.set("active", (double)sRk.active);
    j.set("ready", Json::Bool_(sRkSnapReady));
    j.set("dial", Json::Bool_(gBF.rackDial));   // the dial at the rack (the Quick bar's RACKS)
    return j.Dump();
}

// What the picker offers: your owned game balls (from Practice's snapshot), your custom balls, your slots.
Str BFRackChoicesJson() {
    std::vector<std::pair<int, Str>> custom = RkCustomNames();
    std::lock_guard<std::mutex> g(sRkMx);
    Json j = Json::Obj(), game = Json::Arr(), cus = Json::Arr();
    for (const RkBallInfo &o : sRkOwnedSnap) {
        Json e = Json::Obj();
        e.set("id", (double)o.id); e.set("name", o.name.empty() ? Fmt("ball %d", o.id) : o.name); e.set("on", Json::Bool_(o.on));
        game.push(e);
    }
    for (auto &c : custom) { Json e = Json::Obj(); e.set("id", (double)c.first); e.set("name", c.second); cus.push(e); }
    j.set("game", game);
    j.set("custom", cus);
    j.set("slots", (double)sRkSlots);
    j.set("ready", Json::Bool_(sRkSnapReady));
    return j.Dump();
}

// The rack as it is now (from Practice's snapshot) as a new preset.
Str BFRackSaveCurrent(const Str &name) {
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if ((int)sRk.racks.size() < BP_RACK_MAX && sRkSnapReady) {
            std::vector<BPRackOwned> owned;
            for (const RkBallInfo &o : sRkOwnedSnap) owned.push_back({ o.id, o.on });
            sRk.racks.push_back(BPRackFromCurrent(name.empty() ? Fmt("Rack %d", (int)sRk.racks.size() + 2) : name, owned, sRkLiveSnap));   // the dial's number
            RkSaveLocked();
        }
    }
    return BFRackListJson();
}

// A preset's name and balls from the picker ({ "name", "balls": [ { "kind", "id" } ] }); index -1: a new one.
Str BFRackSet(int index, const Str &json) {
    bool reapply = false;
    {
        Json j = Json::Parse(json);
        Json wrap = Json::Obj(), list = Json::Arr();
        list.push(j);
        wrap.set("racks", list);
        BPRacks one = BPRacksFrom(wrap);
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (!one.racks.empty()) {
            if (index >= 0 && index < (int)sRk.racks.size()) { sRk.racks[index] = one.racks[0]; reapply = sRk.active == index + 1; }
            else if ((int)sRk.racks.size() < BP_RACK_MAX) sRk.racks.push_back(one.racks[0]);
            RkSaveLocked();
        }
    }
    if (reapply) { int a; { std::lock_guard<std::mutex> g(sRkMx); a = sRk.active; } sRkWantPos = a; }
    return BFRackListJson();
}

// A preset's new name.
Str BFRackRename(int index, const Str &name) {
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (index >= 0 && index < (int)sRk.racks.size() && !name.empty()) {
            sRk.racks[index].name = (int)name.size() > BP_RACK_NAME ? name.substr(0, BP_RACK_NAME) : name;
            RkSaveLocked();
        }
    }
    return BFRackListJson();
}

// A preset deleted (the one on: back to your rack).
Str BFRackDelete(int index) {
    int back = -1;
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (index >= 0 && index < (int)sRk.racks.size()) {
            if (sRk.active == index + 1) back = 0;
            else if (sRk.active > index + 1) sRk.active--;
            sRk.racks.erase(sRk.racks.begin() + index);
            RkSaveLocked();
        }
    }
    if (back == 0) sRkWantPos = 0;
    return BFRackListJson();
}

// The menu's Use with a preset on: the custom ball joins that preset (if there's room). Its name, or "" if none is on.
Str BFRackAddCustom(int id) {
    Str name;
    {
        std::lock_guard<std::mutex> g(sRkMx);
        RkLoadLocked();
        if (sRk.active <= 0 || sRk.active > (int)sRk.racks.size()) return "";
        BPRack &k = sRk.racks[sRk.active - 1];
        name = k.name;
        bool there = false;
        for (const BPRackBall &b : k.balls) there = there || (b.kind == BP_RACK_CUSTOM && b.id == id);
        if (!there && (int)k.balls.size() < BP_RACK_BALLS) { k.balls.push_back({ BP_RACK_CUSTOM, id }); RkSaveLocked(); }
        sRkWantPos = sRk.active;
    }
    return name;
}

// Whether a custom ball is on the rack: in the rack preset that's on, or (no preset on) the ball in use.
// 0 no, 1 yes; -1 no preset is on (the menu goes by the ball in use).
int BFRackHasCustom(int id) {
    std::lock_guard<std::mutex> g(sRkMx);
    RkLoadLocked();
    if (sRk.active <= 0 || sRk.active > (int)sRk.racks.size()) return -1;
    for (const BPRackBall &b : sRk.racks[sRk.active - 1].balls) if (b.kind == BP_RACK_CUSTOM && b.id == id) return 1;
    return 0;
}

// A custom ball off the rack preset that's on (the menu's "Remove from rack"); its name, or "" with none on.
Str BFRackRemoveCustom(int id) {
    std::lock_guard<std::mutex> g(sRkMx);
    RkLoadLocked();
    if (sRk.active <= 0 || sRk.active > (int)sRk.racks.size()) return "";
    BPRack &k = sRk.racks[sRk.active - 1];
    for (size_t i = 0; i < k.balls.size(); i++)
        if (k.balls[i].kind == BP_RACK_CUSTOM && k.balls[i].id == id) { k.balls.erase(k.balls.begin() + (long)i); RkSaveLocked(); break; }
    sRkWantPos = sRk.active;
    return k.name;
}

// Copy debug info's line.
static Str RackPresetsLine() {
    std::lock_guard<std::mutex> g(sRkMx);
    Str on = sRk.active > 0 && sRk.active <= (int)sRk.racks.size() ? sRk.racks[sRk.active - 1].name : Str("your rack");
    return Fmt("2.0.1 rack presets: %d saved, on: %s, slots %d, balls on %d, left off %d, not found %d | applied %d, put back %d, "
               "rebuilds re-applied %d, changed in the Arsenal %d%s%s | in Practice %s, overlay %s, recorded %d",
               (int)sRk.racks.size(), on.c_str(), sRkSlots, sRkOn, sRkOver, sRkMissing, sRkApplied, sRkPutBack, sRkRebuilds, sRkChangedSeen,
               sRkNote.empty() ? "" : ", note: ", sRkNote.c_str(), sRkInPractice ? "yes" : "no", sRkShow.load() ? "on" : "off", (int)sRk.restore.size());
}
