"""Turn any MIDI file into a Christmas arrangement the DOS FM driver can play.

    python tools/xm/xmasify.py tools/xm/tunes/silent_night.json     one tune
    python tools/xm/xmasify.py --all                                every tune in tools/xm/tunes
    python tools/xm/xmasify.py --inspect some.mid                   what is in a MIDI file
    options: --no-preview (skip the MP3s)   --quiet

One settings file per tune (see docs/XM_TUNES.md for every key).  What it does:

  1. clean-up     read format 0 or 1, merge the tracks, fold the sustain pedal into note
                  lengths, drop pitch bend, controllers and system messages, keep tempo
  2. roles        find the melody, the bass and the harmony (a chord for every half bar)
  3. band         "restyle": "full" replaces the accompaniment with one in the tape's style
                  (classic, chip, 16bit, 80s, cny, lounge, cdchanger, jazz, rock), several verses that build up;
                  "light" keeps the supplied arrangement as it is
  4. Christmas    sleigh bells on the beat, glockenspiel or celesta doubling the melody,
                  tubular bells on phrase starts and the last chord, a warm pad, a ritard
                  and a held last chord; each amount 0..1 in the settings file
  5. voices       MIDI channel = priority.  Channels 1-10 (melody, bass, doubling, bells,
                  accompaniment, drums) never need more than 9 notes at once, so an OPL2
                  plays all of them; pad and extras sit on channels 11+ and an OPL2 plays
                  them only when a voice is free.  An OPL3 plays everything.
  6. levels       every part is rendered alone through the real driver and the chip
                  emulator, balanced to the style's mix, and the whole tune is brought to
                  the same loudness as every other tune, with headroom
  7. output       format 0 file in assets/source/music/midi/, MP3 previews for both chips
                  in build/preview/fm/, and a report
"""
import glob
import json
import math
import os
import sys
from collections import Counter, defaultdict

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import devices         # noqa: E402
import fm_patches      # noqa: E402
import fmtools         # noqa: E402
import smf             # noqa: E402

ROOT = fmtools.ROOT
TUNES = os.path.join(HERE, "tunes")
MIDI_OUT = os.path.join(ROOT, "assets", "source", "music", "midi")
PREVIEW = os.path.join(ROOT, "build", "preview", "fm")
PPQ = 96
TARGET_LOUD = -28.8        # fmtools.loudness() of Winter Harvest as first shipped: every tune is matched to it
PEAK_LIMIT = -6.0          # dBFS of the chip emulator's output, both chips
CORE_VOICES = 9            # notes at once on channels 1-10
ALL_VOICES = 14            # notes at once on all channels (an OPL3 has 18 voices; struck notes ring on)

# channel plan (0-based): priority order for the driver
CH_LEAD, CH_BASS, CH_DOUBLE, CH_BELL, CH_COMP, CH_DRUMS, CH_PAD, CH_EXTRA = 0, 1, 2, 3, 4, 9, 11, 12
PRIO_SLEIGH = 10           # the driver ranks sleigh bells just below the drum kit, kick and snare with channel 3

# General MIDI numbers (0-based programs, drum notes)
KICK, SNARE, CLAP, ESNARE, HAT, PEDAL, OHAT, CRASH, RIDE, CHINA = 36, 38, 39, 40, 42, 44, 46, 49, 51, 52
TOM_L, TOM_M, TOM_H, WOOD_H, WOOD_L, SLEIGH = 45, 47, 50, 76, 77, 83

# One entry per tape character.  mix: level of each part relative to the melody, in dB.
STYLES = {
    "classic": dict(lead=73, bass=32, bass_pat="down", comp=46, comp_pat="harp", pad=48, double=9, drums="none",
                    mix=dict(bass=-4, comp=-9, pad=-10, double=-8, bell=-5, drums=-9),
                    xmas=dict(sleigh=0.8, glock=1.0, bells=1.0, pad=1.0)),
    "chip":    dict(lead=80, bass=38, bass_pat="bounce", comp=80, comp_pat="arp16", pad=None, double=80, double_kind="echo",
                    drums="kit", mix=dict(bass=-3, comp=-10, pad=-12, double=-9, bell=-6, drums=-5),
                    xmas=dict(sleigh=0.6, glock=0.0, bells=0.6, pad=0.0)),
    "16bit":   dict(lead=81, bass=33, bass_pat="eighths", comp=4, comp_pat="stabs", pad=50, double=9, drums="kit",
                    mix=dict(bass=-3, comp=-8, pad=-11, double=-8, bell=-5, drums=-4),
                    xmas=dict(sleigh=0.8, glock=0.8, bells=0.8, pad=0.8)),
    "80s":     dict(lead=63, bass=38, bass_pat="eighths", comp=5, comp_pat="hold", pad=50, double=9, drums="80s",
                    mix=dict(bass=-3, comp=-8, pad=-10, double=-8, bell=-4, drums=-3),
                    xmas=dict(sleigh=0.8, glock=0.8, bells=1.0, pad=1.0)),
    "cny":     dict(lead=40, bass=32, bass_pat="down", comp=107, comp_pat="koto", pad=48, double=9, drums="cny",
                    mix=dict(bass=-5, comp=-8, pad=-12, double=-10, bell=-6, drums=-7),
                    xmas=dict(sleigh=0.5, glock=0.5, bells=0.6, pad=0.6)),
    "jazz":    dict(lead=11, bass=32, bass_pat="walk", comp=4, comp_pat="charleston", pad=None, double=8, drums="swing",
                    swing=0.64, mix=dict(bass=-2, comp=-9, pad=-12, double=-10, bell=-6, drums=-7),
                    xmas=dict(sleigh=0.4, glock=0.5, bells=0.5, pad=0.0)),
    "lounge":  dict(lead=11, bass=32, bass_pat="walk", comp=4, comp_pat="harp", pad=48, double=73, drums="swing",
                    swing=0.58, mix=dict(bass=-4, comp=-9, pad=-10, double=-8, bell=-6, drums=-8),
                    xmas=dict(sleigh=0.5, glock=0.4, bells=0.5, pad=0.9)),
    # the CD changer of a Chinese American restaurant, about 1990: soprano sax over an FM
    # electric piano, synthesised strings holding the chords, a pan flute doubling, soft kit
    "cdchanger": dict(lead=64, bass=38, bass_pat="eighths", comp=5, comp_pat="hold", pad=50, double=75, drums="80s",
                    mix=dict(bass=-4, comp=-8, pad=-7, double=-9, bell=-6, drums=-6),
                    xmas=dict(sleigh=0.4, glock=0.5, bells=0.6, pad=1.0)),
    # Jiangnan Sizhu, "silk and bamboo": a guzheng rippling under a dizi, and no kit at all
    "teahouse": dict(lead=73, bass=32, bass_pat="down", comp=107, comp_pat="harp", pad=48, double=46, drums="none",
                    mix=dict(bass=-7, comp=-6, pad=-11, double=-10, bell=-8, drums=-12),
                    xmas=dict(sleigh=0.2, glock=0.2, bells=0.4, pad=0.6)),
    "rock":    dict(lead=30, bass=34, bass_pat="eighths", comp=30, comp_pat="power", pad=None, double=9, drums="rock",
                    mix=dict(bass=-3, comp=-6, pad=-12, double=-8, bell=-4, drums=-2),
                    xmas=dict(sleigh=0.7, glock=0.6, bells=0.8, pad=0.0)),
}
DEFAULTS = dict(style="classic", restyle="auto", melody="auto", bass="auto", transpose=0, tempo=1.0, verses=None,
                intro_bars=None, max_seconds=170, phrase_bars=8, stereo=False, level=0.0, lead_octave=0,
                keep_bends=False, mix=None, targets=None)
XMAS_DEFAULTS = dict(amount=1.0, sleigh=None, glock=None, bells=None, pad=None, ritard=1.0, hold=1.0)
NAMES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]


class Part:
    def __init__(self, role, ch, prog, notes=None, target=None, group=None, key=None):
        self.role, self.ch, self.prog = role, ch, prog
        self.key = key or role            # which instrument of the style this is on each device
        self.notes = notes or []          # [start, end, pitch, vel] in beats
        self.target = target              # dB relative to the melody; None = keep the source balance
        self.group = group
        self.vol = 100
        self.pan = 64
        self.prio = PRIO_SLEIGH if role == "sleigh" else ch

    def note_prio(self, pitch):
        if self.ch != 9:
            return self.prio
        return 2 if pitch <= 40 else PRIO_SLEIGH if pitch >= 82 else 9


# ---------------------------------------------------------------- reading and roles

def describe(m, path):
    L = ["source %s: format %d, %d track(s), %d ticks per quarter, %d notes, %.1f s" % (
        os.path.relpath(path, ROOT), m.format, m.ntracks, m.ppq, len(m.notes), m.seconds(m.end_tick))]
    by = defaultdict(list)
    for n in m.notes:
        by[n.chan].append(n)
    for ch in sorted(by):
        ns = by[ch]
        progs = Counter(n.prog for n in ns).most_common(2)
        L.append("  channel %2d: %4d notes, pitch %d-%d (mean %.0f), %s" % (
            ch + 1, len(ns), min(n.pitch for n in ns), max(n.pitch for n in ns), sum(n.pitch for n in ns) / len(ns),
            "drums" if ch == 9 else "program " + " and ".join(str(p + 1) for p, _ in progs)))
    L.append("  tempo events: %d (first %.1f bpm); time signatures: %s; pitch bends: %d; controllers: %d; system messages: %d" % (
        len(m.tempos), 60e6 / (m.tempos[0][1] if m.tempos else 500000),
        ", ".join("%d/%d at beat %g" % (n, d, t / m.ppq) for t, n, d in m.timesigs[:4]) or "none (4/4 assumed)",
        len(m.bends), len(m.controls), m.sysex))
    if m.texts:
        L.append("  text in the file: " + " | ".join(dict.fromkeys(m.texts))[:400])
    flags = [t for t in m.texts if any(k in t.lower() for k in ("copyright", "(c)", "\xa9", "all rights", "publish", "sequenced by"))]
    if flags:
        L.append("  NOTE: the file carries a copyright or credit notice: check that this tune may be shipped: " + " | ".join(flags)[:300])
    return L


def mono_ratio(ns):
    ev = sorted([(n[0], 1) for n in ns] + [(n[1], -1) for n in ns])
    cur, last, one, tot = 0, 0, 0.0, 0.0
    for t, d in ev:
        if cur >= 1:
            tot += t - last
            if cur == 1:
                one += t - last
        cur += d
        last = t
    return one / tot if tot else 0


def pick_roles(parts, cfg, total):
    """parts: {chan: [notes]} without drums -> (melody chan, bass chan or None)."""
    def chosen(key):
        v = cfg[key]
        if isinstance(v, int):
            if v - 1 not in parts:
                raise SystemExit("settings: %s channel %d has no notes" % (key, v))
            return v - 1
        return None
    mel, bass = chosen("melody"), chosen("bass")
    stats = {}
    for ch, ns in parts.items():
        cover = sum(n[1] - n[0] for n in ns) / max(total, 1)
        stats[ch] = (sum(n[2] for n in ns) / len(ns), mono_ratio(ns), min(cover, 1.0), len(ns))
    if mel is None:
        cand = {ch: (s[0] - 40) * (0.3 + s[1]) * (0.2 + s[2]) for ch, s in stats.items() if s[3] >= 8}
        if not cand:
            raise SystemExit("no melody found: set \"melody\" to a channel number")
        mel = max(cand, key=cand.get)
    if bass is None and cfg["bass"] == "auto":
        cand = [ch for ch, s in stats.items() if ch != mel and s[0] < 50 and s[1] > 0.7 and s[3] >= 8]
        bass = min(cand, key=lambda ch: stats[ch][0]) if cand else None
    return mel, bass


def skyline(ns):
    """The top line of a part: one note at a time, the highest of those that start together."""
    out = []
    for n in sorted(ns, key=lambda n: (n[0], -n[2])):
        if out and abs(n[0] - out[-1][0]) < 0.03:
            continue
        if out and out[-1][1] > n[0]:
            out[-1][1] = n[0]
        out.append(list(n))
    return [n for n in out if n[1] - n[0] > 0.02]


TEMPLATES = [("", (0, 4, 7)), ("m", (0, 3, 7))]


def find_chords(notes, total, slot):
    """notes: every pitched note -> [(start, end, root, quality)] one per slot of `slot` beats."""
    out, prev = [], None
    nslots = int(math.ceil(total / slot - 1e-6))
    for i in range(nslots):
        a, b = i * slot, (i + 1) * slot
        w = [0.0] * 12
        low, lowp = None, 999
        for n in notes:
            ov = min(n[1], b) - max(n[0], a)
            if ov > 0:
                w[n[2] % 12] += ov * (1.5 if n[0] - a < 0.05 else 1.0)
                if n[2] < lowp and ov > slot * 0.3:
                    low, lowp = n[2] % 12, n[2]
        if low is not None:
            w[low] += slot * 0.8
        best, bs = None, 0.0
        tot = sum(w)
        for root in range(12):
            for q, iv in TEMPLATES:
                s = sum(w[(root + k) % 12] for k in iv) + 0.4 * w[root] - 0.6 * (tot - sum(w[(root + k) % 12] for k in iv))
                if w[(root + iv[1]) % 12] == 0 and w[(root + 7) % 12] == 0:
                    s -= slot * 0.5
                if s > bs:
                    best, bs = (root, q), s
        if best is None or tot < slot * 0.3:
            best = prev
        out.append([a, b, best])
        prev = best or prev
    first = next((c[2] for c in out if c[2]), (0, ""))
    for c in out:                       # slots before the first chord take it
        if c[2] is None:
            c[2] = first
        first = c[2]
    return [(a, b, c[0], c[1]) for a, b, c in out]


def chord_at(chords, t):
    for a, b, r, q in chords:
        if a - 1e-6 <= t < b - 1e-6:
            return r, q
    return chords[-1][2], chords[-1][3]


def tones(root, q):
    return [root % 12, (root + (3 if q.startswith("m") else 4)) % 12, (root + 7) % 12]


def near(pc, ref):
    """the pitch with pitch class pc nearest to ref"""
    p = ref - (ref % 12) + pc
    return min((p - 12, p, p + 12), key=lambda x: abs(x - ref))


def voicing(root, q, centre=62):
    """three chord notes close to `centre`, low to high"""
    return sorted(near(pc, centre + d) for pc, d in zip(tones(root, q), (-3, 0, 3)))


# ---------------------------------------------------------------- the band (full restyle)

def gen_bass(kind, chords, a, b, bpb, v_last):
    out = []
    t = a
    while t < b - 1e-6:
        beat = int(round(t - a)) % bpb
        r, q = chord_at(chords, t)
        tn = tones(r, q)
        root = near(r, 40)
        if root < 33:
            root += 12
        if kind == "down":
            if beat == 0:
                out.append([t, t + min(bpb, 2) * 0.9, root, 96])
            elif bpb == 4 and beat == 2:
                out.append([t, t + 1.6, near(tn[2], root + (7 if root < 40 else -5)), 84])
        elif kind == "eighths":
            for k in range(2):
                out.append([t + k * 0.5, t + k * 0.5 + 0.42, root, 100 if k == 0 else 84])
        elif kind == "bounce":
            out.append([t, t + 0.42, root, 100])
            out.append([t + 0.5, t + 0.92, root + 12, 80])
        elif kind == "walk":
            nr, _ = chord_at(chords, t + 1)
            seq = [root, near(tn[1], root + 4), near(tn[2], root + 7), near(nr, root + 6) + (1 if (beat + int(t)) % 2 else -1)]
            p = seq[beat % 4] if bpb == 4 else seq[min(beat, 2)]
            if chord_at(chords, t) != chord_at(chords, t - 1) and beat:
                p = root
            out.append([t, t + 0.9, p, 96 if beat % 2 == 0 else 88])
        t += 1
    return out


def gen_comp(kind, chords, a, b, bpb, level):
    out = []
    if kind == "hold":
        for ca, cb, r, q in chords:
            lo, hi = max(a, ca), min(b, cb)
            if hi - lo > 0.1:
                for p in voicing(r, q, 62):
                    out.append([lo, hi - 0.05, p, 80])
        return out
    t = a
    while t < b - 1e-6:
        beat = int(round(t - a)) % bpb
        r, q = chord_at(chords, t)
        vc = voicing(r, q, 62)
        if kind == "harp":          # eighth notes rising and falling through the chord, left ringing
            run = [vc[0], vc[1], vc[2], vc[0] + 12, vc[2], vc[1]]
            for k in range(2):
                p = run[(beat * 2 + k) % len(run)]
                out.append([t + k * 0.5, t + k * 0.5 + 0.48, p, 84 if k == 0 and beat == 0 else 70])
        elif kind == "arp16":       # one voice running up the chord in sixteenths, like a three-channel sound chip
            run = [vc[0], vc[1], vc[2], vc[0] + 12]
            for k in range(4):
                out.append([t + k * 0.25, t + k * 0.25 + 0.2, run[k] + 12, 80 if k == 0 else 66])
        elif kind == "stabs":       # chords on the off beats
            if (bpb == 4 and beat in (1, 3)) or (bpb != 4 and beat >= 1):
                for p in vc:
                    out.append([t, t + 0.45, p, 84])
        elif kind == "charleston":  # beat 1 and the "and" of 2
            if beat == 0:
                for p in vc[:3]:
                    out.append([t, t + 0.8, p, 78])
            elif beat == 1 and bpb == 4:
                for p in vc[:3]:
                    out.append([t + 0.5, t + 0.9, p, 70])
            elif beat == 2 and bpb == 3:
                for p in vc[:3]:
                    out.append([t, t + 0.5, p, 66])
        elif kind == "power":       # root and fifth in eighths
            root = near(r, 45)
            for k in range(2):
                for p in (root, root + 7):
                    out.append([t + k * 0.5, t + k * 0.5 + (0.4 if level > 1 else 0.3), p, 96 if k == 0 else 80])
        elif kind == "koto":        # root, fifth, octave, fifth: nothing that leaves a five-note scale
            root = near(r, 57)
            run = [root, root + 7, root + 12, root + 7]
            for k in range(2):
                out.append([t + k * 0.5, t + k * 0.5 + 0.45, run[(beat * 2 + k) % 4], 84 if k == 0 else 68])
        t += 1
    return out


def gen_drums(kind, a, b, bpb, first, last, level):
    """one section [a, b).  first/last: the first and last section of the tune; level 0..2."""
    out = []

    def hit(t, note, vel):
        out.append([t, t + 0.1, note, max(1, min(127, int(vel)))])
    if kind == "none":
        return out
    nbars = int(round((b - a) / bpb))
    for bar in range(nbars):
        t0 = a + bar * bpb
        fill = bar == nbars - 1 and level >= 1 and kind in ("rock", "80s", "kit")
        for beat in range(bpb):
            t = t0 + beat
            back = (beat in (1, 3)) if bpb == 4 else (beat == bpb - 1)
            down = beat == 0 or (bpb == 4 and beat == 2)
            if kind in ("kit", "rock", "80s"):
                if down:
                    hit(t, KICK, 110 if beat == 0 else 100)
                if kind == "rock" and bpb == 4 and beat == 2 and level >= 1:
                    hit(t + 0.5, KICK, 92)
                if back and not (fill and beat == bpb - 1):
                    hit(t, ESNARE if kind == "80s" else SNARE, 104)
                    if kind == "80s":
                        hit(t, CLAP, 90)
                if not fill or beat < bpb - 1:
                    hit(t, HAT, 78)
                    if level >= 1:
                        hit(t + 0.5, HAT, 58)
                if fill and beat == bpb - 1:
                    toms = (TOM_H, TOM_M, TOM_L, TOM_L) if kind == "80s" else (SNARE, SNARE, SNARE, SNARE)
                    for k in range(4):
                        hit(t + k * 0.25, toms[k], 84 + k * 8)
            elif kind == "swing":
                hit(t, RIDE, 84 if down else 72)
                if back:
                    hit(t, PEDAL, 80)
                    hit(t + 0.5, RIDE, 60)          # the skip note; swing moves it later
            elif kind == "cny":
                hit(t, WOOD_H if beat == 0 else WOOD_L, 86 if beat == 0 else 62)
        if bar == 0 and kind in ("kit", "rock", "80s") and (level >= 1 or first):
            hit(t0, CRASH, 96)
        if bar == 0 and kind == "cny" and level >= 1:
            hit(t0, CHINA, 90)
    return out


# ---------------------------------------------------------------- the Christmas layer

def sleigh_bells(a, b, bpb, amount, busy):
    out = []
    t = a
    while t < b - 1e-6:
        beat = int(round(t - a)) % bpb
        v = (70 + 40 * amount) * (1.0 if beat == 0 else 0.8)
        out.append([t, t + 0.1, SLEIGH, int(v)])
        if busy and amount >= 0.7:
            out.append([t + 0.5, t + 0.6, SLEIGH, int(v * 0.6)])
        t += 1
    return out


def double_melody(line, amount, kind, octave=12, top=101):
    out = []
    for s, e, p, v in line:
        if kind == "echo":                       # the same line again, a dotted eighth later and quieter
            out.append([s + 0.75, min(e + 0.75, s + 0.75 + max(0.2, e - s)), p, int(v * 0.8)])
            continue
        on_grid = abs(s * 2 - round(s * 2)) < 0.05
        if e - s < 0.4 and not on_grid:          # leave fast passing notes to the lead
            continue
        q = p + octave
        while q > top:
            q -= 12
        out.append([s, s + min(e - s, 1.0), q, int(60 + 45 * amount)])
    return out


def pad_part(chords, a, b, amount, centre=60):
    out, cur = [], None
    for ca, cb, r, q in chords:
        lo, hi = max(a, ca), min(b, cb)
        if hi - lo < 0.1:
            continue
        vc = voicing(r, q, centre)
        if cur and cur[2] == vc and abs(cur[1] - lo) < 1e-6:
            cur[1] = hi                           # same chord again: keep it sounding
            continue
        if cur:
            for p in cur[2]:
                out.append([cur[0], cur[1] - 0.05, p, int(60 + 30 * amount)])
        cur = [lo, hi, vc]
    if cur:
        for p in cur[2]:
            out.append([cur[0], cur[1] - 0.05, p, int(60 + 30 * amount)])
    return out


def bell_hits(chords, starts, amount):
    out = []
    for t in starts:
        r, _ = chord_at(chords, t)
        out.append([t, t + 1.5, near(r, 67), int(70 + 40 * amount)])
    return out


# ---------------------------------------------------------------- arranging

def arrange(cfg, m, R):
    st = STYLES[cfg["style"]]
    xm = dict(XMAS_DEFAULTS, **cfg.get("christmas", {}))
    amt = xm["amount"]

    def x(key):
        v = xm[key] if xm[key] is not None else st["xmas"][key]
        return max(0.0, min(1.0, v * amt))

    if len(m.timesigs) > 1 and len(set((n, d) for _, n, d in m.timesigs)) > 1:
        R.append("NOTE: the time signature changes; bar lines follow the first one only")
    num, den = (m.timesigs[0][1], m.timesigs[0][2]) if m.timesigs else (4, 4)
    bpb = cfg.get("beats_per_bar") or (num * 4.0 / den)       # bar length in quarter notes
    bpb = int(round(bpb)) if abs(bpb - round(bpb)) < 1e-6 else bpb
    scale = 1.0 / m.ppq
    tr = cfg["transpose"]
    src = defaultdict(list)                        # chan -> [start, end, pitch, vel]
    prog = {}
    for n in m.notes:
        p = n.pitch + (0 if n.chan == 9 else tr)
        if 0 <= p <= 127:
            src[n.chan].append([n.start * scale, n.end * scale, p, n.vel])
    for ch in src:
        prog[ch] = Counter(n.prog for n in m.notes if n.chan == ch).most_common(1)[0][0]
    if not any(ch != 9 for ch in src):
        raise SystemExit("the file has no pitched notes")
    first = min(n[0] for ns in src.values() for n in ns)
    lead_in = math.floor(first / bpb + 1e-6) * bpb   # whole empty bars at the start are dropped
    for ns in src.values():
        for n in ns:
            n[0] -= lead_in
            n[1] -= lead_in
    tempos = [((max(0, tk * scale - lead_in)), 60e6 / us * cfg["tempo"]) for tk, us in (m.tempos or [(0, 500000)])]
    if tempos[0][0] > 0:
        tempos.insert(0, (0.0, tempos[0][1] if lead_in else 120.0 * cfg["tempo"]))
    tempos = [t for i, t in enumerate(tempos) if i == len(tempos) - 1 or tempos[i + 1][0] > t[0]]
    last_end = max(n[1] for ns in src.values() for n in ns)
    body = math.ceil(last_end / bpb - 0.02) * bpb   # the supplied tune, in whole bars

    def secs_of(beats):
        t, prev_b, prev_bpm = 0.0, 0.0, tempos[0][1]
        for b, bpm in tempos[1:]:
            if b >= beats:
                break
            t += (b - prev_b) * 60.0 / prev_bpm
            prev_b, prev_bpm = b, bpm
        return t + (beats - prev_b) * 60.0 / prev_bpm

    pitched = {ch: ns for ch, ns in src.items() if ch != 9}
    mel_ch, bass_ch = pick_roles(pitched, cfg, body)
    restyle = cfg["restyle"]
    if restyle == "auto":
        restyle = "full" if len(pitched) <= 2 and 9 not in src else "light"
    if restyle == "full" and not isinstance(bpb, int):
        raise SystemExit("a bar of %g quarter notes cannot be restyled: use \"restyle\": \"light\"" % bpb)
    R.append("melody: channel %d; bass: %s; restyle: %s; style: %s; %s beats to the bar; %d bars, %.1f s as supplied" % (
        mel_ch + 1, "channel %d" % (bass_ch + 1) if bass_ch is not None else "none found", restyle, cfg["style"], bpb,
        round(body / bpb), secs_of(body)))
    slot = bpb if bpb in (2, 3) else bpb / 2.0
    chords1 = find_chords([n for ns in pitched.values() for n in ns], body, slot)
    line1 = skyline(pitched[mel_ch])
    for n in line1:
        n[2] += 12 * cfg["lead_octave"]
    R.append("chords found: " + " ".join("%s%s" % (NAMES[r], q) for _, _, r, q in chords1[:24]) + (" ..." if len(chords1) > 24 else ""))
    phrase = cfg["phrase_bars"] * bpb
    parts = {}
    busy = bpb in (2, 4) and tempos[0][1] < 150

    def shift(ns, d):
        return [[n[0] + d, n[1] + d, n[2], n[3]] for n in ns]

    if restyle == "full":
        one = secs_of(body)
        verses = cfg["verses"] or max(1, min(6, int(round(110.0 / one))))
        intro = cfg["intro_bars"]
        if intro is None:
            intro = 2 if bpb >= 3 else 4
        intro = min(intro, int(body / bpb)) * bpb
        while verses > 1 and (intro + verses * body + bpb) * 60.0 / tempos[0][1] > cfg["max_seconds"]:
            verses -= 1
        tempos = [(0.0, tempos[0][1])]                 # one tempo; the ending adds the ritard
        # the last verse stops with the tune's last note; empty bars after it are only for the turn-round
        mel_end = math.ceil(max(n[1] for n in line1) / bpb - 0.02) * bpb
        total = intro + (verses - 1) * body + mel_end
        chords = [(a + intro + v * body, b + intro + v * body, r, q) for v in range(verses) for a, b, r, q in chords1]
        ichords = [(a - (body - intro), b - (body - intro), r, q) for a, b, r, q in chords1 if a >= body - intro - 1e-6]
        chords = ichords + chords
        lead, bass, comp, drums, double, pad, bell, sleigh = [], [], [], [], [], [], [], []
        # introduction: the last line of the tune on the doubling instrument, over the pad
        tail = [n for n in line1 if n[0] >= body - intro - 1e-6]
        dk = st.get("double_kind", "bells")
        if intro:
            if dk == "echo":
                lead += shift(tail, -(body - intro))
            else:
                double += double_melody(shift(tail, -(body - intro)), 1.0, "bells", 0 if min([n[2] for n in tail] or [60]) >= 67 else 12)
            if st["pad"] is not None:
                pad += pad_part(chords, 0, intro, 0.6)
            else:
                comp += gen_comp(st["comp_pat"], chords, 0, intro, bpb, 0)
            if x("sleigh") > 0:
                sleigh += sleigh_bells(0, intro, bpb, x("sleigh") * 0.7, False)
        for v in range(verses):
            a, b = intro + v * body, intro + (v + 1) * body
            lvl = 0 if verses > 1 and v == 0 else (2 if v == verses - 1 and verses > 2 else 1)
            lead += shift(line1, a)
            bass += gen_bass(st["bass_pat"], chords, a, b, bpb, v == verses - 1)
            comp += gen_comp(st["comp_pat"], chords, a, b, bpb, lvl)
            drums += gen_drums(st["drums"], a, b, bpb, v == 0, v == verses - 1, lvl)
            if x("sleigh") > 0:
                sleigh += sleigh_bells(a, b, bpb, x("sleigh") * (0.7 if lvl == 0 else 1.0), busy and lvl >= 1)
            if dk == "echo":
                if lvl >= 1:
                    double += double_melody(shift(line1, a), 1.0, "echo")
            elif x("glock") > 0 and (lvl >= 1 or verses == 1):
                double += double_melody(shift(line1, a), x("glock"), "bells")
            if st["pad"] is not None and x("pad") > 0 and (lvl >= 1 or verses == 1):
                pad += pad_part(chords, a, b, x("pad"))
            if x("bells") > 0:
                starts = [a] if lvl >= 1 else []
                if lvl == 2 or (verses <= 2 and lvl >= 1):
                    starts += [a + k * phrase for k in range(1, int(math.ceil(body / phrase)))]
                bell += bell_hits(chords, [t for t in starts if t < b - 1e-6], x("bells") * (0.8 if x("bells") < 0.5 else 1.0))
        for lst in (lead, bass, comp, drums, double, pad, bell, sleigh):      # nothing after the last bar
            lst[:] = [[n[0], min(n[1], total), n[2], n[3]] for n in lst if n[0] < total - 1e-6]
        chords = [c for c in chords if c[0] < total - 1e-6]
        if dk == "echo" and x("glock") > 0:          # chip tapes: glockenspiel only on the last verse, if asked for
            parts["glock"] = Part("double", CH_EXTRA, 9, double_melody(shift(line1, intro + (verses - 1) * body), x("glock"), "bells"), st["mix"]["double"], key="glock")
        parts["lead"] = Part("lead", CH_LEAD, st["lead"], lead, 0.0)
        parts["bass"] = Part("bass", CH_BASS, st["bass"], bass, st["mix"]["bass"])
        parts["double"] = Part("double", CH_DOUBLE, st["double"], double, st["mix"]["double"])
        parts["bell"] = Part("bell", CH_BELL, 14, bell, st["mix"]["bell"])
        parts["comp"] = Part("comp", CH_COMP, st["comp"], comp, st["mix"]["comp"])
        parts["drums"] = Part("drums", CH_DRUMS, 0, drums, st["mix"]["drums"])
        parts["sleigh"] = Part("sleigh", CH_DRUMS, 0, sleigh, st["mix"].get("sleigh", -10))
        parts["pad"] = Part("pad", CH_PAD, st["pad"] if st["pad"] is not None else 48, pad, st["mix"]["pad"])
        R.append("arrangement: %d-bar introduction, %d verse(s) of %d bars" % (round(intro / bpb), verses, round(body / bpb)))
    else:
        total = body
        chords = chords1
        limit = cfg["max_seconds"]
        if secs_of(total) > limit:                    # too long for a tape side: stop at the last whole phrase that fits
            while total > phrase and secs_of(total) > limit - 6:
                total -= phrase if total % phrase == 0 else total % phrase
            R.append("NOTE: cut to %d bars (%.1f s) to stay under %d s; set \"max_seconds\" or \"phrase_bars\" to move the cut" % (
                round(total / bpb), secs_of(total), limit))
            for ns in src.values():
                ns[:] = [[n[0], min(n[1], total), n[2], n[3]] for n in ns if n[0] < total - 1e-6]
            chords = [c for c in chords if c[0] < total - 1e-6]
            line1 = [n for n in line1 if n[0] < total - 1e-6]
            tempos = [t for t in tempos if t[0] < total]
        # channel priorities: melody, bass, then the other parts by how much they play
        others = sorted((ch for ch in pitched if ch not in (mel_ch, bass_ch)),
                        key=lambda ch: -sum(n[1] - n[0] for n in pitched[ch]))
        parts["lead"] = Part("lead", CH_LEAD, prog[mel_ch], pitched[mel_ch], None, "source")
        srcvol = {}
        for tk, ch, cc, val in m.controls:           # the supplied balance: each channel's first volume setting
            if cc == 7 and ch not in srcvol:
                srcvol[ch] = max(1, val)
        chan_of = {"lead": mel_ch, "bass": bass_ch}
        if bass_ch is not None:
            parts["bass"] = Part("bass", CH_BASS, prog[bass_ch], pitched[bass_ch], None, "source")
        free = [2, 3, 4, 5, 6, 7, 8, 15]      # the supplied parts take the important channels; what we add sits above
        for i, ch in enumerate(others):
            if i >= len(free):
                R.append("NOTE: more parts than channels: channel %d (%d notes) left out" % (ch + 1, len(pitched[ch])))
                continue
            parts["part%d" % (ch + 1)] = Part("source", free[i], prog[ch], pitched[ch], None, "source")
            chan_of["part%d" % (ch + 1)] = ch
        bank = fm_patches.bank()
        drums = [n for n in src.get(9, []) if 128 + n[2] in bank]
        lost = len(src.get(9, [])) - len(drums)
        if lost:
            R.append("NOTE: %d drum notes have no FM instrument and were dropped" % lost)
        added = []
        if x("sleigh") > 0:
            added += sleigh_bells(0, total, bpb, x("sleigh"), False)
        parts["drums"] = Part("drums", CH_DRUMS, 0, drums, None, "source")
        chan_of["drums"] = 9
        for k, ch in chan_of.items():
            if k in parts:
                parts[k].vol = srcvol.get(ch, 100)
        parts["sleigh"] = Part("sleigh", CH_DRUMS, 0, added, st["mix"].get("sleigh", -10))
        if x("glock") > 0:
            parts["double"] = Part("double", 12, st["double"] if st.get("double_kind") != "echo" else 9,
                                   double_melody(line1, x("glock"), "bells"), st["mix"]["double"],
                                   key="glock" if st.get("double_kind") == "echo" else "double")
        if x("pad") > 0:
            parts["pad"] = Part("pad", CH_PAD, st["pad"] if st["pad"] is not None else 48,
                                pad_part(chords, min(phrase, total / 2), total, x("pad")), st["mix"]["pad"])
        if x("bells") > 0:
            starts = [k * phrase for k in range(1, int(math.ceil(total / phrase)))]
            parts["bell"] = Part("bell", 13, 14, bell_hits(chords, starts, x("bells")), st["mix"]["bell"])
    for k in [k for k, p in parts.items() if not p.notes]:
        del parts[k]

    # ---- the ending: slow down through the last bar, hold the last chord, a bell on top
    rit, hold = xm["ritard"] * min(1.0, amt + 0.5), xm["hold"]
    end = total
    r, q = chord_at(chords, total - 0.01)
    extra = (2.0 + 2.0 * hold) if hold > 0 else 0.0
    if extra:
        for p in parts.values():
            if p.role in ("drums", "sleigh"):
                continue
            tail = [n for n in p.notes if n[1] >= total - 0.3]
            if p.role in ("lead", "bass", "pad", "source"):
                for n in tail:
                    n[1] = total + extra
        if x("bells") > 0 or restyle == "full":
            parts.setdefault("bell", Part("bell", CH_BELL if restyle == "full" else 13, 14, [], st["mix"]["bell"])).notes.append(
                [total, total + extra, near(r, 67), 110])
            parts["bell"].notes.append([total, total + extra, near(r, 55), 100])
        if "double" in parts and st.get("double_kind") != "echo":
            vc = voicing(r, q, 84)
            for k, pch in enumerate(vc + [vc[0] + 12]):          # a last rising figure
                parts["double"].notes.append([total + k * 0.5, total + k * 0.5 + 1.0, pch, 90])
        if restyle == "full":
            if parts.get("comp"):
                for pch in voicing(r, q, 62):
                    parts["comp"].notes.append([total, total + extra, pch, 84])
            if parts.get("bass"):
                parts["bass"].notes.append([total, total + extra, near(r, 38), 100])
            if parts.get("pad"):
                for pch in voicing(r, q, 60):
                    parts["pad"].notes.append([total, total + extra, pch, 80])
            if parts.get("drums") and st["drums"] in ("kit", "rock", "80s"):
                parts["drums"].notes += [[total, total + 0.1, CRASH, 110], [total, total + 0.1, KICK, 110]]
        end = total + extra
    if rit > 0:
        base = [bpm for b, bpm in tempos if b <= total - bpb][-1] if any(b <= total - bpb for b, _ in tempos) else tempos[0][1]
        tempos = [t for t in tempos if t[0] < total - bpb]
        steps = int(bpb * 2)
        for k in range(steps + 1):
            tempos.append((total - bpb + k * bpb / steps, base * (1.0 - 0.28 * rit * (k / steps) ** 1.5)))
    # swing: the off-beat eighths move later
    sw = st.get("swing") if restyle == "full" else None
    if sw:
        def swung(t):
            f = t - math.floor(t)
            return math.floor(t) + (f / 0.5 * sw if f < 0.5 else sw + (f - 0.5) / 0.5 * (1 - sw))
        for p in parts.values():
            for n in p.notes:
                n[0], n[1] = swung(n[0]), max(swung(n[0]) + 0.05, swung(n[1]))
    if cfg["stereo"]:
        for k, pan in (("comp", 20), ("double", 108)):
            if k in parts:
                parts[k].pan = pan
    for k, db in (cfg["mix"] or {}).items():          # per-tune balance: dB relative to the melody
        if k not in parts:
            raise SystemExit("settings: \"mix\" names a part this tune does not have: %s (parts: %s)" % (k, ", ".join(parts)))
        if k != "lead":
            parts[k].target = db
    return parts, tempos, end, bpb, restyle


# ---------------------------------------------------------------- voices

def budget(parts, R, core_cap):
    """Never more than core_cap notes at once on the essential parts (priority up to 9: channels
    1-10 without the sleigh bells) and ALL_VOICES in all.  Priorities are the driver's.  The least
    important sounding note gives way (it is cut short), or the new note is left out."""
    ev = []
    for name, p in parts.items():
        for n in p.notes:
            n[:] = n[:4]
            if n[1] - n[0] < 0.04:
                n[1] = n[0] + 0.04
            ev.append((n[0], p.note_prio(n[2]), n, p))
    ev.sort(key=lambda e: (e[0], e[1]))
    active = []                                    # (note, part, priority)
    cut = Counter()
    dropped = Counter()
    gone = set()
    for t, pr, n, p in ev:
        active = [v for v in active if v[0][1] > t + 1e-6]
        for cap, sel in ((core_cap, lambda c: c <= 9), (ALL_VOICES, lambda c: True)):
            if not sel(pr):
                continue
            while sum(1 for v in active if sel(v[2])) >= cap:
                victims = [v for v in active if sel(v[2]) and v[2] >= pr]
                if not victims:
                    break
                vic = max(victims, key=lambda v: (v[2], -v[0][0]))
                if vic[2] == pr and vic[0][0] > t - 0.26:   # a chord of the same part: leave the new note out instead
                    break
                vic[0][1] = t
                cut[vic[1].role] += 1
                active.remove(vic)
            if sum(1 for v in active if sel(v[2])) >= cap:
                gone.add(id(n))
                dropped[p.role] += 1
                break
        if id(n) not in gone:
            active.append((n, p, pr))
    for p in parts.values():
        p.notes = [n for n in p.notes if id(n) not in gone and n[1] - n[0] > 0.02]
    if cut or dropped:
        R.append("voice budget (%d essential, %d in all): notes cut short: %s; notes left out: %s" % (
            core_cap, ALL_VOICES, dict(cut) or "none", dict(dropped) or "none"))
    else:
        R.append("voice budget: fits as written (at most %d notes at once on the essential parts, %d in all)" % (core_cap, ALL_VOICES))


# ---------------------------------------------------------------- writing

def target_plan(parts, cfg):
    """What every part is on each of the four devices.
    -> {target: dict(kit, reverb, rows=[dict(name, ch, out, wide, prog, bank, vol, pan, rev, cho, tr, mute)], drums={from: to})}"""
    st = STYLES[cfg["style"]]
    ds = devices.STYLE[cfg["style"]]
    user = cfg["targets"] or {}
    lead = parts.get("lead")
    plan = {}
    for t in devices.TARGETS:
        u = user.get(t, {})
        up = u.get("parts", {})
        for k in up:
            if k not in parts:
                raise SystemExit("settings: targets.%s names a part this tune does not have: %s (parts: %s)" % (t, k, ", ".join(parts)))
        rows, seen = [], {}
        # levels on the MIDI devices cannot be measured here: each part's level relative to the melody as decided for FM
        rel = {}
        for name, p in parts.items():
            if p.target is not None:
                rel[name] = p.target
            elif name == "lead" or lead is None:
                rel[name] = 0.0
            else:
                rel[name] = 40 * math.log10(max(p.vol, 1) / max(lead.vol, 1)) if p.group == "source" and not cfg["mix"] else 0.0
        top = max(rel.values())
        nxt = 1                                   # MT-32: melodic parts take device channels 2-9 in order of importance
        for name, p in sorted(parts.items(), key=lambda kv: kv[1].prio):
            o = up.get(name, {})
            if p.ch in seen:                      # parts that share the drum channel are one row
                continue
            seen[p.ch] = name
            fixed = p.group != "source"           # one of our own parts: the style says what it is on each device
            row = dict(name=name, ch=p.ch, out=p.ch, wide=0, prog=p.prog, bank=0, vol=int(round(p.vol)), pan=64, rev=0, cho=0, tr=0,
                       mute=bool(o.get("mute")))
            if t in ("opl2", "opl3"):
                row["pan"] = p.pan
                if t == "opl3" and p.ch != 9 and p.role not in ("lead", "bass"):
                    row["wide"] = 1               # two-voice instruments spread across the speakers
            else:
                row["vol"] = max(1, min(127, int(round(112 * 10 ** ((rel[name] - top) / 40.0)))))
                row["pan"] = devices.PAN.get(p.key, 52 if len(rows) % 2 else 76)
                rv, ch_ = devices.SC55_SENDS.get(p.key, devices.SC55_SENDS["source"])
                row["rev"], row["cho"] = int(rv * ds["dry"]), ch_
                if p.ch == 9:
                    row["vol"] = max(1, min(127, int(round(112 * 10 ** ((max(rel.get("drums", -99), rel.get("sleigh", -99)) - top) / 40.0)))))
                elif t == "sc55":
                    if fixed and p.key in ds["sc55"]:
                        row["prog"], row["bank"] = ds["sc55"][p.key]
                else:
                    row["prog"] = ds["mt32"][p.key] if fixed and p.key in ds["mt32"] else devices.GM_TO_MT32[p.prog]
                    if p.ch != 9:
                        if nxt > 8 and not row["mute"]:
                            row["mute"] = True
                            row["note"] = "no part left on the MT-32 (8 melodic parts)"
                        else:
                            row["out"] = nxt
                            nxt += 0 if row["mute"] else 1
            for k, v in o.items():
                if k == "program":
                    row["prog"] = int(v) - 1
                elif k in ("bank", "pan", "transpose", "wide"):
                    row[{"transpose": "tr"}.get(k, k)] = int(v)
                elif k == "volume":
                    row["vol"] = int(v)
                elif k == "reverb":
                    row["rev"] = int(v)
                elif k == "chorus":
                    row["cho"] = int(v)
                elif k != "mute":
                    raise SystemExit("settings: targets.%s.parts.%s: unknown key %r" % (t, name, k))
            rows.append(row)
        dmap = dict(devices.MT32_DRUMS) if t == "mt32" else {}
        if t == "mt32":
            for n in set(n[2] for p in parts.values() if p.ch == 9 for n in p.notes):
                if n not in devices.MT32_RHYTHM and n not in dmap:
                    dmap[n] = 0
        dmap.update({int(k): int(v) for k, v in u.get("drums", {}).items()})
        plan[t] = dict(kit=int(u.get("kit", ds["kit"])), reverb=tuple(u.get("reverb", ds["reverb"])), rows=rows, drums=dmap,
                       gain=cfg.get("_gain", {}).get(t, 0.0))
        if t == "mt32":                           # 32 partials: the least important parts give way, pad first
            for r in sorted(rows, key=lambda r: -r["ch"]):
                if peak_units(parts, plan[t], t) <= devices.MT32_PARTIALS:
                    break
                if r["ch"] != 9 and r["ch"] > 1 and not r["mute"]:
                    r["mute"] = True
                    r["note"] = "left out to stay within 32 partials"
    return plan


def peak_units(parts, pl, t):
    """Most voices (SC-55), partials (MT-32) or notes (FM) sounding at once on a device, estimated."""
    by_ch = {r["ch"]: r for r in pl["rows"]}
    ev = []
    for p in parts.values():
        r = by_ch.get(p.ch)
        if not r or r["mute"]:
            continue
        for n in p.notes:
            if p.ch == 9:
                if t == "mt32" and pl["drums"].get(n[2], n[2]) == 0:
                    continue
                cost = 1
            elif t == "mt32":
                cost = devices.MT32_COST.get(r["prog"], 2)
            elif t == "sc55":
                cost = 2 if r["prog"] in devices.SC55_TWO_VOICE else 1
            else:
                cost = 1
            ev += [(n[0], cost), (n[1], -cost)]
    ev.sort()
    cur = peak = 0
    for _, d in ev:
        cur += d
        peak = max(peak, cur)
    return peak


def block(target, pl, keep=None):
    """The set-up block for one device (see dos/midiplay.c)."""
    d = bytearray(b"XM" + bytes([devices.DEVICE[target], pl["kit"]]) + bytes(pl["reverb"] if target == "mt32" else (0xFF, 0, 0)))
    for r in pl["rows"]:
        if keep is not None and r["name"] not in keep and not (r["ch"] == 9 and any(k in keep for k in ("drums", "sleigh"))):
            continue
        d += bytes([r["ch"], 0x7F if r["mute"] else r["out"], r["wide"], r["prog"], r["bank"], max(1, min(127, r["vol"])), r["pan"],
                    r["rev"], r["cho"], r["tr"] + 64])
    d.append(0xFF)
    for a, b in sorted(pl["drums"].items()):
        d += bytes([a, b])
    return smf.meta(0x7F, d)


def build_blob(title, parts, tempos, end, only=None, core=False, plan=None):
    msgs = [(0, 0, smf.meta(3, title.encode("ascii", "replace")[:40]))]
    if plan:
        keep = [n for n, p in parts.items() if not ((only and n not in only) or (core and p.prio > 9))]
        for t in devices.TARGETS:
            if t in ("opl2", "opl3"):             # FM volumes are the measured ones, as they stand now, plus the chip's own trim
                for r in plan[t]["rows"]:
                    r["vol"] = int(round(chan_volume(parts, r["ch"]) * 10 ** (plan[t].get("gain", 0.0) / 40.0)))
            msgs.append((0, 0, block(t, plan[t], keep)))
    for b, bpm in tempos:
        msgs.append((round(b * PPQ), 1, smf.tempo(round(60e6 / bpm))))
    seen = set()
    count = 0
    for name, p in parts.items():
        if (only and name not in only) or (core and p.prio > 9):
            continue
        if p.ch not in seen:
            seen.add(p.ch)
            if p.ch != 9:
                msgs.append((0, 2, bytes([0xC0 | p.ch, p.prog])))
            if p.pan != 64:
                msgs.append((0, 3, bytes([0xB0 | p.ch, 10, p.pan])))
            msgs.append((0, 3, bytes([0xB0 | p.ch, 7, chan_volume(parts, p.ch)])))
        for s, e, pitch, vel in p.notes:
            a, b = round(s * PPQ), round(e * PPQ)
            if b <= a:
                b = a + 1
            v = max(1, min(127, int(round(vel * (p.vol / 100.0 if p.ch == 9 else 1.0)))))
            msgs.append((a, 5, bytes([0x90 | p.ch, pitch, v])))
            msgs.append((b, 4, bytes([0x80 | p.ch, pitch, 0])))
            count += 1
    return smf.blob(PPQ, msgs, round(end * PPQ)), count


def chan_volume(parts, ch):
    """Parts that share the drum channel are balanced with velocities; the channel volume is one number."""
    if ch == 9:
        return 127
    return max(1, min(127, int(round(next(p.vol for p in parts.values() if p.ch == ch)))))


def db_to_vol(vol, db):
    return vol * 10 ** (db / 40.0)


def render_blob(blob, name, dev, full=True):
    os.makedirs(fmtools.OUT, exist_ok=True)
    path = os.path.join(fmtools.OUT, "_x_%s.mid" % name)
    open(path, "wb").write(blob)
    return fmtools.render(path, dev, full=full)


def balance(title, parts, tempos, end, cfg, R, plan=None):
    """Set every part's volume from renders of the part alone, then match the whole tune to the
    common loudness with headroom on both chips."""
    solo = {}
    for name, p in parts.items():
        saved = p.vol
        p.vol = 100
        blob, _ = build_blob(title, parts, tempos, end, only=[name], plan=plan)
        lv = [fmtools.loudness(render_blob(blob, "solo", dev)[1]) for dev in ("opl2", "opl3")]
        solo[name] = sum(lv) / 2.0
        p.vol = saved
    ref = solo["lead"] + 40 * math.log10(parts["lead"].vol / 100.0)
    groups = defaultdict(list)
    for name, p in parts.items():
        if name == "lead":
            continue
        if p.target is None:
            groups[p.group].append(name)        # supplied parts keep their own balance
        else:
            p.vol = db_to_vol(100, (ref + p.target) - solo[name])
    trim = 0.0
    for attempt in range(4):
        for p in parts.values():
            p.vol = p.vol * 10 ** (trim / 40.0)
        for p in parts.values():                 # a part that needs more than full volume: use its note velocities too
            if p.ch != 9 and p.vol > 127 and p.notes:
                f = min(p.vol / 127.0, 127.0 / max(n[3] for n in p.notes))
                for n in p.notes:
                    n[3] = min(127, int(round(n[3] * f)))
                p.vol /= f
        top = max(p.vol for p in parts.values() if p.ch != 9)
        if top > 127:                            # nothing can be louder than full: bring the rest down
            for p in parts.values():
                p.vol *= 127.0 / top
        blob, _ = build_blob(title, parts, tempos, end, plan=plan)
        res = {dev: render_blob(blob, "full", dev) for dev in ("opl2", "opl3")}
        loud = sum(fmtools.loudness(y) for _, y in res.values()) / 2.0
        peak = max(20 * math.log10(np.abs(y).max() + 1e-9) for _, y in res.values())
        want = TARGET_LOUD + cfg["level"]
        trim = want - loud
        if peak + trim > PEAK_LIMIT:
            trim = PEAK_LIMIT - peak
        if abs(trim) < 0.4:
            break
    R.append("levels (dB, each part alone at volume 100 -> volume set): " + ", ".join(
        "%s %.1f -> %d" % (n, solo[n], round(parts[n].vol)) for n in parts))
    # the two chips do not come out equally loud from the same volumes: each gets its own trim in its set-up block
    want = TARGET_LOUD + cfg["level"]
    top = max(p.vol for p in parts.values() if p.ch != 9)
    gains = {}
    for dev in ("opl2", "opl3"):
        y = res[dev][1]
        g = want - fmtools.loudness(y)
        g = min(g, PEAK_LIMIT - 20 * math.log10(np.abs(y).max() + 1e-9), 40 * math.log10(127.0 / top))
        gains[dev] = round(g, 2) if abs(g) > 0.3 else 0.0
    cfg["_gain"] = gains
    if plan:
        for dev in gains:
            plan[dev]["gain"] = gains[dev]
        blob, _ = build_blob(title, parts, tempos, end, plan=plan)
        res = {dev: render_blob(blob, "full", dev) for dev in ("opl2", "opl3")}
    for dev in ("opl2", "opl3"):
        y = res[dev][1]
        loud = fmtools.loudness(y)
        R.append("whole tune on %s: loudness %.1f (target %.1f), peak %.1f dBFS, chip trim %+.1f dB" % (
            dev.upper(), loud, want, 20 * math.log10(np.abs(y).max() + 1e-9), gains[dev]))
        if abs(loud - want) > 1.0:
            R.append("NOTE: %s is %.1f dB off the common loudness (limited by full volume or by the peak limit)" % (dev.upper(), loud - want))
    return res


def target_report(cfg, parts, plan, tempos, R):
    """Each device's instrumentation in words, and what can be counted without the device: parts,
    notes at once against its limit, valid programs.  -> {target: dict(rows, peak, limit, problems)}"""
    out = {}
    for t in devices.TARGETS:
        pl = plan[t]
        by_ch = {r["ch"]: r for r in pl["rows"]}
        probs, lines = [], []
        for r in pl["rows"]:
            if r["ch"] == 9:
                what = "drums" + (" (%s kit)" % devices.SC55_KITS.get(pl["kit"], pl["kit"]) if t == "sc55" else "")
            else:
                what = devices.name(t, r["prog"], r["bank"])
            if r["mute"]:
                what = "not played" + (": " + r["note"] if r.get("note") else "")
            lines.append(dict(part=r["name"], what=what, out=r["out"] + 1, vol=r["vol"], pan=r["pan"], rev=r["rev"], cho=r["cho"],
                              wide=r["wide"], mute=r["mute"]))
            if not r["mute"] and not (0 <= r["prog"] <= 127 and 0 <= r["bank"] <= 127):
                probs.append("%s: program out of range" % r["name"])
            if t == "sc55" and r["bank"] and (r["prog"], r["bank"]) not in devices.SC55_VARIATION:
                probs.append("%s: variation %d of program %d is not in the list of known SC-55 tones" % (r["name"], r["bank"], r["prog"] + 1))
            if t == "mt32" and not r["mute"] and r["ch"] != 9 and not 1 <= r["out"] <= 8:
                probs.append("%s: MT-32 parts are channels 2-9" % r["name"])
        if t == "sc55" and pl["kit"] not in devices.SC55_KITS:
            probs.append("drum kit %d is not an SC-55 kit" % (pl["kit"] + 1))
        peak = peak_units(parts, pl, t)
        limit = {"opl2": 9, "opl3": 18, "sc55": devices.SC55_VOICES, "mt32": devices.MT32_PARTIALS}[t]
        unit = {"opl2": "notes (the driver's priorities decide above 9)", "opl3": "notes (plus second voices when free)",
                "sc55": "voices, estimated", "mt32": "partials, estimated"}[t]
        if t in ("sc55", "mt32") and peak > limit:
            probs.append("needs about %d %s at once; the device has %d" % (peak, unit.split(",")[0], limit))
        extra = ""
        if t == "mt32":
            lost = sorted(k for k, v in pl["drums"].items() if v == 0)
            moved = sorted((k, v) for k, v in pl["drums"].items() if v and any(n[2] == k for p in parts.values() if p.ch == 9 for n in p.notes))
            extra = "; reverb mode %d time %d level %d; drums moved %s%s" % (
                pl["reverb"] + (", ".join("%d to %d" % kv for kv in moved) or "none", "; drums left out %s" % lost if lost else ""))
        R.append("%s: %s; most at once %d of %d %s%s" % (
            devices.LABEL[t], "; ".join("%s = %s%s" % (x["part"], x["what"], " [wide]" if x["wide"] else "") for x in lines), peak, limit, unit, extra))
        for x in probs:
            R.append("  PROBLEM (%s): %s" % (t, x))
        out[t] = dict(rows=lines, peak=peak, limit=limit, problems=probs, kit=pl["kit"], reverb=list(pl["reverb"]))
    return out


SC55_TARGET = -24.5        # fmtools.loudness() of the SoundFont render every tune's SC-55 version is matched to
SC55_PEAK = -6.0


def sc55_loudness(blob, name, keep=None):
    """Render the SC-55 version with the browser engine under Node -> (loudness, peak dBFS), or None if the parts are missing."""
    import shutil
    import subprocess
    need = [os.path.join(ROOT, "build", "web", "tune.wasm"),
            os.path.join(ROOT, "build", "third_party", "spessasynth", "package", "dist", "index.js"),
            os.path.join(ROOT, "build", "third_party", "generaluser-gs", "GeneralUser-GS.sf2")]
    if not shutil.which("node") or not all(os.path.exists(f) for f in need):
        return None
    mid = os.path.join(fmtools.OUT, "_sc55_%s.mid" % name)
    raw = os.path.join(fmtools.OUT, "_sc55_%s.raw" % name)
    open(mid, "wb").write(blob)
    r = subprocess.run(["node", os.path.join(HERE, "web", "render_node.mjs"), mid, "sc55", raw], capture_output=True, text=True)
    if r.returncode:
        return None
    y = np.fromfile(raw, dtype="<i2").astype(np.float64).reshape(-1, 2) / 32768.0
    os.remove(raw)
    if keep:
        fmtools.mp3(y, keep)
    return fmtools.loudness(y), 20 * math.log10(np.abs(y).max() + 1e-9)


# ---------------------------------------------------------------- one tune

def load_cfg(path):
    raw = json.load(open(path, encoding="utf-8"))
    cfg = dict(DEFAULTS, **raw)
    cfg["name"] = os.path.splitext(os.path.basename(path))[0]
    if cfg["style"] not in STYLES:
        raise SystemExit("%s: unknown style %r (one of %s)" % (path, cfg["style"], ", ".join(STYLES)))
    for k in raw:
        if k not in DEFAULTS and k not in ("title", "source", "tape", "side", "slot", "approved", "christmas",
                                           "beats_per_bar", "notes", "asset", "standalone"):
            raise SystemExit("%s: unknown setting %r" % (path, k))
    for k in cfg.get("christmas", {}):
        if k not in XMAS_DEFAULTS:
            raise SystemExit("%s: unknown christmas setting %r" % (path, k))
    return cfg


def build(path, preview=True, quiet=False):
    cfg = load_cfg(path)
    R = ["%s (%s)" % (cfg["title"], cfg["name"])]
    src = os.path.join(ROOT, cfg["source"])
    m = smf.read(src)
    R += describe(m, src)
    if m.bends and not cfg["keep_bends"]:
        R.append("NOTE: %d pitch bend messages dropped" % len(m.bends))
    parts, tempos, end, bpb, restyle = arrange(cfg, m, R)
    # Our own arrangements keep the essential parts within an OPL2's nine voices.  A supplied
    # arrangement is not thinned for the OPL3's sake: on an OPL2 the driver's priorities decide.
    budget(parts, R, CORE_VOICES if restyle == "full" else ALL_VOICES)
    plan = target_plan(parts, cfg)
    res = balance(cfg["title"], parts, tempos, end, cfg, R, plan)
    plan = target_plan(parts, cfg)                 # again, now that the levels are known
    blob, count = build_blob(cfg["title"], parts, tempos, end, plan=plan)
    out = os.path.join(MIDI_OUT, cfg["name"] + ".mid")
    open(out, "wb").write(blob)
    chk = smf.read(out)
    assert len(chk.notes) == count, "note count changed on re-read"
    secs = chk.seconds(chk.end_tick)
    import lzma
    packed = len(lzma.compress(blob, format=lzma.FORMAT_ALONE, preset=9))
    R.append("wrote %s: %d bytes (about %d packed), %d notes, %.1f s, %d tempo events" % (
        os.path.relpath(out, ROOT), len(blob), packed, count, secs, len(chk.tempos)))
    R.append("parts: " + ", ".join("%s ch %d %s %d notes" % (
        n, p.ch + 1, "drums" if p.ch == 9 else "prog %d" % (p.prog + 1), len(p.notes)) for n, p in parts.items()))
    # the same file through the driver: both chips, and the essential channels alone on OPL2
    for dev in ("opl2", "opl3"):
        s = res[dev][0]
        R.append("%s: %d notes, most voices at once %d, notes cut off by a more important part %d, not played %d, second voices given up %d, "
                 "still sounding at the end %d, clipped samples %d" % (
                     dev.upper(), s["notes"], s["most_voices"], s["stolen"], s["not_played"], s["second_skipped"], s["stuck"], s["clipped"]))
    # SC-55: with the SoundFont stand-in on the machine, bring the General MIDI version to its own common loudness
    sc = sc55_loudness(blob, cfg["name"])
    if sc is not None:
        vols = [r["vol"] for r in plan["sc55"]["rows"] if not r["mute"]]
        g = min(SC55_TARGET - sc[0], 40 * math.log10(127.0 / max(vols)), SC55_PEAK - sc[1])
        for r in plan["sc55"]["rows"]:
            r["vol"] = max(1, min(127, int(round(r["vol"] * 10 ** (g / 40.0)))))
        blob, count = build_blob(cfg["title"], parts, tempos, end, plan=plan)
        open(out, "wb").write(blob)
        sc2 = sc55_loudness(blob, cfg["name"], keep=os.path.join(PREVIEW, cfg["name"] + "_sc55_soundfont.mp3") if preview else None)
        R.append("SC-55 through the GeneralUser GS SoundFont (a stand-in for the real unit): loudness %.1f, trimmed %+.1f dB to %.1f "
                 "(target %.1f), peak %.1f dBFS" % (sc[0], g, sc2[0], SC55_TARGET, sc2[1]))
    else:
        R.append("SC-55: not rendered (needs node, build/web/tune.wasm, spessasynth and the SoundFont in build/third_party); levels are the FM mix")
    core, _ = build_blob(cfg["title"], parts, tempos, end, core=True, plan=plan)
    s = render_blob(core, "core", "opl2")[0]
    R.append("OPL2, essential parts alone: notes cut off %d, not played %d%s" % (
        s["stolen"], s["not_played"], " (both must be 0)" if restyle == "full" else " (a supplied arrangement: reported, not required)"))
    ok = (restyle != "full" or (s["stolen"] == 0 and s["not_played"] == 0)) and res["opl3"][0]["not_played"] == 0 and \
        res["opl3"][0]["stolen"] == 0 and \
        all(r[0]["stuck"] == 0 and r[0]["clipped"] == 0 and r[0]["reached_end"] for r in res.values())
    tinfo = target_report(cfg, parts, plan, tempos, R)
    ok = ok and all(not v["problems"] for v in tinfo.values())
    json.dump(dict(title=cfg["title"], style=cfg["style"], restyle=restyle, targets=tinfo),
              open(os.path.join(PREVIEW, cfg["name"] + "_targets.json"), "w"), indent=1)
    R.append("checks: %s" % ("passed" if ok else "FAILED"))
    if preview:
        for dev in ("opl2", "opl3"):
            mp = os.path.join(PREVIEW, "%s_%s.mp3" % (cfg["name"], dev))
            fmtools.mp3(res[dev][1], mp, gain_db=9.0)
            R.append("preview: %s" % os.path.relpath(mp, ROOT))
    os.makedirs(PREVIEW, exist_ok=True)
    open(os.path.join(PREVIEW, cfg["name"] + "_report.txt"), "w", encoding="utf-8").write("\n".join(R) + "\n")
    if not quiet:
        print("\n".join(R))
    else:
        print("%-22s %6d bytes %6.1f s  %s" % (cfg["name"], len(blob), secs, "ok" if ok else "CHECKS FAILED"))
    return dict(name=cfg["name"], bytes=len(blob), packed=packed, seconds=secs, ok=ok, cfg=cfg)


def main(argv):
    if "--inspect" in argv:
        path = argv[argv.index("--inspect") + 1]
        print("\n".join(describe(smf.read(path), os.path.abspath(path))))
        return 0
    if "--table" in argv:                        # the instrumentation of every built tune on every device, as Markdown
        for path in sorted(glob.glob(os.path.join(TUNES, "*.json"))):
            tj = os.path.join(PREVIEW, os.path.splitext(os.path.basename(path))[0] + "_targets.json")
            if not os.path.exists(tj):
                continue
            d = json.load(open(tj))
            T = d["targets"]
            print("**%s** (%s, style `%s`)\n" % (d["title"], os.path.splitext(os.path.basename(path))[0], d["style"]))
            print("| Part | " + " | ".join(devices.LABEL[t] for t in devices.TARGETS) + " |")
            print("| --- | --- | --- | --- | --- |")
            for i, r in enumerate(T["opl2"]["rows"]):
                cells = []
                for t in devices.TARGETS:
                    x = T[t]["rows"][i]
                    c = x["what"]
                    if not x["mute"]:
                        if t in ("sc55", "mt32"):
                            c += ", ch %d, vol %d, pan %d" % (x["out"], x["vol"], x["pan"])
                            if t == "sc55":
                                c += ", reverb %d, chorus %d" % (x["rev"], x["cho"])
                        elif x["wide"]:
                            c += ", two voices spread left and right"
                    cells.append(c)
                print("| %s | %s |" % (r["part"] if r["part"] != "sleigh" or "drums" in [q["part"] for q in T["opl2"]["rows"]] else "drums / sleigh bells", " | ".join(cells)))
            print("| most at once | " + " | ".join("%d of %d %s" % (T[t]["peak"], T[t]["limit"], {"opl2": "notes", "opl3": "notes", "sc55": "voices (est.)", "mt32": "partials (est.)"}[t]) for t in devices.TARGETS) + " |")
            print("")
        return 0
    files = [a for a in argv if not a.startswith("--")]
    if "--all" in argv:
        files = sorted(glob.glob(os.path.join(TUNES, "*.json")))
    if not files:
        print(__doc__)
        return 2
    bad = 0
    for f in files:
        r = build(f, preview="--no-preview" not in argv, quiet="--quiet" in argv)
        bad += not r["ok"]
    import make_opl_bank
    make_opl_bank.main([], quiet=True)           # the shipped instrument table follows the tunes
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
