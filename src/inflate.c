/* Minimal raw-deflate decoder (RFC 1951), enough for the asset packer. */
#include <string.h>
#include "inflate.h"

typedef struct {
    const unsigned char *in; unsigned inlen, inpos;
    unsigned char *out; unsigned outlen, outpos;
    unsigned bitbuf, bitcnt;
} State;

typedef struct { short count[16]; short symbol[288]; } Huff;

static int bits(State *s, int need)
{
    unsigned v = s->bitbuf;
    while (s->bitcnt < (unsigned)need) {
        if (s->inpos >= s->inlen) return -1;
        v |= (unsigned)s->in[s->inpos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = v >> need;
    s->bitcnt -= need;
    return (int)(v & ((1u << need) - 1));
}

static int build(Huff *h, const short *length, int n)
{
    short offs[16]; int sym, len, left;
    for (len = 0; len < 16; len++) h->count[len] = 0;
    for (sym = 0; sym < n; sym++) h->count[length[sym]]++;
    if (h->count[0] == n) return 0;
    left = 1;
    for (len = 1; len < 16; len++) { left <<= 1; left -= h->count[len]; if (left < 0) return left; }
    offs[1] = 0;
    for (len = 1; len < 15; len++) offs[len + 1] = offs[len] + h->count[len];
    for (sym = 0; sym < n; sym++) if (length[sym]) h->symbol[offs[length[sym]]++] = sym;
    return left;
}

static int decode(State *s, const Huff *h)
{
    int code = 0, first = 0, index = 0, len, count, b;
    for (len = 1; len < 16; len++) {
        b = bits(s, 1); if (b < 0) return -1;
        code |= b;
        count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    return -1;
}

static const short lbase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const short lext[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const short dbase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const short dext[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static int codes(State *s, const Huff *lc, const Huff *dc)
{
    int sym, len, e; unsigned dist;
    for (;;) {
        sym = decode(s, lc);
        if (sym < 0) return -1;
        if (sym < 256) {
            if (s->outpos >= s->outlen) return -2;
            s->out[s->outpos++] = (unsigned char)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            sym -= 257; if (sym >= 29) return -3;
            e = bits(s, lext[sym]); if (e < 0) return -1;
            len = lbase[sym] + e;
            sym = decode(s, dc); if (sym < 0 || sym >= 30) return -3;
            e = bits(s, dext[sym]); if (e < 0) return -1;
            dist = dbase[sym] + e;
            if (dist > s->outpos || s->outpos + len > s->outlen) return -4;
            while (len--) { s->out[s->outpos] = s->out[s->outpos - dist]; s->outpos++; }
        }
    }
}

static int stored(State *s)
{
    unsigned len;
    s->bitbuf = 0; s->bitcnt = 0;
    if (s->inpos + 4 > s->inlen) return -1;
    len = s->in[s->inpos] | (s->in[s->inpos + 1] << 8);
    s->inpos += 4;
    if (s->inpos + len > s->inlen || s->outpos + len > s->outlen) return -1;
    memcpy(s->out + s->outpos, s->in + s->inpos, len);
    s->inpos += len; s->outpos += len;
    return 0;
}

static int fixed(State *s)
{
    static Huff lc, dc; static int done = 0;
    if (!done) {
        short l[288]; int i;
        for (i = 0; i < 144; i++) l[i] = 8;
        for (; i < 256; i++) l[i] = 9;
        for (; i < 280; i++) l[i] = 7;
        for (; i < 288; i++) l[i] = 8;
        build(&lc, l, 288);
        for (i = 0; i < 30; i++) l[i] = 5;
        build(&dc, l, 30);
        done = 1;
    }
    return codes(s, &lc, &dc);
}

static int dynamic(State *s)
{
    static const short order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    short lengths[320]; Huff lc, dc; int nlen, ndist, ncode, i, sym, len, rep;
    nlen = bits(s, 5) + 257; ndist = bits(s, 5) + 1; ncode = bits(s, 4) + 4;
    if (nlen > 286 || ndist > 30) return -1;
    for (i = 0; i < ncode; i++) lengths[order[i]] = (short)bits(s, 3);
    for (; i < 19; i++) lengths[order[i]] = 0;
    if (build(&lc, lengths, 19) != 0) return -1;
    i = 0;
    while (i < nlen + ndist) {
        sym = decode(s, &lc); if (sym < 0) return -1;
        if (sym < 16) { lengths[i++] = (short)sym; continue; }
        len = 0;
        if (sym == 16) { if (i == 0) return -1; len = lengths[i - 1]; rep = 3 + bits(s, 2); }
        else if (sym == 17) rep = 3 + bits(s, 3);
        else rep = 11 + bits(s, 7);
        if (i + rep > nlen + ndist) return -1;
        while (rep--) lengths[i++] = (short)len;
    }
    if (build(&lc, lengths, nlen) < 0) return -1;
    if (build(&dc, lengths + nlen, ndist) < 0) return -1;
    return codes(s, &lc, &dc);
}

int inflate_raw(const unsigned char *in, unsigned inlen, unsigned char *out, unsigned outlen)
{
    State s; int last, type, err;
    s.in = in; s.inlen = inlen; s.inpos = 0;
    s.out = out; s.outlen = outlen; s.outpos = 0;
    s.bitbuf = 0; s.bitcnt = 0;
    do {
        last = bits(&s, 1); type = bits(&s, 2);
        if (last < 0 || type < 0) return -1;
        if (type == 0) err = stored(&s);
        else if (type == 1) err = fixed(&s);
        else if (type == 2) err = dynamic(&s);
        else err = -1;
        if (err) return err;
    } while (!last);
    return (int)s.outpos;
}
