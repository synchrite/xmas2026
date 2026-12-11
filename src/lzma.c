/* Small LZMA1 decoder for raw streams (no header), written from the LZMA
 * specification (range coder, literal/match/rep coding, distance slots).
 * Parameters lc/lp/pb and the dictionary are passed in; output size is known. */
#include <stdlib.h>
#include <string.h>
#include "lzma.h"

typedef unsigned short Prob;
#define PROB_INIT 1024
#define NUM_BITS 11
#define MOVE_BITS 5

typedef struct { const unsigned char *in; unsigned pos, len; unsigned range, code; int err; } RC;

static unsigned rc_byte(RC *rc) { if (rc->pos >= rc->len) { rc->err = 1; return 0; } return rc->in[rc->pos++]; }
static void rc_init(RC *rc)
{
    int i;
    rc->range = 0xFFFFFFFFu; rc->code = 0;
    rc_byte(rc);
    for (i = 0; i < 4; i++) rc->code = (rc->code << 8) | rc_byte(rc);
}
static void rc_norm(RC *rc) { if (rc->range < (1u << 24)) { rc->range <<= 8; rc->code = (rc->code << 8) | rc_byte(rc); } }
static int rc_bit(RC *rc, Prob *p)
{
    unsigned bound = (rc->range >> NUM_BITS) * *p;
    int b;
    if (rc->code < bound) { *p += ((1 << NUM_BITS) - *p) >> MOVE_BITS; rc->range = bound; b = 0; }
    else { *p -= *p >> MOVE_BITS; rc->code -= bound; rc->range -= bound; b = 1; }
    rc_norm(rc);
    return b;
}
static unsigned rc_direct(RC *rc, int n)
{
    unsigned r = 0;
    while (n--) {
        rc->range >>= 1;
        rc->code -= rc->range;
        { unsigned t = 0u - (rc->code >> 31); rc->code += rc->range & t; r = (r << 1) + (t + 1); }
        rc_norm(rc);
    }
    return r;
}
static unsigned bittree(RC *rc, Prob *p, int n)
{
    unsigned m = 1; int i;
    for (i = 0; i < n; i++) m = (m << 1) + rc_bit(rc, &p[m]);
    return m - (1u << n);
}
static unsigned bittree_rev(RC *rc, Prob *p, int n)
{
    unsigned m = 1, sym = 0; int i;
    for (i = 0; i < n; i++) { unsigned b = rc_bit(rc, &p[m]); m = (m << 1) + b; sym |= b << i; }
    return sym;
}

typedef struct { Prob choice, choice2, low[16][8], mid[16][8], high[256]; } LenDec;
static void len_init(LenDec *d)
{
    int i, j;
    d->choice = d->choice2 = PROB_INIT;
    for (i = 0; i < 16; i++) for (j = 0; j < 8; j++) d->low[i][j] = d->mid[i][j] = PROB_INIT;
    for (i = 0; i < 256; i++) d->high[i] = PROB_INIT;
}
static unsigned len_dec(RC *rc, LenDec *d, unsigned pos)
{
    if (!rc_bit(rc, &d->choice)) return bittree(rc, d->low[pos], 3);
    if (!rc_bit(rc, &d->choice2)) return 8 + bittree(rc, d->mid[pos], 3);
    return 16 + bittree(rc, d->high, 8);
}

int lzma_decode(const unsigned char *in, unsigned inlen, unsigned char *out, unsigned outlen, int lc, int lp, int pb)
{
    RC rc;
    Prob *lit;
    Prob is_match[12 << 4], is_rep[12], is_rep0[12], is_rep1[12], is_rep2[12], is_rep0long[12 << 4];
    Prob pos_slot[4][64], pos_special[115], align[16];
    LenDec len_d, rep_len_d;
    unsigned rep0 = 0, rep1 = 0, rep2 = 0, rep3 = 0, state = 0, pos = 0;
    unsigned lit_n = 0x300u << (lc + lp), i;
    unsigned pbmask = (1u << pb) - 1, lpmask = (1u << lp) - 1;

    lit = malloc(lit_n * sizeof(Prob));
    if (!lit) return -1;
    for (i = 0; i < lit_n; i++) lit[i] = PROB_INIT;
    for (i = 0; i < (12u << 4); i++) is_match[i] = is_rep0long[i] = PROB_INIT;
    for (i = 0; i < 12; i++) is_rep[i] = is_rep0[i] = is_rep1[i] = is_rep2[i] = PROB_INIT;
    for (i = 0; i < 4 * 64; i++) ((Prob *)pos_slot)[i] = PROB_INIT;
    for (i = 0; i < 115; i++) pos_special[i] = PROB_INIT;
    for (i = 0; i < 16; i++) align[i] = PROB_INIT;
    len_init(&len_d); len_init(&rep_len_d);
    rc.in = in; rc.pos = 0; rc.len = inlen; rc.err = 0;
    rc_init(&rc);

    while (pos < outlen) {
        unsigned ps = pos & pbmask;
        if (rc.err) break;
        if (!rc_bit(&rc, &is_match[(state << 4) + ps])) {
            /* literal */
            unsigned prev = pos ? out[pos - 1] : 0;
            Prob *p = lit + 0x300 * (((pos & lpmask) << lc) + (prev >> (8 - lc)));
            unsigned sym = 1;
            if (state >= 7) {
                unsigned mb = out[pos - rep0 - 1];
                do {
                    unsigned matchbit = (mb >> 7) & 1, b;
                    mb <<= 1;
                    b = rc_bit(&rc, &p[((1 + matchbit) << 8) + sym]);
                    sym = (sym << 1) | b;
                    if (matchbit != b) break;
                } while (sym < 0x100);
            }
            while (sym < 0x100) sym = (sym << 1) | rc_bit(&rc, &p[sym]);
            out[pos++] = (unsigned char)sym;
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        {
            unsigned len;
            if (rc_bit(&rc, &is_rep[state])) {
                if (!pos) { free(lit); return -2; }
                if (!rc_bit(&rc, &is_rep0[state])) {
                    if (!rc_bit(&rc, &is_rep0long[(state << 4) + ps])) {
                        state = state < 7 ? 9 : 11;
                        out[pos] = out[pos - rep0 - 1]; pos++;
                        continue;
                    }
                } else {
                    unsigned d;
                    if (!rc_bit(&rc, &is_rep1[state])) d = rep1;
                    else {
                        if (!rc_bit(&rc, &is_rep2[state])) d = rep2;
                        else { d = rep3; rep3 = rep2; }
                        rep2 = rep1;
                    }
                    rep1 = rep0; rep0 = d;
                }
                len = len_dec(&rc, &rep_len_d, ps);
                state = state < 7 ? 8 : 11;
            } else {
                unsigned slot, lenstate;
                rep3 = rep2; rep2 = rep1; rep1 = rep0;
                len = len_dec(&rc, &len_d, ps);
                state = state < 7 ? 7 : 10;
                lenstate = len < 3 ? len : 3;
                slot = bittree(&rc, pos_slot[lenstate], 6);
                if (slot < 4) rep0 = slot;
                else {
                    unsigned nd = (slot >> 1) - 1;
                    rep0 = (2 | (slot & 1)) << nd;
                    if (slot < 14) rep0 += bittree_rev(&rc, pos_special + rep0 - slot, nd);
                    else {
                        rep0 += rc_direct(&rc, nd - 4) << 4;
                        rep0 += bittree_rev(&rc, align, 4);
                    }
                    if (rep0 == 0xFFFFFFFFu) break;     /* end marker */
                }
                if (rep0 >= pos) { free(lit); return -3; }
            }
            len += 2;
            while (len-- && pos < outlen) { out[pos] = out[pos - rep0 - 1]; pos++; }
        }
    }
    free(lit);
    return rc.err ? -4 : (int)pos;
}
