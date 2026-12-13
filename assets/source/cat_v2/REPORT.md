# Cat sprite redraw report

Replaced all 39 requested PNGs in `assets/source/room/`: walk 0–7,
carry 0–7, rise 0–3, liedown 0–3, walkfront 0–5, walkback 0–5,
stand, eyesopen and headturn. All are RGBA with hard transparent edges;
transparent pixels have zero RGB. White is confined to the warm ivory chest bib;
muzzles, paws and tail tips are brown. No photograph is painted into carry frames.

The original 39 files are preserved byte-for-byte under
`assets/source/archive/cat_v1/`, with SHA-256 hashes in `sha256.json`.
Their Git blob hashes were also checked against the original tracked files.
Neither `src/` nor `tools/build_assets.py` was changed.

## Registration and artwork

Built-in imagegen produced the master artwork; exact prompts are in `prompts.json`.
`build_frames.py` performs the deterministic registration and animation using
Pillow/numpy. Side-view canvases are 384 × 176; front/back canvases 176 × 176.
All moving and transition frames share ground y=159 (zero-based). Side walking
frames reuse exactly the same torso, head and tail pixels above the lower leg
roots at y=128. Only the lower limbs move. Carry frames reuse each walk frame
with the same head lowered four pixels; there is no photograph. Front/back cycles
each reuse one master with fixed upper body. Standing shares the side master.

Rise uses the curled pose, two crouches made from the side master, then standing.
The upper body translates without changing its size or stripe artwork; the lower
legs fold into the remaining space. Lie-down is the exact reverse of these four
files. The generated transition painting was retained as pose research, but was
not used in the final frames because its markings drifted.

Both curled files use the 488 × 212 reference canvas, the same traced outline,
and the original reference body/tail pixels with a locally repainted face and paws.
Their left body pixels and alpha masks are identical. All frames use one shared
128-entry colour palette, with Floyd–Steinberg dithering, saved as RGBA sources.
The existing asset builder still performs its own DOS palette conversion and
union crop: a standing-height set becomes 82 screen pixels high.

## Limits

The reference is an RGB crop containing rug, so its cutout outline was hand traced;
it is not a pixel-exact alpha extraction. The head turn is deliberately subtle to
retain that outline. Hidden-side markings in the front/back masters are an artistic
interpretation, not a reconstruction provable from one sleeping reference. Crouch
legs use a compact deformation rather than individually repainted bent joints.
The 4-frame uncurl transition is necessarily coarse. No in-game build was run.

Review contact sheet and six animated GIFs are in `build/cat_redraw/`.
The table below measures nonzero alpha (the same bounds also result at alpha>100).
Right/bottom bounds are exclusive; ground is the last occupied row.

## Every delivered frame

| File | Canvas | Alpha bounding box | Cat size | Ground y |
|---|---|---|---|---|
| cat_carry_0.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_1.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_2.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_3.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_4.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_5.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_6.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_carry_7.png | 384 × 176 | (20, 14)–(365, 160) | 345 × 146 | 159 |
| cat_eyesopen.png | 488 × 212 | (0, 5)–(488, 212) | 488 × 207 | 211 |
| cat_headturn.png | 488 × 212 | (0, 5)–(488, 212) | 488 × 207 | 211 |
| cat_liedown_0.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_liedown_1.png | 384 × 176 | (20, 24)–(365, 160) | 345 × 136 | 159 |
| cat_liedown_2.png | 384 × 176 | (20, 50)–(365, 160) | 345 × 110 | 159 |
| cat_liedown_3.png | 384 × 176 | (92, 51)–(342, 160) | 250 × 109 | 159 |
| cat_rise_0.png | 384 × 176 | (92, 51)–(342, 160) | 250 × 109 | 159 |
| cat_rise_1.png | 384 × 176 | (20, 50)–(365, 160) | 345 × 110 | 159 |
| cat_rise_2.png | 384 × 176 | (20, 24)–(365, 160) | 345 × 136 | 159 |
| cat_rise_3.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_stand.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_0.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_1.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_2.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_3.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_4.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_5.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_6.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walk_7.png | 384 × 176 | (20, 10)–(365, 160) | 345 × 150 | 159 |
| cat_walkback_0.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkback_1.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkback_2.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkback_3.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkback_4.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkback_5.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkfront_0.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkfront_1.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkfront_2.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkfront_3.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkfront_4.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
| cat_walkfront_5.png | 176 × 176 | (23, 10)–(153, 160) | 130 × 150 | 159 |
