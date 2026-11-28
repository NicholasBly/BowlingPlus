#!/usr/bin/env python3
"""Realistic oil: runs tools/tests/oil/checks.cpp against src/OilWear.h: whole games thrown at a fake house shot
(the track dries, the outside doesn't, oil is carried down), reactive vs urethane vs plastic, slow vs fast, low vs
high revs, oil conserved every frame, 10,000 rpm at 30 Hz, a ball in the air / gutter / off the lane wears nothing,
and the oily-ball grip.
Usage (from the repo root):  python3 tools/tests/oil/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'oilcheck')
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Wno-unused-parameter', '-I' + os.path.join(ROOT, 'src'),
                   os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
