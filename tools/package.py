"""Package XMAS 2026 for distribution.

  dist/XMAS2026.IMG   1.44 MB FAT12 floppy image (native DOS / real hardware / emulators)
  docs/xmas.jsdos     js-dos bundle used by the GitHub Pages web version (docs/index.html)
  docs/XMAS2026.IMG   copy of the floppy image for download from the page
"""
import os, sys, struct, zipfile, shutil, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIST = os.path.join(ROOT, 'dist')
DOCS = os.path.join(ROOT, 'docs')

README = b"""XMAS 2026 - an interactive Merry Christmas for DOS
=================================================

Requirements: 386+ (Pentium recommended), VESA SVGA with mode 103h for the
full 800x600 picture (VGA/EGA/CGA/text modes also available), a mouse driver
(or use arrow keys), Sound Blaster 16 / Pro / 2.0 for sound.

Run XMAS.BAT (or XMAS.EXE). The first run shows the setup screen; your
choices are saved to XMAS.CFG. Run XMAS /SETUP to change them later, or press
Esc in the demo for the menu.

If you start from the floppy, the program writes XMAS.CFG and screenshots to
the disk, so leave it write-enabled (or copy the files to your hard disk).

(C) 2026 - made with love, DJGPP and CWSDPMI.
"""

BAT = b"@ECHO OFF\r\nXMAS.EXE %1 %2\r\n"


def fat12_image(files, label=b'XMAS 2026  '):
    """Build a 1.44 MB FAT12 floppy image containing files (name -> bytes)."""
    # one FAT copy and a 32-entry root directory: valid FAT12, and 10 KB more room than the usual two FATs / 224 entries
    bps, spc, res, nfat, nroot, total, media, spf, spt, heads = 512, 1, 1, 1, 32, 2880, 0xF0, 9, 18, 2
    img = bytearray(total * bps)
    boot = bytearray(512)
    boot[0:3] = b'\xEB\x3C\x90'
    boot[3:11] = b'XMAS2026'
    struct.pack_into('<HBHBHHBHHHIIBBBI11s8s', boot, 11, bps, spc, res, nfat, nroot, total, media, spf, spt, heads,
                     0, 0, 0, 0, 0x29, 0x20261225, label, b'FAT12   ')
    # tiny boot code: print a message and wait for a key, then reboot
    msg = b'XMAS 2026 is not a boot disk. Boot DOS, then run XMAS.BAT from this disk.\r\nPress a key...\r\n\0'
    code = bytes([0xFA, 0x31, 0xC0, 0x8E, 0xD8, 0x8E, 0xD0, 0xBC, 0x00, 0x7C, 0xFB,   # cli; xor ax,ax; ds=ss=0; sp=7C00; sti
                  0xBE, 0x00, 0x00,                                               # mov si, msg (patched)
                  0xAC, 0x08, 0xC0, 0x74, 0x06, 0xB4, 0x0E, 0xCD, 0x10, 0xEB, 0xF5,  # print loop
                  0x31, 0xC0, 0xCD, 0x16, 0xCD, 0x19])                            # wait key; int 19h
    start = 0x3E
    boot[start:start + len(code)] = code
    msg_off = start + len(code)
    boot[msg_off:msg_off + len(msg)] = msg
    struct.pack_into('<H', boot, start + 12, 0x7C00 + msg_off)
    boot[510:512] = b'\x55\xAA'
    img[0:512] = boot

    fat = bytearray(spf * bps)
    def set_fat(n, v):
        o = n * 3 // 2
        if n & 1:
            fat[o] = (fat[o] & 0x0F) | ((v << 4) & 0xF0); fat[o + 1] = (v >> 4) & 0xFF
        else:
            fat[o] = v & 0xFF; fat[o + 1] = (fat[o + 1] & 0xF0) | ((v >> 8) & 0x0F)
    set_fat(0, 0xF00 | media); set_fat(1, 0xFFF)
    root = bytearray(nroot * 32)
    data0 = res + nfat * spf + nroot * 32 // bps
    clusters = total - data0
    nextc = 2
    t = time.localtime()
    dtime = (t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec // 2)
    ddate = ((t.tm_year - 1980) << 9) | (t.tm_mon << 5) | t.tm_mday
    entries = [(label, 0x08, 0, 0)]
    for name, data in files:
        n = (len(data) + bps - 1) // bps
        if nextc - 2 + n > clusters:
            raise SystemExit('floppy full: %s does not fit (%d bytes free)' % (name, (clusters - (nextc - 2)) * bps))
        first = nextc if n else 0
        for k in range(n):
            set_fat(nextc + k, nextc + k + 1 if k < n - 1 else 0xFFF)
            o = (data0 + nextc + k - 2) * bps
            img[o:o + bps] = data[k * bps:(k + 1) * bps].ljust(bps, b'\0')
        nextc += n
        base, ext = (name.split('.') + [''])[:2]
        entries.append((base.upper().ljust(8).encode() + ext.upper().ljust(3).encode(), 0x20, first, len(data)))
    for i, (nm, attr, first, size) in enumerate(entries):
        struct.pack_into('<11sB10xHHHI', root, i * 32, nm, attr, dtime, ddate, first, size)
    for f in range(nfat):
        o = (res + f * spf) * bps
        img[o:o + len(fat)] = fat
    o = (res + nfat * spf) * bps
    img[o:o + len(root)] = root
    free = (clusters - (nextc - 2)) * bps
    return bytes(img), free


GIFT = os.path.join(ROOT, 'gift')     # tracker sources are tracked; generated gift outputs stay local


def gift_floppy(files):
    """The private gift floppy: the public disk plus the owner's own extras from gift/.

    gift/tunes.txt  one tracker module per line:  FILE.MOD|TITLE - COMPOSER|longest seconds|tape|side|place|loudness %
                    (tape 0-7 in rack order, side 0 or 1, place 0-4; the title is what the liner notes show)
    gift/*.NES      cartridge dumps for the game console (8.3 names)
    Writes dist/GIFT.DAT (the modules, compressed, with their table) and dist/GIFT.IMG.
    These generated outputs do not go into docs/ or the repository."""
    import lzma, glob
    out_dat, out_img = os.path.join(DIST, 'GIFT.DAT'), os.path.join(DIST, 'GIFT.IMG')
    for f in (out_dat, out_img):
        if os.path.exists(f): os.remove(f)
    lst = os.path.join(GIFT, 'tunes.txt')
    extra = []
    if os.path.exists(lst):
        entries, table = [], []
        def add(name, raw):
            raw = raw + bytes(-len(raw) % 256)
            comp = lzma.compress(raw, format=lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1, 'preset': 9 | lzma.PRESET_EXTREME,
                                                                         'lc': 3, 'lp': 0, 'pb': 0, 'dict_size': 1 << 20}])
            entries.append(struct.pack('<16sHhhHHhhII', name.encode(), 0, 0, 0, 256, len(raw) // 256, 0, 0, len(raw), len(comp)) + comp)
            return len(comp)
        for line in open(lst, encoding='utf8'):
            line = line.strip()
            if not line or line.startswith('#'): continue
            f = [x.strip() for x in line.split('|')]
            fp = os.path.join(GIFT, f[0])
            if len(f) == 6: f.append('100')
            if len(f) != 7 or not os.path.exists(fp):
                print('gift: skipping', line); continue
            name = 'mod%d' % len(table)
            n = add(name, open(fp, 'rb').read())
            table.append('%s|%s|%s|%s|%s|%s|%s' % (name, f[1][:34], f[2], f[3], f[4], f[5], f[6]))
            print('gift tune: %-14s %6d bytes packed  %s' % (f[0], n, f[1]))
        if table:
            add('modtunes', ('\n'.join(table) + '\n').encode('ascii', 'replace'))
            data = b'XM26' + struct.pack('<HH', 2, len(entries)) + bytes(768 + 1024) + b''.join(entries)
            open(out_dat, 'wb').write(data)
            extra.append(('GIFT.DAT', data))
    for fp in sorted(glob.glob(os.path.join(GIFT, '*.nes'))):
        extra.append((os.path.basename(fp).upper(), open(fp, 'rb').read()))
    if not extra: return
    for nm, data in extra:              # beside the program in dist/ too, so it runs from there
        if nm != 'GIFT.DAT': open(os.path.join(DIST, nm), 'wb').write(data)
    try:
        img, free = fat12_image(files + extra)
    except SystemExit:
        need = sum((len(d) + 511) // 512 * 512 for _, d in files + extra)
        print('gift set: %d KB, %d KB over a 1.44 MB floppy (no GIFT.IMG written; the files are in dist/): %s'
              % (need // 1024, (need - 2847 * 512) // 1024 + 1, ', '.join(n for n, _ in extra)))
        return
    open(out_img, 'wb').write(img)
    print('gift floppy: dist/GIFT.IMG (%d bytes free), private: %s' % (free, ', '.join(n for n, _ in extra)))


def main():
    exe = open(os.path.join(DIST, 'XMAS.EXE'), 'rb').read()
    dat = open(os.path.join(DIST, 'XMAS.DAT'), 'rb').read()
    files = [('XMAS.EXE', exe), ('XMAS.DAT', dat), ('XMAS.BAT', BAT), ('README.TXT', README.replace(b'\n', b'\r\n'))]
    extras = []
    for nm in ('PC.DAT', 'XMASCAP.DRV', 'SBTALKER.EXE', 'REMOVE.EXE', 'CTMOUSE.EXE'):
        fp = os.path.join(DIST, nm)
        if os.path.exists(fp):
            extras.append((nm, open(fp, 'rb').read()))
    # whatever the owner put in roms/ rides along: on to the floppy if it fits, and always
    # into the web bundle.  The console takes a file by its first four bytes, not its name,
    # so these keep whatever they are called - trimmed to a DOS 8.3 name.
    carts = []
    romdir = os.path.join(ROOT, 'roms')
    if os.path.isdir(romdir):
        used = set()
        for nm in sorted(os.listdir(romdir)):
            fp = os.path.join(romdir, nm)
            if not os.path.isfile(fp) or nm.lower().endswith(('.md', '.txt')): continue
            stem, ext = os.path.splitext(nm)
            dosname = ''.join(c for c in stem.upper() if c.isalnum())[:8] or 'CART'
            ext = (''.join(c for c in ext.upper() if c.isalnum())[:3]) or 'NES'
            base = dosname
            k = 1
            while dosname + '.' + ext in used:
                k += 1; dosname = (base[:6] + '~%d' % k)
            used.add(dosname + '.' + ext)
            carts.append((dosname + '.' + ext, open(fp, 'rb').read(), nm))
        if carts:
            print('roms:', ', '.join('%s (%s, %d KB)' % (d, o, len(b) // 1024) for d, b, o in carts))
            for d, b, _ in carts:                      # and beside the program, for a local run
                open(os.path.join(DIST, d), 'wb').write(b)
    extras += [(d, b) for d, b, _ in carts]
    files += extras
    while True:
        try:
            img, free = fat12_image(files)
            break
        except SystemExit as e:
            dropped = files.pop()       # last optional file does not fit: web-only
            print('floppy: leaving out', dropped[0], '-', e)
    open(os.path.join(DIST, 'XMAS2026.IMG'), 'wb').write(img)
    print('floppy image: dist/XMAS2026.IMG (%d bytes free on the disk)' % free)
    gift_floppy(files)

    # js-dos bundle for the browser: preset config so it goes straight in (SVGA + SB16)
    cfg = b"graphics=svga\r\nsound=1\r\nport=220\r\nirq=7\r\ndma=1\r\nhdma=5\r\nmouse=0\r\n"
    conf = b"""[sdl]
autolock=true

[dosbox]
machine=svga_s3
memsize=16

[cpu]
core=auto
cputype=pentium
cycles=max

[render]
aspect=false

[mixer]
rate=48000
blocksize=2048
prebuffer=50

[sblaster]
sbtype=sb16
sbbase=220
irq=7
dma=1
hdma=5

[autoexec]
@echo off
mount c .
c:
set BLASTER=A220 I7 D1 H5 T6
XMAS.EXE
"""
    os.makedirs(DOCS, exist_ok=True)
    bundle = os.path.join(DOCS, 'xmas.jsdos')
    with zipfile.ZipFile(bundle, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('.jsdos/dosbox.conf', conf)
        z.writestr('XMAS.EXE', exe)
        z.writestr('XMAS.DAT', dat)
        z.writestr('XMAS.CFG', cfg)
        for nm, data in extras:
            z.writestr(nm, data)
    shutil.copy(os.path.join(DIST, 'XMAS2026.IMG'), os.path.join(DOCS, 'XMAS2026.IMG'))
    open(os.path.join(DOCS, '.nojekyll'), 'w').close()
    print('web bundle: docs/xmas.jsdos (%d bytes)' % os.path.getsize(bundle))
    # stamp the bundle address in the page so browsers never keep playing an old build
    import re, zlib
    page = os.path.join(DOCS, 'index.html')
    if os.path.exists(page):
        stamp = '%08x' % zlib.crc32(open(bundle, 'rb').read())
        html = open(page, encoding='utf8').read()
        html2 = re.sub(r'url: "xmas\.jsdos[^"]*"', 'url: "xmas.jsdos?v=%s"' % stamp, html)
        # and the build stamp under the heading, so it is plain which build the page runs
        ver = os.path.join(ROOT, 'build', 'version.txt')
        if os.path.exists(ver):
            html2 = re.sub(r'<span id="build">[^<]*</span>',
                           '<span id="build">%s</span>' % open(ver, encoding='utf8').read().strip(), html2)
        if html2 != html:
            open(page, 'w', encoding='utf8', newline='\n').write(html2)


if __name__ == '__main__':
    main()
