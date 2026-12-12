"""Measure FM instruments by playing single notes through the real driver and the chip
emulator.  Nobody here can hear them; this says how loud, how fast, how long, how
bright and whether the pitch is where it should be.

    python tools/xm/bank_check.py 9 8 14 d83          (programs, d<note> for drums)
    python tools/xm/bank_check.py --used              (everything in oplbank.h)
    python tools/xm/bank_check.py --all --json build/xm/bank_levels.json
    python tools/xm/bank_check.py 9 --freedoom        (the Freedoom version, without ours on top)
    python tools/xm/bank_check.py --demo              (build/preview/fm_instruments_*.mp3)
    python tools/xm/bank_check.py --levels            (measure all, write bank_levels.json, rebuild the bank;
                                                       run after changing or adding an instrument)

Columns (note 72 for programs, held 0.8 s, velocity 100, volume 100):
  level  loudest 50 ms, dBFS      att   ms to reach 70 % of the peak
  hold   level at 0.75 s relative to the peak (0 = sustained, very negative = struck)
  ring   ms after the key is released (or struck, for drums) until it is 20 dB down
  cent   spectral centroid in Hz   pitch  semitones from the expected note (octaves folded)
"""
import json
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm_patches      # noqa: E402
import fmtools         # noqa: E402
import make_opl_bank   # noqa: E402
import smf             # noqa: E402

RATE = fmtools.RATE
SLOT = 3.0             # seconds per test note
HOLD = 0.8


def test_file(ids, path, note=72):
    ppq = 480                                   # 120 BPM: 960 ticks per second
    msgs = [(0, 0, smf.tempo(500000))]
    for i, ident in enumerate(ids):
        t = int((0.1 + i * SLOT) * 960)
        if ident >= 128:
            msgs.append((t, 2, bytes([0x99, ident - 128, 100])))
            msgs.append((t + int(HOLD * 960), 1, bytes([0x89, ident - 128, 0])))
        else:
            msgs.append((t - 10, 1, bytes([0xC0, ident])))
            msgs.append((t, 2, bytes([0x90, note, 100])))
            msgs.append((t + int(HOLD * 960), 1, bytes([0x80, note, 0])))
    smf.write(path, ppq, msgs, int((0.1 + len(ids) * SLOT) * 960))


def measure(seg, expect_hz):
    m = seg.mean(axis=1)
    env = np.sqrt(np.convolve(m ** 2, np.ones(441) / 441.0, mode="same"))        # 10 ms RMS
    pk = env.max()
    if pk < 1e-5:
        return None
    n50 = int(0.05 * RATE)
    blocks = [np.sqrt(np.mean(m[i:i + n50] ** 2)) for i in range(0, len(m) - n50, n50 // 2)]
    level = 20 * np.log10(max(blocks))
    ipk = int(np.argmax(env))
    att = int(np.argmax(env >= 0.7 * pk)) / RATE * 1000
    hold = 20 * np.log10(env[int(0.75 * RATE)] / pk + 1e-9)
    start = int(HOLD * RATE) if hold > -15 else ipk
    ref = env[start]
    below = np.nonzero(env[start:] < ref * 0.1)[0]
    ring = below[0] / RATE * 1000 if len(below) else 9999
    w = m[:int(0.5 * RATE)] * np.hanning(int(0.5 * RATE))
    sp = np.abs(np.fft.rfft(w))
    fr = np.fft.rfftfreq(len(w), 1.0 / RATE)
    cent = float((sp * fr).sum() / (sp.sum() + 1e-12))
    pitch = None
    if expect_hz:
        # strongest partial near a multiple of the expected fundamental: report how far the
        # nearest octave of the expected note is from the lowest strong partial
        strong = fr[(sp > sp.max() * 0.25) & (fr > 40)]
        if len(strong):
            f0 = strong[0]
            st = 12 * np.log2(f0 / expect_hz)
            pitch = st - 12 * round(st / 12.0), int(round(st / 12.0))
    return dict(level=level, att=att, hold=hold, ring=ring, cent=cent, pitch=pitch)


def run(ids, note=72, own=True, levels=None):
    """-> {(id, device): measurement}.  levels={}: measure with no OPL2 make-up gain."""
    b = fm_patches.bank(own)
    gm = os.path.join(os.path.dirname(make_opl_bank.OUT), "oplbank_gm.h")
    make_opl_bank.write(gm, [b[i] for i in sorted(b)], "The whole General MIDI set.", quiet=True, levels=levels)
    os.makedirs(fmtools.OUT, exist_ok=True)
    mid = os.path.join(fmtools.OUT, "_bank_check.mid")
    test_file(ids, mid, note)
    res = {}
    for dev in ("opl2", "opl3"):
        _, y = fmtools.render(mid, dev, full=True)
        for i, ident in enumerate(ids):
            a = int((0.1 + i * SLOT) * RATE)
            seg = y[a:a + int((SLOT - 0.05) * RATE)]
            hz = None if ident >= 128 else 440.0 * 2 ** ((note - 69) / 12.0)
            res[(ident, dev)] = measure(seg, hz)
    if not own or levels is not None:            # put the real bank back
        b = fm_patches.bank()
        make_opl_bank.write(gm, [b[i] for i in sorted(b)], "The whole General MIDI set.", quiet=True)
    return res


def show(ids, res, b):
    print("%-5s %-16s %-4s %6s %5s %6s %6s %6s  %s" % ("id", "name", "chip", "level", "att", "hold", "ring", "cent", "pitch"))
    for ident in ids:
        for dev in ("opl2", "opl3"):
            r = res[(ident, dev)]
            label = ("d%d" % (ident - 128)) if ident >= 128 else str(ident)
            if r is None:
                print("%-5s %-16s %-4s silent" % (label, b[ident].get("name", ""), dev))
                continue
            p = "" if r["pitch"] is None else "%+.2f st, octave %+d" % r["pitch"]
            print("%-5s %-16s %-4s %6.1f %5.0f %6.1f %6.0f %6.0f  %s" % (
                label, (b[ident].get("name") or "")[:16], dev, r["level"], r["att"], r["hold"], r["ring"], r["cent"], p))


def demo():
    """A listening sheet: each of the Christmas instruments playing a short phrase."""
    b = fm_patches.bank()
    phrase = [72, 76, 79, 84, 79, 76, 72]
    rows = [(9, "glockenspiel", 12), (8, "celesta", 12), (14, "tubular bells", 0), (10, "music box", 12), (11, "vibraphone", 0),
            (46, "harp", 0), (48, "strings", 0), (52, "choir", 0), (19, "church organ", 0), (61, "brass", 0), (73, "flute", 0)]
    msgs = [(0, 0, smf.tempo(500000))]
    t = 240
    for prog, _, tr in rows:
        msgs.append((t - 20, 1, bytes([0xC0, prog])))
        for k, n in enumerate(phrase):
            msgs.append((t, 2, bytes([0x90, n + tr, 100])))
            msgs.append((t + (900 if k == len(phrase) - 1 else 400), 1, bytes([0x80, n + tr, 0])))
            t += 480
        t += 1900
    for k in range(16):                          # sleigh bells on the beat, then with a kick and snare
        msgs.append((t, 2, bytes([0x99, 83, 100 if k % 2 == 0 else 70])))
        msgs.append((t + 100, 1, bytes([0x89, 83, 0])))
        if k >= 8:
            d = 36 if k % 4 == 0 else 38 if k % 4 == 2 else 0
            if d:
                msgs.append((t, 2, bytes([0x99, d, 100])))
                msgs.append((t + 100, 1, bytes([0x89, d, 0])))
        t += 480
    mid = os.path.join(fmtools.OUT, "_bank_demo.mid")
    smf.write(mid, 480, msgs, t + 960)
    for dev in ("opl2", "opl3"):
        st, y = fmtools.render(mid, dev, full=True)
        out = os.path.join(fmtools.ROOT, "build", "preview", "fm_instruments_%s.mp3" % dev)
        fmtools.mp3(y, out, gain_db=9)
        print("wrote", os.path.relpath(out, fmtools.ROOT), "(order: %s, sleigh bells)" % ", ".join(r[1] for r in rows))


def main(argv):
    own = "--freedoom" not in argv
    b = fm_patches.bank(own)
    if "--demo" in argv:
        return demo()
    if "--levels" in argv:
        # raw level of every instrument on both chips, with no make-up gain: the input for
        # the per-instrument OPL2 'boost' in the bank (make_opl_bank.py)
        ids = sorted(b)
        lo, hi = run(ids, 60, levels={}), run(ids, 72, levels={})
        out = {}
        for i in ids:
            row = []
            for dev in ("opl2", "opl3"):
                v = [r[(i, dev)]["level"] for r in (lo, hi) if r[(i, dev)]]
                row.append(round(sum(v) / len(v), 1) if v else None)
            out[str(i)] = row
        with open(make_opl_bank.LEVELS, "w", newline="\n") as f:
            f.write("{\n" + ",\n".join('"%s": %s' % (k, json.dumps(v)) for k, v in out.items()) + "\n}\n")
        print("wrote", os.path.relpath(make_opl_bank.LEVELS, fmtools.ROOT))
        make_opl_bank.main([], quiet=True)
        return
    ids = []
    for a in argv:
        if a.startswith("d") and a[1:].isdigit():
            ids.append(128 + int(a[1:]))
        elif a.isdigit():
            ids.append(int(a))
    if "--all" in argv:
        ids = sorted(b)
    elif "--used" in argv:
        import fm_table
        progs, drums = make_opl_bank.used([r["mid"] for r in fm_table.table()])
        ids = sorted(progs) + [128 + d for d in sorted(drums) if 128 + d in b]
    res = run(ids, own=own)
    show(ids, res, b)
    if "--json" in argv:
        path = argv[argv.index("--json") + 1]
        out = {}
        for ident in ids:
            out[str(ident)] = {dev: (None if res[(ident, dev)] is None else
                                     {k: (round(v, 1) if isinstance(v, float) else v) for k, v in res[(ident, dev)].items() if k != "pitch"})
                               for dev in ("opl2", "opl3")}
        json.dump(out, open(path, "w"), indent=0, sort_keys=True)
        print("wrote", path)


if __name__ == "__main__":
    main(sys.argv[1:])
