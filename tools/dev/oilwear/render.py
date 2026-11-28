#!/usr/bin/env python3
"""Draws the realistic-oil model's lane after 0-4 games (10 throws each) for reactive, urethane and plastic, the way
TV draws colored oil: the foul line at the bottom, the pins at the top, the track drying into the ball's curve.
Usage (from the repo root):  python3 tools/dev/oilwear/render.py OUT.png"""
import os, subprocess, sys, tempfile
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
out = sys.argv[1] if len(sys.argv) > 1 else 'oilwear.png'
tmp = tempfile.mkdtemp()
exe = os.path.join(tmp, 'oil')
subprocess.run(['g++', '-std=c++17', '-O2', '-I' + os.path.join(ROOT, 'src'), os.path.join(ROOT, 'tools/tests/oil/checks.cpp'), '-o', exe], check=True)
subprocess.run([exe, '--dump', tmp], check=True)
covers = ['reactive', 'urethane', 'plastic']
fig, axes = plt.subplots(3, 5, figsize=(10, 13), sharey=True)
for i, c in enumerate(covers):
    for g in range(5):
        a = np.loadtxt(os.path.join(tmp, f'{c}_{g}.csv'), delimiter=',')      # rows x boards
        ax = axes[i][g]
        ax.imshow(a, origin='lower', aspect='auto', cmap='magma', vmin=0, vmax=42, extent=[0.5, 39.5, 0, 60])
        ax.set_title(f'{c}\nafter {g} game{"s" if g != 1 else ""}' if g else f'{c}\nfresh', fontsize=9)
        ax.set_xticks([5, 20, 35]); ax.tick_params(labelsize=7)
        if g == 0: ax.set_ylabel('feet from the foul line', fontsize=8)
fig.suptitle('BowlingPlus realistic oil (model): 17 mph, 350 rpm, the same line +-1.5 boards\nbright = more oil', fontsize=11)
fig.tight_layout()
fig.savefig(out, dpi=110)
print('wrote', out)
