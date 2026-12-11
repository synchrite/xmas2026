#ifndef INFLATE_H
#define INFLATE_H
/* Returns bytes written, or negative on error. */
int inflate_raw(const unsigned char *in, unsigned inlen, unsigned char *out, unsigned outlen);
#endif
