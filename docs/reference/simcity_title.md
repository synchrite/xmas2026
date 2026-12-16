# The SimCity (SNES) title screen, measured

Captured from the owner's own ROM on 15 Dec 2026 with Mesen 2.1.1, read off the
emulator's own output rather than guessed. 58 colours on screen. This is reference
for the title screen's city, not something to copy pixel for pixel.

## What it is

A night skyline over water, scrolling sideways, with the logo above it. Our title
screen was already this shape; these are the numbers behind it.

## The sky is not black

It is a dark teal: #002121 and #002929 in roughly equal measure, with #003131 at the
edges. Ours is pure black, which is the single biggest difference between the two.

## Measured by band

| band | dominant colours |
| --- | --- |
| upper sky | `#002929` 44%, `#002121` 40%, `#003131` 2% |
| skyline | `#002139` 18%, black 12%, `#003131` 11%, `#000042` 9%, `#000852` 7%, `#084A73` 6% |
| waterfront | `#00007B` 15%, `#0052C6` 10%, `#000039` 8%, `#216BAD` 8%, `#084A73` 6% |
| logo | `#0000FF`, `#AD0000`, `#FFFFFF`, `#FFD684` |

Lit windows are 8.9% of the skyline band -- far denser than ours.
Window colours are white `#FFFFFF` and a warm cream `#FFD684`.

## The full 58

- `#000000`  15.05%
- `#002139`   8.17%
- `#002929`   6.85%
- `#002121`   6.68%
- `#003131`   4.65%
- `#000042`   3.67%
- `#0000FF`   3.65%
- `#084A73`   3.51%
- `#000852`   3.10%
- `#00007B`   3.05%
- `#FFFFFF`   3.02%
- `#AD0000`   2.90%
- `#000039`   2.65%
- `#FFD684`   2.39%
- `#001818`   2.26%
- `#216BAD`   2.11%
- `#DEADE7`   1.90%
- `#0052C6`   1.89%
- `#8C0000`   1.72%
- `#E7F7FF`   1.69%
- `#EF8C00`   1.61%
- `#0000B5`   1.59%
- `#000052`   1.57%
- `#A5CEE7`   1.53%
- `#BDBDBD`   1.46%
- `#8C8C8C`   0.98%
- `#003939`   0.92%
- `#00297B`   0.90%
- `#B55A21`   0.72%
- `#F7B542`   0.72%
- `#E7E7E7`   0.66%
- `#007BFF`   0.61%
- `#AD7BBD`   0.59%
- `#008CA5`   0.55%
- `#004242`   0.53%
- `#0000A5`   0.50%
- `#8C8C00`   0.44%
- `#6BADF7`   0.41%
- `#18F7FF`   0.38%
- `#630000`   0.37%
- `#0073B5`   0.34%
- `#FFFF00`   0.32%
- `#390000`   0.26%
- `#004A4A`   0.23%
- `#73A5AD`   0.16%
- `#004AB5`   0.16%
- `#9CB5BD`   0.12%
- `#001852`   0.12%
- `#005A5A`   0.11%
- `#005252`   0.06%
- `#7B0029`   0.05%
- `#A5318C`   0.04%
- `#FF9442`   0.03%
- `#00427B`   0.02%
- `#ADADAD`   0.01%
- `#B51852`   0.01%
- `#FF5273`   0.00%
- `#9C9C9C`   0.00%

## What we matched, and what we measured afterwards

| | Sim City | ours before | ours now |
| --- | --- | --- | --- |
| sky | `#002929` / `#002121` | black | `#002929` |
| lit windows | 8.9% of the skyline | 2.7% | 8.4% |
| towers | blue, `#002139`..`#216BAD` | neutral grey | blue, same span |
| bay | `#000039`..`#216BAD` | very dark navy | same span |

Two things worth remembering from doing it.

The window density would not move by thinning the skips, because the grid itself was the
limit: at four and five pixels apart there were too few slots to light, whatever proportion
of them we lit. Three pixels apart got it from 2.7% to 8.4% in one change.

And the bay went flat the first time, because the whole ramp was pushed bright. The real
waterfront has `#000039` underneath its `#0052C6`; that contrast is what the ripples are
made of, and a ramp that starts bright has none of it.

The logo and the Maxis and Nintendo marks are deliberately not reproduced. What is taken here
is colour and density -- the things that make a night skyline read as one.
