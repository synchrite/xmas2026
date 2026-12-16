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

/* The range coder lives in lzma_decode()'s own variables and every bit is decoded in line.  It was
   a structure and a function call per bit, and loading spent most of its time on the calls. */
#define NORM() do { if (range < (1u << 24)) { range <<= 8; code = (code << 8) | (in < end ? *in++ : (err = 1, 0)); } } while (0)
/* decode one bit with probability *(pp): does A when it is 0, B when it is 1 */
#define BIT(pp, A, B) do { Prob *q_ = (pp); unsigned v_ = *q_, bound_ = (range >> NUM_BITS) * v_; \
    if (code < bound_) { range = bound_; *q_ = (Prob)(v_ + (((1 << NUM_BITS) - v_) >> MOVE_BITS)); NORM(); A; } \
    else { range -= bound_; code -= bound_; *q_ = (Prob)(v_ - (v_ >> MOVE_BITS)); NORM(); B; } } while (0)
#define TREE(p, n, out) do { Prob *t_ = (p); unsigned m_ = 1; int i_; \
    for (i_ = (n); i_; i_--) { BIT(t_ + m_, m_ <<= 1, m_ = (m_ << 1) | 1); } (out) = m_ - (1u << (n)); } while (0)
#define TREE_REV(p, n, out) do { Prob *t_ = (p); unsigned m_ = 1, s_ = 0; int i_; \
    for (i_ = 0; i_ < (int)(n); i_++) { BIT(t_ + m_, m_ <<= 1, (m_ = (m_ << 1) | 1, s_ |= 1u << i_)); } (out) = s_; } while (0)
#define LEN(d, out) do { int c_; BIT(&(d)->choice, c_ = 0, c_ = 1); \
    if (c_) BIT(&(d)->choice2, c_ = 1, c_ = 2); \
    if (c_ == 0) TREE((d)->low[ps], 3, out); \
    else if (c_ == 1) { TREE((d)->mid[ps], 3, out); (out) += 8; } \
    else { TREE((d)->high, 8, out); (out) += 16; } } while (0)

typedef struct { Prob choice, choice2, low[16][8], mid[16][8], high[256]; } LenDec;
static void len_init(LenDec *d)
{
    int i, j;
    d->choice = d->choice2 = PROB_INIT;
    for (i = 0; i < 16; i++) for (j = 0; j < 8; j++) d->low[i][j] = d->mid[i][j] = PROB_INIT;
    for (i = 0; i < 256; i++) d->high[i] = PROB_INIT;
}
int lzma_decode(const unsigned char *in, unsigned inlen, unsigned char *out, unsigned outlen, int lc, int lp, int pb)
{
    const unsigned char *end = in + inlen;
    unsigned range = 0xFFFFFFFFu, code = 0;
    int err = 0, b;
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
    for (i = 0; i < 5; i++) code = (code << 8) | (in < end ? *in++ : (err = 1, 0));

    while (pos < outlen) {
        unsigned ps = pos & pbmask, len;
        if (err) break;
        BIT(&is_match[(state << 4) + ps], b = 0, b = 1);
        if (!b) {                               /* a literal */
            unsigned prev = pos ? out[pos - 1] : 0, sym = 1;
            Prob *p = lit + 0x300 * (((pos & lpmask) << lc) + (prev >> (8 - lc)));
            if (state >= 7) {
                unsigned mb = out[pos - rep0 - 1];
                do {
                    unsigned matchbit = (mb >> 7) & 1;
                    mb <<= 1;
                    BIT(&p[((1 + matchbit) << 8) + sym], b = 0, b = 1);
                    sym = (sym << 1) | b;
                    if ((int)matchbit != b) break;
                } while (sym < 0x100);
            }
            while (sym < 0x100) BIT(p + sym, sym <<= 1, sym = (sym << 1) | 1);
            out[pos++] = (unsigned char)sym;
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        BIT(&is_rep[state], b = 0, b = 1);
        if (b) {
            if (!pos) { free(lit); return -2; }
            BIT(&is_rep0[state], b = 0, b = 1);
            if (!b) {
                BIT(&is_rep0long[(state << 4) + ps], b = 0, b = 1);
                if (!b) {
                    state = state < 7 ? 9 : 11;
                    out[pos] = out[pos - rep0 - 1]; pos++;
                    continue;
                }
            } else {
                unsigned d;
                BIT(&is_rep1[state], b = 0, b = 1);
                if (!b) d = rep1;
                else {
                    BIT(&is_rep2[state], b = 0, b = 1);
                    if (!b) d = rep2; else { d = rep3; rep3 = rep2; }
                    rep2 = rep1;
                }
                rep1 = rep0; rep0 = d;
            }
            LEN(&rep_len_d, len);
            state = state < 7 ? 8 : 11;
        } else {
            unsigned slot;
            rep3 = rep2; rep2 = rep1; rep1 = rep0;
            LEN(&len_d, len);
            state = state < 7 ? 7 : 10;
            TREE(pos_slot[len < 3 ? len : 3], 6, slot);
            if (slot < 4) rep0 = slot;
            else {
                unsigned nd = (slot >> 1) - 1, low;
                rep0 = (2 | (slot & 1)) << nd;
                if (slot < 14) { TREE_REV(pos_special + rep0 - slot, nd, low); rep0 += low; }
                else {
                    unsigned r = 0, k;
                    for (k = nd - 4; k; k--) {
                        range >>= 1;
                        if (code >= range) { code -= range; r = (r << 1) | 1; } else r <<= 1;
                        NORM();
                    }
                    TREE_REV(align, 4, low);
                    rep0 += (r << 4) + low;
                }
                if (rep0 == 0xFFFFFFFFu) break;     /* end marker */
            }
            if (rep0 >= pos) { free(lit); return -3; }
        }
        len += 2;
        if (len > outlen - pos) len = outlen - pos;
        {
            unsigned char *d = out + pos;
            const unsigned char *q = d - rep0 - 1;
            pos += len;
            if (rep0 >= 3) for (; len >= 4; len -= 4, d += 4, q += 4) { unsigned w; memcpy(&w, q, 4); memcpy(d, &w, 4); }
            while (len--) *d++ = *q++;
        }
    }
    free(lit);
    return err ? -4 : (int)pos;
}
