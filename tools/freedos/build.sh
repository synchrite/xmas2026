#!/bin/sh
# Builds XMASGO.COM with the DJGPP assembler.  The built file is kept in Git.
set -e
cd "$(dirname "$0")"
B=C:/djgpp/bin/i586-pc-msdosdjgpp
$B-as.exe -o xmasgo.o xmasgo.s
$B-ld.exe -Ttext 0 --oformat binary -o xmasgo.bin xmasgo.o
tail -c +257 xmasgo.bin > XMASGO.COM
rm -f xmasgo.o xmasgo.bin
ls -l XMASGO.COM
