#!/usr/bin/env python3
"""Write a made-up .scrobbler.log from the songs in a folder, in the form Reborn writes it, to try the app with.

  sample_log.py MUSIC_FOLDER TO_FILE [PLAYS]      (needs mutagen)
"""
import random, sys, time
from pathlib import Path
import mutagen

random.seed(7)
songs = []
for path in sorted(Path(sys.argv[1]).rglob("*.flac")):
    f = mutagen.File(path)
    get = lambda k: ";".join(f.get(k, []))
    if get("title") and get("artist"):
        songs.append((get("artist"), get("album"), get("title"), f.get("tracknumber", [""])[0].split("/")[0], int(f.info.length)))
random.shuffle(songs)
weights = [1 / (i + 4) ** .9 for i in range(len(songs))]
HOURS = [2, 1, 0, 0, 0, 0, 1, 4, 7, 4, 3, 3, 5, 4, 3, 4, 6, 8, 9, 7, 8, 10, 9, 5]
now, plays = int(time.time()), []
while len(plays) < int(sys.argv[3] if len(sys.argv) > 3 else 3200):
    day = int(random.triangular(0, 420, 0))
    at = now - now % 86400 - day * 86400 + random.choices(range(24), HOURS)[0] * 3600 + random.randrange(3600)
    for song in random.choices(songs, weights, k=random.randint(1, 9)):
        if at + song[4] < now: plays.append((*song, at))
        at += song[4] + 2
plays.sort(key=lambda p: p[5])
clean = lambda s: s.replace("\t", " ").replace("\n", " ").replace("\r", " ")
with open(sys.argv[2], "w", encoding="utf-8") as out:
    out.write("#AUDIOSCROBBLER/1.1\n#TZ/UTC\n#CLIENT/Y2Reborn 1.0\n")
    for a, b, t, n, s, at in plays: out.write(f"{clean(a)}\t{clean(b)}\t{clean(t)}\t{n}\t{s}\tL\t{at}\t\n")
