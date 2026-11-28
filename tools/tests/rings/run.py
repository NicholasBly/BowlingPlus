#!/usr/bin/env python3
"""Oil rings on the ball: runs tools/tests/rings/checks.cpp (the ring picture from src/OilWear.h, the PNG writer in
src/TinyPng.h), then decodes the PNG with Python's own zlib and checks every pixel and every chunk's CRC.
Usage (from the repo root):  python3 tools/tests/rings/run.py"""
import os, struct, subprocess, sys, tempfile, zlib
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
tmp = tempfile.mkdtemp()
exe, png = os.path.join(tmp, 'rings'), os.path.join(tmp, 'ring.png')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe, png]).returncode
data, rgba = open(png, 'rb').read(), open(png + '.rgba', 'rb').read()
ok = True
pos, chunks, idat = 8, [], b''
while pos < len(data):
    n, = struct.unpack('>I', data[pos:pos + 4]); t = data[pos + 4:pos + 8]; body = data[pos + 8:pos + 8 + n]
    crc, = struct.unpack('>I', data[pos + 8 + n:pos + 12 + n])
    if zlib.crc32(t + body) & 0xffffffff != crc: ok = False
    chunks.append(t); idat += body if t == b'IDAT' else b''
    pos += 12 + n
w, h, depth, ctype = struct.unpack('>IIBB', data[16:26])
raw = zlib.decompress(idat)
rows = [raw[y * (w * 4 + 1) + 1:(y + 1) * (w * 4 + 1)] for y in range(h)]
good = ok and chunks == [b'IHDR', b'IDAT', b'IEND'] and (w, h, depth, ctype) == (128, 64, 8, 6) and b''.join(rows) == rgba
print(('  ok   ' if good else '  FAIL ') + 'the PNG decodes with Python\'s zlib to exactly the picture (CRCs, size, every pixel)')
sys.exit(1 if rc or not good else 0)
