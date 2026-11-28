#!/usr/bin/env python3
"""Settings store: builds the live Android settings code (android/native/Engine.cpp + Platform.cpp) with
src/BPConfigStore.h and runs tools/tests/config/checks.cpp against real temporary folders: first launch, a broken
file, a missing file, a file that exists but can't be read, a save before the load, every key round-tripped.
Usage (from the repo root):  python3 tools/tests/config/run.py"""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'configcheck')
cmd = ['g++', '-std=c++17', '-O0', '-g', '-Wall', '-Wno-unused-function', '-Wno-unused-variable', '-Wno-unused-result',
       '-I' + os.path.join(ROOT, 'tools/dev/stubs'), '-I' + os.path.join(ROOT, 'android/native'), '-I' + os.path.join(ROOT, 'src'),
       os.path.join(ROOT, 'android/native/Engine.cpp'), os.path.join(ROOT, 'android/native/Platform.cpp'),
       os.path.join(here, 'checks.cpp'), '-o', exe, '-lpthread']
if subprocess.run(cmd).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
