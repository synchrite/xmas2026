#!/bin/sh
# Build XMAS 2026 for DOS with DJGPP (i586-pc-msdosdjgpp-gcc).
# Output: dist/XMAS.EXE (CWSDPMI embedded) + dist/XMAS.DAT
set -e
cd "$(dirname "$0")"
DJ=${DJGPP_PREFIX:-/c/djgpp}
CC="$DJ/bin/i586-pc-msdosdjgpp-gcc"
EXE2COFF="$DJ/i586-pc-msdosdjgpp/bin/exe2coff.exe"
CFLAGS="-Os -ffunction-sections -fdata-sections -march=i586 -ffast-math -fomit-frame-pointer -Wall -Wno-unused-result"

# The build stamp the program shows on its loading line, in the Esc menu and on the
# goodbye screen, so it is always obvious which build is running: when it was built, the commit
# it was built from, and a + if the working tree had changes that are not in that commit.
STAMP="$(date +%Y-%m-%d.%H%M).$(git rev-parse --short HEAD 2>/dev/null || echo local)"
if [ -n "$(git status --porcelain 2>/dev/null)" ]; then STAMP="$STAMP+"; fi
CFLAGS="$CFLAGS -DXMAS_BUILD=\"$STAMP\""
mkdir -p build
printf '%s' "$STAMP" > build/version.txt

if [ "$1" != "--no-assets" ]; then
    python tools/build_assets.py
fi

mkdir -p build dist
# the music synth is the hot loop: build it for speed, everything else for size
$CC ${CFLAGS/-Os/-O1} -c -o build/music.o src/music.c
# and the files that are mostly inner loops: the blitters, the module mixer and the title
$CC ${CFLAGS/-Os/-O2} -c -o build/gfx.o src/gfx.c
$CC ${CFLAGS/-Os/-O2} -c -o build/modplay.o src/modplay.c
$CC ${CFLAGS/-Os/-O2} -c -o build/title.o src/title.c
$CC ${CFLAGS/-Os/-O2} -c -o build/lzma.o src/lzma.c
# the mixer's last stage runs for every sample whatever else is going on: at -Os it cost a slow machine twice as much
$CC ${CFLAGS/-Os/-O2} -c -o build/audio.o src/audio.c
OTHERS="$(ls src/*.c | grep -v -e src/music.c -e src/gfx.c -e src/modplay.c -e src/title.c -e src/lzma.c -e src/audio.c) src/titleasm.S tools/xm/dos/midiplay.c"
$CC $CFLAGS -DMID_FULL_GM -Wl,--gc-sections -o build/xmas.exe $OTHERS build/music.o build/gfx.o build/modplay.o build/title.o build/lzma.o build/audio.o -lm
$DJ/bin/i586-pc-msdosdjgpp-strip build/xmas.exe
# replace the go32 stub with CWSDSTUB so no separate DPMI host is needed.
# exe2coff writes its output beside its input with the .exe taken off, and a stale one
# must not be left to be picked up if this step fails -- but under Git Bash "rm -f
# build/xmas" resolves to build/xmas.exe and deletes the input instead, which is why
# this is a directory of its own, thrown away whole each time.
rm -rf build/coff
mkdir -p build/coff
cp build/xmas.exe build/coff/xmas.exe
/c/djgpp/bin/i586-pc-msdosdjgpp-strip build/coff/xmas.exe
"$EXE2COFF" build/coff/xmas.exe
cat tools/CWSDSTNS.EXE build/coff/xmas > dist/XMAS.EXE   # CWSDSTUB with paging disabled (floppy-only machines have no C:)
# UPX (optional, tools/upx/upx.exe from github.com/upx/upx) packs the program to about half its
# size; it unpacks itself in memory at start.  Without UPX the build still works, just bigger.
# --ultra-brute tries every filter and method rather than the quick pick --best makes: it takes
# a couple of minutes instead of seconds, and on this program it is worth 17,712 bytes, which on
# a disk with half a cluster spare is the difference between fitting and not.
cp dist/XMAS.EXE build/XMASWEB.EXE     # the browser's copy stays unpacked: its bundle is a zip already, and unpacking took six seconds there
if [ -x tools/upx/upx.exe ]; then tools/upx/upx.exe -q --ultra-brute dist/XMAS.EXE > /dev/null; fi
cp assets/build/XMAS.DAT dist/XMAS.DAT
[ -f assets/build/PC.DAT ] && cp assets/build/PC.DAT dist/PC.DAT
rm -f dist/PHOTOS.DAT dist/XMAS2026_GIFT.IMG assets/build/PHOTOS.DAT     # the cat's photos are in XMAS.DAT now
rm -f dist/WINDOW.DAT            # the window close-up is gone; nothing loads this file any more
rm -f dist/XMASTALK.TXT     # the talk script now rides inside XMAS.DAT (a file of that name next to XMAS.EXE still overrides it)
cp tools/xmascap/XMASCAP.DRV dist/XMASCAP.DRV
ls -l dist
python tools/package.py
