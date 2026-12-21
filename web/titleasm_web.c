/* The title's five assembly loops (src/titleasm.S), in C for the web build: same arguments,
   same results. */
#include <string.h>

void ta_zoom2(unsigned char *dst, int dpitch, const unsigned char *src, int sw, int sh)
{
    int y, x;
    for (y = 0; y < sh; y++, src += sw) {
        unsigned char *d = dst + (y * 2) * dpitch;
        for (x = 0; x < sw; x++) d[x * 2] = d[x * 2 + 1] = src[x];
        memcpy(d + dpitch, d, (size_t)sw * 2);
    }
}

void ta_points(unsigned char *dst, int pitch, int xmax, int ymax, const int *pts, int n)
{
    for (; n > 0; n--, pts += 3) {
        unsigned x = (unsigned)pts[0], y = (unsigned)pts[1];
        unsigned char *d;
        if (x >= (unsigned)xmax || y >= (unsigned)ymax) continue;
        d = dst + y * pitch + x;
        d[0] = d[1] = d[pitch] = d[pitch + 1] = (unsigned char)pts[2];
    }
}

void ta_points1(unsigned char *dst, int pitch, int xmax, int ymax, const int *pts, int n)
{
    for (; n > 0; n--, pts += 3) {
        unsigned x = (unsigned)pts[0], y = (unsigned)pts[1];
        if (x >= (unsigned)xmax || y >= (unsigned)ymax) continue;
        dst[y * pitch + x] = (unsigned char)pts[2];
    }
}

void ta_stencil(unsigned char *dst, int dpitch, const unsigned char *msk, int mpitch,
                int w, int h, const unsigned char *rowcol)
{
    int y, x;
    for (y = 0; y < h; y++, dst += dpitch, msk += mpitch) {
        unsigned char c = rowcol[y];
        for (x = 0; x < w; x++) if (msk[x]) dst[x] = c;
    }
}
