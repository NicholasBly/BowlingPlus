#!/usr/bin/env python3
"""The pin sound engine (src/PinAudio.h): builds checks.cpp and runs its checks; with `--render DIR` it also writes the
sample files (a strike in every sound pack, a light 10-pin hit) as WAVs into DIR.
Usage (from the repo root):  python3 tools/tests/pinaudio/run.py [--render DIR]"""
import os, subprocess, sys, tempfile
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
exe = os.path.join(tempfile.mkdtemp(), 'pinaudio')
src = os.path.join(ROOT, 'tools', 'tests', 'pinaudio', 'checks.cpp')
if subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-Wno-unused-function', '-I' + os.path.join(ROOT, 'src'), src, '-o', exe]).returncode:
    sys.exit('compile failed')
r = subprocess.run([exe]).returncode
if '--render' in sys.argv:
    d = sys.argv[sys.argv.index('--render') + 1]
    os.makedirs(d, exist_ok=True)
    subprocess.run([exe, 'render', d])
sys.exit(r)
