"""Test of tools/xm/spc2mod.c on a made-up SNES music dump.

    python tools/xm/spc2mod_test.py

Builds a small .spc by hand: a 16-sample sine wave in the chip's BRR format and a driver of
about 150 bytes of SPC700 code that plays a five-note tune on voice 0 (ADSR, held) and a
decaying note on voice 1 (GAIN, exponential) every 300 ms off timer 0.  Converts it, reads the
module back and checks the notes, their pitch, the row timing and the volume envelope.

This proves the chain (processor core, timers, chip registers, BRR, resampling, periods, rows).
It uses perhaps forty of the processor's 256 instructions: a real game's driver uses many more,
so a real .spc is still the real test."""
import math
import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BUILD = os.path.join(ROOT, "build")
PITCHES = [0x1000, 0x1200, 0x1400, 0x1800, 0x0C00]


class Asm:
    def __init__(self, org):
        self.org, self.b, self.labels, self.fix = org, bytearray(), {}, []

    def label(self, name):
        self.labels[name] = self.org + len(self.b)

    def raw(self, *bs):
        self.b += bytes(bs)

    def movd(self, d, imm):          # MOV d,#imm
        self.raw(0x8F, imm, d)

    def dsp(self, reg, val):
        self.movd(0xF2, reg)
        self.movd(0xF3, val)

    def rel(self, op, name):         # a branch
        self.raw(op, 0)
        self.fix.append((len(self.b) - 1, name, "rel"))

    def abs(self, op, name):         # an instruction with a 16-bit address
        self.raw(op, 0, 0)
        self.fix.append((len(self.b) - 2, name, "abs"))

    def done(self):
        for pos, name, kind in self.fix:
            t = self.labels[name]
            if kind == "abs":
                self.b[pos:pos + 2] = struct.pack("<H", t)
            else:
                self.b[pos] = (t - (self.org + pos + 1)) & 0xFF
        return bytes(self.b)


def make_spc(path):
    ram = bytearray(65536)
    # sample directory at $0200: sample 0 starts and loops at $0300
    ram[0x200:0x204] = struct.pack("<HH", 0x300, 0x300)
    # one BRR block: range 12, filter 0, loop + end; 16 nibbles of a sine
    nib = [max(-8, min(7, int(round(7 * math.sin(2 * math.pi * (i + 0.5) / 16))))) & 15 for i in range(16)]
    ram[0x300] = (12 << 4) | 3
    for i in range(8):
        ram[0x301 + i] = (nib[2 * i] << 4) | nib[2 * i + 1]
    a = Asm(0x400)
    a.dsp(0x5D, 0x02); a.dsp(0x0C, 0x7F); a.dsp(0x1C, 0x7F); a.dsp(0x6C, 0x20); a.dsp(0x5C, 0x00)
    a.dsp(0x00, 0x7F); a.dsp(0x01, 0x40); a.dsp(0x04, 0x00); a.dsp(0x05, 0xFF); a.dsp(0x06, 0xE0)   # voice 0: ADSR, held
    a.dsp(0x10, 0x30); a.dsp(0x11, 0x7F); a.dsp(0x14, 0x00); a.dsp(0x15, 0x00)                      # voice 1: GAIN
    a.dsp(0x12, 0x00); a.dsp(0x13, 0x08)
    a.movd(0xFA, 80)                 # timer 0: 80 / 8000 Hz = 10 ms
    a.movd(0xF1, 0x01)
    a.raw(0xCD, 0x00)                # MOV X,#0
    a.label("loop")
    a.movd(0xF2, 0x02); a.abs(0xF5, "table"); a.raw(0xC4, 0xF3); a.raw(0x3D)     # pitch low  = table[X++]
    a.movd(0xF2, 0x03); a.abs(0xF5, "table"); a.raw(0xC4, 0xF3); a.raw(0x3D)     # pitch high = table[X++]
    a.dsp(0x17, 0x7F)                # voice 1: full level at once
    a.dsp(0x4C, 0x03)                # key on both
    a.raw(0x8D, 1); a.abs(0x3F, "wait")
    a.dsp(0x17, 0xB4)                # voice 1: exponential decay, rate 20
    a.raw(0x8D, 24); a.abs(0x3F, "wait")
    a.dsp(0x5C, 0x01)                # key off voice 0
    a.raw(0x8D, 5); a.abs(0x3F, "wait")
    a.dsp(0x5C, 0x00)
    a.raw(0xC8, 2 * len(PITCHES))    # CMP X,#n
    a.rel(0xD0, "loop")              # BNE loop
    a.raw(0xCD, 0x00)
    a.rel(0x2F, "loop")              # BRA loop
    a.label("wait")                  # wait Y ticks of timer 0
    a.raw(0xE4, 0xFD)                # MOV A,$FD
    a.rel(0xF0, "wait")              # BEQ wait
    a.raw(0xDC)                      # DEC Y
    a.rel(0xD0, "wait")              # BNE wait
    a.raw(0x6F)                      # RET
    a.label("table")
    for p in PITCHES:
        a.raw(p & 255, p >> 8)
    code = a.done()
    ram[0x400:0x400 + len(code)] = code
    hdr = bytearray(0x100)
    hdr[0:33] = b"SNES-SPC700 Sound File Data v0.30"
    hdr[33:35] = b"\x1a\x1a"
    hdr[0x23] = 26
    hdr[0x25:0x27] = struct.pack("<H", 0x400)
    hdr[0x2A] = 0x02
    hdr[0x2B] = 0xEF
    hdr[0x2E:0x2E + 13] = b"spc2mod test "
    open(path, "wb").write(bytes(hdr) + bytes(ram) + bytes(128) + bytes(64) + bytes(64))


def read_mod(path):
    d = open(path, "rb").read()
    tag = d[1080:1084]
    nch = 4 if tag == b"M.K." else int(tag[:1])
    smp = []
    for i in range(31):
        h = d[20 + i * 30: 50 + i * 30]
        smp.append(dict(len=struct.unpack(">H", h[22:24])[0] * 2, lstart=struct.unpack(">H", h[26:28])[0] * 2,
                        llen=struct.unpack(">H", h[28:30])[0] * 2))
    n = d[950]
    orders = list(d[952:952 + n])
    rows = []
    for o in orders:
        base = 1084 + o * 64 * nch * 4
        for r in range(64):
            row = []
            for c in range(nch):
                p = d[base + (r * nch + c) * 4: base + (r * nch + c) * 4 + 4]
                row.append(((p[0] & 0xF0) | (p[2] >> 4), ((p[0] & 15) << 8) | p[1], p[2] & 15, p[3]))
            rows.append(row)
    return dict(nch=nch, smp=smp, rows=rows)


def main():
    os.makedirs(BUILD, exist_ok=True)
    exe = os.path.join(BUILD, "spc2mod.exe" if os.name == "nt" else "spc2mod")
    src = os.path.join(ROOT, "tools", "xm", "spc2mod.c")
    for _ in range(2):               # zig's cache sometimes fails the first time
        if subprocess.run(["zig", "cc", "-O2", src, "-o", exe], capture_output=True).returncode == 0:
            break
    spc, mod = os.path.join(BUILD, "spc2mod_test.spc"), os.path.join(BUILD, "spc2mod_test.mod")
    make_spc(spc)
    r = subprocess.run([exe, spc, mod, "--secs", "9", "-v"], capture_output=True, text=True)
    print(r.stderr.strip())
    print(r.stdout.strip())
    if r.returncode:
        sys.exit("FAIL: the converter returned %d" % r.returncode)
    m = read_mod(mod)
    rows = m["rows"]
    speed = [c[3] for c in rows[0] if c[2] == 15 and c[3] < 32][0]
    bpm = [c[3] for c in rows[0] if c[2] == 15 and c[3] >= 32][0]
    row_s = speed * 2.5 / bpm
    fails = []
    lead = bass = lead_c = None
    for c in range(m["nch"]):
        notes = [(i, cell) for i, row in enumerate(rows) for cell in [row[c]] if cell[1] and cell[2] != 3]
        if not notes:
            continue
        if len(set(cell[1] for _, cell in notes)) > 1:
            lead, lead_c = notes, c
        else:
            bass = (c, notes)
    if not lead or not bass:
        sys.exit("FAIL: expected one channel with a tune and one with a repeated note")
    L = m["smp"][lead[0][1][0] - 1]["llen"]
    worst = 0
    for k, (i, cell) in enumerate(lead):
        want = 2000.0 * PITCHES[k % len(PITCHES)] / 0x1000
        got = 3546894.6 / cell[1] / L
        cents = 1200 * math.log2(got / want)
        worst = max(worst, abs(cents))
    print("tune: %d notes, sample loop %d, worst pitch error %.1f cents" % (len(lead), L, worst))
    if worst > 12:
        fails.append("pitch is off by %.1f cents" % worst)
    gaps = [(lead[k + 1][0] - lead[k][0]) * row_s for k in range(len(lead) - 1)]
    print("time between notes: %.3f to %.3f s (the driver plays one every 0.300 s), rows of %.1f ms" % (min(gaps), max(gaps), row_s * 1000))
    if abs(min(gaps) - 0.3) > 0.012 or abs(max(gaps) - 0.3) > 0.012:
        fails.append("notes are not 300 ms apart")
    if len(lead) < 28:
        fails.append("only %d of about 30 notes" % len(lead))
    c, notes = bass
    i0, i1 = notes[1][0], notes[2][0]
    vols = [rows[i][c][3] for i in range(i0, i1) if rows[i][c][2] == 12]
    print("decaying voice, volumes over one note:", vols)
    if len(vols) < 4 or vols != sorted(vols, reverse=True) or vols[-1] >= vols[0]:
        fails.append("the decaying voice's volume does not fall")
    offs = [rows[i][lead_c] for i in range(lead[1][0], lead[2][0])]
    if not any(cell[2] == 12 and cell[3] == 0 for cell in offs):
        fails.append("the held voice is not silenced at key off")
    print("RESULT:", "pass" if not fails else "FAIL: " + "; ".join(fails))
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
