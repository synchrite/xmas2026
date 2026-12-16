"""The alternate title tune: the SNES Sim City title theme as a rondo with carols, as a module.

    python tools/xm/title_snes.py [SONG.spc] [OUT.mod]

tools/xm/title_xmas.py does this to the owner's MIDI for the FM chip.  This does it to the SNES
dump of the game's Title music, with the game's own four samples, so it sounds like the SNES.

spc2mod --dump gives every note the dump plays.  The theme turns out to be eight bars of six
eighths repeated exactly, after an eight-bar introduction that comes in quietly.  The module is:

    introduction, theme, theme, CAROL 1, theme, CAROL 2, theme, ... CAROL 6, and round again

Each carol is sixteen bars from the song book (assets/source/music/songs.txt), all in three-four
or six-eight so they sit on the theme's own beat, moved to the theme's key (C, or A minor).  The
game's bell sample has the tune, with its organ an octave below and a quiet echo; the bass, the
broken chords, the held chords and the drum keep the theme's figures and follow the carol's
chords.  The joins cross-fade: the theme's bells die away over its last two bars while its last
half bar turns to the dominant, the carol comes up over its first bar, and goes down over its last
two as the theme's bells return.  A sleigh bell, made here, marks the beat.

Eight rows to an eighth note, twelve channels; patterns that repeat are stored once."""
import math
import os
import random
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import build_songs  # noqa: E402
from modpack import pack_mod, packed  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
CLOCK = 3546894.6
SPEED, TEMPO = 2, 176                       # a row is 28.4 ms, an eighth 227 ms (the dump: 227.8)
RPE, EPB = 8, 6                             # rows to an eighth, eighths to a bar
NCH = 12
BELL, ORGAN, DRUM, BASS, SLEIGH = 1, 2, 3, 4, 5
# module channels are left, right, right, left, ...; the dump's voices go to the side they lean to
CH = {0: 1, 1: 0, 2: 2, 3: 3, 4: 5, 5: 4, 6: 6, 7: 7}
C_ORGAN, C_LEAD, C_SLEIGH, C_ECHO = 8, 9, 10, 11
TAU = 0.228                                 # the bell's decay in the dump, seconds
ROW = SPEED * 2.5 / TEMPO
# song-book id, the bars to take (first bar, count) counted from the first full bar, eighths of
# pickup before it, how many song-book eighths go to one of the theme's
CAROLS = [("WISH", [(0, 16)], 0, 1), ("NOEL", [(0, 8), (16, 8)], 6, 1), ("BELLS", [(0, 12), (16, 4)], 0, 1),
          ("OTREE", [(0, 16)], 6, 1), ("WHATCHILD", [(8, 8), (24, 8)], 6, 1), ("THREESHIPS", [(0, 16), (0, 16)], 6, 2)]


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit("%s failed: %s" % (cmd[0], r.stderr))


class Tune:
    """notes as they are collected: (row, channel, sample, rate, level, seconds held or None)"""

    def __init__(self):
        self.ev = []

    def add(self, at, ch, smp, rate, level, hold=None, fade=None):
        self.ev.append((int(round(at * RPE)), ch, smp, rate, level, hold, fade))


def read_dump(spc):
    tmp = os.path.join(ROOT, "build", "title_snes")
    exe = os.path.join(ROOT, "build", "spc2mod.exe" if os.name == "nt" else "spc2mod")
    run([exe, spc, tmp + ".mod", "--secs", "50", "--row", "10", "--dump", tmp + ".txt"])
    notes, amps = [], []
    for line in open(tmp + ".txt"):
        f = line.split()
        if f[0] == "N":
            notes.append((float(f[1]), int(f[2]), int(f[3]), float(f[4])))
        else:
            amps.append([float(x) for x in f[1:]])
    d = open(tmp + ".mod", "rb").read()
    nch = 4 if d[1080:1084] == b"M.K." else int(d[1080:1081])
    at = 1084 + (max(d[952:1080]) + 1) * 64 * nch * 4
    smp = {}
    for i in range(31):
        h = d[20 + i * 30:50 + i * 30]
        n, ls, ll = (struct.unpack(">H", h[k:k + 2])[0] * 2 for k in (22, 26, 28))
        if n:
            smp[i + 1] = (d[at:at + n], ls, ll)
            at += n
    # the program calls the samples by how much they are used; name them by what they do
    by = {}
    for t, v, s, rate in notes:
        by.setdefault(s, set()).add(v)
    return notes, amps, smp


def song(ident):
    _, tunes, _, _ = build_songs.build()
    t = tunes[ident]
    shift = ((-t["key"] if not t["minor"] else 9 - t["key"]) + 5) % 12 - 5       # to C, or to A minor
    return ([(st / 2.0, d / 2.0, p + shift) for st, d, p in t["mel"] if p is not None],
            [(st / 2.0, d / 2.0, (r + shift) % 12, q) for st, d, r, q in t["chd"]], t["title"])


def carol(ident, takes, pickup, div):
    """-> tune [(eighth from the section's start, length, pitch)] (a pickup is before 0),
    chords [(start, length, root, quality)] in the theme's eighths"""
    mel, chd, title = song(ident)
    notes, chords, at = [], [], 0.0
    for k, (first, count) in enumerate(takes):
        a, b = pickup + first * 6, pickup + (first + count) * 6
        last = k == len(takes) - 1
        for st, d, p in mel:
            if a <= st < b:
                notes.append([at + (st - a) / div, min(d, b - st) / div, p])
            elif k == 0 and pickup and a - 2 <= st < a:
                notes.append([(st - a) / div, d / div, p])
        if last:                            # what follows the closing note is the next verse's pickup
            stop = at + (b - a) / div
            while notes[-1][0] + notes[-1][1] >= stop - .01 and notes[-1][1] <= 2 / div and notes[-2][1] > notes[-1][1]:
                notes.pop()
        for st, d, root, qual in chd:
            lo, hi = max(st, a), min(st + d, b)
            if hi > lo:
                chords.append((at + (lo - a) / div, (hi - lo) / div, root, qual))
        at += (b - a) / div
    return title, sorted(map(tuple, notes)), chords


def sleigh_sample():
    """a short jingle: high inharmonic partials under a fast decay, 16.6 kHz"""
    rnd = random.Random(26)
    rate, n = 16574.0, 2000
    parts = [(rnd.uniform(3600, 7900), rnd.uniform(0, 6.28), rnd.uniform(.5, 1)) for _ in range(9)]
    x = []
    for i in range(n):
        t = i / rate
        env = min(1, t / .002) * (math.exp(-t / .035) + .5 * math.exp(-max(0, t - .030) / .030) * (t > .030))
        x.append(env * sum(a * math.sin(6.28318 * f * t + p) for f, p, a in parts))
    pk = max(map(abs, x))
    return bytes(int(round(v / pk * 127)) & 255 for v in x), 0, 0


def main(argv):
    spc = argv[0] if argv else os.path.join(ROOT, "gift", "spc", "01 Title.spc")
    out = argv[1] if len(argv) > 1 else os.path.join(ROOT, "gift", "TITLSNES.MOD")
    notes, amps, smp = read_dump(spc)
    t0 = next(n[0] for n in notes if n[2] == BASS)
    bass = [n[0] for n in notes if n[2] == BASS]
    u = (bass[32] - bass[0]) / 96.0
    def pitch(s, rate):
        return 12 * math.log2(rate / (CLOCK / 428)) + 60 + {BELL: 16.8, ORGAN: 2.1, BASS: -33.0}[s]
    tune = {}                               # exact playing rate for a pitch, from the notes the game plays
    for t, v, s, rate in notes:
        if s != DRUM:
            tune.setdefault(s, []).append(pitch(s, rate) - round(pitch(s, rate)))
    tune = {s: sum(x) / len(x) for s, x in tune.items()}

    def rate_of(s, m):
        return CLOCK / 428 * 2 ** ((m + tune[s] - 60 - {BELL: 16.8, ORGAN: 2.1, BASS: -33.0}[s]) / 12)

    def section(a):                         # eight bars of the dump from eighth a (the theme starts at 0)
        ev = []
        for k, (t, v, s, rate) in enumerate(notes):
            x = (t - t0) / u - a
            if not -.3 <= x < 47.7:
                continue
            nxt = min([n[0] for n in notes if n[1] == v and n[0] > t] + [t + 9])
            lev = max(r[1 + v] for r in amps if t <= r[0] < t + .06)
            hold = None
            if s in (ORGAN, BASS):          # when the game lets go of it, if before the next note
                off = next((r[0] for r in amps if t + .06 < r[0] < nxt - .07 and r[1 + v] < lev * .1), None)
                lev = max(r[1 + v] for r in amps if t <= r[0] < min(nxt, t + 1.2)) if a >= 0 else lev
                hold = (off - t) if off else None
            q = round(x * 2) / 2.0
            ev.append((q, v, s, rate, lev, hold))
        return ev

    intro, theme = section(-48), section(0)
    assert [(e[0], e[1], e[2]) for e in theme] == [(e[0], e[1], e[2]) for e in section(48)], "the theme does not repeat exactly"
    lv = {}
    for q, v, s, rate, lev, hold in theme:
        lv[v] = max(lv.get(v, 0), lev)
    T = Tune()
    pos = 0.0
    names = []

    def put(ev, at, shape=None, skip=None):
        for q, v, s, rate, lev, hold in ev:
            if skip and skip(q, v):
                continue
            T.add(at + q, CH[v], s, rate, lev * (shape(q, v) if shape else 1), hold)

    def sleigh(at, bars, gain):
        for b in range(bars):
            for k in range(3):
                g = gain(b * 6 + 2 * k) if callable(gain) else gain
                T.add(at + b * 6 + 2 * k, C_SLEIGH, SLEIGH, CLOCK / 214, (.120 if k == 0 else .080) * g)

    def theme_into_carol(at):               # its bells die away over two bars; the last half bar is the dominant
        put(theme, at, lambda q, v: max(.12, 1 - (q - 36) / 12.0) if v in (0, 1, 2) and q >= 36 else 1,
            lambda q, v: q >= 45 and v not in (7,))
        for v, s, m in ((3, ORGAN, 71), (4, ORGAN, 62), (5, ORGAN, 65)):
            T.add(at + 45, CH[v], s, rate_of(s, m), lv[v])
        T.add(at + 45, CH[6], BASS, rate_of(BASS, 31), lv[6])
        T.add(at + 47, CH[6], BASS, rate_of(BASS, 31), lv[6])

    put(intro, pos, None)
    sleigh(pos, 8, lambda q: min(1, q / 40.0))
    pos += 48
    put(theme, pos)
    sleigh(pos, 8, 1)
    pos += 48
    clash = [0.0, 0.0]
    for ident, takes, pickup, div in CAROLS:
        theme_into_carol(pos)
        sleigh(pos, 8, 1)
        pos += 48
        title, mel, chords = carol(ident, takes, pickup, div)
        assert abs(sum(c[1] for c in chords) - 96) < .01, (ident, chords)
        names.append(title)
        mean = sum(p * d for _, d, p in mel) / sum(d for _, d, _ in mel)
        up = 12 * round((80 - mean) / 12.0)

        def shape(q):                       # the cross-fade on the carol's side
            return max(.45, min(1, .55 + .45 * (q + 1) / 6)) if q < 6 else max(.3, 1 - (q - 84) / 12.0 * .7) if q > 84 else 1
        for k, (st, d, p) in enumerate(mel):
            g = shape(st)
            T.add(pos + st, C_LEAD, BELL, rate_of(BELL, p + up), .095 * g)
            T.add(pos + st, C_ORGAN, ORGAN, rate_of(ORGAN, p + up - 12), .042 * g, d * u * .94)
            if st >= 0 and div == 1:
                T.add(pos + st + 1.5, C_ECHO, BELL, rate_of(BELL, p + up), .024 * g)
        under = []
        def at_chord(e):
            return next(c for c in chords if c[0] - .01 <= e < c[0] + c[1] - .01)

        def deg(c):                         # root an octave under the bells, its third
            return (72 + c[2] if c[2] <= 7 else 60 + c[2]), 3 if c[3] == "m" else 4
        old = None
        for c in chords:
            at, ln, r, q = c
            b = 36 + r if r <= 5 else 24 + r
            e = at
            while e < at + ln - .01:        # the bass: held, then a push into the next bar, as in the theme
                left = min(at + ln, (e // 6 + 1) * 6) - e
                push = left >= 5
                T.add(pos + e, CH[6], BASS, rate_of(BASS, b), lv[6], (4.6 if push else left - .2) * u)
                if push:
                    T.add(pos + e + 5, CH[6], BASS, rate_of(BASS, b), lv[6], .8 * u)
                e += left
            tones = sorted((60 + (r + x) % 12) for x in (0, deg(c)[1], 7))
            if (r, q) != old:
                for v, m in zip((5, 3, 4), tones):
                    T.add(pos + at, CH[v], ORGAN, rate_of(ORGAN, m), lv[v])
            old = (r, q)
            under.append((at, tones))
        for bar in range(16):               # the broken chords: the theme's rhythm, this chord's notes
            for e, k in ((1, 0), (3, 1), (5, 2)):
                base, third = deg(at_chord(bar * 6 + e))
                T.add(pos + bar * 6 + e, CH[0], BELL, rate_of(BELL, base + (7, 12 + third, 12)[k]), lv[0] * .62)
            for e, k in ((0, 0), (2, 1)):
                base, third = deg(at_chord(bar * 6 + e))
                T.add(pos + bar * 6 + e, CH[2], BELL, rate_of(BELL, base + (0, 19 if base < 75 else 12)[k]), lv[2] * .62)
        for st, d, p in mel:                # how often the tune rubs against the held chord
            if st < 0:
                continue
            ch = [t for a, t in under if a <= st][-1]
            clash[1] += d
            if d >= 1 and any((p - m) % 12 in (1, 11) for m in ch):
                clash[0] += d
        for rep in (0, 48):                 # the theme's drum, as it is
            for q, v, s, rate, lev, hold in theme:
                if v == 7 and not (rep == 0 and q >= 42 and q % 1 == 0 and q in (44, 46)):
                    T.add(pos + rep + q, CH[7], DRUM, rate, lev * .9)
        for q in (90, 94):                  # the theme's top bell comes back under the last note
            T.add(pos + q, CH[1], BELL, rate_of(BELL, 91), lv[1] * (.35 if q == 90 else .6))
        sleigh(pos, 16, 1)
        pos += 96

    # ---- to rows.  Volumes: each sample is scaled down to its loudest use so that its level has all 64 steps
    rows = int(round(pos * RPE))
    assert rows % 64 == 0 and rows <= 128 * 64, rows
    smp[SLEIGH] = sleigh_sample()
    top = {}
    for r, ch, s, rate, lev, hold, fade in T.ev:
        top[s] = max(top.get(s, 0), lev)
    full = max(top.values())
    cells = [[None] * NCH for _ in range(rows)]
    last = [0] * NCH
    for ch in range(NCH):
        ev = sorted(((e[0] % rows,) + e[1:] for e in T.ev if e[1] == ch), key=lambda e: e[0])
        for k, (r, _, s, rate, lev, hold, fade) in enumerate(ev):
            end = ev[k + 1][0] if k + 1 < len(ev) else rows
            if end == r:
                continue
            per = int(round(CLOCK / rate))
            vol = lambda x: int(round(64 * lev / top[s] * x))
            cells[r][ch] = (s, per, 12, vol(1))
            now = vol(1)
            if s == BELL:
                for j in range(r + 1, end):
                    w = vol(math.exp(-(j - r) * ROW / TAU))
                    if w != now:
                        cells[j][ch] = (0, 0, 12, w)
                        now = w
            elif hold:
                j = r + max(1, int(round(hold / ROW)))
                if j < end:
                    cells[j][ch] = (0, 0, 12, 0)
    assert cells[0][CH[1]] is None and cells[0][CH[3]] is None, "row 0 is needed for speed and tempo"
    cells[0][CH[1]] = (0, 0, 15, SPEED)
    cells[0][CH[3]] = (0, 0, 15, TEMPO)
    pats, order = [], []
    for p in range(rows // 64):
        b = bytearray()
        for row in cells[p * 64:p * 64 + 64]:
            for c in row:
                s, per, fx, arg = c or (0, 0, 0, 0)
                b += bytes([(s & 0xF0) | (per >> 8), per & 255, ((s & 15) << 4) | fx, arg])
        if bytes(b) not in pats:
            pats.append(bytes(b))
        order.append(pats.index(bytes(b)))
    title = b"title theme, carols"
    hd = bytearray(title.ljust(20, b"\0"))
    data = b""
    label = {BELL: b"bell", ORGAN: b"organ", DRUM: b"drum", BASS: b"bass", SLEIGH: b"sleigh bell"}
    for i in range(1, 32):
        if i in smp:
            raw, ls, ll = smp[i]
            k = top[i] / full
            raw = bytes(int(round((x - 256 if x > 127 else x) * k)) & 255 for x in raw)
            hd += label[i].ljust(22, b"\0") + struct.pack(">HBBHH", len(raw) // 2, 0, 64, ls // 2, max(1, ll // 2))
            data += raw
        else:
            hd += bytes(28) + b"\0\1"
    hd += bytes([len(order), 127]) + bytes(order).ljust(128, b"\0") + b"%dCH" % NCH
    mod = bytes(hd) + b"".join(pats) + data
    open(out, "wb").write(mod)
    print("%s: introduction, theme, %s" % (os.path.basename(out), ", ".join("theme, " + n for n in names)))
    print("%d bars, %.1f s, %d patterns (%d different), %d bytes; packed as the floppy packs it %d" % (
        rows // (RPE * EPB), rows * ROW, len(order), len(pats), len(mod), packed(pack_mod(mod))))
    print("a carol's tune is a semitone from the held chord for %.1f %% of its length" % (100 * clash[0] / clash[1]))
    return mod


if __name__ == "__main__":
    main(sys.argv[1:])
