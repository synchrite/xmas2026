# Optional Dandy PC content

Start the card normally with `XMAS.EXE`. Open the Dandy PC with **C**, skip
the boot with Enter if desired, then press **I** for **IMPORT FROM DISK / RAM
LIBRARY**. Insert a content disk and choose **A** or **B**. **F** scans the
current DOS folder (also useful in the browser's emulated drive).

The display says that files are loading **from disk into RAM** and that loaded
copies are lost on program exit or reboot. Original files remain on the disk.
After a scan, the content disk can be ejected; return the card disk if running
from a floppy. The RAM library survives closing and reopening the computer,
but it is never written into XMAS.CFG or the card's data files. Starting the
program again begins with an empty RAM library, even if the content disk is
still inserted. There is no disk-2 startup prompt or automatic GIFT2.DAT load.

The scanner examines the selected disk's root/current folder, not subfolders.
Supported content:

| File | Use |
| --- | --- |
| `.MOD` | 31-sample ProTracker modules, 4–32 channels supported by the existing mixer. |
| `.MID` | Standard MIDI files, format 0 or 1 (checked and merged to one track in RAM). They play on the MIDI device chosen in setup: the FM chip with a full General MIDI instrument table, or an SC-55 / General MIDI synth, a Roland MT-32 or a Yamaha XG synth on the MPU-401 port. Up to 15 minutes each. |
| `GIFT2.DAT` | The existing optional music pack. Preserves names, gain settings and cassette placement. |
| `.DTV` | Prepared 16-colour TV animation loops, displayed on the living-room TV. |
| `.DGA` | Branching adventure games played inside the Dandy PC. |

Raw MP3/video files and arbitrary DOS EXEs are not these formats. The TV format
currently contains pictures only. Games use the included adventure interpreter.
`tools/content_disk.py` creates compatible clips/games from GIFs or story JSON.

Browse with arrows and PgUp/PgDn; Enter plays a song, watches TV or starts a
game. S/T/G select the first song/TV/game. A selected song continues through the
remaining imported songs. In an adventure, 1/2 choose, R restarts and Esc returns
to the library. Esc during scanning cancels; completed imports remain in RAM.
Repeated scans do not duplicate content. Malformed/unreadable files are skipped.
The catalogue is bounded to 64 items and 4 MB of retained content; insufficient
memory or full music/catalogue limits produce skipped items rather than a crash.

Imported GIFT2 songs also become available on their original cassettes. The rack
and little room shelf refresh in RAM; they return to the base set next run.
The supplied Goemon fanfare flows directly into its theme on that cassette or
in the imported-song playlist.

## Making a content disk

`python tools/content_disk.py demo build/content-demo` creates an original
Christmas TV loop, a short cat adventure and a tiny original tracker chime.
The packer combines these with the extra music in `dist/DANDYADD.IMG`.
`XMASDSK2.IMG` is a compatibility filename for the same optional content image.
Neither is needed to start the main card. The browser bundle exposes the same
optional files on its emulated disk; use F to load them explicitly.

For your own media:

```text
python tools/content_disk.py tv show.gif SHOW.DTV --title "My TV show" --fps 8
python tools/content_disk.py game adventure.json GAME.DGA
```

Copy those files, or raw compatible MODs, to a floppy. The demo's CATDISK.JSON
shows the adventure source schema: a title, up to 64 nodes, text and at most two
`[choice label, destination node]` choices per node. Nodes are numbered from 0.
An empty choice list ends the adventure.

## Binary formats

All integers are little-endian. Titles/text are zero-terminated ASCII.

* **DTV1:** magic (4 bytes), width/height/frame count/fps (four uint16s),
  title (32 bytes), RGB palette (48 bytes), then packed frame pixels. Even
  pixels use the high nibble, odd pixels the low nibble. Dimensions are 8–160
  by 8–120 with an even pixel count; 1–256 frames and 1–20 fps. Header: 92 bytes.
* **DGA1:** magic, title (32), node count (uint16). Each 340-byte node contains
  text (240), choice-1 label (48), destination (uint16), choice-2 label (48),
  destination (uint16). Destination 65535 means no choice; all other destinations
  must be valid nodes. Text is wrapped to the PC's screen by the authoring tool.

Payloads are kept separately from the fixed main asset table so imports never
invalidate the room's cached Asset pointers. Pack modules retain individual
compressed RAM copies, including after a partial import is cancelled. All file
handles are closed; playback does not stream from the content disk. File reads
advance in 8 KB steps so loading progress remains visible. Packed songs reuse
their cached timing rather than simulating every track during import.

## Release checks

`tools/test_imports.c` exercises valid/invalid files, duplicate scans, missing
media, partial-pack cancellation and retained compressed payloads on DOS.
`tools/test_goemon_join.c` renders the real fanfare/theme pair and measures its
sample boundary. Native UI scripts additionally check playing a RAM TV loop,
finishing the adventure, rack refresh and an empty catalogue on a new run.

The executable uses function/data sections with linker garbage collection.
`tools/compact_dat.py` chooses smaller LZMA encodings while asserting that decoded
bytes are identical; decoder properties and artwork are unchanged. The packer
must retain every runtime file and reserve at least one 512-byte cluster for
settings. The primary image uses a 16-entry FAT12 root directory (eight shipped
files plus the volume label, with space for settings). XMAS.EXE is the launcher;
the redundant BAT wrapper is omitted.

Cassette doodles are shared pen paths with four computed poses, updated at six
frames per second inside a 78-by-43 dirty rectangle. There are no bitmap
animation frames or additional art files. Office lights and fireworks likewise
reuse existing pixels/palette colors. The complete card still fits one 1.44 MB
floppy, with 512 bytes reserved for settings.
