#!/usr/bin/env python3
"""The movements in a move.log of the modern build (docs/MODERN.md, M-25).

    build/movelog.py out/play/<name>/move.log

move.log (LITHTECH_MOVELOG) has one line for each frame: time, frame time,
x, y, z, speed, travel of the stick after the dead zone (-1: keys, 0: no
key and no stick), animation. This prints one line for each movement: the
start, the length, the travel of the stick or "keys", the frame rate, the distance in the second after the first
0.4 seconds (as a rate, if the movement is shorter), and the animations.
"""
import sys
from collections import Counter

rows = [line.split() for line in open(sys.argv[1])]
rows = [[float(v) for v in r[:7]] + [int(r[7])] for r in rows if len(r) == 8]

moves, cur = [], []
for r in rows:
    key = round(r[6], 2)
    if r[5] < 1.0 or key == 0:
        if cur:
            moves.append(cur)
        cur = []
        continue
    # a different travel of the stick is a different movement
    if cur and round(cur[-1][6], 2) != key:
        moves.append(cur)
        cur = []
    cur.append(r)
if cur:
    moves.append(cur)

print(" start  length  stick   fps   units/s   max   animations")
for m in moves:
    length = m[-1][0] - m[0][0]
    if length < 0.3:
        continue
    w = [r for r in m if 0.4 <= r[0] - m[0][0] <= 1.4]
    if len(w) < 2 or w[-1][0] - w[0][0] < 0.2:
        w = m
    dist = sum(((b[2] - a[2]) ** 2 + (b[4] - a[4]) ** 2) ** 0.5 for a, b in zip(w, w[1:]))
    t = w[-1][0] - w[0][0]
    anims = " ".join(f"{a}:{n}" for a, n in Counter(r[7] for r in m).most_common(4))
    stick = m[len(m) // 2][6]
    stick = "  keys" if stick < 0 else f"{stick:6.3f}"
    print(f"{m[0][0]:6.2f} {length:7.2f} {stick} {(len(w) - 1) / t:6.1f} "
          f"{dist / t:8.1f} {max(r[5] for r in w):7.1f}   {anims}")
