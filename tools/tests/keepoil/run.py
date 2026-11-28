#!/usr/bin/env python3
"""Don't re-oil, the game's oil push and the grip owner: runs the live decisions from android/native/Game.cpp
(KeepOilDecide, OwDispZero, OwGripWant, cut out between the "keep-oil decisions" markers): the worn lane is kept
shot after shot and across new games, a different pattern or Re-oil now puts fresh oil down, and leaving Practice or
switching it off always puts the clean oil back.
Usage (from the repo root):  python3 tools/tests/keepoil/run.py"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from common import read, region, build_and_run, ANDROID

here = os.path.dirname(os.path.abspath(__file__))
src = read(ANDROID)
text = ('#include <cstdio>\n' + region(src, '// ---- keep-oil decisions (begin)', '// ---- keep-oil decisions (end)') +
        read(os.path.join(here, 'checks.inc')))
sys.exit(build_and_run(text, 'keepoil', here))
