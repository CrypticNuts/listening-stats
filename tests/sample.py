#!/usr/bin/env python3
"""Make up what was played of the songs in a folder, to try the app with:

  sample.py MUSIC_FOLDER TO_FOLDER [PLAYS]      (needs mutagen)

TO_FOLDER/listening is the history as the player hands it over: y2app sim --listening TO_FOLDER/listening --files TO_FOLDER.
TO_FOLDER/internal/.scrobbler.log is the old log. It has all plays; the history has those of the last 200 days, skipped ones too.
"""
import random, sys, time
from pathlib import Path
import mutagen

random.seed(7)
music, to = Path(sys.argv[1]), Path(sys.argv[2])
clean = lambda s: s.replace("\t", " ").replace("\n", " ").replace("\r", " ")
songs = []
for path in sorted(music.rglob("*.flac")):
    f = mutagen.File(path)
    tag = lambda k: clean(";".join(f.get(k, [])))
    if tag("title") and tag("artist"):
        songs.append((tag("artist"), tag("title"), tag("album"), tag("albumartist"), tag("genre"),
                      f"sd/Music/{path.relative_to(music)}", tag("date")[:4] or "0", int(f.info.length)))
random.shuffle(songs)
weights = [1 / (i + 4) ** .9 for i in range(len(songs))]
HOURS = [2, 1, 0, 0, 0, 0, 1, 4, 7, 4, 3, 3, 5, 4, 3, 4, 6, 8, 9, 7, 8, 10, 9, 5]
ZONE, now, plays = 3600, int(time.time()), []
while len(plays) < int(sys.argv[3] if len(sys.argv) > 3 else 3200):
    day = int(random.triangular(0, 420, 0))
    at = now - now % 86400 - day * 86400 + random.choices(range(24), HOURS)[0] * 3600 + random.randrange(3600)
    for n in random.choices(range(len(songs)), weights, k=random.randint(1, 9)):
        length, end = songs[n][7], random.choices((1, 2, 0), (8, 2, 1))[0]
        heard = length if end == 1 else random.randint(5, max(6, length - 1))
        if at + heard < now: plays.append((at, n, heard, end))
        at += heard + 2
plays.sort()
(to / "internal").mkdir(parents=True, exist_ok=True)
with open(to / "internal/.scrobbler.log", "w", encoding="utf-8") as out:
    out.write("#AUDIOSCROBBLER/1.1\n#TZ/UTC\n#CLIENT/Y2Reborn 1.0\n")
    for at, n, heard, end in plays:
        artist, title, album, *_, length = songs[n]
        out.write("\t".join((artist, album, title, "", str(length), "L" if heard * 2 >= length else "S", str(at), "")) + "\n")
with open(to / "listening", "w", encoding="utf-8") as out:
    out.write(f"y2-listening\t1\t{ZONE}\t1\n")
    for *tags, length in songs: out.write("\t".join(("song", *tags, str(length))) + "\n")
    for at, n, heard, end in plays:
        if at > now - 200 * 86400: out.write(f"play\t{n}\t{at}\t{ZONE}\t{heard}\t{end}\n")
    out.write("end\n")
