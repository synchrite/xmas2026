"""Check the DOS MIDI driver on the build machine, with no sound card.

    python tools/xm/dos/hosttest.py assets/source/music/midi/winter_harvest.mid

Compiles midiplay.c against fake I/O ports (zig cc), plays the file in simulated
time, and checks what the driver wrote:
  mpu   the bytes sent to the MPU-401 port are the file's own notes, at the right times
  mt32  the same, on channels shifted up one, with MT-32 program numbers
  opl3 / opl2   the FM register writes, if build/third_party has the emulator and
        instruments: voices used, and the notes the chip was asked to play
"""
import os
import struct
import subprocess
import sys
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import midi  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(ROOT, "build", "dos")


def run(mid, mode, full=False):
    os.makedirs(OUT, exist_ok=True)
    exe = os.path.join(OUT, "hosttest_gm.exe" if full else "hosttest.exe")
    cmd = ["zig", "cc", "-O1"] + (["-DMID_FULL_GM"] if full else []) + \
          ["-I", os.path.join(HERE, "mock"), "-I", HERE, os.path.join(HERE, "hosttest.c"), os.path.join(HERE, "midiplay.c"), "-o", exe]
    if subprocess.run(cmd).returncode:           # zig's cache sometimes trips over itself: once more
        subprocess.run(cmd, check=True)
    log = os.path.join(OUT, "host_%s.log" % mode)
    subprocess.run([exe, mid, mode, log], check=True)
    raw = open(log, "rb").read()
    return [struct.unpack_from("<IHBB", raw, i) for i in range(0, len(raw), 8)]


def raw_sysex(mid):
    """number of system-exclusive messages in the file"""
    import smf as _smf
    return _smf.read(mid).sysex


def parse_stream(recs):
    """MPU data bytes -> [(usec, status, a, b)], sysex as (usec, 0xF0, bytes, None)."""
    out, status, need, buf, sysex = [], 0, 0, [], None
    for us, port, val, kind in recs:
        if kind != 0:
            continue
        if sysex is not None:
            sysex.append(val)
            if val == 0xF7:
                out.append((us, 0xF0, bytes(sysex), None))
                sysex = None
            continue
        if val == 0xF0:
            sysex = []
            continue
        if val & 0x80:
            status, buf = val, []
            need = 1 if val & 0xF0 in (0xC0, 0xD0) else 2
            continue
        buf.append(val)
        if len(buf) == need:
            out.append((us, status, buf[0], buf[1] if need == 2 else 0))
            buf = []
    return out


def smf(events, ppq=480):
    """[(tick, bytes)] -> format 0 file at 120 BPM."""
    trk, last = bytearray(), 0
    for tick, data in sorted(events, key=lambda e: e[0]):
        d, v = tick - last, []
        last = tick
        v.append(d & 0x7F)
        d >>= 7
        while d:
            v.insert(0, 0x80 | (d & 0x7F))
            d >>= 7
        trk += bytes(v) + data
    trk += b"\x00\xFF\x2F\x00"
    return b"MThd" + struct.pack(">IHHH", 6, 0, 1, ppq) + b"MTrk" + struct.pack(">I", len(trk)) + bytes(trk)


def general_midi_checks():
    """Things an arbitrary General MIDI file uses that the project's own tune does not."""
    ok = True
    # 1. every program and every drum of the full set makes sound
    ev, t = [], 0
    for prog in range(128):
        ev += [(t, bytes([0xC0, prog])), (t, bytes([0x90, 60, 100])), (t + 200, bytes([0x80, 60, 0]))]
        t += 240
    for drum in range(35, 84):
        ev += [(t, bytes([0x99, drum, 100])), (t + 100, bytes([0x89, drum, 0]))]
        t += 240
    path = os.path.join(OUT, "t_all.mid")
    open(path, "wb").write(smf(ev))
    w = [(us, reg, val) for us, reg, val, k in run(path, "opl2", full=True) if k == 2]
    keyon = [us for us, reg, val in w if 0xB0 <= (reg & 0xFF) <= 0xB8 and val & 0x20]
    slots = sorted(set(us // 250000 for us in keyon))          # 240 ticks at 120 BPM = 250 ms per note
    have = sum(1 for line in open(os.path.join(HERE, "oplbank_gm.h")) if line.startswith("    {") and "0x" in line)
    print("gm   full set: %d of the %d instruments in the table keyed the chip (128 programs + drums 35-81 and 83; "
          "the source set has no drum 69)" % (len(slots), have))
    ok &= len(slots) == have and have >= 174
    w2 = [(us, reg, val) for us, reg, val, k in run(path, "opl2") if k == 2]
    k2 = sorted(set(us // 250000 for us, reg, val in w2 if 0xB0 <= (reg & 0xFF) <= 0xB8 and val & 0x20))
    print("gm   small set: %d programs still sound (missing ones fall back to the first instrument in the table); "
          "%d drums sound" % (sum(1 for x in k2 if x < 128), sum(1 for x in k2 if x >= 128)))
    ok &= sum(1 for x in k2 if x < 128) == 128

    # 2. expression, pitch bend, sustain pedal on FM
    ev = [(0, bytes([0xC0, 73])), (0, bytes([0x90, 60, 100])),
          (480, bytes([0xB0, 11, 40])),                         # expression down
          (960, bytes([0xE0, 0x00, 0x60])),                     # bend up one semitone
          (1440, bytes([0xB0, 64, 127])), (1920, bytes([0x80, 60, 0])),   # pedal, then release the key
          (2880, bytes([0xB0, 64, 0])), (3360, bytes([0x90, 64, 1])), (3400, bytes([0x80, 64, 0]))]
    path = os.path.join(OUT, "t_ctl.mid")
    open(path, "wb").write(smf(ev))
    w = [(us / 1e6, reg, val) for us, reg, val, k in run(path, "opl2", full=True) if k == 2]
    car = [(t, val & 0x3F) for t, reg, val in w if 0x40 <= reg <= 0x55 and 0.4 < t < 0.9]
    quieter = any(lv > 20 for t, lv in car)
    fn0 = [(val, t) for t, reg, val in w if 0xA0 <= reg <= 0xA8 and t < 0.4]
    fn1 = [(val, t) for t, reg, val in w if 0xA0 <= reg <= 0xA8 and 0.9 < t < 1.4]
    b1 = [val for t, reg, val in w if 0xB0 <= reg <= 0xB8 and 0.9 < t < 1.4]
    bent = bool(fn0 and fn1 and b1) and fn1[-1][0] != fn0[-1][0] and bool(b1[-1] & 0x20)
    offs = [t for t, reg, val in w if 0xB0 <= reg <= 0xB8 and not val & 0x20 and 0.1 < t < 3.4]
    held = bool(offs) and min(offs) >= 2.99              # key released at 2.0 s, pedal lifted at 3.0 s
    print("gm   FM controllers: expression lowers the level: %s; pitch bend retunes a sounding note: %s; "
          "sustain pedal holds the note until it lifts: %s" % (quieter, bent, held))
    ok &= quieter and bent and held

    # 3. the same file on the MIDI port: every message passes through untouched
    recs = run(path, "gm")
    # the driver's own "all notes off / reset controllers" at start and stop are not part of the file
    got = [(st, a, b) for us, st, a, b in parse_stream(recs)
           if st != 0xF0 and not (st & 0xF0 == 0xB0 and a in (121, 123))]     # nor are its device resets
    want = [(d[0], d[1], d[2] if len(d) > 2 else 0) for _, d in ev]
    print("gm   MIDI port: %d of %d channel messages (program, controllers, pitch bend, notes) passed through unchanged"
          % (sum(1 for g, x in zip(got, want) if g == x), len(want)))
    ok &= got == want
    return ok


def main(mid):
    m = midi.read(mid)
    ok = True
    want_on = sorted((round(m.seconds(n.start) * 1e6), n.chan, n.pitch, n.vel) for n in m.notes)
    for mode in ("mpu", "mt32"):
        recs = run(mid, mode)
        cmds = [v for _, _, v, k in recs if k == 1]
        ev = parse_stream(recs)
        ons = sorted((us, st & 15, a, b) for us, st, a, b in ev if st & 0xF0 == 0x90 and b)
        offs = sum(1 for us, st, a, b in ev if st & 0xF0 == 0x80 or (st & 0xF0 == 0x90 and not b))
        shift = 1 if mode == "mt32" else 0
        exp = sorted((t, ch + (shift if ch != 9 else 0), p, v) for t, ch, p, v in want_on)
        same = len(ons) == len(exp) and all(a[1:] == b[1:] for a, b in zip(ons, exp))
        late = max((a[0] - b[0] for a, b in zip(ons, exp)), default=0)
        early = min((a[0] - b[0] for a, b in zip(ons, exp)), default=0)
        progs = {st & 15: a for us, st, a, b in ev if st & 0xF0 == 0xC0}
        sysex = [e for e in ev if e[1] == 0xF0]
        print("%-4s commands %s; %d note-ons (%d in the file), %d note-offs; notes identical: %s; "
              "timing %+.1f..%+.1f ms against the file" % (
                  mode, " ".join("%02X" % c for c in cmds), len(ons), len(exp), offs, same, early / 1000.0, late / 1000.0))
        print("     programs sent (channel: program, 1-based): %s; reset messages passed on: %d" % (
            ", ".join("%d: %d" % (c + 1, p + 1) for c, p in sorted(progs.items())), len(sysex)))
        ok &= same and offs == len(exp) and -2000 <= early and late <= 2000
        if mode == "mpu":
            # the file's own system messages, plus the driver's General MIDI and GS resets at open and close
            ok &= len(sysex) == raw_sysex(mid) + 4
        else:
            ok &= len(sysex) == 2 and 0 not in set(c for _, c, _, _ in ons)     # only the MT-32 reset at open and close
    for mode in ("opl3", "opl2"):
        recs = run(mid, mode)
        w = [(us, reg, val) for us, reg, val, k in recs if k == 2]
        keyon = [(us, reg, val) for us, reg, val in w if (reg & 0xFF) >= 0xB0 and (reg & 0xFF) <= 0xB8 and val & 0x20]
        chans = set(reg for _, reg, _ in keyon)
        print("%-4s %d register writes, %d key-ons on %d chip channels%s" % (
            mode, len(w), len(keyon), len(chans), "" if mode == "opl3" else " (first voice of each instrument only)"))
        # On OPL2 a note may be left out when all nine voices hold more important parts (channel
        # priority, see midiplay.c): allow 2 %.  An OPL3 plays every note.
        ok &= len(chans) <= (18 if mode == "opl3" else 9) and len(keyon) >= len(m.notes) * (1.0 if mode == "opl3" else 0.98)
        if mode == "opl2":
            ok &= all(reg < 0x100 for _, reg, _ in w)
    # a clock that jumps must not make the tune run away
    recs = run(mid, "jump")
    ons = [us for us, st, a, b in parse_stream(recs) if st & 0xF0 == 0x90 and b]
    length = m.seconds(max(n.start for n in m.notes))
    print("jump ten absurd time steps: the last note still starts at %.1f s (%.1f s in the file)" % (
        max(ons) / 1e6, length))
    ok &= abs(max(ons) / 1e6 - length) < 0.05 and len(ons) == len(m.notes)
    ok &= general_midi_checks()
    print("RESULT:", "pass" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
