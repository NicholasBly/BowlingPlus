#!/usr/bin/env python3
"""Ball types: runs tools/tests/quickbar/checks.cpp against src/BallCovers.h: urethane and plastic lines by name,
Realistic oil, no bar when nothing can show, bits from a newer version ignored, the button names.
Usage (from the repo root):  python3 tools/tests/quickbar/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'qbcheck')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
