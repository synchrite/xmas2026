"""Package XMAS 2026 for distribution.

  dist/XMAS2026.IMG   1.44 MB FAT12 floppy image (native DOS / real hardware / emulators)
  docs/xmas.jsdos     js-dos bundle used by the GitHub Pages web version (docs/index.html)
"""
import os, sys, struct, zipfile, shutil, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIST = os.path.join(ROOT, 'dist')
DOCS = os.path.join(ROOT, 'docs')

README = b"""XMAS 2026 - Merry Christmas for DOS
Boot DOS, then run XMAS.EXE. Not a boot disk: disk 2 is.
Pentium recommended; 4 MB free RAM; VESA SVGA; SB-compatible sound.
First run: setup. Later: XMAS /SETUP. Esc: menu. C: Dandy PC.
On the PC, I opens disk-to-RAM import. A/B scans a content disk.
Loaded content is lost on exit/reboot; original disk files remain.
Return the card disk after importing. Leave it write-enabled for
XMAS.CFG. Copy to a hard disk before saving screenshots.
INSTALL copies it to C:\\XMAS2026 and, under Windows 95/98, adds
the XMAS screen saver. XMAS /S is the screen saver from DOS.
"""

INSTALL = b"""@echo off
echo XMAS 2026 - installing to C:\\XMAS2026
if not exist XMAS.EXE goto where
if not exist C:\\XMAS2026\\NUL md C:\\XMAS2026
copy *.* C:\\XMAS2026 >nul
if not exist C:\\XMAS2026\\XMAS.EXE goto failed
if exist C:\\WINDOWS\\NUL copy XMAS.SCR C:\\WINDOWS >nul
echo Done.  C:\\XMAS2026\\XMAS starts it;  XMAS /S is the screen saver alone.
if exist C:\\WINDOWS\\XMAS.SCR echo Windows 95/98: choose XMAS under Display, Screen Saver.
echo Any .MOD or .MID tunes copied into C:\\XMAS2026 play in the screen saver.
echo Second disk: copy its GIFT2.DAT into C:\\XMAS2026 as well.
goto end
:where
echo Change to the XMAS 2026 disk first (A: and then INSTALL).
goto end
:failed
echo Could not copy to C:\\XMAS2026.
:end
"""

README2 = b"""XMAS 2026 - DISK 2: BOOT DISK AND DANDY CONTENT
===============================================

BOOT: start the computer with this disk in drive A:. It loads FreeDOS,
the memory manager and the mouse driver, then asks for disk 1 and runs
XMAS.EXE from it. Sound: AUTOEXEC.BAT sets BLASTER (edit it for your
card). See FREEDOS.TXT for the FreeDOS files and their licences.

GAME: press K at that question, or type KATMAI at the DOS prompt, for
KATMAI: NINE LIVES TO MIDNIGHT. See KATMAI.TXT.

CONTENT: start XMAS.EXE from the card disk (disk 1). Open the Dandy PC (C), then press I for
IMPORT FROM DISK / RAM LIBRARY. Insert this disk and scan A or B.
It includes extra music plus an original TV loop and a short adventure.

Files are loaded from disk into RAM. The loaded copies do not survive
program exit or reboot. The original files stay on this disk. After loading,
eject this content disk and return the card disk. There is no startup swap.

On a hard disk, copy the content into a folder and use F in the RAM library
when that is the current folder. Compatible files: MOD, DTV, DGA, GIFT2.DAT.
"""

BAT = b"@ECHO OFF\r\nXMAS.EXE %1 %2\r\n"


def fat12_image(files, label=b'XMAS 2026  ', nroot=32, bootsec=None):
    """Build a 1.44 MB FAT12 floppy image containing files (name -> bytes)."""
    # One FAT copy and a compact, sector-aligned root directory: valid FAT12.
    # Main card uses 16 entries; optional media uses 32.
    bps, spc, res, nfat, total, media, spf, spt, heads = 512, 1, 1, 1, 2880, 0xF0, 9, 18, 2
    if bootsec:                         # a boot disk: the usual two FATs and 224 entries, as its boot sector expects
        nfat, nroot = 2, 224
    img = bytearray(total * bps)
    boot = bytearray(512)
    boot[0:3] = b'\xEB\x3C\x90'
    boot[3:11] = b'XMAS2026'
    struct.pack_into('<HBHBHHBHHHIIBBBI11s8s', boot, 11, bps, spc, res, nfat, nroot, total, media, spf, spt, heads,
                     0, 0, 0, 0, 0x29, 0x20261225, label, b'FAT12   ')
    # tiny boot code: print a message and wait for a key, then reboot
    msg = (b'XMAS 2026 is not a boot disk. Boot DOS, then run XMAS.EXE from this disk.\r\nPress a key...\r\n\0')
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
    if bootsec:
        assert struct.unpack_from('<HBHBHHBH', bootsec, 11) == (bps, spc, res, nfat, nroot, total, media, spf)
        boot = bytearray(bootsec)
        boot[43:54] = label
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


def gift_files():
    """The owner's own extras from gift/, for the one floppy this project makes.

    gift/tunes.txt  one tracker module per line:  FILE.MOD|TITLE - COMPOSER|longest seconds|tape|side|place|loudness %
                    (tape 0-7 in rack order, side 0 or 1, place 0-4; the title is what the liner notes show)
    Writes dist/GIFT.DAT (the modules, compressed, with their table) and returns it, so the
    floppy carries it.  GIFT.DAT goes on the
    floppy.  Lines starting '#DISK2 ' go to GIFT2.DAT, the optional second floppy.  It goes into the web bundle too: on 2026-12-14 the owner asked for the floppy
    and the browser to carry the same music, in those words, having been told what the
    converted modules are."""
    import lzma, glob
    out_dat = os.path.join(DIST, 'GIFT.DAT')
    for f in (out_dat, os.path.join(DIST, 'GIFT2.DAT'), os.path.join(DIST, 'GIFT.IMG')):
        if os.path.exists(f): os.remove(f)
    lst = os.path.join(GIFT, 'tunes.txt')
    extra = []
    number = 0                          # module names carry on from disk one's, the program holds both at once
    for disk in (1, 2) if os.path.exists(lst) else ():
        entries, table = [], []
        lp = os.path.join(GIFT, 'loops.txt')
        loops = {l.split()[0]: (int(l.split()[1]), int(l.split()[2])) for l in open(lp) if l.strip() and l[0] != '#'} if os.path.exists(lp) else {}
        exact = dict(l.split() for l in open(os.path.join(GIFT, 'lengths.txt')) if l.strip() and l[0] != '#')
        def add(name, raw):
            raw = raw + bytes(-len(raw) % 256)
            comp = lzma.compress(raw, format=lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1, 'preset': 9 | lzma.PRESET_EXTREME,
                                                                         'lc': 3, 'lp': 0, 'pb': 0, 'dict_size': 1 << 20}])
            entries.append(struct.pack('<16sHhhHHhhII', name.encode(), 0, 0, 0, 256, len(raw) // 256, 0, 0, len(raw), len(comp)) + comp)
            return len(comp)
        packed = {}                     # FILE.MOD -> its entry name on this disk
        secret = []                     # '#SECRET ' lines: the bird and squirrel's bonus tape (tape 3)
        for line in open(lst, encoding='utf8'):
            line = line.strip()
            if line.startswith('#SECRET '):
                if disk == 1: secret.append(line[8:].strip())
                continue
            if line.startswith('#DISK2 ') != (disk == 2): continue
            if disk == 2: line = line[7:].strip()
            if not line or line.startswith('#'): continue
            f = [x.strip() for x in line.split('|')]
            fp = os.path.join(GIFT, f[0])
            if len(f) == 6: f.append('100')
            if len(f) != 7 or not os.path.exists(fp):
                print('gift: skipping', line); continue
            name = 'mod%d' % number; number += 1
            # reshaped so the packer does better (about a tenth smaller); src/modpack.h puts it back at load
            sys.path.insert(0, os.path.join(ROOT, 'tools', 'xm'))
            from modpack import pack_mod
            from modloop import cut
            raw_mod = open(fp, 'rb').read()
            if f[0] in loops: raw_mod = cut(raw_mod, *loops[f[0]])      # its loop once; the player goes round
            n = add(name, pack_mod(raw_mod)); packed[f[0]] = name
            # How long it really runs, so the program need not unpack and play it through to find out.
            # A new tune needs a line: tools/xm/modlen.c says how.  Without one it still works, but
            # starting the program takes a little longer.
            secs, tail = f[2], ''
            if f[0] in exact:
                n_ = float(exact[f[0]]); lim = float(f[2])
                secs, tail = '%.3f' % (n_ if n_ < lim or lim <= 1 else lim), '|x'
            else: print('gift: no length for %s in gift/lengths.txt; it will be measured at start-up' % f[0])
            table.append('%s|%s|%s|%s|%s|%s|%s%s' % (name, f[1][:34], secs, f[3], f[4], f[5], f[6], tail))
            print('gift tune (disk %d): %-14s %6d bytes packed  %s' % (disk, f[0], n, f[1]))
        # The secret tape takes only tunes this disk already carries: one more table line each,
        # pointing at the module that is already packed, so it costs a few bytes and no music.
        for line in secret:
            f = [x.strip() for x in line.split('|')]
            if len(f) == 5: f.append('100')
            if len(f) != 6 or f[0] not in packed:
                print('gift: secret tape skips', line, '(the file must be on disk one already)'); continue
            secs, tail = f[2], ''
            if f[0] in exact:
                n_ = float(exact[f[0]]); lim = float(f[2])
                secs, tail = '%.3f' % (n_ if n_ < lim or lim <= 1 else lim), '|x'
            table.append('%s|%s|%s|3|%s|%s|%s%s' % (packed[f[0]], f[1][:34], secs, f[3], f[4], f[5], tail))
            print('gift secret tape: %s' % f[1])
        if table:
            add('modtunes' if disk == 1 else 'modtunes2', ('\n'.join(table) + '\n').encode('ascii', 'replace'))
            data = b'XM26' + struct.pack('<HH', 2, len(entries)) + bytes(768 + 1024) + b''.join(entries)
            nm = 'GIFT.DAT' if disk == 1 else 'GIFT2.DAT'
            open(os.path.join(DIST, nm), 'wb').write(data)
            extra.append((nm, data))
    for nm, data in extra:              # beside the program in dist/ too, so it runs from there
        if not nm.startswith('GIFT'): open(os.path.join(DIST, nm), 'wb').write(data)
    return extra


def talker_bytes(fp):
    """SBTALKER.EXE packed with UPX, for the floppy and the web bundle.

    The driver is a 1990 real-mode program that goes resident, and UPX takes 42,442 bytes off
    it - a sixth of what the one disk has to give.  The packed copy is cached in build/ and the
    original in dist/ is left alone, so a native test can still run the untouched driver.  UPX's
    stub decompresses the whole image before the program runs, so what goes resident afterwards
    is the same code at the same addresses; the only cost is the stub's own memory, freed when
    the program terminates.  Without UPX on the machine the original goes on the disk."""
    upx = os.path.join(ROOT, 'tools', 'upx', 'upx.exe')
    if not os.path.exists(upx):
        return open(fp, 'rb').read()
    out = os.path.join(ROOT, 'build', 'SBTALKER.UPX')
    if not os.path.exists(out) or os.path.getmtime(out) < os.path.getmtime(fp):
        import shutil, subprocess
        os.makedirs(os.path.dirname(out), exist_ok=True)
        shutil.copyfile(fp, out)
        if subprocess.call([upx, '-q', '--best', out],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) != 0:
            shutil.copyfile(fp, out)            # UPX refused it: ship it as it is
    return open(out, 'rb').read()


def main():
    exe = open(os.path.join(DIST, 'XMAS.EXE'), 'rb').read()
    dat = open(os.path.join(DIST, 'XMAS.DAT'), 'rb').read()
    files = [('XMAS.EXE', exe), ('XMAS.DAT', dat), ('README.TXT', README.replace(b'\n', b'\r\n'))]
    extras = []
    for nm in ('PC.DAT', 'XMASCAP.DRV', 'SBTALKER.EXE', 'REMOVE.EXE', 'CTMOUSE.EXE'):
        fp = os.path.join(DIST, nm)
        if os.path.exists(fp):
            extras.append((nm, talker_bytes(fp) if nm == 'SBTALKER.EXE' else open(fp, 'rb').read()))
    files += extras
    scr = os.path.join(ROOT, 'tools', 'win95', 'XMAS.SCR')      # the Windows 95 screen saver and its installer
    if os.path.exists(scr):
        files += [('XMAS.SCR', open(scr, 'rb').read()), ('INSTALL.BAT', INSTALL.replace(b'\n', b'\r\n'))]
    gifts = gift_files()
    from compact_dat import compact
    for nm in ('XMAS.DAT','PC.DAT')+tuple(n for n,_ in gifts):
        path=os.path.join(DIST,nm)
        if os.path.exists(path):
            saved=compact(path,nm!='GIFT2.DAT')
            if saved:print('lossless packing: %s saves %d bytes' % (nm,saved))
    dat=open(os.path.join(DIST,'XMAS.DAT'),'rb').read()
    extras=[(nm,open(os.path.join(DIST,nm),'rb').read() if nm.endswith('.DAT') else d) for nm,d in extras]
    files=[(nm,open(os.path.join(DIST,nm),'rb').read() if nm.endswith('.DAT') else d) for nm,d in files]
    gifts=[(nm,open(os.path.join(DIST,nm),'rb').read()) for nm,_ in gifts]
    disk2 = [g for g in gifts if g[0] == 'GIFT2.DAT']
    files += [g for g in gifts if g[0] != 'GIFT2.DAT']      # the first floppy stands on its own
    # A new feature must not silently displace music, artwork or voice files.
    img, free = fat12_image(files,nroot=16)
    if free < 512:
        raise SystemExit('floppy needs one free 512-byte cluster for XMAS.CFG; no files were dropped')
    open(os.path.join(DIST, 'XMAS2026.IMG'), 'wb').write(img)
    print('floppy image: dist/XMAS2026.IMG (%d bytes free on the disk, %d files)' % (free, len(files)))

    content=[]
    if disk2:
        from content_disk import demo
        from pathlib import Path
        folder=Path(ROOT)/'build'/'content-demo'
        demo(folder)
        content=[(n,(folder/n).read_bytes()) for n in ('DISKTV.DTV','CATDISK.DGA','CHIME.MOD')]
        fd=os.path.join(ROOT,'tools','freedos')       # disk 2 boots FreeDOS and then asks for disk 1 (see tools/freedos/README.txt)
        rd=lambda n:open(os.path.join(fd,n),'rb').read()
        crlf=lambda t:t.replace(b'\r\n',b'\n').replace(b'\n',b'\r\n')
        sysfiles=[('KERNEL.SYS',rd('KERNEL.SYS')),('COMMAND.COM',rd('COMMAND.COM')),('CONFIG.SYS',crlf(rd('CONFIG.SYS'))),
                  ('AUTOEXEC.BAT',crlf(rd('AUTOEXEC.BAT'))),('HIMEMX.EXE',rd('HIMEMX.EXE')),('CTMOUSE.EXE',rd('CTMOUSE.EXE')),
                  ('XMASGO.COM',rd('XMASGO.COM')),('FREEDOS.TXT',crlf(rd('FREEDOS.TXT')))]
        kat=os.path.join(ROOT,'tools','katmai')        # KATMAI: a game of its own for the boot disk (tools/katmai/README.txt); XMASGO.COM starts it with K
        game=[(n,open(os.path.join(kat,n),'rb').read()) for n in ('KATMAI.EXE','KATMAI.NES')]+[('KATMAI.TXT',crlf(open(os.path.join(kat,'KATMAI.TXT'),'rb').read()))]
        img2,free2=fat12_image(sysfiles+game+disk2+content+[('README.TXT',README2.replace(b'\n',b'\r\n'))],b'DANDY RAM  ',bootsec=rd('BOOT.BIN'))
        for name in ('XMASDSK2.IMG','DANDYADD.IMG'):
            open(os.path.join(DIST,name),'wb').write(img2)
        print('boot and content disk: dist/DANDYADD.IMG (%d bytes free)' % free2)

    # js-dos bundle for the browser: preset config so it goes straight in (SVGA + SB16)
    cfg = b"graphics=svga\r\nsound=1\r\nport=220\r\nirq=7\r\ndma=1\r\nhdma=5\r\nmouse=0\r\n"
    conf = b"""[sdl]
autolock=true

[dosbox]
machine=svga_s3
memsize=16
# no welcome box (fastbioslogo=true would save a second more, but js-dos then sticks at the start)
startbanner=false

[cpu]
core=auto
cputype=pentium
# Not cycles=max.  In the browser that lets the emulated CPU speed wander with whatever the
# tab is given, and since this program's audio is clocked off emulated time, the pitch wanders
# with it -- which is exactly the warble you hear in a browser and never in DOSBox-X, where
# the host is fast enough that max is steady.  A fixed count keeps the timebase even.
cycles=fixed 60000

[render]
aspect=false

[dos]
# DOSBox-X plays at being a slow drive; nobody wants to wait for that here (27 s of loading became 15).
hard drive data rate limit=0
floppy drive data rate limit=0

[mixer]
# A browser's audio callback is far jerkier than a desktop's, so give the mixer more to hold:
# 50 ms of prebuffer is comfortable natively and marginal here.
rate=48000
blocksize=4096
prebuffer=100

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
        # stored, not deflated: the page changes the cycles line and the kept settings (docs/index.html, bundle())
        z.writestr('.jsdos/dosbox.conf', conf, compress_type=zipfile.ZIP_STORED)
        raw = os.path.join(ROOT, 'build', 'XMASWEB.EXE')     # not packed with UPX (build.sh)
        z.writestr('XMAS.EXE', open(raw, 'rb').read() if os.path.exists(raw) else exe)
        z.writestr('XMAS.DAT', dat)
        z.writestr('XMAS.CFG', cfg, compress_type=zipfile.ZIP_STORED)
        for nm, data in extras:
            z.writestr(nm, data)
        # The browser gets the same music as the floppy.  The owner asked for the two to be
        # consistent, so this is driven off what actually survived onto the disk rather than
        # off gift_files() directly: if the floppy ever drops GIFT.DAT the browser drops it
        # too, and the two can never quietly disagree about what is on the tapes.
        for nm, data in files:
            if nm.startswith('GIFT') and nm.endswith('.DAT'):
                z.writestr(nm, data)
        for nm, data in disk2+content: z.writestr(nm, data)  # available on emulated disk; loaded only on request
    open(os.path.join(DOCS, '.nojekyll'), 'w').close()
    # the floppies themselves, ready to write, linked from the page
    for name in ('XMAS2026.IMG', 'DANDYADD.IMG'):
        if os.path.exists(os.path.join(DIST, name)): shutil.copyfile(os.path.join(DIST, name), os.path.join(DOCS, name))
    print('web bundle: docs/xmas.jsdos (%d bytes)' % os.path.getsize(bundle))
    # Building the bundle is not publishing it.  docs/ is what GitHub Pages serves, and a
    # commit that says "git add src" leaves the page on whatever bundle it had -- which is
    # how the published site sat for a day with no tape music and an old title screen while
    # every local build was correct.  Say so, loudly, whenever the two differ.
    try:
        import subprocess
        head = subprocess.run(['git', 'show', 'HEAD:docs/xmas.jsdos'], cwd=ROOT,
                              capture_output=True).stdout
        if len(head) != os.path.getsize(bundle):
            print('')
            print('  ' + '-' * 68)
            print('  !!  THE PUBLISHED PAGE IS STALE.  docs/xmas.jsdos has changed and is')
            print('  !!  not committed: %d bytes built, %d bytes in HEAD.' %
                  (os.path.getsize(bundle), len(head)))
            print('  !!  Commit docs/ as well, or the web version will not change.')
            print('  ' + '-' * 68)
            print('')
    except Exception:
        pass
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
        # and README.md, the manual, at the foot of the page
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import readme_page
        readme_page.main([page])


if __name__ == '__main__':
    main()
