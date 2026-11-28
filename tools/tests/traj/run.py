#!/usr/bin/env python3
"""Trajectory line and replay notch: runs tools/tests/traj/checks.cpp against src/Trajectory.h: the line's colors,
opacity, fade and width; how far the replay's top bar moves for a notch or Dynamic Island (none on an iPhone 8).
Usage (from the repo root):  python3 tools/tests/traj/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'trajcheck')
if subprocess.run(['g++', '-std=c++17', '-Wall', '-I' + os.path.join(ROOT, 'src'), os.path.join(here, 'checks.cpp'), '-o', exe]).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
