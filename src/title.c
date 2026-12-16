/* XMAS 2026 - the title screen.
 *
 * A demo intro in the old manner: twenty-two seconds, not one byte of artwork, and every
 * pixel of it arithmetic.  It works in a 400x300 buffer that assembly doubles onto the
 * 800x600 screen, which is how this was done when a full-screen fill was still expensive,
 * and it keeps the whole 256-entry palette to itself until the room takes over.
 *
 * What happens, in time with Carol of the Bells (the melody and chords are the ones already
 * verified for the song book, in assets/source/music/songs.txt):
 *
 *   bars  1-4   0.0 -  4.5s  snow rushing at the camera out of the dark
 *   bars  5-8   4.5 -  9.0s  the snow gathers itself into a turning fir
 *   bars  9-12  9.0 - 13.5s  plasma floods in behind it; the baubles start to wink
 *   bars 13-16 13.5 - 18.0s  the star catches at the top and throws out rays
 *   bars 17-20 18.0 - 22.5s  MERRY CHRISTMAS 2026 rises, with a greet scrolling under it
 *
 * Any key or a click cuts it short.  Nothing here is kept afterwards: the buffers are static
 * (so they cost the floppy nothing, only memory), and the room resets the palette on entry.
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <conio.h>
#include <sys/farptr.h>
#include <go32.h>
#include "xmas.h"

extern unsigned char rom_font[256 * 16];
extern unsigned char rom_font8[256 * 8];

/* ---- the five assembly loops (src/titleasm.S) ---- */
void ta_zoom2(unsigned char *dst, int dpitch, const unsigned char *src, int sw, int sh);
void ta_points(unsigned char *dst, int pitch, int xmax, int ymax, const int *pts, int n);
void ta_points1(unsigned char *dst, int pitch, int xmax, int ymax, const int *pts, int n);
void ta_stencil(unsigned char *dst, int dpitch, const unsigned char *msk, int mpitch,
                int w, int h, const unsigned char *rowcol);

#define CLAMP01(v) ((v) < 0 ? 0 : (v) > 1 ? 1 : (v))

#define MTN_BASE 246            /* where the mountains stand, behind both rows of buildings */
#define SEA_Y    256            /* the waterfront: Elliott Bay, in front of everything */
#define HOR  168                /* the rooftops */
#define AUR_H 148               /* the lights hang above this and stop short of the roofs */
#define STRIP 900               /* how long each layer's loop of skyline is, in pixels */

#define NPE  700                /* the pixels of PRESS ENTER, carried into 3D */
#define NBLD 44                 /* the towers of the city we are flying over */
#define NVOX 2400                /* the voxels Santa, his sleigh and his team are built from.
                                   put() drops silently once this fills, so it has to have room:
                                   the model needs 461 and at 420 the lead reindeer lost its
                                   antlers and nose without a word. */

#define TW 400                  /* the intro's own resolution; doubled to the screen */
#define TH 300

/* ---- palette layout, ours alone while the intro runs ---- */
#define P_PLASMA  1             /* 64: deep blue - violet - ember - gold, dark at both ends */
#define P_TREE   65             /* 32: needle green, three shades deep to bright */
#define P_SNOW   97             /* 12: grey to white, by distance */
#define P_BAUBLE 109            /* 30: five C-7 hues of six, the last a white-hot filament */
#define NHUE     5
#define P_STAR   139            /* 24: gold to white */
#define P_BAR    163            /* 64: the bars of colour that slide up the letters */
#define P_CITY   227            /* 8: the faces of the buildings, by distance */
#define P_WIN    235            /* 8: their lit windows */
#define P_SNTA   244            /* 7: red, dark red, white, skin, hide, dark hide, gold */
#define P_SEA    251            /* 5: Elliott Bay, deep navy up to the shimmer on its face */

static unsigned char fb[TW * TH];
static unsigned char pal[768];
static unsigned char msk[128 * 16], msk2[256 * 32], pemsk[96 * 16];
static unsigned char msk2o[256 * 32], mskb3o[256 * 64];     /* the same, grown by a pixel */
static unsigned char blackrow[64];                          /* a rowcol that is all ink */
static struct { float x, y; } pe[NPE];
static int npe = 0;
static unsigned char mskb[64 * 16], mskb2[128 * 32], mskb3[256 * 64];
static unsigned char rowcol[64];
static short sintab[1024];                      /* -1024..1024 */

#define NPT  1900
#define NSNOW 620               /* the stars */
static struct { float tx, ty, tz, sx, sy, sz; unsigned char kind, hue; } pt[NPT];
static struct { short x, y; unsigned char base, lo, hi, ph; } star[NSNOW];

/* The winter sky over Washington, in December, looking south and up.  Offsets are in pixels
   from each group's anchor and magnitudes are the real ones rounded to a brightness step;
   only the few stars that genuinely look coloured get a colour.  h: 0 white, 1 blue-white,
   2 amber, 3 orange-red. */
static const struct { signed char dx, dy; unsigned char mag, h; } con_orion[] = {
    { -14, -18, 5, 3 }, {  12, -16, 3, 1 },                   /* Betelgeuse, Bellatrix */
    {  -5,   0, 4, 0 }, {   0,   2, 4, 0 }, {   5,   4, 4, 0 },  /* the Belt */
    { -16,  20, 3, 0 }, {  14,  22, 6, 1 }                    /* Saiph, Rigel */
};
static const struct { signed char dx, dy; unsigned char mag, h; } con_cass[] = {
    { -20,   4, 3, 0 }, { -10,  -4, 3, 0 }, {   0,   2, 4, 0 },
    {  10,  -5, 3, 0 }, {  20,   1, 3, 0 }                    /* the W */
};
static const struct { signed char dx, dy; unsigned char mag, h; } con_dipper[] = {
    { -24,   6, 3, 0 }, { -24,  -2, 3, 0 }, { -14,  -4, 3, 0 }, { -13,   5, 3, 0 },
    {  -4,  -7, 3, 0 }, {   6, -10, 4, 0 }, {  16,  -6, 3, 0 }  /* bowl, then handle */
};
static const struct { signed char dx, dy; unsigned char mag, h; } con_taurus[] = {
    {   0,   0, 5, 3 },                                        /* Aldebaran */
    {  -8,  -4, 2, 0 }, {  -4,   3, 2, 0 }, {   5,   4, 2, 0 }, /* the Hyades V */
    { -22, -12, 2, 1 }, { -25, -14, 2, 1 }, { -19, -15, 2, 1 }, /* the Pleiades */
    { -23, -10, 2, 1 }, { -20, -11, 2, 1 }
};
static struct { float x; short w, h, kind; unsigned char cols, rows, seed, layer; } bld[NBLD];
static struct { signed char x, y, z; unsigned char c; } vox[NVOX];
static int nvox = 0, n_star = 0;
static float fly_z = 0;         /* how far we have flown */
static float strip_len[2];      /* how long each layer's loop came out */
/* Room for every point, plus the three extra plots a bulb or the star needs to come out as a
   4x4 block rather than a speck -- a bulb that cannot be seen is not a Christmas tree. */
#define NPROJ (NPT + NSNOW)
static int proj[NPROJ * 3];             /* needles and snow: one pixel each */
static int projb[(NPT + 64) * 3];       /* lights and the star: 2x2, four plots to a 4x4 */
static short bulbx[NPT / 8], bulby[NPT / 8];        /* the bulbs, drawn after the needles */
static unsigned char bulbh[NPT / 8], bulbl[NPT / 8];

static unsigned seed = 0x24121926u;
static float frnd(void) { seed = seed * 1664525u + 1013904223u; return (float)((seed >> 8) & 0xFFFF) / 65536.0f; }

/* ------------------------------------------------------------- palette ---- */
static void ramp(int at, int n, int r0, int g0, int b0, int r1, int g1, int b1)
{
    int i;
    for (i = 0; i < n; i++) {
        float f = n > 1 ? (float)i / (n - 1) : 0;
        pal[(at + i) * 3 + 0] = (unsigned char)(r0 + (r1 - r0) * f);
        pal[(at + i) * 3 + 1] = (unsigned char)(g0 + (g1 - g0) * f);
        pal[(at + i) * 3 + 2] = (unsigned char)(b0 + (b1 - b0) * f);
    }
}

static void build_palette(void)
{
    int i;
    memset(pal, 0, sizeof pal);
    /* The plasma ramp folds back on itself so the field has no seam: out of the dark into
       midnight blue, through violet to an ember red, up to gold, and back down again. */
    /* The northern lights: out of a black sky into deep teal, up through the green a curtain
       burns at, to a pale crown, and off into the violet its edges fray to. */
    /* An aurora is green with a purple fringe, not purple with a green one: the violet and
       magenta belong to the thin top of a curtain only, and the green has to own the body. */
    ramp(P_PLASMA +  0,  7,   0,  0,  4,   34,  8, 46);     /* the thin tops: violet */
    ramp(P_PLASMA +  7,  8,  34,  8, 46,   92, 26,110);     /* a purple fringe, and no more */
    ramp(P_PLASMA + 15,  7,  92, 26,110,   44, 70, 92);     /* falling away through teal */
    ramp(P_PLASMA + 22, 14,  44, 70, 92,   40,150, 92);     /* and into the green */
    ramp(P_PLASMA + 36, 16,  40,150, 92,   66,214,112);     /* the oxygen green, the body */
    ramp(P_PLASMA + 52, 10,  66,214,112,  160,246,170);
    ramp(P_PLASMA + 62,  2, 160,246,170,  220,255,228);     /* and its bright foot */
    /* A fir at night is not a highlighter.  Deep blue-green in shadow, sage through the body,
       and only the lit edges go anywhere near a bright green. */
    ramp(P_TREE,      11,  14, 44,  32,   34, 86,  48);     /* shadowed, blue-green */
    ramp(P_TREE + 11, 11,  34, 86,  48,   62,124,  66);     /* the body of the needles */
    ramp(P_TREE + 22, 10,  62,124,  66,  124,178,  96);     /* caught by the light */
    ramp(P_SNOW,   12,  40, 50,  70,  255, 255, 255);
    /* Vintage C7 bulbs: coloured glass that glows from a filament, in the four colours a
       string of them came in.  Entry 5 of each run is the filament and is nearly white, so a
       lit bulb reads as glass with a hot wire in it rather than a flat coloured square. */
    for (i = 0; i < NHUE; i++) {
        static const unsigned char hue[NHUE][3] = {{232, 36, 36}, {240, 146, 28}, {52, 206, 66},
                                                   {56, 120, 240}, {214, 44, 170}};
        ramp(P_BAUBLE + i * 6, 5, hue[i][0] / 6, hue[i][1] / 6, hue[i][2] / 6, hue[i][0], hue[i][1], hue[i][2]);
        pal[(P_BAUBLE + i * 6 + 5) * 3 + 0] = (unsigned char)(160 + hue[i][0] / 3);
        pal[(P_BAUBLE + i * 6 + 5) * 3 + 1] = (unsigned char)(160 + hue[i][1] / 3);
        pal[(P_BAUBLE + i * 6 + 5) * 3 + 2] = (unsigned char)(160 + hue[i][2] / 3);
    }
    ramp(P_STAR,   24,  60, 45,  10,  255, 252, 220);
    /* Dark to bright, not bright throughout: the real waterfront has #000039 under its
       #0052C6 and #216BAD, and that contrast is what the ripples are made of.  Starting the
       ramp bright made the bay one flat slab. */
    ramp(P_SEA, 5,   0,  0, 57,   33,107,173);
    /* the title's bars: gold, white, gold again, so a bar sweeping up reads as polished metal */
    ramp(P_BAR +  0, 16,  90, 50,  10,  255, 205,  70);
    ramp(P_BAR + 16, 16, 255, 205,  70,  255, 255, 255);
    ramp(P_BAR + 32, 16, 255, 255, 255,  255, 205,  70);
    ramp(P_BAR + 48, 16, 255, 205,  70,   90,  50,  10);
    /* The city: faces almost black, a touch bluer and lighter as they come near, and windows
       from a dull ember to a warm lit square. */
    /* The bottom of this ramp used to be RGB(18,20,30), which against a black sky left the
       far towers all but invisible -- you saw their windows and nothing else, and they read as
       transparent.  It starts solid now, and still stays grey and in the background. */
    /* Measured off the owner's own Sim City ROM (docs/reference/simcity_title.md): its sky
       is not black but a dark teal, #002929 over #002121, and its towers are blue rather
       than the grey we had.  Entry 0 is whatever is left undrawn, so the sky costs nothing. */
    pal[0] = 0; pal[1] = 41; pal[2] = 41;
    ramp(P_CITY, 8,   0, 24, 44,   33,107,173);
    ramp(P_WIN,  8,  90, 70, 30,  255, 255, 255);     /* to white; the cream is P_WIN+5 */
    {   /* Santa, his sleigh and the team, in seven colours */
        static const unsigned char sc[7][3] = {{206, 36, 36}, {120, 18, 20}, {240, 240, 240},
                                               {226, 170, 132}, {128, 84, 44}, {74, 46, 24},
                                               {246, 206, 90}};
        int k;
        for (k = 0; k < 7; k++) {
            pal[(P_SNTA + k) * 3] = sc[k][0];
            pal[(P_SNTA + k) * 3 + 1] = sc[k][1];
            pal[(P_SNTA + k) * 3 + 2] = sc[k][2];
        }
    }
}

/* The DAC is shared with the room, so the intro fades by scaling its own palette rather
   than by touching anything the room will want back. */
static void send_palette(float bright)
{
    unsigned char out[768];
    int i;
    if (bright >= 0.999f) { vid_setpal(pal); return; }
    if (bright < 0) bright = 0;
    for (i = 0; i < 768; i++) out[i] = (unsigned char)(pal[i] * bright);
    vid_setpal(out);
}

/* ---------------------------------------------------------------- shapes ---- */
/* A fir in four tiers: the radius grows towards the foot, and inside each tier it swells and
   then steps back in, which is what gives a conifer its skirts instead of a plain cone. */
static float tier_r(float t)
{
    /* Four tiers where there were five: the bottom skirt was the widest and made the tree
       squat, and it is where the trunk and the presents want to be. */
    float k = t * 4.0f, f;
    int i = (int)k;
    if (i > 3) i = 3;
    f = k - i;
    return (0.26f + 0.62f * (i / 3.0f)) * (0.42f + 0.58f * f);
}

static void build_tree(void)
{
    int i;
    for (i = 0; i < NPT; i++) {
        float t, a, r, sph, sr;
        pt[i].kind = 0; pt[i].hue = 0;
        if (i < 70) {                                   /* a dark brown trunk */
            pt[i].tx = (frnd() - 0.5f) * 0.13f;
            pt[i].ty = 0.86f + frnd() * 0.30f;
            pt[i].tz = (frnd() - 0.5f) * 0.13f;
            pt[i].kind = 3;
        } else if (i < 346) {
            /* Six parcels, bigger than before, and drawn as line work rather than as solid
               clouds: every point sits on one of a box's twelve edges, or on the ribbon that
               crosses two of its faces, so each one reads as a wireframe parcel. */
            int b = (i - 70) / 46;                      /* six of them, round the trunk */
            int j = (i - 70) % 46;
            /* Set wide and low: heaped tight against the trunk they sat squarely behind
               2026 and PRESS ENTER, which are drawn over this part of the tree. */
            float ba = b * 1.047f + 0.35f, br = 0.46f + (b & 1) * 0.16f;
            float hx = 0.105f + (b % 3) * 0.038f;
            float hy = 0.085f + (b % 2) * 0.032f;
            float hz = 0.098f + ((b + 1) % 3) * 0.032f;
            float cx = cosf(ba) * br, cz = sinf(ba) * br, cy = 1.26f - hy;
            float u = frnd() * 2.0f - 1.0f;
            if (j < 36) {                               /* the twelve edges, three per axis set */
                int e = j / 3;
                float ex = (e & 1) ? hx : -hx, ey = (e & 2) ? hy : -hy, ez = (e & 4) ? hz : -hz;
                if (e < 4)      { pt[i].tx = cx + u * hx; pt[i].ty = cy + ey;     pt[i].tz = cz + ez; }
                else if (e < 8) { pt[i].tx = cx + ex;     pt[i].ty = cy + u * hy; pt[i].tz = cz + ez; }
                else            { pt[i].tx = cx + ex;     pt[i].ty = cy + ey;     pt[i].tz = cz + u * hz; }
            } else if (j < 41) {                        /* a ribbon over the top, one way */
                pt[i].tx = cx + u * hx; pt[i].ty = cy - hy; pt[i].tz = cz;
            } else {                                    /* and the other */
                pt[i].tx = cx; pt[i].ty = cy - hy; pt[i].tz = cz + u * hz;
            }
            pt[i].kind = 4;
            pt[i].hue = (unsigned char)(b % NHUE);
        } else if (i < 358) {                           /* the star, a knot at the very top */
            a = frnd() * 6.2832f; r = frnd() * 0.05f;
            pt[i].tx = cosf(a) * r; pt[i].ty = -1.06f + sinf(a) * r * 0.8f; pt[i].tz = 0;
            pt[i].kind = 2;
        } else {
            t = frnd();
            t = 1 - (1 - t) * (1 - t);                  /* crowd the needles towards the foot */
            a = i * 2.39996323f;                        /* the golden angle: no clumps, no lean */
            r = tier_r(t) * (0.70f + 0.30f * frnd());   /* some inside the surface, for depth */
            pt[i].tx = cosf(a) * r;
            pt[i].ty = -1.0f + 2.0f * t;
            pt[i].tz = sinf(a) * r;
            if ((i % 34) == 0) {                        /* a bulb, hung out on the surface */
                pt[i].kind = 1; pt[i].hue = (unsigned char)((i / 34) % NHUE);
                r = tier_r(t) * 1.02f;
                pt[i].tx = cosf(a) * r; pt[i].tz = sinf(a) * r;
            }
        }
        /* where it starts: scattered far out, so the fir gathers itself out of the snow */
        sph = frnd() * 6.2832f; sr = 5.0f + frnd() * 7.0f;
        pt[i].sx = cosf(sph) * sr;
        pt[i].sy = (frnd() - 0.5f) * 9.0f;
        pt[i].sz = sinf(sph) * sr - 1.0f;
    }
    /* The field: faint, almost all of it white.  A real sky has very little colour in it --
       the eye only picks it out on the brightest few -- so the coloured ones are rare and the
       scintillation is gentle.  The named constellations are laid in over the top. */
    n_star = 0;
    for (i = 0; i < 270 && n_star < NSNOW; i++) {
        int k = (int)(frnd() * 100);
        float gx = frnd(), gy = frnd();
        star[n_star].x = (short)(gx * TW);
        star[n_star].y = (short)(i % 3 == 0 ? 26 + gx * 54 + (frnd() - 0.5f) * 30
                                            : gy * (MTN_BASE - 16));
        if (star[n_star].y < 2) star[n_star].y = 2;
        if (star[n_star].y > MTN_BASE - 16) star[n_star].y = (short)(MTN_BASE - 16);
        if (k < 3) { star[n_star].base = P_BAUBLE + 1 * 6; star[n_star].lo = 0; star[n_star].hi = 2; }
        else if (k < 5) { star[n_star].base = P_BAUBLE + 3 * 6; star[n_star].lo = 0; star[n_star].hi = 2; }
        else if (k < 82) { star[n_star].base = P_SNOW; star[n_star].lo = 1; star[n_star].hi = 2; }
        else if (k < 96) { star[n_star].base = P_SNOW; star[n_star].lo = 2; star[n_star].hi = 4; }
        else { star[n_star].base = P_SNOW; star[n_star].lo = 4; star[n_star].hi = 7; }
        star[n_star].ph = (unsigned char)(frnd() * 255);
        n_star++;
    }
    {   /* and the constellations, where they stand over Puget Sound in December */
        static const struct { const void *t; unsigned char n; short ax, ay; } groups[] = {
            { con_orion,  7, 196,  96 },        /* Orion, south and well up */
            { con_taurus, 9, 128,  54 },        /* Taurus and the Pleiades, above and right */
            { con_cass,   5, 310,  34 },        /* Cassiopeia, high in the north */
            { con_dipper, 7,  66,  26 }         /* the Dipper, low and to the north-east */
        };
        int g, k;
        for (g = 0; g < 4; g++) {
            const struct { signed char dx, dy; unsigned char mag, h; } *c = groups[g].t;
            for (k = 0; k < groups[g].n && n_star < NSNOW; k++) {
                static const unsigned char hue[4] = {P_SNOW, P_BAUBLE + 3 * 6,
                                                     P_BAUBLE + 1 * 6, P_BAUBLE + 0 * 6};
                star[n_star].x = (short)(groups[g].ax + c[k].dx);
                star[n_star].y = (short)(groups[g].ay + c[k].dy);
                star[n_star].base = hue[c[k].h];
                star[n_star].lo = (unsigned char)(c[k].h ? 1 : c[k].mag - 1);
                star[n_star].hi = (unsigned char)(c[k].h ? 2 + c[k].mag / 3 : c[k].mag + 2);
                star[n_star].ph = (unsigned char)(frnd() * 255);
                n_star++;
            }
        }
        /* Sirius, the brightest star in the sky, below and left of Orion's belt */
        if (n_star < NSNOW) {
            star[n_star].x = 170; star[n_star].y = 136;
            star[n_star].base = P_SNOW; star[n_star].lo = 7; star[n_star].hi = 11;
            star[n_star].ph = 90; n_star++;
        }
    }
}

/* ------------------------------------------------------------------ text ---- */
static void mask_text(unsigned char *m, int mp, int mw, int mh, const char *s)
{
    int x = 0, r, b;
    memset(m, 0, (size_t)mp * mh);
    x = (mw - (int)strlen(s) * 8) / 2;
    if (x < 0) x = 0;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font + (unsigned char)*s * 16;
        for (r = 0; r < 16; r++)
            for (b = 0; b < 8; b++)
                if ((g[r] & (0x80 >> b)) && x + b < mw) m[r * mp + x + b] = 1;
    }
}

/* A bulb on the tree, in the manner of a C-7: a teardrop of saturated glass with a filament
   burning inside it and a little warmth spilling onto the needles around.  No base and no
   wire -- at this size they would only muddy it, and the glow is what reads as a light. */
static void draw_bulb(int x, int y, int hue, int lvl)
{
    int base = P_BAUBLE + hue * 6, glass = base + (lvl < 1 ? 1 : lvl > 4 ? 4 : lvl);
    int fil = base + 5, glow = base + (lvl > 2 ? 1 : 0);
    if (x < 2 || y < 3 || x > TW - 4 || y > TH - 4) return;
    if (lvl >= 3) {                                 /* the warm spill, only when it is up */
        fb[(y - 3) * TW + x] = (unsigned char)glow;
        fb[y * TW + x - 2] = (unsigned char)glow;
        fb[y * TW + x + 2] = (unsigned char)glow;
        fb[(y + 2) * TW + x] = (unsigned char)glow;
    }
    fb[(y - 2) * TW + x] = (unsigned char)glass;                    /* the drawn-out tip */
    fb[(y - 1) * TW + x - 1] = (unsigned char)glass;
    fb[(y - 1) * TW + x + 1] = (unsigned char)glass;
    fb[y * TW + x - 1] = (unsigned char)glass;                      /* the shoulders */
    fb[y * TW + x + 1] = (unsigned char)glass;
    fb[(y + 1) * TW + x] = (unsigned char)glass;                    /* and the taper */
    fb[(y - 1) * TW + x] = (unsigned char)(lvl >= 2 ? fil : glass); /* the filament, inside */
    fb[y * TW + x] = (unsigned char)(lvl >= 3 ? fil : glass);
}

/* a solid run into the working buffer, clipped: the towers are filled, not outlined */
static void vfill(int x0, int x1, int y0, int y1, int c)
{
    int x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > TW) x1 = TW;
    if (y1 > TH) y1 = TH;
    for (y = y0; y < y1; y++) {
        unsigned char *row = fb + y * TW;
        for (x = x0; x < x1; x++) row[x] = (unsigned char)c;
    }
}

/* ------------------------------------------------- the city and the sleigh ---- */
/* A night city to fly over: towers standing on a ground plane below the camera, each one a
   grid of lit windows, which at this size reads as a building far better than any outline
   would.  They are recycled from the back as we pass them, so the flight never ends. */

/* Seattle, side on and scrolling left, in two layers: a dim far one that creeps and a brighter
   near one that moves.  Flat silhouettes with lit windows, which is how a skyline at night
   actually reads, and far kinder to a 400-wide screen than the perspective city this replaces.
   kind: 0 plain, 1 stepped, 2 pyramid cap, 3 Needle, 4 Kingdome, 5 Columbia, 6 Rainier Tower. */
/* Seattle, composed the way the owner's silhouette has it rather than scattered: the Needle
   standing apart on the left, a treeline, then the downtown cluster packed shoulder to
   shoulder with Columbia Center the tallest thing in it -- taller than the Needle, which is
   the part I kept getting wrong -- then the stadium, then Rainier away on the right. */
static void build_city(void)
{
    static const struct { short x, w, h; unsigned char kind; } plan[] = {
        {   0, 44,  96, 3 },                                   /* the Space Needle, apart */
        {  54, 30,  26, 7 }, {  84, 34,  22, 7 },              /* the treeline under it */
        { 122, 26,  54, 1 }, { 150, 30,  72, 0 }, { 182, 22,  48, 0 },
        { 206, 28,  88, 1 }, { 236, 24,  62, 2 }, { 262, 32, 104, 1 },
        { 296, 34, 124, 5 },                                   /* Columbia Center, tallest */
        { 332, 22,  70, 2 }, { 356, 30,  96, 0 },              /* a capped tower, then a plain slab */
        { 388, 26,  58, 0 }, { 416, 30,  78, 6 }, { 448, 24,  44, 1 },
        { 474, 96,  34, 4 },                                   /* the stadium */
        { 578, 26,  40, 0 }, { 606, 30,  30, 7 }               /* and out to the trees again */
    };
    int i, n = (int)(sizeof plan / sizeof plan[0]);
    for (i = 0; i < NBLD; i++) {
        int far_ = i >= n;
        /* The Needle and the two tallest towers belong on the far layer: they stand well back
           from the waterfront in life, and on the near layer they loomed over the foreground.
           Out there they scroll at a third the speed, sit higher against the horizon and take
           the darker shade, which is what reads as distance. */
        /* The Needle comes back to the front at the owner's word; only the two tallest
           towers stay out on the far layer. */
        if (!far_ && plan[i].kind != 3 && plan[i].h >= 112) far_ = 1;
        bld[i].layer = (unsigned char)far_;
        if (i < n) {                  /* keep planned landmarks when changing their layer */
            bld[i].x = plan[i].x; bld[i].w = plan[i].w;
            bld[i].h = plan[i].h; bld[i].kind = plan[i].kind;
        } else {                      /* the far row: low filler, to give the near one depth */
            int k = i - n;
            bld[i].x = (short)(k * 46 + (frnd() * 16));
            bld[i].w = (short)(20 + frnd() * 26);
            bld[i].h = (short)(16 + frnd() * 30);
            bld[i].kind = (short)(i % 3);
        }
        /* Three pixels apart.  Measured against the owner's own Sim City ROM, ours lit 2.7%
           of the skyline where the real one lights 8.9%, and the spacing was the reason --
           at four and five there were simply too few slots for any thinning of the skips to
           make up the difference. */
        bld[i].cols = (unsigned char)((bld[i].w - 4) / 3);
        bld[i].rows = (unsigned char)((bld[i].h - 6) / 3);
        bld[i].seed = (unsigned char)(frnd() * 255);
    }
    strip_len[0] = 652;
    strip_len[1] = (float)((NBLD - n) * 46);
}

/* Rainier and Baker, away behind the city.  They barely move -- a mountain forty miles off
   does not slide past the way a building does, and that difference is what sells the
   distance.  Rock is the dimmest city colour, the snowfields the pale end of the snow ramp. */
static int peak(float wx, float cx, float hw, float h)
{
    float d = wx - cx;
    if (d < 0) d = -d;
    if (d > hw) return 0;
    d = 1.0f - d / hw;
    return (int)(h * (d * d * 0.35f + d * 0.65f) * (1.0f + 0.35f * d * d * d));
}
static void draw_mountains(float off)
{
    int x;
    for (x = 0; x < TW; x++) {
        float wx = x + off;
        int hills = 9 + (int)(5 * sinf(wx * 0.011f) + 3 * sinf(wx * 0.027f + 1.7f));
        int rain = peak(wx, 600.0f, 430.0f, 46.0f);
        int bak  = peak(wx, 120.0f, 230.0f, 30.0f);
        int h = hills > rain ? hills : rain;
        int top, snow;
        if (bak > h) h = bak;
        top = MTN_BASE - h;
        snow = MTN_BASE - (int)(h * 0.70f);
        vfill(x, x + 1, top, MTN_BASE, P_CITY + 0);
        if (h > 24) {
            vfill(x, x + 1, top, snow, P_SNOW + 1);
            vfill(x, x + 1, top, top + 1, P_SNOW + 3);
        }
    }
}

/* The moon, showing through only where the curtains thin out. */
static void draw_moon(int cx, int cy)
{
    int x, y;
    for (y = -9; y <= 9; y++)
        for (x = -9; x <= 9; x++) {
            int px = cx + x, py = cy + y, d2 = x * x + y * y;
            if (d2 > 81 || px < 0 || py < 0 || px >= TW || py >= TH) continue;
            if (fb[py * TW + px] > P_PLASMA + 16) continue;
            {   static const signed char m[5][3] = {{-3,-3,3},{2,-4,2},{4,2,3},{-4,3,2},{0,1,2}};
                int sh = d2 > 70 ? 5 : d2 > 46 ? 7 : d2 > 20 ? 9 : 10, k;
                for (k = 0; k < 5; k++) {
                    int dx = x - m[k][0], dy = y - m[k][1];
                    if (dx * dx + dy * dy <= m[k][2] * m[k][2]) { sh -= 3; break; }
                }
                if (sh < 2) sh = 2;
                fb[py * TW + px] = (unsigned char)(P_SNOW + sh);
            }
        }
}

/* a stand of firs along the waterfront, as the silhouette has them */
static void draw_trees(int x0, int w, int base, int c)
{
    int i, x;
    vfill(x0, x0 + w, base - 4, base, c);       /* continuous undergrowth at the feet */
    for (i = 0, x = x0; x < x0 + w; i++, x += 7 + (i % 3) * 3) {
        int th = 13 + (i % 4) * 5, k;
        for (k = 0; k < th; k++) {
            int hw = 1 + (k * 5) / th;
            vfill(x - hw, x + hw + 1, base - th + k, base - th + k + 1, c);
        }
    }
}

/* The Space Needle, measured off the owner's silhouette rather than guessed at.  Half-widths
   in thousandths of the tower's full height, every 2% down from the tip -- so the proportions
   are the real ones and cannot drift.  What this fixed: the saucer was half again too wide
   (it is 0.157 of the height at its brim, not 0.24) and the legs were nearly double what they
   should be at top and foot (0.082, not 0.14), which made an hourglass far too flared. */
static const unsigned char needle_prof[51] = {
      5,  5,  5,  5,  5,  6,  44, 57, 48, 99,      /*  0-18%  spire, dome, saucer rising */
    157,153,139,130,130, 82,  79, 76, 72, 68,      /* 20-38%  the brim, then the legs begin */
     64, 59, 56, 52, 48,  46, 42, 40, 39, 37,      /* 40-58%  narrowing to the waist */
     38, 38, 40, 41, 43,  45, 47, 48, 51, 52,      /* 60-78%  and splaying out again */
     55, 57, 59, 62, 64,  67, 70, 73, 77, 82, 82   /* 80-100% to the feet */
};
static int needle_half(int h, float u)          /* u: 0 at the tip, 1 at the ground */
{
    float f = u * 50.0f;
    int i = (int)f;
    if (i < 0) i = 0;
    if (i > 49) i = 49;
    return (int)((needle_prof[i] + (needle_prof[i + 1] - needle_prof[i]) * (f - i)) * h / 1000.0f + 0.5f);
}
static void draw_needle(int x, int base, int c, int lit)
{
    /* Pale concrete, drawn out of the snow ramp so it reads light against the sky.  Two
       pixels to a leg and three to the core: at three and five it looked like a mast.
       The head is a stack of discs rather than one mass -- a cap, a neck, a narrow disc, the
       wide ribbed brim, a flange beneath it -- which is what the owner's line art shows, and
       the feet flare out and are cross-braced. */
    static const struct { unsigned char at, hw, kind; } head[] = {
        { 13,  5, 0 }, { 15,  8, 0 }, { 17,  9, 1 },   /* the cap, lit */
        { 18,  5, 2 }, { 19,  6, 2 },                  /* the neck under it */
        { 20, 12, 0 }, { 21, 14, 0 },                  /* a narrow disc */
        { 22, 15, 3 }, { 23, 16, 3 }, { 24, 16, 3 },   /* the wide brim, ribbed */
        { 26, 13, 2 }, { 27,  9, 2 }, { 28,  5, 2 }    /* the flange beneath */
    };
    int h = 88, top = base - h, k, j;
    int pale = P_SNOW + 4, edge = P_SNOW + 6, shade = P_SNOW + 2, dark = P_CITY + 1;
    (void)c;
    for (k = 0; k < h; k++) {
        int y = top + k, pc = k * 100 / (h - 1), hw;
        if (pc < 13) {              /* the spire, with the aircraft lamp burning at its tip */
            if (k < 3) {
                /* An obstruction lamp does not shimmer: it swells, holds, and dies right
                   down to dark, about once every four seconds.  Raising a sine to a power
                   keeps the long dark part and the soft rise of a filament lamp. */
                float ph_ = (float)now_seconds() * 1.57f;
                float w_ = 0.5f + 0.5f * sinf(ph_);
                int g = P_BAUBLE + 2 + (int)(2.9f * w_ * w_ * w_);
                vfill(x - (k == 1), x + 1 + (k == 1), y, y + 1, g);
            } else vfill(x, x + 1, y, y + 1, pale);
            continue;
        }
        if (pc <= 28) {                                 /* the head, layer by layer */
            for (j = 0; j < (int)(sizeof head / sizeof head[0]); j++) if (pc <= head[j].at) break;
            if (j >= (int)(sizeof head / sizeof head[0])) j--;
            hw = head[j].hw * h / 88;
            vfill(x - hw, x + hw + 1, y, y + 1,
                  head[j].kind == 1 ? lit : head[j].kind == 2 ? shade : pale);
            if (head[j].kind == 0 || head[j].kind == 3)
                { vfill(x - hw, x - hw + 1, y, y + 1, edge); vfill(x + hw, x + hw + 1, y, y + 1, edge); }
            if (head[j].kind == 3)                      /* the ribs under the brim */
                for (; hw > 1; hw -= 4) {
                    vfill(x - hw, x - hw + 1, y, y + 1, dark);
                    vfill(x + hw, x + hw + 1, y, y + 1, dark);
                }
            continue;
        }
        hw = needle_half(h, k / (float)(h - 1));        /* the legs, and the core between */
        vfill(x - hw, x - hw + 2, y, y + 1, pale);
        vfill(x + hw - 1, x + hw + 1, y, y + 1, pale);
        if (pc < 80) {
            vfill(x - 1, x + 2, y, y + 1, dark);
            if ((k % 11) < 5) vfill(x, x + 1, y, y + 1, lit);
        } else if ((pc - 80) % 7 < 2) {                 /* cross-bracing down at the feet */
            vfill(x - hw, x + hw + 1, y, y + 1, shade);
        }
    }
    {   /* the pavilion platform, four fifths of the way down */
        int py = top + h * 80 / 100, hw = needle_half(h, 0.80f) + 7;
        vfill(x - hw, x + hw + 1, py, py + 1, edge);
        vfill(x - hw + 1, x + hw, py + 1, py + 3, pale);
    }
}

/* The Kingdome: a wide shallow concrete dome on a ring wall, ribbed. */
static void draw_dome(int x, int base, int c, int lit)
{
    /* The Kingdome, from the photograph.  Three things make it itself: the shell is broad
       wedge panels divided by ribs, not a smooth cap; the rim scallops, because each panel
       hangs lower in its middle than at the ribs either side; and the sides are open
       concourse decks on columns, with the ramps giving the deck lines a gentle undulation,
       rather than a solid wall. */
    const int r = 48, rise = 17, deck = 15, NP = 20;
    int px, k;
    int rim = base - deck;
    /* The shell is a shallow cap cut from a big sphere, not a half-ellipse.  An ellipse holds
       its height almost to the edge and then falls away vertically, which gave a bulging roof
       that dropped off a cliff at the sides; the real shell comes down steadily and meets the
       rim at about 37 degrees.  R is the radius of the sphere this cap comes off. */
    float R = (r * (float)r + rise * (float)rise) / (2.0f * rise);
    for (px = -r; px <= r; px++) {
        float u = px / (float)r, th, fp, f, top, dip, sq;
        int y0, y1, rib;
        if (u > 0.999f || u < -0.999f) continue;
        sq = sqrtf(1.0f - u * u);
        th = asinf(u);
        fp = (th / 3.14159f + 0.5f) * NP;
        f = fp - (int)fp;
        top = sqrtf(R * R - (float)px * px) - (R - rise);
        dip = sinf(f * 3.14159f) * 3.0f * sqrtf(1.0f - u * u * 0.55f) * (sq > 0 ? 1.0f : 1.0f);
        y0 = (int)(rim - top); y1 = (int)(rim + dip);
        rib = f < 0.14f || f > 0.86f;
        vfill(x + px, x + px + 1, y0, y1, rib ? c : c + 1);
        if (!rib) vfill(x + px, x + px + 1, y0, y0 + 1, c);
    }
    for (k = 0; k < 3; k++) {
        /* The ramps spiral round the outside, so the deck lines swoop up and down rather than
           running level.  The phase goes by azimuth, not by screen x, so the waves crowd
           together towards the edges the way they really do on a round building. */
        int dy = rim + 2 + k * 5;
        for (px = -r + 2; px <= r - 2; px++) {
            float u = px / (float)r;
            int wob = (int)(sinf(asinf(u) * 6.0f + k * 0.5f) * 3.2f);
            vfill(x + px, x + px + 1, dy + wob, dy + wob + 2, c);
            if (k < 2 && (px + r) % 9 < 2)
                vfill(x + px, x + px + 1, dy + wob + 2, dy + wob + 6, c - 1 < 0 ? c : c - 1);
        }
    }
    for (k = -4; k <= 4; k++)               /* lit inside, between the columns */
        vfill(x + k * 10 - 1, x + k * 10 + 1, rim + 3, rim + 5, lit);
    vfill(x - r - 4, x + r + 5, base - 2, base, c);          /* the apron it stands on */
}

static void draw_columbia(int x, int base, int w, int c, int lit, unsigned seed)
{
    int t, r, cc, left = x - w / 2;
    for (t = 0; t < 3; t++) {
        int a = left + t * w / 3, b = left + (t + 1) * w / 3;
        int top = base - 128 + t * 16;
        /* Three adjoining shafts, each with its own crown and a shadowed return. */
        vfill(a, b, top + 3, base, c);
        vfill(a + 1, b - 1, top, top + 3, c);
        vfill(b - 2, b, top + 3, base, c - 1);
        for (r = 0; top + 6 + r * 4 < base - 3; r++) {
            unsigned floor_ = (seed + (r / 3) * 37) * 2654435761u;
            if ((r + seed) % 7 == 0 || (floor_ >> 28) < 5) continue;
            for (cc = 0; a + 2 + cc * 3 < b - 2; cc++) {
                unsigned hs = (seed + t * 31 + (r / 3) * 37 + cc * 101) * 2654435761u;
                int wx = a + 2 + cc * 3, wy = top + 6 + r * 4;
                if ((hs >> 28) < 4) continue;
                vfill(wx, wx + 1, wy, wy + 2, lit - (int)((hs >> 26) & 1));
            }
        }
    }
}

/* Rainier Tower, standing on its inverted pedestal. */
static void draw_rainier_t(int x, int base, int w, int c, int lit, unsigned seed)
{
    int k, r, cc, top = base - 96;
    for (k = 0; k < 30; k++) {                               /* the pedestal, flaring upward */
        int hw = (int)(6 + (w / 2 - 6) * (k / 29.0f));
        vfill(x - hw, x + hw + 1, base - k, base - k + 1, c);
    }
    vfill(x - w / 2, x + w / 2 + 1, top, base - 29, c);
    vfill(x + w / 2 - 4, x + w / 2 + 1, top, base - 29, c - 1);
    for (r = 0; r < (base - 33 - top) / 5; r++) {
        unsigned floor_ = (seed + (r / 3) * 41) * 2654435761u;
        if ((r + seed) % 6 == 0 || (floor_ >> 28) < 4) continue;
        for (cc = 0; cc < (w - 4) / 4; cc++) {
            unsigned hs = (seed + (r / 3) * 41 + cc * 97) * 2654435761u;
            int wx = x - w / 2 + 2 + cc * 4, wy = top + 4 + r * 5;
            if ((hs >> 28) < 5 && cc != 0) continue;
            vfill(wx, wx + 2, wy, wy + 2, lit - (cc == (w - 4) / 4 - 1));
        }
    }
}

/* Elliott Bay in the foreground: deep blue water with the city shimmering in it, and a
   Washington State ferry crossing, lit up.  The reflection is the skyline itself sampled back
   out of the buffer and smeared downward with a sideways wobble, which is what water does to
   a light; it costs one pass over forty rows. */
static void draw_ferry(int fx, int fy)
{
    /* A Washington State boat is symmetrical: she is double-ended, so she has a pilot house
       at each end and no bow or stern to tell apart, and her profile steps inward as it goes
       up -- long low hull, a shorter passenger deck with windows the whole way along, a
       shorter top deck above that.  A funnel and one wheelhouse amidships is a ship, but it
       is not one of these. */
    const int L = 132, H2 = 7;
    int x, k;
    int hull = P_SNOW + 1, white = P_SNOW + 7, win = P_WIN + 7;
    int dk = P_CITY + 0, grn = P_BAUBLE + 2 * 6 + 4, red = P_BAUBLE + 0 * 6 + 4;
    for (k = 0; k < H2; k++) {              /* the hull, drawn in to a point at both ends */
        int in = k < 3 ? 0 : (k - 2) * 4;
        vfill(fx + in, fx + L - in, fy + 8 + k, fy + 9 + k, k < 5 ? hull : dk);
    }
    vfill(fx, fx + L, fy + 7, fy + 8, white);               /* the deck edge catching light */
    vfill(fx + 9, fx + L - 9, fy + 1, fy + 7, white);       /* the passenger deck */
    for (x = 0; x < L - 26; x += 6)                         /* windows the whole way along */
        vfill(fx + 13 + x, fx + 16 + x, fy + 3, fy + 6, win);
    vfill(fx + 26, fx + L - 26, fy - 5, fy + 1, white);      /* the top deck, shorter again */
    for (x = 0; x < L - 60; x += 7)
        vfill(fx + 30 + x, fx + 33 + x, fy - 3, fy - 1, win);
    for (k = 0; k < 2; k++) {               /* a pilot house at each end of the top deck */
        int px = k ? fx + L - 42 : fx + 26;
        vfill(px, px + 16, fy - 11, fy - 5, white);
        vfill(px + 3, px + 13, fy - 9, fy - 7, win);
        vfill(px + 7, px + 9, fy - 14, fy - 11, white);      /* her mast */
        vfill(px + 7, px + 9, fy - 16, fy - 14, k ? grn : red);
    }
    vfill(fx + 2, fx + 5, fy + 4, fy + 6, red);             /* and her running lights */
    vfill(fx + L - 5, fx + L - 2, fy + 4, fy + 6, grn);
    for (k = 0; k < 4; k++) {               /* a wake trailing away behind her */
        int wx = fx - 10 - k * 9;
        vfill(wx, wx + 7 - k, fy + 13 + k, fy + 14 + k, P_SEA + 3);
    }
}

static void draw_waterfront(float off, float t)
{
    static unsigned char lit_col[TW];       /* how many rows this column keeps a reflection */
    int x, y, k;
    memset(lit_col, 0, sizeof lit_col);
    vfill(0, TW, SEA_Y, TH, P_SEA + 0);                     /* the bay */
    /* Reflections, broken up.  A light on the far shore does not lay an unbroken bar down the
       water: the swell chops it into a ladder of dashes that wanders from side to side and
       gets shorter the further the light is from you.  Drawn as unbroken columns it read as
       vertical scratches, which is what it looked like. */
    for (x = 0; x < TW; x++) {
        int src = lit_col[x];
        if (!src) continue;
        {
            int len = 10 + (src & 7) * 3, q;
            for (q = 0; q < len; q++) {
                int yy = SEA_Y + 1 + q;
                float w = sinf(q * 0.9f + x * 0.21f + t * 2.3f)
                        + 0.5f * sinf(q * 2.1f - t * 1.7f + x * 0.07f);
                int wx = x + (int)(w * (1.4f + q * 0.16f));
                if (yy >= TH || wx < 0 || wx >= TW) continue;
                /* the gaps: where the swell tips away, the light simply is not there */
                if (sinf(q * 1.6f + x * 0.11f - t * 2.9f) < -0.15f) continue;
                fb[yy * TW + wx] = (unsigned char)(q < len / 3 ? src : P_SEA + 3);
                if (q < len / 4 && wx + 1 < TW)
                    fb[yy * TW + wx + 1] = (unsigned char)(P_SEA + 2);
            }
        }
    }

    /* Ripples with a shape to them: each one is a shallow arc, brighter along its crest and
       dark in its trough, drifting at its own speed.  Flat dashes read as a dotted line. */
    for (k = 0; k < 7; k++) {
        int yy = SEA_Y + 3 + k * 6;
        float ph = off * (0.30f + k * 0.07f) + k * 53.0f;
        int j;
        for (j = 0; j < 4; j++) {
            int wx = (int)(fmodf(ph + j * 113.0f + sinf(t * 0.6f + k + j) * 20.0f,
                                 (float)(TW + 140))) - 70;
            int ww = 22 + ((k * 11 + j * 17) % 40), q;
            for (q = 0; q < ww; q++) {
                int bow = (int)(sinf(q * 3.1416f / ww) * 2.2f);
                int px = wx + q;
                if (px < 0 || px >= TW || yy - bow < SEA_Y || yy - bow >= TH) continue;
                fb[(yy - bow) * TW + px] = (unsigned char)(P_SEA + (k < 3 ? 3 : 2));
                if (yy - bow + 1 < TH)
                    fb[(yy - bow + 1) * TW + px] = (unsigned char)(P_SEA + 1);
            }
        }
    }
    /* The piers do not move.  They were scrolling at 0.55 while the city ran at 1.0, so the
       waterfront slid about underneath its own skyline.  They are fixed to the shore now, and
       they sit low enough and are spaced wide enough not to stand in front of the Kingdome. */
    {
        static const short pierx[3] = {18, 168, 300};
        for (k = 0; k < 3; k++) {
            int px = pierx[k];
            vfill(px, px + 86, SEA_Y - 3, SEA_Y + 1, P_CITY + 3);
            vfill(px, px + 86, SEA_Y - 8, SEA_Y - 3, P_CITY + 4);
            for (x = 0; x < 86; x += 14) vfill(px + x, px + x + 2, SEA_Y, SEA_Y + 10, P_CITY + 1);
            for (x = 7; x < 78; x += 22) vfill(px + x, px + x + 4, SEA_Y - 7, SEA_Y - 5, P_WIN + 5);
        }
    }
    {   /* the ferry, crossing in the foreground */
        int fx = (int)(TW + 130 - fmodf(off * 0.30f, TW + 280.0f));
        draw_ferry(fx, SEA_Y + 14);
        for (y = 0; y < 10; y++) {                          /* its lights, running in the water */
            int wob = (int)(sinf(y * 0.5f + t * 3.1f) * 2.4f);
            for (x = 0; x < 100; x += 6) {
                int px = fx + 13 + x + wob;
                if (px < 0 || px >= TW || SEA_Y + 31 + y >= TH) continue;
                fb[(SEA_Y + 31 + y) * TW + px] = (unsigned char)(P_WIN + (y < 4 ? 3 : 1));
            }
        }
    }
}

/* Santa, his sleigh and two of the team, as a cloud of voxels, built once. */
static void put(int x, int y, int z, int c)
{
    if (nvox >= NVOX) return;
    vox[nvox].x = (signed char)x; vox[nvox].y = (signed char)y;
    vox[nvox].z = (signed char)z; vox[nvox].c = (unsigned char)c;
    nvox++;
}
static void build_sleigh(void)
{
    /* Built at twice the old size, because the voxels are single pixels now: at the old scale
       a reindeer was seven pixels long and read as a brown smudge.  Bodies are drawn as shells
       -- top and two sides -- rather than solid, since nothing inside is ever seen and the
       budget is better spent on there being six of them.  He flies right to left, so the
       model is mirrored at the end and the team ends up in front, pulling. */
    int x, y, z, i;
    nvox = 0;
    for (x = -14; x <= 8; x++) {                        /* the sleigh: floor and two sides */
        for (z = -6; z <= 6; z += 12) {
            int h = x < -8 ? 8 : x < 0 ? 6 : 4;
            for (y = 0; y <= h; y++) put(x, y, z, P_SNTA + 1);
            put(x, h, z, P_SNTA + 6);                   /* a gold rail along the top */
        }
        for (z = -6; z <= 6; z++) put(x, 0, z, P_SNTA + 1);
    }
    for (y = 1; y <= 10; y++) for (z = -6; z <= 6; z++) put(-14, y, z, P_SNTA + 1);
    for (y = 10; y <= 14; y++) for (z = -6; z <= 6; z++)   /* the back curling over */
        put(-14 - (y - 9), y, z, y == 14 ? P_SNTA + 6 : P_SNTA + 1);
    for (x = -18; x <= 12; x++) {                       /* runners, curling up at the front */
        int yy = x >= 8 ? -2 + (x - 7) : -2;
        put(x, yy, -6, P_SNTA + 6); put(x, yy, 6, P_SNTA + 6);
    }
    for (x = -12; x <= -7; x++)                         /* the sack of toys, aft */
        for (z = -4; z <= 4; z++) { put(x, 6, z, P_SNTA + 4); if (z == -4 || z == 4) { put(x, 4, z, P_SNTA + 4); put(x, 5, z, P_SNTA + 4); } }
    for (y = 1; y <= 6; y++) for (z = -4; z <= 4; z++)  /* his coat */
        if (y > 4 || z == -4 || z == 4) put(-2, y, z, P_SNTA);
    for (z = -4; z <= 4; z++) put(-2, 4, z, P_SNTA + 2);   /* his belt */
    for (z = -3; z <= 3; z++) {
        put(-2, 8, z, P_SNTA + 3); put(-2, 9, z, P_SNTA + 3);   /* his face */
        put(0, 8, z, P_SNTA + 2); put(-1, 7, z, P_SNTA + 2);    /* his beard */
        put(-2, 10, z, P_SNTA); put(-3, 11, z, P_SNTA);         /* his hat */
    }
    put(-5, 11, 0, P_SNTA); put(-6, 11, 0, P_SNTA + 2);
    for (x = -1; x <= 2; x++) put(x, 6, 4, P_SNTA);     /* an arm on the reins */
    for (i = 0; i < 6; i++) {
        int lead = (i == 5);
        /* The far file is staggered half a length down the traces.  Dead abreast, each pair
           hid behind the other and a team of six read as a team of three. */
        int bz = (i & 1) ? 6 : -6;
        int bx = 24 + (i / 2) * 22 + ((i & 1) ? 11 : 0) + (lead ? 8 : 0);
        for (x = bx; x <= bx + 13; x++) {               /* a reindeer, as a shell */
            for (z = bz - 2; z <= bz + 2; z++) put(x, 4, z, P_SNTA + 4);
            put(x, 2, bz - 2, P_SNTA + 4); put(x, 3, bz - 2, P_SNTA + 4);
            put(x, 2, bz + 2, P_SNTA + 4); put(x, 3, bz + 2, P_SNTA + 4);
        }
        for (x = bx; x <= bx + 13; x += 13)             /* fore and hind legs */
            for (y = -2; y <= 1; y++) { put(x, y, bz - 2, P_SNTA + 5); put(x, y, bz + 2, P_SNTA + 5); }
        for (y = 4; y <= 8; y++) put(bx + 15, y, bz, P_SNTA + 4);       /* neck */
        for (x = bx + 14; x <= bx + 18; x++) put(x, 9, bz, P_SNTA + 4); /* head */
        for (x = bx + 15; x <= bx + 19; x++) put(x, 8, bz, P_SNTA + 4);
        put(bx + 20, 8, bz, P_SNTA + 3);                                /* muzzle */
        for (y = 10; y <= 13; y++) {                                    /* antlers */
            put(bx + 15, y, bz - 2, P_SNTA + 5); put(bx + 15, y, bz + 2, P_SNTA + 5);
        }
        for (x = bx + 16; x <= bx + 18; x++) { put(x, 13, bz - 3, P_SNTA + 5); put(x, 13, bz + 3, P_SNTA + 5); }
        if (lead) { put(bx + 21, 8, bz, P_SNTA); put(bx + 22, 8, bz, P_SNTA); }   /* the nose */
    }
    for (i = 0; i < 2; i++) {                           /* one trace down each file */
        int bz = i ? 6 : -6;
        for (x = 12; x < 92; x += 6) put(x, 5, bz, P_SNTA + 5);
    }
    for (i = 0; i < nvox; i++) vox[i].x = (signed char)(-vox[i].x);
}


/* PRESS ENTER as a cloud of points on a plane, so it can be turned and rippled in 3D the way
   a vector title was: one point per lit pixel of the letters, taken off the font once. */
static void dilate(unsigned char *dst, const unsigned char *src, int w, int h)
{
    int x, y, dx, dy;
    memset(dst, 0, (size_t)w * h);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            if (!src[y * w + x]) continue;
            for (dy = -1; dy <= 1; dy++)
                for (dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < w && ny < h) dst[ny * w + nx] = 1;
                }
        }
}

static void build_press(void)
{
    int r, b;
    mask_text(pemsk, 96, 96, 16, "PRESS ENTER");
    for (r = 0; r < 16; r++)
        for (b = 0; b < 96; b++)
            if (pemsk[r * 96 + b] && npe < NPE) {
                pe[npe].x = b - 48.0f;
                pe[npe].y = r - 8.0f;
                npe++;
            }
}

/* the greet line, drawn small and straight into the buffer a character at a time */
static void small_text(int x, int y, const char *s, int c)
{
    int r, b;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font8 + (unsigned char)*s * 8;
        if (x > TW || x < -8) continue;
        for (r = 0; r < 8; r++)
            for (b = 0; b < 8; b++)
                if ((g[r] & (0x80 >> b)) && x + b >= 0 && x + b < TW && y + r >= 0 && y + r < TH)
                    fb[(y + r) * TW + x + b] = (unsigned char)c;
    }
}

/* --------------------------------------------------------------- the run ---- */
/* Carol of the Bells.  Six eighths to the bar, twenty bars; the melody and the chords under
   it are the song book's, transcribed into the little synthesiser the games use (games.c),
   which costs the floppy the length of these strings and nothing else. */
static const char *const T_LEAD =
    "C5 -- B4 C5 A4 -- C5 -- B4 C5 A4 -- C5 -- B4 C5 A4 -- C5 -- B4 C5 A4 -- "
    "E5 -- D5 E5 C5 -- E5 -- D5 E5 C5 -- E5 -- D5 E5 C5 -- E5 -- D5 E5 C5 -- "
    "A5 -- G5 F5 E5 -- D5 -- C5 B4 A4 -- A5 -- G5 F5 E5 -- D5 -- C5 B4 A4 -- "
    "A4 B4 C5 D5 E5 F5 G5 -- F5 -- E5 -- F5 E5 D5 C5 B4 A4 E5 -- -- -- -- -- "
    "C5 -- B4 C5 A4 -- C5 -- B4 C5 A4 -- C5 -- B4 C5 A4 -- A4 -- -- -- -- -- ";
static const char *const T_HARM =
    ".. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. .. "
    "A4 -- -- -- A4 -- A4 -- -- -- A4 -- A4 -- -- -- A4 -- A4 -- -- -- A4 -- "
    "C5 -- -- -- C5 -- B4 -- -- -- A4 -- C5 -- -- -- C5 -- B4 -- -- -- A4 -- "
    "C5 -- -- -- C5 -- B4 -- D5 -- C5 -- A4 -- -- -- .. .. B4 -- -- -- -- -- "
    "E5 -- D5 E5 C5 -- E5 -- D5 E5 C5 -- E5 -- D5 E5 C5 -- C5 -- -- -- -- -- ";
static const char *const T_BASS =
    "A2 -- A3 -- E3 -- G2 -- G3 -- D3 -- F2 -- F3 -- C3 -- E2 -- E3 -- B2 -- "
    "A2 -- A3 -- E3 -- G2 -- G3 -- D3 -- F2 -- F3 -- C3 -- E2 -- E3 -- B2 -- "
    "A2 -- E3 -- A3 -- D3 -- A3 -- D3 -- A2 -- E3 -- A3 -- E2 -- B2 -- E3 -- "
    "A2 -- E3 -- A3 -- C3 -- G3 -- C4 -- D3 -- A3 -- D3 -- E2 -- B2 -- E3 -- "
    "A2 -- A3 -- E3 -- G2 -- G3 -- D3 -- F2 -- C3 -- F3 -- A2 -- E3 -- A2 -- ";
static const char *const T_DRUM = "k.h.s.";

void gmus_play(const char *lead, const char *harm, const char *bass, const char *drum, int bpm, int loop);
void gmus_stop(void);

/* Once the carol has run its course the screen holds, and the tapes take over: a side at a
   time, chosen at random from everything the program has, until somebody presses a key.  The
   talking tape is left out of the draw -- it is a voice, not music. */
static void title_music_next(void)
{
    int usable[NUM_TAPES], n = 0, i;
    for (i = 0; i < NUM_TAPES; i++)
        if (i != 8 && music_tape_used(i)) usable[n++] = i;
    if (!n) return;
    i = (int)(frnd() * n);
    if (i >= n) i = n - 1;
    music_load_side(usable[i], frnd() < 0.5f ? 0 : 1);
    music_play(1);
}

#define BPM   98                      /* the tempo of the owner's reference, 98 in 4/4 */
#define STEP  (30.0 / BPM)              /* one eighth note, 0.1875s */
#define BAR   (6 * STEP)                /* 1.125s */
#define TEND  (20 * BAR)                /* 22.5s of music */
/* How long the title tune runs, read from the tune itself.
   This was a constant, and when the tune grew from 17 bars to 97 the constant stayed at the
   old 41.6 s -- so the music jumped back to the start every 41.6 s and the rondo never got
   past its first carol.  Nobody could see that in the code; it took listening to it.  A
   number that has to be kept in step with a file by hand will drift from it again, so this
   walks the tune's own delta times and adds them up.  Measured against the 97-bar tune it
   gives 237.55 s, which is what the hand-computed constant was. */
static double tune_seconds(const char *asset)
{
    const Asset *a_ = dat_find(asset);
    const unsigned char *m;
    unsigned long i, end, tlen, len, v;
    unsigned long div, usec = 500000;
    double secs = 0;
    int st = 0, b;
    if (!a_ || !a_->pix) return 237.55;
    m = a_->pix;
    len = (unsigned long)a_->w * a_->h;
    if (len < 23 || m[0] != 'M' || m[1] != 'T' || m[2] != 'h' || m[3] != 'd') return 237.55;
    div = ((unsigned long)m[12] << 8) | m[13];
    if (!div || (div & 0x8000)) return 237.55;          /* SMPTE timing: not ours */
    i = 14;
    if (m[i] != 'M' || m[i+1] != 'T' || m[i+2] != 'r' || m[i+3] != 'k') return 237.55;
    tlen = ((unsigned long)m[i+4] << 24) | ((unsigned long)m[i+5] << 16) |
           ((unsigned long)m[i+6] << 8) | m[i+7];
    i += 8;
    end = i + tlen;
    if (end > len) end = len;
    while (i < end) {
        v = 0;
        do { b = m[i++]; v = (v << 7) | (b & 0x7F); } while ((b & 0x80) && i < end);
        secs += (double)v * ((double)usec / 1000000.0) / (double)div;
        if (i >= end) break;
        b = m[i];
        if (b & 0x80) { st = b; i++; } else b = st;
        if (b == 0xFF) {
            int mt = m[i++];
            unsigned long ln = 0;
            do { int c = m[i++]; ln = (ln << 7) | (c & 0x7F); if (!(c & 0x80)) break; } while (i < end);
            if (mt == 0x51 && i + 2 < end)
                usec = ((unsigned long)m[i] << 16) | ((unsigned long)m[i+1] << 8) | m[i+2];
            i += ln;
        } else if (b == 0xF0 || b == 0xF7) {
            unsigned long ln = 0;
            do { int c = m[i++]; ln = (ln << 7) | (c & 0x7F); if (!(c & 0x80)) break; } while (i < end);
            i += ln;
        } else {
            i += ((b & 0xF0) == 0xC0 || (b & 0xF0) == 0xD0) ? 1 : 2;
        }
    }
    return secs > 1.0 ? secs : 237.55;
}

/* The chip tune is stepped by fm_tick() from src/fm.c, called between the slow parts of a
   frame.  I had a version of this here that called fm_service several times in a row, which
   did nothing at all: fm_service advances by the real time since its last call, not to the
   position it is handed, so the first call played everything due and the other three played
   silence.  Measured by the music session: 16.8 ms of jump per half-second that way, 1.4 ms
   with real elapsed time between the calls. */

static int skipped(double t)
{
    /* In the browser you have to click the canvas to start js-dos and give it focus, and that
       very click was still registered as "pressed" when the title came up -- so the intro was
       dismissed before a single frame of it was seen, and the whole title screen was invisible
       on the web.  Two guards: nothing counts for the first moment, and the button has to be
       seen up before a press counts, so a click that was already down cannot skip anything. */
    static int armed = 0;
    if (t < 1.2) { if (kbhit()) getch(); mouse_poll(); return 0; }
    if (kbhit()) { getch(); return 1; }
    mouse_poll();
    if (!mouse.pressed) { armed = 1; return 0; }
    return armed;
}

void title_run(int shots)
{
    double t0, t, tshot = 0, fade0 = -1, tprev = 0;
    double tune_secs = 237.55, use_mod = 0;
    int shot = 0, i, running = 1, handed = 0, was_mute, use_fm;
    Rect full = {0, 0, SCR_W, SCR_H};

    build_palette();
    build_tree();
    for (i = 0; i < 1024; i++) sintab[i] = (short)(sinf(i * 6.2831853f / 1024) * 1024);
    mask_text(msk, 128, 128, 16, "MERRY CHRISTMAS");
    ta_zoom2(msk2, 256, msk, 128, 16);                  /* 256x32 of chunky 2x pixels */
    build_press();
    build_city();
    build_sleigh();
    mask_text(mskb, 64, 64, 16, "2026");                /* the year, doubled twice over */
    ta_zoom2(mskb2, 128, mskb, 64, 16);
    ta_zoom2(mskb3, 256, mskb2, 128, 32);               /* 256x64, the glyphs 4x */
    dilate(msk2o, msk2, 256, 32);                       /* a black edge round both */
    dilate(mskb3o, mskb3, 256, 64);

    memset(fb, 0, sizeof fb);
    memset(back, 0, (size_t)SCR_W * SCR_H);
    send_palette(0);
    vid_present(&full);
    /* The mixer starts muted: actl.mute follows the deck's power switch, and the deck has not
       been opened yet, so everything the title played went nowhere.  Turn it on for ourselves
       and put it back as it was, so the room still begins with the deck off. */
    was_mute = actl.mute;
    actl.mute = 0;
    /* The owner's own MIDI, arranged for the chip, when there is a card to play it on and the
       settings are not set to the little synthesiser; the carol on that synthesiser otherwise,
       so a machine with no OPL still gets music rather than silence. */
    /* Two tunes take turns.  One is the owner's MIDI on the chip; the other is a tracker
       module built from the SNES dump, which rides in GIFT.DAT and so is only on his own
       disk -- music_title_start() returns 0 when it is not there, and then this falls back
       to the chip exactly as before.  Which one goes first is taken off the clock, so a
       machine that is only ever switched on once does not always hear the same one.
       While the module plays, nothing else may touch the mixer: no fm_service, no gmus. */
    {
        /* A real turn, kept in XMAS.CFG.  title_run is called once per launch, so nothing held
           in memory can alternate across starts -- the previous attempt flipped a static that
           never got a second chance, and seeded it from now_seconds(), which is time since the
           program started rather than time of day, so a machine that loads at the same speed
           every time got the same tune every time.  Where there is no saved value (the browser
           keeps nothing between visits) the clock decides afresh. */
        int turn = cfg.lasttune ? 0 : 1;
        /* The BIOS tick count at 0040:006C, which is ticks since midnight: it varies between
           starts and costs nothing.  time(NULL) would do as well but drags in libc's time
           machinery, and that cost very nearly four kilobytes -- enough to push the tape music
           off the floppy entirely. */
        if (cfg.lasttune < 0) turn = (int)((_farpeekl(_dos_ds, 0x46CUL) >> 2) & 1);
        use_mod = turn ? music_title_start() : 0;   /* 0 when the module is not on this disk */
        cfg.lasttune = use_mod ? 1 : 0;
        cfg_save();
    }
    use_fm = !use_mod && fm_ready() && dat_find("fm_title") != NULL;
    tune_secs = use_fm ? tune_seconds("fm_title") : 237.55;
    if (use_fm) fm_select("fm_title");
    else if (!use_mod) gmus_play(T_LEAD, T_HARM, T_BASS, T_DRUM, BPM, 0);
    for (i = 0; i < 4; i++) sb_update();
    now_reset();
    t0 = now_seconds();

    while (running) {
        float bright = 1, ang, formed, plasma_in, star_in, title_in;
        int np = 0, nb = 0, nbulb = 0, starx = -1, stary = -1;
        double dt;

        t = now_seconds() - t0;
        dt = t - tprev;
        if (dt < 0 || dt > 0.25) dt = 0.016;        /* a hitch must not jump the flight */
        tprev = t;
        if (fade0 < 0 && !shots && skipped(t)) fade0 = t;         /* pressed: fade down and go in */
        if (shots && t > TEND + 3.0 && fade0 < 0) fade0 = t;     /* the photo run does not wait */
        if (fade0 >= 0 && t - fade0 > 0.8) break;
        if (use_fm) fm_service(1, fmod(t, tune_secs), 1.0);   /* once, to keep position honest */
        /* The module loops itself inside music_render and wants no clock from us -- but it
           must also be said out loud that nothing else may be started.  Without this the
           branch below fell through on the module's turn, because use_fm is false then, and
           loaded a random tape about 35 seconds in; that tape's first module took the one
           module player away from the title and the tune changed mid-screen. */
        else if (use_mod) ;
        else if (t > TEND && !handed) { handed = 1; gmus_stop(); title_music_next(); }
        else if (handed && music_ended()) title_music_next();

        /* ---- where we are in the piece ---- */
        formed    = (float)((t - 4.0 * BAR) / (4.0 * BAR));         /* the fir gathers */
        plasma_in = (float)((t - 8.0 * BAR) / (2.0 * BAR));         /* the colour floods in */
        star_in   = (float)((t - 12.0 * BAR) / (1.0 * BAR));        /* the star catches */
        title_in  = (float)((t - 16.0 * BAR) / (1.5 * BAR));        /* the letters rise */
        formed = CLAMP01(formed);
        plasma_in = CLAMP01(plasma_in);
        star_in = CLAMP01(star_in);
        title_in = CLAMP01(title_in);
        formed = formed * formed * (3 - 2 * formed);                /* ease, so it settles */
        if (t < 1.0) bright = (float)t;
        if (fade0 >= 0) bright = (float)(1 - (t - fade0) / 0.8);

        /* ---- the sky: curtains of light hanging over the city ----
           A curtain is not a contour.  Summing two one-dimensional fields and bending the
           result through a palette -- which is how the plasma works, and how this started --
           can only ever draw closed shapes: it gave stripes, then blobs, then rings.  What an
           aurora actually is, is a sheet seen edge on: each column of sky has a curtain base
           and a brightness, the light is hardest along that lower edge and dies away upward.
           So the sky is drawn a column at a time, which is no dearer and is the right shape. */
        {
            float ph = (float)t * 0.42f;
            int x, y;
            memset(fb, 0, (size_t)TW * AUR_H);
            for (x = 0; x < TW; x++) {
                float wx = x * 0.055f + ph;
                /* The aurora is 27 ms of a 58 ms frame, so the notes cannot wait for the end
                   of it.  Every 32 columns measured 1.4 ms of jump against 5.6 without. */
                if ((x & 31) == 0) fm_tick();
                int c, bestb = 0, besth = 0;
                float besta = 0;
                for (c = 0; c < 5; c++) {
                    static const float f[5] = {0.47f, 0.79f, 1.21f, 1.7f, 2.4f};
                    static const float g[5] = {4.1f, 6.7f, 3.3f, 9.1f, 5.9f};
                    static const float sp[5] = {0.31f, -0.23f, 0.17f, -0.37f, 0.11f};
                    static const short b0[5] = {126, 104, 138, 92, 118};
                    static const short hh[5] = {96, 118, 74, 128, 88};
                    /* where this curtain exists at all: a broad hump, zero between humps */
                    float env = sinf(wx * f[c] + ph * sp[c] * 6.0f);
                    float ray, amp;
                    if (env <= 0.06f) continue;         /* wider bands: they start sooner */
                    env = (env - 0.06f) / 0.94f;
                    ray = 0.52f + 0.48f * sinf(wx * g[c] * 3.1f + ph * 2.0f);   /* its striations */
                    amp = env * env * ray;
                    if (amp <= besta) continue;
                    besta = amp;
                    bestb = b0[c] + (int)(13.0f * sinf(wx * 0.9f + ph * 1.3f));  /* the lower edge waves */
                    besth = hh[c];
                }
                if (besta <= 0.02f) continue;
                for (y = 0; y < besth; y++) {
                    int py = bestb - y;
                    float u, v;
                    if (py < 0) break;
                    if (py >= AUR_H) continue;
                    u = 1.0f - y / (float)besth;
                    v = besta * u * u * (y < 3 ? 0.45f + 0.18f * y : 1.0f);   /* crisp at the foot */
                    if (v > 1) v = 1;
                    /* Below this the curtain is not visible anyway, and painting it laid a
                       near-black value over the sky which then counted as "something is in
                       front" and swallowed every star behind it. */
                    if (v < 0.025f) continue;
                    fb[py * TW + x] = (unsigned char)(P_PLASMA + (int)(v * 62));
                }
            }
            memset(fb + (size_t)AUR_H * TW, 0, (size_t)(TH - AUR_H) * TW);
            /* the stars, scintillating, each on its own phase and through its own range */
            for (i = 0; i < n_star; i++) {
                /* gentler than it was: a real star shimmers, it does not blink */
                float a2 = (float)t * 0.9f + star[i].ph * 0.0246f;
                float tw2 = 0.86f + 0.14f * sinf(a2) * sinf(a2 * 2.3f);
                int lv = star[i].lo + (int)((star[i].hi - star[i].lo) * tw2);
                {   /* A curtain only hides a star once it is bright enough to: a faint one
                       is seen straight through, which is what it looks like from the ground. */
                    unsigned char was = fb[star[i].y * TW + star[i].x];
                    if (was >= P_PLASMA + 10 && was < P_PLASMA + 64) continue;
                    if (was && (was < P_PLASMA || was >= P_PLASMA + 64)) continue;
                    if (was) lv = lv > 1 ? lv - 1 : 0;      /* dimmed, not erased */
                }
                fb[star[i].y * TW + star[i].x] = (unsigned char)(star[i].base + lv);
            }
        }

        fm_tick();                              /* a step between each heavy pass */
        /* ---- the moon, then the mountains, then the city ---- */
        draw_moon(TW - 86 - (int)(fly_z * 0.012f) % (TW + 160), 54);
        draw_mountains(fly_z * 0.055f);
        {
            int L;
            fly_z += (float)dt * 26.0f;
            for (L = 1; L >= 0; L--) {              /* far layer first, so the near one sits over it */
                float speed = L ? 0.34f : 1.0f;
                int base = L ? 240 : 252, shade = L ? 2 : 5, win = L ? 2 : 6;
                /* Opaque ground belongs to each layer, before its buildings and windows. */
                vfill(0, TW, base, SEA_Y, P_CITY + shade);
                for (i = 0; i < NBLD; i++) {
                    float sx;
                    int copy;
                    if ((i & 3) == 0) fm_tick();        /* the city is another 15 ms */
                    if (bld[i].layer != L) continue;
                    sx = bld[i].x - fly_z * speed;
                    while (sx > 0) sx -= strip_len[L];
                    while (sx <= -strip_len[L]) sx += strip_len[L];
                    /* Both seam copies: even the stadium apron must leave the screen before
                       recycling.  A fixed -90 cutoff clipped its still-visible right edge. */
                    for (copy = 0; copy < 2; copy++, sx += strip_len[L]) {
                        int x0, x1, top, r, cc;
                        x0 = (int)sx; x1 = x0 + bld[i].w;
                        if (x1 < -8 || x0 > TW + 8) continue;
                        top = base - bld[i].h;
                        if (bld[i].kind == 7) { draw_trees(x0, bld[i].w, base, P_CITY + shade); continue; }
                        if (bld[i].kind == 3) { draw_needle(x0 + bld[i].w / 2, base, P_CITY + shade, P_WIN + win); continue; }
                        if (bld[i].kind == 4) { draw_dome(x0 + bld[i].w / 2, base, P_CITY + shade, P_WIN + win); continue; }
                        if (bld[i].kind == 5) { draw_columbia(x0 + bld[i].w / 2, base, bld[i].w, P_CITY + shade, P_WIN + win, bld[i].seed); continue; }
                        if (bld[i].kind == 6) { draw_rainier_t(x0 + bld[i].w / 2, base, bld[i].w, P_CITY + shade, P_WIN + win, bld[i].seed); continue; }
                        /* Use the same wall limits for masonry and windows.  No lights can float
                           outside a setback or pitched crown.  The narrow right face stays dark. */
                        for (r = top; r < base; r++) {
                            int in = 0, side;
                            if (bld[i].kind == 1) {
                                if (r < top + 4) in = 7;
                                else if (r < top + bld[i].h / 4) in = 4;
                                else if (r < top + bld[i].h / 2) in = 2;
                            } else if (bld[i].kind == 2 && r < top + bld[i].w / 2)
                                in = bld[i].w / 2 - (r - top);
                            side = x1 - in - (L ? 3 : 4);
                            if (side < x0 + in) side = x0 + in;
                            vfill(x0 + in, x1 - in, r, r + 1, P_CITY + shade);
                            vfill(side, x1 - in, r, r + 1, P_CITY + shade - 1);
                        }
                        /* Three marks taken from the owner's reference sheets, which is what makes
                           a tower of this era read as one rather than as a lit box: a brighter
                           strip of glazing running the full height a third of the way across, a
                           band of colour a little below the crown, and a mast with a lamp on it.
                           The tall ones get all three, the squat ones only the band. */
                        {
                            int tall = bld[i].h >= 46, g = x0 + 2 + bld[i].w / 3;
                            int bandy = top + (tall ? 6 : 4) + bld[i].h / 9;
                            /* The glazing is glass catching the sky, so it takes the palest of
                               the building blues -- in a window colour it came out beige and
                               read as a crack down the face. */
                            if (tall && g < x1 - 3)
                                vfill(g, g + 1, top + 5, base - 2, P_CITY + 7);
                            /* And the band is a row of coloured glass set inside the walls, one
                               pixel of it, on about half the towers.  Full width and two deep it
                               looked like paint. */
                            if (bld[i].w > 11 && (bld[i].seed & 3) < 2)
                                vfill(x0 + 4, x1 - 4, bandy, bandy + 1,
                                      P_BAUBLE + ((bld[i].seed & 4) ? 4 : 0) * 6 + 1);
                            if (tall) {
                                int mx = x0 + bld[i].w / 2;
                                vfill(mx, mx + 1, top - (L ? 4 : 6), top, P_CITY + shade + 1);
                                vfill(mx - 1, mx + 2, top - (L ? 5 : 7), top - (L ? 4 : 6),
                                      P_BAUBLE + 0 * 6 + 4);
                            }
                        }
                        /* Complete each building before the next occluder.  Queuing all windows
                           until after both layers made far offices shine through near walls. */
                        for (r = 0; r < bld[i].rows; r++) {
                            unsigned floor_ = (unsigned)(bld[i].seed + (r / 3) * 37) * 2654435761u;
                            if ((r + bld[i].seed) % 7 == 0 || (floor_ >> 28) < 4) continue;
                            for (cc = 0; cc < bld[i].cols; cc++) {
                                int wx = x0 + 2 + cc * (bld[i].w - 4) / bld[i].cols;
                                int wy = top + 4 + r * (bld[i].h - 6) / bld[i].rows;
                                int in = 0, ww = L ? 1 : 2;
                                unsigned hsh = (unsigned)(bld[i].seed + (r / 3) * 37 + cc * 101) * 2654435761u;
                                if ((hsh >> 28) < (unsigned)(L ? 4 : 3) && cc != 0) continue;
                                if (bld[i].kind == 1) {
                                    if (wy < top + 4) in = 7;
                                    else if (wy < top + bld[i].h / 4) in = 4;
                                    else if (wy < top + bld[i].h / 2) in = 2;
                                } else if (bld[i].kind == 2 && wy < top + bld[i].w / 2)
                                    in = bld[i].w / 2 - (wy - top);
                                if (wx < x0 + in + 1 || wx + ww > x1 - in - 1) continue;
                                vfill(wx, wx + ww, wy, wy + (L ? 1 : 2),
                                      P_WIN + win - (int)((hsh >> 26) & 1) - (cc == bld[i].cols - 1));
                            }
                        }
                    }
                }
            }
            fm_tick();
            draw_waterfront(fly_z, (float)t);
        }

        fm_tick();
        /* ---- Santa, crossing the sky ---- */
        {
            float cyc = (float)fmod(t + 3.0, 15.0);
            if (cyc < 11.0f) {
                float f = cyc / 11.0f;
                float sx0 = TW + 60 - f * (TW + 150);        /* right to left, with the city */
                float sy0 = 46 + sinf(f * 9.4f) * 7 - f * 10;
                float tilt = sinf(f * 6.2832f) * 0.13f;
                /* One pixel a voxel, not a 2x2 block: the rig carries real detail now -- six
                   reindeer, antlers, a face -- and blocks turned all of it to porridge.  The
                   scale is 1.0 so neighbouring voxels land on neighbouring pixels and the
                   model stays solid rather than going to stipple. */
                float ca2 = cosf(tilt), sa2 = sinf(tilt), k = 1.0f;
                int v, nb2 = 0;
                for (v = 0; v < nvox; v++) {
                    float mx = vox[v].x * k, my = -vox[v].y * k;
                    int px = (int)(sx0 + mx * ca2 - my * sa2);
                    int py = (int)(sy0 + mx * sa2 + my * ca2 + vox[v].z * k * 0.35f);
                    if (nb2 >= NPT + 60) break;
                    projb[nb2 * 3] = px; projb[nb2 * 3 + 1] = py;
                    projb[nb2 * 3 + 2] = vox[v].c; nb2++;
                }
                ta_points1(fb, TW, TW - 1, TH - 1, projb, nb2);
            }
        }

        /* ---- the fir, and the snow going past it ---- */
        ang = (float)t * 0.55f;
        {
            float ca = cosf(ang), sa = sinf(ang);
            /* The fir keeps its size and its place; the words are drawn over it afterwards,
               which is the order that puts them in front. */
            float foc = 300;

            for (i = 0; i < NPT; i++) {
                float x, y, z, rx, rz, d;
                int sx, sy, c;
                if (formed <= 0) break;                 /* the opening is snow alone */
                x = pt[i].sx + (pt[i].tx - pt[i].sx) * formed;
                y = pt[i].sy + (pt[i].ty - pt[i].sy) * formed;
                z = pt[i].sz + (pt[i].tz - pt[i].sz) * formed;
                rx = x * ca - z * sa; rz = x * sa + z * ca;
                d = 3.3f + rz;
                if (d < 0.35f) continue;
                sx = TW / 2 + (int)(rx * foc / d);
                sy = 150 + (int)(y * foc / d);         /* its top stays on the screen */
                switch (pt[i].kind) {
                case 1: {               /* a bulb: breathes slowly, on a phase of its own */
                    /* Each bulb on its own clock, and far enough apart that the eye reads
                       individual lights twinkling rather than the tree breathing. */
                    float ph1 = (float)t * (1.1f + (i % 7) * 0.33f) + i * 2.3f;
                    float br = 0.42f + 0.58f * sinf(ph1) * sinf(ph1);
                    int b = (int)(br * 4.6f + (3.4f - rz) * 0.3f);
                    if (b < 0) b = 0;
                    if (b > 4) b = 4;
                    c = b;              /* the level; draw_bulb turns it into glass and filament */
                    break;
                }
                case 2:                 /* the star */
                    c = P_STAR + 6 + (int)(star_in * 17);
                    if (starx < 0) { starx = sx; stary = sy; }
                    break;
                case 3:                 /* the trunk: dark brown, not green */
                    c = P_SNTA + 5;
                    break;
                case 4:                 /* a present, in its wrapping */
                    c = P_BAUBLE + pt[i].hue * 6 + 2 + (int)((3.4f - rz) * 0.8f);
                    if (c > P_BAUBLE + pt[i].hue * 6 + 4) c = P_BAUBLE + pt[i].hue * 6 + 4;
                    break;
                default: {
                    int b = 9 + (int)((3.4f - rz) * 7);     /* depth-shaded, but the far side still lit */
                    if (b < 0) b = 0;
                    if (b > 31) b = 31;
                    c = P_TREE + b;
                    break;
                }
                }
                if (pt[i].kind == 1) {                  /* a bulb: drawn, not plotted */
                    bulbx[nbulb] = sx; bulby[nbulb] = sy;
                    bulbh[nbulb] = pt[i].hue; bulbl[nbulb] = (unsigned char)c;
                    if (nbulb < NPT / 8 - 1) nbulb++;
                } else if (pt[i].kind == 2) {           /* the star, as a 2x2 cluster */
                    static const signed char o[4][2] = {{0, 0}, {-2, 0}, {0, -2}, {-2, -2}};
                    int k;
                    for (k = 0; k < 4; k++) {
                        projb[nb * 3] = sx + o[k][0]; projb[nb * 3 + 1] = sy + o[k][1];
                        projb[nb * 3 + 2] = c; nb++;
                    }
                } else if ((i & 7) == 0) {              /* a few needles carry some weight ... */
                    projb[nb * 3] = sx; projb[nb * 3 + 1] = sy; projb[nb * 3 + 2] = c; nb++;
                } else {                                /* ... most are a single pixel */
                    proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = c; np++;
                }
            }
            fm_tick();
            ta_points1(fb, TW, TW, TH, proj, np);
            ta_points(fb, TW, TW - 1, TH - 1, projb, nb);
            for (i = 0; i < nbulb; i++) draw_bulb(bulbx[i], bulby[i], bulbh[i], bulbl[i]);
        }

        fm_tick();
        /* ---- the star's rays, once it has caught ---- */
        if (star_in > 0 && starx >= 0) {
            int cx = starx, cy = stary;
            int rays = 8, k;
            for (k = 0; k < rays; k++) {
                float a = k * 6.2832f / rays + (float)t * 0.3f;
                float len = (14 + 20 * sinf((float)t * 2.2f + k)) * star_in;
                int j;
                for (j = 2; j < (int)len; j++) {
                    int x = cx + (int)(cosf(a) * j), y = cy + (int)(sinf(a) * j);
                    if (x < 0 || y < 0 || x >= TW || y >= TH) break;
                    fb[y * TW + x] = (unsigned char)(P_STAR + 23 - j * 15 / (int)(len + 1));
                }
            }
        }

        /* ---- the title, filled with bars that slide up it ---- */
        if (title_in > 0) {
            int tx = (TW - 256) / 2;
            int ty = (int)(140 + (1 - title_in) * 160);
            int yy = (int)(176 + (1 - title_in) * 220);
            for (i = 0; i < 64; i++) {
                int v = ((int)(t * 110) + i * 5) & 63;
                rowcol[i] = (unsigned char)(P_BAR + v);
            }
            if (ty > 0 && ty + 32 < TH) {
                ta_stencil(fb + ty * TW + tx, TW, msk2o, 256, 256, 32, blackrow);
                ta_stencil(fb + ty * TW + tx, TW, msk2, 256, 256, 32, rowcol);
            }
            if (yy > 0 && yy + 64 < TH) {
                ta_stencil(fb + yy * TW + tx, TW, mskb3o, 256, 256, 64, blackrow);
                ta_stencil(fb + yy * TW + tx, TW, mskb3, 256, 256, 64, rowcol);
            }
            /* the greet, crawling along under it */
            {
                static const char *g = "     A MERRY CHRISTMAS TO YOU  *  FROM D. JACOBS  *  ";
                int len = (int)strlen(g) * 8;
                int x = TW - (int)((t - 16.0 * BAR) * 70);
                while (x < -len) x += len;
                small_text(x, TH - 24, g, P_SNOW + 11);
                small_text(x + len, TH - 24, g, P_SNOW + 11);
            }
        }

        /* ---- PRESS ENTER, a plane of points turned and rippled the old way ---- */
        if (title_in >= 1) {
            float a = sinf((float)t * 0.85f) * 0.32f, ca = cosf(a), sa = sinf(a);
            int k, n2 = 0;
            for (k = 0; k < npe; k++) {
                float wx = pe[k].x * 0.0145f, wy = pe[k].y * 0.0145f;
                float wz = sinf(pe[k].x * 0.17f + (float)t * 3.4f) * 0.055f;
                float rx = wx * ca - wz * sa, rz = wx * sa + wz * ca;
                float d = 3.40f + rz;
                int sx, sy;
                if (d < 0.40f) continue;
                sx = TW / 2 + (int)(rx * 440 / d);
                sy = 252 + (int)(wy * 440 / d);
                projb[n2 * 3] = sx;
                projb[n2 * 3 + 1] = sy;
                /* lit by how near it leans: the face turning towards you catches the bar */
                projb[n2 * 3 + 2] = P_BAR + ((((int)(t * 70) + (int)((0.12f - rz) * 260)) & 63));
                n2++;
            }
            for (k = 0; k < n2; k++) {          /* the ink behind it, so it reads off the sky */
                projb[(n2 + k) * 3] = projb[k * 3] + 1;
                projb[(n2 + k) * 3 + 1] = projb[k * 3 + 1] + 1;
                projb[(n2 + k) * 3 + 2] = 0;
            }
            ta_points(fb, TW, TW - 1, TH - 1, projb + n2 * 3, n2);
            ta_points(fb, TW, TW - 1, TH - 1, projb, n2);
        }

        /* ---- out to the screen ---- */
        ta_zoom2(back, SCR_W, fb, TW, TH);
        send_palette(bright);
        vid_present(&full);
        sb_update();

        if (shots && t >= tshot) {
            char nm[32];
            sprintf(nm, "TITL%03d.BMP", shot++);
            vid_screenshot(nm);
            tshot = t + 1.5;
        }
    }

    gmus_stop();
    if (use_fm) fm_service(0, 0, 1.0);
    if (use_mod) music_title_stop();
    actl.mute = was_mute;
    music_play(0);
    music_load(-1);                 /* the room starts quiet, whatever the hold was playing */
    memset(back, 0, (size_t)SCR_W * SCR_H);
    vid_present(&full);
    { static unsigned char black[768]; vid_setpal(black); }
}
