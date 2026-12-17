#!/usr/bin/env python3
"""Report every asset in an XM26 .DAT with its size on disk.

Format (see src/dat.c): magic 'XM26', u16 version, u16 entry count,
768-byte palette, 1024-byte lighting table, then per entry
  char name[16]; u16 type; s16 x; s16 y; u16 w; u16 h; s16 px; s16 py;
  u32 raw; u32 comp;
followed by `comp` bytes of raw LZMA1 data.  Type 0 is an image (its pixels are
its own `comp` bytes, or the next `raw` bytes of the open group when comp is 0),
type 1 a hotspot, type 2 a group blob, type 3 an alias of an earlier image.
A grouped frame's own cost is its share of the group it sits in.
"""
import struct
import sys

HDR = struct.Struct('<16sHhhHHhhII')
assert HDR.size == 38


def walk(path):
    data = open(path, 'rb').read()
    if data[:4] != b'XM26':
        raise SystemExit('%s: bad magic' % path)
    ver, n = struct.unpack_from('<HH', data, 4)
    p = 8 + 768 + 1024
    out = []
    for _ in range(n):
        name, typ, x, y, w, h, px, py, raw, comp = HDR.unpack_from(data, p)
        comp &= 0xFFFFFFF                   # the top bits are the literal setting, see src/dat.c
        p += HDR.size
        name = name.split(b'\0')[0].decode('latin-1')
        if typ in (0, 2):
            p += comp
        out.append(dict(name=name, type=typ, x=x, y=y, w=w, h=h,
                        px=px, py=py, raw=raw, comp=comp,
                        entry=HDR.size + comp))
    return ver, n, len(data), p, out


def main(paths):
    rows = []
    for path in paths:
        ver, n, size, used, entries = walk(path)
        print('%s: version %d, %d entries, %d bytes (%d accounted)'
              % (path, ver, n, size, used), file=sys.stderr)
        for e in entries:
            e['file'] = path.replace('\\', '/').rsplit('/', 1)[-1]
            rows.append(e)
    rows.sort(key=lambda e: -e['entry'])
    print('%-16s %-10s %6s %10s %10s %6s' %
          ('name', 'file', 'type', 'wxh', 'on disk', 'ratio'))
    total = 0
    for e in rows:
        total += e['entry']
        wxh = '%dx%d' % (e['w'], e['h']) if e['type'] in (0, 3) else '-'
        ratio = ('%.1f%%' % (100.0 * e['comp'] / e['raw'])) if e['raw'] else '-'
        print('%-16s %-10s %6d %10s %10d %6s'
              % (e['name'], e['file'], e['type'], wxh, e['entry'], ratio))
    print('%-16s %-10s %6s %10s %10d' % ('TOTAL', '', '', '', total))


if __name__ == '__main__':
    main(sys.argv[1:] or ['assets/build/XMAS.DAT', 'assets/build/PC.DAT'])
