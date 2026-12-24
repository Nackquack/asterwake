#!/usr/bin/env python3
"""Quick look at a game run log: RED lines grouped, GPU stats, capture blocks,
present-latency and hang lines.
usage: summarize_log.py LOG"""
import re, sys, collections, statistics
p = sys.argv[1]
lines = open(p, errors='ignore').read().splitlines()
print('lines', len(lines))
red = collections.Counter(re.sub(r'^.*\[RED\]\s*', '', l)[:120] for l in lines if '[RED]' in l)
print('RED lines', sum(red.values()))
for k, v in red.most_common(8): print(' ', v, k)
for key in ('received GPU hang', 'completion timeline wait', 'present latency', 'ctl: stats'):
    hits = [l for l in lines if key in l]
    if hits: print(key + ':', hits[-1][:220])
caps = [float(m.group(1)) for l in lines for m in [re.search(r'ctl: capture frame .*GPU ([0-9.]+) ms', l)] if m]
if caps:
    s = sorted(caps)
    print(f'capture frames n={len(s)} mean={statistics.mean(s):.1f} p50={statistics.median(s):.1f} p90={s[int(len(s)*.9)]:.1f} max={s[-1]:.1f}')
