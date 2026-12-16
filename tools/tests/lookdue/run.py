#!/usr/bin/env python3
"""Window looks: runs tools/tests/lookdue/checks.cpp against src/LookDue.h (when to search the scene for a game
window: soon after a tap, else every 5 s, whatever the caller's cadence).
Usage (from the repo root):  python3 tools/tests/lookdue/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'lookcheck')
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(ROOT, 'src/Platform.cpp'),
                   os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
