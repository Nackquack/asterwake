#!/usr/bin/env python3
"""Summarize per-pixel-shader GPU times from 'by pixel shader' lines in a
DM_VK_GPUPROF_SPLIT=1 log (last occurrence of each key). Optionally filter keys.
usage: parse_pixel_keys.py LOG [KEY ...]"""
import re, sys, statistics
log = sys.argv[1]; want = set(sys.argv[2:])
d = {}
for ln in open(log, errors='ignore'):
    if 'by pixel shader' not in ln: continue
    for k, x, over, allms in re.findall(r'([0-9a-f]{16}) x(\d+) ([\d.]+)/([\d.]+)ms', ln):
        if want and k not in want: continue
        d[k] = (int(x), float(over), float(allms))
print(f"{'key':18s} {'draws':>5s} {'ms/draw':>9s} {'total ms':>9s}")
for k, (x, over, allms) in sorted(d.items(), key=lambda kv: -kv[1][2]):
    print(f"{k:18s} {x:5d} {(over/x if x else 0):9.4f} {allms:9.2f}")
