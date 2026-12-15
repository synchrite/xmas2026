"""The title tune with a carol in it.

    python tools/xm/title_xmas.py

Reads the owner's title MIDI (assets/source/music/midi/src/simcity.mid: an 8-bar tune played
twice, then a closing bar) and writes src/simcity_xmas.mid, in which the second time through is
Jingle Bells: the chorus's first eight bars on the same lead instrument, in the same key and
tempo, with the tune's own accompaniment moved onto the carol's chords (C C C C F C D7 G).
The xylophone keeps its own figure from bar 1, shifted to each chord; the bass keeps its
rhythm (two pushes and a run up the chord); the drums are untouched.  The first eight bars and
the closing bar are exactly as supplied.  tools/xm/xmasify.py then adds the sleigh bells."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import smf  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
SRC = os.path.join(ROOT, "assets", "source", "music", "midi", "src", "simcity.mid")
OUT = os.path.join(ROOT, "assets", "source", "music", "midi", "src", "simcity_xmas.mid")
LEAD, BASS, XYLO, SYNTH, DRUMS = 2, 1, 0, 3, 9      # channels, counted from 0
E4, F4, G4, C4, D4 = 64, 65, 67, 60, 62
# Jingle Bells, the chorus's first eight bars: (pitch, length in quarter notes)
CAROL = [[(E4, 1), (E4, 1), (E4, 2)], [(E4, 1), (E4, 1), (E4, 2)], [(E4, 1), (G4, 1), (C4, 1.5), (D4, .5)], [(E4, 4)],
         [(F4, 1), (F4, 1), (F4, 1.5), (F4, .5)], [(F4, 1), (E4, 1), (E4, 1), (E4, .5), (E4, .5)],
         [(E4, 1), (D4, 1), (D4, 1), (E4, 1)], [(D4, 2), (G4, 2)]]
CHORDS = [0, 0, 0, 0, 5, 0, 2, -5]                  # root of each bar, semitones from C


def main():
    m = smf.read(SRC)
    q = m.ppq if hasattr(m, "ppq") else 120
    bar = 4 * q
    a, b = 8 * bar, 16 * bar                        # the second time through
    prog = {}
    for n in m.notes:
        prog.setdefault(n.chan, n.prog)
    notes = [(n.start, n.end, n.pitch, n.vel, n.chan) for n in m.notes
             if not (a <= n.start < b) or n.chan == DRUMS]
    lead_vel = max(n.vel for n in m.notes if n.chan == LEAD)
    xylo1 = [n for n in m.notes if n.chan == XYLO and n.start < bar]
    for i, root in enumerate(CHORDS):
        t0 = a + i * bar
        t = t0
        for p, d in CAROL[i]:
            notes.append((t, t + int(d * q) - 6, p, lead_vel, LEAD))
            t += int(d * q)
        for n in xylo1:                              # the xylophone's own bar, on this chord
            notes.append((t0 + n.start, t0 + n.end, n.pitch + root, n.vel, XYLO))
        r = 36 + root if root >= -2 else 48 + root   # the bass: two pushes, then up the chord
        for st, ln, p in ((0, .6, r), (.75, 1.3, r), (2.25, .25, r + 7), (2.5, .25, r + 12), (2.75, .25, r + 7),
                          (3, .25, r + 4 if root != 2 else r + 4), (3.25, .25, r + 7), (3.5, .25, r + 4), (3.75, .25, r)):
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
    end = max(n.end for n in m.notes)
    smf.write(OUT, q, msgs, end)
    print("wrote %s: %d notes; bars 9-16 are Jingle Bells on the title tune's instruments" % (os.path.relpath(OUT, ROOT), len(notes)))


if __name__ == "__main__":
    main()
