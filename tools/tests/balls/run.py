#!/usr/bin/env python3
"""Ball types: runs tools/tests/balls/checks.cpp against src/BallCovers.h: urethane and plastic lines by name,
the traps (UC2 is reactive, Icon is not Ice), unknown balls reactive by default.
Usage (from the repo root):  python3 tools/tests/balls/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'ballcheck')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
