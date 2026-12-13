#!/bin/sh
# Build the TV-channel contact-sheet grabber for DOS, run it under DOSBox-X, turn the PPMs into PNGs.
set -e
cd "$(dirname "$0")/../.."
DJ=${DJGPP_PREFIX:-/c/djgpp}
OUT=${TVCAP_OUT:-build/tvcap}
mkdir -p "$OUT"
rm -f "$OUT"/*.PPM "$OUT"/*.png
"$DJ/bin/i586-pc-msdosdjgpp-gcc" -O0 -march=i586 -g -Wall -o "$OUT/tvcap.exe" \
    tools/tvcap/tvcap.c src/tvmov.c -Isrc -lm
"$DJ/i586-pc-msdosdjgpp/bin/exe2coff.exe" "$OUT/tvcap.exe"
cat tools/CWSDSTNS.EXE "$OUT/tvcap" > "$OUT/TVCAP.EXE"
rm -f "$OUT/tvcap" "$OUT/tvcap.exe.exe"
WIN=$(cd "$OUT" && pwd -W)
/c/DOSBox-X/dosbox-x.exe -silent -nomenu -fastlaunch -noconfig -c "mount c \"$WIN\"" -c "c:" -c "TVCAP.EXE $TVCAP_ARGS" -c "exit" > "$OUT/log.txt" 2>&1 || true
cat "$OUT/log.txt" | tail -5
python tools/tvcap/sheets.py "$OUT"
