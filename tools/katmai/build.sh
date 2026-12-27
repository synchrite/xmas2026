#!/bin/sh
# Builds KATMAI.EXE with DJGPP.   sh tools/katmai/build.sh [folder for the result, default build/katmai]
# The stub is the project's CWSDSTNS.EXE (CWSDPMI built in, no swap file), as for XMAS.EXE;
# UPX packs it if tools/upx/upx.exe is there.
set -e
cd "$(dirname "$0")"
DJ=${DJGPP_PREFIX:-/c/djgpp}
OUT=${1:-../../build/katmai}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
rm -rf "$OUT/coff"
mkdir -p "$OUT/coff"
# -mtune=generic: fewer instructions than the Pentium tuning, which is what counts under DOSBox
"$DJ/bin/i586-pc-msdosdjgpp-gcc" -O2 -march=i586 -mtune=generic -fomit-frame-pointer -fno-strict-aliasing -Wall -DNES_ASM \
    -o "$OUT/coff/katmai.exe" main.c nes.c tiles.S
"$DJ/bin/i586-pc-msdosdjgpp-strip" "$OUT/coff/katmai.exe"
"$DJ/i586-pc-msdosdjgpp/bin/exe2coff.exe" "$OUT/coff/katmai.exe"
cat ../CWSDSTNS.EXE "$OUT/coff/katmai" > "$OUT/KATMAI.EXE"
cp "$OUT/KATMAI.EXE" "$OUT/KATMAI-unpacked.EXE"
if [ -x ../upx/upx.exe ]; then ../upx/upx.exe -q --best "$OUT/KATMAI.EXE" > /dev/null; fi
ls -l "$OUT/KATMAI.EXE" "$OUT/KATMAI-unpacked.EXE"
