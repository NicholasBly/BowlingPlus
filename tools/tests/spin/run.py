#!/usr/bin/env python3
"""Typed RPM: runs tools/tests/spin/checks.cpp against src/SpinInput.h (the parser and label both menus use): rpm,
multipliers, decimal and thousands commas, garbage ignored, values clamped to BF_MIN_SPIN..BF_MAX_SPIN.
Usage (from the repo root):  python3 tools/tests/spin/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'spincheck')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
