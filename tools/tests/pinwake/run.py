#!/usr/bin/env python3
"""Which pins are kept awake for soft hits (src/PinWake.h, the live code): see checks.cpp.
Usage (from the repo root):  python3 tools/tests/pinwake/run.py"""
import os, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(tempfile.mkdtemp(), 'pinwake')
subprocess.run(['g++', '-std=c++17', '-O1', '-Wall', os.path.join(here, 'checks.cpp'), '-o', exe], check=True)
sys.exit(subprocess.run([exe]).returncode)
