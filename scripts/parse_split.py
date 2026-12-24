#!/usr/bin/env python3
"""Compare per-pass-shape GPU times between two anchored DM_VK_GPUPROF_SPLIT=1 logs.
usage: parse_split.py A.log B.log
Columns: steps, draws, ms above floor and ms/draw (above floor / steps)."""
import re, sys
def shapes(p):
    last = {}
    for ln in open(p, errors='ignore'):
        m = re.search(r'gpu prof split:\s+shape (.+?): (\d+) steps, (\d+) draws, ([\d.]+) ms, floor ([\d.]+) ms a step, ([\d.]+) ms above it', ln)
        if m: last[m.group(1)] = (int(m.group(2)), int(m.group(3)), float(m.group(4)), float(m.group(5)), float(m.group(6)))
    return last
a, b = shapes(sys.argv[1]), shapes(sys.argv[2])
ks = sorted(set(a) | set(b), key=lambda k: -(a.get(k, (0,0,0,0,0))[4] + b.get(k, (0,0,0,0,0))[4]))
print(f"{'shape':46s} {'A steps':>8s} {'B steps':>8s} {'A ms':>7s} {'B ms':>7s} {'A/draw':>7s} {'B/draw':>7s}")
for k in ks:
    x = a.get(k, (0,0,0,0,0)); y = b.get(k, (0,0,0,0,0))
    if x[4] + y[4] < 0.3: continue
    ax = x[4] / x[1] if x[1] else 0; by = y[4] / y[1] if y[1] else 0
    print(f"{k:46s} {x[1]:8d} {y[1]:8d} {x[4]:7.2f} {y[4]:7.2f} {ax:7.4f} {by:7.4f}")
