#!/usr/bin/env python3
"""The same numbers as tests/count.c.txt, counted another way: count_again.py HISTORY LOG TODAY"""
import collections, datetime as dt, sys
history, log, today = sys.argv[1], sys.argv[2], int(sys.argv[3])
EPOCH, KNOWN, latest = dt.datetime(1970, 1, 1), 946684800, (today + 2) * 86400
low = lambda s: "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s).encode()
first = lambda s: s.split(";")[0]
Song = collections.namedtuple("Song", "title artist album album_artist genres here seconds number")
songs, plays, began = [], [], float("inf")
for line in open(history, encoding="utf-8", newline="\n").read().split("\n"):
    f = line.split("\t")
    if f[0] == "y2-listening": zone = int(f[2])
    if f[0] == "song":
        songs.append(Song(f[2], first(f[1]), f[3], first(f[4] or f[1]), f[5], f[6] != "", int(f[8]), len(songs)))
    if f[0] == "play" and KNOWN <= int(f[2]) <= latest:
        song, at, ahead, heard, end = map(int, f[1:6])
        began = min(began, at)
        if end == 1 or heard >= 240 or (songs[song].seconds and heard * 2 >= songs[song].seconds):
            plays.append((at + ahead, heard, songs[song]))
by_title = collections.defaultdict(list)
for s in songs: by_title[low(s.title)].append(s)
for line in open(log, encoding="utf-8", newline="").read().replace("\r", "\n").split("\n") if log != "-" else []:
    f = line.split("\t")
    if line.startswith("#") or len(f) < 7 or f[5] != "L" or not f[2] or not KNOWN <= int(f[6]) <= min(began - 5, latest): continue
    same = by_title[low(f[2])]
    match = [s for s in same if low(s.artist) == low(first(f[0]))] or [s for s in same if int(f[4]) and abs(s.seconds - int(f[4])) < 2]
    own = Song(f[2], first(f[0]), f[1], first(f[0]), "", False, int(f[4]), -1)
    plays.append((int(f[6]) + zone, int(f[4]), match[0] if match else own))
plays.sort(key=lambda p: p[0])
when = lambda p: EPOCH + dt.timedelta(seconds=p[0])
day = lambda p: (when(p) - EPOCH).days
genres = lambda s: {low(g.strip(" ")): g.strip(" ") for g in reversed(s.genres.split(";")) if g.strip(" ")}.values()
kinds = {"song": lambda s: [(s.title, s.artist)], "artist": lambda s: [(s.artist, "")], "album": lambda s: [(s.album, s.album_artist)],
         "genre": lambda s: [(g, "") for g in genres(s)]}
def rank(what, kind, P):
    count, secs, shown = collections.Counter(), collections.Counter(), {}
    for p in P:
        for k in kinds[kind](p[2]):
            if not k[0]: continue
            l = tuple(map(low, k)); count[l] += 1; secs[l] += p[1]; shown.setdefault(l, k)
    order = sorted(count, key=lambda l: (-count[l], -secs[l], l))
    for l in order: print(what, *shown[l], count[l], secs[l], sep="\t")
    if what == kind != "song" and order: rank("of it", "song", [p for p in P if order[0] in [tuple(map(low, k)) for k in kinds[kind](p[2])]])
print("heard", len({p[2].number for p in plays if p[2].here}), sep="\t")
for name, days in (("7 days", 7), ("30 days", 30), ("12 months", 365), ("All time", 10 ** 6)) if plays else ():
    P = [p for p in plays if today - days < day(p) <= today]
    print("period", name, len(P), sum(p[1] for p in P), sep="\t")
    for kind in kinds: rank(kind, kind, P)
for p in plays: print("play", day(p), when(p).weekday(), when(p).hour, when(p).year * 12 + when(p).month - 1, sep="\t")
days = sorted({day(p) for p in plays}); best = run = 0
for i, d in enumerate(days): run = run + 1 if i and days[i - 1] == d - 1 else 1; best = max(best, run)
print("streaks", best, run if days and days[-1] >= today - 1 else 0, sep="\t")
