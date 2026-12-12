# XMAS 2026: demoscene asset budget

## Current measured archive sizes

| Asset | Compressed bytes |
|---|---:|
| Living room | 265123 |
| Cassette rack | 128753 |
| Cassette deck | 88172 |
| Window plate | 293542 |
| Window clouds (4 frames) | 20991 |
| Window smoke (4 frames) | 3981 |
| Window lights (5 frames) | 2863 |

Floppy free: 30,720 bytes. Window archive: 335,604 bytes. The scene plate is 87.5% of the window archive; optimizing effects alone cannot make it fit.

## Rendering strategy

- Preserve the single approved room plate. Keep dedicated palette ranges for fire (32 entries), embers (16), tree bulbs (24), TV (16), hearth and star light. Existing `room.c` already uses these ranges. Avoid globally recoloring unrelated areas.
- Keep snow as point particles and use fixed-point wind, two depths and 1/2-pixel shapes. No snow atlas needed. Clip to the physical window mask. Reuse a 256-entry sine table if profiling identifies trig as a bottleneck.
- Fire: existing 5-bit heat field and color ramp is the right design. This pass caches the flame seed profile and substitutes a private xorshift PRNG for per-cell libc calls. Next, profile a half-resolution heat field expanded via a 2x2 lookup, compared to the current visual output.
- Smoke: use a small shared 16x16 or 24x24 stippled puff mask with 4 density levels, drifting upwards in 6-10 instances. No baked animation frames. Use window-specific muted blue ramp and clipped opaque stipple rather than full alpha blending.
- Village lights: define several tiny position groups and retag the already painted lit pixels with 4 dedicated palette entries. Cycle brightness independently at 2-5 Hz. Never repaint buildings or animate entire rectangular crops.
- Clouds: first test a single reusable silhouette/coverage mask or two horizontally wrapping tile strips. Shift gently with integer coordinates; reveal a clean sky underneath. Avoid moving large rectangular sprites that cover the moon or trees.
- Frame/wood: use a narrow repeatable texture plus fixed corner and brass sprites where appropriate. Keep irregular unique details baked into the plate. Nine-slice edges are ideal for UI and repeatable frame shapes, not for the whole landscape.
- Scarf, skier and sleigh: retain small hand-authored silhouette/shape overlays. Crop to visible bounds; share mirrored or shifted frames only where they look correct. Use path motion for translation instead of storing it in frames.
- Backgrounds: compare undithered, selectively dithered, and smaller source plates using the same palette. The current room shows pervasive fine-grained dither noise. Smooth low-detail walls/carpet only; preserve tree ornaments, lettering, metal and snow boundaries. Do not replace the approved originals.

## Next milestones

1. Implement a separate close-up scene with a clean plate, dedicated palette, minimal transparent overlays and dirty rect restoration. Current checkout has WINDOW.DAT and a loader, but main.c only loads PC.DAT and there is no close-up renderer yet. Packaging now includes the archive in the browser bundle; this does not activate the scene.
2. Benchmark sparse overlays and palette-only changes on a Pentium target (DOSBox fixed cycles plus real hardware when available). Track 95th-percentile frame time, bytes restored/copied per frame, and archive size. Measure with sound enabled.
3. Target a single-floppy edition and a full web/HDD edition. For one floppy, the window plate will require major size reductions or a deliberate tradeoff with another archive; do not silently omit interactive features.

Lossless horizontal/vertical differencing and transposed traversal tested on the existing archives saved just 263 bytes on XMAS.DAT in aggregate; not worth a format change.
