"""Build the actual C rig on the host and inspect it in the DOS room palette.

Python 3.12 + Pillow/numpy. Default compiler: MSVC. All temporary/preview output
is confined to build/critters. Does not regenerate or change source artwork.
"""
import argparse
import hashlib
import lzma
import os
from pathlib import Path
import shutil
import struct
import subprocess
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/critters'
STUB = r'''
#include "xmas.h"
#include "critters.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned char dat_palette[768];
static Asset sheets[2];
static unsigned char sq[128*72],bd[120*72];
static int missing;
static FILE *contacts;
static FILE *raster;
const Asset *dat_find(const char *s) {
 if(missing==3||(!strcmp(s,"cr_sq")&&missing==1)||
    (!strcmp(s,"cr_bird")&&missing==2))return NULL;
 return !strcmp(s,"cr_sq")?sheets:sheets+1;
}
int pal_nearest(int r,int g,int b) {
 int i,best=112,bdist=1<<30;
 for(i=112;i<256;i++) {
  int dr=r-dat_palette[i*3],dg=g-dat_palette[i*3+1],db=b-dat_palette[i*3+2];
  int d=dr*dr*3+dg*dg*4+db*db*2;
  if(d<bdist){bdist=d;best=i;}
 }
 return best;
}
void critters_contact(int gait,int frame,int paw,int down,float x,float y) {
 if(contacts)fprintf(contacts,"%d,%d,%d,%d,%.8f,%.8f\n",gait,frame,paw,down,x,y);
}
void critters_raster(int gait,int frame,int paw,int x,int y,int c) {
 if(raster)fprintf(raster,"%d,%d,%d,%d,%d,%d\n",gait,frame,paw,x,y,c);
}
static void dump(FILE *f,const Asset *a) {
 int m[4];
 if(!a||!a->pix||!a->name[0]||a->packed||a->ncomp||a->x||a->y)exit(10);
 m[0]=a->w;m[1]=a->h;m[2]=a->px;m[3]=a->py;
 fwrite(m,sizeof(int),4,f);fwrite(a->pix,1,(size_t)a->w*a->h,f);
}
static void load(const char *path,void *p,int n) {
 FILE *f=fopen(path,"rb");if(!f||fread(p,1,(size_t)n,f)!=(size_t)n)exit(11);fclose(f);
}
static const Asset *asset(int i) {
 if(i<12)return critter_run(i);
 if(i<20)return critter_climb(i-12);
 if(i<28)return critter_flap(i-20);
 if(i<34)return critter_hop(i-28);
 if(i<42)return critter_still(i-34);
 if(i<44)return critter_photo(i-42);
 return critter_tape();
}
int main(void) {
 FILE *f;int i,j;
 sheets[0].w=128;sheets[0].h=72;sheets[0].pix=sq;
 sheets[1].w=120;sheets[1].h=72;sheets[1].pix=bd;
 load("palette.bin",dat_palette,768);load("sq.bin",sq,sizeof(sq));load("bird.bin",bd,sizeof(bd));
 for(missing=1;missing<=3;missing++) {
  critters_init();for(i=0;i<45;i++)if(asset(i))return 12;
 }
 missing=0;contacts=fopen("contacts.csv","w");raster=fopen("paws.csv","w");
 critters_init();while(critters_step());fclose(contacts);contacts=NULL;fclose(raster);raster=NULL;
 if(critter_run(-1)!=critter_run(11)||critter_climb(-1)!=critter_climb(7)||
    critter_flap(-1)!=critter_flap(7)||critter_hop(-1)!=critter_hop(5)||
    critter_still(-1)||critter_still(CRP_N))return 13;
 f=fopen("assets.bin","wb");if(!f)return 14;
 for(i=0;i<45;i++)dump(f,asset(i));fclose(f);
 critters_init();f=fopen("assets.bin","rb");if(!f)return 15;
 for(i=0;i<45;i++) {
  const Asset *a=asset(i);int meta[4];
  if(fread(meta,sizeof(int),4,f)!=4)return 16;
  for(j=0;j<a->w*a->h;j++)if(fgetc(f)!=a->pix[j])return 17;
 }
 fclose(f);
 /* Missing sheets after a successful init must invalidate every getter too. */
 missing=3;critters_init();for(i=0;i<45;i++)if(asset(i))return 18;
 return 0;
}
'''


def quantize(path, palette):
    """Same general palette, alpha cutoff and nearest colours (no dither) as build_assets.py.

    Load just its pure quantizer/despeckler with AST, without importing cv2 or
    executing the builder's directory-creation code.
    """
    import ast
    tree = ast.parse((ROOT/'tools/build_assets.py').read_text(encoding='utf-8'))
    pure = ast.Module(body=[node for node in tree.body if isinstance(node, ast.FunctionDef)
                           and node.name in ('quantize', 'despeckle')], type_ignores=[])
    namespace = dict(np=np, Image=Image, GEN0=112, PAL_BLACK_IDX=1,
                     SPECK_FAR=30.0, SPECK_RATIO=1.7, SPECKS=[0], HOLES=[0])
    exec(compile(pure, 'build_assets.py:quantize', 'exec'), namespace)
    pi = Image.new('P', (1, 1))
    cols = palette[112:]
    pi.putpalette([c for rgb in cols for c in rgb] + [0, 0, 0]*(256-len(cols)))
    image = Image.open(path).convert('RGBA')
    return namespace['quantize'](image.convert('RGB'), pi, np.array(image.getchannel('A')), False)


def compile_host(cc):
    (OUT/'host.c').write_text(STUB)
    exe = OUT/('host.exe' if os.name == 'nt' else 'host')
    if cc == 'msvc':
        vcvars = sorted(Path('C:/Program Files/Microsoft Visual Studio').glob(
            '*/Community/VC/Auxiliary/Build/vcvars64.bat'))[-1]
        result = subprocess.check_output('cmd /d /s /c ""'+str(vcvars)+'" >nul && set"', text=True)
        env = dict(os.environ)
        env.update(line.split('=', 1) for line in result.splitlines() if '=' in line and not line.startswith('='))
        cl = shutil.which('cl', path=env.get('Path', env.get('PATH')))
        subprocess.run([cl, '/nologo', '/O1', '/W4', '/WX', '/std:c11',
                        '/D_CRT_SECURE_NO_WARNINGS', '/DCRITTERS_MEASURE',
                        '/I'+str(ROOT/'src'), str(ROOT/'src/critters.c'), str(OUT/'host.c'),
                        '/Fe:'+str(exe), '/Fo:'+str(OUT)+'/'], env=env, cwd=OUT, check=True)
    else:
        subprocess.run([cc, '-std=c99', '-Os', '-Wall', '-Wextra', '-Werror',
                        '-DCRITTERS_MEASURE', '-I'+str(ROOT/'src'), str(ROOT/'src/critters.c'),
                        str(OUT/'host.c'), '-lm', '-o', str(exe)], cwd=OUT, check=True)
    subprocess.run([str(exe)], cwd=OUT, check=True)


def measure(assets):
    rows = np.loadtxt(OUT/'contacts.csv', delimiter=',')
    raster = np.loadtxt(OUT/'paws.csv', delimiter=',', dtype=int)
    worst = 0.0
    for gait, name, n, px, first in [(0, 'bound', 12, 60, 0), (1, 'climb', 8, 32, 12), (2, 'hop', 6, 24, 28)]:
        for paw in range(2 if gait == 2 else 4):
            r = rows[(rows[:, 0] == gait) & (rows[:, 2] == paw)]
            for k in range(n):
                nxt = (k+1) % n
                if not (r[k, 3] and r[nxt, 3]):
                    continue
                # Across a cycle wrap, a stance belongs to the same planted paw.
                d = px/n
                x0, y0 = r[k, 4:6]
                x1, y1 = r[nxt, 4:6]
                slip = np.hypot(x1-x0+(d if gait != 1 else 0), y1-y0-(d if gait == 1 else 0))
                worst = max(worst, slip)
                # The complete rasterized paw/toe footprint, not just an anchor:
                # after exact world translation both sets of pixels must coincide.
                footprints = []
                for frame, distance in [(k, 0), (nxt, px//n)]:
                    pixels = raster[(raster[:,0] == gait) & (raster[:,1] == frame) & (raster[:,2] == paw)]
                    footprints.append({(int(x)+(distance if gait != 1 else 0),
                                        int(y)-(distance if gait == 1 else 0)) for x,y in pixels[:,3:5]})
                assert footprints[0] and footprints[0] == footprints[1], (name, paw, k, 'raster paw slid')
                # Verify rendered grounded contact pixels as well as skeleton heels.
                # The fixed-orientation paw must leave a solid pixel at the heel.
                for frame, x, y in [(k, x0, y0), (nxt, x1, y1)]:
                    sprite, ax, ay = assets[first+frame]
                    mask = np.asarray(sprite.getchannel('A'))
                    cx, cy = int(np.floor(x+ax+.5)), int(np.floor(y+ay+.5))
                    assert mask[max(0,cy-2):cy+3, max(0,cx-2):cx+3].any(), (name, paw, frame, 'missing contact')
                print(f'{name} paw {paw}, frames {k}->{nxt}: heel slip {slip:.6f} px; raster slip 0 px')
    assert worst <= 1, worst
    print(f'Maximum planted heel slip: {worst:.6f} px (C instrumented, including cycle wrap)')


def paste(canvas, a, x, y):
    image, px, py = a
    canvas.paste(image, (int(x-px), int(y-py)), image)


def connected(mask):
    """No detached painted limbs/wing tips: one eight-connected silhouette."""
    left = mask.copy().astype(bool)
    ys, xs = np.where(left)
    todo = [(int(ys[0]), int(xs[0]))]
    left[todo[0]] = False
    while todo:
        y, x = todo.pop()
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                yy, xx = y+dy, x+dx
                if 0 <= yy < left.shape[0] and 0 <= xx < left.shape[1] and left[yy, xx]:
                    left[yy, xx] = False
                    todo.append((yy, xx))
    return not left.any()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='msvc')
    parser.add_argument('--room', type=Path,
                        help='800x600 indexed room capture (includes the scene palette)')
    parser.add_argument('--palette', type=Path,
                        help='optional 768-byte palette for a different room build')
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    if args.room is None:
        args.room = ROOT/'build/run/ROOM.BMP'
        if not args.room.exists():
            args.room = ROOT/'build/run/B7.BMP'
            if args.palette is None:
                args.palette = ROOT/'assets/source/room/critters/firelight_palette.bin'
            print('ROOM.BMP missing: using B7.BMP background with the pinned critter palette.')
    room = Image.open(args.room)
    assert room.mode == 'P' and room.size == (800, 600)
    palette = np.asarray(room.getpalette(), dtype=np.uint8).reshape(256, 3).tolist()
    if args.palette:
        palette = np.frombuffer(args.palette.read_bytes(), np.uint8).reshape(256, 3).tolist()
    (OUT/'palette.bin').write_bytes(bytes(c for rgb in palette for c in rgb))
    for file, short in [('squirrel_parts.png', 'sq'), ('bird_parts.png', 'bird')]:
        indexed = quantize(ROOT/'assets/source/room/critters'/file, palette)
        (OUT/(short+'.bin')).write_bytes(indexed.tobytes())
        print(f'{file}: {indexed.shape[1]}x{indexed.shape[0]}, indexed LZMA {len(lzma.compress(indexed.tobytes()))} bytes')
        if short == 'sq':
            source = np.asarray(Image.open(ROOT/'assets/source/room/critters'/file).convert('RGBA'))
            visible = source[..., 3] >= 128
            decoded = np.asarray(palette)[indexed]
            error = np.abs(decoded[visible].astype(int)-source[visible, :3].astype(int))
            print(f'Squirrel quantization: mean RGB error {error.mean():.3f}; '
                  f'{len(np.unique(indexed[visible]))} painted colours; '
                  f'{np.count_nonzero((indexed > 0) & (indexed < 112))} reserved pixels')
    compile_host(args.cc)
    raw = (OUT/'assets.bin').read_bytes()
    labels = ([f'Bound {k}' for k in range(12)] + [f'Climb {k}' for k in range(8)] +
              [f'Flap {k}' for k in range(8)] + [f'Hop {k}' for k in range(6)] +
              ['Perch', 'Peck', 'Look', 'Glide', 'Sit', 'Chew', 'Eat', 'Reach', 'Ruby', 'Hazel', 'Secret tape'])
    assets, pos = [], 0
    for label in labels:
        w, h, px, py = struct.unpack_from('<4i', raw, pos)
        pos += 16
        pix = raw[pos:pos+w*h]
        pos += w*h
        assert any(pix), label
        im = Image.frombytes('P', (w, h), pix)
        im.putpalette([c for rgb in palette for c in rgb])
        alpha = Image.fromarray(np.where(np.frombuffer(pix, np.uint8).reshape(h, w), 255, 0).astype(np.uint8))
        im = im.convert('RGBA')
        im.putalpha(alpha)
        assets.append((im, px, py))
        if w == 136:
            a = np.array(alpha)
            assert not (a[0].any() or a[-1].any() or a[:, 0].any() or a[:, -1].any()), f'Clipped {label}'
            assert connected(a), f'Detached part in {label}'
    assert pos == len(raw)
    # Registration stays identical within each locomotion set.
    for first, n in [(0,12),(12,8),(20,8),(28,6),(34,4),(38,4)]:
        assert len({(im.size,px,py) for im,px,py in assets[first:first+n]}) == 1
    for k in (0, 34):
        box = assets[k][0].getbbox()
        print(f'{labels[k]} painted bounds: {box[2]-box[0]}x{box[3]-box[1]} px')
    measure(assets)
    sheet = Image.new('RGB', (5*420, 9*440), (53, 45, 39))
    draw = ImageDraw.Draw(sheet)
    for i, ((im, px, py), label) in enumerate(zip(assets, labels)):
        x, y = (i%5)*420, (i//5)*440
        draw.text((x+7, y+5), label, fill=(239, 221, 190))
        draw.text((x+7, y+22), '1x', fill=(160, 149, 129))
        sheet.paste(im, (x+66, y+21), im)
        draw.text((x+7, y+115), '3x', fill=(160, 149, 129))
        large = im.resize((im.width*3, im.height*3), Image.Resampling.NEAREST)
        sheet.paste(large, (x+6, y+121), large)
    sheet.save(OUT/'sheet.png')
    scene = room.convert('RGB')
    for idx, x, y in [(0,325,550),(38,463,536),(15,560,362),
                       (34,630,250),(22,420,300),(42,367,150),(43,410,160),(44,560,556)]:
        paste(scene, assets[idx], x, y)
    scene.save(OUT/'inroom.png')
    # Top row: literal distance-spaced cycle. Below: lanes sharing world X,
    # so coincident stance contacts remain visible instead of occluding each other.
    strip = Image.new('RGB', (410, 90+12*94), (53,45,39))
    d = ImageDraw.Draw(strip)
    d.text((8,4), '60 px/cycle; 5 px/frame. Rows share world X.', fill='wheat')
    for k in range(12):
        paste(strip, assets[k], 110+k*5, 82)
        y = 180+k*94
        d.line((10,y,400,y), fill=(108,88,64))
        for x in range(80, 210, 4):
            d.line((x,y-65,x,y), fill=(63,54,46))
        paste(strip, assets[k], 110+k*5, y)
        d.text((12,y-75), f'{k}', fill='wheat')
    strip.save(OUT/'run_strip.png')
    # Motion review: real distance advance, floor fixed, contact pixels visible.
    movie = []
    for k in range(36):
        im = Image.new('RGB', (250, 100), (53,45,39))
        ImageDraw.Draw(im).line((0,85,250,85), fill=(124,98,72))
        paste(im, assets[k%12], 58+k*5, 85)
        movie.append(im.resize((750,300), Image.Resampling.NEAREST))
    movie[0].save(OUT/'bound.gif', save_all=True, append_images=movie[1:], duration=75, loop=0)
    gcc = Path('C:/djgpp/bin/i586-pc-msdosdjgpp-gcc.exe')
    if gcc.exists():
        subprocess.run([str(gcc), '-std=c99', '-Os', '-Wall', '-Wextra', '-Werror', '-c',
                        str(ROOT/'src/critters.c'), '-o', str(OUT/'critters.o')], check=True)
        size = subprocess.check_output([str(gcc.with_name('i586-pc-msdosdjgpp-size.exe')), '-A', str(OUT/'critters.o')], text=True)
        print(size)
        total = sum(int(line.split()[1]) for line in size.splitlines()
                    if line.startswith(('.text ', '.data ', '.rodata ')))
        print(f'DJGPP .text + .data + .rodata: {total} bytes')
    print(f'Validated {len(assets)} frames, missing sheets, negative wrapping, reinit; SHA256 {hashlib.sha256(raw).hexdigest()[:16]}')
    print(f'Wrote {OUT}/sheet.png, inroom.png, run_strip.png and bound.gif')


if __name__ == '__main__':
    main()
