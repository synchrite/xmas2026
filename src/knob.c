/* Turned-metal parts drawn in code: the deck's four control knobs and its two reel hubs.
 *
 * Both used to be painted and shipped as pre-rotated frames (sixteen per knob, eight per
 * reel: about 110 KB of floppy).  They are turned brass, so they are perfectly symmetric
 * about their own centre; the only thing that moves is the pointer notch and the hub's
 * spokes.  Drawing them here costs a couple of kilobytes instead, and every angle is exact.
 *
 * Each part is rendered once into a small sprite and then blitted, so the per-frame cost is
 * an ordinary blit: a knob is redrawn only when it is turned, the reels once each at
 * start-up.  Colours come from the shared scene palette (PAL_GEN0 and up), so the room's
 * palette lighting still reaches them.
 */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

#define NRAMP 64
#define F_LO 0.55f               /* the darkest and brightest tone a ramp covers */
#define F_HI 1.90f

/* A brass ramp, picked out of the scene palette by hand so that the mid tones stay
 * saturated: a plain multiply of one base colour lands on the palette's dusty pinks and
 * the metal goes to rose.  f is the lightness, 1.0 being the knob's own mid tone. */
static const struct { float f; short r, g, b; } brass[] = {
    {0.55f, 114,  63,   9}, {0.70f, 134,  70,   7}, {0.85f, 155,  90,  33},
    {1.00f, 190, 105,  32}, {1.15f, 211, 132,  31}, {1.30f, 249, 159,  80},
    {1.50f, 247, 186, 125}, {1.70f, 248, 199, 141}, {1.90f, 245, 242, 231}};
#define NBRASS (int)(sizeof brass / sizeof brass[0])

static void ramp_build(unsigned char *ramp, float bias)
{
    int i, k = 0;
    for (i = 0; i < NRAMP; i++) {
        float f = F_LO + (F_HI - F_LO) * i / (NRAMP - 1) + bias, t;
        if (f < brass[0].f) f = brass[0].f;
        while (k < NBRASS - 2 && f > brass[k + 1].f) k++;
        while (k > 0 && f < brass[k].f) k--;
        t = (f - brass[k].f) / (brass[k + 1].f - brass[k].f);
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        ramp[i] = (unsigned char)pal_nearest(
            (int)(brass[k].r + (brass[k + 1].r - brass[k].r) * t),
            (int)(brass[k].g + (brass[k + 1].g - brass[k].g) * t),
            (int)(brass[k].b + (brass[k + 1].b - brass[k].b) * t));
    }
}

/* 4x4 ordered dither.  It has to be worth a few ramp steps, not a fraction of one: the
 * ramp is finer than the palette behind it, so a smaller wobble would quantise away and
 * the wide gradients across a knob would band into visible wedges. */
static const signed char bayer[16] = {-8, 0, -6, 2, 4, -4, 6, -2, -5, 3, -7, 1, 7, -1, 5, -3};

static unsigned char shade(const unsigned char *ramp, float f, int x, int y)
{
    float v = (f - F_LO) * (NRAMP - 1) / (F_HI - F_LO) + bayer[(y & 3) * 4 + (x & 3)] * 0.30f;
    int i = (int)(v + 0.5f);
    return ramp[i < 0 ? 0 : i > NRAMP - 1 ? NRAMP - 1 : i];
}

/* a repeatable wobble for the brushed streaks: the same angle always gives the same value */
static float streak(int k)
{
    unsigned h = (unsigned)k * 2654435761u;
    h ^= h >> 13; h *= 2246822519u;
    return ((h >> 8) & 1023) / 1023.0f - 0.5f;
}

/* ---------------------------------------------------------------- knobs ---- */
/* d x d sprite, index 0 outside the knob.  frac 0..1 turns the pointer from -135 to +135. */
void knob_make(unsigned char *dst, int d, float frac)
{
    static unsigned char ramp[NRAMP];
    static int ready = 0;
    float R = d * 0.5f, rc = R * 0.84f, c0 = (d - 1) * 0.5f;
    float a0 = (-135.0f + 270.0f * frac - 90.0f) * 3.14159265f / 180.0f;
    int x, y;
    if (!ready) { ramp_build(ramp, 0); ready = 1; }
    memset(dst, 0, (size_t)d * d);
    for (y = 0; y < d; y++)
        for (x = 0; x < d; x++) {
            float dx = x - c0, dy = y - c0, r = sqrtf(dx * dx + dy * dy), th, f, sp;
            if (r > R) continue;
            th = atan2f(dy, dx);
            sp = cosf(2 * (th + 1.05f));
            if (r <= rc) {
                /* the cap: turned brass, two broad lobes from the upper left, four narrow
                 * rays where the turning marks catch the light, and fine radial streaks */
                float ray = cosf(th + 0.35f);
                ray *= ray; ray *= ray; ray *= ray; ray *= ray; ray *= ray;    /* cos^32: two narrow rays */
                f = 0.92f + 0.34f * (0.5f + 0.5f * sp) + 0.36f * ray
                    + 0.055f * streak((int)((th + 3.2f) * 300))
                    + 0.045f * streak((int)((th + 3.2f) * 57) + 991);
                f += 0.06f * (1 - r / rc) * (1 - r / rc);                  /* the centre catches the light */
                if (r > rc * 0.93f) f -= 0.35f * (r / rc - 0.93f) / 0.07f; /* the cap rolls off at its edge */
                if (r > rc * 0.95f && dx + dy < -r * 0.55f) f += 0.30f;    /* and glints along the top left */
            } else {
                /* the knurled ring: fine ribs, a touch darker than the cap */
                int rib = (int)((th + 3.2f) * (d > 60 ? 28 : 11) / 3.14159265f) & 1;
                float m = (r - (rc + R) * 0.5f) / ((R - rc) * 0.5f);       /* -1 .. 1 across the ring */
                f = 0.84f + 0.16f * (0.5f + 0.5f * sp) + (rib ? 0.07f : -0.07f)
                    + 0.22f * (1 - m * m);                                 /* the rim rolls over */
                if (r < rc * 1.02f) f -= 0.26f;                            /* seam under the cap */
                if (R - r < 2.5f) f -= 0.32f;                              /* a bezel of fixed width, so */
                if (R - r < 1.2f) f -= 0.55f;                              /* small knobs keep their outline */
            }
            dst[y * d + x] = shade(ramp, f, x, y);
        }
    /* the pointer notch: a dark bar with a lit upper edge, as the painted knobs had */
    {
        float r0 = rc * 0.42f, r1 = rc * 0.88f, c = cosf(a0), s = sinf(a0);
        int lw = d / 60 + 1, i, n = (int)((r1 - r0) * 3) + 1, j, k;
        unsigned char dark = (unsigned char)pal_nearest(38, 22, 14);
        for (i = 0; i <= n; i++) {
            float t = (float)i / n, px = c0 + (r0 + (r1 - r0) * t) * c, py = c0 + (r0 + (r1 - r0) * t) * s;
            int X0 = (int)(px + 0.5f), Y0 = (int)(py + 0.5f);
            for (j = -lw; j <= lw; j++)
                for (k = -lw; k <= lw; k++) {
                    int X = X0 + j, Y = Y0 + k;
                    if (X >= 0 && Y >= 0 && X < d && Y < d && dst[Y * d + X]) dst[Y * d + X] = dark;
                }
            if (X0 - lw - 1 >= 0 && Y0 - lw - 1 >= 0 && dst[(Y0 - lw - 1) * d + X0 - lw - 1])
                dst[(Y0 - lw - 1) * d + X0 - lw - 1] = ramp[NRAMP - 1];
        }
    }
}

/* ---------------------------------------------------------------- reels ---- */
/* d x d sprite of a six-spoke copper hub turned by ang radians.  Index 0 outside. */
void reel_make(unsigned char *dst, int d, float ang)
{
    static unsigned char ramp[NRAMP];
    static int ready = 0;
    float R = d * 0.5f, c0 = (d - 1) * 0.5f, hr = R * 0.125f, hx[6], hy[6];
    unsigned char dark = (unsigned char)pal_nearest(44, 24, 10);
    int x, y, i;
    if (!ready) { ramp_build(ramp, -0.16f); ready = 1; }
    for (i = 0; i < 6; i++) {
        float a = ang + i * 3.14159265f / 3;
        hx[i] = c0 + cosf(a) * R * 0.63f; hy[i] = c0 + sinf(a) * R * 0.63f;
    }
    memset(dst, 0, (size_t)d * d);
    for (y = 0; y < d; y++)
        for (x = 0; x < d; x++) {
            float dx = x - c0, dy = y - c0, r = sqrtf(dx * dx + dy * dy), th, f, sp;
            int hole = 0;
            if (r > R) continue;
            th = atan2f(dy, dx);
            sp = cosf(2 * (th + 1.05f));
            f = 0.86f + 0.52f * (0.5f + 0.5f * sp) + 0.06f * streak((int)((th + 3.2f) * 90));
            if (R - r < 2.0f) f -= 0.75f;                                  /* a dark rim of fixed width */
            if (R - r < 1.0f) f -= 0.55f;
            for (i = 0; i < 6; i++) {
                float ox = x - hx[i], oy = y - hy[i];
                if (ox * ox + oy * oy < hr * hr) { hole = 1; break; }
            }
            if (hole) { dst[y * d + x] = dark; continue; }
            if (r < R * 0.44f) {                                           /* the spindle well */
                f -= 0.60f;
                if (r > R * 0.37f) f -= 0.30f;                             /* its shoulder */
                if (r < R * 0.31f) {                                       /* six teeth on the spindle */
                    f += (((int)((th - ang + 9.5f) * 6 / 3.14159265f) & 1) ? 0.30f : -0.30f);
                    if (r < R * 0.13f) f += 0.95f;                         /* the pin in the middle */
                }
            }
            dst[y * d + x] = shade(ramp, f, x, y);
        }
}
