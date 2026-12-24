/* A Standard MIDI File from the folder, made ready for midiplay.c: that player takes one track
 * (format 0) and trusts what it is given, so a file is checked here from end to end and its tracks
 * are merged into one, every event with its own status byte.  smf_flatten() returns the new file
 * (malloc) and its length in seconds, or NULL for anything that is not a sound MIDI file. */
#include <stdlib.h>
#include <string.h>
#include "xmas.h"
#define MAXTRK 48
typedef struct { const unsigned char *p, *e; unsigned long at; int run, done; } Trk;
static unsigned long be(const unsigned char *p, int n) { unsigned long v = 0; while (n--) v = (v << 8) | *p++; return v; }
static int vl(Trk *t, unsigned long *v)
{
    int i; *v = 0;
    for (i = 0; i < 4; i++) { if (t->p >= t->e) return 0; *v = (*v << 7) | (*t->p & 0x7F); if (!(*t->p++ & 0x80)) return 1; }
    return 0;
}
static unsigned char *put_vl(unsigned char *o, unsigned long v)
{
    int s;
    for (s = 21; s > 0; s -= 7) if (v >> s) *o++ = (unsigned char)(((v >> s) & 0x7F) | 0x80);
    *o++ = (unsigned char)(v & 0x7F);
    return o;
}
static void next_delta(Trk *t) { unsigned long d; if (t->p >= t->e || !vl(t, &d)) t->done = 1; else t->at += d; }
unsigned char *smf_flatten(const unsigned char *d, unsigned n, unsigned *out_len, double *secs)
{
    static Trk tk[MAXTRK];
    unsigned char *out, *o;
    unsigned long hl, now = 0, tempo = 500000, ppq;
    unsigned pos;
    int nt = 0, i;
    double s = 0;
    unsigned long clock = 0;            /* where the seconds have been counted to: every event, kept or dropped */
    if (n < 22 || memcmp(d, "MThd", 4) || (hl = be(d + 4, 4)) < 6 || hl > 64 || be(d + 8, 2) > 1) return NULL;
    ppq = be(d + 12, 2);
    if (!ppq || (ppq & 0x8000)) return NULL;
    for (pos = 8 + hl; pos + 8 <= n && nt < MAXTRK; ) {
        unsigned long tl = be(d + pos + 4, 4);
        if (tl > n - pos - 8) return NULL;
        if (!memcmp(d + pos, "MTrk", 4)) {
            tk[nt].p = d + pos + 8; tk[nt].e = tk[nt].p + tl; tk[nt].at = 0; tk[nt].run = 0; tk[nt].done = 0;
            next_delta(&tk[nt]); nt++;
        }
        pos += 8 + tl;
    }
    if (!nt || (out = malloc(n * 2 + 64)) == NULL) return NULL;
    memcpy(out, "MThd\0\0\0\6\0\0\0\1", 12); out[12] = (unsigned char)(ppq >> 8); out[13] = (unsigned char)ppq;
    memcpy(out + 14, "MTrk", 4); o = out + 22;
    for (;;) {
        Trk *t = NULL;
        unsigned long len;
        int st;
        for (i = 0; i < nt; i++) if (!tk[i].done && (!t || tk[i].at < t->at)) t = &tk[i];
        if (!t) break;
        s += (double)(t->at - clock) * tempo / ppq / 1e6; clock = t->at;
        st = *t->p;
        if (st & 0x80) t->p++; else st = t->run;
        if (st == 0xFF) {
            int type;
            if (t->p >= t->e) goto bad;
            type = *t->p++;
            if (!vl(t, &len) || len > (unsigned long)(t->e - t->p)) goto bad;
            if (type == 0x2F) { t->done = 1; continue; }
            if (type == 0x51 && len == 3) {
                tempo = be(t->p, 3);
                o = put_vl(o, t->at - now); now = t->at;
                *o++ = 0xFF; *o++ = 0x51; *o++ = 3; memcpy(o, t->p, 3); o += 3;
            }
            t->p += len;
        } else if (st == 0xF0 || st == 0xF7) {
            if (!vl(t, &len) || len > (unsigned long)(t->e - t->p)) goto bad;
            o = put_vl(o, t->at - now); now = t->at;
            *o++ = (unsigned char)st; o = put_vl(o, len); memcpy(o, t->p, len); o += len;
            t->p += len;
        } else if (st >= 0x80 && st < 0xF0) {
            int k = ((st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0) ? 1 : 2;
            if (t->e - t->p < k || (t->p[0] & 0x80) || (t->p[k - 1] & 0x80)) goto bad;
            t->run = st;
            o = put_vl(o, t->at - now); now = t->at;
            *o++ = (unsigned char)st; *o++ = t->p[0]; if (k == 2) *o++ = t->p[1];
            t->p += k;
        } else goto bad;
        next_delta(t);
    }
    *o++ = 0; *o++ = 0xFF; *o++ = 0x2F; *o++ = 0;
    i = (int)(o - out) - 22;
    out[18] = (unsigned char)(i >> 24); out[19] = (unsigned char)(i >> 16); out[20] = (unsigned char)(i >> 8); out[21] = (unsigned char)i;
    *out_len = (unsigned)(o - out); *secs = s;
    return out;
bad:
    free(out);
    return NULL;
}
