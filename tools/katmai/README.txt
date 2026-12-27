KATMAI.EXE - a player for KATMAI.NES under DOS
===============================================

KATMAI: NINE LIVES TO MIDNIGHT is a game for the NES made with Wings Editor (its ROM is built
there, from games/katmai). This folder holds a small NES of its own that plays that ROM on a
Pentium-class PC: a 6502, the picture chip, an MMC3 cartridge and the sound chip, about 1,700
lines of C and one loop in assembler. It takes any iNES file of cartridge type 4 (MMC3), but it
was written for this game and checked only with it and one other game made with the same engine.

Using it
--------
  KATMAI [FILE.NES] [/Q] [/13] [/L] [/Rfile] [/Fn] [/Bn] [/Sn]

Without a file name it plays KATMAI.NES from the folder KATMAI.EXE is in (a ROM of any size the
cartridge type allows; nothing is tied to this one).
Keys: arrows; X or Alt = A; Z or Ctrl = B; Enter = START; Tab or right Shift = SELECT; Esc leaves.
Second player: W A S D; G = A; F = B; T = START; R = SELECT. (Either Alt and either Ctrl count for player 1,
so with two at one keyboard player 1 has the arrows and the two keys beside them.)
  /Q      no sound
  /13     the BIOS's 320x200 picture instead of 256x240 (every sixth line of the game is left out)
  /L      write KATMAI.LOG when leaving: frames, pictures, seconds, sound blocks
  /Rfile  press the buttons written in a file (button@from-to,... as `wings2 run --input` takes)
  /Fn     leave after n frames
  /Bn     speed test: n frames as fast as they go, all drawn; a line is added to KATBENCH.TXT
  /Sn     with /B: draw only one frame in n+1

Needs: a 386 or better with 2 MB free (a Pentium to play at full speed), VGA. Sound: a Sound
Blaster 2.0 or later, found through the BLASTER variable (A, I, D), 8 bit mono at 22 kHz; without
the variable or the card it plays silent, at the same speed. No DPMI host is needed (CWSDPMI is
built into the file, as in XMAS.EXE).
Picture: 256 x 240, one byte a pixel, made from the BIOS's mode 13h by changing the timing (the
480-line timing of "mode X", 64 character clocks of picture). DOSBox-X shows it; it has not been
seen on a real monitor. /13 is the way out if a monitor or card does not take it.
The game's saved game: the cartridge's memory ($6000-$7FFF, 8192 bytes) is read from KATMAI.SAV
beside the ROM at the start and written back when leaving, and during play a second after the
part the game saves into (the last 512 bytes) has changed. On a disk that cannot be written this
is skipped without a word (DOS's "Abort, Retry, Fail" is answered with Fail). The file is the
same one `wings2 run --sram` reads and writes.

Speed
-----
Measured in DOSBox-X (core=normal, cputype=pentium, SB16), where one "cycle" is one instruction,
with the recorded game of the test (title, the roofs, the waterfront; 3000 frames):

  instructions a frame      picture and sound   picture only   no picture, with sound
  KATMAI.EXE                    528,000            487,000          276,000
  agnes (the reference)                        20,400,000 (2.9 frames a second at 60000 cycles)

                 speed test (/B), every frame drawn     played in real time (/R /F3000 /L)
  cycles=fixed   frames a second                        game frames a second   pictures a second
                 with sound made   without sound        with sound  /Q         with sound  /Q
  60000              113.6            123.0                60.1     60.1          59.4     59.4
  30000               56.8             61.5                60.1     60.1          45.4     52.6
  15000               28.3             30.7                43.7     51.5           8.3     10.4

("Pictures": of the 3000 frames, 36 have the screen switched off; 59.4 is all of the rest.)
At 60000 cycles, the project's idea of a Pentium, it uses a little over half the machine. At
30000 the game and its sound still run at full speed and three pictures in four are drawn. At
15000 it cannot keep up: the game runs at three quarters of its speed (slower music and all).
The game's own program and the sound are 276,000 instructions a frame and cannot be left out;
only a faster processor core (in assembler) would change that.
When a frame comes too late its picture is not drawn (game and sound go on), up to five in a row.

A new version of the game
-------------------------
The game is developed in wings-editor (games/katmai). This folder holds a built copy, KATMAI.NES, and
SOURCE.txt says which commit it is. Nothing here follows that work by itself; to bring a new version over:

  python tools/katmai/export.py [wings-editor folder]

It builds the ROM, replays the game's recorded playthrough in this machine beside agnes (memory and every
picture must be the same, or nothing is copied), copies the ROM, writes SOURCE.txt and packs the disks.
Then commit tools/katmai and docs/ together. KATMAI.EXE itself changes only through build.sh.

Building
--------
  sh tools/katmai/build.sh [folder]          DJGPP at C:\djgpp (or $DJGPP_PREFIX); result: KATMAI.EXE
                                             (packed with tools/upx if it is there) and KATMAI-unpacked.EXE
  python gen_cpu.py path/to/agnes.c > cpu_ops.h     only if agnes's instruction table changes

Files: main.c (DOS: picture, keys, Sound Blaster, clock, saved game), nes.c and nes.h (the
machine; nothing of DOS in it), tiles.S (the tile loop for the 386; nes.c has the same in C),
cpu_ops.h (written by gen_cpu.py), test/compare.c and test/agbench.c.

How it is made, and how it was checked
--------------------------------------
The game was written and tested in agnes, the emulator inside Wings Editor (wings-editor,
src/app/wings2/agnes; https://github.com/kgabis/agnes with Wings Editor's changes). agnes steps
the picture chip dot by dot, which is far too slow here, and a game's timing hangs on details of
its emulator. So this one is built to do exactly what agnes does, by other means:
- every instruction costs the cycles of agnes's table (cpu_ops.h is generated from it), and
  interrupts are taken at the same instruction;
- the picture is caught up only when something can tell the difference: before the program
  touches a register, at the start of the vertical blank, where the cartridge's line counter
  runs out. Whole lines are drawn in one go, 33 tiles at a time; where the program writes in
  the middle of a line (the status bar's split) whole tiles are still drawn at once and only
  the few dots around the write are stepped singly, with a port of agnes's own dot step;
- a program that waits for the interrupt by reading a byte and branching back is not run round
  and round: the rounds are counted.
What agnes does not do, this does not do either (it is not a model of the console).

test/compare.c runs agnes and this side by side in one program:
  compare cpu ROM               every instruction, 3,000 random set-ups each: registers, flags,
                                cycles and memory the same (711,019 run, 0 different)
  compare play ROM INPUT 8000   the recorded playthrough of the whole game (scratch file play.txt
                                of the session that made the game; title to ending): after every
                                one of 8000 frames the console's memory (2K), the cartridge's
                                memory (8K), the picture chip's position, address register, fetch
                                registers and the line counter are the same, and all 8000 pictures
                                are the same in every pixel. With -skip N (pictures left out, as
                                the DOS program does when it is late) the memory stays the same.
A 32-bit build of the same test with tiles.S instead of the C loop gives the same result. The
real KATMAI.EXE, playing the same recording in DOSBox-X with /B7600, ends with the same checksums
of memory and picture as the test prints (memory F0ABCF3A, picture 4CB8A53E).
Build of the test (zig cc; any C compiler will do):
  zig cc -O2 -DNES_TEST -DNES_COUNT -fno-strict-aliasing -I<agnes folder> -o compare.exe \
      test/compare.c nes.c <agnes folder>/agnes_apu.c

Not like agnes, on purpose or for lack of need
----------------------------------------------
- Sound is not agnes's: the registers are taken as written and the samples are made a block at
  a time when the card wants them (pulse waves looked at twice a sample, straight-line mix,
  hiss stepped at most four times a sample). Loudness over time and the strongest pitch agree
  with agnes's output for the recording (r = 0.81; same strongest frequency in 398 of 538
  windows), which says the notes are right, not that it sounds the same. Nobody has heard it.
- The sound chip raises no interrupts and its status register reports no frame interrupt. The
  game switches them off.
- A picture left out because the PC is slow stays left out: with the screen switched off, agnes
  goes on showing its last picture, this one the last picture it drew.
- A program running in the registers' addresses ($2000-$5FFF) reads its bytes without the
  registers noticing. No program does that.
- Not done: other cartridge types, joysticks.

Tried / not tried
-----------------
Tried, all in DOSBox-X on Windows 11 (machine=svga_s3, sbtype=sb16, BLASTER=A220 I7 D1 H5):
- the comparisons above;
- the whole recorded game in KATMAI.EXE itself (/B7600): same checksums as the test;
- the picture: the DOSBox-X window was captured at the title, on the roofs and on the waterfront,
  in the 256x240 mode and with /13; the status bar's split is where it belongs;
- sound: the card is found (DSP 4.05) and takes its blocks at 22,070 samples a second; DOSBox-X's
  recording of 30 seconds of play has the music in it (loudness against the test's own samples
  r = 0.78; the strongest note within 22 Hz of the test's at five of seven places looked at);
- keys: typed by DOSBox-X on its own keyboard (AUTOTYPE): Enter starts the game from the title,
  X jumps, the right arrow walks, Esc leaves; DOS carries on afterwards and KATMAI.SAV is there;
- a second game made with the same engine (wings-editor games/wick.nes, 3000 frames with made-up
  button presses): memory and pictures the same as agnes.
Later the same day, with the expanded game (KATMAI.NES in this folder: 196,624 bytes, nine areas, sampled drums):
- compare play over the 15,000 frames of its own recorded playthrough (wings-editor, games/katmai/tools/play.txt): memory,
  picture chip and all 15,000 pictures the same as agnes; with -skip 3 the memory the same and 7 of 3,750 pictures different
  (the screen-off case below);
- KATMAI /RPLAY.TXT /B15000 in DOSBox-X at 60000 cycles: memory 57FAAE38, picture C18DF6BF, as the test prints; 117.7 frames a
  second; in real time with sound 60.1 game frames and 59.2 pictures a second;
- the boot disk image itself (dist/DANDYADD.IMG) started in DOSBox-X: FreeDOS, HimemX, then K at XMASGO's question runs the game,
  Esc comes back to the question, and KATMAI.SAV is on the disk afterwards.
Not tried: a real PC, a real monitor with the 256x240 timing, a real Sound Blaster or one older
than the SB16 (that code follows the usual way of doing it and has never run), the high interrupt
lines (10, 11), a write-protected disk, a saved game loaded back
(the recording never saves), js-dos in the browser. Nobody has played it by hand or listened to it.

Licences
--------
This folder's own code belongs to XMAS 2026. The instruction table, the per-dot step, the colour
table and the behaviour copied in nes.c come from agnes:

  agnes - https://github.com/kgabis/agnes
  Copyright (c) 2022 Krzysztof Gabis

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.

The sound chip's tables and frame steps follow agnes_apu.c (MIT, written for Wings Editor).
KATMAI.EXE contains CWSDPMI's stub (tools/CWSDSTNS.EXE; (c) Charles W Sandmann, free to
distribute with programs, see the CWSDPMI documentation) and DJGPP's C library.
