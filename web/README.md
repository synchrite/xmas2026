# XMAS 2026 for the web (HTML5 port)

The DOS program itself, compiled to WebAssembly: every scene, game, tune and voice line comes from
the same C in `src/` that builds `XMAS.EXE`. Nothing runs in an emulator. This folder holds only
what stands in for the PC's hardware:

| DOS | Web |
| --- | --- |
| VESA 800x600x256 + DAC (`src/platform.c`) | `web_plat.c`: the screen and palette live in shared memory; the page draws them on a canvas (EGA and VGA modes from the Esc menu work too) |
| Keyboard INT 9, `getkey()`, mouse INT 33h | the page writes key states, a key queue and the mouse straight into the program's memory; taps are the mouse |
| Sound Blaster DMA ring (`src/sb.c`) | the same ring of 512-frame blocks at 22050 Hz, played by an AudioWorklet (`site/audio.js`) |
| OPL2/OPL3 FM chip (port 388h) | Nuked OPL3 (`third_party/`), each register write timed to the sample it was made at |
| SBTALKER + XMASCAP.DRV (`src/talker.c`) | the real SBTALKER.EXE and XMASCAP.DRV run live on a small 80186 interpreter with just enough DOS (`sbtalk86.c`): any text is spoken, about 4 ms a line on a desktop. Its output was checked byte for byte against SBTALKER under DOSBox-X for all 667 lines the disks use (`tools/sbt_check.c`). `web_talker.c` does the rest exactly as talker.c |
| `titleasm.S` | `titleasm_web.c`, the same five loops in C |
| VGA BIOS font | `data/FONTS.BIN`, read from DOSBox-X's BIOS by `tools/fontdump.c` |
| LPT1 / LETTER.BMP | the page prints LETTER.BMP through the browser's print window |
| XMAS.CFG | kept in the browser's localStorage |

The program runs in a Web Worker as one long `main()`, its loops unchanged; `Atomics.wait` gives the
CPU back once a frame. Shared memory needs a cross-origin-isolated page: GitHub Pages cannot send the
headers, so `site/sw.js` adds them (the first visit reloads itself once).

`src/` changes for this port are three guarded lines: `#ifdef __wasm__` around title.c's inline `rep movsl`
and two hooks telling the page which touch controls to show, and `|| defined(__wasm__)` on music.c's two
`__DJGPP__` blocks. The DOS build is unaffected.

## Build

    sh web/build.sh          # zig 0.17 (wasm32-wasi) -> web/site/xmas.wasm; data from docs/xmas.jsdos
    node web/tools/serve.js  # http://localhost:8026/  (?touch=1 shows the phone controls on a desktop)

## Checking the voice

`node web/tools/talklist.js` runs the web build with /talklist: it lists every line the disks and the talk tape
ask for (web/tools/out/TALKLIST.TXT) and times the live voice on all of them. To compare with the real thing, build
`tools/talkdump.c` with DJGPP, run it in DOSBox-X beside SBTALKER.EXE, XMASCAP.DRV and REMOVE.EXE (it writes
TALK.BIN/TALK.IDX into web/tools/out), then run `tools/sbt_check.c` as its header says.

## Differences from the DOS version

- Tape music on "gm", "mt32" or "xg" falls back to the FM chip, as it does on a PC with no MIDI synth.
- The printer is the browser's print window (as on the js-dos site); there is no LPT1.
- Quit and Reset reload the page.
