// Custom ball import (plain C++, shared by iOS, Android and tools/tests/ballimport): reads a ball maker's product page
// into its spec sheet, and maps the specs onto the game's own numbers the way the game's developers did for their
// real balls. Research and the fit: docs/BALL_IMPORT.md, tools/dev/balls/fit_balls.py (tools/dev/balls/real_balls.csv).
//
// Pages read:
//  - Storm, Roto Grip, 900 Global (one site layout): HTML with "<strong>Label:</strong> S_value" lines, the SKU in
//    <meta itemprop="sku">, the "Ball Image" download (..._00000.png) and Storm's 30-frame turntable by SKU.
//  - Hammer and the other Brunswick brands (Shopify): the product address + ".json"; its body_html has "LABEL value"
//    lines and an "NN lb - RG (x) DIFF (y) ASY (z)" line per weight.
#pragma once
#include "BallCatalog.h"
#include "BallCovers.h"
#include "Platform.h"
#include <math.h>
#include <algorithm>

struct BPBallSpec {
    Str url, brand, name, sku, coverstock, coverType, finish, core, durometer, flare, lane, reaction, color;
    Str image;      // the front photo
    Str spinBase;   // Storm's turntable frames: spinBase + "00000.png" .. "00029.png" (may not exist)
    float rg = 0, diff = 0, asym = 0;   // the 15 lb line when the page has several
    bool rgAssumed = false;             // the page had no RG / differential: the game's own 2.53 / 0.040 until you set them
    Str variantItem;                    // Storm-family stores: the page's item number (virtualItemno), for its weights
    int specLb = 0;                     // the weight the page's RG is for (Storm: "Weight: 12"); 0 when not said, or once you set your own
    bool asymmetric = false;
    int weights = 0;                    // lines in a per-weight table
    Str error;                          // why a page was refused
    bool clear = false;                 // 2.0.3: a see-through shell with its core inside (BallClear.h: Lane #1's Crystal Bomb)
    bool pinKnown = false;              // 2.0.3: where the ball's own pin is on its photo (its sheet's base frame: the photo's
    float pin[3] = { 0, 0, -1 };        // front (0, 0, -1), up (0, 1, 0)); it starts drilled there (BPDrillDefaultFor)
};

// What the game gets for it (VERIFIED_NOTES.md 11c: store fields hook, lenght, power, polishing, RGmin / RGmax).
struct BPBallGame {
    float hook = 5, length = 5, hookRaw = 5, lengthRaw = 5;   // nearest half, 1..10 (raw: the fit's value)
    int power = 7;                                            // every ball the game added since 2021
    int polishing = 2;                                        // the friction table's column: 500, 1000, 2000, 3000, 4000 grit
    int cover = BP_REACTIVE;                                  // for realistic oil (BallCovers.h)
    float rgMin = 2.53f, rgMax = 2.57f, rgInt = 2.57f;        // inches: low (pin) axis, high, intermediate
};

// ---- text helpers

// "&ndash;" etc. in page text: the few entities product pages use; numeric ones become UTF-8.
inline Str BPHtmlUnescape(const Str &s) {
    Str o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '&') { o += s[i]; continue; }
        size_t e = s.find(';', i);
        if (e == Str::npos || e - i > 10) { o += s[i]; continue; }
        Str ent = s.substr(i + 1, e - i - 1);
        unsigned cp = 0;
        if (ent == "amp") cp = '&'; else if (ent == "lt") cp = '<'; else if (ent == "gt") cp = '>';
        else if (ent == "quot") cp = '"'; else if (ent == "apos" || ent == "#39") cp = '\'';
        else if (ent == "nbsp") cp = ' '; else if (ent == "ndash") cp = 0x2013; else if (ent == "mdash") cp = 0x2014;
        else if (ent == "trade") cp = 0x2122; else if (ent == "reg") cp = 0xAE; else if (ent == "sup2") cp = 0xB2;
        else if (ent.size() > 1 && ent[0] == '#') cp = (unsigned)strtoul(ent.c_str() + (ent[1] == 'x' ? 2 : 1), nullptr, ent[1] == 'x' ? 16 : 10);
        if (!cp) { o += s[i]; continue; }
        if (cp < 0x80) o += (char)cp;
        else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
        else { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
        i = e;
    }
    return o;
}

// A page's visible text, one line per paragraph / row / break (table cells joined by a space), scripts dropped.
inline std::vector<Str> BPHtmlLines(const Str &h) {
    Str t;
    t.reserve(h.size() / 2);
    for (size_t i = 0; i < h.size(); i++) {
        if (h[i] != '<') { t += h[i]; continue; }
        size_t e = h.find('>', i);
        if (e == Str::npos) break;
        Str tag = StrLower(h.substr(i + 1, e - i - 1));
        Str name = tag.substr(0, tag.find_first_of(" \t\n"));
        if (name.size() > 1 && name.back() == '/') name.pop_back();   // "<br/>"
        if (name == "script" || name == "style") {   // skip to the closing tag
            size_t c = StrLower(h).find("</" + name, e);
            e = c == Str::npos ? h.size() - 1 : h.find('>', c);
            if (e == Str::npos) break;
        } else if (name == "/td" || name == "/th" || name == "td" || name == "th") t += ' ';
        else if (name == "br" || name == "/p" || name == "/tr" || name == "/li" || name == "/div" ||
                 name == "/h1" || name == "/h2" || name == "/h3" || name == "/h4" || name == "p" || name == "li") t += '\n';
        i = e;
    }
    std::vector<Str> out;
    for (const Str &l0 : StrSplit(BPHtmlUnescape(t), "\n")) {
        Str l, c;
        for (size_t i = 0; i < l0.size(); i++)   // a no-break space (UTF-8 C2 A0: Hammer's "COVERSTOCK Urethane...") is a space
            if ((unsigned char)l0[i] == 0xC2 && i + 1 < l0.size() && (unsigned char)l0[i + 1] == 0xA0) { l += ' '; i++; } else l += l0[i];
        for (char ch : l) {
            if (ch == '\t' || ch == '\r') ch = ' ';
            if (ch == ' ' && (c.empty() || c.back() == ' ')) continue;
            c += ch;
        }
        c = StrTrim(c);
        if (!c.empty()) out.push_back(c);
    }
    return out;
}

// content="..." of the first <meta itemprop="key" ...>.
inline Str BPMetaProp(const Str &h, const char *key) {
    Str want = Str("itemprop=\"") + key + "\"";
    size_t at = h.find(want);
    if (at == Str::npos) return Str();
    size_t s = h.rfind('<', at), e = h.find('>', at);
    if (s == Str::npos || e == Str::npos) return Str();
    Str tag = h.substr(s, e - s);
    size_t c = tag.find("content=\"");
    if (c == Str::npos) return Str();
    size_t q = tag.find('"', c + 9);
    return q == Str::npos ? Str() : BPHtmlUnescape(tag.substr(c + 9, q - c - 9));
}

// "PITCH BLACK" -> "Pitch Black" (words in capitals only; "!Q" and "A.I." stay).
inline Str BPTitleCase(const Str &s) {
    Str o;
    bool start = true;
    for (char c : s) {
        bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        o += (letter && !start && c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
        start = !letter && c != '\'';
    }
    return o;
}

// The number after "(" in "RG (2.524)".
inline float BPNumAfter(const Str &l, const char *key) {
    size_t k = l.find(key);
    if (k == Str::npos) return 0;
    size_t p = l.find('(', k);
    return p == Str::npos ? 0 : (float)atof(l.c_str() + p + 1);
}

inline bool BPHasWordAsym(const Str &low) {   // "asymmetric", "asymmetrical", "asym" as a word
    return StrHas(low, "asymmetric") || StrHas(low, "asym ") || StrHas(low, " asym");
}

// ---- the two page kinds

inline void BPReadWeightLine(const Str &l, BPBallSpec &s, bool &have15) {   // "15 lb - RG (2.524) DIFF (0.053) ASY (0.020)"
    Str low = StrLower(l);
    size_t lb = low.find(" lb");
    if (lb == Str::npos || !StrHas(low, "rg") || !StrHas(low, "diff")) return;
    int w = StrInt(StrTrim(low.substr(0, lb)));
    float rg = BPNumAfter(low, "rg"), diff = BPNumAfter(low, "diff"), asym = StrHas(low, "asy") ? BPNumAfter(low, "asy") : 0;
    if (rg < 2.0f || rg > 3.0f || diff <= 0 || diff > 0.1f) return;
    s.weights++;
    if (have15) return;
    if (w == 15 || s.weights == 1) { s.rg = rg; s.diff = diff; s.asym = asym; }
    if (w == 15) have15 = true;
}

inline bool BPParseShopify(const Str &body, BPBallSpec &s) {
    bool ok = false;
    Json j = Json::Parse(body, &ok);
    if (!ok) { s.error = "the store's answer isn't JSON"; return false; }
    const Json &p = j["product"].isObj() ? j["product"] : j;
    s.name = StrTrim(p["title"].str());
    s.brand = StrTrim(p["vendor"].str());
    if (StrHasSuffix(s.brand, "Bowling")) s.brand = StrTrim(s.brand.substr(0, s.brand.size() - 7));
    bool have15 = false;
    struct L { const char *label; Str BPBallSpec::*field; };
    static const L labels[] = {   // longer labels first ("COVER TYPE" before "COVER")
        { "COVER TYPE", &BPBallSpec::coverType }, { "COVERSTOCK", &BPBallSpec::coverstock }, { "LANE CONDITION", &BPBallSpec::lane },
        { "FACTORY FINISH", &BPBallSpec::finish }, { "REACTION", &BPBallSpec::reaction }, { "FINISH", &BPBallSpec::finish },
        { "CORE", &BPBallSpec::core }, { "COLOR", &BPBallSpec::color },
    };
    // "COVERSTOCK Urethane" (Hammer, Brunswick) or "Coverstock" with "Urethane" on the next line (Columbia 300, Ebonite)
    std::vector<Str> lines = BPHtmlLines(p["body_html"].str());
    for (size_t li = 0; li < lines.size(); li++) {
        const Str &l = lines[li];
        BPReadWeightLine(l, s, have15);
        Str up = l;
        for (char &c : up) c = (char)toupper((unsigned char)c);
        for (const L &x : labels) {
            size_t n = strlen(x.label);
            if (up.compare(0, n, x.label) != 0) continue;
            Str v;
            if (l.size() > n + 1 && (l[n] == ' ' || l[n] == ':')) v = StrTrim(l.substr(n), " :\t");
            else if (l.size() == n || (l.size() == n + 1 && l[n] == ':')) v = li + 1 < lines.size() ? lines[li + 1] : Str();
            else continue;
            bool rating = v.size() >= 3 && v.front() == '(' && v.back() == ')' &&   // Hammer's "FINISH (9)": a rating, not the spec
                          v.find_first_not_of("0123456789. ", 1) == v.size() - 1;
            if (rating) break;
            if ((s.*(x.field)).empty() && !v.empty() && v.size() < 80) s.*(x.field) = v;
            break;
        }
    }
    for (const Json &im : p["images"].items()) {   // the first picture that isn't a core or a badge
        Str src = im["src"].str(), low = StrLower(src);
        if (src.empty() || StrHas(low, "core") || StrHas(low, "badge")) continue;
        s.image = src;
        break;
    }
    if (s.image.empty() && p["images"].size()) s.image = p["images"][0]["src"].str();
    if (StrHasPrefix(s.image, "//")) s.image = "https:" + s.image;
    s.asymmetric = s.asym > 0 || BPHasWordAsym(StrLower(s.core + " " + p["body_html"].str()));
    return true;
}

inline bool BPParseCommercebuild(const Str &h, BPBallSpec &s) {
    s.sku = BPMetaProp(h, "sku");
    size_t h1 = h.find("<h1");
    if (h1 != Str::npos) {
        size_t a = h.find('>', h1), b = h.find("</h1>", h1);
        if (a != Str::npos && b != Str::npos && b > a) s.name = BPTitleCase(StrTrim(BPHtmlUnescape(StrStripTags(h.substr(a + 1, b - a - 1)))));
    }
    Str low = StrLower(s.url);
    s.brand = StrHas(low, "rotogrip") ? "Roto Grip" : StrHas(low, "900global") ? "900 Global" : "Storm";
    Str symmetry;
    static const Str kItem = "name=\"virtualItemno\" value=\"";
    size_t vi = h.find(kItem);
    if (vi != Str::npos) {   // the item all its weights belong to (the page shows one weight's numbers: BPStormWeightsApply)
        size_t a = vi + kItem.size(), b = h.find('"', a);
        if (b != Str::npos && b - a < 40) s.variantItem = h.substr(a, b - a);
    }
    for (const Str &l : BPHtmlLines(h)) {
        size_t c = l.find(": ");
        if (c == Str::npos || c > 30) continue;
        Str k = l.substr(0, c), v = StrTrim(l.substr(c + 2));
        if (StrHasPrefix(v, "S_")) v = v.substr(2);
        for (char &ch : v) if (ch == '_') ch = ' ';
        if (k == "Brand") s.brand = v;
        else if (k == "Weight Block") s.core = v;
        else if (k == "Finish") s.finish = v;
        else if (k == "Durometer") s.durometer = v;
        else if (k == "Flare Potential") s.flare = v;
        else if (k == "Coverstock") s.coverstock = v;
        else if (k == "Weight") s.specLb = atoi(v.c_str());   // which weight the RG / differential above are for
        else if (k == "Color") s.color = v;
        else if (k == "Symmetry") symmetry = v;
        else if (k == "Radius of Gyration" && !s.rg) s.rg = (float)atof(v.c_str());
        else if (k == "Differential" && !s.diff) s.diff = (float)atof(v.c_str());
        else if ((k == "Mass Bias" || k == "Intermediate Differential" || k == "Int. Diff") && !s.asym) s.asym = (float)atof(v.c_str());
    }
    // the front photo: the "Ball Image" download (..._00000.png), else the shop's own picture
    for (size_t at = h.find("_00000.png"); at != Str::npos; at = h.find("_00000.png", at + 1)) {
        size_t q = h.find_last_of("\"'", at);
        if (q == Str::npos) break;
        Str u = h.substr(q + 1, at + 10 - q - 1);
        if (StrHas(u, "/Balls/") && !StrHas(u, "${") && !StrHas(u, "Coresequencing")) { s.image = u; break; }
    }
    if (s.image.empty()) s.image = BPMetaProp(h, "image");
    if (!s.sku.empty())
        s.spinBase = "https://stormproducts.nyc3.cdn.digitaloceanspaces.com/product_pages/Balls/Sequencing/" + s.sku + "/" + s.sku + "_";
    s.asymmetric = s.asym > 0 || StrHas(StrLower(symmetry), "asym") ||
                   (StrLower(symmetry).empty() && BPHasWordAsym(StrLower(StrJoin(BPHtmlLines(h), " "))));
    return true;
}

// The address to fetch for a product link: a Shopify product (/products/<name>) is read as .json.
inline Str BPBallFetchUrl(const Str &link) {
    Str u = StrTrim(link);
    size_t q = u.find_first_of("?#");
    if (q != Str::npos) u = u.substr(0, q);
    size_t p = u.find("/products/");
    if (p != Str::npos && u.find('/', p + 10) == Str::npos && !StrHasSuffix(u, ".json")) return u + ".json";
    return StrTrim(link);
}

// Motiv's own site (motivbowling.com: product pages of its own, December 2026): the name in the page's <h1>, the
// item number, a spec table (<th>Weight Block</th><td>...), the RG and max differential by weight in a slide list
// (<h3 class="weight">15</h3> then heading / value pairs; an asymmetric ball adds its intermediate differential), the
// product photos as slides (data-url, relative to the site; the core's picture is among them, also used as the weight
// slides' background). The 15 lb line, else the nearest (heavier first).
inline bool BPParseMotiv(const Str &h, BPBallSpec &s) {
    auto text = [](const Str &frag) {   // tags out, entities read, spaces tidied
        Str o;
        bool tag = false;
        for (char c : frag) { if (c == '<') tag = true; else if (c == '>') { tag = false; o += ' '; } else if (!tag) o += c; }
        o = BPHtmlUnescape(o);
        Str t;
        for (char c : o) { if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { if (!t.empty() && t.back() != ' ') t += ' '; } else t += c; }
        return StrTrim(t);
    };
    s.brand = "Motiv";
    size_t nm = h.find("item-name-plus-release-date");
    size_t h1 = h.find("<h1", nm == Str::npos ? 0 : nm);
    if (h1 != Str::npos) {
        size_t a = h.find('>', h1), b = h.find("</h1>", h1);
        if (a != Str::npos && b != Str::npos && b > a) s.name = text(h.substr(a + 1, b - a - 1));
    }
    size_t it = h.find("data-product-variant-item-number>");
    if (it != Str::npos) {
        size_t a = it + strlen("data-product-variant-item-number>"), b = h.find('<', a);
        if (b != Str::npos && b - a < 40) s.sku = StrTrim(h.substr(a, b - a));
    }
    for (size_t p = h.find("<th>"); p != Str::npos; p = h.find("<th>", p + 4)) {   // the spec table
        size_t e = h.find("</th>", p), td = h.find("<td>", p), tde = h.find("</td>", p);
        if (e == Str::npos || td == Str::npos || tde == Str::npos || td < e || td - e > 20) continue;
        Str k = StrLower(text(h.substr(p + 4, e - p - 4))), v = text(h.substr(td + 4, tde - td - 4));
        if (k == "weight block" || k == "core") s.core = v;
        else if (k == "cover stock" || k == "coverstock") s.coverstock = v;
        else if (k == "finish" || k == "factory finish") s.finish = v;
        else if (k == "flare potential") s.flare = v;
        else if (k == "color" || k == "colour") s.color = v;
    }
    s.asymmetric = StrHas(StrLower(s.core), "asym");
    // the core's picture (the weight slides' background), so it isn't taken for the ball's photo
    Str coreId;
    size_t ci = h.find("core-image/");
    if (ci != Str::npos) {
        size_t a = ci + strlen("core-image/"), b = h.find_first_of(")\"' ", a);
        if (b != Str::npos) coreId = h.substr(a, b - a);
    }
    Str site;
    {
        size_t sp = s.url.find("://");
        size_t e = sp == Str::npos ? Str::npos : s.url.find('/', sp + 3);
        site = sp == Str::npos ? Str("https://www.motivbowling.com") : s.url.substr(0, e == Str::npos ? s.url.size() : e);
    }
    size_t isw = h.find("image-scroll-wrapper");
    for (size_t p = h.find("data-url=\"", isw == Str::npos ? 0 : isw); p != Str::npos && s.image.empty(); p = h.find("data-url=\"", p + 10)) {
        size_t a = p + 10, b = h.find('"', a);
        if (b == Str::npos) break;
        Str rel = h.substr(a, b - a);
        if (!coreId.empty() && StrHasSuffix(rel, coreId)) continue;
        if (rel.compare(0, 2, "./") == 0) rel = rel.substr(1);
        s.image = rel.compare(0, 4, "http") == 0 ? rel : site + (rel.empty() || rel[0] != '/' ? "/" : "") + rel;
    }
    // the weights
    size_t bw = h.find("product-specifications-by-weight");
    int bestScore = 1 << 20;
    for (size_t p = h.find("<h3 class=\"weight\">", bw == Str::npos ? 0 : bw); p != Str::npos; ) {
        size_t a = p + strlen("<h3 class=\"weight\">");
        int lb = atoi(h.c_str() + a);
        size_t next = h.find("<h3 class=\"weight\">", a), end = next == Str::npos ? h.find("</ul>", a) : next;
        if (end == Str::npos) end = h.size();
        float rg = 0, diff = -1, mid = 0;
        for (size_t q = h.find("class=\"heading\">", a); q != Str::npos && q < end; q = h.find("class=\"heading\">", q + 16)) {
            size_t qa = q + 16, qb = h.find("</span>", qa), va = h.find("class=\"value\">", qb), vb = va == Str::npos ? Str::npos : h.find("</span>", va);
            if (qb == Str::npos || va == Str::npos || vb == Str::npos || va > end) break;
            Str k = StrLower(text(h.substr(qa, qb - qa)));
            float v = (float)atof(text(h.substr(va + 14, vb - va - 14)).c_str());
            if (StrHas(k, "gyration") || k == "rg") rg = v;
            else if (StrHas(k, "int") || StrHas(k, "psa") || StrHas(k, "mass bias")) mid = v;
            else if (StrHas(k, "diff")) diff = v;
        }
        if (lb > 0 && rg >= 2.3f && rg <= 2.9f && diff >= 0 && diff <= 0.08f) {
            s.weights++;
            int score = 2 * abs(lb - 15) + (lb < 15);   // 15, then 16, then 14, ...
            if (score < bestScore) { bestScore = score; s.rg = rg; s.diff = diff; s.asym = mid > 0 && mid <= diff ? mid : 0; s.specLb = lb; }
        }
        p = next;
    }
    if (s.asym > 0) s.asymmetric = true;
    if (s.name.empty() && s.coverstock.empty()) { s.error = "that page doesn't look like one of Motiv's balls"; return false; }
    return true;
}

// Reads a fetched page (HTML or a Shopify .json) into s. False (with s.error) when it has no RG and differential.
inline bool BPParseBallPage(const Str &body, const Str &url, BPBallSpec &s) {
    s = BPBallSpec();
    s.url = url;
    size_t first = body.find_first_not_of(" \t\r\n");
    bool json = first != Str::npos && body[first] == '{';
    bool motiv = !json && (StrHas(StrLower(url), "motivbowling.com") || body.find("product-specifications-by-weight") != Str::npos);
    if (json ? !BPParseShopify(body, s) : motiv ? !BPParseMotiv(body, s) : !BPParseCommercebuild(body, s)) return false;
    if (s.asymmetric && s.asym <= 0) s.asym = 0.018f;   // the median of the game's asymmetric balls
    if (s.rg < 2.0f || s.diff <= 0) {   // not on the page (Columbia 300, Ebonite): the game's own, until you set them
        if (s.name.empty() || (s.coverstock.empty() && s.coverType.empty() && s.core.empty() && s.finish.empty())) {
            s.error = "that page doesn't list a ball's specs";
            return false;
        }
        s.rg = 2.53f; s.diff = 0.04f; s.asym = 0; s.rgAssumed = true;
    }
    if (s.name.empty()) s.name = "Imported ball";
    return true;
}

// ---- the mapping (fit_balls.py fit: 107 of the game's real balls)

// The friction table's column for a finish: polished -> 4000; otherwise the nearest of 500..4000 grit (log scale).
inline int BPGritColumn(float grit, bool polished) {
    if (polished || grit >= 4000) return 4;
    static const float cols[] = { 500, 1000, 2000, 3000, 4000 };
    int best = 0;
    for (int i = 1; i < 5; i++) if (fabsf(log2f(grit / cols[i])) < fabsf(log2f(grit / cols[best]))) best = i;
    return best;
}

inline float BPHalfStep(float v) { return fminf(10.f, fmaxf(1.f, roundf(v * 2.f) / 2.f)); }

// The finish as grit (the last step of "500, 1500 Siaair"; "4K" is 4000) and whether it's polished or a sheen.
inline void BPFinishTerms(const Str &finish, float &grit, bool &polished, bool &sheen) {
    Str f = StrLower(finish);
    polished = StrHas(f, "polish") || StrHas(f, "gloss") || StrHas(f, "power edge") || StrHas(f, "compound") || StrHas(f, "fast") || StrHas(f, "shine");
    sheen = StrHas(f, "sheen");
    grit = 0;
    for (size_t i = 0; i < f.size(); i++) {
        if (f[i] < '0' || f[i] > '9' || (i && f[i - 1] >= '0' && f[i - 1] <= '9')) continue;
        float n = (float)atof(f.c_str() + i);
        size_t j = i;
        while (j < f.size() && ((f[j] >= '0' && f[j] <= '9') || f[j] == '.')) j++;
        if (j < f.size() && f[j] == 'k') n *= 1000;
        if (n >= 100) grit = n;
    }
    if (grit <= 0) grit = 1500;   // a polish with no number (Reacta Gloss): what the fit's data mostly had
}

// Reactive, urethane or plastic: what the page's cover says (urethane, polyester or plastic, or reactive / resin /
// hybrid), else the ball's name (BallCovers.h: "Purple Pearl Urethane", "Polyester Beast", Storm's urethane lines).
inline int BPBallCoverOf(const BPBallSpec &s) {
    Str cover = " " + StrLower(s.coverType + " " + s.coverstock) + " ";
    for (char &c : cover) if (!isalnum((unsigned char)c)) c = ' ';
    Str name = " " + StrLower(s.name) + " ";
    for (char &c : name) if (!isalnum((unsigned char)c)) c = ' ';
    if (StrHas(cover, "ethane")) return BP_URETHANE;   // "Urethane", and Storm's "Tour-ethane" (Rubicon UC3)
    if (StrHas(cover, "polyester") || StrHas(cover, "plastic") || StrHas(cover, " poly ")) return BP_PLASTIC;
    if (StrHas(cover, "reactive") || StrHas(cover, "resin") || StrHas(cover, "hybrid")) return BP_REACTIVE;
    if (StrHas(name, "urethane")) return BP_URETHANE;                         // a cover of just "Pearl": the name decides
    if (StrHas(name, "polyester") || StrHas(name, "plastic")) return BP_PLASTIC;
    if (StrHas(cover, "solid") || StrHas(cover, "pearl")) return BP_REACTIVE;
    int how;
    return BPBallCover(s.name.c_str(), &how);
}

inline BPBallGame BPBallMap(const BPBallSpec &s) {
    BPBallGame g;
    Str cover = StrLower(s.coverType + " " + s.coverstock);
    int kind = BPBallCoverOf(s);
    bool ure = kind == BP_URETHANE, plastic = kind == BP_PLASTIC;
    bool pearl = !ure && StrHas(cover, "pearl");
    float grit; bool polished, sheen;
    BPFinishTerms(s.finish, grit, polished, sheen);
    g.hookRaw = -12.44f - 1.321f * ure + 6.145f * s.rg + 83.51f * s.diff + 88.25f * s.asym;
    g.lengthRaw = -17.49f + 0.7671f * pearl + 0.8053f * polished + 0.812f * sheen + 0.2357f * log2f(grit / 1000.f) + 9.266f * s.rg;
    if (plastic) { g.hookRaw = 1; g.lengthRaw = 10; }   // a spare ball goes straight: the game's Ice Storm, Hook 1, Length 10
    g.hook = BPHalfStep(g.hookRaw);
    g.length = BPHalfStep(g.lengthRaw);
    g.polishing = BPGritColumn(grit, polished);
    g.cover = kind;
    g.rgMin = s.rg;
    g.rgMax = s.rg + s.diff;
    g.rgInt = g.rgMax - s.asym;
    return g;
}

// RG and differential you type in (from the box or a review) for a ball: false for numbers no ball has (RG 2.3..2.9,
// differential 0..0.08). The ball is then no longer on the game's assumed 2.53 / 0.040.
inline bool BPBallSetRg(BPBallSpec &s, float rg, float diff) {
    if (!(rg >= 2.3f && rg <= 2.9f) || !(diff >= 0.f && diff <= 0.08f)) return false;
    s.rg = rg; s.diff = diff; s.rgAssumed = false; s.specLb = 0;
    if (s.asym > diff) s.asym = 0;
    return true;
}

// Whether to ask for the ball's 15 lb RG / differential: the page had none, or gave a light ball's (12 lb: a higher RG,
// which reads as more length and hook than the 15 lb ball has).
inline bool BPBallAskRg(const BPBallSpec &s) {
    return s.rgAssumed || (s.specLb > 0 && s.specLb < 14);
}

// Storm-family pages (Storm, Roto Grip, 900 Global) show one weight's RG / differential; the store's product search
// (what the page's weight carousel asks) has every weight's. Where to POST BPStormWeightsBody: "" for other pages.
inline Str BPStormWeightsUrl(const BPBallSpec &s) {
    if (s.variantItem.empty()) return Str();
    size_t p = s.url.find("://");
    if (p == Str::npos) return Str();
    size_t e = s.url.find('/', p + 3);
    return s.url.substr(0, e == Str::npos ? s.url.size() : e) + "/api/product_search";
}

// The product search's JSON body for the page's item (as the carousel sends it, first page).
inline Str BPStormWeightsBody(const BPBallSpec &s) {
    Json j = Json::Obj(), wh = Json::Arr(), items = Json::Arr();
    wh.push(Json::Str_("STORM"));
    items.push(Json::Str_(s.variantItem));
    j.set("warehouseCodes", wh); j.set("itemCodes", items); j.set("page", 0.0); j.set("size", 20.0);
    return j.Dump();
}

// The product search's reply: the 15 lb ball's RG / differential (else the nearest weight, heavier first) and its PSA
// (Storm's intermediate differential) replace the page's. False, with s unchanged, when the reply has none.
inline bool BPStormWeightsApply(BPBallSpec &s, const Str &reply) {
    bool okp = false;
    Json j = Json::Parse(reply, &okp);
    if (!okp) return false;
    int bestLb = 0, bestScore = 1 << 20;
    float rg = 0, diff = 0, psa = 0;
    for (const Json &c : j["pages"]["content"].items())
        for (const Json &v : c["product"]["variations"]["products"].items()) {
            int lb = 0;
            for (const Json &k : v["combinations"].items()) if (k["name"].str() == "Weight") lb = atoi(k["value"].str().c_str());
            float r = 0, d = -1, a = 0;
            for (const Json &f : v["product"]["customFieldValues"].items()) {
                Str id = f["fieldId"].str(), val = f["values"][0].str();
                if (val.empty()) continue;
                if (id == "BCA8") r = (float)atof(val.c_str());
                else if (id == "BCA9") d = (float)atof(val.c_str());
                else if (id == "BCA10") a = (float)atof(val.c_str());
            }
            if (lb <= 0 || !(r >= 2.3f && r <= 2.9f) || !(d >= 0.f && d <= 0.08f)) continue;
            int score = 2 * abs(lb - 15) + (lb < 15);   // 15, then 16, then 14, ...
            if (score < bestScore) { bestScore = score; bestLb = lb; rg = r; diff = d; psa = a; }
        }
    if (!bestLb) return false;
    s.rg = rg; s.diff = diff; s.specLb = bestLb; s.rgAssumed = false;
    if (psa > 0 && psa <= diff) { s.asym = psa; s.asymmetric = true; }
    else if (s.asym > diff) s.asym = 0;
    return true;
}

// How shiny the ball is, 0..1, from its finish: the game's 3D ball draws with Legacy Reflective/Diffuse (material
// cmyk_2_cubemaped, _ReflectColor 0.25), whose reflection is multiplied by the texture's alpha. The game's own sheets
// have no alpha (PVRTC RGB), so every store ball reflects fully, whatever its real finish. A polished custom ball gets 1
// (the same); a sanded one keeps most of it (2.0.1: 1.8.2's matte 0.18 to 0.55 looked dead next to the game's balls,
// seen on a device with Lucid, a 4000 Abralon pearl): rougher less, finer more, a pearl's mica a little more again.
// VERIFIED_NOTES.md 11c.
inline float BPBallShine(const BPBallSpec &s) {
    Str c = StrLower(s.coverType + " " + s.coverstock);
    int kind = BPBallCoverOf(s);
    bool pearl = kind != BP_URETHANE && StrHas(c, "pearl");
    if (s.finish.empty())   // no finish on the page: by the cover (or the name: Black Pearl Urethane)
        return kind == BP_URETHANE ? 0.5f : kind == BP_PLASTIC ? 0.95f : pearl ? 0.92f : StrHas(c, "hybrid") ? 0.8f : 0.72f;
    float grit;
    bool polished, sheen;
    BPFinishTerms(s.finish, grit, polished, sheen);
    if (polished) return 1.f;
    if (sheen) return 0.93f;
    // 360 grit 0.38 ... 500 0.45, 1000 0.55, 2000 0.65, 3000 0.71, 4000 0.75, 5000+ 0.8 (log scale), a pearl +0.12
    float v = 0.55f + 0.10f * log2f(fmaxf(grit, 300.f) / 1000.f);
    v = fminf(0.8f, fmaxf(0.35f, v)) + (pearl ? 0.12f : 0.f);
    if (kind == BP_URETHANE) v -= 0.05f;   // urethane's softer, duller cover
    return fminf(0.95f, v);
}

// How smooth the ball's surface is, 0..1: 0 a 500-grit sanding (or rougher), 1 polished, by grit on a log scale
// (1000: 0.3, 2000: 0.6, 4000: 0.9); a sheen 0.95. The realistic oil model's grip and pick-up follow it (ow::ParamsFor).
inline float BPBallSmooth(const BPBallSpec &s) {
    if (s.finish.empty()) return 0.5f;
    float grit;
    bool polished, sheen;
    BPFinishTerms(s.finish, grit, polished, sheen);
    if (polished) return 1.f;
    if (sheen) return 0.95f;
    return fminf(0.9f, fmaxf(0.f, log2f(fmaxf(grit, 1.f) / 500.f) * 0.3f));
}

// ---- balls the game already has (refused: the player might not have them unlocked)

// A ball's name reduced for matching: lower case, letters and digits only, "!Q" as "iq", a Roman numeral word as a
// number (Phaze II = Phaze 2), the brand and "bowling ball" left out, the store's Cyrillic "С" as c.
inline Str BPBallMatchKey(const Str &name) {
    Str s;
    for (size_t i = 0; i < name.size(); i++) {   // Cyrillic С / с (the store has "Lane Сracker", "Nuclear Сell")
        unsigned char c = name[i];
        if ((c == 0xD0 && i + 1 < name.size() && (unsigned char)name[i + 1] == 0xA1) ||
            (c == 0xD1 && i + 1 < name.size() && (unsigned char)name[i + 1] == 0x81)) { s += 'c'; i++; continue; }
        s += (char)tolower(c);
    }
    std::vector<Str> words;
    Str w;
    for (size_t i = 0; i <= s.size(); i++) {
        char c = i < s.size() ? s[i] : ' ';
        if (c == '!' && i + 1 < s.size() && s[i + 1] == 'q') { w += 'i'; continue; }
        if (isalnum((unsigned char)c) || c == '.' || c == '-' || c == '\'') { if (isalnum((unsigned char)c)) w += c; continue; }
        if (!w.empty()) words.push_back(w);
        w.clear();
    }
    static const char *const roman[] = { "ii", "iii", "iv", "v", "vi" }, *const arabic[] = { "2", "3", "4", "5", "6" };
    Str key;
    for (size_t i = 0; i < words.size(); i++) {
        Str x = words[i];
        if (i == 0 && x == "storm") continue;
        if (i + 1 < words.size() && x == "roto" && words[i + 1] == "grip") { i++; continue; }
        if (i + 1 < words.size() && x == "900" && words[i + 1] == "global") { i++; continue; }
        if (i + 1 < words.size() && x == "bowling" && words[i + 1] == "ball") { i++; continue; }
        for (int r = 0; r < 5; r++) if (i > 0 && x == roman[r]) x = arabic[r];
        key += x;
    }
    return key;
}

// The store's name of the ball the page is about when the game has it (else ""). The game's real balls are Storm's
// and Roto Grip's (and 900 Global's, the same company), so only those makers' balls are compared. A colour version
// can be named in the store by its colours' first letters (Roto Grip "Hustle Black/Red/Yellow" = "Hustle B/R/Y",
// Storm "Tropical Surge Pink/Purple" = "Tropical Surge PP").
inline Str BPBallInGame(const BPBallSpec &s, const std::vector<Str> &store) {
    Str b, u = s.url;
    for (char c : s.brand) if (isalnum((unsigned char)c)) b += (char)tolower((unsigned char)c);
    for (char &c : u) c = (char)tolower((unsigned char)c);
    bool maker = b == "storm" || b == "rotogrip" || b == "900global" ||
                 StrHas(u, "stormbowling.com") || StrHas(u, "rotogrip.com") || StrHas(u, "900global.com");
    if (!maker || s.name.empty()) return Str();
    std::vector<Str> keys = { BPBallMatchKey(s.name) };
    // the series and the first letters of the words after it (split at spaces, / and -)
    std::vector<Str> words;
    Str w;
    for (size_t i = 0; i <= s.name.size(); i++) {
        char c = i < s.name.size() ? s.name[i] : ' ';
        if (c == ' ' || c == '/' || c == '-') { if (!w.empty()) words.push_back(w); w.clear(); } else w += c;
    }
    for (size_t k = 1; k + 1 < words.size(); k++) {
        Str series, initials;
        for (size_t i = 0; i < k; i++) series += words[i] + " ";
        for (size_t i = k; i < words.size(); i++) initials += words[i][0];
        if (initials.size() >= 2) keys.push_back(BPBallMatchKey(series + initials));
    }
    for (const Str &n : store) {
        Str nk = BPBallMatchKey(n);
        if (nk.empty()) continue;
        for (const Str &k : keys) if (k == nk) return n;
    }
    return Str();
}

// A new library ball's id (1..999): never one handed out before while ids are left (the game and BowlingPlus remember
// a ball by its id: its name, the oil on it, its spot on the approach), so the saved next number and above the
// highest in use; after 999 the lowest free one. used: the ids in the library; next: the saved next number (0: none).
// 0 if every id is taken.
inline int BPNextBallId(const std::vector<int> &used, int next) {
    int hi = 0;
    for (int u : used) hi = std::max(hi, u);
    auto taken = [&](int id) { for (int u : used) if (u == id) return true; return false; };
    for (int id = std::max(std::max(next, hi + 1), 1); id <= 999; id++) if (!taken(id)) return id;
    for (int id = 1; id <= 999; id++) if (!taken(id)) return id;
    return 0;
}

// ---- finding a ball without a browser: the built-in list (src/BallCatalog.h, from tools/dev/balls/ball_list.csv)

struct BPFoundBall { Str brand, name, url; bool turntable = false, checked = false, exact = false; };   // exact: the search is its name
struct BPCatalogBrand { Str name; int count = 0, turntables = 0; };

// A listed ball's page link.
inline Str BPCatalogUrl(const BPCatalogBall &b) { return Str(kBPCatPrefixes[b.prefix]) + b.tail; }

// The brands in the list (Storm first, as the list has them), with how many balls and how many with a 360 view.
inline std::vector<BPCatalogBrand> BPCatalogBrands() {
    std::vector<BPCatalogBrand> out(kBPCatBrandCount);
    for (int i = 0; i < kBPCatBrandCount; i++) out[i].name = kBPCatBrands[i];
    for (int i = 0; i < kBPCatalogCount; i++) { out[kBPCatalog[i].brand].count++; out[kBPCatalog[i].brand].turntables += kBPCatalog[i].flags & 1; }
    return out;
}

// The balls of a brand ("" = every brand) whose name matches the search ("" = all), best first: the name itself, then
// names starting with it, then names holding it (the brand may be part of the search: "storm concept"); checked
// (ready-made) and 360-view balls before others. "!Q" or "iq", "Phaze II" or "2", case and spaces don't matter.
inline std::vector<BPFoundBall> BPCatalogFind(const Str &brand, const Str &query, size_t max = 2000) {
    Str q = BPBallMatchKey(query);
    struct Hit { int score, order; };
    std::vector<Hit> hits;
    for (int i = 0; i < kBPCatalogCount; i++) {
        const BPCatalogBall &b = kBPCatalog[i];
        if (!brand.empty() && brand != kBPCatBrands[b.brand]) continue;
        int score = 0;
        if (!q.empty()) {
            Str nk = BPBallMatchKey(b.name), bk;
            for (const char *c = kBPCatBrands[b.brand]; *c; c++) if (isalnum((unsigned char)*c)) bk += (char)tolower((unsigned char)*c);
            if (nk == q || bk + nk == q) score = 0;
            else if (nk.compare(0, q.size(), q) == 0) score = 1;
            else if (nk.find(q) != Str::npos) score = 2;
            else if ((bk + nk).find(q) != Str::npos) score = 3;
            else continue;
        }
        score = score * 4 + ((b.flags & 2) ? 0 : 2) + ((b.flags & 1) ? 0 : 1);
        hits.push_back({ score, i });
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.score < b.score; });
    std::vector<BPFoundBall> out;
    for (const Hit &h : hits) {
        if (out.size() >= max) break;
        const BPCatalogBall &b = kBPCatalog[h.order];
        BPFoundBall f;
        f.brand = kBPCatBrands[b.brand]; f.name = b.name; f.url = BPCatalogUrl(b);
        f.turntable = b.flags & 1; f.checked = (b.flags & 2) != 0; f.exact = !q.empty() && h.score < 4;
        out.push_back(f);
    }
    return out;
}

// ---- saved form (balls.json): the spec sheet; the game numbers are mapped again on load

inline Json BPBallSpecJson(const BPBallSpec &s) {
    Json j = Json::Obj();
    j.set("url", s.url); j.set("brand", s.brand); j.set("name", s.name); j.set("sku", s.sku);
    j.set("coverstock", s.coverstock); j.set("coverType", s.coverType); j.set("finish", s.finish); j.set("core", s.core);
    j.set("durometer", s.durometer); j.set("flare", s.flare); j.set("lane", s.lane); j.set("reaction", s.reaction);
    j.set("color", s.color); j.set("image", s.image); j.set("spinBase", s.spinBase);
    j.set("rg", s.rg); j.set("diff", s.diff); j.set("asym", s.asym); j.set("asymmetric", Json::Bool_(s.asymmetric));
    if (s.rgAssumed) j.set("rgAssumed", Json::Bool_(true));
    if (s.specLb) j.set("specLb", s.specLb);
    if (s.clear) j.set("clear", Json::Bool_(true));
    if (s.pinKnown) {
        Json p = Json::Arr();
        for (int i = 0; i < 3; i++) p.push(Json::Num_(s.pin[i]));
        j.set("pin", p);
    }
    return j;
}

inline BPBallSpec BPBallSpecFrom(const Json &j) {
    BPBallSpec s;
    s.url = j["url"].str(); s.brand = j["brand"].str(); s.name = j["name"].str(); s.sku = j["sku"].str();
    s.coverstock = j["coverstock"].str(); s.coverType = j["coverType"].str(); s.finish = j["finish"].str(); s.core = j["core"].str();
    s.durometer = j["durometer"].str(); s.flare = j["flare"].str(); s.lane = j["lane"].str(); s.reaction = j["reaction"].str();
    s.color = j["color"].str(); s.image = j["image"].str(); s.spinBase = j["spinBase"].str();
    s.rg = j["rg"].f(); s.diff = j["diff"].f(); s.asym = j["asym"].f(); s.asymmetric = j["asymmetric"].truthy();
    s.rgAssumed = j["rgAssumed"].truthy();
    s.specLb = (int)j["specLb"].f();
    s.clear = j["clear"].truthy();
    if (j["pin"].items().size() == 3) {
        float p[3], l = 0;
        for (int i = 0; i < 3; i++) { p[i] = j["pin"].items()[i].f(); l += p[i] * p[i]; }
        if (l > 0.25f) { s.pinKnown = true; l = sqrtf(l); for (int i = 0; i < 3; i++) s.pin[i] = p[i] / l; }
    }
    return s;
}
