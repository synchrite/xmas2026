"""Write plain source MIDI files for carols in the song book (assets/source/music/songs.txt):
one verse, the melody on channel 1 and its chords as block triads on channel 2.  These are
the public-domain test tunes for the FM pipeline; xmasify.py turns them into arrangements.

    python tools/xm/carols.py SILENT DECK BELLS         (song IDs from songs.txt)
    python tools/xm/carols.py --list

Output: assets/source/music/midi/src/<id>.mid (lower case).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build_songs     # noqa: E402
import smf             # noqa: E402

OUT = os.path.join(ROOT, "assets", "source", "music", "midi", "src")
PPQ = 96
Q = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "m7": (0, 3, 7, 10)}


def write(ident, tunes):
    t = tunes[ident]
    tk = PPQ // 4                                # song book lengths are sixteenths
    msgs = [(0, 0, smf.meta(3, t["title"].encode("ascii"))),
            (0, 0, smf.meta(0x58, bytes([t["bar8"] // 2 if t["bar8"] % 2 == 0 else t["bar8"], 2 if t["bar8"] % 2 == 0 else 3, 24, 8]))),
            (0, 0, smf.tempo(round(60e6 / t["bpm"]))),
            (0, 1, bytes([0xC0, 73, 0xC1, 0]))]
    for st, d, p in t["mel"]:
        if p is not None:
            msgs.append((st * tk, 3, bytes([0x90, p, 100])))
            msgs.append(((st + d) * tk - 2, 2, bytes([0x80, p, 0])))
    for st, d, root, q in (t["chd"] or []):
        for iv in Q[q]:
            p = 48 + (root + iv) % 12
            msgs.append((st * tk, 3, bytes([0x91, p, 70])))
            msgs.append(((st + d) * tk - 2, 2, bytes([0x81, p, 0])))
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, ident.lower() + ".mid")
    smf.write(path, PPQ, msgs, t["len"] * tk)
    print("wrote %s: %d bars of %d/%d, %d bpm, %.1f s" % (
        os.path.relpath(path, ROOT), t["len"] // (t["bar8"] * 2), t["bar8"] // 2 if t["bar8"] % 2 == 0 else t["bar8"],
        4 if t["bar8"] % 2 == 0 else 8, t["bpm"], t["len"] / 4 * 60 / t["bpm"]))


if __name__ == "__main__":
    _, tunes, order, _ = build_songs.build()
    if "--list" in sys.argv:
        build_songs.report(tunes, order, {})
    for a in sys.argv[1:]:
        if not a.startswith("--"):
            if a not in tunes:
                sys.exit("no song %s in songs.txt" % a)
            write(a, tunes)
