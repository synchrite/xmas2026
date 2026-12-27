Files for the boot disk (disk 2), put on it by tools/package.py.

KERNEL.SYS (the archive's KERNL386.SYS), COMMAND.COM and BOOT.BIN (sector 0) come from
144m/x86BOOT.img in FD13-FloppyEdition.zip (FreeDOS 1.3 Floppy Edition, 21,691,247 bytes,
sha256 75a4e11a7fce6f124e20927b3022b4b715a2a3f7324c5f5bfea42d90d80eb072), downloaded 22 December
2026 from https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/distributions/1.3/official/ .
HIMEMX.EXE and CTMOUSE.EXE are gzip members of that archive's sliced package set
(x86DSK01-05.img, FREEDOS.001-114).  All unchanged; GPL, see FREEDOS.TXT (goes on the disk).

xmasgo.s -> XMASGO.COM (build.sh, DJGPP's assembler): stays in memory, asks for disk 1, runs
A:\XMAS.EXE (or B: with two drives), asks again when it ends.  K at that question runs
A:\KATMAI.EXE, the game on the boot disk itself (tools/katmai), with no command tail.  Needed because a batch file
cannot go on after its disk is taken out.
