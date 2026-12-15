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

#define NPE  700                /* the pixels of PRESS ENTER, carried into 3D */
#define NBLD 44                 /* the towers of the city we are flying over */
#define NVOX 420                /* the voxels Santa, his sleigh and his team are built from */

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

static unsigned char fb[TW * TH];
static unsigned char pal[768];
static unsigned char msk[128 * 16], msk2[256 * 32], pemsk[96 * 16];
static unsigned char msk2o[256 * 32], mskb3o[256 * 64];     /* the same, grown by a pixel */
static unsigned char blackrow[64];                          /* a rowcol that is all ink */
static unsigned char tpal[96];                              /* the drifting needle greens */
static struct { float x, y; } pe[NPE];
static int npe = 0;
static unsigned char mskb[64 * 16], mskb2[128 * 32], mskb3[256 * 64];
static unsigned char rowcol[64];
static short sintab[1024];                      /* -1024..1024 */

#define NPT  2800
#define NSNOW 360
static struct { float tx, ty, tz, sx, sy, sz; unsigned char kind, hue; } pt[NPT];
static struct { float x, y, z; } snow[NSNOW];
static struct { float x; short w, h, kind; unsigned char cols, rows, seed, layer; } bld[NBLD];
static struct { signed char x, y, z; unsigned char c; } vox[NVOX];
static int nvox = 0;
static float fly_z = 0;         /* how far we have flown */
/* Room for every point, plus the three extra plots a bulb or the star needs to come out as a
   4x4 block rather than a speck -- a bulb that cannot be seen is not a Christmas tree. */
static int proj[(NPT + NSNOW) * 3];     /* needles and snow: one pixel each */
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
    ramp(P_PLASMA +  0, 20,   0,  0,  4,   10, 56, 30);
    ramp(P_PLASMA + 20, 24,  10, 56, 30,   66,206,108);
    ramp(P_PLASMA + 44, 20,  66,206,108,  196,255,214);
    ramp(P_TREE,      11,  16, 68,  44,   48,140,  56);     /* shadowed, blue-green */
    ramp(P_TREE + 11, 11,  48,140,  56,   96,206,  74);     /* the body of the needles */
    ramp(P_TREE + 22, 10,  96,206,  74,  178,250, 120);     /* caught by the light, yellower */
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
    /* the title's bars: gold, white, gold again, so a bar sweeping up reads as polished metal */
    ramp(P_BAR +  0, 16,  90, 50,  10,  255, 205,  70);
    ramp(P_BAR + 16, 16, 255, 205,  70,  255, 255, 255);
    ramp(P_BAR + 32, 16, 255, 255, 255,  255, 205,  70);
    ramp(P_BAR + 48, 16, 255, 205,  70,   90,  50,  10);
    /* The city: faces almost black, a touch bluer and lighter as they come near, and windows
       from a dull ember to a warm lit square. */
    ramp(P_CITY, 8,   4,  6, 14,   26, 32, 52);
    ramp(P_WIN,  8,  70, 48, 16,  255, 226, 150);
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
    memcpy(pal + P_TREE * 3, tpal, 96);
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
    float k = t * 5.0f, f;
    int i = (int)k;
    if (i > 4) i = 4;
    f = k - i;
    return (0.26f + 0.74f * (i / 4.0f)) * (0.42f + 0.58f * f);
}

static void build_tree(void)
{
    int i;
    for (i = 0; i < NPT; i++) {
        float t, a, r, sph, sr;
        pt[i].kind = 0; pt[i].hue = 0;
        if (i < 40) {                                   /* the trunk, a stub below the skirt */
            pt[i].tx = (frnd() - 0.5f) * 0.10f;
            pt[i].ty = 1.00f + frnd() * 0.13f;
            pt[i].tz = (frnd() - 0.5f) * 0.10f;
            pt[i].kind = 3;
        } else if (i < 52) {                            /* the star, a knot at the very top */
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
    for (i = 0; i < NSNOW; i++) {
        snow[i].x = (frnd() - 0.5f) * 9.0f;
        snow[i].y = (frnd() - 0.5f) * 7.0f;
        snow[i].z = frnd() * 7.0f + 0.2f;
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
#define HOR  168                /* the rooftops */
#define AUR_H 148               /* the lights hang above this and stop short of the roofs */
#define STRIP 900               /* how long each layer's loop of skyline is, in pixels */
#define MTN_BASE 258            /* where the mountains stand, behind both rows of buildings */

/* Seattle, side on and scrolling left, in two layers: a dim far one that creeps and a brighter
   near one that moves.  Flat silhouettes with lit windows, which is how a skyline at night
   actually reads, and far kinder to a 400-wide screen than the perspective city this replaces.
   kind: 0 plain, 1 stepped shoulders, 2 pyramid cap, 3 the Needle, 4 the wheel on the water. */
static void build_city(void)
{
    int i;
    for (i = 0; i < NBLD; i++) {
        int far_ = i >= NBLD / 2;
        bld[i].layer = (unsigned char)far_;
        bld[i].x = (frnd() + (i % (NBLD / 2))) * (STRIP / (float)(NBLD / 2));
        bld[i].w = 14 + frnd() * 22;
        bld[i].h = far_ ? 18 + frnd() * 30 : 24 + frnd() * frnd() * 76;
        bld[i].cols = (unsigned char)(2 + (int)(bld[i].w / 8));
        bld[i].rows = (unsigned char)(2 + (int)(bld[i].h / 9));
        bld[i].seed = (unsigned char)(frnd() * 255);
        bld[i].kind = 0;
        if (!far_ && (i % 7) == 3) bld[i].kind = 1;         /* stepped shoulders */
        if (!far_ && (i % 11) == 5) bld[i].kind = 2;        /* a pyramid cap, the old tower */
    }
    bld[1].kind = 3; bld[1].h = 112; bld[1].w = 34;         /* the Needle */
    bld[4].kind = 4; bld[4].h = 34;  bld[4].w = 34;         /* the wheel, down on the water */
}

/* The mountains behind the city: Rainier away to the south, Baker to the north, and the hills
   between.  They barely move -- a mountain forty miles off does not slide past the way a
   building does, and that difference in speed is what sells the distance.  Rock is the dimmest
   city colour, the snowfields the pale end of the snow ramp, so they cost no palette at all. */
static int peak(float wx, float cx, float hw, float h)
{
    float d = wx - cx;
    if (d < 0) d = -d;
    if (d > hw) return 0;
    d = 1.0f - d / hw;
    /* A volcano seen from a long way off: flanks that fall away in a long concave sweep and a
       summit that is almost flat.  A straight cone reads as a tent at this size. */
    return (int)(h * (d * d * 0.35f + d * 0.65f) * (1.0f + 0.35f * d * d * d));
}
static void draw_mountains(float off)
{
    int x;
    for (x = 0; x < TW; x++) {
        float wx = x + off;
        int hills = 9 + (int)(5 * sinf(wx * 0.011f) + 3 * sinf(wx * 0.027f + 1.7f));
        int rain = peak(wx, 600.0f, 430.0f, 46.0f);          /* Rainier, broad and dominant */
        int bak  = peak(wx, 120.0f, 230.0f, 30.0f);          /* Baker, smaller, away north */
        int h = hills > rain ? hills : rain;
        int top, snow;
        if (bak > h) h = bak;
        top = MTN_BASE - h;
        snow = MTN_BASE - (int)(h * 0.70f);                  /* the snow line */
        vfill(x, x + 1, top, MTN_BASE, P_CITY + 0);
        /* The snowfields are kept dim: forty miles of night air takes the glare off them, and
           a bright cap would jump in front of the city instead of standing behind it. */
        if (h > 24) {
            vfill(x, x + 1, top, snow, P_SNOW + 1);
            vfill(x, x + 1, top, top + 1, P_SNOW + 3);
        }
    }
}

/* The moon, showing through where the curtains thin out.  It is drawn after the lights, but
   only onto sky that the aurora left dark, so a curtain passing in front of it hides it. */
static void draw_moon(int cx, int cy)
{
    int x, y;
    for (y = -9; y <= 9; y++)
        for (x = -9; x <= 9; x++) {
            int px = cx + x, py = cy + y, d2 = x * x + y * y;
            if (d2 > 81 || px < 0 || py < 0 || px >= TW || py >= TH) continue;
            if (fb[py * TW + px] > P_PLASMA + 16) continue;          /* a curtain is in the way */
            fb[py * TW + px] = (unsigned char)(P_SNOW + (d2 > 58 ? 6 : d2 > 30 ? 9 : 11));
        }
}

/* the Space Needle: three legs drawn in, a waist, the saucer and the spire */
static void draw_needle(int x, int base, int c, int lit)
{
    int i, top = base - 74, k;
    for (i = 0; i < 3; i++) {
        int lx = x + (i - 1) * 13;
        for (k = 0; k < base - top; k++) {              /* legs curve in as they rise */
            int yy = base - k;
            int xx = lx + (int)((x - lx) * (k / (float)(base - top)) * (k / (float)(base - top)));
            vfill(xx - 1, xx + 1, yy, yy + 1, c);
        }
    }
    vfill(x - 3, x + 4, top - 10, base - 40, c);        /* the waist */
    for (k = -5; k <= 4; k++) {                         /* the saucer */
        int hw = (int)(17 * sqrtf(1.0f - (k + 0.5f) * (k + 0.5f) / 30.0f));
        vfill(x - hw, x + hw + 1, top - 10 + k, top - 9 + k, k >= -1 && k <= 1 ? lit : c);
    }
    vfill(x - 1, x + 2, top - 30, top - 14, c);         /* the spire */
    vfill(x - 1, x + 2, top - 34, top - 31, lit);       /* and its light */
}

/* the Great Wheel, out over the water */
static void draw_wheel(int x, int base, int c, int lit)
{
    int k;
    for (k = 0; k < 24; k++) {
        float a = k * 0.2618f;
        int px = x + (int)(cosf(a) * 15), py = base - 17 + (int)(sinf(a) * 15);
        vfill(px, px + 1, py, py + 1, (k & 1) ? lit : c);
    }
    for (k = 0; k < 6; k++) {
        float a = k * 1.0472f;
        vfill(x, x + (int)(cosf(a) * 15) + 1, base - 17, base - 16, c);
        vfill(x + (int)(cosf(a) * 15 / 2), x + (int)(cosf(a) * 15 / 2) + 1,
              base - 17, base - 17 + (int)(sinf(a) * 15) + 1, c);
    }
    vfill(x - 10, x + 11, base - 2, base, c);
}

/* Santa, his sleigh and two of the team, as a little cloud of voxels.  Built once, in model
   units of about a tenth of a world unit, so the whole rig is roughly three units long. */
static void put(int x, int y, int z, int c)
{
    if (nvox >= NVOX) return;
    vox[nvox].x = (signed char)x; vox[nvox].y = (signed char)y;
    vox[nvox].z = (signed char)z; vox[nvox].c = (unsigned char)c;
    nvox++;
}
static void build_sleigh(void)
{
    int x, y, z, i;
    nvox = 0;
    /* the sleigh: a red body with a gold rail and runners that curl up at the front */
    for (x = -7; x <= 4; x++)
        for (z = -3; z <= 3; z++) {
            put(x, 0, z, P_SNTA + 1);                       /* the floor */
            if (z == -3 || z == 3 || x == -7)
                for (y = 1; y <= 3; y++) put(x, y, z, P_SNTA);
        }
    for (x = -7; x <= 4; x++) { put(x, 4, -3, P_SNTA + 6); put(x, 4, 3, P_SNTA + 6); }
    for (x = -8; x <= 5; x++) {                              /* the runners */
        int yy = x >= 4 ? -(x - 3) : -1;
        put(x, yy - 1, -3, P_SNTA + 6); put(x, yy - 1, 3, P_SNTA + 6);
    }
    /* Santa, sitting at the back */
    for (y = 1; y <= 4; y++) for (z = -1; z <= 1; z++) put(-4, y, z, P_SNTA);
    for (z = -1; z <= 1; z++) { put(-4, 5, z, P_SNTA + 2); put(-4, 6, z, P_SNTA + 3); }
    put(-4, 7, 0, P_SNTA); put(-3, 7, 0, P_SNTA + 2);
    put(-3, 6, 0, P_SNTA + 2);                               /* the beard, ahead of him */
    /* two reindeer out in front, and the reins */
    for (i = 0; i < 2; i++) {
        int bx = 14 + i * 12, bz = i ? 3 : -3;
        for (x = bx; x <= bx + 7; x++) for (z = bz - 1; z <= bz + 1; z++) put(x, 1, z, P_SNTA + 4);
        for (x = bx; x <= bx + 7; x += 7) { put(x, 0, bz - 1, P_SNTA + 5); put(x, 0, bz + 1, P_SNTA + 5); }
        put(bx + 8, 2, bz, P_SNTA + 4); put(bx + 9, 3, bz, P_SNTA + 4);
        put(bx + 9, 4, bz - 1, P_SNTA + 5); put(bx + 9, 4, bz + 1, P_SNTA + 5);
        put(bx + 10, 5, bz - 1, P_SNTA + 5); put(bx + 10, 5, bz + 1, P_SNTA + 5);
        for (x = 5; x < bx; x += 3) put(x, 2, bz, P_SNTA + 6);
    }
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

static int skipped(void)
{
    if (kbhit()) { getch(); return 1; }
    mouse_poll();
    return mouse.pressed != 0;
}

void title_run(int shots)
{
    double t0, t, tshot = 0, fade0 = -1, tprev = 0;
    int shot = 0, i, running = 1, handed = 0, was_mute;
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
    gmus_play(T_LEAD, T_HARM, T_BASS, T_DRUM, BPM, 0);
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
        if (fade0 < 0 && !shots && skipped()) fade0 = t;         /* pressed: fade down and go in */
        if (shots && t > TEND + 3.0 && fade0 < 0) fade0 = t;     /* the photo run does not wait */
        if (fade0 >= 0 && t - fade0 > 0.8) break;
        if (t > TEND && !handed) { handed = 1; gmus_stop(); title_music_next(); }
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

        /* the needles shift through their greens as the light moves over the tree */
        {
            float d1 = sinf((float)t * 0.37f) * 10, d2 = sinf((float)t * 0.23f + 2) * 8;
            for (i = 0; i < 32; i++) {
                unsigned char *q = pal + (P_TREE + i) * 3;
                int g = q[1] + (int)(d1 * (i / 31.0f)), b2 = q[2] + (int)(d2 * (1 - i / 31.0f));
                tpal[i * 3] = q[0];
                tpal[i * 3 + 1] = (unsigned char)(g < 0 ? 0 : g > 255 ? 255 : g);
                tpal[i * 3 + 2] = (unsigned char)(b2 < 0 ? 0 : b2 > 255 ? 255 : b2);
            }
        }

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
                int c, bestb = 0, besth = 0;
                float besta = 0;
                for (c = 0; c < 3; c++) {
                    static const float f[3] = {0.7f, 1.13f, 1.9f}, g[3] = {5.3f, 8.1f, 3.7f};
                    static const float sp[3] = {0.31f, -0.23f, 0.17f};
                    static const short b0[3] = {118, 96, 132}, hh[3] = {74, 92, 58};
                    /* where this curtain exists at all: a broad hump, zero between humps */
                    float env = sinf(wx * f[c] + ph * sp[c] * 6.0f);
                    float ray, amp;
                    if (env <= 0.12f) continue;
                    env = (env - 0.12f) / 0.88f;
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
                    fb[py * TW + x] = (unsigned char)(P_PLASMA + (int)(v * 62));
                }
            }
            memset(fb + (size_t)AUR_H * TW, 0, (size_t)(TH - AUR_H) * TW);
        }

        /* ---- the moon, then the mountains, then the city ---- */
        draw_moon(TW - 86 - (int)(fly_z * 0.012f) % (TW + 160), 54);
        draw_mountains(fly_z * 0.055f);
        {
            int np2 = 0, L;
            fly_z += (float)dt * 26.0f;
            for (L = 1; L >= 0; L--) {              /* far layer first, so the near one sits over it */
                float speed = L ? 0.34f : 1.0f;
                int base = L ? 252 : 266, shade = L ? 1 : 5, win = L ? 1 : 6;
                for (i = 0; i < NBLD; i++) {
                    float sx;
                    int x0, x1, top, r, cc;
                    if (bld[i].layer != L) continue;
                    sx = bld[i].x - fly_z * speed;
                    while (sx < -80) sx += STRIP;
                    while (sx > STRIP - 80) sx -= STRIP;
                    x0 = (int)sx; x1 = x0 + bld[i].w;
                    if (x1 < -2 || x0 > TW + 2) continue;
                    top = base - bld[i].h;
                    if (bld[i].kind == 3) { draw_needle(x0 + bld[i].w / 2, base, P_CITY + shade, P_WIN + win); continue; }
                    if (bld[i].kind == 4) { draw_wheel(x0 + bld[i].w / 2, base, P_CITY + shade, P_WIN + win); continue; }
                    if (bld[i].kind == 1) {         /* shoulders stepped in on the way up */
                        vfill(x0, x1, top + bld[i].h / 3, base, P_CITY + shade);
                        vfill(x0 + 4, x1 - 4, top, top + bld[i].h / 3, P_CITY + shade);
                    } else if (bld[i].kind == 2) {  /* a pyramid cap on an older tower */
                        int k;
                        vfill(x0, x1, top + 10, base, P_CITY + shade);
                        for (k = 0; k < 10; k++)
                            vfill(x0 + k * bld[i].w / 20, x1 - k * bld[i].w / 20, top + 10 - k, top + 11 - k, P_CITY + shade);
                    } else {
                        vfill(x0, x1, top, base, P_CITY + shade);
                    }
                    vfill(x0, x1, top, top + 1, P_CITY + shade + 2);        /* the roof edge catches */
                    for (r = 0; r < bld[i].rows; r++)                       /* and the windows */
                        for (cc = 0; cc < bld[i].cols; cc++) {
                            int wx = x0 + 3 + cc * (bld[i].w - 5) / bld[i].cols;
                            int wy = top + 5 + r * (bld[i].h - 7) / bld[i].rows;
                            unsigned hsh = (unsigned)(bld[i].seed + r * 37 + cc * 101) * 2654435761u;
                            if ((hsh >> 28) <= (unsigned)(L ? 7 : 5)) continue;
                            if (wx < 0 || wx >= TW || wy < 0 || wy >= TH) continue;
                            if (np2 >= NPT + NSNOW - 4) continue;
                            proj[np2 * 3] = wx; proj[np2 * 3 + 1] = wy;
                            proj[np2 * 3 + 2] = P_WIN + win; np2++;
                        }
                }
            }
            ta_points1(fb, TW, TW, TH, proj, np2);
        }

        /* ---- Santa, crossing the sky ---- */
        {
            float cyc = (float)fmod(t + 3.0, 15.0);
            if (cyc < 11.0f) {
                float f = cyc / 11.0f;
                float sx0 = TW + 60 - f * (TW + 150);        /* right to left, with the city */
                float sy0 = 46 + sinf(f * 9.4f) * 7 - f * 10;
                float tilt = sinf(f * 6.2832f) * 0.13f;
                float ca2 = cosf(tilt), sa2 = sinf(tilt), k = 0.62f;
                int v, nb2 = 0;
                for (v = 0; v < nvox; v++) {
                    float mx = vox[v].x * k, my = -vox[v].y * k;
                    int px = (int)(sx0 + mx * ca2 - my * sa2);
                    int py = (int)(sy0 + mx * sa2 + my * ca2 + vox[v].z * k * 0.35f);
                    if (nb2 >= NPT + 60) break;
                    projb[nb2 * 3] = px; projb[nb2 * 3 + 1] = py;
                    projb[nb2 * 3 + 2] = vox[v].c; nb2++;
                }
                ta_points(fb, TW, TW - 1, TH - 1, projb, nb2);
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
                    float br = 0.60f + 0.40f * sinf((float)t * 1.5f + i * 0.9f);
                    int b = (int)(br * 4.2f + (3.4f - rz) * 0.5f);
                    if (b < 0) b = 0;
                    if (b > 4) b = 4;
                    c = b;              /* the level; draw_bulb turns it into glass and filament */
                    break;
                }
                case 2:                 /* the star */
                    c = P_STAR + 6 + (int)(star_in * 17);
                    if (starx < 0) { starx = sx; stary = sy; }
                    break;
                case 3:                 /* the trunk */
                    c = P_TREE + 2 + (int)((3.4f - rz) * 2);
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
            for (i = 0; i < NSNOW; i++) {
                float z = snow[i].z - (float)t * (plasma_in > 0 ? 0.55f : 1.25f);
                float d;
                int sx, sy, b;
                while (z < 0.2f) z += 7.0f;
                d = z;
                sx = TW / 2 + (int)(snow[i].x * 300 / d);
                sy = TH / 2 + (int)((snow[i].y + (float)t * 0.35f) * 300 / d);
                while (sy > TH + 8) sy -= TH + 16;
                b = 11 - (int)(d * 1.6f);
                if (b < 1) b = 1;
                proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = P_SNOW + b; np++;
            }
            ta_points1(fb, TW, TW, TH, proj, np);
            ta_points(fb, TW, TW - 1, TH - 1, projb, nb);
            for (i = 0; i < nbulb; i++) draw_bulb(bulbx[i], bulby[i], bulbh[i], bulbl[i]);
        }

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
    actl.mute = was_mute;
    music_play(0);
    music_load(-1);                 /* the room starts quiet, whatever the hold was playing */
    memset(back, 0, (size_t)SCR_W * SCR_H);
    vid_present(&full);
    { static unsigned char black[768]; vid_setpal(black); }
}
