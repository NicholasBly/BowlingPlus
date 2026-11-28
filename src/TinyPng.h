// A tiny PNG writer (plain C++, shared by iOS, Android and tools/tests/png): RGBA, 8 bits, no compression (zlib
// "stored" blocks), so the game's own ImageConversion.LoadImage can turn a picture BowlingPlus draws (the oil rings
// on the ball) into a texture without any other API.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <vector>

inline uint32_t BPPngCrc(const uint8_t *p, size_t n, uint32_t c = 0xFFFFFFFFu) {
    static uint32_t t[256];
    static bool made = false;
    if (!made) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t k = i;
            for (int j = 0; j < 8; j++) k = (k & 1) ? 0xEDB88320u ^ (k >> 1) : k >> 1;
            t[i] = k;
        }
        made = true;
    }
    for (size_t i = 0; i < n; i++) c = t[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c;
}

inline void BPPngBe32(std::vector<uint8_t> &o, uint32_t v) {
    o.push_back((uint8_t)(v >> 24)); o.push_back((uint8_t)(v >> 16)); o.push_back((uint8_t)(v >> 8)); o.push_back((uint8_t)v);
}

inline void BPPngChunk(std::vector<uint8_t> &o, const char *type, const std::vector<uint8_t> &data) {
    BPPngBe32(o, (uint32_t)data.size());
    size_t at = o.size();
    o.insert(o.end(), type, type + 4);
    o.insert(o.end(), data.begin(), data.end());
    BPPngBe32(o, BPPngCrc(&o[at], o.size() - at) ^ 0xFFFFFFFFu);
}

// rgba: w * h * 4 bytes, the top row first.
inline std::vector<uint8_t> BPPngRGBA(const uint8_t *rgba, int w, int h) {
    std::vector<uint8_t> o = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    std::vector<uint8_t> ihdr;
    BPPngBe32(ihdr, (uint32_t)w); BPPngBe32(ihdr, (uint32_t)h);
    ihdr.push_back(8); ihdr.push_back(6); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);   // 8-bit RGBA
    BPPngChunk(o, "IHDR", ihdr);
    std::vector<uint8_t> raw;                                  // each row: filter 0, then its pixels
    raw.reserve((size_t)h * (w * 4 + 1));
    for (int y = 0; y < h; y++) {
        raw.push_back(0);
        raw.insert(raw.end(), rgba + (size_t)y * w * 4, rgba + (size_t)(y + 1) * w * 4);
    }
    std::vector<uint8_t> z = { 0x78, 0x01 };                   // zlib, stored blocks of at most 65535 bytes
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw.size(); i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    size_t pos = 0;
    do {
        size_t n = raw.size() - pos < 65535 ? raw.size() - pos : 65535;
        bool last = pos + n == raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back((uint8_t)(n & 0xFF)); z.push_back((uint8_t)(n >> 8));
        z.push_back((uint8_t)(~n & 0xFF)); z.push_back((uint8_t)((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    } while (pos < raw.size());
    BPPngBe32(z, (b << 16) | a);
    BPPngChunk(o, "IDAT", z);
    BPPngChunk(o, "IEND", std::vector<uint8_t>());
    return o;
}
