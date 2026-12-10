// ballkit: the custom ball import's own C++ (src/BallImport.h, src/BallTexture.h) on a computer, for the ball texture
// pipeline (tools/dev/balls/fetch_ball.py, .github/workflows/balls.yml; how to use it: docs/BALL_LIBRARY.md).
// Pictures come in as .rgba files (fetch_ball.py writes them): "BPRGBA01", width and height (uint32, little endian),
// then the pixels (RGBA, rows top to bottom).
//
//   ballkit fetchurl LINK            the address the phone fetches for a product link (a Shopify product: its .json)
//   ballkit parse URL PAGEFILE       the page read the way the phone reads it (JSON: specs, game numbers, photo, frames)
//   ballkit build DIR [opts]         DIR/photo.rgba and DIR/frame_NN.rgba (any present) into what the phone would make:
//                                    sheet.png (the game's 512 sheet), icon.png, views.png (the ball from 8 sides, the
//                                    top and the bottom), check.png (each 5th frame next to the sheet seen the same
//                                    way); prints JSON (how it was made, the frames' mismatch against the sheet)
//   ballkit fit DIR                  how the turntable's camera sits: each frame warped onto the next through the
//                                    sphere for a range of camera heights and turns a frame; the best fits first
//
// Build: g++ -std=c++17 -O2 -Isrc src/Platform.cpp tools/dev/balls/ballkit.cpp -o ballkit
#include "BallImport.h"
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

static int Build(const std::string &dir) {
    BPImage photo;
    bool havePhoto = ReadRgba(dir + "/photo.rgba", photo);
    int count = 0;
    std::vector<std::pair<int, BPImage>> raw = Frames(dir, count);
    BPBallTurntable T;
    for (auto &f : raw) BPTurntableAdd(T, f.second, f.first, count);
    bool turn = count > 0 && (int)T.frames.size() >= count * 9 / 10;   // as BFBallBuild
    BPBallLook look;
    bool lookOk = havePhoto && BPBallLookFrom(photo, look);
    if (!turn && !lookOk) { printf("{\"ok\": false, \"error\": \"no turntable and the ball wasn't found in the photo\"}\n"); return 1; }
    BPImage sheet = turn ? BPBallSheetFromTurntable(T, kFront, kUp, false) : BPBallSheet(look, kFront, kUp, false);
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

    // check: each 5th frame (light evened, as the sheet was made from) next to the sheet seen from that frame's side,
    // and how far apart they are (mean of |difference| on the middle of the ball, 0..255)
    double errSum = 0;
    int errN = 0;
    Str perFrame;
    if (turn) {
        int cs = T.n;
        int shown = 0;
        for (int i = 0; i < (int)T.frames.size(); i += 5) shown++;
        BPImage check = Canvas(cs * 2, cs * shown);
        int row = 0;
        for (int i = 0; i < (int)T.frames.size(); i++) {
            float a = T.angles[i], c = cosf(a), s = sinf(a), fwd[3];
            for (int q = 0; q < 3; q++) fwd[q] = c * kFront[q] + s * rt[q];
            BPImage v = View(sheet, fwd, kUp, cs, false);
            const BPImage &f = T.frames[i];
            double e = 0;
            int m = 0;
            for (int y = 0; y < cs; y++)
                for (int x = 0; x < cs; x++) {
                    float dx = (x + 0.5f) / cs * 2 - 1, dy = (y + 0.5f) / cs * 2 - 1;
                    if (dx * dx + dy * dy > 0.6f) continue;   // the middle of the ball (the rim squeezes everything)
                    for (int k = 0; k < 3; k++) e += abs((int)f.at(x, y)[k] - (int)v.at(x, y)[k]);
                    m += 3;
                }
            e /= std::max(m, 1);
            errSum += e; errN++;
            perFrame += Fmt("%s%.1f", perFrame.empty() ? "" : ", ", e);
            if (i % 5 == 0) {
                Paste(check, f, 0, row * cs);
                Paste(check, v, cs, row * cs);
                row++;
            }
        }
        WritePng(dir + "/check.png", check);
    }
    printf("{\"ok\": true, \"made_from\": \"%s\", \"frames\": %d, \"frames_used\": %d, \"solid\": %s, \"mismatch\": %.2f, \"mismatch_per_frame\": [%s]}\n",
           turn ? "turntable" : lookOk && look.solid ? "photo (one colour)" : "photo (pattern)", count, (int)T.frames.size(),
           !turn && look.solid ? "true" : "false", errN ? errSum / errN : -1.0, perFrame.c_str());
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

static double PairError(const BPImage &fi, const BPImage &fj, float elev, float ang, float scale) {
    int n = fi.w;
    float A[3] = { 0, cosf(elev), -sinf(elev) };
    double e = 0;
    int m = 0;
    for (int y = 2; y < n; y += 3)
        for (int x = 2; x < n; x += 3) {
            float px = ((x + 0.5f) / n * 2 - 1) / scale, py = (1 - (y + 0.5f) / n * 2) / scale, rr = px * px + py * py;
            if (rr > 0.8f) continue;
            float P[3] = { px, py, sqrtf(1 - rr) }, Q[3];
            Rot(A, ang, P, Q);
            if (Q[2] < 0.45f) continue;
            float s[4];
            BPSample(fj, (Q[0] * scale + 1) * 0.5f * n, (1 - Q[1] * scale) * 0.5f * n, s);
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
    for (float scale = 0.94f; scale <= 1.0601f; scale += 0.02f)
        for (float ed = -20; ed <= 20.01f; ed += 2.5f)
            for (float sd = -nominal * 1.2f; sd <= nominal * 1.2f + 0.01f; sd += nominal * 0.05f) {
                if (fabsf(sd) < nominal * 0.5f) continue;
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
    if (cmd == "parse" && argc == 4) {
        BPBallSpec s;
        bool ok = BPParseBallPage(ReadText(argv[3]), argv[2], s);
        Json j = BPBallSpecJson(s);
        BPBallGame g = BPBallMap(s);
        j.set("ok", Json::Bool_(ok));
        j.set("error", s.error);
        j.set("hook", g.hook); j.set("length", g.length); j.set("power", g.power); j.set("polishing", g.polishing);
        j.set("cover", BPCoverName(g.cover));
        printf("%s\n", j.Dump().c_str());
        return ok ? 0 : 1;
    }
    if (cmd == "build" && argc == 3) return Build(argv[2]);
    if (cmd == "fit" && argc == 3) return Fit(argv[2]);
    fprintf(stderr, "usage: ballkit fetchurl LINK | parse URL PAGEFILE | build DIR | fit DIR\n");
    return 2;
}
