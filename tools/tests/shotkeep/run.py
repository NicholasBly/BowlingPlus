#!/usr/bin/env python3
"""Keep board and camera stays put: runs tools/tests/shotkeep/checks.cpp against src/ShotKeep.h: the board you
started from comes back after the walk-up drift and the game's own placement; the camera freezes from release to the
next ball in your hand; your own dragging wins; a throw that never ends frees the camera.
Usage (from the repo root):  python3 tools/tests/shotkeep/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'shotkeepcheck')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
