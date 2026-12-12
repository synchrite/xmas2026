#!/bin/sh
# Build XMAS 2026 for DOS with DJGPP (i586-pc-msdosdjgpp-gcc).
# Output: dist/XMAS.EXE (CWSDPMI embedded) + dist/XMAS.DAT
set -e
cd "$(dirname "$0")"
DJ=${DJGPP_PREFIX:-/c/djgpp}
CC="$DJ/bin/i586-pc-msdosdjgpp-gcc"
EXE2COFF="$DJ/i586-pc-msdosdjgpp/bin/exe2coff.exe"
CFLAGS="-Os -march=i586 -ffast-math -fomit-frame-pointer -Wall -Wno-unused-result"

if [ "$1" != "--no-assets" ]; then
    python tools/build_assets.py
fi

mkdir -p build dist
# the music synth is the hot loop: build it for speed, everything else for size
$CC ${CFLAGS/-Os/-O1} -c -o build/music.o src/music.c
OTHERS="$(ls src/*.c | grep -v src/music.c) tools/xm/dos/midiplay.c"
$CC $CFLAGS -o build/xmas.exe $OTHERS build/music.o -lm
$DJ/bin/i586-pc-msdosdjgpp-strip build/xmas.exe
# replace the go32 stub with CWSDSTUB so no separate DPMI host is needed
rm -f build/xmas; "$EXE2COFF" build/xmas.exe
cat tools/CWSDSTNS.EXE build/xmas > dist/XMAS.EXE   # CWSDSTUB with paging disabled (floppy-only machines have no C:)
# UPX (optional, tools/upx/upx.exe from github.com/upx/upx) packs the program to about half its
# size; it unpacks itself in memory at start.  Without UPX the build still works, just bigger.
if [ -x tools/upx/upx.exe ]; then tools/upx/upx.exe -q --best dist/XMAS.EXE > /dev/null; fi
cp assets/build/XMAS.DAT dist/XMAS.DAT
[ -f assets/build/PC.DAT ] && cp assets/build/PC.DAT dist/PC.DAT
# private photos (assets/private, not in the repository): only ever copied to dist/, never into docs/
rm -f dist/PHOTOS.DAT; [ -f assets/build/PHOTOS.DAT ] && cp assets/build/PHOTOS.DAT dist/PHOTOS.DAT
rm -f dist/WINDOW.DAT            # the window close-up is gone; nothing loads this file any more
rm -f dist/XMASTALK.TXT     # the talk script now rides inside XMAS.DAT (a file of that name next to XMAS.EXE still overrides it)
cp tools/xmascap/XMASCAP.DRV dist/XMASCAP.DRV
ls -l dist
python tools/package.py
