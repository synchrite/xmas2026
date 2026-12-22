# The sleeping cat, drawn by code

`strokes/` is the current version: she is a list of brush strokes, 4 bytes each, painted by `catpaint.c`.
- `cat_800.st`, `cat_1100.st`, `cat_1500.st`: the stroke lists (raw little-endian 32-bit words; layout in `catpaint.c`).
- `fit.c`: finds the strokes by trial against the painted cat. `prep.py` writes its `t.txt` from a cut-out of
  the cat (`target.txt` is a copy of it); `fit COUNT MILLIONS OUT` writes `OUT` (pixels) and `OUT.st`.
- `show.py`: comparison sheet. Both Python files expect the cut-out and rug crop in `../codex/`.
- Colours are 0-29 in the order listed at the top of `target.txt`; 31 is bare rug.

`shapes_round4/` is the earlier version built from hand-placed shapes (Codex, then edited by hand).
Neither is in the game: it still uses the painted cat.

`walk_test/`: her side walk as one 1,000-stroke body (`a1000.st`) with 200 strokes painted over it for each of the
other seven steps (`b1.st`-`b7.st`): 8.8 KB packed against 31.5 KB for the eight pictures. A trial only; in some
steps a raised hind leg does not quite join her hip (the join is a straight line at row 47), and her tail and head keep still.
`fit.c` takes the size with -DW= -DH=, then: COUNT MILLIONS OUT TARGET.txt [BASE pixels].

`gait/` replaces the walk above, whose eight painted steps are not a real gait (owner, 21 December 2026): do not copy them.
`gait.py` is the skeleton: footfall order, ground contact, joint angles, spine. `dress.py` puts her coat on it (body, head
tail and leg fur from walking frame 0, wrapped on the bones). `check.py` measures paw slip and feet on the floor. `movie.py` makes `gaits.gif`.
One walk cycle covers 71.9 px and one gallop cycle 274.1 px; the program must move her by exactly that or the paws slide.
Fourth version: `carry()` in `dress.py` turns the haunch with the thigh (far forward in the gallop) and tilts the pelvis; `skin()` closes small tears; legs in front of legs get a dark edge. Earlier attempts are in `gait/v1/` to `gait/v3/`.
`poses.py` adds still poses on the same skeleton (standing, sphinx, the waking stretch: what catgait.c's `STILLS[]` blends); `views.py`
moves the head-on and tail-on paintings by region for those walks. dress.py now takes a held pose's tail angles and flattens a belly on the floor.
