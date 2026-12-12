from pathlib import Path
import struct, sys
src, dst = map(Path, sys.argv[1:3])
b = src.read_bytes()
assert b[:4] == b'XM26' and len(b) >= 1800
hdr = bytearray(b[:1800]); count = struct.unpack_from('<H', hdr, 6)[0]
kept = []; off = 1800
for _ in range(count):
    name, typ, x, y, w, h, px, py, raw, comp = struct.unpack_from('<16sHhhHHhhII', b, off)
    end = off + 38 + comp
    assert end <= len(b)
    if not name.startswith(b'wv_scarf_'):
        kept.append(b[off:end])
    off = end
assert off == len(b)
struct.pack_into('<H', hdr, 6, len(kept))
dst.write_bytes(hdr + b''.join(kept))
