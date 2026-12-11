/* Vintage formant speech synthesizer (cascade of three resonators driven by
 * a glottal pulse train or noise), rendered to 8-bit-sounding PCM. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

typedef struct {
    const char *name;
    short f1, f2, f3;      /* formants Hz */
    short ms;              /* duration */
    unsigned char voiced;  /* 0..10 voicing amplitude */
    unsigned char fric;    /* 0..10 noise amplitude */
    short ff;              /* frication centre Hz */
    unsigned char kind;    /* 0 vowel/approx, 1 stop, 2 diphthong (glide to next table entry) */
} Ph;

static const Ph ph[] = {
    {"IY", 270, 2290, 3010, 130, 10, 0, 0, 0}, {"IH", 390, 1990, 2550, 90, 10, 0, 0, 0},
    {"EH", 530, 1840, 2480, 110, 10, 0, 0, 0}, {"AE", 660, 1720, 2410, 140, 10, 0, 0, 0},
    {"AA", 730, 1090, 2440, 150, 10, 0, 0, 0}, {"AO", 570, 840, 2410, 150, 10, 0, 0, 0},
    {"UH", 440, 1020, 2240, 100, 10, 0, 0, 0}, {"UW", 300, 870, 2240, 140, 10, 0, 0, 0},
    {"AH", 640, 1190, 2390, 90, 10, 0, 0, 0}, {"ER", 490, 1350, 1690, 140, 10, 0, 0, 0},
    {"EY", 480, 1900, 2500, 170, 10, 0, 0, 2}, {"OW", 550, 900, 2400, 170, 10, 0, 0, 2},
    {"OY", 570, 840, 2410, 200, 10, 0, 0, 2}, {"AY", 730, 1090, 2440, 200, 10, 0, 0, 2},
    {"M", 480, 1270, 2130, 80, 6, 0, 0, 0}, {"N", 480, 1340, 2470, 70, 6, 0, 0, 0},
    {"NG", 480, 2000, 2900, 80, 6, 0, 0, 0}, {"L", 360, 1300, 3000, 70, 8, 0, 0, 0},
    {"R", 420, 1300, 1600, 70, 8, 0, 0, 0}, {"W", 300, 610, 2200, 60, 8, 0, 0, 0},
    {"Y", 260, 2070, 3020, 60, 8, 0, 0, 0}, {"HH", 500, 1500, 2500, 60, 0, 5, 1500, 0},
    {"S", 320, 1400, 2700, 110, 0, 8, 5500, 0}, {"Z", 320, 1400, 2700, 90, 5, 6, 5000, 0},
    {"SH", 320, 1700, 2400, 120, 0, 8, 2800, 0}, {"F", 320, 1100, 2100, 100, 0, 5, 7000, 0},
    {"V", 320, 1100, 2100, 70, 6, 3, 6000, 0}, {"TH", 320, 1400, 2600, 100, 0, 4, 6500, 0},
    {"DH", 320, 1400, 2600, 60, 6, 3, 5500, 0}, {"P", 400, 1100, 2150, 90, 0, 6, 1000, 1},
    {"B", 400, 1100, 2150, 70, 4, 3, 1000, 1}, {"T", 400, 1600, 2600, 90, 0, 7, 4500, 1},
    {"D", 400, 1600, 2600, 70, 4, 4, 4000, 1}, {"K", 300, 1990, 2850, 90, 0, 7, 2200, 1},
    {"G", 300, 1990, 2850, 70, 4, 4, 2000, 1}, {"CH", 350, 1800, 2500, 130, 0, 8, 3000, 1},
    {"JH", 350, 1800, 2500, 110, 4, 6, 2800, 1},
};
#define NPH (int)(sizeof ph / sizeof ph[0])
/* diphthong end targets: EY->IY, OW->UW, OY->IY, AY->IY */
static const Ph *dip_end(const char *n)
{
    return &ph[(!strcmp(n, "OW")) ? 7 : 0];
}

static const Ph *lookup(const char *tok, int len)
{
    int i;
    for (i = 0; i < NPH; i++)
        if ((int)strlen(ph[i].name) == len && !strncmp(ph[i].name, tok, len)) return &ph[i];
    return NULL;
}

typedef struct { float a, b, c, y1, y2; } Reso;
static void reso_set(Reso *r, float f, float bw, float fs)
{
    float rr = expf(-3.14159f * bw / fs);
    r->c = -rr * rr;
    r->b = 2 * rr * cosf(6.2832f * f / fs);
    r->a = 1 - r->b - r->c;
}
static float reso(Reso *r, float x)
{
    float y = r->a * x + r->b * r->y1 + r->c * r->y2;
    r->y2 = r->y1; r->y1 = y;
    return y;
}

int speech_say(const char *text, short **out, int rate)
{
    const Ph *seq[96];
    int gap[96];
    int n = 0, total = 0, i, pos = 0, s;
    const char *p = text;
    short *buf;
    Reso r1, r2, r3, rf;
    float f1 = 500, f2 = 1500, f3 = 2500, glot = 0, hold = 0, lpn = 0;
    unsigned seed = 777;
    int hold_n = 0;

    memset(&r1, 0, sizeof r1); memset(&r2, 0, sizeof r2); memset(&r3, 0, sizeof r3); memset(&rf, 0, sizeof rf);
    while (*p && n < 96) {
        int len = 0;
        while (*p == ' ') p++;
        if (*p == '/') { if (n) gap[n - 1] = 70; p++; continue; }
        while (p[len] && p[len] != ' ') len++;
        if (!len) break;
        seq[n] = lookup(p, len);
        gap[n] = 0;
        if (seq[n]) { total += seq[n]->ms + (seq[n]->kind == 1 ? 50 : 0); n++; }
        p += len;
    }
    for (i = 0; i < n; i++) total += gap[i];
    total += 200;
    s = total * rate / 1000;
    buf = calloc(s, sizeof(short));
    *out = buf;

    for (i = 0; i < n; i++) {
        const Ph *q = seq[i];
        const Ph *nx = q->kind == 2 ? dip_end(q->name) : NULL;
        int closure = q->kind == 1 ? 50 * rate / 1000 : 0;
        int len = q->ms * rate / 1000;
        int k;
        /* stop closure: near silence (voice bar for voiced stops) */
        for (k = 0; k < closure && pos < s; k++, pos++) {
            float ph0 = glot;
            glot += 100.0f / rate; if (glot >= 1) glot -= 1;
            buf[pos] = (short)(q->voiced ? (ph0 < 0.5f ? 300 : -300) : 0);
        }
        for (k = 0; k < len && pos < s; k++, pos++) {
            float u = (float)k / len;
            float tf1 = q->f1, tf2 = q->f2, tf3 = q->f3;
            float f0, src = 0, noise, amp, out_s, burst;
            if (nx && u > 0.35f) {
                float w = (u - 0.35f) / 0.65f;
                tf1 += (nx->f1 - tf1) * w; tf2 += (nx->f2 - tf2) * w; tf3 += (nx->f3 - tf3) * w;
            }
            f1 += (tf1 - f1) * 0.004f; f2 += (tf2 - f2) * 0.004f; f3 += (tf3 - f3) * 0.004f;
            if ((k & 15) == 0) {
                reso_set(&r1, f1, 70, (float)rate);
                reso_set(&r2, f2, 100, (float)rate);
                reso_set(&r3, f3, 160, (float)rate);
                reso_set(&rf, q->ff ? q->ff : 2500, q->ff > 4000 ? 1800 : 900, (float)rate);
            }
            /* monotone with gentle declination: classic home-computer voice */
            f0 = 118 - 22.0f * pos / s + 6 * sinf(pos * 0.0007f);
            glot += f0 / rate;
            if (glot >= 1) glot -= 1;
            if (q->voiced) {
                float g = glot < 0.4f ? 0.5f * (1 - cosf(3.14159f * glot / 0.4f)) :
                          glot < 0.56f ? cosf(3.14159f * (glot - 0.4f) / 0.32f) : 0;
                src = (g - hold) * 8 * q->voiced / 10.0f;
                hold = g;
            }
            seed = seed * 1103515245u + 12345u;
            noise = ((seed >> 9) & 0xFFFF) / 32768.0f - 1;
            burst = (q->kind == 1 && k < len / 3) ? 1.6f : (q->kind == 1 ? 0.25f : 1.0f);
            amp = u < 0.1f ? u / 0.1f : u > 0.85f ? (1 - u) / 0.15f + 0.2f : 1;
            out_s = reso(&r3, reso(&r2, reso(&r1, src))) * 0.9f;
            if (q->fric) {
                lpn = reso(&rf, noise);
                out_s += lpn * q->fric / 10.0f * 0.7f * burst;
            }
            out_s *= amp;
            /* sample-and-hold to ~8 kHz and 6-bit quantisation for the vintage chip sound */
            if (--hold_n <= 0) {
                float qv = floorf(out_s * 32) / 32 * 22000;
                hold_n = rate / 8000;
                buf[pos] = (short)(qv > 32000 ? 32000 : qv < -32000 ? -32000 : qv);
            }
            else buf[pos] = buf[pos - 1];
        }
        pos += gap[i] * rate / 1000;
    }
    return pos < s ? pos : s;
}
