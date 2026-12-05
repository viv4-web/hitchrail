#!/usr/bin/env python3
"""Diff two Hitchrail globals dumps (BEFORE and AFTER the stable unlock).

usage: globals_diff.py before.txt after.txt [--small] [--max N]
Prints the globals whose value differs. --small keeps only the ones that look like a flag or counter on both sides (value <= 0xFF),
which is where a "stables open" switch is most likely. Slots that move every frame (time, positions) show up too: dump twice in the
SAME save a minute apart and pass that pair as --noise to drop them.
"""
import argparse


def load(path):
    d = {}
    with open(path) as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            i, v = line.split()
            d[int(i)] = int(v, 16)
    return d


ap = argparse.ArgumentParser()
ap.add_argument("before")
ap.add_argument("after")
ap.add_argument("--small", action="store_true")
ap.add_argument("--max", type=int, default=400)
ap.add_argument("--noise", nargs=2, metavar=("A", "B"), help="two dumps of the same save, taken apart; their differences are ignored")
a = ap.parse_args()
b0, b1 = load(a.before), load(a.after)
noisy = set()
if a.noise:
    n0, n1 = load(a.noise[0]), load(a.noise[1])
    noisy = {i for i in set(n0) | set(n1) if n0.get(i, 0) != n1.get(i, 0)}
rows = []
for i in sorted(set(b0) | set(b1)):
    x, y = b0.get(i, 0), b1.get(i, 0)
    if x == y or i in noisy:
        continue
    if a.small and not (x <= 0xFF and y <= 0xFF):
        continue
    rows.append((i, x, y))
print(f"{len(rows)} differing globals (noise ignored: {len(noisy)})")
for i, x, y in rows[: a.max]:
    print(f"{i:8d}  {x:#x} -> {y:#x}")
