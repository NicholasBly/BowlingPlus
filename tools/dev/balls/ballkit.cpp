// ballkit: the custom ball import's own C++ (src/BallImport.h, src/BallTexture.h) on a computer, for the ball texture
// pipeline (tools/dev/balls/fetch_ball.py, .github/workflows/balls.yml; how to use it: docs/BALL_LIBRARY.md).
// Pictures come in as .rgba files (fetch_ball.py writes them): "BPRGBA01", width and height (uint32, little endian),
// then the pixels (RGBA, rows top to bottom).
//
//   ballkit fetchurl LINK            the address the phone fetches for a product link (a Shopify product: its .json)
//   ballkit parse URL PAGEFILE       the page read the way the phone reads it (JSON: specs, game numbers, photo, frames)
//   ballkit lines PAGEFILE           a Shopify product's description as the parser sees it, line by line
//   ballkit ingame BRAND NAME [URL]  the game's store name for that ball if the game has it (the phone refuses it), else
//                                    nothing (exit 1)
//   ballkit views URL                a ready-made ball's own photos (any link: Venom Shock's front and back), as JSON
//   ballkit readymade URL            a ready-made ball that carries its own numbers (src/BallReadyMade.h), as the phone
//                                    reads it: the parse's JSON, plus views (its photos of its sides: url and where the
//                                    ball is); exit 1 for any other link
//   ballkit build DIR                DIR/photo.rgba and DIR/frame_NN.rgba (any present) into what the phone would make
//                                    (with DIR/views.json and view_NN.rgba: a ready-made ball's sides, stitched):
//                                    sheet.png (the game's 512 sheet), icon.png, views.png (the ball from 8 sides, the
//                                    top and the bottom), camera.png (each 5th frame next to the sheet seen through
//                                    the turntable's fitted camera: the marks should sit in the same places; a clear
//                                    ball (spec.json's clear): clear.png, its shell and core as the menu draws it); prints
//                                    JSON (how it was made, the camera, how far apart the frames still are with it)
//   ballkit fit DIR                  research: the turntable's turn a frame, camera distance and height fitted by
//                                    warping each frame onto the next through the sphere (how 12 degrees, 5 radii
//                                    and the perspective were found)
//
// Build: g++ -std=c++17 -O2 -Isrc src/Platform.cpp tools/dev/balls/ballkit.cpp -o ballkit
#include "BallClear.h"
#include "BallImport.h"
#include "BallReadyMade.h"
#include "BallStoreNames.h"
#include "BallTexture.h"
#include "TinyPng.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>

static bool ReadRgba(const std::string &path, BPImage &im) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[8];
    uint32_t wh[2];
    bool ok = fread(magic, 1, 8, f) == 8 && !memcmp(magic, "BPRGBA01", 8) && fread(wh, 4, 2, f) == 2 &&
              wh[0] > 0 && wh[1] > 0 && wh[0] <= 8192 && wh[1] <= 8192;
    if (ok) { im.make((int)wh[0], (int)wh[1]); ok = fread(im.px.data(), 1, im.px.size(), f) == im.px.size(); }
    fclose(f);
    return ok;
}

static bool WritePng(const std::string &path, const BPImage &im) {
    std::vector<uint8_t> png = BPPngRGBA(im.px.data(), im.w, im.h);
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(png.data(), 1, png.size(), f) == png.size();
    fclose(f);
    return ok;
}

static std::string ReadText(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return "";
    std::string s;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}

// a picture pasted into a bigger one at (x0, y0), over a dark grey background
static void Paste(BPImage &dst, const BPImage &src, int x0, int y0) {
    for (int y = 0; y < src.h; y++)
        for (int x = 0; x < src.w; x++) {
            int X = x0 + x, Y = y0 + y;
            if (X < 0 || Y < 0 || X >= dst.w || Y >= dst.h) continue;
            const uint8_t *s = src.at(x, y);
            uint8_t *d = dst.at(X, Y);
            float a = s[3] / 255.f;
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)(s[k] * a + d[k] * (1 - a));
            d[3] = 255;
        }
}

static BPImage Canvas(int w, int h) {
    BPImage c;
    c.make(w, h);
    for (size_t i = 0; i < c.px.size(); i += 4) { c.px[i] = c.px[i + 1] = c.px[i + 2] = 40; c.px[i + 3] = 255; }
    return c;
}

static BPImage View(const BPImage &sheet, const float fwd[3], const float up[3], int size, bool lit) {
    BPImage v;
    v.make(size, size);
    BPBallRenderView(sheet.px.data(), sheet.w, fwd, up, size * 0.5f, lit, v.px.data(), size, size);
    return v;
}

static const float kFront[3] = { 0, 0, -1 }, kUp[3] = { 0, 1, 0 };   // as CustomBalls.inc's kCbFront / kCbUp

// The turntable's frames that came (index, picture) and how many there are in all (DIR/frames.txt, else the run of
// frame_NN.rgba from 0).
static std::vector<std::pair<int, BPImage>> Frames(const std::string &dir, int &count) {
    std::string t = ReadText((dir + "/frames.txt").c_str());
    count = t.empty() ? 0 : atoi(t.c_str());
    std::vector<std::pair<int, BPImage>> out;
    for (int i = 0; i < (count ? count : 100); i++) {
        char nm[32];
        snprintf(nm, sizeof nm, "/frame_%02d.rgba", i);
        BPImage f;
        if (ReadRgba(dir + nm, f)) out.push_back({ i, f });
        else if (!count) break;
    }
    if (!count) count = (int)out.size();
    return out;
}

// A ready-made ball's sides (DIR/views.json: the readymade command's views; DIR/view_NN.rgba: the photos that came).
static std::vector<BPBallView> Views(const std::string &dir, int &came) {
    std::vector<BPBallView> out;
    came = 0;
    std::string t = ReadText((dir + "/views.json").c_str());
    if (t.empty()) return out;
    bool ok = false;
    Json j = Json::Parse(t, &ok);
    for (const Json &e : j.items()) {
        BPBallView v;
        v.cx = e["cx"].f(); v.cy = e["cy"].f(); v.r = e["r"].f(); v.yaw = e["yaw"].f(); v.pitch = e["pitch"].f(); v.roll = e["roll"].f();
        if (e["dist"].f() > 1.5f) v.dist = e["dist"].f();
        for (const Json &m : e["erase"].items()) v.erase.push_back({ m[0].f(), m[1].f(), m[2].f() });
        char nm[32];
        snprintf(nm, sizeof nm, "/view_%02d.rgba", (int)out.size());
        if (ReadRgba(dir + nm, v.photo)) came++;
        out.push_back(v);
    }
    return out;
}

static int Build(const std::string &dir) {
    BPImage photo;
    bool havePhoto = ReadRgba(dir + "/photo.rgba", photo);
    int viewsCame = 0;
    std::vector<BPBallView> sides = Views(dir, viewsCame);
    bool fromViews = viewsCame >= 2;   // as BFBallBuild
    int count = 0;
    std::vector<std::pair<int, BPImage>> raw = Frames(dir, count);
    BPBallTurntable T;
    for (auto &f : raw) BPTurntableAdd(T, f.second, f.first, count);
    bool turn = !fromViews && count > 0 && (int)T.frames.size() >= count * 9 / 10;   // as BFBallBuild
    float fitErr = turn ? BPTurntableFit(T) : -1;
    BPBallLook look;
    std::string sjp = ReadText((dir + "/spec.json").c_str());
    bool okjp = false;
    bool pattern = !sjp.empty() && BPReadyMadePattern(Json::Parse(sjp, &okjp)["url"].str());
    bool frontBack = pattern && BPBallLookFrontBack(sides, look);   // as BFBallBuild: Venom Shock's front and back
    if (frontBack) { fromViews = false; turn = false; }
    bool lookOk = frontBack || (havePhoto && BPBallLookFrom(photo, look));
    if (lookOk && !frontBack && look.solid && pattern) BPBallLookFaint(photo, look);   // as BFBallBuild: its faint pattern kept
    if (!turn && !lookOk && !fromViews) { printf("{\"ok\": false, \"error\": \"no turntable and the ball wasn't found in the photo\"}\n"); return 1; }
    BPImage sheet = fromViews ? BPBallSheetFromViews(sides, kFront, kUp, false)
                  : turn ? BPBallSheetFromTurntable(T, kFront, kUp, false) : BPBallSheet(look, kFront, kUp, false);
    BPBallSpec spec;
    {   // the shine from the finish, as BFBallBuild does (spec.json from fetch_ball.py: the page as read); a clear ball's
        // shell instead (its alpha the opacity)
        std::string sj = ReadText((dir + "/spec.json").c_str());
        if (!sj.empty()) {
            bool okj = false;
            spec = BPBallSpecFrom(Json::Parse(sj, &okj));
            if (spec.clear) {   // as BFBallBuild: straight from the photo when there is one
                BPImage direct = havePhoto ? BPClearSheetFromPhoto(photo, BPClearLookFor(spec)) : BPImage();
                if (direct.w) sheet = direct;
                else BPClearShell(sheet, BPClearLookFor(spec));
            }
            else BPSheetSetShine(sheet, BPBallShine(spec));
        }
    }
    WritePng(dir + "/sheet.png", sheet);
    if (havePhoto) WritePng(dir + "/icon.png", BPBallIcon(photo));

    // views: 8 turns round the up axis (lit, as the menu draws it), then the top and the bottom
    const int vs = 256;
    BPImage views = Canvas(vs * 5, vs * 2);
    float rt[3] = { kUp[1] * kFront[2] - kUp[2] * kFront[1], kUp[2] * kFront[0] - kUp[0] * kFront[2], kUp[0] * kFront[1] - kUp[1] * kFront[0] };
    for (int k = 0; k < 8; k++) {
        float a = 6.2831853f * k / 8, c = cosf(a), s = sinf(a), fwd[3];
        for (int q = 0; q < 3; q++) fwd[q] = c * kFront[q] + s * rt[q];
        Paste(views, View(sheet, fwd, kUp, vs, true), (k % 4) * vs, (k / 4) * vs);
    }
    float top[3] = { kUp[0], kUp[1], kUp[2] }, bot[3] = { -kUp[0], -kUp[1], -kUp[2] }, toFront[3] = { -kFront[0], -kFront[1], -kFront[2] };
    Paste(views, View(sheet, top, toFront, vs, true), 4 * vs, 0);        // from above, the front at the bottom of the picture
    Paste(views, View(sheet, bot, kFront, vs, true), 4 * vs, vs);        // from below
    WritePng(dir + "/views.png", views);
    if (spec.clear) {   // clear.png: a clear ball drilled as it starts (BPDrillDefaultFor), as the menu draws it: 8 turns
        // round the ball's up (the pin first), then the top and the bottom
        BPBallDrill d;
        BPDrillDefaultFor(d, spec);
        BPClearLook cl = BPClearLookFor(spec);
        BPImage cv = Canvas(vs * 5, vs * 2), one;
        one.make(vs, vs);
        const float bu[3] = { 0, 1, 0 }, bf[3] = { 0, 0, 1 }, br[3] = { 1, 0, 0 };
        auto shot = [&](const float f[3], const float u[3], int x, int y) {
            BPClearDrillRender(sheet.px.data(), sheet.w, &d, d, f, u, vs * 0.46f, cl, one.px.data(), vs, vs);
            Paste(cv, one, x, y);
        };
        for (int k = 0; k < 8; k++) {
            float a = 6.2831853f * k / 8, c = cosf(a), s = sinf(a), f[3];
            for (int q = 0; q < 3; q++) f[q] = c * bf[q] + s * br[q];
            shot(f, bu, (k % 4) * vs, (k / 4) * vs);
        }
        const float t[3] = { 0, 1, 0 }, b[3] = { 0, -1, 0 }, nb[3] = { 0, 0, -1 };
        shot(t, nb, 4 * vs, 0);
        shot(b, bf, 4 * vs, vs);
        WritePng(dir + "/clear.png", cv);
    }

    // camera.png: each 5th frame as photographed next to the sheet seen through the turntable's own camera (close,
    // a little above) at that frame's turn: the marks should sit in the same places
    if (turn) {
        int cs = T.n, shown = 0;
        for (int i = 0; i < (int)T.frames.size(); i += 5) shown++;
        BPImage cam = Canvas(cs * 2, cs * shown);
        int row = 0;
        for (int i = 0; i < (int)T.frames.size(); i += 5) {
            BPImage v;
            v.make(cs, cs);
            for (int y = 0; y < cs; y++)
                for (int x = 0; x < cs; x++) {
                    float u = ((x + 0.5f) / cs * 2 - 1) / T.cam.scale, vv = (1 - (y + 0.5f) / cs * 2) / T.cam.scale, lonw, lat, cv;
                    uint8_t *p = v.at(x, y);
                    if (!BPTurntablePlace(T.cam, u, vv, lonw, lat, cv)) continue;
                    float lon = lonw + T.angles[i], cl = cosf(lat);
                    float f0 = cl * cosf(lon), r0 = cl * sinf(lon), u0 = sinf(lat), d[3], su, sv, t[4];
                    for (int q = 0; q < 3; q++) d[q] = f0 * kFront[q] + r0 * rt[q] + u0 * kUp[q];
                    BPBallUVAt(d, su, sv);
                    BPSampleRaw(sheet.px.data(), sheet.w, su * sheet.w, (1 - sv) * sheet.w, t);
                    for (int q = 0; q < 3; q++) p[q] = (uint8_t)t[q];
                    p[3] = 255;
                }
            Paste(cam, T.frames[i], 0, row * cs);
            Paste(cam, v, cs, row * cs);
            row++;
        }
        WritePng(dir + "/camera.png", cam);
    }

    printf("{\"ok\": true, \"made_from\": \"%s\", \"views\": %d, \"frames\": %d, \"frames_used\": %d, \"solid\": %s, \"camera\": {\"dist\": %.2f, \"height_deg\": %.1f, \"scale\": %.3f, \"frames_apart\": %.2f}}\n",
           fromViews ? "photos of its sides" : frontBack ? "photos of its front and back (pattern)" : turn ? "turntable" : lookOk && look.solid ? "photo (one colour)" : "photo (pattern)",
           fromViews || frontBack ? viewsCame : 0, count, (int)T.frames.size(),
           !turn && look.solid ? "true" : "false", T.cam.dist, T.cam.elev * 57.29578f, T.cam.scale, fitErr);
    return 0;
}

// ---- fit: frame i warped onto frame i+gap through the sphere, for camera height e and a turn of step a frame.
// A point at (x, y) on frame i (unit disc, y up) is on the sphere at P = (x, y, z) (z toward the camera). The ball
// turns about its own axis, which the camera (e above the ball's equator) sees tipped: A = (0, cos e, -sin e) in the
// camera's terms. Frame j shows that point at R(A, (j - i) step) P; where it faces the camera there, the two frames
// should agree.
static void Rot(const float A[3], float ang, const float p[3], float o[3]) {
    float c = cosf(ang), s = sinf(ang), d = A[0] * p[0] + A[1] * p[1] + A[2] * p[2];
    float cr[3] = { A[1] * p[2] - A[2] * p[1], A[2] * p[0] - A[0] * p[2], A[0] * p[1] - A[1] * p[0] };
    for (int k = 0; k < 3; k++) o[k] = p[k] * c + cr[k] * s + A[k] * d * (1 - c);
}

// A point of the picture (u, v: -1..1 across the ball's outline, v up) onto the unit sphere, the camera dist ball radii
// from its centre (0: far away), and back. False off the ball.
static bool ToSphere(float u, float v, float dist, float P[3]) {
    if (dist <= 0) { float rr = u * u + v * v; if (rr >= 1) return false; P[0] = u; P[1] = v; P[2] = sqrtf(1 - rr); return true; }
    float k = 1.f / sqrtf(dist * dist - 1), dx = u * k, dy = v * k, dz = -1;   // the ray from (0, 0, dist)
    float a = dx * dx + dy * dy + dz * dz, b = 2 * dist * dz, c = dist * dist - 1, disc = b * b - 4 * a * c;
    if (disc < 0) return false;
    float t = (-b - sqrtf(disc)) / (2 * a);
    P[0] = dx * t; P[1] = dy * t; P[2] = dist + dz * t;
    return true;
}
static bool ToPicture(const float P[3], float dist, float &u, float &v) {
    if (dist <= 0) { u = P[0]; v = P[1]; return P[2] > 0; }
    if (P[2] <= 1.f / dist) return false;
    float k = sqrtf(dist * dist - 1) / (dist - P[2]);
    u = P[0] * k; v = P[1] * k;
    return true;
}

static double PairError(const BPImage &fi, const BPImage &fj, float elev, float ang, float scale, float dist = 0) {
    int n = fi.w;
    float A[3] = { 0, cosf(elev), -sinf(elev) };
    double e = 0;
    int m = 0;
    for (int y = 2; y < n; y += 3)
        for (int x = 2; x < n; x += 3) {
            float px = ((x + 0.5f) / n * 2 - 1) / scale, py = (1 - (y + 0.5f) / n * 2) / scale;
            if (px * px + py * py > 0.8f) continue;
            float P[3], Q[3], qu, qv;
            if (!ToSphere(px, py, dist, P)) continue;
            Rot(A, ang, P, Q);
            if (!ToPicture(Q, dist, qu, qv) || qu * qu + qv * qv > 0.8f) continue;
            float s[4];
            BPSample(fj, (qu * scale + 1) * 0.5f * n, (1 - qv * scale) * 0.5f * n, s);
            const uint8_t *a = fi.at(x, y);
            for (int k = 0; k < 3; k++) e += fabsf(a[k] - s[k]);
            m += 3;
        }
    return m ? e / m : 1e9;
}

static int Fit(const std::string &dir) {
    int m = 0;
    std::vector<std::pair<int, BPImage>> raw = Frames(dir, m);
    std::vector<BPImage> fr(m);
    for (auto &f : raw) {
        std::vector<uint8_t> inside;
        if (!BPBallDiscEven(f.second, 200, fr[f.first], inside)) { printf("frame %d: no ball\n", f.first); return 1; }
    }
    if ((int)raw.size() < 4 || (int)raw.size() < m) { printf("need all the frames (frame_NN.rgba)\n"); return 1; }
    struct R { double err; float elev, step, scale; };
    std::vector<R> res;
    const int gap = 2;
    float nominal = 360.f / m;
    // the turn first (height 0, scale 1) over a wide range both ways, then height and scale round the best turns
    std::vector<R> coarse;
    for (float sd = -nominal * 2.5f; sd <= nominal * 2.5f + 0.01f; sd += nominal * 0.025f) {
        if (fabsf(sd) < nominal * 0.3f) continue;
        double e = 0;
        int k = 0;
        for (int i = 0; i + gap < m; i += 3) { e += PairError(fr[i], fr[i + gap], 0, gap * sd * 0.0174533f, 1); k++; }
        coarse.push_back({ e / k, 0, sd, 1 });
    }
    std::sort(coarse.begin(), coarse.end(), [](const R &a, const R &b) { return a.err < b.err; });
    printf("turn alone (height 0): best %+.2f deg (err %.2f), next %+.2f (%.2f), %+.2f (%.2f)\n", coarse[0].step, coarse[0].err,
           coarse[1].step, coarse[1].err, coarse[2].step, coarse[2].err);
    // the camera's distance (ball radii): a close camera makes the middle of the ball move faster than a far one
    printf("camera distance (height 2.5, scale 1): ");
    for (float dist : { 0.f, 20.f, 10.f, 7.f, 5.f, 4.f, 3.f, 2.5f }) {
        float bs = 0;
        double be = 1e9;
        for (float sd = -nominal * 1.6f; sd <= -nominal * 0.6f; sd += nominal * 0.01f) {
            double e = 0;
            int k = 0;
            for (int i = 0; i + gap < m; i += 3) { e += PairError(fr[i], fr[i + gap], 2.5f * 0.0174533f, gap * sd * 0.0174533f, 1, dist); k++; }
            if (e / k < be) { be = e / k; bs = sd; }
        }
        printf("%s%g: turn %+.2f err %.2f", dist == 0 ? "" : " | ", dist, bs, be);
    }
    printf("\n");
    float best = coarse[0].step;
    for (float scale = 0.96f; scale <= 1.0401f; scale += 0.02f)
        for (float ed = -10; ed <= 20.01f; ed += 2.5f)
            for (float sd = best - nominal * 0.1f; sd <= best + nominal * 0.1f + 0.001f; sd += nominal * 0.01f) {
                double e = 0;
                int k = 0;
                for (int i = 0; i + gap < m; i += 3) { e += PairError(fr[i], fr[i + gap], ed * 0.0174533f, gap * sd * 0.0174533f, scale); k++; }
                res.push_back({ e / k, ed, sd, scale });
            }
    std::sort(res.begin(), res.end(), [](const R &a, const R &b) { return a.err < b.err; });
    printf("%d frames (nominal %.1f deg a frame). Best fits (mean |difference| of frame i warped onto frame i+%d):\n", m, nominal, gap);
    for (int i = 0; i < 15 && i < (int)res.size(); i++)
        printf("  err %6.2f  camera height %+5.1f deg  turn %+6.2f deg a frame  disc scale %.2f\n", res[i].err, res[i].elev, res[i].step, res[i].scale);
    // and what the import assumes now: height 0, +nominal, scale 1
    double e = 0;
    int k = 0;
    for (int i = 0; i + gap < m; i += 3) { e += PairError(fr[i], fr[i + gap], 0, gap * nominal * 0.0174533f, 1); k++; }
    printf("  (height 0, turn +%.1f, scale 1: err %.2f; turn -%.1f: ", nominal, e / k, nominal);
    e = 0; k = 0;
    for (int i = 0; i + gap < m; i += 3) { e += PairError(fr[i], fr[i + gap], 0, -gap * nominal * 0.0174533f, 1); k++; }
    printf("err %.2f)\n", e / k);
    return 0;
}

int main(int argc, char **argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "fetchurl" && argc == 3) { printf("%s\n", BPBallFetchUrl(argv[2]).c_str()); return 0; }
    if (cmd == "parse" && (argc == 4 || argc == 5)) {   // parse URL PAGE [WEIGHTS]: WEIGHTS, the store's product search reply
        BPBallSpec s;
        bool ok = BPParseBallPage(ReadText(argv[3]), argv[2], s);
        bool weights = ok && argc == 5 && BPStormWeightsApply(s, ReadText(argv[4]));
        Json j = BPBallSpecJson(s);
        if (ok && !BPStormWeightsUrl(s).empty()) { j.set("weightsUrl", BPStormWeightsUrl(s)); j.set("weightsBody", BPStormWeightsBody(s)); }
        j.set("weightsUsed", Json::Bool_(weights));
        BPBallGame g = BPBallMap(s);
        j.set("ok", Json::Bool_(ok));
        j.set("error", s.error);
        j.set("hook", g.hook); j.set("length", g.length); j.set("power", g.power); j.set("polishing", g.polishing);
        j.set("hookRaw", g.hookRaw); j.set("lengthRaw", g.lengthRaw);
        j.set("cover", BPCoverName(g.cover));
        printf("%s\n", j.Dump().c_str());
        return ok ? 0 : 1;
    }
    if (cmd == "lines" && argc == 3) {   // a Shopify product's description as the parser sees it, line by line
        bool okj = false;
        Json j = Json::Parse(ReadText(argv[2]), &okj);
        const Json &p = j["product"].isObj() ? j["product"] : j;
        for (const Str &l : BPHtmlLines(okj ? p["body_html"].str() : ReadText(argv[2]))) printf("%s\n", l.c_str());
        return 0;
    }
    if (cmd == "ingame" && (argc == 4 || argc == 5)) {
        BPBallSpec b;
        b.brand = argv[2]; b.name = argv[3]; if (argc == 5) b.url = argv[4];
        Str m = BPBallInGame(b, BPStoreBallNames());
        if (!m.empty()) printf("%s\n", m.c_str());
        return m.empty() ? 1 : 0;
    }
    if (cmd == "views" && argc == 3) {   // a ready-made ball's own photos for any link (its page read or not): as the readymade command's "views"
        std::vector<BPBallView> vs;
        Json fj = Json::Obj();
        if (!BPReadyMadeViewsInto(argv[2], fj, vs)) { printf("[]\n"); return 0; }
        Json a = Json::Arr();
        for (size_t i = 0; i < vs.size(); i++) {
            Json v = Json::Obj();
            v.set("url", fj["frameUrls"].items()[i].str()); v.set("cx", vs[i].cx); v.set("cy", vs[i].cy); v.set("r", vs[i].r);
            v.set("yaw", vs[i].yaw); v.set("pitch", vs[i].pitch); v.set("roll", vs[i].roll); v.set("dist", vs[i].dist);
            a.push(v);
        }
        printf("%s\n", a.Dump().c_str());
        return 0;
    }
    if (cmd == "readymade" && argc == 3) {   // a ready-made ball with its own numbers: the parse's JSON and its photos
        const BPReadyMade *r = BPReadyMadeFor(argv[2]);
        BPBallSpec s;
        if (!r || !BPReadyMadeSpec(*r, s)) return 1;
        std::vector<Str> urls;
        std::vector<BPBallView> vs = BPReadyMadeViews(*r, urls);
        Json j = BPBallSpecJson(s);
        BPBallGame g = BPBallMap(s);
        j.set("ok", Json::Bool_(true));
        j.set("error", "");
        j.set("hook", g.hook); j.set("length", g.length); j.set("power", g.power); j.set("polishing", g.polishing);
        j.set("hookRaw", g.hookRaw); j.set("lengthRaw", g.lengthRaw);
        j.set("cover", BPCoverName(g.cover));
        Json a = Json::Arr();
        for (size_t i = 0; i < vs.size(); i++) {
            Json v = Json::Obj();
            v.set("url", urls[i]); v.set("cx", vs[i].cx); v.set("cy", vs[i].cy); v.set("r", vs[i].r);
            v.set("yaw", vs[i].yaw); v.set("pitch", vs[i].pitch); v.set("roll", vs[i].roll); v.set("dist", vs[i].dist);
            Json er = Json::Arr();
            for (auto &e : vs[i].erase) { Json m = Json::Arr(); m.push(Json::Num_(e[0])); m.push(Json::Num_(e[1])); m.push(Json::Num_(e[2])); er.push(m); }
            v.set("erase", er);
            a.push(v);
        }
        j.set("views", a);
        printf("%s\n", j.Dump().c_str());
        return 0;
    }
    if (cmd == "build" && argc == 3) return Build(argv[2]);
    if (cmd == "fit" && argc == 3) return Fit(argv[2]);
    fprintf(stderr, "usage: ballkit fetchurl LINK | parse URL PAGEFILE | ingame BRAND NAME [URL] | build DIR | fit DIR\n");
    return 2;
}
