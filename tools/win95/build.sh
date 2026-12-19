#!/bin/sh
# Builds tools/win95/XMAS.SCR, the Windows 95/98 screen saver.  Needs zig (winget install zig.zig).
set -e
cd "$(dirname "$0")/../.."
T="-target x86-windows-gnu -mcpu=i486"
zig cc $T -Os -fno-stack-protector -fno-builtin -Wno-empty-body -c -o build/xmasscr.o tools/win95/xmasscr.c
zig cc $T -s -nostdlib -o tools/win95/XMAS.SCR build/xmasscr.o -lkernel32 -luser32 \
    -Wl,-e,entry@0 -Wl,--subsystem,windows -Wl,--major-subsystem-version=4 -Wl,--minor-subsystem-version=0 \
    -Wl,--major-os-version=4 -Wl,--minor-os-version=0
rm -f tools/win95/XMAS.pdb
ls -l tools/win95/XMAS.SCR
