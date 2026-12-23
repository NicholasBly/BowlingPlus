// Rack presets (src/RackPresets.h): saved and read back with their limits, the switch plan, what goes back.
#include "RackPresets.h"
#include <stdio.h>

static int fails = 0, checks = 0;
static void ok(bool c, const char *what) { checks++; if (!c) { fails++; printf("  FAIL %s\n", what); } }

// The flag a plan or list gives a ball (-1: not in it).
static int FlagOf(const std::vector<BPRackOwned> &v, int id) {
    for (auto &o : v) if (o.id == id) return o.equip ? 1 : 0;
    return -1;
}

int main() {
    {   // saved and read back
        BPRacks r;
        r.racks.push_back({ "Game balls", { { BP_RACK_GAME, 101 }, { BP_RACK_GAME, 102 } } });
        r.racks.push_back({ "Custom balls", { { BP_RACK_CUSTOM, 3 }, { BP_RACK_GAME, 101 } } });
        r.active = 2;
        r.restore = { { 101, true }, { 102, false }, { 103, true } };
        BPRacks b = BPRacksFrom(Json::Parse(BPRacksJson(r).Dump()));
        ok(b.racks.size() == 2 && b.racks[1].name == "Custom balls" && b.racks[1].balls.size() == 2 &&
           b.racks[1].balls[0].kind == BP_RACK_CUSTOM && b.racks[1].balls[0].id == 3 && b.racks[0].balls[1].id == 102,
           "presets read back: names, kinds and ids in order");
        ok(b.active == 2, "...the one that's on");
        ok(b.restore.size() == 3 && FlagOf(b.restore, 101) == 1 && FlagOf(b.restore, 102) == 0 && FlagOf(b.restore, 103) == 1,
           "...and the game's own flags to put back (for a crash in Practice)");
        BPRacks big;
        for (int i = 0; i < 12; i++) {
            BPRack k;
            k.name = i ? "Rack" : "A name that is far too long for the bar on the rack";
            for (int j = 0; j < 14; j++) k.balls.push_back({ BP_RACK_GAME, 200 + j });
            big.racks.push_back(k);
        }
        big.active = 11;
        BPRacks c = BPRacksFrom(Json::Parse(BPRacksJson(big).Dump()));
        ok(c.racks.size() == 10 && c.racks[0].balls.size() == 10, "at most 10 presets of 10 balls");
        ok(c.racks[0].name.size() == 24, "a name is cut to 24 characters");
        ok(c.active >= 0 && c.active <= 10, "...and the one on is one of them (or your rack)");
        ok(BPRacksFrom(Json::Parse("garbage")).racks.empty(), "a broken file reads as no presets");
    }
    {   // the switch plan
        std::vector<BPRackOwned> owned = { { 1, true }, { 2, false }, { 3, true }, { 4, false } };
        BPRack r = { "Mix", { { BP_RACK_GAME, 2 }, { BP_RACK_CUSTOM, 7 }, { BP_RACK_GAME, 9 }, { BP_RACK_CUSTOM, 8 }, { BP_RACK_GAME, 4 } } };
        BPRackPlan p = BPRackPlanFor(r, owned, { 7 }, 10);
        ok(p.set.size() == 4 && FlagOf(p.set, 1) == 0 && FlagOf(p.set, 2) == 1 && FlagOf(p.set, 3) == 0 && FlagOf(p.set, 4) == 1,
           "plan: the preset's balls on, every other owned ball off");
        ok(p.custom.size() == 1 && p.custom[0] == 7, "plan: its custom ball that's in the library goes in");
        ok(p.missing == 2 && p.over == 0, "plan: a ball you don't own and a removed custom ball are counted as missing");
        BPRackPlan q = BPRackPlanFor(r, owned, { 7 }, 2);
        ok(FlagOf(q.set, 2) == 1 && FlagOf(q.set, 4) == 0 && q.custom.size() == 1 && q.over == 1,
           "plan: two slots take the first two in the preset's order (a custom ball counts), the rest left off");
        BPRackPlan e = BPRackPlanFor({ "Empty", {} }, owned, {}, 10);
        ok(FlagOf(e.set, 1) == 0 && FlagOf(e.set, 3) == 0 && e.custom.empty(), "plan: an empty preset empties the rack");
    }
    {   // what goes back after Practice, and your own changes
        std::vector<BPRackOwned> original = { { 1, true }, { 2, false } }, weSet = { { 1, false }, { 2, true } }, now = { { 1, false }, { 2, false } };
        std::vector<BPRackOwned> back = BPRackRestorePlan(original, now, weSet);
        ok(back.size() == 1 && FlagOf(back, 1) == 1, "put back: the game's own flag where it's still what we set");
        ok(FlagOf(back, 2) == -1, "...not where you changed it yourself since");
        ok(BPRackRestorePlan(original, { { 1, false }, { 2, true } }, {}).empty(),
           "put back: nothing when BowlingPlus set nothing (no rack put on: your own Arsenal changes stay)");
        ok(BPRackChanged(now, weSet), "your change in the game's Arsenal is seen");
        ok(!BPRackChanged(weSet, weSet), "...and nothing is seen when the rack is as we set it");
        std::vector<BPRackOwned> later = { { 1, false }, { 2, true }, { 5, true } };
        ok(!BPRackChanged(later, weSet), "a ball you got since (not ours to judge) isn't a change");
    }
    {   // a preset from the rack as it is
        BPRack k = BPRackFromCurrent("A", { { 1, true }, { 2, false }, { 3, true } }, { 5 });
        ok(k.name == "A" && k.balls.size() == 3 && k.balls[0].kind == BP_RACK_GAME && k.balls[0].id == 1 &&
           k.balls[1].id == 3 && k.balls[2].kind == BP_RACK_CUSTOM && k.balls[2].id == 5,
           "this rack as a preset: its game balls, then the custom balls in it");
    }
    {   // names in any language: cut to 24 characters, never inside one (a broken byte made the iPhone's whole list unreadable)
        auto whole = [](const Str &t) {                       // well-formed UTF-8?
            for (size_t i = 0; i < t.size();) {
                unsigned char c = (unsigned char)t[i];
                int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
                if (!n || i + n > t.size()) return false;
                for (int k = 1; k < n; k++) if (((unsigned char)t[i + k] & 0xC0) != 0x80) return false;
                i += n;
            }
            return true;
        };
        const Str ko = "\xEC\x97\xB0\xEC\x8A\xB5 \xEB\xB3\xBC\xEB\xA7\x81\xEA\xB3\xB5 A";            // 연습 볼링공 A (18 bytes)
        const Str mix = "a" + Str("\xF0\x9F\x8E\xB3\xF0\x9F\x8E\xB3\xF0\x9F\x8E\xB3\xF0\x9F\x8E\xB3\xF0\x9F\x8E\xB3\xF0\x9F\x8E\xB3");   // a + 6 bowling emoji (25 bytes)
        ok(BPRackFromCurrent(ko, {}, {}).name == ko, "a Korean name is kept whole");
        ok(BPRackFromCurrent(mix, {}, {}).name == mix && whole(BPRackFromCurrent(mix, {}, {}).name), "7 characters of emoji (25 bytes) are kept whole, not cut inside the last one");
        Str lng;
        for (int i = 0; i < 40; i++) lng += "\xD0\x96";                                             // 40 x Ж
        ok(BPRackFromCurrent(lng, {}, {}).name.size() == 48, "a long Cyrillic name is cut to 24 characters");
        BPRacks saved = BPRacksFrom(Json::Parse("{\"racks\":[{\"name\":\"a\xF0\x9F\x8E\xB3\xF0\x9F\",\"balls\":[]},{\"name\":\"ok\",\"balls\":[]}]}"));
        ok(saved.racks.size() == 2 && whole(saved.racks[0].name) && saved.racks[0].name == "a\xF0\x9F\x8E\xB3" && whole(BPRacksJson(saved).Dump()),
           "a name an earlier version cut in half is mended when it's read");
        ok(StrCut("\xC0\xAF\xED\xA0\x80ok\xFF", 24) == "ok" && StrCut("", 5).empty() && StrCut("abc", 0).empty(), "broken, overlong and surrogate bytes are dropped");
    }
    printf("rack presets: %d/%d passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
