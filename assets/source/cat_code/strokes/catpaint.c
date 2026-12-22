/* The sleeping cat, painted with brush strokes instead of stored as a picture.
   Each stroke is 32 bits: x 8, y 7, direction 5, length 3, bend 2, brush 2, colour 5.
   Later strokes cover earlier ones.  Whole numbers only, so every machine paints the same cat.
   Colour 31 is bare rug.  The strokes were fitted by fit.c, against the painted cat. */
#include <math.h>
#include <string.h>
#include "catpaint.h"

void cat_paint(unsigned char *b, const unsigned long *st, int n)
{
    static const signed char bend[4] = {0, -4, 4, 9};
    static const unsigned char len[8] = {1, 2, 3, 5, 7, 10, 14, 20};
    int sn[320], i, k, u, v;
    for (i = 0; i < 320; i++) sn[i] = (int)floor(sin(i * 3.14159265358979 / 128) * 1024 + .5);
    memset(b, 31, CAT_W * CAT_H);
    while (n--) {
        unsigned long s = *st++;
        int x = (int)(s & 255) * 1024 + 512, y = (int)(s >> 8 & 127) * 1024 + 512, a = (int)(s >> 15 & 31) * 8;
        int w = (int)(s >> 25 & 3), c = (int)(s >> 27 & 31);
        int lo = w < 2 ? 0 : w == 2 ? -2 : -5, hi = w < 2 ? w : -lo, q = w < 2 ? 9 : w == 2 ? 5 : 27;
        for (k = len[s >> 20 & 7]; k--; ) {
            for (v = lo; v <= hi; v++) for (u = lo; u <= hi; u++) {
                int px = (x >> 10) + u, py = (y >> 10) + v;
                if (u * u + v * v <= q && px >= 0 && px < CAT_W && py >= 0 && py < CAT_H) b[py * CAT_W + px] = (unsigned char)c;
            }
            x += sn[a + 64]; y += sn[a]; a = (a + bend[s >> 23 & 3]) & 255;
        }
    }
}
