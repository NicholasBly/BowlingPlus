// Custom ball import: src/BallImport.h against pages shaped like the makers' (Storm's commercebuild HTML, Hammer's
// Shopify .json) and the fit in tools/dev/balls/fit_balls.py (Zero Mercy Solid 9.5 / 6, Tour 6.5 / 5.5).
#include "BallCores.h"
#include "BallImport.h"
#include "BallReadyMade.h"
#include "BallStoreNames.h"
#include <math.h>
#include <stdio.h>

static int fails = 0, checks = 0;
static void ok(bool c, const char *what) {
    checks++;
    if (!c) { fails++; printf("  FAIL %s\n", what); }
}
static bool near(double a, double b, double e = 1e-3) { return fabs(a - b) < e; }

static const char *kStorm =
    "<html><head><meta itemprop=\"name\" content=\"Storm Pitch Black Bowling Ball &ndash; Urethane Control Weapon\">"
    "<meta itemprop=\"sku\" content=\"BBMTUB\" /><meta itemprop=\"image\" content=\"https://assets.1.commercebuild.com/x/contents/BBMTUB/thumbnail/big_BBMTUB.png\" />"
    "</head><body><div class=\"product-name\"><h1 itemprop=\"name\">PITCH BLACK</h1></div>"
    "<div class=\"product-custom-fields\"> <p><strong>Brand:</strong> Storm</p><p><strong>Line:</strong> Thunder</p>"
    "<p><strong>Core:</strong> S_Light Weight</p><p><strong>Weight Block:</strong> S_Capacitor</p>"
    "<p><strong>Finish:</strong> S_1000 Grit</p><p><strong>Durometer:</strong> S_74-76</p>"
    "<p><strong>Symmetry:</strong> S_Symmetric</p><p><strong>Differential:</strong> 0.023</p>"
    "<p><strong>Flare Potential:</strong> S_Medium-Low</p><p><strong>Radius of Gyration:</strong> 2.56</p>"
    "<p><strong>Coverstock:</strong> S_Controll Urethane</p></div>"
    "<a href=\"https://stormproducts.nyc3.cdn.digitaloceanspaces.com/product_pages/Balls/Storm/Pitch_Black/PITCH%20BLACK_00000.png\">Ball Image</a>"
    "</body></html>";

static const char *kStormAsym =
    "<meta itemprop=\"sku\" content=\"BBMVIO\" /><h1 itemprop=\"name\">ION MAX</h1>"
    "<p>With the massive ellipse and low RG asymmetrical design of the Element Max weight block</p>"
    "<p><strong>Weight Block:</strong> S_Element_Max_AI</p><p><strong>Finish:</strong> S_2000 Grit</p>"
    "<p><strong>Differential:</strong> 0.055</p><p><strong>Radius of Gyration:</strong> 2.47</p>"
    "<p><strong>Coverstock:</strong> S_NRG Solid</p>";

static const char *kHammerSolid =
    "{\"product\":{\"title\":\"Zero Mercy Solid\",\"vendor\":\"HammerBowling\",\"body_html\":"
    "\"<p>The Hook King Has Arrived.</p><h3>BALL SPECS</h3><table><tr><td><strong>PERFORMANCE</strong></td><td>High</td></tr>"
    "<tr><td><strong>COLOR</strong></td><td>Black / Purple / White / Red</td></tr>"
    "<tr><td><strong>CORE</strong></td><td>Super Offset</td></tr>"
    "<tr><td><strong>COVERSTOCK</strong></td><td>HK22C\\u00b2 Solid</td></tr>"
    "<tr><td><strong>COVER TYPE</strong></td><td>Solid Reactive</td></tr>"
    "<tr><td><strong>FINISH</strong></td><td>500, 1500 Siaair Micro Pad</td></tr>"
    "<tr><td><strong>LANE CONDITION</strong></td><td>Heavy oil</td></tr>"
    "<tr><td><strong>REACTION</strong></td><td>Xtreme hook</td></tr></table>"
    "<h3>RG / DIFF</h3><p>16 lb - RG (2.535) DIFF (0.045) ASY (0.017)<br>15 lb - RG (2.524) DIFF (0.053) ASY (0.020)<br>"
    "14 lb - RG (2.540) DIFF (0.053) ASY (0.020)</p>\","
    "\"images\":[{\"src\":\"https://cdn.shopify.com/s/files/1/0030/3330/1104/files/Zero_Mercy_Solid_1600x1707_website.png?v=1\",\"width\":1600,\"height\":1707},"
    "{\"src\":\"https://cdn.shopify.com/s/files/1/0030/3330/1104/files/Zero_Mercy_Line_16-14_lb_Core_1600x1707_website.png?v=2\",\"width\":1600,\"height\":1707}]}}";

static const char *kHammerTour =
    "{\"product\":{\"title\":\"Zero Mercy Tour\",\"vendor\":\"HammerBowling\",\"body_html\":"
    "\"<p>CORE Obsession Tour</p><p>COVERSTOCK C\\u00b2 Tour Edition</p><p>COVER TYPE Solid Reactive</p>"
    "<p>FINISH 500, 1000 Siaair Micro Pad</p><p>LANE CONDITION Medium to heavy oil</p>"
    "<p>16 lb - RG (2.484) DIFF (0.029) ASY (0.011)</p><p>15 lb - RG (2.469) DIFF (0.034) ASY (0.013)</p>\","
    "\"images\":[{\"src\":\"https://cdn.shopify.com/s/files/1/x/Zero_Mercy_Tour_1600x1707_website.png?v=3\"}]}}";

int main() {
    // ---- reading pages
    BPBallSpec s;
    ok(BPParseBallPage(kStorm, "https://www.stormbowling.com/storm-pitch-black-bowling-ball", s), "Storm page read");
    ok(s.brand == "Storm" && s.name == "Pitch Black", "Storm brand and name (title case from the h1)");
    ok(s.sku == "BBMTUB", "Storm SKU from the meta tag");
    ok(s.coverstock == "Controll Urethane" && s.core == "Capacitor", "Storm coverstock and core (Weight Block)");
    ok(s.finish == "1000 Grit" && s.durometer == "74-76" && s.flare == "Medium-Low", "Storm finish, durometer, flare (S_ dropped)");
    ok(near(s.rg, 2.56) && near(s.diff, 0.023) && near(s.asym, 0) && !s.asymmetric, "Storm RG / diff, symmetric");
    ok(StrHas(s.image, "PITCH%20BLACK_00000.png"), "Storm picture: the Ball Image download");
    ok(StrHas(s.spinBase, "Sequencing/BBMTUB/BBMTUB_"), "Storm turntable address from the SKU");

    BPBallSpec a;
    ok(BPParseBallPage(kStormAsym, "https://www.stormbowling.com/storm-ion-max-bowling-ball", a), "Storm asymmetric page read");
    ok(a.asymmetric && near(a.asym, 0.018), "asymmetric with no number: the game's median 0.018");
    ok(a.core == "Element Max AI", "underscores in a value are spaces");

    BPBallSpec h;
    ok(BPParseBallPage(kHammerSolid, "https://hammerbowling.com/products/zero-mercy-solid", h), "Hammer .json read");
    ok(h.brand == "Hammer" && h.name == "Zero Mercy Solid", "Hammer brand (vendor) and title");
    ok(h.coverType == "Solid Reactive" && h.core == "Super Offset", "Hammer cover type and core");
    ok(h.finish == "500, 1500 Siaair Micro Pad" && h.lane == "Heavy oil" && h.reaction == "Xtreme hook", "Hammer finish, lane, reaction");
    ok(h.weights == 3, "Hammer: three weights in the table");
    ok(near(h.rg, 2.524) && near(h.diff, 0.053) && near(h.asym, 0.020) && h.asymmetric, "Hammer: the 15 lb line is used");
    ok(StrHas(h.image, "Zero_Mercy_Solid_1600x1707"), "Hammer picture: the first image (the ball, not the core)");
    ok(StrHas(h.coverstock, "HK22C"), "Hammer coverstock (with its \\u00b2)");

    BPBallSpec t;
    ok(BPParseBallPage(kHammerTour, "https://hammerbowling.com/products/zero-mercy-tour", t), "Hammer Tour read (label and value in one paragraph)");
    ok(near(t.rg, 2.469) && near(t.diff, 0.034) && near(t.asym, 0.013), "Tour: 15 lb line");

    BPBallSpec bad;
    ok(!BPParseBallPage("<html><body>Nothing here</body></html>", "https://example.com/x", bad), "a page that isn't a ball's is refused");
    ok(!bad.error.empty(), "...with a reason");

    // ---- where the page and its .json are
    ok(BPBallFetchUrl("https://hammerbowling.com/products/zero-mercy-solid?variant=1") == "https://hammerbowling.com/products/zero-mercy-solid.json",
       "Shopify product: fetch .json");
    ok(BPBallFetchUrl("https://www.stormbowling.com/storm-pitch-black-bowling-ball") == "https://www.stormbowling.com/storm-pitch-black-bowling-ball",
       "Storm: fetch the page itself");

    // ---- the mapping (the fit: tools/dev/balls/fit_balls.py predict)
    BPBallGame g = BPBallMap(h);
    ok(near(g.hookRaw, 9.26, 0.02) && g.hook == 9.5f, "Zero Mercy Solid hook 9.26 -> 9.5");
    ok(near(g.lengthRaw, 6.04, 0.02) && g.length == 6.0f, "Zero Mercy Solid length 6.04 -> 6");
    ok(g.power == 7 && g.polishing == 2, "power 7; 500/1500 -> the 2000 column");
    ok(g.cover == BP_REACTIVE, "solid reactive cover");
    ok(near(g.rgMin, 2.524) && near(g.rgMax, 2.577) && near(g.rgInt, 2.557), "inertia: RG, RG + diff, RG + diff - asym");
    BPBallGame gt = BPBallMap(t);
    ok(near(gt.hookRaw, 6.71, 0.02) && gt.hook == 6.5f, "Tour hook 6.71 -> 6.5");
    ok(near(gt.lengthRaw, 5.39, 0.02) && gt.length == 5.5f, "Tour length 5.39 -> 5.5");
    ok(gt.polishing == 1, "Tour: 500/1000 -> the 1000 column");
    BPBallGame gs = BPBallMap(s);
    ok(gs.cover == BP_URETHANE && gs.polishing == 1, "Pitch Black: urethane, 1000 grit");
    BPBallSpec pol = t;
    pol.finish = "Reacta Gloss";
    pol.coverType = "Pearl Reactive";
    ok(BPBallMap(pol).polishing == 4, "polished -> the 4000 column");
    ok(BPGritColumn(3000, false) == 3 && BPGritColumn(500, false) == 0 && BPGritColumn(4000, false) == 4 && BPGritColumn(6000, false) == 4,
       "grit columns");

    // ---- the store balls' real cores (BallCores.h, from real_balls.csv)
    const BPBallCore *c = BPBallCoreFor("Phaze II");
    ok(c && near(c->rg, 2.48) && near(c->diff, 0.051) && near(c->asym, 0), "Phaze II's real core");
    c = BPBallCoreFor("Ion Max");
    ok(c && near(c->asym, 0.014), "Ion Max: asymmetric");
    ok(!BPBallCoreFor("Smilie") && !BPBallCoreFor(nullptr), "a game-only ball has none");

    // ---- shine from the finish (the game's ball shader reflects by the texture's alpha: a sanded ball dull)
    auto shine = [](const char *finish, const char *coverType) { BPBallSpec b; b.finish = finish; b.coverType = coverType; return BPBallShine(b); };
    ok(near(shine("Reacta Gloss", "Pearl Reactive"), 1.f), "a polished ball shines like the game's own balls");
    ok(near(shine("Factory Compound", "Solid Reactive"), 1.f) && near(shine("Power Edge", "Pearl"), 1.f), "compound and Power Edge are polishes");
    // 2.0.1 (seen on a device: Lucid, a 4000 Abralon pearl, had no shine next to the game's balls, which all reflect
    // fully): sanded balls keep most of the game's reflection, a rough sanding less, pearls a little more
    ok(shine("1000 Grit", "Urethane") < 0.6f && shine("1000 Grit", "Urethane") > 0.35f, "a 1000 grit urethane (Pitch Black) is duller, not dead");
    ok(shine("500, 1500 Siaair Micro Pad", "Solid Reactive") < 0.65f, "Zero Mercy Solid's sanded box finish is duller than a polish");
    float s2 = shine("2000 Grit", "Solid"), s4 = shine("4000 Abralon", "Solid"), s5 = shine("500 Grit", "Solid");
    ok(s5 < s2 && s2 < s4 && s4 < 0.9f && s5 >= 0.35f, "finer sanding shines more (500 < 2000 < 4000 Abralon), still short of a polish");
    float lucid = shine("4000-grit Abralon", "Pearl Reactive");
    ok(lucid >= 0.85f && lucid < 1.f && lucid > s4, "Lucid (4000 Abralon pearl) shines nearly like the game's balls, a pearl more than a solid");
    ok(shine("", "Pearl Reactive") > 0.85f && shine("", "Solid Reactive") < 0.8f, "no finish given: a pearl shinier than a solid");
    ok(shine("Sheen", "Hybrid") > s4 && shine("Sheen", "Hybrid") < 1.f, "a sheen between sanded and polished");
    { BPBallSpec b; b.name = "Black Pearl Urethane"; ok(BPBallShine(b) < 0.6f, "no finish or cover on the page, 'Urethane' in the name: duller like a urethane"); }

    // ---- balls the game already has can't be imported (the player might not have them unlocked)
    std::vector<Str> store = BPStoreBallNames();
    ok(store.size() > 250, "the game's store names are built in");
    auto inGame = [&](const char *brand, const char *name, const char *url = "") {
        BPBallSpec b; b.brand = brand; b.name = name; b.url = url; return BPBallInGame(b, store);
    };
    ok(inGame("Storm", "Pitch Black") == "Pitch Black", "Storm Pitch Black is in the game");
    ok(inGame("Storm", "PITCH BLACK") == "Pitch Black", "...whatever the case");
    ok(inGame("Storm", "!Q Tour Emerald") == "!Q Tour Emerald" && inGame("Storm", "IQ Tour Emerald") == "!Q Tour Emerald", "!Q written as IQ");
    ok(inGame("Storm", "!Q Tour Sapphire").empty(), "!Q Tour Sapphire isn't (a different colour of the same line)");
    ok(inGame("Storm", "Phaze II") == "Phaze II" && inGame("Storm", "Phaze 2") == "Phaze II", "Phaze II, or Phaze 2");
    ok(inGame("Storm", "Phaze V").empty(), "...but not Phaze V");
    ok(inGame("Storm", "Ion Max") == "Ion Max" && inGame("Storm", "Ion Max Pearl").empty(), "Ion Max is, Ion Max Pearl isn't");
    ok(inGame("Storm", "Phaze AI") == "Phaze A.I.", "Phaze A.I. without the dots");
    ok(inGame("Roto Grip", "Hustle Black/Red/Yellow") == "Hustle B/R/Y", "a colour version named by its colours' first letters");
    ok(inGame("Roto Grip", "Hustle Ink") == "Hustle INK", "Hustle INK");
    ok(inGame("Storm", "Tropical Surge Pink/Purple") == "Tropical Surge PP", "Tropical Surge PP");
    ok(inGame("Storm", "Tropical Surge Teal/Pink").empty(), "...a colour the game doesn't have isn't");
    ok(inGame("Storm", "Storm Pitch Black Bowling Ball") == "Pitch Black", "the brand and 'bowling ball' in the name don't matter");
    ok(inGame("", "Pitch Black", "https://www.stormbowling.com/storm-pitch-black-bowling-ball") == "Pitch Black", "brand from the address");
    ok(inGame("Hammer", "Zero Mercy Solid").empty(), "Hammer's Zero Mercy isn't in the game");
    ok(inGame("Hammer", "Phaze II").empty(), "another maker's ball with a store name isn't refused (the game's balls are Storm's and Roto Grip's)");
    ok(inGame("Storm", "Son!Q") == "Son!Q" && inGame("Storm", "Super SoniQ") == "Super Son!Q", "Son!Q");

    // ---- urethane, plastic, and pages without RG / differential (Hammer's urethanes, Columbia 300, Ebonite)
    auto shopify = [](const char *title, const char *vendor, const Str &html) {
        Json p = Json::Obj(), j = Json::Obj();
        p.set("title", title); p.set("vendor", vendor); p.set("body_html", html); p.set("images", Json::Arr());
        j.set("product", p);
        return j.Dump();
    };
    {   // Hammer: the label and its value split by a no-break space (UTF-8 C2 A0)
        Str nb = "\xC2\xA0";
        Str html = "<p>FINISH (9)</p><p>CORE (2)</p><p>BALL SPECS</p><p>CORE" + nb + "LED</p><p>COVERSTOCK" + nb + "Urethane Pearl 78D</p><p>COVER TYPE" + nb + "Pearl Urethane</p><p>FINISH" + nb +
                   "500 Siaair" + nb + "Micro Pad</p><p>RG / DIFF</p><p>15 lb - RG (2.650) DIFF (0.015)</p>";
        BPBallSpec b;
        ok(BPParseBallPage(shopify("Black Pearl Urethane", "Hammer", html), "https://hammerbowling.com/products/black-pearl-urethane", b) &&
           b.coverstock == "Urethane Pearl 78D" && b.coverType == "Pearl Urethane" && b.finish == "500 Siaair Micro Pad" && b.core == "LED", "Hammer: labels split by a no-break space are read (its ratings, FINISH (9), skipped)");
        ok(BPBallMap(b).cover == BP_URETHANE, "...Black Pearl Urethane is urethane");
        ok(!b.rgAssumed && near(b.rg, 2.65f), "...with its own RG");
    }
    {   // Columbia 300: each label on its own line, its value on the next; no RG on the page
        BPBallSpec b;
        ok(BPParseBallPage(shopify("Gold Dot Urethane", "Columbia300", "<p>Specifications</p><p>Color</p><p>Silver</p><p>Coverstock</p><p>Urethane</p><p>Factory Finish</p><p>Polished</p><p>Core</p><p>3-Piece</p>"),
                           "https://columbia300.com/products/gold-dot-urethane", b), "a page with no RG / differential still imports");
        ok(b.coverstock == "Urethane" && b.finish == "Polished" && b.core == "3-Piece", "...labels with the value on the next line (Factory Finish too)");
        ok(b.rgAssumed && near(b.rg, 2.53f) && near(b.diff, 0.04f), "...with the game's own RG 2.53 / 0.040, marked as assumed");
        BPBallGame g = BPBallMap(b);
        ok(g.cover == BP_URETHANE && g.hook >= 3 && g.hook <= 6, "...a urethane, with a urethane's hook");
    }
    {   // Ebonite Maxim: polyester: the game's spare-ball numbers (Ice Storm: Hook 1, Length 10)
        BPBallSpec b;
        BPParseBallPage(shopify("Maxim - Bumble Bee", "Ebonite", "<p>Core</p><p>Pancake</p><p>Coverstock</p><p>Polyester</p><p>Reaction</p><p>Straight</p>"),
                        "https://ebonite.com/products/maxim-bumble-bee", b);
        BPBallGame g = BPBallMap(b);
        ok(g.cover == BP_PLASTIC && g.hook == 1 && g.length == 10, "a polyester ball: plastic, Hook 1, Length 10 (the game's Ice Storm)");
    }
    {   // a plastic ball with RG on its page still goes straight (Storm Clear Storm: Clear Polyester, RG 2.6 / 0.01)
        BPBallSpec b;
        b.name = "Clear Storm Teal"; b.brand = "Storm"; b.coverstock = "Clear Polyester"; b.finish = "3500 Grit Polished"; b.rg = 2.60f; b.diff = 0.01f;
        BPBallGame g = BPBallMap(b);
        ok(g.cover == BP_PLASTIC && g.hook == 1 && g.length == 10, "Clear Storm: plastic, Hook 1, Length 10");
    }
    {   // the type from the name when the page says nothing about the cover
        BPBallSpec b;
        b.name = "Purple Pearl Urethane"; b.brand = "Hammer"; b.rg = 2.6f; b.diff = 0.02f;
        ok(BPBallMap(b).cover == BP_URETHANE, "no cover on the page: 'Urethane' in the name");
        b.coverType = "Pearl";
        ok(BPBallMap(b).cover == BP_URETHANE, "...a cover of just 'Pearl' with 'Urethane' in the name: urethane");
        b.coverType = "";
        b.name = "Polyester Beast"; b.brand = "Columbia300";
        ok(BPBallMap(b).cover == BP_PLASTIC, "...'Polyester' in the name");
        b.name = "Phaze V"; b.brand = "Storm"; b.coverstock = "NeoHybrid Reactive";
        ok(BPBallMap(b).cover == BP_REACTIVE, "...a reactive cover stays reactive");
        b.name = "Blue Ice"; b.coverstock = "Reactive Pearl";
        ok(BPBallMap(b).cover == BP_REACTIVE, "...a page that says reactive beats a name like 'Ice'");
    }
    {   // RG / differential you type in (BPBallSetRg): no longer assumed, the game's numbers follow
        BPBallSpec b;
        b.name = "Gold Dot Urethane"; b.coverstock = "Urethane"; b.rg = 2.53f; b.diff = 0.04f; b.rgAssumed = true;
        float before = BPBallMap(b).hookRaw;
        ok(BPBallSetRg(b, 2.70f, 0.015f) && !b.rgAssumed && near(b.rg, 2.70f) && BPBallMap(b).hookRaw < before, "your own RG / differential: used, the hook follows");
        ok(!BPBallSetRg(b, 3.5f, 0.015f) && !BPBallSetRg(b, 2.5f, 0.2f), "...numbers no ball has are refused (RG 2.3..2.9, differential 0..0.08)");
        BPBallSpec r = BPBallSpecFrom(BPBallSpecJson(b));
        b.rgAssumed = true;
        BPBallSpec r2 = BPBallSpecFrom(BPBallSpecJson(b));
        ok(!r.rgAssumed && r2.rgAssumed, "...'assumed' is saved with the ball");
    }

    // ---- library ids are never handed out twice (the game and BowlingPlus remember things by a ball's id: its name,
    // its oil, its spot on the approach), even after a ball is removed
    ok(BPNextBallId({}, 0) == 1, "the first ball is 1");
    ok(BPNextBallId({ 1, 2, 3 }, 4) == 4, "then the next number");
    ok(BPNextBallId({ 1, 2 }, 4) == 4, "a removed ball's number (3) isn't used again");
    ok(BPNextBallId({ 1, 2 }, 0) == 3, "(an old library with no saved next number: after the highest)");
    ok(BPNextBallId({ 1, 2, 998 }, 999) == 999 && BPNextBallId({ 1, 2, 999 }, 1000) == 3, "after 999 it starts again at the lowest free");
    std::vector<int> full;
    for (int i = 1; i <= 999; i++) full.push_back(i);
    ok(BPNextBallId(full, 1000) == 0, "none left: 0");

    // ---- finding a ball in the app (the built-in list from tools/dev/balls/ball_list.csv): brand, then name, or a search
    std::vector<BPFoundBall> storm = BPCatalogFind("Storm", "");
    bool conceptOk = false, pitch = false;
    for (const BPFoundBall &b : storm) {
        if (b.name == "Concept") conceptOk = b.url == "https://www.stormbowling.com/storm-concept-bowling-ball" && b.turntable;
        if (b.name == "Pitch Black") pitch = true;
    }
    ok(storm.size() > 15 && conceptOk, "Storm's balls are listed, Concept with its link and its 360 view");
    ok(!pitch, "...but not a ball the game has (Pitch Black)");
    std::vector<BPFoundBall> f = BPCatalogFind("", "concept");
    ok(!f.empty() && f[0].brand == "Storm" && f[0].name == "Concept" && f[0].exact, "a search for 'concept' finds Storm Concept first (its exact name)");
    f = BPCatalogFind("", "zero mercy");
    ok(f.size() >= 4 && !f[0].exact, "'zero mercy' finds the Zero Mercys, none of them exactly");
    f = BPCatalogFind("", "Storm Concept");
    ok(!f.empty() && f[0].name == "Concept", "...the brand in the search is fine");
    f = BPCatalogFind("", "iq tour sapphire");
    ok(!f.empty() && f[0].name == "!Q Tour Sapphire", "'iq' finds !Q");
    f = BPCatalogFind("", "hammer zero mercy tour");
    ok(!f.empty() && f[0].brand == "Hammer" && f[0].name == "Zero Mercy Tour" && f[0].checked, "Hammer Zero Mercy Tour, marked checked (ready-made)");
    f = BPCatalogFind("Hammer", "black widow");
    bool allHammer = !f.empty();
    for (const BPFoundBall &b : f) allHammer = allHammer && b.brand == "Hammer" && StrHas(StrLower(b.name), "black widow");
    ok(allHammer, "a search within one brand stays in it");
    ok(BPCatalogFind("", "no such ball xyzzy").empty(), "nothing for a name that isn't there");
    f = BPCatalogFind("", "lucid");
    ok(!f.empty() && f[0].brand == "Storm" && f[0].name == "Lucid" && f[0].checked && f[0].exact && BPReadyMadeFor(f[0].url),
       "'lucid' finds Storm Lucid, ready-made (its link the ready-made one's)");
    int motivCount = 0;
    for (const BPCatalogBrand &b : BPCatalogBrands()) if (b.name == "Motiv") motivCount = b.count;
    ok(motivCount > 150, "Motiv is in Find a ball, retired balls too");
    f = BPCatalogFind("Motiv", "venom shock");
    ok(!f.empty() && f[0].name == "Venom Shock" && f[0].checked && f[0].url == "https://www.motivbowling.com/products/balls/light-medium-oil/venom-shock.html",
       "Motiv Venom Shock: its page, ready-made");
    f = BPCatalogFind("Motiv", "aspire");
    ok(f.empty() && !BPCatalogFind("Motiv", "max thrill").empty(), "...Motiv's spare balls (Aspire) left out, as the other makers'; its light-oil reactives listed");
    std::vector<BPCatalogBrand> brands = BPCatalogBrands();
    ok(brands.size() >= 5 && brands[0].name == "Storm" && brands[0].count == (int)storm.size() && brands[0].turntables > 10, "the brands, Storm first, with counts");

    {   // Storm's spec table gives one weight's RG; a 12 lb ball's is higher than a 15 lb ball's (!Q Tour 78/U: 2.65 at 12 lb)
        Str page = Str(kStorm);
        Str light = page; light.insert(light.find("<p><strong>Coverstock"), "<p><strong>Weight:</strong> 12</p>");
        Str heavy = page; heavy.insert(heavy.find("<p><strong>Coverstock"), "<p><strong>Weight:</strong> 16</p>");
        BPBallSpec a, b, c;
        BPParseBallPage(light, "https://www.stormbowling.com/storm-iq-tour-78u-bowling-ball", a);
        BPParseBallPage(heavy, "https://www.stormbowling.com/storm-pitch-black-bowling-ball", b);
        BPParseBallPage(page, "https://www.stormbowling.com/storm-pitch-black-bowling-ball", c);
        ok(a.specLb == 12 && BPBallAskRg(a), "a spec table for a 12 lb ball: noted, and the app asks for the 15 lb RG");
        ok(b.specLb == 16 && !BPBallAskRg(b) && !BPBallAskRg(c), "...not for 16 lb, or when the page gives no weight");
        BPBallSpec r;
        r = BPBallSpecFrom(Json::Parse(BPBallSpecJson(a).Dump()));
        ok(r.specLb == 12, "...the weight is saved with the ball");
        ok(BPBallSetRg(a, 2.55f, 0.035f) && !BPBallAskRg(a), "...and once you set your own, it stops asking");
        BPBallSpec n; n.rg = 2.53f; n.diff = 0.04f; n.rgAssumed = true;
        ok(BPBallAskRg(n), "a page with no RG still asks");
    }
    {   // Storm's per-weight numbers: the page is the 12 lb item; its store's product search lists every weight
        Str page = Str(kStorm);
        page.insert(page.find("<p><strong>Coverstock"), "<p><strong>Weight:</strong> 12</p>");
        page.insert(0, "<input type=\"hidden\" name=\"virtualItemno\" value=\"BBMVLL\" />");
        BPBallSpec b;
        BPParseBallPage(page, "https://www.stormbowling.com/storm-iq-tour-78u-bowling-ball", b);
        ok(b.variantItem == "BBMVLL", "Storm: the page's item number (virtualItemno) is read");
        ok(BPStormWeightsUrl(b) == "https://www.stormbowling.com/api/product_search", "...the product search is on the page's own site");
        Json q = Json::Parse(BPStormWeightsBody(b));
        ok(q["itemCodes"][0].str() == "BBMVLL" && q["page"].f() == 0, "...asked for that item, first page");
        auto weight = [](const char *lb, const char *rg, const char *diff, const char *psa) {
            return Str("{\"combinations\":[{\"name\":\"Weight\",\"value\":\"") + lb + "\"}],\"product\":{\"itemCode\":\"BBMVLL" + lb +
                   "\",\"customFieldValues\":[{\"fieldId\":\"BCA8\",\"fieldName\":\"Radius of Gyration\",\"values\":[\"" + rg +
                   "\"]},{\"fieldId\":\"BCA9\",\"fieldName\":\"Differential\",\"values\":[\"" + diff +
                   "\"]},{\"fieldId\":\"BCA10\",\"fieldName\":\"PSA\",\"values\":[\"" + psa + "\"]}]}}";
        };
        auto reply = [](const Str &products) {
            return "{\"pages\":{\"content\":[{\"product\":{\"itemCode\":\"BBMVLL\",\"type\":\"VARIANT\",\"variations\":{\"products\":[" + products + "]}}}],\"totalElements\":1}}";
        };
        Str all = reply(weight("12", "2.65", "0.035", "") + "," + weight("14", "2.54", "0.034", "") + "," + weight("15", "2.49", "0.029", "") + "," + weight("16", "2.49", "0.035", ""));
        BPBallSpec a = b;
        ok(BPStormWeightsApply(a, all) && a.specLb == 15 && near(a.rg, 2.49f) && near(a.diff, 0.029f) && !BPBallAskRg(a),
           "...the 15 lb ball's RG / differential are used (!Q Tour 78/U: 2.49 / 0.029), and the app doesn't ask");
        BPBallSpec c = b;
        ok(BPStormWeightsApply(c, reply(weight("12", "2.65", "0.035", "") + "," + weight("16", "2.48", "0.050", "0.014"))) && c.specLb == 16 &&
           near(c.rg, 2.48f) && near(c.asym, 0.014f), "...no 15 lb: the nearest heavy one, with its PSA as the intermediate differential");
        BPBallSpec d = b;
        ok(!BPStormWeightsApply(d, "{\"pages\":{\"content\":[],\"totalElements\":1}}") && d.specLb == 12 && near(d.rg, b.rg) && BPBallAskRg(d),
           "...an empty reply changes nothing (the page's 12 lb numbers, and the app asks)");
        ok(!BPStormWeightsApply(d, "not json") && near(d.rg, b.rg), "...nor does a broken one");
        BPBallSpec h;
        BPParseBallPage(shopify("Black Pearl Urethane", "Hammer", "<p>COVERSTOCK Urethane</p><p>15 lb - RG (2.650) DIFF (0.015)</p>"), "https://hammerbowling.com/products/black-pearl-urethane", h);
        ok(BPStormWeightsUrl(h).empty(), "...not for other makers' pages (they list every weight already)");
    }
    {   // Motiv's own site (motivbowling.com, December 2026): a spec table (th / td), the RG and max differential by
        // weight in a slide list, the product photos as slides (the second is the core's picture)
        const char *kMotiv =
            "<html><head><meta name=\"description\" content=\"The Venom Shock produces a violent reaction\"></head><body>"
            "<div class=\"image-scroll-wrapper\"><ul><li class=\"slide\" data-url=\"./userfiles/filemanager/914di90r67hkdqr3eivn\">"
            "<a href=\"javascript:;\" style=\"background-image: url(./userfiles/filemanager/914di90r67hkdqr3eivn)\">Product Image #1</a></li>"
            "<li class=\"slide\" data-url=\"./userfiles/filemanager/t8878aoctpvvyc2phpd1\"><a href=\"javascript:;\">Product Image #2</a></li></ul></div>"
            "<h2 class=\"item-number\">Item Number: <span data-product-variant-item-number>MTVBVSPPS</span></h2>"
            "<div class=\"item-name-plus-release-date\"><h1>Venom Shock</h1><span class=\"release-date\">3/28/2014</span></div>"
            "<section class=\"product-specifications\"><h2>Specifications</h2><div class=\"wrapper\"><table><tr><th>Length</th><td>60</td></tr>"
            "<tr><th>Backend</th><td>75</td></tr><tr><th>Hook</th><td>55</td></tr><tr><th>Flare Potential</th><td>3&quot;+</td></tr></table>"
            "<table><tr><th>Weight Block</th><td>Gear\xE2\x84\xA2 Symmetric</td></tr><tr><th>Cover Stock</th><td>Turmoil\xE2\x84\xA2 MFS Solid Reactive</td></tr>"
            "<tr><th>Finish</th><td>4000 Grit LSS</td></tr><tr><th>Weight Range</th><td>12, 13, 14, 15, 16</td></tr></table></div></section>"
            "<div class=\"products-scroller product-specifications-by-weight\"><div class=\"products-scroller-wrapper\"><ul class=\"scroll\">"
            "<li class=\"slide\"><div class=\"image\" style=\"background-image: url(./userfiles/filemanager-format/core-image/t8878aoctpvvyc2phpd1)\"></div>"
            "<h3 class=\"weight\">16</h3><span class=\"heading\">Radius of Gyration</span> <span class=\"value\">2.48</span><span class=\"heading\">Max Differential</span> <span class=\"value\">.031</span>"
            "<li class=\"slide\"><h3 class=\"weight\">15</h3><span class=\"heading\">Radius of Gyration</span> <span class=\"value\">2.48</span><span class=\"heading\">Max Differential</span> <span class=\"value\">.034</span>"
            "<li class=\"slide\"><h3 class=\"weight\">14</h3><span class=\"heading\">Radius of Gyration</span> <span class=\"value\">2.52</span><span class=\"heading\">Max Differential</span> <span class=\"value\">.029</span>"
            "<li class=\"slide\"><h3 class=\"weight\">12</h3><span class=\"heading\">Radius of Gyration</span> <span class=\"value\">2.65</span><span class=\"heading\">Max Differential</span> <span class=\"value\">.016</span>"
            "</ul></div></div><section class=\"feature-core\"><h2>Gear Symmetrical</h2></section>"
            "<section class=\"feature-coverstock\"><h2>Turmoil\xE2\x84\xA2 MFS Solid</h2></section></body></html>";
        const char *url = "https://www.motivbowling.com/products/balls/light-medium-oil/venom-shock.html";
        ok(BPBallFetchUrl(url) == url, "Motiv: the page itself is fetched (not a Shopify .json)");
        BPBallSpec m;
        ok(BPParseBallPage(kMotiv, url, m), "Motiv: the page is read");
        ok(m.name == "Venom Shock" && m.brand == "Motiv" && m.sku == "MTVBVSPPS", "...its name, maker and item number");
        ok(m.coverstock == "Turmoil\xE2\x84\xA2 MFS Solid Reactive" && m.finish == "4000 Grit LSS" && m.core == "Gear\xE2\x84\xA2 Symmetric" && !m.asymmetric,
           "...its cover, finish and core (symmetric)");
        ok(m.specLb == 15 && near(m.rg, 2.48f) && near(m.diff, 0.034f) && !m.rgAssumed && !BPBallAskRg(m), "...the 15 lb ball's RG and differential");
        ok(m.image == "https://www.motivbowling.com/userfiles/filemanager/914di90r67hkdqr3eivn", "...its first product photo, not the core's picture");
        BPBallGame g = BPBallMap(m);
        ok(g.cover == BP_REACTIVE && g.hook >= 4 && g.hook <= 9 && g.length >= 3 && g.length <= 9, "...a solid reactive with game numbers in range");
        Str asym = Str(kMotiv);
        asym.replace(asym.find("Gear\xE2\x84\xA2 Symmetric"), strlen("Gear\xE2\x84\xA2 Symmetric"), "Sinister\xE2\x84\xA2 Asymmetric");
        size_t at = asym.find("<span class=\"value\">.034</span>") + strlen("<span class=\"value\">.034</span>");
        asym.insert(at, "<span class=\"heading\">Intermediate Differential</span> <span class=\"value\">.013</span>");
        BPBallSpec ma;
        ok(BPParseBallPage(asym, url, ma) && ma.asymmetric && near(ma.asym, 0.013f), "Motiv: an asymmetric ball's intermediate differential");
        Str only12 = Str(kMotiv);
        size_t a0 = only12.find("<li class=\"slide\"><div class=\"image\""), a1 = only12.find("<li class=\"slide\"><h3 class=\"weight\">12</h3>");
        only12.erase(a0, a1 - a0);
        BPBallSpec m12;
        ok(BPParseBallPage(only12, url, m12) && m12.specLb == 12 && BPBallAskRg(m12), "Motiv: only a 12 lb line: used, and the app asks for the 15 lb");
    }
    {   // the ready-made list (src/BallReadyMade.h): the menu's five, in order; links the import reads, and Storm's
        // Lucid, which carries its own numbers and photos (bowlingball.com answers scripts with a robot check), and
        // 2.0.3's clear Crystal Bomb (tools/tests/ballclear)
        Str names;
        for (const BPReadyMade &r : kBPReadyMade) names += Str(r.name) + "|";
        ok(names == "Hammer Zero Mercy Solid|Hammer Zero Mercy Tour|Motiv Venom Shock|Storm Lucid|Lane #1 Buzzsaw Crystal Bomb|", "ready-made: the five, in the menu's order");
        const BPReadyMade *lu = BPReadyMadeFor("https://www.bowlingball.com/products/bowling-balls/storm/10588/lucid.html");
        ok(lu && Str(lu->name) == "Storm Lucid", "ready-made: found by its link");
        ok(BPReadyMadeFor("http://bowlingball.com/products/bowling-balls/storm/10588/lucid.html/") == lu &&
           BPReadyMadeFor("HTTPS://WWW.BOWLINGBALL.COM/products/bowling-balls/storm/10588/lucid.html") == lu, "...with or without www, http, a slash, any case");
        ok(BPReadyMadeFor("https://hammerbowling.com/products/zero-mercy-tour") && !BPReadyMadeFor("https://example.com/ball"), "...and only its own");
        BPBallSpec ls;
        ok(lu && BPReadyMadeSpec(*lu, ls), "Storm Lucid: its own numbers");
        ok(ls.name == "Lucid" && ls.brand == "Storm" && near(ls.rg, 2.52f) && near(ls.diff, 0.050f) && near(ls.asym, 0.017f) && ls.asymmetric && ls.specLb == 15,
           "...RG 2.52, differential .050, mass bias .017 (the 15 lb ball's box), asymmetric");
        BPBallGame lg = BPBallMap(ls);
        ok(lg.cover == BP_REACTIVE && lg.hook >= 6 && lg.hook <= 10 && lg.length >= 3 && lg.length <= 9 && BPBallInGame(ls, BPStoreBallNames()).empty(),
           "...a strong pearl reactive the game doesn't have");
        std::vector<Str> urls;
        std::vector<BPBallView> vs = lu ? BPReadyMadeViews(*lu, urls) : std::vector<BPBallView>();
        bool sane = vs.size() == 4 && urls.size() == 4;
        for (size_t i = 0; i < vs.size(); i++)
            sane = sane && vs[i].cx > 0.3f && vs[i].cx < 0.7f && vs[i].cy > 0.3f && vs[i].cy < 0.7f && vs[i].r > 0.3f && vs[i].r < 0.6f &&
                   fabsf(vs[i].yaw - 90.f * i) < 1 && urls[i].compare(0, 8, "https://") == 0;
        ok(sane, "...four photos of its sides, a quarter turn apart, each with where the ball is");
        ok(vs.size() == 4 && vs[3].erase.size() == 1, "...the pin the fourth photo shares with the second painted out there");
        ok(lu && lu->photo && Str(lu->photo).compare(0, 8, "https://") == 0, "...and one photo to fall back on");
        // Venom Shock: its page is read (Motiv's numbers and photo), plus bowling.com's photos of its front and back
        const BPReadyMade *vn = BPReadyMadeFor("https://www.motivbowling.com/products/balls/light-medium-oil/venom-shock.html");
        BPBallSpec vspec;
        std::vector<Str> vurls;
        std::vector<BPBallView> vv = vn ? BPReadyMadeViews(*vn, vurls) : std::vector<BPBallView>();
        ok(vn && vn->pattern && !BPReadyMadeSpec(*vn, vspec), "Motiv Venom Shock: its page is read, its faint pattern kept");
        ok(vv.size() == 2 && vurls.size() == 2 && fabsf(vv[0].yaw) < 1 && fabsf(vv[1].yaw - 180) < 1 &&
           vurls[0].find("cdn-images.bowling.com") != Str::npos && vurls[1].find("cdn-images.bowling.com") != Str::npos &&
           vv[0].r > 0.4f && vv[1].r > 0.4f, "...and photos of its front and back (bowling.com's, a half turn apart)");
        {   // the page's parse hands them to the phone to fetch (frameUrls, frames), as a ready-made ball's own photos
            std::vector<BPBallView> got;
            Json pj = Json::Obj();
            int n = BPReadyMadeViewsInto("https://www.motivbowling.com/products/balls/light-medium-oil/venom-shock.html", pj, got);
            ok(n == 2 && got.size() == 2 && pj["frameUrls"].items().size() == 2 && pj["frames"].i() == 2,
               "...which the page's parse hands to the phone to fetch");
            Json none = Json::Obj();
            ok(BPReadyMadeViewsInto("https://hammerbowling.com/products/zero-mercy-tour", none, got) == 0 && got.empty() && none["frameUrls"].items().empty(),
               "...and a link with no photos of its own, none");
        }
        for (const BPReadyMade &r : kBPReadyMade) {
            if (r.spec) continue;
            ok(Str(r.url).compare(0, 8, "https://") == 0, "a link ready-made is a web address");
        }
    }
    {   // Storm's Rubicon UC3: "Tour-ethane" is its urethane
        BPBallSpec b; b.name = "Rubicon UC3"; b.rg = 2.55f; b.diff = 0.02f;
        b.coverstock = "Tour-ethane\xE2\x84\xA2 Pearl";
        ok(BPBallMap(b).cover == BP_URETHANE, "Tour-ethane (Rubicon UC3) is a urethane");
    }

    printf("ball import: %d/%d passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
