#!/usr/bin/python3
"""analyze.py DIR : movement summary of traces (time y z per frame)."""
import sys, os
d = sys.argv[1]
for name in ['walk', 'jump', 'hop', 'dash', 'dashhold', 'dashjump']:
    p = os.path.join(d, name + '.txt')
    if not os.path.exists(p):
        continue
    rows = [list(map(float, l.split())) for l in open(p) if l.strip()]
    t0 = rows[0][0]
    t = [r[0] - t0 for r in rows]; y = [r[2] for r in rows]; z = [r[3] for r in rows]
    start = next((i for i in range(1, len(y)) if abs(y[i] - y[0]) > 0.5 or abs(z[i] - z[0]) > 0.5), None)
    if start is None:
        print(name, 'no movement'); continue
    ground = z[0]
    end = max(i for i in range(len(y)) if abs(y[i] - y[i - 1]) > 0.5 or abs(z[i] - z[i - 1]) > 0.5)
    apex = max(z) - ground
    air = [i for i in range(start, len(z)) if z[i] > ground + 1]
    airtime = (t[air[-1]] - t[air[0]]) if air else 0
    speeds = [abs(y[i + 1] - y[i]) / (t[i + 1] - t[i]) for i in range(start, end) if t[i + 1] > t[i]]
    peak = max(speeds) if speeds else 0
    steady = sorted(speeds)[len(speeds) // 2] if speeds else 0
    print(f'{name:9s} dist {abs(y[end] - y[start - 1]):7.1f}  moving {t[end] - t[start - 1]:.3f}s  '
          f'median v {steady:6.0f}  peak v {peak:6.0f}  apex {apex:6.1f}  airtime {airtime:.3f}s  fps {len(t) / t[-1]:.0f}')
