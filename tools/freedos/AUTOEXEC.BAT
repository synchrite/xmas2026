@ECHO OFF
REM XMAS 2026 boot disk (disk 2).  Sound Blaster settings: change to suit the card.
SET BLASTER=A220 I5 D1 H5 T6
REM A Plug and Play sound card needs its own setup tool first: copy it to this
REM disk and start it on the next line (for example  CTCM.EXE ).
CTMOUSE.EXE
XMASGO.COM
