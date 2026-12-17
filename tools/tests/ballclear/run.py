#!/usr/bin/env python3
"""A clear ball: runs tools/tests/ballclear/checks.cpp against src/BallClear.h (the core's mesh, the shell's sheet,
what a look through the ball meets, the menu's picture), the spec's clear flag and pin, and the ready-made Crystal Bomb.
Usage (from the repo root):  python3 tools/tests/ballclear/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'clearcheck')
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(ROOT, 'src/Platform.cpp'),
                   os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
