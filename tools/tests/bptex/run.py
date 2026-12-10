#!/usr/bin/env python3
"""The drawn Match Up BP skin (src/shared/BPTexture.inc, the last resort when the game has no real one): builds the
live MatchUpBPTexturePNG, decodes its PNG with Python's own zlib and checks the picture: 512 x 512, opaque, in the
icon's colours (black to deep navy to silver), the two halves the same (the game's ball sheets are two halves).
Usage (from the repo root):  python3 tools/tests/bptex/run.py [path/to/BPTexture.inc]"""
import os, struct, subprocess, sys, tempfile, zlib
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
inc = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(ROOT, 'src', 'shared', 'BPTexture.inc')
tmp = tempfile.mkdtemp()
cpp, exe, png = os.path.join(tmp, 'bptex.cpp'), os.path.join(tmp, 'bptex'), os.path.join(tmp, 'bp.png')
open(cpp, 'w').write('#include <math.h>\n#include <stdlib.h>\n#include <stdio.h>\n#include "%s"\n'
                     'int main(int, char **argv) { std::vector<uint8_t> p = MatchUpBPTexturePNG(512);\n'
                     '  FILE *f = fopen(argv[1], "wb"); fwrite(p.data(), 1, p.size(), f); fclose(f); return p.empty(); }\n' % inc)
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-I' + os.path.join(ROOT, 'src'), cpp, '-o', exe]).returncode:
    sys.exit('compile failed')
if subprocess.run([exe, png]).returncode:
    sys.exit('no picture')
checks = bad = 0
def check(ok, what):
    global checks, bad
    checks += 1; bad += 0 if ok else 1
    print(('  ok   ' if ok else '  FAIL ') + what)
data = open(png, 'rb').read()
pos, idat, crcs = 8, b'', True
while pos < len(data):
    n, = struct.unpack('>I', data[pos:pos + 4]); t = data[pos + 4:pos + 8]; body = data[pos + 8:pos + 8 + n]
    crcs &= zlib.crc32(t + body) & 0xffffffff == struct.unpack('>I', data[pos + 8 + n:pos + 12 + n])[0]
    idat += body if t == b'IDAT' else b''
    pos += 12 + n
w, h, depth, ctype = struct.unpack('>IIBB', data[16:26])
check(data[:8] == b'\x89PNG\r\n\x1a\n' and crcs and (w, h, depth, ctype) == (512, 512, 8, 6), 'a 512 x 512 RGBA PNG (signature, every CRC)')
raw = zlib.decompress(idat)
rows = [raw[y * (w * 4 + 1) + 1:(y + 1) * (w * 4 + 1)] for y in range(h)]
px = [r[x * 4:x * 4 + 4] for r in rows for x in range(w)]
check(all(p[3] == 255 for p in px), 'every pixel opaque')
check(all(6 <= p[0] <= 152 and 7 <= p[1] <= 164 and 11 <= p[2] <= 186 for p in px), "every pixel in the icon's colours (black .. silver)")
check(all(r[:w * 2] == r[w * 2:] for r in rows), 'the two halves are the same picture (the ball sheet layout)')
navy = sum(1 for p in px if p[2] > 50 and p[0] < 40) / len(px)
silver = sum(1 for p in px if p[0] > 100) / len(px)
check(navy > 0.05 and silver > 0.001, 'a swirl: navy bands and silver highlights both show (navy %.0f%%, silver %.1f%%)' % (navy * 100, silver * 100))
print('Match Up BP skin: %d/%d passed' % (checks - bad, checks))
sys.exit(1 if bad else 0)
