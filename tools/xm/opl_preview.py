"""Render the song's MIDI file as OPL3 and OPL2 FM, to hear roughly what a DOS
FM driver would produce.

    python tools/xm/opl_preview.py tools/xm/songs/winter_harvest.json

This is a preview tool for the build machine, not the DOS driver.  It needs two
things that are NOT in the repository and must be fetched into build/third_party
(see docs/XM_TUNES.md):
  build/third_party/nuked-opl3/        opl3.c, opl3.h       (Nuked-OPL3, LGPL 2.1)
  build/third_party/freedoom-genmidi/  config.py, instruments/*.sbi
                                       (Freedoom FM instruments, BSD 3-clause)
The FM driver below is a small General MIDI player in the style of the DMX
driver those instruments were written for: two-operator voices, the instrument's
second voice used on OPL3 only, oldest-voice stealing.
"""
import math
import os
import re
import struct
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_xm        # noqa: E402
import check_xm        # noqa: E402
import midi            # noqa: E402
import samples as smp  # noqa: E402

ROOT = build_xm.ROOT
TP = os.path.join(ROOT, "build", "third_party")
RATE = 44100
DMX_OCTAVE = 12
OPS = [0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12]     # modulator slot per channel; carrier is +3


# ---------------------------------------------------------------- instruments

def load_bank():
    """Read Freedoom's config.py as text (it is not executed) and the .sbi files."""
    d = os.path.join(TP, "freedoom-genmidi")
    text = open(os.path.join(d, "config.py"), encoding="utf-8").read()
    octs = {"On5": 0, "On4": 12, "On3": 24, "On2": 36, "On1": 48, "O0": 60, "O1": 72, "O2": 84, "O3": 96,
            "O4": 108, "O5": 120}
    names = {"C": 0, "Cs": 1, "Db": 1, "D": 2, "Ds": 3, "Eb": 3, "E": 4, "F": 5, "Fs": 6, "Gb": 6, "G": 7,
             "Gs": 8, "Ab": 8, "A": 9, "As": 10, "Bb": 10, "B": 11}

    def sbi(name):
        raw = open(os.path.join(d, "instruments", name), "rb").read()
        if raw[:4] != b"SBI\x1a":
            raise ValueError("not an SBI file: " + name)
        return list(raw[36:47])      # 11 register bytes

    def parse(block):
        out = []
        body = re.sub(r"#[^\n]*", "", block)
        for m in re.finditer(r"(NullInstrument|Instrument\(([^)]*)\))", body):
            if m.group(1) == "NullInstrument":
                out.append(None)
                continue
            args = m.group(2)
            files = re.findall(r"['\"]([^'\"]+\.sbi)['\"]", args)
            kw = dict(re.findall(r"(off1|off2|tune|note)\s*=\s*([-+\w.]+)", args))
            note = None
            if "note" in kw:
                o, n = kw["note"].split(".")
                note = octs[o] + names[n]
            out.append(dict(v1=sbi(files[0]), v2=sbi(files[1]) if len(files) > 1 else None,
                            off1=int(kw.get("off1", 0)), off2=int(kw.get("off2", 0)),
                            tune=int(kw.get("tune", 0)), note=note))
        return out

    a = text.index("INSTRUMENTS = [")
    b = text.index("PERCUSSION = [")
    inst, perc = parse(text[a:b]), parse(text[b:])
    if len(inst) != 128:
        raise ValueError("expected 128 instruments in config.py, found %d" % len(inst))
    return inst, perc            # perc[0] is MIDI note 35


# ---------------------------------------------------------------- FM driver

class OPL:
    def __init__(self, opl3):
        self.opl3 = opl3
        self.nvoices = 18 if opl3 else 9
        self.writes = []                    # (seconds, reg, value)
        self.voice = [dict(key=None, on=False, t=-1.0, block_f=0) for _ in range(self.nvoices)]
        self.stolen = 0
        self.w(0, 0x01, 0x20)               # enable waveform select
        if opl3:
            self.w(0, 0x105, 0x01)          # OPL3 mode
        self.w(0, 0xBD, 0x00)               # melodic mode: every channel is a normal voice

    def w(self, t, reg, val):
        self.writes.append((t, reg, val & 0xFF))

    def base(self, v):
        return (0x100 if v >= 9 else 0), v % 9

    def alloc(self, t):
        free = [i for i, v in enumerate(self.voice) if not v["on"]]
        if free:
            return min(free, key=lambda i: self.voice[i]["t"])     # longest-released first
        i = min(range(self.nvoices), key=lambda i: self.voice[i]["t"])
        self.stolen += 1
        self.release(t, i)
        return i

    def release(self, t, i):
        v = self.voice[i]
        if v["on"]:
            hi, c = self.base(i)
            self.w(t, hi + 0xB0 + c, v["block_f"] & 0x1F)          # key off, keep pitch
            v["on"], v["t"] = False, t

    def note_on(self, t, key, patch, note, cents, level_db):
        i = self.alloc(t)
        hi, c = self.base(i)
        m, car = OPS[c], OPS[c] + 3
        p = patch
        att = int(round(-level_db / 0.75))                          # total level steps are 0.75 dB

        def tl(reg):
            return (reg & 0xC0) | min(63, (reg & 0x3F) + att)

        additive = p[10] & 1
        self.w(t, hi + 0xB0 + c, 0)                                 # make sure the voice is off
        self.w(t, hi + 0x20 + m, p[0])
        self.w(t, hi + 0x20 + car, p[1])
        self.w(t, hi + 0x40 + m, tl(p[2]) if additive else p[2])    # modulator level is timbre unless additive
        self.w(t, hi + 0x40 + car, tl(p[3]))
        self.w(t, hi + 0x60 + m, p[4])
        self.w(t, hi + 0x60 + car, p[5])
        self.w(t, hi + 0x80 + m, p[6])
        self.w(t, hi + 0x80 + car, p[7])
        self.w(t, hi + 0xE0 + m, p[8] & (7 if self.opl3 else 3))
        self.w(t, hi + 0xE0 + car, p[9] & (7 if self.opl3 else 3))
        self.w(t, hi + 0xC0 + c, (p[10] & 0x0F) | (0x30 if self.opl3 else 0))   # both speakers
        # The Freedoom instruments are written for the DMX driver, which sounds one octave above
        # the standard note-to-frequency mapping (their note offsets, mostly -12, undo that).
        f = 440.0 * 2 ** ((note + DMX_OCTAVE - 69 + cents / 100.0) / 12.0)
        block = 0
        while block < 7 and f * (1 << (20 - block)) / 49716.0 >= 1023:
            block += 1
        fnum = max(0, min(1023, int(round(f * (1 << (20 - block)) / 49716.0))))
        bf = (block << 2) | (fnum >> 8)
        self.w(t, hi + 0xA0 + c, fnum & 0xFF)
        self.w(t, hi + 0xB0 + c, 0x20 | bf)
        self.voice[i].update(key=key, on=True, t=t, block_f=bf)

    def note_off(self, t, key):
        for i, v in enumerate(self.voice):
            if v["on"] and v["key"] == key:
                self.release(t, i)


def drive(m, opl3, inst, perc):
    """Turn the MIDI notes into OPL register writes."""
    opl = OPL(opl3)
    prog = {ch: p for (_, ch), p in m.programs.items()}
    evs = []
    for n in m.notes:
        evs.append((m.seconds(n.end), 0, n))
        evs.append((m.seconds(n.start), 1, n))
    evs.sort(key=lambda e: (e[0], e[1]))
    peak = 0
    for t, on, n in evs:
        key = (n.chan, n.pitch, n.start)
        if not on:
            opl.note_off(t, key)
            continue
        ins = perc[n.pitch - 35] if n.chan == 9 else inst[prog.get(n.chan, 0)]
        if ins is None:
            continue
        vol = m.controls.get((n.chan, 7), 100)
        gain = max(1e-4, (n.vel / 127.0) * (vol / 127.0))
        level_db = max(-47.0, 40 * math.log10(gain))               # General MIDI volume curve
        note = ins["note"] if ins["note"] is not None else n.pitch
        opl.note_on(t, key, ins["v1"], note + ins["off1"], 0, level_db)
        if opl3 and ins["v2"]:
            # second voice, detuned by the instrument's fine tuning (1/64 semitone units)
            opl.note_on(t, key, ins["v2"], note + ins["off2"], ins["tune"] * 100.0 / 64.0, level_db)
        peak = max(peak, sum(v["on"] for v in opl.voice))
    end = m.seconds(max(n.end for n in m.notes)) + 1.5
    return opl, end, peak


def render(opl, end, name):
    out = os.path.join(ROOT, "build", "xm")
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, "opl_render.exe")
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), "opl_render.c")
    nuked = os.path.join(TP, "nuked-opl3")
    if not os.path.exists(exe) or os.path.getmtime(exe) < os.path.getmtime(src):
        subprocess.run(["zig", "cc", "-O2", "-I", nuked, src, os.path.join(nuked, "opl3.c"), "-o", exe], check=True)
    evf, raw = os.path.join(out, name + ".opl"), os.path.join(out, name + ".raw")
    ws = sorted(opl.writes, key=lambda w: w[0])                     # stable: keeps write order within a time
    with open(evf, "wb") as f:
        f.write(struct.pack("<II", len(ws), int(end * RATE)))
        for t, reg, val in ws:
            f.write(struct.pack("<IHBB", int(t * RATE), reg, val, 0))
    subprocess.run([exe, evf, raw, str(RATE)], check=True)
    return raw


def main(cfg_path):
    song = build_xm.Song(cfg_path)
    c = song.cfg
    mid = os.path.join(ROOT, c["midi"]["output"])
    for need in ("nuked-opl3/opl3.c", "freedoom-genmidi/config.py"):
        if not os.path.exists(os.path.join(TP, need)):
            print("missing build/third_party/%s: see docs/XM_TUNES.md, 'FM preview'" % need)
            return 2
    inst, perc = load_bank()
    m = midi.read(mid)
    stems = {p: smp.load(song.path(p, "mp3"), check_xm.SR) for p in c["stems"]}
    ref = np.zeros(max(len(v) for v in stems.values()))
    for v in stems.values():
        ref[:len(v)] += v
    er = check_xm.onset_env(ref)
    total = song.row(len(ref) / check_xm.SR)
    beats = [song.row_time(r) for r in range(0, total + 1, song.rpb)]
    cr = check_xm.beat_chroma(ref, beats)
    L = []
    for opl3, tag in ((True, "opl3"), (False, "opl2")):
        opl, end, peak = drive(m, opl3, inst, perc)
        raw = render(opl, end, "preview_" + tag)
        prev = os.path.join(ROOT, os.path.dirname(c["preview"]),
                            os.path.splitext(os.path.basename(mid))[0] + "_" + tag + ".mp3")
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", "2", "-i", raw,
                        "-af", "loudnorm=I=-16:TP=-1.5", "-b:a", "160k", prev], check=True)
        y = np.fromfile(raw, dtype="<i2").astype(np.float64).reshape(-1, 2).mean(axis=1) / 32768.0
        pk = float(np.max(np.abs(y)))
        y = smp.to_rate(y, RATE, check_xm.SR)
        lag, corr = check_xm.best_lag(er, check_xm.onset_env(y))
        good, wrong, nb = check_xm.chroma_match(cr, check_xm.beat_chroma(y, beats))
        L.append("%s: %d register writes, most voices sounding at once %d of %d, notes that had to steal a voice: %d"
                 % (tag.upper(), len(opl.writes), peak, opl.nvoices, opl.stolen))
        L.append("  render %.1f s, peak %.1f dBFS; onsets %+d ms against the stems (correlation %.2f); "
                 "pitch content per beat %.2f (wrong-key baseline %.2f) over %d beats"
                 % (len(y) / check_xm.SR, 20 * math.log10(pk + 1e-9), lag * 10, corr, good, wrong, nb))
        L.append("  preview: %s" % os.path.relpath(prev, ROOT))
    print("\n".join(L))
    rep = os.path.join(ROOT, os.path.dirname(c["preview"]), os.path.splitext(os.path.basename(mid))[0] + "_opl_report.txt")
    open(rep, "w").write("\n".join(L) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
