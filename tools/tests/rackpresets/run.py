#!/usr/bin/env python3
"""Rack presets: runs tools/tests/rackpresets/checks.cpp against src/RackPresets.h (presets saved and read back, the
switch plan: which balls go on and off, customs, missing, over the slots; what goes back after Practice).
Usage (from the repo root):  python3 tools/tests/rackpresets/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'rackcheck')
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(ROOT, 'src/Platform.cpp'),
                   os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
