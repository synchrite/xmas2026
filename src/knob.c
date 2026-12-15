/* Turned parts drawn in code: the deck's four control knobs and its two reel hubs.
 *
 * Both used to be painted and shipped as pre-rotated frames (sixteen per knob, eight per
 * reel: about 110 KB of floppy).  They are turned on a lathe, so they are perfectly
 * symmetric about their own centre; the only thing that moves is the pointer notch and the
 * hub's spokes.  Drawing them here costs a couple of kilobytes instead, and every angle is
 * exact.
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

#define KPI 3.14159265f
#define NRAMP 64
#define F_LO 0.45f               /* the darkest and brightest tone a ramp covers */
#define F_HI 1.85f

/* the room's key light falls from the upper left; a radial direction dotted with it */
#define LDOT(dx, dy, r) (-((dx) + (dy)) * 0.7071f / ((r) + 0.001f))

typedef struct { float f; short r, g, b; } Stop;

/* Brass, picked out of the scene palette by hand so the mid tones stay saturated: a plain
 * multiply of one base colour lands on the palette's dusty pinks and the metal goes rose. */
static const Stop brass[] = {
    {0.45f,  92,  50,  18}, {0.60f, 114,  63,  22}, {0.75f, 140,  78,  28},
    {0.90f, 168,  98,  40}, {1.02f, 196, 120,  52}, {1.16f, 214, 138,  68},
    {1.32f, 234, 158,  86}, {1.52f, 246, 186, 122}, {1.70f, 248, 212, 158},
    {1.85f, 252, 242, 214}, {9.0f, 252, 242, 214}};

/* White.  The scene palette holds no neutral greys to speak of, so its warm near-whites
 * stand in: inside the deck's amber-lit window a white hub reads warm anyway. */
static const Stop white[] = {
    {0.45f,  74,  52,  46}, {0.70f, 131,  95,  83}, {0.95f, 185, 140, 122},
    {1.15f, 208, 164, 148}, {1.40f, 244, 212, 188}, {1.62f, 245, 242, 231},
    {9.0f, 245, 242, 231}};

static void ramp_build(unsigned char *ramp, const Stop *s)
{
    int i, k = 0;
    for (i = 0; i < NRAMP; i++) {
        float f = F_LO + (F_HI - F_LO) * i / (NRAMP - 1), t;
        while (s[k + 1].f < 8.0f && f > s[k + 1].f) k++;
        t = (f - s[k].f) / (s[k + 1].f - s[k].f);
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        ramp[i] = (unsigned char)pal_nearest((int)(s[k].r + (s[k + 1].r - s[k].r) * t),
                                             (int)(s[k].g + (s[k + 1].g - s[k].g) * t),
                                             (int)(s[k].b + (s[k + 1].b - s[k].b) * t));
    }
}

/* 4x4 ordered dither.  It has to be worth a few ramp steps, not a fraction of one: the
 * ramp is finer than the palette behind it, so a smaller wobble would quantise away and
 * the gradients would band into visible steps. */
static const signed char bayer[16] = {-8, 0, -6, 2, 4, -4, 6, -2, -5, 3, -7, 1, 7, -1, 5, -3};

static unsigned char shade(const unsigned char *ramp, float f, int x, int y)
{
    float v = (f - F_LO) * (NRAMP - 1) / (F_HI - F_LO) + bayer[(y & 3) * 4 + (x & 3)] * 0.30f;
    int i = (int)(v + 0.5f);
    return ramp[i < 0 ? 0 : i > NRAMP - 1 ? NRAMP - 1 : i];
}

/* a repeatable wobble: the same ring, or the same angle, always gives the same value */
static float streak(int k)
{
    unsigned h = (unsigned)k * 2654435761u;
    h ^= h >> 13; h *= 2246822519u;
    return ((h >> 8) & 1023) / 1023.0f - 0.5f;
}

/* ---------------------------------------------------------------- knobs ---- */
/* d x d sprite, index 0 outside the knob.  frac 0..1 turns the pointer from -135 to +135.
 *
 * A broad flat cap, lathe-turned, standing in a narrow dark knurled ring.  Turned metal
 * catches the light in two opposite lobes, so the cap carries a soft diagonal band of
 * sheen across its middle; that band has to stay smooth and broad, because a narrow one
 * quantises into hard wedges meeting at the centre.  Over it run the concentric lathe
 * marks.  Everything but the pointer is symmetric about the centre. */
void knob_make(unsigned char *dst, int d, float frac)
{
    static unsigned char ramp[NRAMP];
    static int ready = 0;
    float R = d * 0.5f, rc = R * (d > 60 ? 0.875f : 0.840f), rt = rc * 0.90f, c0 = (d - 1) * 0.5f;
    float a0 = (-135.0f + 270.0f * frac - 90.0f) * KPI / 180.0f;
    float ring = (d > 60 ? 2.2f : 1.5f);           /* lathe marks, about three pixels apart */
    int x, y, ribs = (d > 60 ? 40 : 14);
    if (!ready) { ramp_build(ramp, brass); ready = 1; }
    memset(dst, 0, (size_t)d * d);
    for (y = 0; y < d; y++)
        for (x = 0; x < d; x++) {
            float dx = x - c0, dy = y - c0, r = sqrtf(dx * dx + dy * dy), f, nl, th;
            if (r > R) continue;
            nl = LDOT(dx, dy, r);                  /* +1 towards the light, -1 away */
            th = atan2f(dy, dx);
            if (r <= rc) {
                /* the cap: the turned sheen, then the lathe marks over it */
                f = 1.14f + 0.28f * cosf(2 * (th - 0.79f)) + 0.10f * nl * (r / rc);
                f += 0.055f * sinf(r * ring) + 0.030f * streak((int)(r * ring * 0.7f));
                f += 0.22f * (1 - r / rc) * (1 - r / rc) * (1 - r / rc);   /* the turning converges, bright, at the centre */
                if (r > rt) {
                    float t = (r - rt) / (rc - rt);
                    f -= 0.45f * t * t;                            /* the cap rolls off at its edge */
                }
            } else {
                /* the knurled skirt: a dark band, crossed by radial ticks */
                float m = (r - (rc + R) * 0.5f) / ((R - rc) * 0.5f);   /* -1 .. 1 across it */
                float ta = (th + 3.2f) * ribs / KPI;
                f = 0.90f + 0.20f * nl + 0.18f * (1 - m * m);
                if (ta - (int)ta < 0.34f) f -= 0.46f;              /* a fine tick, not a half-and-half rib */
                if (R - r < 2.0f) f -= 0.26f;                      /* a bezel of fixed width, so */
                if (R - r < 1.0f) f -= 0.45f;                      /* small knobs keep their outline */
            }
            dst[y * d + x] = shade(ramp, f, x, y);
        }
    /* the pointer notch: a dark groove with a lit upper edge, as the painted knobs had */
    {
        float r0 = rc * 0.30f, r1 = rc * 0.93f, c = cosf(a0), s = sinf(a0);
        float hw = d * 0.030f + 0.6f;                              /* half the groove's width */
        int i, n = (int)((r1 - r0) * 3) + 1, j, k, w = (int)hw + 1;
        unsigned char dark = (unsigned char)pal_nearest(44, 24, 12);
        for (i = 0; i <= n; i++) {
            float t = (float)i / n, rr = r0 + (r1 - r0) * t;
            float px = c0 + rr * c, py = c0 + rr * s;
            for (j = -w; j <= w; j++)
                for (k = -w; k <= w; k++) {
                    int X = (int)(px + 0.5f) + j, Y = (int)(py + 0.5f) + k;
                    float ox = X - px, oy = Y - py;
                    if (ox * ox + oy * oy > hw * hw) continue;
                    if (X >= 0 && Y >= 0 && X < d && Y < d && dst[Y * d + X])
                        dst[Y * d + X] = dark;
                }
        }
        for (i = 0; i <= n; i++) {                                 /* its lit upper-left lip */
            float t = (float)i / n, rr = r0 + (r1 - r0) * t;
            int X = (int)(c0 + rr * c - (hw + 0.7f) * 0.7071f + 0.5f);
            int Y = (int)(c0 + rr * s - (hw + 0.7f) * 0.7071f + 0.5f);
            if (X >= 0 && Y >= 0 && X < d && Y < d && dst[Y * d + X] && dst[Y * d + X] != dark)
                dst[Y * d + X] = ramp[NRAMP - 4];
        }
    }
}

/* ---------------------------------------------------------------- reels ---- */
/* d x d sprite of a white six-spoke hub turned by ang radians.  Index 0 outside.
 *
 * The hub is moulded plastic, not metal, so it takes no directional highlight at all: every
 * tone here is a function of the radius alone, and the only thing that turns is the ring of
 * six holes and the teeth of the spindle.  It is drawn well inside its sprite, small enough
 * to clear the cassette's label, and not quite white: it is seen through the window of the
 * door and the shell, like everything else in there. */
void reel_make(unsigned char *dst, int d, float ang)
{
    static unsigned char ramp[NRAMP];
    static int ready = 0;
    float c0 = (d - 1) * 0.5f, R = d * 0.5f * 0.60f, hr = R * 0.135f, hx[6], hy[6];
    unsigned char dark = (unsigned char)pal_nearest(40, 26, 20);
    int x, y, i;
    if (!ready) { ramp_build(ramp, white); ready = 1; }
    for (i = 0; i < 6; i++) {
        float a = ang + i * KPI / 3;
        hx[i] = c0 + cosf(a) * R * 0.64f; hy[i] = c0 + sinf(a) * R * 0.64f;
    }
    memset(dst, 0, (size_t)d * d);
    for (y = 0; y < d; y++)
        for (x = 0; x < d; x++) {
            float dx = x - c0, dy = y - c0, r = sqrtf(dx * dx + dy * dy), f;
            int hole = 0;
            if (r > R) continue;
            f = 1.40f - 0.20f * (r / R) * (r / R);     /* white, but seen through the window plastic */
            if (R - r < 1.6f) f -= 0.30f;              /* the moulded rim, a fixed width */
            if (R - r < 0.9f) f -= 0.34f;
            for (i = 0; i < 6; i++) {
                float ox = x - hx[i], oy = y - hy[i];
                if (ox * ox + oy * oy < hr * hr) { hole = 1; break; }
            }
            if (hole) { dst[y * d + x] = dark; continue; }
            if (r < R * 0.42f) {                       /* the spindle well */
                f -= 0.46f;
                if (r > R * 0.34f) f -= 0.22f;         /* its shoulder */
                if (r < R * 0.28f) {                   /* six teeth around the spindle */
                    f += (((int)((atan2f(dy, dx) - ang + 9.5f) * 6 / KPI) & 1) ? 0.30f : -0.26f);
                    if (r < R * 0.13f) f += 0.50f;     /* the pin in the middle */
                }
            }
            dst[y * d + x] = shade(ramp, f, x, y);
        }
}
