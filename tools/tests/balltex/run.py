#!/usr/bin/env python3
"""Custom ball import: runs tools/tests/balltex/checks.cpp against src/BallTexture.h (drawn photos: the ball found,
the light evened, the logo found once, one colour against a pattern, the sheet's layout) and src/BallDrill.h (the
design turned under the game's grip, the layout).
Usage (from the repo root):  python3 tools/tests/balltex/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'balltexcheck')
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(ROOT, 'src/Platform.cpp'),   # (BallDrill.h: BallImport.h's helpers)
                   os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
