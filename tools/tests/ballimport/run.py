#!/usr/bin/env python3
"""Custom ball import: runs tools/tests/ballimport/checks.cpp against src/BallImport.h (with src/Platform.cpp for its
JSON): Storm and Hammer pages read, the spec-to-game mapping against the fit in tools/dev/balls/fit_balls.py, and
src/BallCores.h (the store balls' real cores) against tools/dev/balls/real_balls.csv.
Usage (from the repo root):  python3 tools/tests/ballimport/run.py"""
import csv, os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, 'ballimportcheck')
cmd = ['g++', '-std=c++17', '-O0', '-Wall', '-Wno-unused-function', '-I' + os.path.join(ROOT, 'src'),
       os.path.join(ROOT, 'src/Platform.cpp'), os.path.join(here, 'checks.cpp'), '-o', exe]
if subprocess.run(cmd).returncode:
    sys.exit('compile failed')
rc = subprocess.run([exe]).returncode
rc = subprocess.run([sys.executable, os.path.join(ROOT, 'tools/dev/balls/make_cores.py'), '--check']).returncode or rc
rc = subprocess.run([sys.executable, os.path.join(ROOT, 'tools/dev/balls/make_store_names.py'), '--check']).returncode or rc
rc = subprocess.run([sys.executable, os.path.join(ROOT, 'tools/dev/balls/make_catalog.py'), '--check']).returncode or rc
try: os.remove(exe)
except OSError: pass
sys.exit(rc)
