"""FastTracker II Extended Module (.xm, format 1.04) writer and reader/validator.

Writer:   Module / Instrument / Sample / Cell  ->  Module.write(path)
Reader:   read(path) parses a file back strictly and raises XMError on anything
          that is structurally wrong.   `python xmfile.py file.xm` prints a summary.

Notes are XM numbers: 1 = C-0 ... 96 = B-7, 97 = key off.  MIDI note m maps to
XM note m - 11 (so MIDI 60, middle C, is XM C-4, the note that plays a sample
at 8363 Hz when relative note and finetune are zero).
"""
import struct
import sys

KEYOFF = 97


class XMError(Exception):
    pass


def midi_to_xm(m):
    return m - 11


class Sample:
    def __init__(self, name, data, bits=8, loop_start=0, loop_len=0, volume=64,
                 relnote=0, finetune=0, pan=128, pingpong=False):
        self.name = name
        self.data = list(data)          # signed ints (8 or 16 bit range)
        self.bits = bits
        self.loop_start = loop_start    # in sample frames
        self.loop_len = loop_len        # 0 = no loop
        self.volume = volume
        self.relnote = relnote
        self.finetune = finetune
        self.pan = pan
        self.pingpong = pingpong

    def nbytes(self):
        return len(self.data) * (2 if self.bits == 16 else 1)


class Instrument:
    def __init__(self, name, sample=None, vol_env=None, sustain=None, fadeout=0,
                 vib=(0, 0, 0, 0)):
        self.name = name
        self.sample = sample
        self.vol_env = vol_env or []    # [(tick, 0..64)], up to 12 points
        self.sustain = sustain          # index of sustain point or None
        self.fadeout = fadeout
        self.vib = vib                  # (type, sweep, depth, rate)


class Cell:
    __slots__ = ("note", "inst", "vol", "fx", "param")

    def __init__(self, note=0, inst=0, vol=0, fx=0, param=0):
        self.note, self.inst, self.vol, self.fx, self.param = note, inst, vol, fx, param

    def key(self):
        return (self.note, self.inst, self.vol, self.fx, self.param)

    def pack(self):
        n, i, v, f, p = self.key()
        if n and i and v and f and p:
            return bytes((n, i, v, f, p))
        mask = (1 if n else 0) | (2 if i else 0) | (4 if v else 0) | (8 if f else 0) | (16 if p else 0)
        return bytes([0x80 | mask] + [x for x in (n, i, v, f, p) if x])


EMPTY = Cell()


class Module:
    def __init__(self, name, channels, speed=6, bpm=125):
        self.name = name
        self.channels = channels
        self.speed = speed
        self.bpm = bpm
        self.restart = 0
        self.instruments = []
        self.patterns = []      # each: list of rows, row = list of Cell per channel
        self.orders = []

    def write(self, path):
        open(path, "wb").write(self.tobytes())

    def tobytes(self):
        if not 1 <= len(self.orders) <= 256 or len(self.patterns) > 256:
            raise XMError("too many orders/patterns")
        out = bytearray()
        out += b"Extended Module: "
        out += self.name.encode("ascii")[:20].ljust(20)
        out += b"\x1a"
        out += b"FastTracker v2.00   "
        out += struct.pack("<H", 0x0104)
        out += struct.pack("<IHHHHHHHH", 276, len(self.orders), self.restart, self.channels,
                           len(self.patterns), len(self.instruments), 1, self.speed, self.bpm)
        out += bytes(self.orders).ljust(256, b"\0")
        for pat in self.patterns:
            data = bytearray()
            for row in pat:
                if len(row) != self.channels:
                    raise XMError("row width")
                for c in row:
                    data += c.pack()
            if len(data) > 65535 or not 1 <= len(pat) <= 256:
                raise XMError("pattern too large")
            out += struct.pack("<IBHH", 9, 0, len(pat), len(data)) + data
        for ins in self.instruments:
            name = ins.name.encode("ascii")[:22].ljust(22)
            s = ins.sample
            if s is None:
                out += struct.pack("<I", 29) + name + b"\0" + struct.pack("<H", 0)
                continue
            h = bytearray()
            h += struct.pack("<I", 263) + name + b"\0" + struct.pack("<H", 1)
            h += struct.pack("<I", 40)
            h += bytes(96)
            env = list(ins.vol_env)[:12]
            for x, y in env:
                h += struct.pack("<HH", x, y)
            h += bytes(4 * (12 - len(env)))
            h += bytes(48)
            etype = 0
            if env:
                etype |= 1
                if ins.sustain is not None:
                    etype |= 2
            h += bytes((len(env), 0, ins.sustain or 0, 0, 0, 0, 0, 0, etype, 0,
                        ins.vib[0], ins.vib[1], ins.vib[2], ins.vib[3]))
            h += struct.pack("<H", ins.fadeout)
            h = h.ljust(263, b"\0")
            out += h
            mul = 2 if s.bits == 16 else 1
            typ = (0x10 if s.bits == 16 else 0)
            if s.loop_len:
                typ |= 2 if s.pingpong else 1
            out += struct.pack("<IIIBbBBbB", len(s.data) * mul, s.loop_start * mul, s.loop_len * mul,
                               s.volume, s.finetune, typ, s.pan, s.relnote, 0)
            out += s.name.encode("ascii")[:22].ljust(22)
            prev = 0
            if s.bits == 16:
                d = bytearray()
                for v in s.data:
                    d += struct.pack("<h", ((v - prev + 32768) & 0xFFFF) - 32768)
                    prev = v
            else:
                d = bytearray(len(s.data))
                for i, v in enumerate(s.data):
                    d[i] = (v - prev) & 0xFF
                    prev = v
            out += d
        return bytes(out)


# ---------------------------------------------------------------- reader

def read(path):
    """Parse an XM strictly.  Returns a dict summary; raises XMError if invalid."""
    d = open(path, "rb").read()

    def need(cond, msg):
        if not cond:
            raise XMError(msg)

    need(len(d) >= 336, "file too short")
    need(d[:17] == b"Extended Module: ", "bad ID text")
    need(d[37] == 0x1A, "missing 0x1A")
    ver = struct.unpack_from("<H", d, 58)[0]
    need(ver == 0x0104, "version %04x is not 1.04" % ver)
    hsize, nord, restart, nch, npat, nins, flags, speed, bpm = struct.unpack_from("<IHHHHHHHH", d, 60)
    need(hsize == 276, "header size %d" % hsize)
    need(1 <= nord <= 256, "song length")
    need(restart < nord, "restart position")
    need(2 <= nch <= 32 and nch % 2 == 0, "channel count %d (FT2 wants an even number, 2..32)" % nch)
    need(npat <= 256 and nins <= 128, "pattern/instrument count")
    need(1 <= speed <= 31 and 32 <= bpm <= 255, "speed/BPM")
    orders = list(d[80:80 + nord])
    need(all(o < npat for o in orders), "order points past last pattern")
    p = 60 + hsize
    info = dict(name=d[17:37].decode("ascii").rstrip(), channels=nch, orders=orders, speed=speed,
                bpm=bpm, linear=bool(flags & 1), patterns=[], instruments=[], size=len(d),
                restart=restart)
    cells = 0
    used_inst = set()
    pattern_bytes = 0
    for pi in range(npat):
        need(p + 9 <= len(d), "pattern header past EOF")
        hl, pack, rows, psize = struct.unpack_from("<IBHH", d, p)
        need(hl == 9 and pack == 0, "pattern %d header" % pi)
        need(1 <= rows <= 256, "pattern %d rows" % pi)
        p += hl
        end = p + psize
        need(end <= len(d), "pattern data past EOF")
        grid = []
        if psize:
            for r in range(rows):
                rowc = []
                for c in range(nch):
                    need(p < end, "pattern %d data ends early" % pi)
                    b = d[p]
                    p += 1
                    v = [0, 0, 0, 0, 0]
                    if b & 0x80:
                        for k in range(5):
                            if b & (1 << k):
                                need(p < end, "pattern %d truncated cell" % pi)
                                v[k] = d[p]
                                p += 1
                    else:
                        need(p + 4 <= end, "pattern %d truncated cell" % pi)
                        v = [b] + list(d[p:p + 4])
                        p += 4
                    need(v[0] <= 97, "pattern %d note %d" % (pi, v[0]))
                    need(v[1] <= nins, "pattern %d uses instrument %d of %d" % (pi, v[1], nins))
                    if v[1]:
                        used_inst.add(v[1])
                    if any(v):
                        cells += 1
                    rowc.append(tuple(v))
                grid.append(rowc)
            need(p == end, "pattern %d has %d stray bytes" % (pi, end - p))
        pattern_bytes += 9 + psize
        info["patterns"].append(grid)
    sample_bytes = 0
    for ii in range(nins):
        need(p + 29 <= len(d), "instrument header past EOF")
        isize = struct.unpack_from("<I", d, p)[0]
        name = d[p + 4:p + 26].decode("ascii", "replace").rstrip("\0 ")
        ns = struct.unpack_from("<H", d, p + 27)[0]
        need(isize >= 29, "instrument %d size" % (ii + 1))
        ins = dict(name=name, samples=[])
        if ns:
            need(isize >= 243, "instrument %d header size %d" % (ii + 1, isize))
            shs = struct.unpack_from("<I", d, p + 29)[0]
            need(shs == 40, "sample header size")
            need(all(x < ns for x in d[p + 33:p + 129]), "note map points past last sample")
            nvp = d[p + 225]
            need(nvp <= 12, "envelope points")
            pts = [struct.unpack_from("<HH", d, p + 129 + 4 * k) for k in range(nvp)]
            need(all(pts[k][0] < pts[k + 1][0] for k in range(nvp - 1)), "envelope x not increasing")
            need(all(y <= 64 for _, y in pts), "envelope y > 64")
            etype = d[p + 233]
            if etype & 2:
                need(d[p + 227] < nvp, "sustain point")
            ins.update(env=pts, env_type=etype, sustain=d[p + 227],
                       vib=tuple(d[p + 235:p + 239]),
                       fadeout=struct.unpack_from("<H", d, p + 239)[0])
        p += isize
        heads = []
        for si in range(ns):
            need(p + 40 <= len(d), "sample header past EOF")
            ln, ls, ll, vol, fine, typ, pan, rel, _ = struct.unpack_from("<IIIBbBBbB", d, p)
            sname = d[p + 18:p + 40].decode("ascii", "replace").rstrip("\0 ")
            need(vol <= 64, "sample volume")
            if typ & 3:
                need(ls + ll <= ln, "instrument %d loop past end" % (ii + 1))
            if typ & 0x10:
                need(ln % 2 == 0 and ls % 2 == 0 and ll % 2 == 0, "odd 16-bit sizes")
            heads.append(dict(name=sname, bytes=ln, loop_start=ls, loop_len=ll, volume=vol, finetune=fine,
                              type=typ, pan=pan, relnote=rel, bits=16 if typ & 0x10 else 8))
            p += 40
        for h in heads:
            need(p + h["bytes"] <= len(d), "sample data past EOF")
            p += h["bytes"]
            sample_bytes += h["bytes"]
        ins["samples"] = heads
        info["instruments"].append(ins)
    need(p == len(d), "%d stray bytes at end of file" % (len(d) - p))
    need(all(1 <= i <= nins and info["instruments"][i - 1]["samples"] for i in used_inst),
         "pattern uses an instrument with no sample")
    rows, secs, sp, bp, fx_used = 0, 0.0, speed, bpm, set()
    for o in orders:                      # play time, following Fxx speed/BPM commands
        for rowc in info["patterns"][o]:
            for v in rowc:
                if v[3] or v[4]:
                    fx_used.add(v[3])
                if v[3] == 0x0F and v[4]:
                    if v[4] < 0x20:
                        sp = v[4]
                    else:
                        bp = v[4]
            rows += 1
            secs += sp * 2.5 / bp
    info.update(cells=cells, pattern_bytes=pattern_bytes, sample_bytes=sample_bytes, rows=rows,
                seconds=secs, used_instruments=sorted(used_inst), effects=sorted(fx_used))
    return info


def summary(info):
    L = []
    L.append("XM '%s': %d bytes, %d channels, %d orders, %d patterns, %d instruments" % (
        info["name"], info["size"], info["channels"], len(info["orders"]), len(info["patterns"]),
        len(info["instruments"])))
    L.append("  speed %d, BPM %d at the start, %s frequency table, %d rows = %.1f s, effects used: %s" % (
        info["speed"], info["bpm"], "linear" if info["linear"] else "Amiga", info["rows"], info["seconds"],
        " ".join("%X" % e for e in info["effects"]) or "none"))
    L.append("  pattern data %d bytes (%d cells in use), sample data %d bytes, headers %d bytes" % (
        info["pattern_bytes"], info["cells"], info["sample_bytes"],
        info["size"] - info["pattern_bytes"] - info["sample_bytes"]))
    for i, ins in enumerate(info["instruments"], 1):
        for s in ins["samples"]:
            L.append("  %2d %-22s %6d bytes %2d-bit loop %s rel %+d fine %+d pan %d" % (
                i, ins["name"], s["bytes"], s["bits"],
                "%d+%d" % (s["loop_start"], s["loop_len"]) if s["type"] & 3 else "-",
                s["relnote"], s["finetune"], s["pan"]))
    return "\n".join(L)


if __name__ == "__main__":
    for f in sys.argv[1:]:
        try:
            print(summary(read(f)))
            print("  structure: OK")
        except XMError as e:
            print("%s: INVALID: %s" % (f, e))
            sys.exit(1)
