#!/usr/bin/env python3
"""The same numbers as tests/count.c.txt, counted another way: count_again.py LOG ZONE TODAY"""
import collections, datetime as dt, sys
log, zone, today = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
tz = dt.timezone(dt.timedelta(seconds=zone)); EPOCH = dt.date(1970, 1, 1)
low = lambda s: "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s)
plays = []
for line in open(log, encoding="utf-8", newline="").read().replace("\r", "\n").split("\n"):
    f = line.split("\t")
    if line.startswith("#") or len(f) < 7 or f[5] != "L" or not f[2] or int(f[6]) < 946684800: continue
    plays.append((int(f[6]), f[0].split(";")[0], f[1], f[2], int(f[4])))
plays.sort(key=lambda p: p[0])
when = lambda p: dt.datetime.fromtimestamp(p[0], tz)
day = lambda p: (when(p).date() - EPOCH).days
enc = lambda s: low(s).encode()
for name, days in (("7 days", 7), ("30 days", 30), ("12 months", 365), ("All time", 10 ** 6)):
    P = [p for p in plays if today - days < day(p) <= today]
    print("period", name, len(P), sum(p[4] for p in P), sep="\t")
    for what, key in (("song", lambda p: (p[3], p[1])), ("artist", lambda p: (p[1], "")), ("album", lambda p: (p[2], p[1]))):
        count, secs, shown = collections.Counter(), collections.Counter(), {}
        for p in P:
            k = key(p)
            if not k[0]: continue
            l = tuple(map(enc, k)); count[l] += 1; secs[l] += p[4]; shown.setdefault(l, k)
        for l in sorted(count, key=lambda l: (-count[l], -secs[l], l)): print(what, *shown[l], count[l], secs[l], sep="\t")
for p in plays: print("play", day(p), when(p).weekday(), when(p).hour, when(p).year * 12 + when(p).month - 1, sep="\t")
days = sorted({day(p) for p in plays}); best = run = 0
for i, d in enumerate(days): run = run + 1 if i and days[i - 1] == d - 1 else 1; best = max(best, run)
print("streaks", best, run if days[-1] >= today - 1 else 0, sep="\t")
