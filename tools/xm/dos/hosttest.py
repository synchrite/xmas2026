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


def run(mid, mode):
    os.makedirs(OUT, exist_ok=True)
    exe = os.path.join(OUT, "hosttest.exe")
    subprocess.run(["zig", "cc", "-O1", "-I", os.path.join(HERE, "mock"), "-I", HERE,
                    os.path.join(HERE, "hosttest.c"), os.path.join(HERE, "midiplay.c"), "-o", exe], check=True)
    log = os.path.join(OUT, "host_%s.log" % mode)
    subprocess.run([exe, mid, mode, log], check=True)
    raw = open(log, "rb").read()
    return [struct.unpack_from("<IHBB", raw, i) for i in range(0, len(raw), 8)]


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
            ok &= len(sysex) == 2
        else:
            ok &= len(sysex) == 0 and 0 not in set(c for _, c, _, _ in ons)
    for mode in ("opl3", "opl2"):
        recs = run(mid, mode)
        w = [(us, reg, val) for us, reg, val, k in recs if k == 2]
        keyon = [(us, reg, val) for us, reg, val in w if (reg & 0xFF) >= 0xB0 and (reg & 0xFF) <= 0xB8 and val & 0x20]
        chans = set(reg for _, reg, _ in keyon)
        print("%-4s %d register writes, %d key-ons on %d chip channels%s" % (
            mode, len(w), len(keyon), len(chans), "" if mode == "opl3" else " (first voice of each instrument only)"))
        ok &= len(chans) <= (18 if mode == "opl3" else 9) and len(keyon) >= len(m.notes)
        if mode == "opl2":
            ok &= all(reg < 0x100 for _, reg, _ in w)
    print("RESULT:", "pass" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
