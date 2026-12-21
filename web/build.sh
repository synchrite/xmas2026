#!/bin/sh
# XMAS 2026 for the web: builds web/site/xmas.wasm from the DOS program's own C with zig (wasm32-wasi),
# and puts the released data files (from docs/xmas.jsdos) into web/site/data.
#   sh web/build.sh
set -e
cd "$(dirname "$0")/.."
OUT=build/web
mkdir -p $OUT web/site/data
rm -f $OUT/*.o
STAMP="$(date +%Y-%m-%d.%H%M).$(git rev-parse --short HEAD 2>/dev/null || echo local)"
if [ -n "$(git status --porcelain -- src web 2>/dev/null)" ]; then STAMP="$STAMP+"; fi

# The memory is shared with the page (the screen, the input and the sound ring are read and written
# there directly), which needs atomics and bulk memory in every object, the C library included.
CFLAGS="-target wasm32-wasi -mcpu=generic+atomics+bulk_memory+mutable_globals+sign_ext+nontrapping_fptoint -O2 -ffast-math \
 -Iweb/shim -include webcompat.h -D_WASI_EMULATED_SIGNAL -DMID_FULL_GM -DXMAS_BUILD=\"$STAMP\" \
 -Wall -Wno-unused -Wno-unused-result -Wno-pointer-sign -Wno-unused-but-set-variable -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation"
SRC=""
for f in src/*.c; do
    case $f in src/platform.c|src/sb.c|src/talker.c|src/endscr.c|src/pc.c|src/music.c) ;; *) SRC="$SRC $f";; esac
done
SRC="$SRC web/pc_web.c web/music_web.c tools/xm/dos/midiplay.c web/web_plat.c web/web_talker.c web/sbtalk86.c web/titleasm_web.c web/third_party/nuked-opl3/opl3.c"
OBJS=""
for f in $SRC; do
    o=$OUT/$(basename $f .c).o
    zig cc $CFLAGS -c -o $o $f 2>&1 | grep -v "^$" | grep -E "error|warning: (implicit|incompatible)" || true
    [ -f $o ] || { echo "failed: $f"; exit 1; }
    OBJS="$OBJS $o"
done
zig cc -target wasm32-wasi -mcpu=generic+atomics+bulk_memory+mutable_globals+sign_ext+nontrapping_fptoint -O2 -o $OUT/xmas.wasm $OBJS -lwasi-emulated-signal \
  -Wl,--shared-memory,--import-memory,--initial-memory=67108864,--max-memory=268435456,--export=web_shared,--strip-all,-z,stack-size=1048576
cp $OUT/xmas.wasm web/site/xmas.wasm
# the data files, exactly as the released DOS build has them (docs/xmas.jsdos is that release)
python - <<'PY'
import zipfile, shutil
z = zipfile.ZipFile("docs/xmas.jsdos")
for n in ("XMAS.DAT", "PC.DAT", "GIFT.DAT", "GIFT2.DAT", "CHIME.MOD", "DISKTV.DTV", "CATDISK.DGA", "SBTALKER.EXE", "XMASCAP.DRV"):
    open("web/site/data/" + n, "wb").write(z.read(n))
PY
rm -f web/site/data/TALK.BIN web/site/data/TALK.IDX
cp web/data/FONTS.BIN web/data/XMAS.CFG web/site/data/
printf '%s' "$STAMP" > web/site/data/BUILD.TXT
# the page's own files by this build's name, so a cached copy of an older one is never mixed in
sed -i -E "s/(style\.css|main\.js)\?v=[^\"]*/\1?v=$STAMP/g" web/site/index.html
ls -l web/site/xmas.wasm
