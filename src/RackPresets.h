// Rack presets (2.0.1, Practice only): pure logic, shared by both platforms and the host tests
// (tools/tests/rackpresets). The game's rack is the owned balls with isEquip set (VERIFIED_NOTES section 8); a preset
// is a list of balls to put on it: game balls by their owned id (base_ide), custom balls by their library id.
// src/shared/RackPresets.inc does the game's side; docs/superpowers/specs/2026-12-13-rack-presets-design.md.
#pragma once
#include "Platform.h"
#include <vector>

enum { BP_RACK_GAME = 0, BP_RACK_CUSTOM = 1, BP_RACK_MAX = 10, BP_RACK_BALLS = 10, BP_RACK_NAME = 24 };

struct BPRackBall { int kind; int id; };
struct BPRack { Str name; std::vector<BPRackBall> balls; };
struct BPRackOwned { int id; bool equip; };   // an owned game ball and whether it's on the rack
struct BPRacks {
    std::vector<BPRack> racks;
    int active = 0;                           // 0: your rack (the game's own); n: racks[n - 1]
    std::vector<BPRackOwned> restore;         // the game's own flags, put back after Practice (kept for a crash)
};

// The presets as racks.json's JSON.
inline Json BPRacksJson(const BPRacks &r) {
    Json j = Json::Obj(), list = Json::Arr(), back = Json::Arr();
    for (const BPRack &k : r.racks) {
        Json o = Json::Obj(), balls = Json::Arr();
        o.set("name", k.name);
        for (const BPRackBall &b : k.balls) {
            Json e = Json::Obj();
            e.set("kind", b.kind == BP_RACK_CUSTOM ? "custom" : "game");
            e.set("id", (double)b.id);
            balls.push(e);
        }
        o.set("balls", balls);
        list.push(o);
    }
    for (const BPRackOwned &o : r.restore) { Json e = Json::Obj(); e.set("id", (double)o.id); e.set("on", Json::Bool_(o.equip)); back.push(e); }
    j.set("racks", list);
    j.set("active", (double)r.active);
    j.set("restore", back);
    return j;
}

// racks.json back (at most 10 presets of 10 balls, names cut to 24 characters; anything broken reads as none).
inline BPRacks BPRacksFrom(const Json &j) {
    BPRacks r;
    for (const Json &o : j["racks"].items()) {
        if ((int)r.racks.size() >= BP_RACK_MAX) break;
        BPRack k;
        k.name = o["name"].str();
        if ((int)k.name.size() > BP_RACK_NAME) k.name = k.name.substr(0, BP_RACK_NAME);
        for (const Json &b : o["balls"].items()) {
            if ((int)k.balls.size() >= BP_RACK_BALLS) break;
            k.balls.push_back({ b["kind"].str() == "custom" ? BP_RACK_CUSTOM : BP_RACK_GAME, b["id"].i() });
        }
        r.racks.push_back(k);
    }
    r.active = j["active"].i();
    if (r.active < 0 || r.active > (int)r.racks.size()) r.active = 0;
    for (const Json &o : j["restore"].items()) r.restore.push_back({ o["id"].i(), o["on"].truthy() });
    return r;
}

// What a switch does: every owned ball's new flag (set), the custom balls that go in (custom), and how many of the
// preset's balls aren't there (missing: not owned, not in the library) or didn't fit the rack's slots (over).
struct BPRackPlan { std::vector<BPRackOwned> set; std::vector<int> custom; int missing = 0, over = 0; };

inline BPRackPlan BPRackPlanFor(const BPRack &r, const std::vector<BPRackOwned> &owned, const std::vector<int> &library, int slots) {
    BPRackPlan p;
    std::vector<int> on;
    int used = 0;
    auto has = [](const std::vector<int> &v, int id) { for (int x : v) if (x == id) return true; return false; };
    for (const BPRackBall &b : r.balls) {
        bool there = false;
        if (b.kind == BP_RACK_CUSTOM) there = has(library, b.id) && !has(p.custom, b.id);
        else for (const BPRackOwned &o : owned) if (o.id == b.id && !has(on, b.id)) there = true;
        if (!there) { p.missing++; continue; }
        if (used >= slots) { p.over++; continue; }
        used++;
        if (b.kind == BP_RACK_CUSTOM) p.custom.push_back(b.id); else on.push_back(b.id);
    }
    for (const BPRackOwned &o : owned) p.set.push_back({ o.id, has(on, o.id) });
    return p;
}

// After Practice (or back to your rack): the game's own flag for each ball BowlingPlus set and that's still as it set
// it; a ball it didn't set, or you changed yourself since, keeps what it has.
inline std::vector<BPRackOwned> BPRackRestorePlan(const std::vector<BPRackOwned> &original, const std::vector<BPRackOwned> &now,
                                                  const std::vector<BPRackOwned> &weSet) {
    std::vector<BPRackOwned> out;
    for (const BPRackOwned &o : original) {
        const BPRackOwned *n = nullptr, *w = nullptr;
        for (const BPRackOwned &x : now) if (x.id == o.id) n = &x;
        for (const BPRackOwned &x : weSet) if (x.id == o.id) w = &x;
        if (!n || !w) continue;                  // not owned any more; or not one BowlingPlus set
        if (n->equip != w->equip) continue;      // you changed it since
        if (n->equip != o.equip) out.push_back(o);
    }
    return out;
}

// Did you change the rack in the game's Arsenal since we set it? (A ball we didn't set isn't ours to judge.)
inline bool BPRackChanged(const std::vector<BPRackOwned> &now, const std::vector<BPRackOwned> &weSet) {
    for (const BPRackOwned &w : weSet)
        for (const BPRackOwned &n : now)
            if (n.id == w.id && n.equip != w.equip) return true;
    return false;
}

// The rack as it is now as a preset: its game balls, then the custom balls in it.
inline BPRack BPRackFromCurrent(const Str &name, const std::vector<BPRackOwned> &owned, const std::vector<int> &liveCustom) {
    BPRack k;
    k.name = (int)name.size() > BP_RACK_NAME ? name.substr(0, BP_RACK_NAME) : name;
    for (const BPRackOwned &o : owned) if (o.equip && (int)k.balls.size() < BP_RACK_BALLS) k.balls.push_back({ BP_RACK_GAME, o.id });
    for (int id : liveCustom) if ((int)k.balls.size() < BP_RACK_BALLS) k.balls.push_back({ BP_RACK_CUSTOM, id });
    return k;
}
