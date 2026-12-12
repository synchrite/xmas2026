# Performance investigation (2026-12-11)

## Verified results

- Actual source archive TV rectangle is 122x113 (13,786 pixels). A full plasma redraw formerly used up to 41,358 trig calls. The recurrence variant uses 463 (89x fewer); 8/2,081,686 test pixels differed by a palette index. Max wave error 8.3e-6. This is a math test, not target FPS.
- Fallback game terrain height now evaluated once per column, 244 rather than 27,572 trig calls. Sprite data and map remain unchanged.
- Native MSVC x64 bench (20,000 static 90x120 overlays): previous transform 5.107 s, direct blit 0.055 s. Identical framebuffer checksum 3492411037. This is a desktop microbenchmark, not a Pentium speed claim.
- DAC uploads only changed 6-bit RGB entries; 24 contiguous entries need 73 writes instead of 769. Actual savings depend on scene and fade.
- Banked VESA test: full screen with 4 KiB granularity and 64 KiB window: 118 BIOS switches before, 8 now. 16 KiB granularity: 30 to 8; 64 KiB: 8 to 8. Simulated byte coverage exact. Linear full-width transfers now run as one copy.
- Room/gfx passed MSVC syntax check. DJGPP executable and cc1 failed to start on this machine (illegal system DLL relocation), so DOS binary and emulator-level A/B have NOT been built or verified.

## Reproducible test sequence

Build baseline and candidate using DJGPP (same flags), copy their executable and matching DAT to separate DOS folders. In DOSBox-X choose fixed Pentium cycles and identical SVGA/SB settings, e.g. 30k, 60k, 100k, 200k cycles, then run candidate `XMAS /demo /perf`. It exits after 105 sec. Repeat each run with sound on/off, LFB and banked VESA if possible. Record `PERF.CSV`. For real hardware use hard disk so trace writes do not distort floppy speed. Run once without logs to check profiling overhead. `/perf` currently records each frame to a buffered file and is not suitable for normal distribution runs.

Columns: elapsed time, raw interframe time, update, audio, compose, palette math, sync, presentation incl. DAC, dirty rectangle count, submitted pixel count, LFB flag. For each scene compare median, p95, p99 and worst frame, plus >33 and >50ms frame counts. Investigate audio underruns separately (current audio code skips late blocks).

## Further targets (not changed yet)

- Dirty rects: avoid invalidating the full window 30 times/sec when snow only occupies sparse points; compare 16x16 tiles or per-band merging, preserving background restoration. Too many tiny rectangles can be worse than a few large ones in banked VESA. Profile pixel-area and count together.
- Palette effects: update only changed groups, maintain 6-bit DAC cache, avoid waiting for retrace if nothing changed. Do not disable synchronization blindly; check snow/tearing/real monitor behavior. Vsync can delay audio refill.
- Fire: private PRNG and cached seed profile already in candidate; test smaller 2x2 heat field, flame quality and CPU work. Keep log overlay and embers palette-driven.
- Animated rotations: tightly bound rotated corners and use incremental fixed-point, but verify clip edges, pivots and mirrored sprites before replacing current renderer.
- Foreground overlays: avoid simulating hidden room effects while PC/game covers them, but maintain wall clock and reset dirty state on close. Current cover tests only cover selected rectangles, so do not disable without checking visible room borders.
- Speech/music: benchmark all tapes separately with existing `/musbench`; audio underruns on a slow target are a separate hard requirement. Use actual measurements to decide sample rate/voice count before reducing fidelity.
- Window close-up: archive is not currently loaded or rendered by main.c. Keep separate palette, replace smoke/lights/snow frames with tiny generated particles and palette cycles, avoid full-screen redraw. Base plate remains the dominant disk cost.
