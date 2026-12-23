#!/usr/bin/env python3
"""The model's pins against USBC's real ones on Bowlscore (BowlingPlus 2.0.4). Run it in this folder.
Real pins: usbc_2020_control.csv (strikes per entry angle, the table in USBC's string pinsetter reports of 2020 and 2021)
and usbc_2020_by_spot.csv (read off the chart in USBC's "Historical Hardness/Footprint" report, December 2023: the same
shots by offset at 0, 2, 4, 6 and 8 degrees; the readings average to the table within 0.1 points at every angle).
Model: usbc_model_2.0.4.csv, from  pinlab usbc scene.txt <setups>  (PINLAB_SHOTS=16; then PINLAB_SEED=500077, 24)."""
import csv, math
from collections import defaultdict
real = {int(r['angle_deg']): int(r['strikes']) / int(r['shots']) for r in csv.DictReader(open('usbc_2020_control.csv'))}
spot = {(int(r['angle_deg']), float(r['offset_in'])): float(r['strike_pct']) / 100 for r in csv.DictReader(open('usbc_2020_by_spot.csv'))}
model = defaultdict(dict)
for r in csv.DictReader(open('usbc_model_2.0.4.csv')):
    model[r['cfg']][(int(r['angle_deg']), float(r['offset_in']))] = (int(r['shots']), int(r['strikes']))
single = {r['cfg']: r for r in csv.DictReader(open('usbc_model_2.0.4_single_pins.csv'))}
rows = []
for cfg, m in model.items():
    ang = {a: sum(s for (b, _), (n, s) in m.items() if b == a) / sum(n for (b, _), (n, s) in m.items() if b == a) for a in real}
    n = sum(v[0] for v in m.values()); tot = sum(ang.values()) / len(ang)
    by_angle = math.sqrt(sum((ang[a] - real[a]) ** 2 for a in real) / len(real))
    s2 = 0                                         # per spot, with both sides' shot-to-shot luck taken out
    for k, q in spot.items():
        c, s = m[k]; p = s / c
        s2 += (p - q) ** 2 - p * (1 - p) / (c - 1) - q * (1 - q) / 119
    r = single[cfg]; leaves = sorted(((int(r['pin%d' % i]) / int(r['shots']), i) for i in range(1, 11)), reverse=True)[:3]
    rows.append((math.sqrt(max(0, s2 / len(spot))), cfg, n, tot, 1.96 * math.sqrt(tot * (1 - tot) / n), by_angle, leaves))
print('| Setup | Shots | Strikes | Off by, per spot | Off by, per angle | Single pins left most |')
print('|---|---|---|---|---|---|')
print('| Real pins (USBC) | 30360 | %.1f %% | | | |' % (100 * sum(real.values()) / len(real)))
for off, cfg, n, tot, ci, ba, lv in sorted(rows):
    print('| `%s` | %d | %.1f %% +-%.1f | %.0f points | %.0f points | %s |' % (cfg, n, 100 * tot, 100 * ci, 100 * off, 100 * ba, ', '.join('%d (%.1f %%)' % (i, 100 * p) for p, i in lv)))
