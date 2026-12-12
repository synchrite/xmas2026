# Wall polaroids — 2026-12-12

Santa Mario (`assets/source/room/photo_a.png`) and Peach Claus (`photo_b.png`)
are identical to the supplied 128x128 RGBA originals. No source art was changed.
The existing converter produces individual 44x47 and 44x49 sprites, respectively,
with centered pivots (22,23) and (22,24), upright orientation, palette indices
112–255 and transparent index 0. They use the same shared palette and centered
wall placement as the existing 40x50 kitten sprite.

Both start in regular wall slots. A three-picture spare queue retains the kitten
and the displaced cards, and returns each carried picture to the back on a cat
swap. Missing optional images leave the original cards in place.

Validation: asset dimensions/pivots/hotspots validated by the normal build;
DOS executable, floppy image and web bundle rebuilt. Scripted DOSBox checks
cover initial hanging, falling and rehanging both polaroids.
