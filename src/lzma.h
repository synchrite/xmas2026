#ifndef LZMA_H
#define LZMA_H
/* Raw LZMA1 stream decoder; returns bytes written or negative on error. */
int lzma_decode(const unsigned char *in, unsigned inlen, unsigned char *out, unsigned outlen, int lc, int lp, int pb);
#endif
