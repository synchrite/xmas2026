/* Modules are stored reshaped so the packer does better on them (about 13 % on the SNES
 * conversions): tools/xm/modpack.py lays the pattern data out by column (all rows of one
 * channel's first byte, then its second ...) and stores each sample as differences, and marks
 * the file by setting the top bit of the first byte of its type tag (byte 1080).  mod_unpack() puts a marked module back, in place,
 * once; an unmarked one is left alone.  Costs a pattern-sized buffer for a moment at load. */
#ifndef MODPACK_H
#define MODPACK_H
#include <stdlib.h>
#include <string.h>

static void mod_unpack(unsigned char *d, long len)
{
    int nch, npat = 0, i;
    long po = 1084, so, psz, off, r;
    unsigned char *tmp;
    if (!d || len < 1084 || !(d[1080] & 0x80)) return;
    d[1080] &= 0x7F;                                /* the mark comes off first: the tag reads normally below */
    nch = !memcmp(d + 1080, "M.K.", 4) || !memcmp(d + 1080, "M!K!", 4) || !memcmp(d + 1080, "FLT4", 4) || !memcmp(d + 1080, "4CHN", 4) ? 4 :
          !memcmp(d + 1081, "CHN", 3) && d[1080] >= '1' && d[1080] <= '9' ? d[1080] - '0' :
          !memcmp(d + 1082, "CH", 2) && d[1080] >= '1' && d[1080] <= '3' && d[1081] >= '0' && d[1081] <= '9'
              ? (d[1080] - '0') * 10 + (d[1081] - '0') : 0;
    if (!nch) { d[1080] |= 0x80; return; }
    for (i = 0; i < 128; i++) if (d[952 + i] > npat) npat = d[952 + i];
    psz = (long)(npat + 1) * 64 * nch * 4;
    so = po + psz;
    if (so > len || (tmp = (unsigned char *)malloc(psz)) == NULL) { d[1080] |= 0x80; return; }
    memcpy(tmp, d + po, psz);                       /* stored [channel][byte][row]; wanted [row][channel][byte] */
    {
        long rows = (long)(npat + 1) * 64;
        int c, b;
        for (c = 0; c < nch; c++)
            for (b = 0; b < 4; b++) {
                const unsigned char *src = tmp + ((long)c * 4 + b) * rows;
                unsigned char *dst = d + po + c * 4 + b;
                for (r = 0; r < rows; r++) dst[r * nch * 4] = src[r];
            }
    }
    free(tmp);
    off = so;
    for (i = 0; i < 31; i++) {                       /* samples: running sum of the differences */
        long n = (((long)d[20 + i * 30 + 22] << 8) | d[20 + i * 30 + 23]) * 2, k;
        unsigned char acc = 0;
        if (off + n > len) n = len > off ? len - off : 0;
        for (k = 0; k < n; k++) { acc = (unsigned char)(acc + d[off + k]); d[off + k] = acc; }
        off += n;
    }
}
#endif
