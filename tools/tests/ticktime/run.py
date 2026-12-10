#!/usr/bin/env python3
"""Tick time: runs tools/tests/ticktime/checks.cpp against src/TickTime.h: the average and slowest frame
of BowlingPlus's own per-frame work, per window of frames.
Usage (from the repo root):  python3 tools/tests/ticktime/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'ttcheck')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
