/* XMAS 2026: a Seattle waterfront title in the supplied SNES SimCity style.
 * Procedural 400x300 indexed pixels, doubled by assembly to 800x600. The room
 * retains its original cat. Old title designs remain in Git history.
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

#define NVOX 2400
#define TW 400
#define TH 300
#define P_PLASMA 1
#define P_TREE 65
#define P_SNOW 97
#define P_BAUBLE 109
#define NHUE 5
#define P_STAR 139
#define P_BAR 163
#define P_CITY 227
#define P_WIN 235
#define P_SNTA 244
#define P_SEA 251
static unsigned char fb[TW * TH], pal[768];
static unsigned char msk[128 * 16], msk2[256 * 32], msk2o[256 * 32];
static unsigned char mskb[64 * 16], mskb2[128 * 32], blackrow[64], rowcol[64];
static struct { signed char x, y, z; unsigned char c; } vox[NVOX];
static int nvox;
static int projb[NVOX * 3];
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
    ramp(P_SEA, 5,   2,  5, 18,   26, 54, 98);          /* the bay: very dark navy to a swell */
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
    ramp(P_CITY, 8,  36, 39, 50,   76, 80, 96);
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
    if (bright >= 0.999f) { vid_setpal(pal); return; }
    if (bright < 0) bright = 0;
    for (i = 0; i < 768; i++) out[i] = (unsigned char)(pal[i] * bright);
    vid_setpal(out);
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


/* Rainier and Baker, away behind the city.  They barely move -- a mountain forty miles off
   does not slide past the way a building does, and that difference is what sells the
   distance.  Rock is the dimmest city colour, the snowfields the pale end of the snow ramp. */

/* The moon, showing through only where the curtains thin out. */


/* a stand of firs along the waterfront, as the silhouette has them */


/* The Space Needle, measured off the owner's silhouette rather than guessed at.  Half-widths
   in thousandths of the tower's full height, every 2% down from the tip -- so the proportions
   are the real ones and cannot drift.  What this fixed: the saucer was half again too wide
   (it is 0.157 of the height at its brim, not 0.24) and the legs were nearly double what they
   should be at top and foot (0.082, not 0.14), which made an hourglass far too flared. */
#ifdef TITLE_ASSET_EXPORT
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
    int h = 110, top = base - h, k, j;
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

/* Rainier Tower, standing on its inverted pedestal. */


/* Elliott Bay in the foreground: deep blue water with the city shimmering in it, and a
   Washington State ferry crossing, lit up.  The reflection is the skyline itself sampled back
   out of the buffer and smeared downward with a sideways wobble, which is what water does to
   a light; it costs one pass over forty rows. */

#endif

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

#include "title_skyline.h"
#ifndef TITLE_ASSET_EXPORT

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

static double fm_t0 = 0, fm_len = 1;
static int fm_on = 0;
static void fm_tick(void)
{
    if (fm_on) fm_service(1, fmod(now_seconds() - fm_t0, fm_len), 1.0);
}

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
    skyline_palette();
    title_reference_init();
    mask_text(msk, 128, 128, 16, "MERRY CHRISTMAS");
    ta_zoom2(msk2, 256, msk, 128, 16);                  /* 256x32 of chunky 2x pixels */
    build_sleigh();
    mask_text(mskb, 64, 64, 16, "2026");                /* the year, doubled twice over */
    ta_zoom2(mskb2, 128, mskb, 64, 16);
    dilate(msk2o, msk2, 256, 32);                       /* a black edge round both */

    memset(fb, 0, sizeof fb);
    memset(back, 0, (size_t)SCR_W * SCR_H);
    send_palette(0);
    vid_present(&full);
    /* The mixer starts muted: actl.mute follows the deck's power switch, and the deck has not
       been opened yet, so everything the title played went nowhere.  Turn it on for ourselves
       and put it back as it was, so the room still begins with the deck off. */
    fm_on = 0;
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
    if (use_fm) { fm_select("fm_title"); fm_on = 1; fm_len = tune_secs; }
    else if (!use_mod) gmus_play(T_LEAD, T_HARM, T_BASS, T_DRUM, BPM, 0);
    for (i = 0; i < 4; i++) sb_update();
    now_reset();
    t0 = now_seconds();
    fm_t0 = t0;

    while (running) {
        float bright = 1;
        double dt;

        t = now_seconds() - t0;
        dt = t - tprev;
        if (dt < 0 || dt > 0.25) dt = 0.016;        /* a hitch must not jump the flight */
        tprev = t;
        if (fade0 < 0 && !shots && skipped(t)) fade0 = t;         /* pressed: fade down and go in */
        if (shots && t > TEND + 3.0 && fade0 < 0) fade0 = t;     /* the photo run does not wait */
        if (fade0 >= 0 && t - fade0 > 0.8) break;
        fm_tick();
        if (!use_mod && !use_fm && t > TEND && !handed) { handed = 1; gmus_stop(); title_music_next(); }
        else if (!use_mod && !use_fm && handed && music_ended()) title_music_next();
        if (t < 1.0) bright = (float)t;
        if (fade0 >= 0) bright = (float)(1 - (t - fade0) / 0.8);

        skyline_sky((float)t);
        fm_tick();
        skyline_city((float)t);
        fm_tick();

        /* ---- Santa, crossing the sky ---- */
        {
            float cyc = (float)fmod(t + 3.0, 15.0);
            if (cyc < 11.0f) {
                float f = cyc / 11.0f;
                float sx0 = TW + 60 - f * (TW + 150);        /* right to left, with the city */
                float sy0 = 123 + sinf(f * 9.4f) * 5 - f * 6;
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
                    if (nb2 >= NVOX) break;
                    projb[nb2 * 3] = px; projb[nb2 * 3 + 1] = py;
                    projb[nb2 * 3 + 2] = vox[v].c; nb2++;
                }
                ta_points1(fb, TW, TW - 1, TH - 1, projb, nb2);
            }
        }

        /* A quiet title above the skyline, leaving every landmark visible. */
        if (t > 1.2) {
            int tx = (TW - 256) / 2;
            for (i = 0; i < 64; i++) rowcol[i] = P_WIN + 7;
            ta_stencil(fb + 16 * TW + tx, TW, msk2o, 256, 256, 32, blackrow);
            ta_stencil(fb + 16 * TW + tx, TW, msk2, 256, 256, 32, rowcol);
            for (i = 0; i < 64; i++) rowcol[i] = SC_GOLD;
            ta_stencil(fb + 54 * TW + 136, TW, mskb2, 128, 128, 32, rowcol);
            small_text(104, 88, "CHRISTMAS EVE IN SEATTLE", P_WIN + 4);
            if ((int)(t * 1.1) % 4 != 3) small_text(156, 286, "PRESS ENTER", SC_WHITE);
        }

        fm_tick();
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
#endif
