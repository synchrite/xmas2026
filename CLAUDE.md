# XMAS 2026 — current art handoff

Read `AGENTS.md` for project requirements.

## Use the refined Seattle title landmarks

The owner requested that these assets be used in the title scene. They are
already integrated in commit `67379e8`; keep that integration when making changes.

- Space Needle: `assets/source/title/reference_city/landmark0.png`, indexed
  41×110, pivot (20,110), transparent index 0. Use its corrected shallow saucer,
  narrow waist, separate legs, bright observation windows and red beacon halo.
- Kingdome: `assets/source/title/reference_city/landmark1.png`, indexed 105×34,
  pivot (52,32), transparent index 0. Keep the roof ribs radial, converging on
  the crown, rather than a rectangular grid.
- Ferry: the active art is `draw_ferry()` in `src/title.c`, called by
  `draw_waterfront()`. Keep its bright deck and pilot-house windows with the
  subdued hull. `assets/source/title/dark_landmarks/ferry.png` is a review
  capture, not a separately loaded runtime sprite.

`tools/build_assets.py` packs the Needle and Kingdome as `ti_l0` and `ti_l1`;
`src/title.c` loads and renders them. Use these existing asset slots, not a
second set of landmark sprites. Keep the shared landmark palette within 26
colours and preserve registration and parallax placement. Primary foreground
buildings must remain separated; overlapping buildings belong on secondary layers.

`tools/refine_title_landmarks.py` authors the current Needle/Kingdome PNGs.
The older `tools/title_landmark_art.h` is historical offline geometry, not the
source of the active refined sprites. Review images and notes are in
`assets/source/title/dark_landmarks/`; superseded artwork under
`assets/source/archive/` must not replace the active art.

When changing runtime art, rebuild and check the DOS title, indexed palette,
sprite registration and floppy budget. Publish the rebuilt `docs/xmas.jsdos`
and its cache-busted `docs/index.html` together with the source changes.
The live page uses branch `xmas-program`, directory `/docs`:
https://synchrite.github.io/xmas2026/ . Leave the separate `xmas2026b` preview alone.
