"""Build an XM module from MIDI parts and audio stems, driven by a song JSON.

    python tools/xm/build_xm.py tools/xm/songs/winter_harvest.json
    python tools/xm/build_xm.py SONG.json --only lead,echo --out build/xm/lead.xm

See docs/XM_TUNES.md for the song file format.
"""
import argparse
import json
import os
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import midi            # noqa: E402
import samples as smp  # noqa: E402
import xmfile          # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


class Song:
    def __init__(self, cfg_path):
        self.cfg = json.load(open(cfg_path))
        self.report = []
        self._midi = {}
        c = self.cfg
        self.rpb = c.get("rows_per_beat", 4)
        self.bpb = c.get("beats_per_bar", 4)
        self.fit_grid()

    # ---------------------------------------------------------- files
    def path(self, part, ext):
        return os.path.join(ROOT, self.cfg["source_dir"], self.cfg["file_pattern"].format(part=part, ext=ext))

    def midi(self, part):
        if part not in self._midi:
            self._midi[part] = midi.read(self.path(part, "mid"))
        return self._midi[part]

    def stem(self, part):
        return smp.load(self.path(part, "mp3"))

    def notes(self, src, drums=False):
        """Notes of a source spec {"part":..., "names":[...], "tracks":[...]} as
        (t_start, t_end, pitch).  drums=True selects MIDI channel 10 instead."""
        m = self.midi(src["part"])
        out = []
        for n in m.notes:
            if drums != (n.chan == 9):
                continue
            if "tracks" in src and n.track not in src["tracks"]:
                continue
            if "names" in src and m.names.get(n.track) not in src["names"]:
                continue
            out.append((m.seconds(n.start), m.seconds(n.end), n.pitch))
        return out

    # ---------------------------------------------------------- time grid
    def fit_grid(self):
        """Rows follow the MIDI beat map: beat b is row b * rows_per_beat."""
        c = self.cfg
        m = self.midi(c["tempo_part"])
        nbeats = int(c.get("max_beats", 4000))
        self.beat_t = np.array([m.seconds(b * m.division) for b in range(nbeats)])
        self.speed = c.get("speed", 6)
        self.pickup = c.get("downbeat_beat", 0) * self.rpb

    def row(self, t):
        return int(round(float(np.interp(t, self.beat_t, np.arange(len(self.beat_t)))) * self.rpb))

    def row_time(self, r):
        return float(np.interp(r / self.rpb, np.arange(len(self.beat_t)), self.beat_t))

    def plan_tempo(self, total_rows, tol=0.02):
        """Integer XM BPM per beat that keeps the module within `tol` seconds of
        the MIDI beat map.  Returns [(row, bpm)]; the first entry is the header BPM."""
        c = self.cfg
        if c.get("bpm"):
            self.report.append("tempo: fixed at %d BPM by the song file" % c["bpm"])
            return [(0, c["bpm"])]
        k = self.speed * 2.5                     # row seconds = k / bpm
        mid = self.beat_t[1:min(len(self.beat_t), total_rows // self.rpb)]
        bpm = int(round(60.0 / np.median(np.diff(mid)) * 24 / (self.rpb * self.speed)))
        plan, now, worst = [], 0.0, 0.0
        look = self.rpb * c.get("tempo_lookahead_beats", 4)
        clamp = lambda v: max(32, min(255, int(round(v))))
        for r in range(0, total_rows, self.rpb):
            want = self.row_time(r + self.rpb)
            # the tempo the beat map has around here ...
            best = clamp(look * k / max(1e-3, self.row_time(r + look) - self.row_time(r)))
            if abs(now + self.rpb * k / best - want) > tol:
                # ... unless the module has drifted: then steer back over the next few beats
                best = clamp(look * k / max(1e-3, self.row_time(r + look) - now))
            if not plan or best != bpm:
                bpm = best
                plan.append((r, bpm))
            now += self.rpb * k / bpm
            worst = max(worst, abs(now - want))
        self.report.append("tempo: %d BPM, %d tempo changes (%s); module stays within %.0f ms of the MIDI beat map" % (
            plan[0][1], len(plan) - 1, ", ".join("row %d: %d" % x for x in plan[1:]) or "none", worst * 1000))
        self.xm_seconds = now
        return plan

    # ---------------------------------------------------------- levels from the stems
    def level(self, part, t, dur):
        x = self.stem(part)
        a = max(0, int(t * smp.WORK_SR))
        return smp.rms(x[a:a + max(256, int(dur * smp.WORK_SR))])

    def peak(self, part, t):
        x = self.stem(part)
        a = max(0, int((t - 0.015) * smp.WORK_SR))
        seg = x[a:a + int(0.065 * smp.WORK_SR)]
        return float(np.max(np.abs(seg))) if len(seg) else 0.0


# ---------------------------------------------------------------- arranging
# every arranger returns events: {(channel name, row): (midi pitch | "off", instrument name, volume 1..64)}

def arrange_mono(song, line):
    """One monophonic line: melody, counter melody or bass."""
    cands = defaultdict(list)
    for src in line["src"]:
        for (s, e, p) in song.notes(src):
            r0 = song.row(s)
            r1 = max(r0 + line.get("min_rows", 1), song.row(e))
            p += line.get("transpose", 0)
            lo, hi = line.get("range", [0, 127])
            while p < lo:
                p += 12
            while p > hi:
                p -= 12
            cands[r0].append((r1 - r0, p, s, e, src["part"]))
    pick = line.get("pick", "long")
    seq = []
    for r0 in sorted(cands):
        c = cands[r0]
        if pick == "high":
            best = max(c, key=lambda x: (x[1], x[0]))
        elif pick == "low":
            best = min(c, key=lambda x: (x[1], -x[0]))
        else:
            best = max(c, key=lambda x: (x[0], x[1]))
        seq.append((r0, r0 + best[0], best[1], best[2], best[3], best[4]))
    part = line.get("level_from")
    lv = [song.level(part or q[5], q[3], min(q[4] - q[3], 0.3)) for q in seq]
    ref = np.percentile(lv, line.get("level_pct", 80)) if lv else 1.0
    drop = line.get("drop_below", 0.1)
    floor = line.get("vol_floor", 0.55)
    keep = [(q, l / ref) for q, l in zip(seq, lv) if l / ref >= drop]
    song.report.append("  %-6s %d notes kept, %d dropped as too quiet in the stem" % (
        line["ch"], len(keep), len(seq) - len(keep)))
    ev = {}
    ch, inst, vol = line["ch"], line["inst"], line.get("vol", 56)
    gap = line.get("min_gap", 1)
    for i, (q, rel) in enumerate(keep):
        r0, r1, p = q[0], q[1], q[2]
        nxt = keep[i + 1][0][0] if i + 1 < len(keep) else None
        if nxt is not None:
            r1 = min(r1, nxt)
        v = int(round(vol * min(1.0, max(floor, rel ** 0.5))))
        ev[(ch, r0)] = (p, inst, max(1, v))
        if nxt is None or r1 + gap <= nxt:
            ev[(ch, r1)] = ("off", None, 0)
    echo = line.get("echo")
    if echo:
        for (c, r), (p, i, v) in list(ev.items()):
            if p == "off":
                if (echo["ch"], r + echo["delay"]) not in ev:
                    ev[(echo["ch"], r + echo["delay"])] = (p, i, v)
            else:
                ev[(echo["ch"], r + echo["delay"])] = (p, i, max(1, int(round(v * echo["vol"]))))
    return ev


def arrange_arp(song, line):
    """A busy keyboard/synth part thinned to one plucked note per row."""
    lo, hi = line.get("range", [60, 96])
    step = line.get("grid", 1)
    cands = defaultdict(set)
    times = {}
    for src in line["src"]:
        for (s, e, p) in song.notes(src):
            if lo <= p <= hi:
                r = song.row(s)
                if r % step == 0:
                    cands[r].add(p)
                    times.setdefault(r, (s, src["part"]))
    ev = {}
    prev = None
    ch, inst, vol = line["ch"], line["inst"], line.get("vol", 40)
    part = line.get("level_from")
    rows = sorted(cands)
    lv = [song.level(part or times[r][1], times[r][0], 0.12) for r in rows]
    ref = np.percentile(lv, 80) if lv else 1.0
    n = 0
    for r, l in zip(rows, lv):
        if l / ref < line.get("drop_below", 0.1):
            continue
        c = sorted(cands[r], reverse=True)
        p = next((x for x in c if x != prev), c[0])
        prev = p
        accent = 1.0 if r % (song.rpb // 2 or 1) == 0 else 0.8
        ev[(ch, r)] = (p, inst, max(1, int(round(vol * accent * min(1.0, max(0.6, (l / ref) ** 0.5))))))
        n += 1
    song.report.append("  %-6s %d notes from %d transcribed" % (ch, n, sum(len(c) for c in cands.values())))
    return ev


def arrange_chords(song, line):
    """Sustained chords reduced to as many voices as there are channels."""
    chs = line["chs"]
    lo = line.get("low", 55)
    notes = []
    for src in line["src"]:
        for (s, e, p) in song.notes(src):
            r0 = song.row(s)
            notes.append((r0, max(r0 + 1, song.row(e)), p))
    if not notes:
        return {}
    marks = sorted(set([n[0] for n in notes] + [n[1] for n in notes]))
    ev = {}
    cur = [None] * len(chs)
    inst, vol = line["inst"], line.get("vol", 30)
    changes = 0
    for r in marks:
        w = defaultdict(float)
        for (a, b, p) in notes:
            if a <= r < b:
                w[p % 12] += (b - r) + (2 if p == min(q for (x, y, q) in notes if x <= r < y) else 0)
        pcs = [pc for pc, _ in sorted(w.items(), key=lambda kv: -kv[1])][:len(chs)]
        voiced = sorted(lo + ((pc - lo) % 12) for pc in pcs)
        new = voiced + [None] * (len(chs) - len(voiced))
        # keep voices that already sound where they are
        if set(x for x in new if x is not None) == set(x for x in cur if x is not None):
            continue
        for i, ch in enumerate(chs):
            if new[i] == cur[i]:
                continue
            if new[i] is None:
                ev[(ch, r)] = ("off", None, 0)
            else:
                ev[(ch, r)] = (new[i], inst, vol)
                changes += 1
            cur[i] = new[i]
    song.report.append("  %-6s %d chord tones over %d channels" % ("pad", changes, len(chs)))
    return ev


def arrange_drums(song, line):
    hits = defaultdict(list)       # class pitch -> [(row, part, t, peak)]
    unmapped = defaultdict(int)
    for part in line["parts"]:
        for (s, e, p) in song.notes({"part": part}, drums=True):
            if str(p) in line["map"]:
                hits[p].append((song.row(s), part, s, song.peak(part, s)))
            else:
                unmapped[p] += 1
    ev = {}
    vol = line.get("vol", 60)
    for p, hs in hits.items():
        m = line["map"][str(p)]
        ref = np.percentile([h[3] for h in hs], 90)
        kept = 0
        for (r, part, s, pk) in hs:
            rel = pk / ref
            if rel < line.get("drop_below", 0.2):
                continue
            v = max(1, int(round(vol * m.get("gain", 1.0) * min(1.0, rel) ** 0.7)))
            key = (m["ch"], r)
            if key not in ev or ev[key][2] < v:
                ev[key] = (60, m["inst"], v)
            kept += 1
        song.report.append("  drum %3d -> %-6s %d of %d hits kept" % (p, m["inst"], kept, len(hs)))
    if unmapped:
        song.report.append("  unmapped drum notes ignored: %s" % dict(unmapped))
    return ev


ARRANGERS = {"mono": arrange_mono, "arp": arrange_arp, "chords": arrange_chords, "drums": arrange_drums}


# ---------------------------------------------------------------- instruments

DEFAULT_ENV = {
    True: dict(env=[[0, 64], [3, 60], [40, 0]], sustain=1, fadeout=2048),    # looped
    False: dict(env=[], sustain=None, fadeout=0),                            # one-shot
}


def build_instrument(song, name, spec):
    kind = spec["type"]
    rate = spec.get("rate", 16726)
    got = None
    if kind == "note":
        m = song.midi(spec["part"])
        cands = song.notes({k: spec[k] for k in ("part", "names", "tracks") if k in spec})
        lo, hi = spec.get("pitch_range", [0, 127])
        cands = [c for c in cands if lo <= c[2] <= hi]
        others = [(m.seconds(n.start), m.seconds(n.end), n.pitch) for n in m.notes if n.chan != 9]
        audio = song.stem(spec.get("stem", spec["part"]))
        sustain = spec.get("sustain", True)
        pick = smp.pick_note(audio, smp.WORK_SR, cands, others, min_len=spec.get("min_len", 0.25),
                             want_len=spec.get("want_len", 0.5), report=song.report, label=name)
        if pick and pick[4] >= spec.get("min_score", 0.35):
            try:
                got = smp.cut_note(audio, smp.WORK_SR, pick, rate, sustain=sustain,
                                   max_len=spec.get("max_len", 0.6), loop_t=spec.get("loop_t", 0.08),
                                   attack_t=spec.get("attack_t", 0.12))
                origin = "cut from the %s stem at %.2f s" % (spec.get("stem", spec["part"]), pick[0])
            except ValueError as e:
                song.report.append("  %-10s could not loop (%s)" % (name, e))
    elif kind == "hit":
        audio = song.stem(spec.get("stem", spec["part"]))
        allh = [s for (s, e, p) in song.notes({"part": spec["part"]}, drums=True)]
        mine = [s for (s, e, p) in song.notes({"part": spec["part"]}, drums=True) if p in spec["pitches"]]
        pick = smp.pick_hit(audio, smp.WORK_SR, mine, allh, spec.get("length", 0.2), report=song.report, label=name)
        if pick and pick[1] >= spec.get("min_score", 0.25):
            got = smp.cut_hit(audio, smp.WORK_SR, pick[0], rate, spec.get("length", 0.2), spec.get("highpass"))
            origin = "cut from the %s stem at %.2f s" % (spec.get("stem", spec["part"]), pick[0])
    if got is None:
        fn = smp.SYNTH[spec.get("synth") or spec["fallback"]]
        got = fn(rate=rate)
        origin = "synthesised (%s)" % (spec.get("synth") or spec["fallback"])
    wave, rate, f0, loop = got
    rel, fine = smp.tuning(rate, f0)
    bits = spec.get("bits", 8)
    s = xmfile.Sample(name, smp.quantise(wave, bits), bits=bits, relnote=rel, finetune=fine,
                      pan=spec.get("pan", 128), volume=spec.get("volume", 64),
                      loop_start=loop[0] if loop else 0, loop_len=loop[1] if loop else 0)
    d = DEFAULT_ENV[bool(loop)]
    env = spec.get("env", d["env"])
    ins = xmfile.Instrument(name, s, vol_env=[tuple(p) for p in env],
                            sustain=spec.get("sustain_point", d["sustain"]) if env else None,
                            fadeout=spec.get("fadeout", d["fadeout"]),
                            vib=tuple(spec.get("vib", (0, 0, 0, 0))))
    seam = ""
    if loop:                                     # how audible is the loop join?
        step = float(np.median(np.abs(np.diff(wave[loop[0]:loop[0] + loop[1]]))) + 1e-9)
        jump = abs(wave[loop[0]] - wave[loop[0] + loop[1] - 1])
        seam = ", loop join step %.1fx a typical step" % (jump / step)
    song.report.append("  %-10s %s: %d samples at %d Hz, %d-bit, %s, %d bytes%s" % (
        name, origin, len(wave), rate, bits, "loop %d+%d" % loop if loop else "one-shot", s.nbytes(), seam))
    return ins


# ---------------------------------------------------------------- module

def arrange_all(song):
    """Run every line of the song file.  Returns (events, total rows); events are
    {(channel name, row): (midi pitch | "off", instrument name, volume 1..64)}."""
    c = song.cfg
    song.report.append("arrangement:")
    ev = {}
    for line in c["lines"]:
        ev.update(ARRANGERS[line["role"]](song, line))
    end_sec = c.get("end_seconds") or len(song.stem(c["tempo_part"])) / smp.WORK_SR
    total = song.row(end_sec) + c.get("tail_rows", 8)
    total = max(total, max(r for (_, r) in ev) + 1)
    ev = {k: v for k, v in ev.items() if 0 <= k[1] < total}
    return ev, total


def build(cfg_path, only=None, out=None):
    song = Song(cfg_path)
    c = song.cfg
    chans = c["channels"]
    chan_names = [ch["name"] for ch in chans]
    song.report.append("instruments:")
    inst_names = list(c["instruments"])
    instruments = [build_instrument(song, n, c["instruments"][n]) for n in inst_names]
    inst_no = {n: i + 1 for i, n in enumerate(inst_names)}

    ev, total = arrange_all(song)

    tempo = song.plan_tempo(total)
    mod = xmfile.Module(c["title"], len(chans), speed=song.speed, bpm=tempo[0][1])
    tempo_at = dict(tempo[1:])
    mod.instruments = instruments
    bar = song.rpb * song.bpb
    plen = bar * c.get("bars_per_pattern", 4)
    bounds = [0, song.pickup + plen]             # the first pattern also holds the pickup
    while bounds[-1] < total:
        bounds.append(bounds[-1] + plen)
    bounds[-1] = total
    seen = {}
    used = defaultdict(int)
    for a, b in zip(bounds[:-1], bounds[1:]):
        if b <= a:
            continue
        pat = []
        for r in range(a, b):
            rowc = []
            for ch in chans:
                e = ev.get((ch["name"], r))
                if e is None or (only and ch["name"] not in only):
                    rowc.append(xmfile.EMPTY)
                    continue
                p, iname, v = e
                if p == "off":
                    rowc.append(xmfile.Cell(note=xmfile.KEYOFF))
                    continue
                note = xmfile.midi_to_xm(p)
                if not 1 <= note <= 96:
                    raise ValueError("note out of XM range: MIDI %d on %s" % (p, ch["name"]))
                cell = xmfile.Cell(note=note, inst=inst_no[iname], vol=0x10 + max(0, min(64, v)))
                pan = ch.get("pan")
                if pan is not None and pan != c["instruments"][iname].get("pan", 128):
                    cell.fx, cell.param = 8, pan
                rowc.append(cell)
                used[ch["name"]] += 1
            if r in tempo_at:                    # Fxx: set BPM, on the first channel with a free effect
                for i, cell in enumerate(rowc):
                    if not cell.fx and not cell.param:
                        rowc[i] = xmfile.Cell(cell.note, cell.inst, cell.vol, 0x0F, tempo_at[r])
                        break
                else:
                    raise ValueError("no free effect column for the tempo change at row %d" % r)
            pat.append(rowc)
        key = tuple(tuple(x.key() for x in row) for row in pat)
        if key not in seen:
            seen[key] = len(mod.patterns)
            mod.patterns.append(pat)
        mod.orders.append(seen[key])
    out = out or os.path.join(ROOT, c["output"])
    os.makedirs(os.path.dirname(out), exist_ok=True)
    mod.write(out)
    song.report.append("channels: " + ", ".join("%d %s (%d notes)" % (i + 1, n, used[n]) for i, n in enumerate(chan_names)))
    song.report.append("wrote %s: %d bytes, %d rows, %.1f s" % (
        os.path.relpath(out, ROOT), os.path.getsize(out), total, song.xm_seconds))
    song.total_rows = total
    return song, out


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("song")
    ap.add_argument("--only", help="comma separated channel names to keep (for checking one part)")
    ap.add_argument("--out")
    a = ap.parse_args()
    song, out = build(a.song, only=a.only.split(",") if a.only else None, out=a.out)
    print("\n".join(song.report))
    print(xmfile.summary(xmfile.read(out)))
    print("  structure: OK")
