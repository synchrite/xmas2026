"""The title tune as a rondo: the supplied theme, then a carol, then the theme, then the next.

    python tools/xm/title_xmas.py [CAROL ...] [--out FILE.mid]
    (CAROL: song-book ids in four-four; default DECK JOY HARK OCOME ANGELS WENCES)

Reads the owner's title MIDI (assets/source/music/midi/src/simcity.mid: an 8-bar theme played
twice, then a closing bar) and writes src/simcity_xmas.mid: the theme's eight bars exactly as
supplied, then eight bars of the first carol, the theme again, the second carol, and so on,
with the supplied closing bar at the very end.  The title screen loops the whole thing.

A carol section is the carol's first eight bars from the song book
(assets/source/music/songs.txt) on the theme's own lead instrument, moved to its key and
register.  The backing follows the carol, half a bar at a time: the xylophone plays its own
bar-1 figure moved to the chord, with the figure's major seventh turned into a sixth (and its
third lowered on a minor chord) so that nothing in it sits a semitone from the tune; the bass
keeps its rhythm (two pushes and a run up the chord); the drums are the theme's own.
tools/xm/xmasify.py then adds the sleigh bells and sets the balance."""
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
    out = OUT
    if "--out" in argv:
        k = argv.index("--out")
        out = argv[k + 1]
        argv = argv[:k] + argv[k + 2:]
    ids = argv or ["DECK", "JOY", "HARK", "OCOME", "ANGELS", "WENCES"]
    m = smf.read(SRC)
    q = m.ppq
    bar = 4 * q
    sec = 8 * bar                                    # one statement of the theme, or one carol
    prog = {}
    for n in m.notes:
        prog.setdefault(n.chan, n.prog)
    theme = [n for n in m.notes if n.start < sec]
    closing = [n for n in m.notes if n.start >= 2 * sec]
    drums2 = [n for n in m.notes if n.chan == DRUMS and sec <= n.start < 2 * sec]
    lead = [n for n in m.notes if n.chan == LEAD]
    centre = sum(n.pitch * (n.end - n.start) for n in lead) / sum(n.end - n.start for n in lead)
    lead_vel = max(n.vel for n in lead)
    xylo1 = [n for n in m.notes if n.chan == XYLO and n.start < bar]
    notes, names = [], []
    for k, ident in enumerate(ids):
        t_theme, t_carol = 2 * k * sec, (2 * k + 1) * sec
        for n in theme:
            notes.append((t_theme + n.start, t_theme + n.end, n.pitch, n.vel, n.chan))
        title, mel, chords = carol(ident, centre + 2)
        names.append(title)
        for st, d, p in mel:
            notes.append((t_carol + int(st * q), t_carol + int((st + d) * q) - 6, p, lead_vel, LEAD))
        for n in drums2:
            notes.append((t_carol + n.start - sec, t_carol + n.end - sec, n.pitch, n.vel, DRUMS))
        for h, (root, minor) in enumerate(chords):
            t0 = t_carol + (h // 2) * bar
            lo, hi = (h % 2) * bar // 2, (h % 2 + 1) * bar // 2
            for n in xylo1:                          # the xylophone's own bar, on this chord
                if lo <= n.start < hi:
                    p = n.pitch
                    if p % 12 == 11:                 # its major seventh becomes a sixth: no semitone against the tune
                        p -= 2
                    if minor and p % 12 == 4:
                        p -= 1
                    notes.append((t0 + n.start, t0 + n.end, p + root, n.vel, XYLO))
            r = 36 + root if root >= -2 else 48 + root
            third = 3 if minor else 4
            if h % 2 == 0:                           # the bass: two pushes ...
                for st, ln, p in ((0, .6, r), (.75, 1.1, r)):
                    notes.append((t0 + int(st * q), t0 + int((st + ln) * q) - 3, p, 100, BASS))
            else:                                    # ... then a run up and down the chord
                for st, ln, p in ((2.25, .25, r + 7), (2.5, .25, r + 12), (2.75, .25, r + 7), (3, .25, r + third),
                                  (3.25, .25, r + 7), (3.5, .25, r + third), (3.75, .25, r)):
                    notes.append((t0 + int(st * q), t0 + int((st + ln) * q) - 3, p, 100, BASS))
    t_end = 2 * len(ids) * sec
    for n in closing:
        notes.append((t_end + n.start - 2 * sec, t_end + n.end - 2 * sec, n.pitch, n.vel, n.chan))
    msgs = [(0, 0, smf.tempo(m.tempos[0][1] if m.tempos else 612245))]
    for ch, pg in sorted(prog.items()):
        if ch != DRUMS:
            msgs.append((0, 1, bytes([0xC0 | ch, pg])))
    for tick, ch, cc, val in m.controls:             # the supplied volumes and pans, as they were
        if tick < bar:
            msgs.append((tick, 1, bytes([0xB0 | ch, cc, val])))
    for st, en, p, v, ch in notes:
        msgs.append((st, 3, bytes([0x90 | ch, p, v])))
        msgs.append((max(st + 1, en), 2, bytes([0x80 | ch, p, 0])))
    smf.write(out, q, msgs, t_end + (max(n.end for n in m.notes) - 2 * sec))
    # how often the tune sits a semitone from something sounding under it
    led = [x for x in notes if x[4] == LEAD]
    und = [x for x in notes if x[4] in (XYLO, BASS)]
    tot, clash = [0, 0], [0, 0]
    for st, en, p, v, ch in led:
        w = (st // sec) % 2 if st < t_end else 0     # 0 = the theme, 1 = a carol
        tot[w] += en - st
        hit = 0
        for s2, e2, p2, v2, c2 in und:
            if s2 < en and e2 > st and (p - p2) % 12 in (1, 11):
                hit += min(en, e2) - max(st, s2)
        clash[w] += min(hit, en - st)
    print("wrote %s: %d bars, %d notes: theme, %s, closing bar" % (
        os.path.relpath(out, ROOT), (t_end + bar) // bar, len(notes), ", theme, ".join(names)))
    print("tune a semitone from the xylophone or bass: %.1f %% of the time in the carols, %.1f %% in the theme as supplied" % (
        100.0 * clash[1] / tot[1], 100.0 * clash[0] / tot[0]))


if __name__ == "__main__":
    main(sys.argv[1:])
