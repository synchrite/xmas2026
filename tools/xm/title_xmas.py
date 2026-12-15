"""The title tune with a carol in it.

    python tools/xm/title_xmas.py [CAROL] [OUT.mid]      (CAROL: a song-book id, default DECK)

Reads the owner's title MIDI (assets/source/music/midi/src/simcity.mid: an 8-bar tune played
twice, then a closing bar) and writes src/simcity_xmas.mid, in which the second time through is
a carol from the song book (assets/source/music/songs.txt): its first eight bars on the same
lead instrument, moved to the title tune's key and register, with the tune's own accompaniment
moved onto the carol's chords.  The xylophone keeps its own figure from bar 1, shifted to each
chord half a bar at a time (third and seventh lowered on a minor chord); the bass keeps its
rhythm (two pushes and a run up the chord); the drums are untouched.  The first eight bars and
the closing bar are exactly as supplied.  tools/xm/xmasify.py then adds the sleigh bells."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import smf  # noqa: E402
import build_songs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
SRC = os.path.join(ROOT, "assets", "source", "music", "midi", "src", "simcity.mid")
OUT = os.path.join(ROOT, "assets", "source", "music", "midi", "src", "simcity_xmas.mid")
LEAD, BASS, XYLO, SYNTH, DRUMS = 2, 1, 0, 3, 9      # channels, counted from 0


def carol(ident, centre):
    """first eight bars of a song-book tune in C: notes [(start, length, pitch)] in quarter
    notes, and the chord under each half bar [(root from C, minor)]"""
    _, tunes, _, _ = build_songs.build()
    t = tunes[ident]
    if t["bar8"] != 8:
        raise SystemExit("%s is not in four-four" % ident)
    unit = 0.25                                     # the song book counts in sixteenths
    span = 8 * 16
    shift = -t["key"] if t["key"] <= 6 else 12 - t["key"]
    mel = [(st, d, p + shift) for st, d, p in t["mel"] if p is not None and st < span]
    mean = sum(p * d for _, d, p in mel) / sum(d for _, d, _ in mel)
    shift_o = 12 * round((centre - mean) / 12.0)
    notes = [(st * unit, min(d, span - st) * unit, p + shift_o) for st, d, p in mel]
    chords = []
    for h in range(16):
        at = h * 8
        r, q = 0, ""
        for st, d, root, qual in t["chd"]:
            if st <= at < st + d:
                r, q = (root + shift) % 12, qual
        chords.append((r if r <= 6 else r - 12, q == "m"))
    return t["title"], notes, chords


def main(argv):
    ident = argv[0] if argv else "DECK"
    out = argv[1] if len(argv) > 1 else OUT
    m = smf.read(SRC)
    q = m.ppq
    bar = 4 * q
    a, b = 8 * bar, 16 * bar                        # the second time through
    prog = {}
    for n in m.notes:
        prog.setdefault(n.chan, n.prog)
    lead = [n for n in m.notes if n.chan == LEAD]
    centre = sum(n.pitch * (n.end - n.start) for n in lead) / sum(n.end - n.start for n in lead)
    title, mel, chords = carol(ident, centre + 2)
    notes = [(n.start, n.end, n.pitch, n.vel, n.chan) for n in m.notes
             if not (a <= n.start < b) or n.chan == DRUMS]
    lead_vel = max(n.vel for n in lead)
    for st, d, p in mel:
        notes.append((a + int(st * q), a + int((st + d) * q) - 6, p, lead_vel, LEAD))
    xylo1 = [n for n in m.notes if n.chan == XYLO and n.start < bar]
    for h, (root, minor) in enumerate(chords):
        t0 = a + (h // 2) * bar
        lo, hi = (h % 2) * bar // 2, (h % 2 + 1) * bar // 2
        for n in xylo1:                              # the xylophone's own bar, on this chord
            if lo <= n.start < hi:
                p = n.pitch
                if minor and p % 12 in (4, 11):
                    p -= 1
                notes.append((t0 + n.start, t0 + n.end, p + root, n.vel, XYLO))
        r = 36 + root if root >= -2 else 48 + root
        third = 3 if minor else 4
        if h % 2 == 0:                               # the bass: two pushes ...
            for st, ln, p in ((0, .6, r), (.75, 1.1, r)):
                notes.append((t0 + int(st * q), t0 + int((st + ln) * q) - 3, p, 100, BASS))
        else:                                        # ... then a run up and down the chord
            for st, ln, p in ((2.25, .25, r + 7), (2.5, .25, r + 12), (2.75, .25, r + 7), (3, .25, r + third),
                              (3.25, .25, r + 7), (3.5, .25, r + third), (3.75, .25, r)):
                notes.append((t0 + int(st * q), t0 + int((st + ln) * q) - 3, p, 100, BASS))
    msgs = [(0, 0, smf.tempo(m.tempos[0][1] if m.tempos else 612245))]
    for ch, pg in sorted(prog.items()):
        if ch != DRUMS:
            msgs.append((0, 1, bytes([0xC0 | ch, pg])))
    for tick, ch, cc, val in m.controls:             # the supplied volumes and pans, as they were
        msgs.append((tick, 1, bytes([0xB0 | ch, cc, val])))
    for st, en, p, v, ch in notes:
        msgs.append((st, 3, bytes([0x90 | ch, p, v])))
        msgs.append((max(st + 1, en), 2, bytes([0x80 | ch, p, 0])))
    smf.write(out, q, msgs, max(n.end for n in m.notes))
    print("wrote %s: %d notes; bars 9-16 are %s (%d notes, chords %s)" % (
        os.path.relpath(out, ROOT), len(notes), title, len(mel),
        " ".join("%d%s" % (r, "m" if mi else "") for r, mi in chords)))


if __name__ == "__main__":
    main(sys.argv[1:])
