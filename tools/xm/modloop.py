"""Store a looping tune once.

Many of the SNES conversions hold their loop twice (the recording ran on into a second pass).
find(d) looks for that; cut(d, period, start) keeps the rows up to the end of the first pass and
marks the file so src/modplay.c goes back to `start` when it runs off the end: byte 951 gets
0x80 | order and byte 19 (the last letter of the song's name, which nothing shows) the row.
The player then plays on until the length in the tune table, as before, so nothing is shorter.

    python tools/xm/modloop.py gift/FILE.MOD ...     # report what would be cut
"""
import sys
import numpy as np
sys.path.insert(0, __file__.replace('\\', '/').rsplit('/', 1)[0])
from modpack import channels


def rows_of(d):
    nch = channels(d)
    L = d[950]
    order = list(d[952:952 + L])
    npat = max(d[952:1080]) + 1
    if not nch or order != list(range(L)) or npat != L or d[951] & 0x80:
        return None
    pat = np.frombuffer(d[1084:1084 + npat * 64 * nch * 4], np.uint8).reshape(L * 64, nch, 4)
    return nch, L, (pat[:, :, 0].astype(np.int32) & 15) * 256 + pat[:, :, 1]


def loose(key, s, lo=0):
    """the share of rows with notes, from lo on, whose notes are there again s rows later, give or take a row"""
    n = len(key) - s - 1
    if n - lo < 64:
        return 0.0, 0
    a = key[lo:n]
    hit = np.zeros(a.shape, bool)
    for k in (-1, 0, 1):
        hit |= a == key[lo + s + k:n + s + k]
    has = a != 0
    tot = int(has.sum())
    return (float((hit & has).sum()) / tot if tot else 0.0), tot


def find(d, need=0.93):
    """(period, start row, end row, how well the second pass matches) or None"""
    r = rows_of(d)
    if not r:
        return None
    nch, L, key = r
    n = len(key)
    has = (key != 0).any(1)
    best = (0, 0)
    for s in range(256, n - 128):
        m = ((key[:n - s] == key[s:]).all(1) & has[:n - s]).sum()
        t = has[:n - s].sum()
        if t > 150 and m / t > best[0]:
            best = (m / t, s)
    period = best[1]
    if not period:
        return None
    # the first place from which everything comes round again, then the first pattern end a period after it
    for start in range(0, n - period - 128, 16):
        q, tot = loose(key, period, start)
        if tot < 100:
            return None
        if q >= need:
            break
    else:
        return None
    end = -(-(start + period) // 64) * 64
    start = end - period
    if end >= n - 63:
        return None
    q, tot = loose(key, period, start)
    return period, start, end, q


def cut(d, period, start):
    d = bytearray(d)
    nch = channels(d)
    L = d[950]
    end = start + period
    assert end % 64 == 0 and 0 <= start and end // 64 <= L
    keep = end // 64
    out = d[:1084 + keep * 64 * nch * 4] + d[1084 + L * 64 * nch * 4:]
    out[950] = keep
    out[951] = 0x80 | (start // 64)
    out[19] = start % 64
    for i in range(keep, 128):
        out[952 + i] = 0
    return bytes(out)


if __name__ == '__main__':
    from modpack import pack_mod, packed
    tot = 0
    for p in sys.argv[1:]:
        d = open(p, 'rb').read()
        f = find(d)
        name = p.replace('\\', '/').split('/')[-1]
        if not f:
            print('%-14s no clean loop' % name)
            continue
        a, b = packed(pack_mod(d)), packed(pack_mod(cut(d, f[0], f[1])))
        tot += a - b
        print('%-14s loop %5d rows, from row %5d to %5d of %5d, second pass %.0f%% alike: %6d -> %6d' % (name, f[0], f[1], f[2], d[950] * 64, f[3] * 100, a, b))
    print('saved', tot)
