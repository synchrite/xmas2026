"""Reshape a tracker module so the floppy's packer does better on it.

    from modpack import pack_mod        # bytes in, bytes of the same length out

Pattern data is laid out by column (all rows of channel 1's first byte, then its second, ...)
and each sample is stored as differences from the one before; the top bit of byte 1080 (the
first letter of the type tag) is set to mark the file.  src/modpack.h (mod_unpack) puts it back at load.  On the 37 SNES conversions this
makes the packed files 13 % smaller; with all of them packed as one block, 18 %.

    python tools/xm/modpack.py FILE.MOD ...     # report the saving for each file
"""
import lzma
import struct
import sys


def channels(d):
    t = d[1080:1084]
    if t in (b"M.K.", b"M!K!", b"FLT4", b"4CHN"):
        return 4
    if t[1:] == b"CHN" and 49 <= t[0] <= 57:
        return t[0] - 48
    if t[2:] == b"CH" and 49 <= t[0] <= 51 and 48 <= t[1] <= 57:
        return (t[0] - 48) * 10 + (t[1] - 48)
    return 0


def pack_mod(d):
    d = bytes(d)
    if len(d) < 1084 or d[1080] & 0x80:
        return d
    nch = channels(d)
    if not nch:
        return d
    npat = max(d[952:1080]) + 1
    rows = npat * 64
    po, so = 1084, 1084 + rows * nch * 4
    if so > len(d):
        return d
    pat = d[po:so]
    planar = bytearray()
    for c in range(nch):
        for b in range(4):
            planar += pat[c * 4 + b::nch * 4]
    out = bytearray(d[:po]) + planar
    off = so
    for i in range(31):
        n = struct.unpack(">H", d[20 + i * 30 + 22: 20 + i * 30 + 24])[0] * 2
        s = d[off:off + n]
        out += bytes((s[k] - (s[k - 1] if k else 0)) & 255 for k in range(len(s)))
        off += len(s)
    out += d[off:]
    out[1080] |= 0x80
    assert len(out) == len(d)
    return bytes(out)


def packed(raw):
    raw = raw + bytes(-len(raw) % 256)
    return len(lzma.compress(raw, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME,
                                                                    "lc": 3, "lp": 0, "pb": 0, "dict_size": 1 << 20}]))


if __name__ == "__main__":
    a = b = 0
    for p in sys.argv[1:]:
        d = open(p, "rb").read()
        x, y = packed(d), packed(pack_mod(d))
        a += x
        b += y
        print("%-24s %7d -> %7d" % (p.replace("\\", "/").split("/")[-1], x, y))
    if a:
        print("total %d -> %d (%.1f %% smaller)" % (a, b, 100 - 100.0 * b / a))
