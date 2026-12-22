"""Compile the actual runtime art; preview it using the room screenshot's exact palette.

Run with Python (no packages needed): python tools/critters_preview.py
Zig is the default host compiler; --cc msvc supports a Visual Studio fallback.
All generated files stay in build/critters. No source artwork is read or changed.
"""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import zlib

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/critters"


class Image:
    """Small RGB canvas; the generated previews need only nearest scaling."""
    def __init__(self, w, h, bg=(52, 43, 39)):
        self.width, self.height = w, h
        self.data = bytearray(bytes(bg) * (w*h))
        self.mask = None

    def pixel(self, x, y, color):
        if 0 <= x < self.width and 0 <= y < self.height:
            p = (y*self.width+x)*3
            self.data[p:p+3] = bytes(color)

    def paste(self, sprite, x, y, scale=1):
        for sy in range(sprite.height):
            for sx in range(sprite.width):
                p = sy*sprite.width+sx
                if sprite.mask is not None and not sprite.mask[p]:
                    continue
                color = sprite.data[p*3:p*3+3]
                for dy in range(scale):
                    for dx in range(scale):
                        self.pixel(x+sx*scale+dx, y+sy*scale+dy, color)

    def save(self, path):
        def chunk(tag, data):
            return struct.pack('>I', len(data))+tag+data+struct.pack('>I', zlib.crc32(tag+data))
        stride = self.width*3
        rows = b''.join(b'\0'+self.data[y*stride:(y+1)*stride] for y in range(self.height))
        path.write_bytes(b'\x89PNG\r\n\x1a\n' +
                         chunk(b'IHDR', struct.pack('>2I5B', self.width, self.height, 8, 2, 0, 0, 0)) +
                         chunk(b'IDAT', zlib.compress(rows, 9))+chunk(b'IEND', b''))


def text(canvas, x, y, message):
    chars = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:'
    # Labels use a conventional explicit five-row font, independent of runtime art.
    rows = {
        'A':'010101111101101','B':'110101110101110','C':'011100100100011',
        'D':'110101101101110','E':'111100110100111','F':'111100110100100',
        'G':'011100101101011','H':'101101111101101','I':'111010010010111',
        'J':'001001001101010','K':'101101110101101','L':'100100100100111',
        'M':'101111111101101','N':'101111111111101','O':'010101101101010',
        'P':'110101110100100','Q':'010101101111011','R':'110101110101101',
        'S':'011100010001110','T':'111010010010010','U':'101101101101111',
        'V':'101101101101010','W':'101101111111101','X':'101101010101101',
        'Y':'101101010010010','Z':'111001010100111',':':'000010000010000'}
    for c, bits in zip(chars[26:36], ['111101101101111','010110010010111','110001010100111',
        '110001010001110','101101111001001','111100110001110','011100110101010',
        '111001010010010','010101010101010','010101011001110']):
        rows[c] = bits
    for c in message.upper():
        bits = rows.get(c, '0'*15)
        for p, bit in enumerate(bits):
            if bit == '1':
                canvas.pixel(x+p%3, y+p//3, (235,222,198))
        x += 4


def read_room(path):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 10)[0]
    header, w, h = struct.unpack_from('<Iii', data, 14)
    assert data[:2] == b'BM' and (w, h) == (800, 600)
    assert struct.unpack_from('<H', data, 28)[0] == 8
    assert struct.unpack_from('<I', data, 30)[0] == 0
    palette = [tuple(data[14+header+i*4:14+header+i*4+3][::-1]) for i in range(256)]
    room = Image(w, h)
    for y in range(h):
        for x in range(w):
            room.pixel(x, y, palette[data[offset+(h-1-y)*((w+3)//4*4)+x]])
    return room, palette
def read_room_png(path):
    """Read an 8-bit indexed screenshot when ROOM.BMP is unavailable."""
    data = path.read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    pos, compressed, palette = 8, bytearray(), []
    while pos < len(data):
        n = struct.unpack_from('>I', data, pos)[0]
        tag, payload = data[pos+4:pos+8], data[pos+8:pos+8+n]
        if tag == b'IHDR':
            w, h, depth, kind, comp, filt, interlace = struct.unpack('>2I5B', payload)
            assert (w, h, depth, kind, comp, filt, interlace) == (800, 600, 8, 3, 0, 0, 0)
        elif tag == b'PLTE':
            palette = [tuple(payload[i:i+3]) for i in range(0, n, 3)]
        elif tag == b'IDAT':
            compressed.extend(payload)
        pos += n+12
    assert len(palette) == 256
    raw, previous, room = zlib.decompress(compressed), bytearray(w), Image(w, h)
    for y in range(h):
        kind = raw[y*(w+1)]
        row = bytearray(raw[y*(w+1)+1:(y+1)*(w+1)])
        for x in range(w):
            left, up, corner = row[x-1] if x else 0, previous[x], previous[x-1] if x else 0
            if kind == 1:
                row[x] = (row[x]+left) & 255
            elif kind == 2:
                row[x] = (row[x]+up) & 255
            elif kind == 3:
                row[x] = (row[x]+(left+up)//2) & 255
            elif kind == 4:
                estimate = left+up-corner
                errors = [abs(estimate-v) for v in (left, up, corner)]
                row[x] = (row[x]+(left, up, corner)[errors.index(min(errors))]) & 255
            else:
                assert kind == 0
            room.pixel(x, y, palette[row[x]])
        previous = row
    return room, palette


STUB = r'''
#include "xmas.h"
#include "critters.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char pal[768];
int pal_nearest(int r,int g,int b) {
 int i,best=PAL_GEN0,d,dr,dg,db,bd=1<<30;
 for(i=PAL_GEN0;i<256;i++) {
  dr=r-pal[3*i];dg=g-pal[3*i+1];db=b-pal[3*i+2];
  d=dr*dr*3+dg*dg*4+db*db*2;if(d<bd){bd=d;best=i;}
 }
 return best;
}
static void dump(FILE *f,const Asset *a,int w,int h,int px,int py) {
 unsigned char meta[4];int i,n=0;
 if(!a||a->w!=w||a->h!=h||a->px!=px||a->py!=py||a->x||a->y||
    a->packed||a->ncomp||!a->name[0]||!a->pix)exit(3);
 for(i=0;i<w*h;i++)if(a->pix[i])n++;
 if(!n||(w!=42&&a->pix[0]))exit(4);
 meta[0]=(unsigned char)w;meta[1]=(unsigned char)h;
 meta[2]=(unsigned char)px;meta[3]=(unsigned char)py;
 fwrite(meta,1,4,f);fwrite(a->pix,1,w*h,f);
}
int main(void) {
 FILE *f=fopen("palette.bin","rb");int i,j;
 if(!f||fread(pal,1,768,f)!=768)return 1;fclose(f);
 critters_init();
 f=fopen("assets.bin","wb");if(!f)return 2;
 for(i=0;i<8;i++)dump(f,critter_frame(CR_BIRD,i),46,36,23,31);
 for(i=0;i<10;i++)dump(f,critter_frame(CR_SQUIRREL,i),72,54,36,i<8?50:27);
 for(i=0;i<2;i++)dump(f,critter_photo(i),42,47,21,23);
 dump(f,critter_tape(),32,20,16,10);fclose(f);
 /* Reinitialization must produce exactly the same bytes. */
 critters_init();f=fopen("assets.bin","rb");if(!f)return 5;
 for(i=0;i<21;i++) {
  const Asset *a=i<8?critter_frame(0,i):i<18?critter_frame(1,i-8):
                 i<20?critter_photo(i-18):critter_tape();
  for(j=0;j<4;j++)if(fgetc(f)<0)return 6;
  for(j=0;j<a->w*a->h;j++)if(fgetc(f)!=a->pix[j])return 7;
 }
 fclose(f);return 0;
}
'''


def compile_host(cc):
    stub = OUT / "host.c"
    stub.write_text(STUB)
    exe = OUT / ("host.exe" if os.name == "nt" else "host")
    src = ROOT / "src/critters.c"
    if cc == "msvc":
        bases = Path("C:/Program Files/Microsoft Visual Studio")
        vcvars = sorted(bases.glob("*/Community/VC/Auxiliary/Build/vcvars64.bat"))[-1]
        command = f'"{vcvars}" >nul && set'
        result = subprocess.check_output('cmd /d /s /c "'+command+'"', text=True)
        env = dict(os.environ)
        env.update(line.split("=", 1) for line in result.splitlines() if "=" in line and not line.startswith("="))
        cl = shutil.which("cl", path=env.get("Path", env.get("PATH")))
        subprocess.run([cl, "/nologo", "/O1", "/W4", "/WX", "/std:c11", "/D_CRT_SECURE_NO_WARNINGS",
                        f"/I{ROOT / 'src'}", str(src), str(stub),
                        f"/Fe:{exe}", f"/Fo:{OUT}/"], env=env, cwd=OUT, check=True)
    else:
        subprocess.run([cc, "cc", "-std=c99", "-Os", "-Wall", "-Wextra",
                        "-Werror", "-I", str(ROOT / "src"), str(src), str(stub),
                        "-o", str(exe)], cwd=OUT, check=True)
    subprocess.run([str(exe)], cwd=OUT, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="zig", help="Zig executable, or msvc")
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    bmp = ROOT / "build/run/ROOM.BMP"
    room, palette = read_room(bmp) if bmp.exists() else read_room_png(ROOT / "build/run/room.png")
    (OUT / "palette.bin").write_bytes(bytes(c for rgb in palette for c in rgb))
    compile_host(args.cc)
    raw = (OUT / "assets.bin").read_bytes()
    assets = []
    pos = 0
    labels = ([f"Bird {i}: {s}" for i, s in enumerate(
        ["up", "mid", "down", "mid", "perch", "peck", "land", "look"])] +
        [f"Squirrel {i}: {s}" for i, s in enumerate(
            ["bound"] * 6 + ["nibble", "chew", "climb A", "climb B"])] +
        ["Ruby", "Hazel", "Secret tape"])
    for label in labels:
        w, h, px, py = raw[pos:pos + 4]
        pos += 4
        indexed = raw[pos:pos + w*h]
        pos += w*h
        if label.startswith("Squirrel") or label == "Hazel":
            assert {2, 3, 4}.issubset(indexed), f"Missing reserved fur greys: {label}"
            assert all(palette[c][2] <= palette[c][1] for c in indexed), f"Blue/purple in {label}"
        sprite = Image(w, h)
        sprite.mask = indexed
        sprite.data = bytearray(c for index in indexed for c in palette[index])
        assets.append((sprite, px, py))
    assert pos == len(raw)
    for first, count in [(0, 8), (8, 10)]:
        for i in range(first, first+count-1):
            # Every consecutive action frame must have a distinct silhouette/detail.
            assert assets[i][0].data != assets[i+1][0].data
    sheet = Image(1000, 7*320)
    for i, (sprite, px, py) in enumerate(assets):
        x, y = (i % 3)*332, (i // 3)*320
        text(sheet, x+8, y+6, labels[i])
        text(sheet, x+8, y+26, "1x")
        sheet.paste(sprite, x+42, y+24)
        text(sheet, x+8, y+81, "4x")
        sheet.paste(sprite, x+58, y+82, 4)
    sheet.save(OUT / "sheet.png")
    scene = room
    # Lift the old cards from this screenshot before placing the new cards.
    for left, top, right, bottom, sample in [(345,130,389,179,343),(389,145,433,193,433)]:
        for y in range(top, bottom):
            p = (y*scene.width+sample)*3
            color = scene.data[p:p+3]
            for x in range(left, right):
                scene.pixel(x,y,color)
    # Perched Ruby and seated Hazel immediately beside the sleeping cat, at 1x.
    placements = [(4,640,250),(0,420,300),(8,300,560),(14,500,522),(4,453,527),
                  (16,300,300),(18,367,150),(19,410,160),(20,560,555)]
    for i, x, y in placements:
        sprite, px, py = assets[i]
        scene.paste(sprite, x-px,y-py)
    scene.save(OUT / "inroom.png")
    print(f"Validated all 21 assets; wrote {OUT / 'sheet.png'} and inroom.png")


if __name__ == "__main__":
    main()
