// Ready-made custom balls (the menu's Ready-made list; docs/BALL_LIBRARY.md): balls someone has run through the
// texture pipeline, looked at, and found good. Plain C++, shared by iOS, Android and tools/dev/balls/ballkit.
//
// Most are a link the import reads like any other. A ball whose page the import can't read carries its own numbers
// and photos of its sides: Storm's Lucid (2012, retired; Storm's site has no page for it, and bowlingball.com's
// page answers apps and scripts with a robot check). Its numbers are bowlingball.com's spec table, the same as the
// 15 lb ball's box; its photos are a seller's four on eBay (listing 285870439514, December 2026), one side each a
// quarter turn apart, with where the ball is in each and which side faces the camera (BPBallView: the outlines
// measured, the turns from the logos, since the photos don't share enough of the ball to be lined up by their
// pattern). The phone fetches the photos itself: only links and numbers ship with BowlingPlus. If the photos stop
// coming (an old listing's pictures can go), the build falls back on one product photo (bowlingball.com's).
//
// A ball whose page is read can carry photos too: Motiv's Venom Shock has bowling.com's of its front (the snake and
// VENOM) and its back (Motiv's M and MOTIV), from one studio shoot (December 2026), so each half of the ball is its
// own photo and the faint pattern runs all round between them (BPBallLookFrontBack); without them, Motiv's photo of
// the front, seen through the ball on the back.
#pragma once
#include "BallImport.h"
#include "BallTexture.h"

struct BPReadyMade {
    const char *name;    // as the menu shows it, maker first
    const char *url;     // its page: read like any link, unless spec is set (then: where its numbers are from)
    const char *spec;    // null, or its numbers (BPBallSpecJson's form)
    const char *views;   // null, or photos of its sides: [{url, cx, cy, r, yaw, pitch, roll, dist, erase: [[x, y, r]]}]
                         // (a pattern ball's: its front and back, yaw 0 and 180)
    const char *photo;   // null, or one photo to fall back on (and the arsenal's picture)
    bool pattern;        // keep the cover's pattern though it reads as one colour (Venom Shock's faint marbling spreads
                         // as little as a one-colour ball's leftover light: 0.10, as Zero Mercy Tour's)
};

static const BPReadyMade kBPReadyMade[] = {
    { "Hammer Zero Mercy Solid", "https://hammerbowling.com/products/zero-mercy-solid", nullptr, nullptr, nullptr, false },
    { "Hammer Zero Mercy Tour", "https://hammerbowling.com/products/zero-mercy-tour", nullptr, nullptr, nullptr, false },
    { "Motiv Venom Shock", "https://www.motivbowling.com/products/balls/light-medium-oil/venom-shock.html", nullptr,
      "[{\"url\": \"https://cdn-images.bowling.com/productimages/motiv-venom-shock-bowling-ball-20401.jpg\", \"cx\": 0.5, \"cy\": 0.5, \"r\": 0.499, \"yaw\": 0},"
      " {\"url\": \"https://cdn-images.bowling.com/productimages/motiv-venom-shock-bowling-ball-20402.jpg\", \"cx\": 0.5, \"cy\": 0.502, \"r\": 0.496, \"yaw\": 180}]",
      nullptr, true },
    { "Storm Lucid", "https://www.bowlingball.com/products/bowling-balls/storm/10588/lucid.html",
      "{\"brand\": \"Storm\", \"name\": \"Lucid\", \"coverstock\": \"ERG Pearl Reactive\", \"coverType\": \"Pearl Reactive\","
      " \"finish\": \"4000-grit Abralon\", \"core\": \"M.A.D. Core (asymmetric)\", \"flare\": \"6\\\"+ (High)\", \"lane\": \"Heavy\","
      " \"color\": \"Emerald/Yellow/Charcoal\", \"rg\": 2.52, \"diff\": 0.050, \"asym\": 0.017, \"asymmetric\": true, \"specLb\": 15}",
      "[{\"url\": \"https://i.ebayimg.com/images/g/UvsAAOSw5GZmTN6m/s-l1600.jpg\", \"cx\": 0.5145, \"cy\": 0.5049, \"r\": 0.4658, \"yaw\": 0},"
      " {\"url\": \"https://i.ebayimg.com/images/g/vwMAAOSwBFJmTN6n/s-l1600.jpg\", \"cx\": 0.5070, \"cy\": 0.5473, \"r\": 0.4930, \"yaw\": 90},"
      " {\"url\": \"https://i.ebayimg.com/images/g/8s4AAOSwtxtmTN6o/s-l1600.jpg\", \"cx\": 0.5120, \"cy\": 0.5397, \"r\": 0.4936, \"yaw\": 180},"
      " {\"url\": \"https://i.ebayimg.com/images/g/UEUAAOSwqIpmTN6o/s-l1600.jpg\", \"cx\": 0.5071, \"cy\": 0.5381, \"r\": 0.4842, \"yaw\": 270,"
      " \"erase\": [[0.552, 0.212, 0.045]]}]",
      "https://images1.bowlingball.com/images/Product/medium/10588.jpg", false },
    // 2.0.3: a clear ball (BallClear.h): a clear polyester shell, a blue diamond core inside, its yellow pin from the
    // core's top to the surface. Numbers from bowwwl.com's database (the maker's 15 lb figures; discontinued); its
    // photo (bowwwl.com's, the pin end on: BOMB under the pin, LANE #1 on the core) gives the shell its logo, and its
    // pin, 30 px above the middle of the 490 px photo, the ball's starting drill.
    { "Lane #1 Buzzsaw Crystal Bomb", "https://www.bowwwl.com/bowling-ball-database/lane-1/crystal-bomb",
      "{\"brand\": \"Lane #1\", \"name\": \"Crystal Bomb\", \"coverstock\": \"Polyester\", \"coverType\": \"Polyester (clear)\","
      " \"finish\": \"Polished\", \"core\": \"Diamond (symmetric)\", \"color\": \"Clear/Blue\", \"rg\": 2.665, \"diff\": 0.010,"
      " \"specLb\": 15, \"clear\": true, \"pin\": [0, 0.122, -0.9925]}",
      nullptr, "https://www.bowwwl.com/sites/default/files/styles/ball_image_main/public/balls/lane-1-crystal-bomb.png?itok=wyYYmoB-", false },
};

// A link as compared: no scheme, no "www.", no trailing slash, lower case.
inline Str BPReadyMadeKey(const Str &url) {
    Str u = StrLower(StrTrim(url));
    size_t p = u.find("://");
    if (p != Str::npos) u = u.substr(p + 3);
    if (u.compare(0, 4, "www.") == 0) u = u.substr(4);
    while (!u.empty() && u.back() == '/') u.pop_back();
    return u;
}

// The ready-made ball with this link, or null.
inline const BPReadyMade *BPReadyMadeFor(const Str &url) {
    Str k = BPReadyMadeKey(url);
    for (const BPReadyMade &r : kBPReadyMade) if (BPReadyMadeKey(r.url) == k) return &r;
    return nullptr;
}

// Whether a ball's cover pattern is kept though it reads as one colour (a ready-made ball checked so).
inline bool BPReadyMadePattern(const Str &url) {
    const BPReadyMade *r = BPReadyMadeFor(url);
    return r && r->pattern;
}

// A ready-made ball's own numbers (false for a link the import reads).
inline bool BPReadyMadeSpec(const BPReadyMade &r, BPBallSpec &s) {
    if (!r.spec) return false;
    bool ok = false;
    Json j = Json::Parse(r.spec, &ok);
    if (!ok) return false;
    s = BPBallSpecFrom(j);
    s.url = r.url;
    if (r.photo) s.image = r.photo;
    return !s.name.empty() && s.rg > 2.f && s.diff > 0;
}

// A ready-made ball's photos of its sides (without their pictures, which the phone fetches: urls, in order).
inline std::vector<BPBallView> BPReadyMadeViews(const BPReadyMade &r, std::vector<Str> &urls) {
    std::vector<BPBallView> out;
    urls.clear();
    if (!r.views) return out;
    bool ok = false;
    Json j = Json::Parse(r.views, &ok);
    if (!ok || !j.isArr()) return out;
    for (const Json &e : j.items()) {
        BPBallView v;
        v.cx = e["cx"].f(); v.cy = e["cy"].f(); v.r = e["r"].f();
        v.yaw = e["yaw"].f(); v.pitch = e["pitch"].f(); v.roll = e["roll"].f();
        if (e["dist"].f() > 1.5f) v.dist = e["dist"].f();
        for (const Json &m : e["erase"].items()) v.erase.push_back({ m[0].f(), m[1].f(), m[2].f() });
        out.push_back(v);
        urls.push_back(e["url"].str());
    }
    return out;
}

// A ready-made ball's photos for a link (any ready-made, its page read or not): its views set in out, their links
// into j as the phone fetches them (frameUrls; frames: how many). The number of photos (0: none, j untouched).
inline int BPReadyMadeViewsInto(const Str &url, Json &j, std::vector<BPBallView> &out) {
    out.clear();
    const BPReadyMade *r = BPReadyMadeFor(url);
    std::vector<Str> urls;
    if (r) out = BPReadyMadeViews(*r, urls);
    if (out.empty()) return 0;
    Json fl = Json::Arr();
    for (const Str &u : urls) fl.push(Json::Str_(u));
    j.set("frameUrls", fl);
    j.set("frames", (int)urls.size());
    return (int)out.size();
}
