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
 *   bars 3-4   2.3 -  4.0s  MERRY CHRISTMAS 2026 rises (moved early on 21 Dec 2026; was bar 17)
 *
 * Any key or a click cuts it short.  Nothing here is kept afterwards: the buffers are static
 * (so they cost the floppy nothing, only memory), and the room resets the palette on entry.
 */
#include <stdio.h>
#include <stdlib.h>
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

#define C_ROAD   221            /* single colours, in the gaps the blocks leave */
#define C_KERB   222
#define C_WALL   223
#define C_WALLD  224
#define C_LANE   225
#define C_FIRS   226
#define C_ROCK   243
#define MTN_BASE 240            /* where the mountains stand, behind both rows of buildings */
/* The opening looks up at the stars and pans down to the waterfront, the way the original does.
   pan_y is how far below its resting place the shore still is; whatever stands farther off is
   moved by less of it, PAN(per cent), so the layers slide over one another as they rise. */
static int pan_y = 0;
#define PAN(k)   (pan_y * (k) / 100)
#define SEA_Y    (256 + pan_y)            /* the waterfront: Elliott Bay, in front of everything */
#define HOR  168                /* the rooftops */
#define AUR_H 148               /* the lights hang above this and stop short of the roofs */
#define STRIP 900               /* how long each layer's loop of skyline is, in pixels */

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
#define P_BAR    163            /* 32: the bars of colour that slide up the letters; BARC() folds 64 steps into them */
#define BARC(v)  (P_BAR + (((v) & 32) ? 31 - ((v) & 31) : ((v) & 31)))
#define P_LM     194            /* 1..32 over this: the landmark sprites' own colours */
#define P_CITY   227            /* 8: the faces of the buildings, by distance */
#define P_WIN    235            /* 8: their lit windows */
#define P_SNTA   244            /* 7: red, dark red, white, skin, hide, dark hide, gold */
#define P_SEA    251            /* 5: Elliott Bay, deep navy up to the shimmer on its face */

static unsigned char fb[TW * TH];
static unsigned char pal[768];
static unsigned char msk[128 * 16], msk2[256 * 32];
static unsigned char msk2o[256 * 32], mskb3o[256 * 64];     /* the same, grown by a pixel */
static unsigned char mskb[64 * 16], mskb2[128 * 32], mskb3[256 * 64];
static unsigned char rowcol[64];
static unsigned char far_pic[400 * 300];        /* sky, mountains and far city, for a slow machine */
static short sintab[1024];
static float bulb_rate[11];                     /* one over each bulb's period */                      /* -1024..1024 */

#define NPT  2380
#define PDOT 78                 /* dots to a parcel */
#define PRES (70 + 6 * PDOT)
static struct { float tx, ty, tz, sx, sy, sz; unsigned char kind, hue; signed char lum; } pt[NPT];

static struct { signed char x, y, z; unsigned char c, group; } vox[NVOX];
static int nvox = 0;
static float fly_z = 0;         /* how far we have flown */
/* Room for every point, plus the three extra plots a bulb or the star needs to come out as a
   4x4 block rather than a speck -- a bulb that cannot be seen is not a Christmas tree. */
static int proj[NPT * 3];               /* needles: one pixel each */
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

static void __attribute__((optimize("Os"))) build_palette(void)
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
    /* Saturated Christmas green: dark emerald shadows, vivid lit needles. */
    ramp(P_TREE,      11,   2, 38,  8,    4,105, 22);
    ramp(P_TREE + 11, 11,   4,105, 22,    8,178, 36);
    ramp(P_TREE + 22, 10,   8,178, 36,   26,232, 52);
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

    /* The city: faces almost black, a touch bluer and lighter as they come near, and windows
       from a dull ember to a warm lit square. */
    /* The bottom of this ramp used to be RGB(18,20,30), which against a black sky left the
       far towers all but invisible -- you saw their windows and nothing else, and they read as
       transparent.  It starts solid now, and still stays grey and in the background. */
    /* Measured off the owner's own Sim City ROM (docs/reference/simcity_title.md): its sky
       is not black but a dark teal, #002929 over #002121, and its towers are blue rather
       than the grey we had.  Entry 0 is whatever is left undrawn, so the sky costs nothing. */
    pal[0] = 2; pal[1] = 8; pal[2] = 20;       /* then taken down to night at the owner's word: "too light" */
    {   /* the street, the hills and the rock: the seven entries nothing else had */
        static const unsigned char st[7][3] = {{30, 32, 42}, {86, 90, 104}, {58, 56, 66}, {34, 33, 42},
                                               {150, 126, 62}, {3, 20, 27}, {24, 40, 60}};
        static const unsigned char at[7] = {C_ROAD, C_KERB, C_WALL, C_WALLD, C_LANE, C_FIRS, C_ROCK};
        for (i = 0; i < 7; i++) memcpy(pal + at[i] * 3, st[i], 3);
    }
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
static void send_palette(float bright, float hold, float text)       /* hold: how far the northern lights are drawn down, for the fireworks; text: the letters */
{
    unsigned char out[768];
    int i;
    if (bright >= 0.999f && hold <= 0 && text >= 0.999f) { vid_setpal(pal); return; }
    if (bright < 0) bright = 0;
    for (i = 0; i < 768; i++) out[i] = (unsigned char)(pal[i] * (i >= P_PLASMA * 3 && i < P_TREE * 3 ? bright * (1 - hold) :
        i >= P_BAR * 3 && i < (P_BAR + 32) * 3 ? bright * text : bright));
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

static void __attribute__((optimize("Os"))) build_tree(void)
{
    int i;
    for (i = 0; i < NPT; i++) {
        float t, a, r, sph, sr;
        pt[i].kind = 0; pt[i].hue = 0;
        pt[i].lum = (signed char)((frnd() + frnd() - 1) * 100);     /* its own strength, for good */
        if (i < 70) {                                   /* a dark brown trunk */
            pt[i].tx = (frnd() - 0.5f) * 0.13f;
            pt[i].ty = 0.86f + frnd() * 0.30f;
            pt[i].tz = (frnd() - 0.5f) * 0.13f;
            pt[i].kind = 3;
        } else if (i < PRES) {
            /* Six parcels, each a loose stipple: its corners, two dots to an edge, and a
               scatter over the faces that show.  Every dot is knocked off its place, so no
               two of them line up. */
            int b=(i-70)/PDOT,j=(i-70)%PDOT,k,e;
            float ba=b*1.047f+.35f,br=.46f+(b&1)*.16f,h[3],v[3];
            h[0]=.105f+(b%3)*.038f;h[1]=.085f+(b%2)*.032f;h[2]=.098f+((b+1)%3)*.032f;
            for(k=0;k<3;k++)v[k]=j<8?((j>>k&1)?1:-1):frnd()*2-1;
            if(j>=8 && j<32){                   /* along one axis, at the ends of the other two */
                e=(j-8)/2;k=e%3;
                v[k]=((j&1)?.4f:-.4f)+(frnd()-.5f)*.6f;
                v[(k+1)%3]=(e/3&1)?1:-1;v[(k+2)%3]=(e/6)?1:-1;
            }else if(j>=32){e=j%5;if(e==4)v[1]=-1;else v[e&2]=(e&1)?1:-1;}
            for(k=0;k<3;k++)v[k]=v[k]*h[k]+(j<8?0:(frnd()-.5f)*.022f);
            pt[i].tx=cosf(ba)*br+v[0];pt[i].ty=1.26f-h[1]+v[1];pt[i].tz=sinf(ba)*br+v[2];
            pt[i].kind=j<8?5:4;pt[i].hue=b%NHUE;
        } else if (i < PRES + 12) {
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
    int fil = base + (lvl >= 4 ? 5 : lvl + 1), glow = base + (lvl > 2 ? 1 : 0);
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
static void __attribute__((noinline, optimize("Os"))) vfill(int x0, int x1, int y0, int y1, int c)
{
    int x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > TW) x1 = TW;
    if (y1 > TH) y1 = TH;
    if (x1 - x0 >= 8) { for (y = y0; y < y1; y++) memset(fb + y * TW + x0, c, (size_t)(x1 - x0)); return; }
    for (y = y0; y < y1; y++) {
        unsigned char *row = fb + y * TW;
        for (x = x0; x < x1; x++) row[x] = (unsigned char)c;
    }
}

static const short hh[5] = {96, 118, 74, 128, 88};      /* how tall each curtain of the aurora hangs */
/* how bright a curtain is, so many pixels above its foot: for each of the five, at each of 65
   strengths.  aur_len is where it has faded out, so nothing above that is even looked at. */
static unsigned char aur_lev[5][65][128], aur_len[5][65];
static void __attribute__((optimize("Os"))) build_aurora(void)
{
    int c, y, b;
    for (c = 0; c < 5; c++)
        for (b = 0; b <= 64; b++)
            for (y = 0; y < hh[c]; y++) {
                float u = 1.0f - y / (float)hh[c];
                int v = (int)(u * u * (y < 3 ? 0.45f + 0.18f * y : 1.0f) * 62 * b / 64);       /* crisp at the foot */
                aur_lev[c][b][y] = (unsigned char)(v < 2 ? 0 : P_PLASMA + (v > 62 ? 62 : v));
                if (v >= 2) aur_len[c][b] = (unsigned char)(y + 1);
            }
}

/* ------------------------------------------------- the city and the sleigh ---- */
/* Seattle, in the manner of a 16-bit title screen: nine landmark sprites standing apart from one
   another along a 640-pixel loop (the Space Needle, the Kingdome, Pike Place Market, Columbia
   Center, Smith Tower, Rainier Tower, 1201 Third, Two Union Square and the Municipal Tower), in
   the order they stand from north to south, the six towers all to one scale of height; and
   behind them a row of the same towers at half size, in two flat blues, creeping at a third of
   the speed.  The far row is made here from the near one, so it costs the disk nothing. */
#define NLM   9
#define LOOPW 640
#define FARW  512
#define FARH  80
#define CITY_Y (SEA_Y - 14)     /* where the landmarks stand: Alaskan Way and the sea wall are in front of them */
static const Asset *lm[NLM];
static unsigned char farb[FARW * FARH];
/* Two more rows of city between those, packed wall to wall: one in the middle distance, and one at
   the landmarks' own speed, close behind them, so that no gap between two landmarks is bare. */
#define MIDW  560
#define MIDH  72
#define TOWNH 72
static unsigned char midb[MIDW * MIDH], town[LOOPW * TOWNH];
static unsigned char refl[256];                 /* what each colour looks like lying in the water */

static int luma(int c) { return (pal[c * 3] * 3 + pal[c * 3 + 1] * 6 + pal[c * 3 + 2]) / 10; }

/* The Space Needle stands back from the waterfront: three quarters the size, in its own colours,
   between the far city and the landmarks, and passing at a speed between theirs. */
#define NDW 48
#define NDH 96
static unsigned char ndl[NDW * NDH];
static int ndl_h, ndl_px, ndl_cut, ndl_gone;      /* ndl_cut: the rows of its saucer, left out when that has flown off */
static int strip_from;

/* A picture with see-through parts, worked out beforehand: for each line, where its solid runs
   begin and how long they are.  Drawing it is then nothing but copying; not one pixel is tested. */
typedef struct { const unsigned char *pix; int w, h; unsigned short *at; short *run; } Strip;
static Strip s_far, s_mid, s_town, s_mtn, s_ndl, s_lm[NLM];

static void strip_make(Strip *s, const unsigned char *pix, int w, int h)
{
    int pass, x, y, n = 0;
    s->pix = pix; s->w = w; s->h = h;
    if (!s->at) s->at = malloc((h + 1) * sizeof *s->at);
    for (pass = 0; pass < 2; pass++) {                  /* count them, then keep them */
        if (pass) { free(s->run); s->run = malloc((n + 1) * 2 * sizeof *s->run); }
        for (y = n = 0; y < h; y++) {
            const unsigned char *q = pix + y * w;
            s->at[y] = (unsigned short)n;
            for (x = 0; x < w; ) {
                int x0;
                while (x < w && !q[x]) x++;
                if (x == w) break;
                for (x0 = x; x < w && q[x]; x++) ;
                if (pass) { s->run[n * 2] = (short)x0; s->run[n * 2 + 1] = (short)(x - x0); }
                n++;
            }
        }
        s->at[h] = (unsigned short)n;
    }
}

#ifdef __wasm__
static inline void copy_run(unsigned char *d, const unsigned char *q, int n) { if (n > 0) memcpy(d, q, n); }   /* the web build (web/) */
#else
static inline void copy_run(unsigned char *d, const unsigned char *q, int n)
{
    int a, b, c;
    while (n > 0 && ((unsigned long)d & 3)) { *d++ = *q++; n--; }       /* a write across two dwords costs three more clocks */
    c = n >> 2;
    __asm__ __volatile__("cld; rep movsl" : "=&c"(c), "=&D"(a), "=&S"(b) : "0"(c), "1"(d), "2"(q) : "memory");
    d = (unsigned char *)a; q = (const unsigned char *)b;
    for (n &= 3; n > 0; n--) *d++ = *q++;
}
#endif

/* the first h lines of it, at x,y, clipped */
static void strip_part(const Strip *s, int h, int x, int y, int from, int to)      /* only its columns from..to */
{
    int r, k;
    if (from < -x) from = -x;
    if (to > TW - x) to = TW - x;
    if (!s->at || from >= to) return;
    if (y + h > TH) h = TH - y;
    for (r = y < -strip_from ? -y : strip_from; r < h; r++) {
        const unsigned char *q = s->pix + r * s->w;
        unsigned char *d = fb + (y + r) * TW + x;
        for (k = s->at[r]; k < s->at[r + 1]; k++) {
            int a = s->run[k * 2], b = a + s->run[k * 2 + 1];
            if (a >= to) break;
            if (a < from) a = from;
            if (b > to) b = to;
            if (b > a) copy_run(d + a, q + a, b - a);
        }
    }
}
static void strip_draw(const Strip *s, int h, int x, int y) { strip_part(s, h, x, y, 0, s->w); }
static void strip_loop(const Strip *s, int h, int x, int y) { for (; x < TW; x += s->w) strip_draw(s, h, x, y); }

/* the city's own colour nearest to this one */
static int tint(int r, int g, int b)
{
    int i, best = P_CITY, bd = 1 << 30;
    for (i = P_LM + 1; i < P_WIN + 8; i++) {
        int dr = pal[i * 3] - r, dg = pal[i * 3 + 1] - g, db = pal[i * 3 + 2] - b, d = dr * dr + dg * dg + db * db;
        if (i > P_LM + 26 && i < P_CITY) continue;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
static int lattice(int u, int v);

/* One row of offices, each a lit front and a side in shadow, in the four kinds of front the
   original's towers have: punched windows, level bands, upright ribs, and a close lilac grid.
   Two passes: a tall row standing back, then a lower one across its feet. */
static void __attribute__((optimize("Os"))) build_row(unsigned char *buf, int bw, int bh, int near)
{
    int face[4], side = near ? tint(0, 8, 52) : P_CITY, line[4], lit[4], pass, n = near * 100, x, k;
    face[0] = near ? tint(0, 33, 57) : P_CITY;     line[0] = near ? P_CITY + 3 : P_CITY + 1;
    face[1] = near ? P_CITY + 1 : P_CITY + 1;      line[1] = near ? P_CITY + 5 : P_CITY + 2;
    face[2] = near ? tint(4, 40, 84) : P_CITY;     line[2] = near ? P_CITY + 4 : P_CITY + 2;
    face[3] = near ? tint(0, 14, 50) : P_CITY + 1; line[3] = near ? P_CITY + 2 : P_CITY + 2;
    lit[0] = near ? tint(165, 206, 231) : P_CITY + 5; lit[1] = near ? tint(222, 173, 231) : P_CITY + 6;
    lit[2] = near ? tint(181, 90, 33) : P_WIN + 1;    lit[3] = near ? tint(231, 247, 255) : P_CITY + 7;
    memset(buf, 0, (size_t)bw * bh);
    for (pass = 0; pass < 2; pass++)
        for (x = pass * 9; x < bw + pass * 9; n++) {
            int r1 = lattice(n, 11), r2 = lattice(n, 23), kind = lattice(n, 37) & 3, w = 15 + r1 % 14, h, sw, q, y;
            if (bw + pass * 9 - x < w + 12) w = bw + pass * 9 - x;          /* the last one closes the loop */
            h = pass ? bh * 3 / 10 + r2 * (bh * 3 / 10) / 255 : bh / 2 + r2 * (bh / 2 - 6) / 255;
            sw = w / 4;
            for (q = 0; q < w; q++)
                for (y = 0; y < h; y++) {
                    int c = q >= w - sw ? side : face[kind], down = h - 1 - y, floor = lattice(n * 64 + down / 3, 51);
                    int room = lattice(n * 911 + (kind == 1 ? q / 4 : q), down), on = room < (floor > 205 ? 190 : near ? 72 : 44);
                    if (down == 0) c = line[kind];
                    else if (down < 4 || y < 3) ;                           /* parapet, and the street door */
                    else if (q < w - sw) {
                        int pane = kind == 2 ? q % 2 && down % 3 : kind == 1 ? down % 3 == 1 : down % 3 == 1 && q % 2;
                        if (q == 0) c = line[kind];
                        else if (pane && on) c = lit[kind == 3 ? (room & 4 ? 1 : 3) : floor % 11 == 0 ? 2 : room & 1 ? 0 : kind == 0 ? 1 : 3];
                        else if (kind == 1 && down % 3 == 0) c = line[1];
                        else if (kind == 2 && q % 2 == 0) c = line[2];
                        else if (kind == 0 && down % 3 == 0) c = near ? P_CITY + 2 : c;
                    } else if (down % 3 == 1 && q % 2 && room < 30) c = near ? line[kind] : P_CITY + 2;
                    buf[(bh - 1 - y) * bw + (x + q) % bw] = (unsigned char)c;
                }
            if (r1 & 1)                                                     /* plant room, or a mast */
                for (y = h; y < h + (r1 & 2 ? 3 : 5) && y < bh; y++)
                    for (k = r1 & 2 ? 3 : w / 2; k < (r1 & 2 ? w - sw - 2 : w / 2 + 1); k++)
                        buf[(bh - 1 - y) * bw + (x + k) % bw] = (unsigned char)(r1 & 2 ? side : line[kind]);
            x += w;
        }
}

/* how many lines at the foot of a row have no gap in them */
static int solid_foot(const unsigned char *buf, int bw, int bh)
{
    int y = bh;
    while (y > 0 && !memchr(buf + (y - 1) * bw, 0, bw)) y--;
    return bh - y;
}
static int town_foot;

#define PAN_H 290
#include "titlecamera.h"
#include "titlelights.h"

static void __attribute__((optimize("Os"))) build_city(void)
{
    static const unsigned char plan[] = {7, 3, 5, 4, 2, 6, 3, 7, 4, 5, 6, 3, 2, 7, 5, 4, 6, 3, 7, 5};
    static int coloured = 0;
    const Asset *p = dat_find("ti_pal");
    int i, x, y, n, used = 0, at;
    for (i = 0; i < NLM; i++) { char nm[16]; sprintf(nm, "ti_l%d", i); lm[i] = dat_find(nm); }
    if (p) memcpy(pal + (P_LM + 1) * 3, p->pix, p->w < 78 ? p->w : 78);
    if (!coloured) {                            /* the sprites count their colours from 1: move them to our block */
        coloured = 1;
        for (i = 0; i < NLM; i++)
            if (lm[i]) for (x = 0; x < lm[i]->w * lm[i]->h; x++) if (lm[i]->pix[x]) lm[i]->pix[x] += P_LM;
    }
    noffice=0; memset(fireworks,0,sizeof fireworks); launch_left=0;
    memset(ndl, 0, sizeof ndl);
    if (lm[0] && lm[0]->w * 3 / 4 < NDW && lm[0]->h * 3 / 4 < NDH) {
        const Asset *a = lm[0];
        ndl_h = a->h * 3 / 4 + 1; ndl_px = a->px * 3 / 4;
        for (y = 4; y < a->h; y++)              /* the painted beacon is left out: draw_needle_back pulses one */
            for (x = 0; x < a->w; x++) {        /* every pixel lands somewhere and the brighter wins, so no line thins to nothing */
                unsigned char c = a->pix[y * a->w + x], *d = &ndl[y * 3 / 4 * NDW + x * 3 / 4];
                if (c && (!*d || luma(c) > luma(*d))) *d = c;
            }
    }
    {   /* the saucer is everything down to where the tower narrows again under its widest line */
        int wide = 0, wr = 0;
        for (y = 0; y < ndl_h; y++) { int n = 0; for (x = 0; x < NDW; x++) n += !!ndl[y * NDW + x]; if (n > wide) { wide = n; wr = y; } if (y > wr && n < wide / 3 && y < ndl_h / 2) break; }
        ndl_cut = y < ndl_h / 2 ? y : 0;
    }
    if (lm[1])                                  /* the dome's ramps have the stadium behind them, not the far city */
        for (y = 0; y < lm[1]->h; y++) {
            unsigned char *q = lm[1]->pix + y * lm[1]->w;
            int l = 0, r = lm[1]->w - 1;
            while (l < r && !q[l]) l++;
            while (r > l && !q[r]) r--;
            for (x = l; x < r; x++) if (!q[x]) q[x] = C_ROAD;
        }
    memset(farb, 0, sizeof farb);
    /* a low town first, shoulder to shoulder, so no gap shows bare hillside at street level */
    for (x = 0, n = 0; x < FARW; n++) {
        int w = 9 + n * 7 % 11, h = 12 + n * 13 % 17, q;
        for (q = x; q < x + w && q < FARW; q++)
            for (y = 0; y < h; y++)
                farb[(FARH - 1 - y) * FARW + q] = (unsigned char)(q == x ? P_CITY + 1 : y > 1 && y < h - 2 && y % 3 == 0 && (q - x) % 2 == 0 && (q * 7 + y * 5 + n) % 5 < 2 ? P_CITY + 3 : P_CITY);
        x += w;
    }
    /* then the towers, as many as fit, with what is left over shared out between them: a pixel
       or two of sky apart instead of the half-street they used to stand at */
    for (i = 0, at = 13; i < 14; i++) {         /* behind those, a second rank in plain silhouette, filling the sky between them */
        const Asset *a = lm[plan[(i * 3 + 1) % 20]];
        if (a) for (y = 0; y < a->h / 2 - 12; y++)
            for (x = 0; x < a->w / 2; x++)
                if (a->pix[(a->h - 25 - y * 2) * a->w + x * 2]) farb[(FARH - 1 - y) * FARW + (at + x) % FARW] = (unsigned char)(y % 4 == 1 && x % 3 == 1 && lattice(i * 40 + x, y) < 70 ? P_CITY + 2 : P_CITY);
        at += 37;
    }
    build_row(midb, MIDW, MIDH, 0);
    build_row(town, LOOPW, TOWNH, 1);
    town_foot = solid_foot(town, LOOPW, TOWNH);
    for (n = 0; n < (int)sizeof plan && lm[plan[n]] && used + lm[plan[n]]->w / 2 <= FARW - n; n++) used += lm[plan[n]]->w / 2;
    for (i = 0, at = 0; i < n; i++) {
        const Asset *a = lm[plan[i]];
        int x0 = at + (FARW - used) * i / n;
        for (y = 0; y < a->h / 2 && y < FARH; y++)
            for (x = 0; x < a->w / 2; x++) {
                const unsigned char *q = a->pix + (a->h - 1 - y * 2) * a->w + x * 2;
                if (q[0] && x0 + x < FARW) farb[(FARH - 1 - y) * FARW + x0 + x] = (unsigned char)(luma(q[0]) > 130 ? P_CITY + 4 : P_CITY + 1);
            }
        at += a->w / 2;
    }
    strip_make(&s_far, farb, FARW, FARH); strip_make(&s_mid, midb, MIDW, MIDH); strip_make(&s_town, town, LOOPW, TOWNH);
    if (ndl_h) strip_make(&s_ndl, ndl, NDW, ndl_h);
    for(i=2;i<8;i++) if(lm[i]) office_register(lm[i]->pix,lm[i]->w,lm[i]->h);
    office_register(town,LOOPW,TOWNH);office_register(midb,MIDW,MIDH);
    for (i = 0; i < NLM; i++) if (lm[i]) strip_make(&s_lm[i], lm[i]->pix, lm[i]->w, lm[i]->h);
    for (i = 0; i < 256; i++) {                 /* water keeps a light's warmth and drowns everything else */
        int lum = luma(i), warm = pal[i * 3] > pal[i * 3 + 2] + 30;
        refl[i] = (unsigned char)(warm && lum > 110 ? P_WIN + 2 : lum > 170 ? P_SEA + 4 : lum > 110 ? P_SEA + 3 : lum > 60 ? P_SEA + 2 : lum > 34 ? P_SEA + 1 : P_SEA);
    }
}

/* The city lives by its palette: offices come on and go off, and the market's neon buzzes, by
   moving a few DAC entries.  Not one pixel is redrawn for it. */
static void city_lights(float t)
{
    static unsigned char base[78];
    static int kept = 0;
    int i;
    office_step(t);
    if (!kept) { kept = 1; memcpy(base, pal + (P_LM + 1) * 3, 78); }
    for (i = 0; i < 26; i++) {
        const unsigned char *b = base + i * 3;
        int hot = b[0] > b[2] + 60, neon = hot && b[0] > 190 && b[1] < 110;
        float k = 1;
        int c;
        if (neon) k = sinf(t * 37.0f) * sinf(t * 5.3f) > 0.72f ? 0.45f : 0.92f + 0.08f * sinf(t * 60.0f);
        else continue;
        for (c = 0; c < 3; c++) pal[(P_LM + 1 + i) * 3 + c] = (unsigned char)(b[c] * k > 255 ? 255 : b[c] * k);
    }
}

static void draw_needle_back(float off, float t)
{
    int x = needle_x(off), k, y = CITY_Y - 3 - ndl_h - pan_y + PAN(95);
    if (!ndl_h) return;
    for (k = 0; k < 2; k++, x += 520) {
        float w = 0.5f + 0.5f * sinf(t * 1.57f);            /* the aircraft lamp: swells, holds, dies right down */
        int g = (int)(4.9f * w * w * w), mx = x + ndl_px;
        if (x >= TW || x + NDW <= 0) continue;
        if (ndl_gone) { strip_from = ndl_cut; strip_draw(&s_ndl, ndl_h, x, y); strip_from = 0; continue; }
        strip_draw(&s_ndl, ndl_h, x, y);
        vfill(mx, mx + 1, y + 1, y + 4, P_SNOW + 2);        /* the mast */
        if (g > 1) { vfill(mx - 1, mx + 2, y + 1, y + 2, P_BAUBLE + g - 1); vfill(mx, mx + 1, y, y + 3, P_BAUBLE + g - 1); }
        vfill(mx, mx + 1, y + 1, y + 2, P_BAUBLE + (w > 0.85f ? 5 : g));
    }
}

/* The broadcasting mast on the hill, miles behind everything: a thread of steel that can hardly
   be made out, and up it a line of red lamps, each swelling and sinking a little after the last. */
static void __attribute__((noinline, optimize("Os"))) draw_mast(float off, float t)
{
    int x = 318 - (int)(off * 0.12f) % (TW + 40), y = CITY_Y - 4 - pan_y + PAN(76), k;
    if (x < -4) x += TW + 40;
    if (x < 1 || x >= TW - 1) return;
    vfill(x, x + 1, y - 106, y, P_CITY + 1);
    for (k = 0; k < 7; k++) {
        int yy = y - 107 + k * 9, g = (int)(4.2f + 1.3f * sinf(t * 1.5f - k * 0.5f));
        if (yy < 1 || yy >= TH - 1) continue;
        vfill(x - 1, x + 2, yy, yy + 1, P_BAUBLE + g - 2); vfill(x, x + 1, yy - 1, yy + 2, P_BAUBLE + g - 2);
        fb[yy * TW + x] = (unsigned char)(P_BAUBLE + g);
    }
}

static void __attribute__((noinline, optimize("Os"))) draw_city(float off, float t)
{
    int open = pan_y || camera.phase || (camera.cut >= 0 && front_x((int)camera.cut - 1, off) < TW), base = CITY_Y - 4 - pan_y;
    /* at rest the feet of the far rows are behind the near ones: not drawn, since nobody sees them */
    int hid = open ? 0 : town_foot - 4, hid2 = open ? 0 : town_foot - 2;
    draw_mast(off, t);
    strip_loop(&s_far, FARH - hid, -((int)(off * 0.30f) % FARW), base + PAN(82) - FARH);
    if (open) vfill(0, TW, base + PAN(82), CITY_Y, P_CITY + 0);    /* while it pans, what is under a far row is dark ground */
    strip_loop(&s_mid, MIDH - hid2, -((int)(off * 0.50f) % MIDW), base + 2 + PAN(90) - MIDH);
    if (open) vfill(0, TW, base + 2 + PAN(90), camera.phase ? TH : CITY_Y, P_CITY + 0);
    draw_needle_back(off, t);
}

/* A place to open the empty lot: at or before this spot on the waterfront, where no landmark
   stands across it and a house of the town row ends. */
static int __attribute__((optimize("Os"))) lot_split(int x)
{
    int i, y, best = x, most = -1, n;
    for (n = 0; n < 130 && (n < 24 || most < 0); n++) {
        int c = (x - n) % LOOPW, hit = 0, step = 0;
        for (i = 1; i < NLM; i++)
            if (lm[i]) { int d = (c - lm[i]->x + 2 * LOOPW) % LOOPW; if (d > 0 && d < lm[i]->w) hit = 1; }
        if (hit) continue;
        for (y = 0; y < TOWNH; y++) step += !town[y * LOOPW + c] != !town[y * LOOPW + (c + LOOPW - 1) % LOOPW];
        if (step > most) { most = step; best = x - n; }
    }
    return best;
}

/* everything that stands on the waterfront, with the empty lot in it when there is one */
static void __attribute__((noinline, optimize("Os"))) draw_front(float off, float t)
{
    int i, k, cut = (int)camera.cut, first = ((int)(off - camera.lost) - (cut >= 0 ? (int)(GAP_W + camera.back) : 0)) / LOOPW - 1;
    if (first < 0) first = 0;
    for (k = first; k < first + 4; k++) {
        int c = cut - k * LOOPW, x = k * LOOPW;
        if (cut < 0 || c <= 0 || c >= LOOPW) c = LOOPW;
        strip_part(&s_town, TOWNH, front_x(x, off), CITY_Y - TOWNH, 0, c);
        if (c < LOOPW) strip_part(&s_town, TOWNH, front_x(x + c, off) - c, CITY_Y - TOWNH, c, LOOPW);
    }
    for (i = 1; i < NLM; i++) {             /* 0 is the Needle, drawn above */
        if (!lm[i]) continue;
        for (k = first; k < first + 4; k++) {
            int sx = front_x(lm[i]->x + k * LOOPW, off), sy = CITY_Y - lm[i]->py;
            if (sx >= TW || sx + lm[i]->w <= 0) continue;
            strip_draw(&s_lm[i], lm[i]->h, sx, sy);
            if(i==2 || i==6 || i==7) {
                int ry,rx=lm[i]->w/2;
                for(ry=0;ry<lm[i]->h;ry++) {
                    int left=0,right=lm[i]->w-1;
                    while(left<=right && !lm[i]->pix[ry*lm[i]->w+left])left++;
                    while(right>=left && !lm[i]->pix[ry*lm[i]->w+right])right--;
                    if(left<=right){rx=(left+right)/2;break;}
                }
                roof_beacon(sx+rx,sy+ry-1,t,i);
            }
        }
    }
}

static int race_on;             /* 1 the car race, 2 the boat race (titlerace.h): the ordinary traffic keeps out of its way */
static int ferry_at[2] = {-999, 0}, boat_at[2] = {-999, 0};      /* where a lost reindeer can ride (titlekatmai.h) */
#include "titletraffic.h"
static void __attribute__((noinline, optimize("Os"))) car(int x, int y, int right, int body)
{
    int j,front=right?x+12:x-1,dir=right?1:-1,roof=body%3;
    /* A dim, widening pool of headlights across the road, behind the vehicle. */
    for(j=0;j<12;j++){
        int a=front+dir*j;
        vfill(a,a+1,y+1,y+2+(j>5),j<4?P_WIN+3:C_LANE);
    }
    vfill(x+3-roof,x+8+roof,y-1,y,P_CITY+5);
    vfill(x+2,x+11,y,y+1,body);vfill(x,x+12,y+1,y+3,body);
    vfill(x+4-roof,x+6,y-1,y,P_SNOW+3);vfill(x+7,x+8+roof,y-1,y,P_CITY+2);
    vfill(x+1,x+11,y+2,y+3,C_WALLD);
    vfill(x+2,x+4,y+2,y+4,0);vfill(x+8,x+10,y+2,y+4,0);
    vfill(x+2,x+3,y+3,y+4,C_KERB);vfill(x+8,x+9,y+3,y+4,C_KERB);
    vfill(front,front+1,y+1,y+2,P_WIN+7);
    vfill(right?x:x+11,right?x+1:x+12,y+1,y+2,P_BAUBLE+4);
}

/* The waterfront: pavement, Alaskan Way with its traffic, a kerb with lamps along it, and the sea
   wall going down into the bay.  It is fixed to the landmarks and passes at their speed. */
static void __attribute__((noinline, optimize("Os"))) draw_street(float off, float t)
{
    static const unsigned char paint[6] = {P_SNTA + 1, P_SNOW + 8, P_CITY + 5, P_SNOW + 4, P_BAUBLE + 2 * 6 + 2, P_SNTA + 3};
    int o = (int)off, x, y = CITY_Y, k;
    vfill(0, TW, y, y + 2, C_KERB);
    vfill(0, TW, y + 2, y + 9, C_ROAD);
    vfill(0, TW, y + 9, y + 10, C_KERB);
    vfill(0, TW, y + 10, SEA_Y - 1, C_WALL);
    vfill(0, TW, SEA_Y - 1, SEA_Y, C_WALLD);
    for (x = -(o % 12); x < TW; x += 12) {
        vfill(x, x + 6, y + 5, y + 6, C_LANE);              /* the line down the middle */
        vfill(x, x + 1, y, y + 2, C_WALL);                  /* paving */
        vfill(x + 3, x + 4, y + 10, y + 12, C_WALLD);       /* coursed stone */
        vfill(x + 9, x + 10, y + 12, y + 14, C_WALLD);
    }
    if (race_on != 1) for (k = 0; k < 6; k++) {
        float a = fmodf(t * 21.0f + k * 97.0f + (k & 1) * 22, TW + 60.0f), b = fmodf(t * 47.0f + k * 83.0f, TW + 60.0f);
        car((int)a - 30, y + 1, 1, paint[k]);
        car(TW + 30 - (int)b, y + 5, 0, paint[5 - k]);
    }
    for (x = -(o % 48) + 20; x < TW; x += 48) {
        vfill(x, x + 1, y - 5, y + 9, C_KERB);
        vfill(x - 2, x + 3, y - 6, y - 5, C_KERB);
        vfill(x - 2, x, y - 5, y - 4, P_WIN + 6); vfill(x + 1, x + 3, y - 5, y - 4, P_WIN + 6);
        vfill(x - 5, x + 6, y + 8, y + 9, C_WALL);          /* its pool of light on the road */
        vfill(x - 4, x + 5, y + 9, y + 10, P_WIN + 2);
    }
    viaduct(off);
}

/* Rainier and Baker, away behind the city.  They barely move -- a mountain forty miles off
   does not slide past the way a building does, and that difference is what sells the
   distance.  Rock is the dimmest city colour, the snowfields the pale end of the snow ramp. */
#define MTNW 1000
#define MTNH 128
static unsigned char mtn[MTNW * MTNH];
/* every wave below goes a whole number of times round the loop, so it has no seam */
#define WAVE(n, x, ph) sintab[((x) * (n) * 1024 / MTNW + (ph)) & 1023]
/* Rainier's outline as Seattle sees it: not a peak but a great rounded dome, flat along the top,
   with Liberty Cap stepping down on one side, and on the other shoulder the spike of Little
   Tahoma standing clear of the slope; then long skirts that ease out into the haze. */
static int rainier(int dx)
{
    static const short at[][2] = {{-235, 0}, {-185, 7}, {-145, 17}, {-118, 27}, {-103, 33}, {-94, 45}, {-87, 38}, {-68, 46},
        {-48, 60}, {-32, 73}, {-20, 81}, {-8, 86}, {5, 87}, {13, 84}, {19, 79}, {27, 81}, {33, 77}, {48, 63}, {68, 49},
        {96, 35}, {132, 20}, {178, 8}, {235, 0}};
    int k;
    dx = dx * 2;
    if (dx <= -235 || dx >= 235) return 0;
    for (k = 1; dx > at[k][0]; k++) ;
    k = at[k - 1][1] * 64 + (at[k][1] - at[k - 1][1]) * 64 * (dx - at[k - 1][0]) / (at[k][0] - at[k - 1][0]);
    return 45 + k * 28 / (87 * 64);     /* lifted clear of the rooftops: from the city you see the top two thirds */
}
static int lattice(int u, int v) { unsigned h = (unsigned)u * 374761393u + (unsigned)v * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (h >> 16) & 255; }
static int rough(int u, int v)          /* smooth noise, 0..255; 256 to a lattice step */
{
    int a = u >> 8, b = v >> 8, fu = u & 255, fv = v & 255;
    int p = lattice(a, b) * (256 - fu) + lattice(a + 1, b) * fu, q = lattice(a, b + 1) * (256 - fu) + lattice(a + 1, b + 1) * fu;
    return (p * (256 - fv) + q * fv) >> 16;
}
static void __attribute__((optimize("Os"))) build_mountains(void)
{
    int x, y;
    memset(mtn, 0, sizeof mtn);
    for (x = 0; x < MTNW; x++) {
        int d1 = x - 250, d2 = x - 750;                             /* Rainier, and Baker the other way round and smaller */
        int big = rainier(d1), dx = d1, h, full = 73;
        int hills = 45 + (WAVE(3, x, 0) * 4 + WAVE(8, x, 300) * 3 + WAVE(19, x, 700)) / 1024;
        int firs = 34 + (WAVE(2, x, 500) * 7 + WAVE(7, x, 100) * 4) / 1024;
        static const signed char tooth[7] = {0, 2, 4, 1, 3, 1, 0};
        if (x >= 500) { big = (rainier(-d2 * 3 / 2) - 45) * 2 / 3 + 45; dx = d2; full = 63; }
        h = big <= 45 ? 0 : big + (full - big) * (WAVE(61, x, 90) + WAVE(137, x, 400)) / (1024 * 12);    /* smooth ice on top, rougher lower down */
        for (y = 1; y <= h; y++) {
            /* Glaciers fan out from the summit and break up as they go; cleavers of rock stand
               between them.  So: noise stretched down the slope, its slope is the light, and the
               highest of it low on the mountain is bare rock. */
            int down = full - y, fan = dx * 2600 / (down + 12) + 90000;
            int n = (rough(fan, down * 45) * 2 + rough(fan * 2, down * 100 + 5000)) / 3;
            int n2 = (rough(fan + 110, down * 45) * 2 + rough(fan * 2 + 200, down * 100 + 5000)) / 3;
            int light = (n - n2) * 5 + dx * 4 + 25 + (((x + y) & 1) ? 22 : -22), c;        /* the moon is on the right */
            int bare = 205 - down * 4;
            if (down > 3 && n > bare) c = light > 0 ? P_SNOW + 0 : C_ROCK;
            else c = light > 70 ? P_SNOW + 4 : light > 0 ? P_SNOW + 3 : light > -60 ? P_SNOW + 2 : P_SNOW + 1;
            /* sixty miles of air: the lower it is, the more it goes to one blue */
            if (y + (int)(lattice(x, y) >> 5) - 4 < full * 80 / 100 && c > P_SNOW && c != C_ROCK) c--;
            if (y < full * 74 / 100 && ((x + y) & 1)) c = P_SNOW + 0;
            if (y < full * 68 / 100 && !((x + y) & 1)) c = C_ROCK;
            mtn[(MTNH - y) * MTNW + x] = (unsigned char)c;
        }
        for (y = 1; y <= hills; y++)                                /* the foothills, hazy, with a lit edge */
            mtn[(MTNH - y) * MTNW + x] = (unsigned char)(y == hills || (y > hills - 4 && ((x + y) & 1)) ? C_ROCK : P_CITY);
        firs += tooth[x % 7] + tooth[(x * 3 + x / 11) % 7] / 2;     /* and the near ridge, every fir on it */
        for (y = 1; y <= firs; y++) mtn[(MTNH - y) * MTNW + x] = C_FIRS;
    }
    strip_make(&s_mtn, mtn, MTNW, MTNH);
}
static void draw_mountains(float off)
{
    strip_loop(&s_mtn, pan_y ? MTNH : MTNH - 18, -((int)off % MTNW), MTN_BASE + PAN(70) - MTNH);
    if (pan_y) vfill(0, TW, MTN_BASE + PAN(70), CITY_Y, C_FIRS);
}

#include "titlesky.h"

/* The moon, showing through only where the curtains thin out. */
/* The aiming game can break it: each rocket knocks a piece off the rim (dmg of them are gone), the
   fifth blows it to bits, and after a while a new one grows in its place (r is its radius then). */
static int moon_dmg;
static float touch_moon, touch_tree, touch_star, touch_ferry;      /* when each was last clicked (titletouch.h) */
static float moon_gone = -99;
#define MOON_AWAY 22
static void __attribute__((noinline, optimize("Os"))) draw_moon(int cx, int cy, int r)
{
    static const signed char bite[4][2] = {{7,-5},{-8,2},{2,8},{-4,-8}};
    int x, y, b;
    for (y = -9; y <= 9; y++)
        for (x = -9; x <= 9; x++) {
            int px = cx + x, py = cy + y, d2 = x * x + y * y;
            if (d2 > r * r || px < 0 || py < 0 || px >= TW || py >= TH) continue;
            if (fb[py * TW + px] > P_PLASMA + 16) continue;
            for (b = 0; b < moon_dmg; b++) {
                int dx = x - bite[b][0], dy = y - bite[b][1];
                if (dx * dx + dy * dy + ((x * 5 + y * 3) & 7) < 30) break;       /* a ragged bite */
            }
            if (b < moon_dmg) continue;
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
    if (r == 9 && touch_moon > 0 && christmas_t - touch_moon < 2.6f) {      /* clicked: it smiles, and winks */
        static const signed char face[] = {-4,-3, -4,-2, 4,-3, 4,-2, -5,2, -4,3, -3,4, -2,5, -1,5, 0,5, 1,5, 2,5, 3,4, 4,3, 5,2};
        int wink = christmas_t - touch_moon > 1 && christmas_t - touch_moon < 1.5f;
        for (b = 0; b < (int)sizeof face; b += 2) {
            x = cx + face[b]; y = cy + face[b + 1];
            if (wink && b == 4) continue;
            if (x > 1 && x < TW - 2 && y > 0 && y < TH && fb[y * TW + x] >= P_SNOW && fb[y * TW + x] < P_SNOW + 12) { fb[y * TW + x] = P_CITY; if (wink && b == 6) fb[y * TW + x - 1] = fb[y * TW + x + 1] = P_CITY; }
        }
    }
}

/* Elliott Bay in the foreground: deep blue water with the city shimmering in it, and a
   Washington State ferry crossing, lit up.  The reflection is the skyline itself sampled back
   out of the buffer and smeared downward with a sideways wobble, which is what water does to
   a light; it costs one pass over forty rows. */
static void __attribute__((noinline, optimize("Os"))) draw_ferry(int fx, int fy)
{
    /* A Washington State ferry of the Bremerton run: double-ended, a white house over a dark green
       hull, open car deck at each end, a pilot house at each end of the top deck and one stack
       amidships with its green band.  White is a night grey here; the windows are what is bright. */
    const int L=132;
    int x,k, dark=P_CITY, white=P_SNOW+5, shade=P_SNOW+3, green=P_TREE+6;
    for(k=0;k<7;k++) {
        int in=k<3?0:(k-2)*4;
        vfill(fx+in,fx+L-in,fy+8+k,fy+9+k,k<2?P_TREE+2:dark);
    }
    vfill(fx,fx+L,fy+7,fy+8,white);                         /* the rubbing strake */
    vfill(fx+4,fx+L-4,fy+1,fy+7,white);                     /* car deck */
    vfill(fx+4,fx+L-4,fy+5,fy+6,green);
    vfill(fx+4,fx+14,fy+2,fy+7,dark);vfill(fx+L-14,fx+L-4,fy+2,fy+7,dark);    /* its open ends */
    for(x=0;x<L-40;x+=6) vfill(fx+20+x,fx+23+x,fy+2,fy+4,(x/6)%4==1?dark:P_WIN+6);
    vfill(fx+16,fx+L-16,fy-5,fy+1,white);                   /* passenger cabin */
    vfill(fx+16,fx+L-16,fy-5,fy-4,shade);
    for(x=0;x<L-40;x+=4) vfill(fx+20+x,fx+22+x,fy-3,fy-1,(x/4)%7==3?shade:P_WIN+5);
    vfill(fx+30,fx+L-30,fy-6,fy-5,shade);                   /* sun deck rail */
    for(k=0;k<2;k++) {
        int px=k?fx+L-36:fx+22;
        vfill(px,px+14,fy-10,fy-5,white);
        vfill(px-1,px+15,fy-11,fy-10,shade);
        for(x=2;x<12;x+=3)vfill(px+x,px+x+2,fy-9,fy-7,P_WIN+6);
        vfill(px+7,px+8,fy-14,fy-11,shade);
        vfill(px+7,px+8,fy-15,fy-14,P_BAUBLE+(k?13:1));
    }
    vfill(fx+61,fx+71,fy-13,fy-5,white);                    /* the stack */
    vfill(fx+61,fx+71,fy-11,fy-9,green);vfill(fx+61,fx+71,fy-14,fy-13,dark);
}

static void draw_waterfront(float off, float t)
{
    int x, y, k;
    /* The bay is a mirror.  Each row of it is a row of the finished picture above, read upside
       down and two lines at a time (you are looking along the water, not down at it), pushed
       sideways by a swell that grows towards you, and put through a table that keeps a light's
       warmth and drowns everything else.  The towers, the aurora and Santa all lie in it, and it
       costs forty-odd row copies. */
    {
        /* Every other line of it is worked out afresh each frame and the rest are kept: it is water,
           and nobody can say which line of a ripple is a fifteenth of a second old. */
        static unsigned char wat[TH - 256][TW], low[256];
        static int odd, was_pan = -1;
        int all = pan_y != was_pan;
        was_pan = pan_y; odd ^= 1;
        if (!low[P_SEA + 1]) for (x = 0; x < 256; x++) low[x] = (unsigned char)(refl[x] > P_SEA ? refl[x] - 1 : refl[x]);
        for (y = SEA_Y; y < TH; y++) {
            int d = y - SEA_Y, from = SEA_Y - 2 - d * 4;
            unsigned char *dst = wat[d];
            if (all || (d & 1) == odd) {
                float a = d * 0.95f - t * 2.6f;
                int sh = (int)((0.8f + d * 0.10f) * (sinf(a) + 0.5f * sinf(a * 0.41f + t * 1.9f)));
                const unsigned char *src = fb + (from < 0 ? 0 : from) * TW, *map = sinf(a) < -0.45f ? low : refl;
                int x0 = sh < 0 ? -sh : 0, x1 = sh > 0 ? TW - sh : TW;
                memset(dst, map[src[0]], x0);
                for (x = x0; x < x1; x++) dst[x] = map[src[x + sh]];
                if (x1 < TW) memset(dst + x1, map[src[TW - 1]], TW - x1);
            }
            copy_run(fb + y * TW, dst, TW);
        }
    }

    /* Ripples with a shape to them: each one is a shallow arc, brighter along its crest and
       dark in its trough, drifting at its own speed.  Flat dashes read as a dotted line. */
    for (k = 1; k < 6; k += 2) {           /* a few only: the reflections carry the water now */
        int yy = SEA_Y + 3 + k * 6;
        float ph = off * (0.30f + k * 0.07f) + k * 53.0f;
        int j;
        for (j = 0; j < 4; j++) {
            int wx = (int)(fmodf(ph + j * 113.0f + sinf(t * 0.6f + k + j) * 20.0f,
                                 (float)(TW + 140))) - 70;
            int ww = 22 + ((k * 11 + j * 17) % 40), q;
            for (q = 0; q < ww; q++) {
                int bow = q * (ww - q) * 9 / (ww * ww);
                int px = wx + q;
                if (px < 0 || px >= TW || yy - bow < SEA_Y || yy - bow >= TH) continue;
                fb[(yy - bow) * TW + px] = (unsigned char)(P_SEA + (k < 3 ? 3 : 2));
                if (yy - bow + 1 < TH)
                    fb[(yy - bow + 1) * TW + px] = (unsigned char)(P_SEA + 1);
            }
        }
    }
    /* Two timber piers, built on to the sea wall: they pass exactly as fast as it does.  They stay
       below the street and clear of the Kingdome, so they never stand in front of anything. */
    {
        static const short pierx[2] = {96, 318};
        for (k = 0; k < 4; k++) {
            int px = pierx[k & 1] - (int)off % LOOPW + (k >> 1) * LOOPW, w = 74;
            if (px >= TW || px + w <= 0) continue;
            vfill(px, px + w, SEA_Y + 5, SEA_Y + 8, C_FIRS);                        /* the dark under the deck */
            for (x = 2; x < w; x += 9) {
                vfill(px + x, px + x + 2, SEA_Y + 5, SEA_Y + 12, C_WALLD);          /* posts, and a glint where each meets the water */
                vfill(px + x - 1, px + x + 3, SEA_Y + 12, SEA_Y + 13, P_SEA + 3);
            }
            vfill(px, px + w, SEA_Y, SEA_Y + 4, C_WALL);                            /* planks, with a pale front edge */
            for (x = 4; x < w; x += 5) vfill(px + x, px + x + 1, SEA_Y, SEA_Y + 4, C_WALLD);
            vfill(px, px + w, SEA_Y + 4, SEA_Y + 5, C_KERB);
            if (k & 1) {                        /* the ferry terminal: a long shed with a lit front */
                vfill(px + 8, px + 62, SEA_Y - 9, SEA_Y, C_WALLD); vfill(px + 6, px + 64, SEA_Y - 10, SEA_Y - 9, C_KERB);
                for (x = 12; x < 58; x += 6) vfill(px + x, px + x + 3, SEA_Y - 6, SEA_Y - 3, P_WIN + 4);
            }
            for (x = 8; x < w; x += 19) {                                           /* lamps, and their light on the bay */
                vfill(px + x, px + x + 1, SEA_Y - 3, SEA_Y + 2, C_KERB);
                vfill(px + x - 1, px + x + 2, SEA_Y - 4, SEA_Y - 3, P_WIN + 6);
                for (y = 14; y < 22; y += 2) vfill(px + x - (y >> 2 & 1), px + x + 2, SEA_Y + y, SEA_Y + y + 1, P_WIN + 1);
            }
        }
    }
    {   /* The ferry comes in to the terminal on the second pier, lies there, and leaves again.  It is
           placed by how far that pier has come across the picture, so it docks whatever the camera does. */
        int px = 318 - (int)off % LOOPW, d, fx, fy;
        float e;
        if (px < -200) px += LOOPW;
        d = TW - px;
        e = d < 150 ? (150 - d) * (150 - d) * 0.012f : d < 310 ? 0 : d < 370 ? -(d - 310) * (d - 310) * 0.005f : -18 - (d - 370) * 0.6f;    /* it eases off the pier and steams away, never faster than that */
        fx = px + 76 + (int)e; fy = SEA_Y + 6 + (fabsf(e) > 96 ? 12 : (int)fabsf(e) / 8);
        if (race_on == 2) { ferry_at[0] = -999; goto no_ferry; }      /* it keeps out of the boat race until the very end */
        draw_ferry(fx, fy); ferry_at[0] = fx; ferry_at[1] = fy;
        if (e) for (k = 0; k < 4; k++) vfill(fx + 136 + k * 9, fx + 143 + k * 8, fy + 13 + k, fy + 14 + k, P_SEA + 1);    /* under way */
        for (y = 0; y < 10; y++) {                          /* its lights, running in the water */
            int wob = (int)(sinf(y * 0.5f + t * 3.1f) * 2.4f);
            for (x = 0; x < 100; x += 6) vfill(fx + 13 + x + wob, fx + 14 + x + wob, fy + 15 + y, fy + 16 + y, P_SEA + (y < 4 ? 2 : 1));
        }
        no_ferry:;
    }
    {   /* and now and then a fish */
        float q = fmodf(t, 6.5f);
        int n = (int)(t / 6.5f);
        if (q < 0.9f) {
            x = 30 + lattice(n, 8) * 4 / 3 + (int)(q * 14); k = SEA_Y + 22 + (lattice(n, 9) & 15); y = k - (int)(q * (0.9f - q) * 70);
            vfill(x, x + 3, y, y + 1, P_SNOW + 7); vfill(x - 1, x, y + (q < 0.45f ? 1 : -1), y + (q < 0.45f ? 2 : 0), P_SNOW + 4);
            if (q < 0.15f || q > 0.75f) vfill(x - 2, x + 5, k + 1, k + 2, P_SEA + 3);
        }
    }
    christmas_boats(off,t);
}

/* Santa, his sleigh and two of the team, as a cloud of voxels, built once. */
static int vox_group;
static void put(int x, int y, int z, int c)
{
    if (nvox >= NVOX) return;
    vox[nvox].x = (signed char)x; vox[nvox].y = (signed char)y;
    vox[nvox].z = (signed char)z; vox[nvox].c = (unsigned char)c;vox[nvox].group=vox_group;
    nvox++;
}
static void __attribute__((optimize("Os"))) build_sleigh(void)
{
    /* Built at twice the old size, because the voxels are single pixels now: at the old scale
       a reindeer was seven pixels long and read as a brown smudge.  Bodies are drawn as shells
       -- top and two sides -- rather than solid, since nothing inside is ever seen and the
       budget is better spent on there being six of them.  He flies right to left, so the
       model is mirrored at the end and the team ends up in front, pulling. */
    int x, y, z, i;
    nvox = 0;vox_group=0;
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
    vox_group = 8;                                      /* Santa himself: he leans to the reins when the team is short */
    for (y = 1; y <= 6; y++) for (z = -4; z <= 4; z++)  /* his coat */
        if (y > 4 || z == -4 || z == 4) put(-2, y, z, P_SNTA);
    for (z = -4; z <= 4; z++) put(-2, 4, z, P_SNTA + 2);   /* his belt */
    for (z = -3; z <= 3; z++) {
        put(-2, 8, z, P_SNTA + 3); put(-2, 9, z, P_SNTA + 3);   /* his face */
        put(0, 8, z, P_SNTA + 2); put(-1, 7, z, P_SNTA + 2);    /* his beard */
        put(-2, 10, z, P_SNTA); put(-3, 11, z, P_SNTA);         /* his hat */
    }
    put(-5, 11, 0, P_SNTA); put(-6, 11, 0, P_SNTA + 2);
    vox_group = 9;
    for (x = -1; x <= 2; x++) put(x, 6, 4, P_SNTA);     /* an arm on the reins */
    for (x = 3; x <= 9; x++) put(x, 6 - (x - 3) / 3, 4, P_SNTA + 5);   /* the reins, out to the traces */
    vox_group = 0;
    for (i = 0; i < 6; i++) {
        int lead = (i == 5);
        vox_group=i+1;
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
        if(!lead)put(bx + 20, 8, bz, P_SNTA + 3);                                /* muzzle */
        for (y = 10; y <= 13; y++) {                                    /* antlers */
            put(bx + 15, y, bz - 2, P_SNTA + 5); put(bx + 15, y, bz + 2, P_SNTA + 5);
        }
        for (x = bx + 16; x <= bx + 18; x++) { put(x, 13, bz - 3, P_SNTA + 5); put(x, 13, bz + 3, P_SNTA + 5); }
        if (lead) { put(bx + 20, 8, bz, P_BAUBLE+4);put(bx + 21, 8, bz, P_BAUBLE+4); }   /* the nose */
    }
    /* A small charcoal-striped grey cat leads, with ears and an upturned tail. */
    vox_group=7;
    for(x=116;x<=123;x++)for(y=4;y<=6;y++)put(x,y,0,(x%3==0)?P_SNOW+1:P_SNOW+5);
    for(x=123;x<=126;x++)for(y=6;y<=8;y++)put(x,y,0,P_SNOW+5);
    put(124,9,0,P_SNOW+1);put(126,9,0,P_SNOW+1);put(126,7,0,0);
    for(y=1;y<=3;y++){put(117,y,0,P_SNOW+1);put(122,y,0,P_SNOW+1);}
    for(x=112;x<116;x++)put(x,6,0,P_SNOW+1);
    put(112,7,0,P_SNOW+1);put(112,8,0,P_SNOW+1);
    vox_group=0;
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

/* The big letters, the same way: the runs of ink and of letter on each line, once, and then filled. */
typedef struct { unsigned short at[65]; unsigned char (*run)[3]; int h; } Words;      /* x, length, is it letter */
static Words w_merry, w_year;
static void __attribute__((optimize("Os"))) words_make(Words *w, const unsigned char *in, const unsigned char *edge, int h)
{
    int pass, x, y, n = 0;
    w->h = h;
    for (pass = 0; pass < 2; pass++) {
        if (pass) { free(w->run); w->run = malloc((n + 1) * 3); }
        for (y = n = 0; y < h; y++) {
            w->at[y] = (unsigned short)n;
            for (x = 0; x < 256; ) {
                int k = in[y * 256 + x] ? 2 : edge[y * 256 + x] ? 1 : 0, x0 = x;
                while (x < 256 && x - x0 < 255 && (in[y * 256 + x] ? 2 : edge[y * 256 + x] ? 1 : 0) == k) x++;
                if (!k) continue;
                if (pass) { w->run[n][0] = (unsigned char)x0; w->run[n][1] = (unsigned char)(x - x0); w->run[n][2] = (unsigned char)(k == 2); }
                n++;
            }
        }
        w->at[h] = (unsigned short)n;
    }
}
static void words_draw(const Words *w, int x, int y, const unsigned char *col)
{
    int r, k;
    for (r = 0; r < w->h; r++) {
        unsigned char *row = fb + (y + r) * TW + x;
        unsigned long ink = col[r] * 0x01010101UL;
        for (k = w->at[r]; k < w->at[r + 1]; k++) {
            unsigned char *d = row + w->run[k][0];
            int n = w->run[k][1];
            unsigned long c = w->run[k][2] ? ink : 0;
            for (; n >= 4; n -= 4, d += 4) memcpy(d, &c, 4);
            for (; n > 0; n--) *d++ = (unsigned char)c;
        }
    }
}

/* The same letters loose on the water, for the screen saver: every column rides one wave and every line
   another, and they come and go a grain at a time.  Columns first and then lines, so no holes open. */
static void __attribute__((noinline, optimize("Os"))) words_ripple(const Words *w, int cx, int cy, int y0, const unsigned char *col, float lvl)
{
    int r, k, i, gone = (int)((1 - lvl) * 64);
    for (r = 0; r < w->h; r++)
        for (k = w->at[r]; k < w->at[r + 1]; k++)
            for (i = w->run[k][0]; i < w->run[k][0] + w->run[k][1]; i++) {
                int py = cy + r + y0, px = cx + i - 128;
                if (py < 0 || py >= TH || (lattice(i, r) & 63) < gone) continue;
                if (px >= 0 && px < TW) fb[py * TW + px] = w->run[k][2] ? col[r] : 0;
            }
}

/* the greet line, drawn small and straight into the buffer a character at a time */
static void __attribute__((noinline, optimize("Os"))) small_text(int x, int y, const char *s, int c)
{
    /* with a black edge all round, worked out on the font's own bits: one pass, not five */
    int r, b;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font8 + (unsigned char)*s * 8;
        if (x > TW || x < -9 || *s == ' ') continue;
        for (r = -1; r < 9; r++) {
            unsigned in = r >= 0 && r < 8 ? g[r] << 1 : 0;              /* bit 8 is the glyph's left column */
            unsigned edge = (in << 1 | in >> 1 | (r > 0 ? g[r - 1] << 1 : 0) | (r < 7 ? g[r + 1] << 1 : 0)) & ~in;
            unsigned char *d = fb + (y + r) * TW + x - 1;
            if (!(in | edge) || y + r < 0 || y + r >= TH) continue;
            for (b = 0; b < 10; b++) {
                unsigned m = 0x200u >> b;
                if (((in | edge) & m) && x - 1 + b >= 0 && x - 1 + b < TW) d[b] = (unsigned char)(in & m ? c : 0);
            }
        }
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
static void __attribute__((noinline, optimize("Os"))) title_music_next(void)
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
/* PAN_H is shared with the loop camera above. */
#define PAN_T0 1.2              /* seconds: it holds on the stars, then comes down, and is at rest by PAN_T1 */
#define PAN_T1 7.2
#define CIRCLE(a) ((unsigned)(long long)((double)(a) * 683565275.576))      /* radians to a 32-bit circle */
#define TEND  (20 * BAR)                /* 22.5s of music */
/* How long the title tune runs, read from the tune itself.
   This was a constant, and when the tune grew from 17 bars to 97 the constant stayed at the
   old 41.6 s -- so the music jumped back to the start every 41.6 s and the rondo never got
   past its first carol.  Nobody could see that in the code; it took listening to it.  A
   number that has to be kept in step with a file by hand will drift from it again, so this
   walks the tune's own delta times and adds them up.  Measured against the 97-bar tune it
   gives 237.55 s, which is what the hand-computed constant was. */
static double __attribute__((noinline, optimize("Os"))) tune_seconds(const char *asset)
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

/* The way in: Enter, or a click on the moon or on Santa and his team.  Nothing else, so that a stray
   tap on a phone leaves the picture alone.  Both are given a margin a finger can find. */
static int moon_at[2] = {-999, -999}, santa_at[2] = {-999, -999};
/* An arrow, while the mouse is moving and for a little after; gold over something that starts the room. */
static int saver;              /* (declared again with the other switches below) */
static void __attribute__((noinline, optimize("Os"))) draw_pointer(float t)
{
    static int wx = -1, wy;
    static float until;
    int x = mouse.x / 2, y = mouse.y / 2, r, c, ink = P_SNOW + 11;
    if (t < 1.3f) { wx = x; wy = y; until = 0; return; }
    if ((aim_on || resc_sight) && !saver) {         /* (the screen saver aims by itself) a gun sight instead, always shown, with a dot just where the shot goes */
        if (x > 0 && x < TW && y > 0 && y < TH) fb[y * TW + x] = P_STAR + 23;
        for (r = -6; r <= 6; r++) if (r < -1 || r > 1) {
            if (x + r > 0 && x + r < TW && y > 0 && y < TH) fb[y * TW + x + r] = P_SNTA + 6;
            if (y + r > 0 && y + r < TH && x > 0 && x < TW) fb[(y + r) * TW + x] = P_SNTA + 6;
        }
        return;
    }
    if (x != wx || y != wy) { wx = x; wy = y; until = t + 4; }
    if (t > until) return;
    for (r = 0; r < 11; r++)
        for (c = 0; c <= (r < 8 ? r : 10 - r); c++)
            if (y + r < TH && x + c < TW) fb[(y + r) * TW + x + c] = (unsigned char)(c && r < 9 && c < (r < 8 ? r : 10 - r) ? ink : 0);
}

#ifdef TPERF
static double pt_acc[16],pt_last,pt_fm;static long pt_n;
#define fm_tick() {double a_=now_seconds();(fm_tick)();pt_fm+=now_seconds()-a_;}
#define PT(k) {double n_=now_seconds();pt_acc[k]+=n_-pt_last;pt_last=n_;if(!(k))pt_n++;}
#else
#define PT(k)
#endif
static double man_t=-99;         /* the last [F]: fireworks by hand wait for the drums */
static int show_text=1,fire_key,show_tree=1,show_aurora=1,saver,text_gone,opts;
#include "titlebest.h"
#include "titlerescue.h"
#include "titlerace.h"
#include "titlekatmai.h"
static int team_down(void) { return team.crash; }
static void team_keep(void) { team.crashed_t = 0; }
static void team_mend(float t) { int g; memset(&team, 0, sizeof team); for (g = 1; g <= NDEER; g++) { team.st[g] = 3; team.at[g] = t; } }
#include "titleday.h"
#include "titlesnow.h"
#include "titlegifts.h"
static int first_round(float off) { int k = (int)(off - camera.lost) / LOOPW - 1; return k < 0 ? 0 : k; }
#include "titletouch.h"
#include "titleicons.h"
#include "titlepilot.h"
#if defined RESC_TEST || defined RACE_TEST || defined SAVER_TEST || defined MIX_TEST || defined HUNT_TEST || defined TOUCH_TEST
static const char *rt_shot;
#endif
#if defined MIX_TEST || defined HUNT_TEST
static int title_key(int k, double t); static int wait_key;
#endif
#ifdef MIX_TEST
/* Test build only: every game's key pressed while each other game is running or has just ended, the closing camera show
   arriving, the sleigh flying / coming down / down, the moon shot away, and the screen saver handing over.  Keys go through
   title_key(), as typed.  MIX.LOG: a CHECK line for each expectation (ok / FAIL) and the state at each step; M*.BMP. */
static FILE *mx_lg; static int mx_fail, mx_ok;
#define MX_CHECK(c, what) do { int _c = (c); if (_c) mx_ok++; else mx_fail++; if (mx_lg) fprintf(mx_lg, "  CHECK %-4s %s\n", _c ? "ok" : "FAIL", what); } while (0)
static void mx_state(float t, const char *what)
{
    if (!mx_lg) return;
    fprintf(mx_lg, "%.1f s %s: saver %d turn %d aim %d resc %d/out %d/sl %d race %d via %d kat %d crash %d kick %d want %.0f ndl %d cam %d/%d pan %d tree %d moon_dmg %d tune '%s'\n",
            t, what, saver, sv_turn, aim_on, resc.game, resc.out, resc.sleigh, race_on, race.via, kat.st, team.crash, team.kick, game_want, ndl_gone,
            camera.phase, camera.plan, pan_y, show_tree && !saver && !resc.game && !race_on && !kat.st && !aim_on, moon_dmg, music_song_title());
    fflush(mx_lg);
}
static int mix_test(float t)
{
    static int step, n, opened, keys, panned; static float at, next_shot = 5, fire_t;
    static char nm[16];
    int free_ = !camera.phase && !camera.plan && !pan_y;
    if (step < 8 && saver == 2) saver = 0;          /* the idle saver would cut in on the long waits */
    if (!opened) { mx_lg = fopen("MIX.LOG", "w"); opened = 1; at = t; }
    if (t > next_shot) { sprintf(nm, "M%03d.BMP", n++); rt_shot = nm; next_shot = t + 6; }
#define GO(nx) do { step = nx; at = t; keys = 0; } while (0)
#define KEY(c) title_key(c, t)
    switch (step) {
    case 0:     /* the opening pan down, then the closing show: every game's key while panned, planned and showing */
        if (pan_y > 10 && t > 1.5f && !panned) { KEY('d'); KEY('r'); KEY('k'); KEY('b'); KEY('g'); panned = 1; }
        if (panned == 1 && t > 3) { mx_state(t, "keys while panned down from the sky"); MX_CHECK(!race_on && !resc.game && !resc_key && !kat.st && !kat.key && !team.kick && !aim_on && wait_key == 'g', "nothing starts while panned; the last key waits"); KEY('g'); MX_CHECK(!wait_key, "the same key again calls it off"); panned = 2; }
        if (camera.plan && !keys) { mx_state(t, "show planned"); MX_CHECK(!race_on && !aim_on, "nothing had started"); KEY('d'); keys = 1; at = t; }
        if (keys == 1 && t - at > 1) { mx_state(t, "D while the show is planned"); MX_CHECK(race_on == 1 && !camera.plan, "the race starts at once, the show is called off"); KEY('d'); keys = 2; at = t; }
        if (camera.phase == 2 && keys == 2) { KEY('r'); KEY('b'); keys = 3; at = t; }
        if (keys == 3 && t - at > 1) { mx_state(t, "keys during the show"); MX_CHECK(!race_on && !resc.game && !resc_key && wait_key == 'b', "no game over the show; the last key waits"); keys = 4; }
        if (keys == 4 && free_ && t - at > 1 && race_on) { mx_state(t, "just after the show"); MX_CHECK(race_on == 2 && !resc.game, "the boat race starts after the show"); KEY('b'); keys = 5; at = t; }
        if ((keys == 5 && free_ && t - at > 1) || t > 700) { mx_state(t, "show over"); MX_CHECK(free_ && game_want == NO_GAME && keys == 5, "after the show: camera free, no game pace"); GO(1); }
        break;
    case 1:     /* G on; shoot the moon five times */
        if (!keys && free_) { KEY('g'); keys = 1; fire_t = t + 1; }
        if (keys && keys < 6 && t > fire_t && !aim_fire) { aim_x = moon_at[0]; aim_y = moon_at[1]; aim_fire = aim_hold = 1; fire_t = t + 1.3f; keys++; }
        if (keys == 6 && t > fire_t + 1) { mx_state(t, "moon shot five times"); MX_CHECK(aim_on, "G turned aiming on"); MX_CHECK(moon_gone > t - 4, "the fifth hit took the moon"); GO(2); }
        break;
    case 2:     /* R over the aiming game, then every other key while the rescue waits for Santa */
        if (!keys) { KEY('r'); keys = 1; }
        if (keys == 1 && t - at > .5f) { KEY('d'); KEY('b'); KEY('k'); KEY('g'); keys = 2; }
        if (keys == 2 && t - at > 1.5f) { mx_state(t, "R, then D B K G"); MX_CHECK(resc.game >= 1 && !aim_on && !race_on && !kat.st && !team.kick, "rescue alone: aiming off, nothing else started"); keys = 3; }
        if (keys == 3 && (resc.game == 2 || t - at > 40)) { mx_state(t, "saucer up"); MX_CHECK(resc.game == 2 && ndl_gone, "saucer up, Needle top gone"); KEY('r'); keys = 4; at = t; }
        if (keys == 4 && !resc.game) { mx_state(t, "R quit"); MX_CHECK(game_want == NO_GAME && !ndl_gone && !resc.out, "after the rescue: no pace, Needle whole, nobody on the roofs"); GO(3); }
        if (keys == 4 && t - at > 15) { mx_state(t, "R quit timed out"); MX_CHECK(0, "rescue ended after R"); GO(3); }
        break;
    case 3:     /* R and R again at once: quit while waiting */
        if (!keys && free_) { KEY('r'); keys = 1; }
        if (keys == 1 && resc.game == 1) { KEY('r'); keys = 2; at = t; }
        if (keys == 2 && t - at > .3f) { mx_state(t, "R R"); MX_CHECK(!resc.game && !resc.out && game_want == NO_GAME && !ndl_gone, "quit while waiting: nothing left over"); GO(4); }
        break;
    case 4:     /* the car race: G R K do nothing; B ends it; D again, M, D */
        if (!keys && free_) { KEY('d'); keys = 1; }
        if (keys == 1 && race_on && t - at > 2) { KEY('g'); KEY('r'); KEY('k'); keys = 2; at = t; }
        if (keys == 2 && t - at > 1) { mx_state(t, "D, then G R K"); MX_CHECK(race_on == 1 && !aim_on && !resc.game && !kat.st && !team.kick, "car race alone"); KEY('b'); keys = 3; at = t; }
        if (keys == 3 && t - at > .5f) { mx_state(t, "B"); MX_CHECK(!race_on && game_want == NO_GAME, "B ended the car race"); KEY('d'); keys = 4; at = t; }
        if (keys == 4 && race_on && t - at > 8) { mx_state(t, "D again, before M"); KEY('m'); keys = 5; at = t; }
        if (keys == 5 && t - at > 4) { mx_state(t, "M in the race"); MX_CHECK(race_on == 1, "M leaves the race running"); KEY('d'); keys = 6; at = t; }
        if (keys == 6 && t - at > 8) { mx_state(t, "D quit, 8 s on"); MX_CHECK(!race_on && game_want == NO_GAME && !resc_tune, "race over: no pace, title music back"); GO(5); }
        break;
    case 5:     /* K: every reindeer bolts, the sleigh comes down, Katmai starts; R D B G do nothing; K ends it */
        if (!keys && free_) { KEY('k'); keys = 1; }
        if (keys == 1 && team.crash == 1) { KEY('d'); KEY('r'); KEY('g'); mx_state(t, "coming down, D R G"); MX_CHECK(!race_on && !resc_key && !resc.game && !aim_on, "nothing starts while K's crash runs"); keys = 2; }
        if (keys == 2 && kat.st == 1) { KEY('r'); KEY('d'); KEY('b'); KEY('g'); keys = 3; at = t; }
        if (keys == 3 && t - at > 1) { mx_state(t, "Katmai, then R D B G"); MX_CHECK(kat.st == 1 && !resc.game && !race_on && !aim_on, "Katmai alone"); KEY('k'); keys = 4; at = t; }
        if (keys == 4 && t - at > .5f) { mx_state(t, "K quit"); MX_CHECK(!kat.st && game_want == NO_GAME && team.crash == 2, "Katmai over, sleigh still down"); GO(6); }
        if (keys < 4 && t - at > 60) { mx_state(t, "K timed out"); MX_CHECK(0, "K brought Katmai"); GO(6); }
        break;
    case 6:     /* sleigh down: the car race shows its own words, G shows the aiming words, then the rescue rebuilds it and is quit */
        if (!keys && free_) { KEY('d'); keys = 1; }
        if (keys == 1 && race_on && t - at > 3) { rt_shot = "MRACEDN.BMP"; keys = 10; at = t; }
        if (keys == 10 && t - at > .5f) { KEY('d'); keys = 2; at = t; }
        if (keys == 2 && t - at > 1) { KEY('g'); keys = 3; at = t; }
        if (keys == 3 && t - at > 2) { rt_shot = "MAIMDN.BMP"; keys = 11; at = t; }
        if (keys == 11 && t - at > .5f) { KEY('g'); keys = 4; at = t; }
        if (keys == 4 && t - at > 1) { KEY('r'); keys = 5; at = t; }
        if (keys == 5 && resc.game == 2) { mx_state(t, "R with the sleigh down"); MX_CHECK(resc.sleigh && !kat.st, "the wreck's rescue"); KEY('k'); keys = 6; at = t; }
        if (keys == 6 && t - at > 1) { MX_CHECK(!kat.st, "K does nothing in the rescue"); KEY('r'); keys = 7; at = t; }
        if (keys == 7 && !resc.game) { mx_state(t, "rescue quit"); MX_CHECK(team.crash == 2 && game_want == NO_GAME && !ndl_gone, "quit: sleigh still down, all back"); GO(7); }
        break;
    case 7:     /* the team back (as after 150 s); K, then R while the sleigh is coming down */
        if (!keys) { memset(&team, 0, sizeof team); keys = 1; at = t; }
        if (keys == 1 && free_ && t - at > 2) { KEY('k'); keys = 2; }
        if (keys == 2 && team.crash == 1) { KEY('b'); keys = 3; at = t; mx_state(t, "B while coming down"); }
        if (keys == 3 && (kat.st == 1 || t - at > 40)) { mx_state(t, "after"); MX_CHECK(kat.st == 1 && !race_on && !resc.game, "B ignored, Katmai began once down"); KEY('k'); keys = 4; at = t; }
        if (keys == 4 && !kat.st) { mx_state(t, "K quit"); MX_CHECK(game_want == NO_GAME, "no pace"); GO(8); }
        break;
    case 8:     /* the screen saver: it plays; a game key hands over; S ends it and its game */
        if (!keys && free_) { KEY('s'); keys = 1; at = t; }
        if (keys == 1 && sv_turn > 0 && sv_started && t - at > 3) { mx_state(t, "saver playing"); KEY('r'); keys = 2; at = t; }
        if (keys == 2 && t - at > 1.5f) { mx_state(t, "R in the saver"); MX_CHECK(!saver && !race_auto && !resc_auto && !kat_auto && resc.game && !race_on, "R: saver off, its game stopped, the player's rescue on"); KEY('r'); keys = 3; at = t; }
        if (keys == 3 && !resc.game && free_) { KEY('s'); keys = 4; at = t; }
        if (keys == 4 && sv_turn > 0 && sv_started && t - at > 3) { KEY('s'); keys = 5; at = t; mx_state(t, "S in the saver's game"); }
        if (keys == 5 && t - at > 8) { mx_state(t, "S ended the saver"); MX_CHECK(!saver && !race_on && !kat.st && !aim_on && (resc.game == 0 || resc.game == 3) && !race_auto && !resc_auto && !kat_auto, "saver and its game ended"); GO(9); }
        if (keys && keys < 5 && t - at > 200) { mx_state(t, "saver timed out"); MX_CHECK(0, "saver started a game"); GO(9); }
        break;
    default:
        if (t - at > 6) { mx_state(t, "end"); MX_CHECK(game_want == NO_GAME && !ndl_gone, "at the end: no pace, Needle whole");
                          if (mx_lg) { fprintf(mx_lg, "%d ok, %d FAIL\n", mx_ok, mx_fail); fclose(mx_lg); mx_lg = 0; } return 1; }
    }
    if (step && t - at > 150) { mx_state(t, "step timed out"); MX_CHECK(0, "step finished in time"); GO(step + 1); }
    return 0;
}
#endif
#ifdef TOUCH_TEST
/* Test build only: clicks on each thing that answers (titletouch.h), as soon as it is about; T*.BMP and TOUCH.LOG */
static int touch_n, touch_sx, touch_sy;
static int touch_test(float t, float off)
{
    static int c, shots; static float at = 9, clicked = -9; static char nm[16]; static FILE *lg;
    static const char *const what[12] = {"tree", "star", "moon", "sky", "needle", "water", "dome", "boat", "ferry", "plane", "santa", "santa2"};
    int x = -1, y = 0, k, dx;
    if (!lg) lg = fopen("TOUCH.LOG", "w");
    aim_hold = 1;
    if (pan_y || t < at) return 0;
    if (clicked > 0) {
        if (shots < 3 && t > clicked + .25f + shots * .4f) { sprintf(nm, "T%02d%d.BMP", c, shots++); rt_shot = nm; }
        if (shots == 3) { clicked = -9; at = t + 2; c++; }
        return 0;
    }
    if (c > 11) { fclose(lg); return 1; }
    if (c == 0 && touch_n) { x = bulbx[touch_n / 2]; y = bulby[touch_n / 2]; }
    if (c == 1) { x = touch_sx; y = touch_sy; }
    if (c == 2) { show_tree = 0; if (moon_at[0] > 10 && moon_at[0] < TW - 10) { x = moon_at[0]; y = moon_at[1]; } }
    if (c == 3) { x = 300; y = 40; }
    if (c == 4) { needle_top(off, &dx, &k); if (dx > 20 && dx < TW - 20) { x = dx; y = k + 20; } }
    if (c == 5) { x = 200; y = SEA_Y + 26; }
    if (c == 6) for (k = 0; k < 4; k++) { dx = front_x(lm[1]->x + (first_round(off) + k) * LOOPW, off); if (dx > 0 && dx < TW - 110) { x = dx + 50; y = CITY_Y - 15; } }
    if (c == 7 && boat_bx[1] > 10 && boat_bx[1] < TW - 40) { x = boat_bx[1] + 8; y = boat_by[1]; }
    if (c == 8 && ferry_at[0] > 0 && ferry_at[0] < TW - 140) { x = ferry_at[0] + 60; y = ferry_at[1]; }
    if (c == 9 && plane_at[0] > 60) { x = plane_at[0]; y = plane_at[1]; }
    if (c > 9 && santa_at[0] > 80 && santa_at[0] < TW - 80) { x = santa_at[0]; y = santa_at[1]; }
    if (x >= 0) { aim_x = x; aim_y = y; touch.click = 1; clicked = t; shots = 0; fprintf(lg, "%.1f %s at %d,%d\n", t, what[c], x, y); fflush(lg); }
    return 0;
}
#endif
#ifdef HUNT_TEST
/* Test build only: Katmai's whole game, flown by the autopilot, from awkward beginnings: late in the evening (the town has
   gone round many times), the moon set, the empty lot in view, left half way and taken up again.  HUNT.LOG, H*.BMP. */
static int hunt_test(float t)
{
    static const float from[6] = {90, 5000, 9300, 27500, 700, 60000};
    static int c = -1, n, quits, was, won = -1, st = -1; static float at, shot = 5, seen_t[NDEER + 1], worst;
    static FILE *lg; static char nm[16];
    int g, x, y, h, i;
    if (!lg) lg = fopen("HUNT.LOG", "w");
    if (t > shot) { sprintf(nm, "H%03d.BMP", n++); rt_shot = nm; shot = t + 5; }
    if (pan_y || camera.phase) return 0;
    if (was == 0) {                             /* set the scene, and K */
        if (++c > 5) { fprintf(lg, "done\n"); fclose(lg); return 1; }
        fly_z = from[c]; camera.speed = 26; camera.lost = c == 5 ? 380 : 0; camera.cut = -1;
        if (c == 4) { camera.back = 20; camera.cut = lot_split((int)fly_z + 260); }      /* the lot stands in the picture */
        kat_auto = 1; title_key('k', t); was = 1; at = t; quits = 0; worst = 0; won = st = -1; for (g = 0; g <= NDEER; g++) seen_t[g] = t;
        fprintf(lg, "%.1f case %d: off %.0f moon_x %d cut %.0f lost %.0f\n", t, c, fly_z, moon_x(fly_z), camera.cut, camera.lost); fflush(lg);
        return 0;
    }
    if (kat.st != st || kat.won != won) {
        st = kat.st; won = kat.won;
        fprintf(lg, "  %.1f st %d won %d docked %d carried %d off %.0f:", t - at, st, won, kat.docked, kat.carried, fly_z);
        for (g = 1; g <= NDEER; g++) { int v = deer_at(g, fly_z, &x, &y, &h); fprintf(lg, " %s%d%s%d,%d/%d", deer_where[team.spot[g]], team.st[g], v ? "+" : "-", v ? x : 0, v ? y : 0, deer_dir(g, fly_z)); }
        for (i = 0; i < NITEM; i++) fprintf(lg, " i%d", kat.it[i].st);
        fprintf(lg, "\n"); fflush(lg);
    }
    if (kat.st == 2) for (g = 1; g <= NDEER; g++) {
        int v = team.st[g] != 2 || deer_at(g, fly_z, &x, &y, &h);
        if (team.st[g] == 2 && v && (y - 6 > SEA_Y + 34 || y < 20)) fprintf(lg, "  BAD out of reach %d at %d,%d\n", g, x, y);
        if (v || t - seen_t[g] > 1e4) seen_t[g] = t; else if (t - seen_t[g] > worst) worst = t - seen_t[g];
    } else for (g = 0; g <= NDEER; g++) seen_t[g] = t;
    if (c == 1 && quits == 0 && kat.st == 1 && kat.carried > 1) { title_key('k', t); quits = 1; fprintf(lg, "  quit carrying %d\n", kat.carried); }
    if (c == 1 && quits == 2 && kat.st == 2 && kat.won >= 3) { title_key('k', t); quits = 3; fprintf(lg, "  quit with %d won\n", kat.won); }
    if ((quits == 1 || quits == 3) && !kat.st && !kat.key) { title_key('k', t); quits++; }
    if (kat.st == 0 && !team.crash && !team.kick && t - at > 10 && !(quits & 1)) { fprintf(lg, "  SAVED in %.0f s, longest out of sight %.1f s\n", t - at, worst); fflush(lg); was = 0; }
    else if (t - at > 180) { fprintf(lg, "  STUCK st %d won %d crash %d kick %d\n", kat.st, kat.won, team.crash, team.kick); fflush(lg); memset(&team, 0, sizeof team); kat.st = 0; game_want = NO_GAME; was = 0; }
    return 0;
}
#endif
#ifdef SAVER_TEST
/* Test build only: the screen saver from the start, playing the games by turns; S*.BMP every 5 s and SAVER.LOG */
static int saver_test(float t)
{
    static int n, turn = -2, opened; static FILE *lg; static float next_shot = 6;
    static char nm[16];
    if (!opened) { lg = fopen("SAVER.LOG", "w"); opened = 1; }
    if (t > 3 && !saver) saver = 1;
    if (t > next_shot) { sprintf(nm, "S%03d.BMP", n++); rt_shot = nm; next_shot = t + 5; }
    if (sv_turn != turn && lg) {
        fprintf(lg, "%.1f s: turn %d (game %d) race %d heat %d resc %d/%d lvl %d kat %d won %d crash %d tune %s\n", t, sv_turn, sv_game, race_on, race.heat, resc.game, resc.sleigh, resc.level, kat.st, kat.won, team.crash, music_song_title());
        turn = sv_turn; fflush(lg);
    }
    if (t > 640 && lg) { fclose(lg); lg = 0; return 1; }
    return 0;
}
#endif
#ifdef RACE_TEST
/* Test build only: the car race on the computer's wheel, with pictures each second and a half and at every step of
   the shortcut (V*.BMP), and RACE.LOG. */
static int aim_hits, title_key(int k, double t);
static int race_test(float t)
{
    static int via = -1, n, heat = -1; static FILE *lg; static float next_shot = 6, at = 4;
    static char nm[16];
    static int opened;
    if (!opened) { lg = fopen("RACE.LOG", "w"); opened = 1; }
    race_auto = 1;
    if (!race_on && t > at && heat < 0) { race_key = RACE_TEST > 1 ? 2 : 1; at = t + 2; }        /* -DRACE_TEST=2: the boats, all three heats */
#if RACE_TEST > 1
    { static const char *was; if (race.said != was && lg) { was = race.said; fprintf(lg, "%.1f s: heat %d pos %.0f z %.0f finale %d said %s\n", t, race.heat, race.pos, race.z, race.finale, was ? was : "-"); fflush(lg); }
      if (race.finale && race.pos > FERRY_AT - 200 && race.pos < FERRY_AT + 200 && t > next_shot - 1.1f) next_shot = t; }
#endif
#ifdef BEST_TEST
    {   /* after the race: the aiming game on its own key with 1, 17 and 9 hits, then the race again to see the best shown, and quit */
        static int s; static float st;
        if (!race_on && heat >= 0 && t > st) {
            st = t + 1; if (s < 6) { if (s & 1) aim_hits = s == 1 ? 1 : s == 3 ? 17 : 9; title_key('g', t); }
            if (s == 2 || s == 4 || s == 7) { sprintf(nm, "V%03d.BMP", n++); rt_shot = nm; }
            if (s == 8) { race_key = 1; heat = -1; at = 1e9; } if (s > 8) return 1; s++;
        }
        if (race_on && s > 8 && race.st == 2 && t - race.t0 > 5) { race_key = 1; heat = 9; }
        if (!race_on) return 0;
    }
#endif
    if (!race_on) return heat >= 0 && t > at + 4;
    if (t > next_shot || race.via != via) {
        sprintf(nm, "V%03d.BMP", n++); rt_shot = nm; next_shot = t + 1.5f;
        if (lg) fprintf(lg, "%.1f s: heat %d via %d lane %d pos %.0f/%.0f v %.0f y %.0f world %.0f tune %s\n", t, race.heat, race.via, race.lane, race.pos, race.len, race.v, race.y, race_world(race.pos), music_song_title());
        via = race.via; if (lg) fflush(lg);
    }
    if (race.heat != heat && lg) { heat = race.heat; fprintf(lg, "%.1f s: heat %d starts\n", t, heat); }
#ifndef BEST_TEST
    if (race.heat >= (RACE_TEST > 1 ? 2 : 1) && race.st == 3 && lg) { race_key = 1; at = t; fclose(lg); lg = 0; return 0; }
#endif
    return 0;
}
#endif
#ifdef RESC_TEST
/* Test build only: the rescue twice, flown by the autopilot.  First with the team flying (the elves jump from the
   sleigh), then after every reindeer is scared off (the elves and the pieces come down and the sleigh is built at
   the pier).  A picture every three seconds and at each event, R*.BMP, and RESC.LOG. */
static int resc_test(float t)
{
    static int step, n, was_out, was_layer = -1, was_crew, was_built; static FILE *lg; static float at, next_shot = 4;
    static char nm[16];
    if (!lg) lg = fopen("RESC.LOG", "w");
    resc_auto = 1;
    if (t > next_shot) { sprintf(nm, "R%03d.BMP", n++); rt_shot = nm; next_shot = t + 3; }
    if (resc.out != was_out || resc.layer != was_layer || resc.crew != was_crew || resc.built != was_built) {
        fprintf(lg, "%.1f s: game %d sleigh %d out %d layer %d level %d crew %d built %x saved %d saucer %.0f,%.0f dock %d crash %d\n",
                t, resc.game, resc.sleigh, resc.out, resc.layer, resc.level, resc.crew, resc.built, resc.saved, resc.x, resc.y, resc_dock(fly_z), team.crash);
        was_out = resc.out; was_layer = resc.layer; was_crew = resc.crew; was_built = resc.built; fflush(lg);
    }
    if ((step == 0 && t > 4) || (step == 1 && !resc.game && t - at > 2)) { resc_key = 1; step = 1; at = t; fprintf(lg, "%.1f s: R, team flying\n", t); }
    if (step == 1 && resc.game == 2 && t - resc.start_t > 40) { resc_key = 1; step = 2; at = t; fprintf(lg, "%.1f s: R again, quit\n", t); }
    if (step == 2 && !resc.game && t - at > 2 && !pan_y && !camera.phase) { team.kick = 1; resc.need = 1; step = 3; fprintf(lg, "%.1f s: every reindeer scared off\n", t); }
    if (step == 3 && team.kick == 2) team.kick = 0;           /* not Katmai's game, this time */
    if (step == 4 && !resc.game && t - at > 2) step = 3;
    if (step == 3 && team.crash == 2) { resc_key = 1; step = 4; at = t; fprintf(lg, "%.1f s: sleigh down, R\n", t); }
    if (step == 4 && resc.game == 3) { step = 5; at = t; fprintf(lg, "%.1f s: over, won %d\n", t, resc.won); next_shot = t + 1; }
    if (step == 5 && !resc.game) { fprintf(lg, "%.1f s: done, team crash %d, deer st %d %d\n", t, team.crash, team.st[1], team.st[6]); step = 6; at = t; }
    if (step == 6 && t - at > 6) return 1;
    if (t > 420) { fprintf(lg, "timed out at step %d\n", step); fclose(lg); return 1; }
    return 0;
}
#endif
static int aim_hits;static float aim_said=-9,moon_hit=-9;static const char *aim_what="";
static int song_key = 0;                /* M was pressed: the other title song, please */
static int game_left;           /* a game being left by its own key, not by coming to its end */
static double game_t = -9, saver_t = -9;     /* when a game was last on; when the screen saver came on */
static int wait_key;            /* a game's key pressed while the camera is away: it starts when the camera is back */
static int __attribute__((noinline, optimize("Os"))) title_key(int k, double t)
{   /* what a key does on the scene; 1: go in */
        if(saver&&k&&strchr("gGrRdDbBkK",k)){           /* a game's key: the player takes over from the screen saver, whose game ends now */
            saver=0;sv_stop();sv_turn=-1;game_t=-9;
            if(resc.game||kat.st){wait_key=k|32;return 0;}      /* and the player's begins once it has */
        }
        if((resc.game&&(k|32)=='r')||(race_on&&((k|32)=='b'||(race_on==1&&(k|32)=='d')))||(kat.st&&(k|32)=='k'))game_left=1;
        if(!saver&&t-game_t<1&&!race_on&&!resc.game&&!kat.st&&k&&strchr("wasdWASD",k))return 0;     /* a steering key still held as the game ended */
        if((camera.phase||pan_y)&&k&&strchr("gGrRdDbBkK",k)&&!aim_on){k|=32;wait_key=wait_key==k?0:k;return 0;}   /* the camera is busy: it says so, and the game starts after (again: no, it does not) */
        if(!saver&&race_on&&k&&strchr(race_on==2?"wasdxWASDX":"wasWAS",k))return 0;       /* these steer; they are not the scene's switches now */
        if(!saver&&kat.st&&k&&strchr("wasdWASD",k))return 0;
        if(k=='n'||k=='N'){snow_on=!snow_on;snow_hand=1;return 0;}        /* it only draws: in any game too */
        if(k=='t'||k=='T')show_text=!show_text;
        else if(k=='f'||k=='F'){fire_key+=show_fire;man_t=t;}
        else if(k=='c'||k=='C')show_tree=!show_tree;
        else if(!saver&&resc.game&&k&&strchr("wasdWASD",k));      /* in the rescue W A S D fly the saucer, nothing else */
        else if(resc.game&&(k=='e'||k=='E'||k==9))resc_layer_key=1;   /* the saucer behind the towers, or in front */
        else if(k=='a'||k=='A')show_aurora=!show_aurora;
        else if(k=='x'||k=='X'){if(!aim_on)show_fire=!show_fire;}
        else if(k=='o'||k=='O')opts=!opts;
        else if(k=='g'||k=='G'){if(!resc.game&&!race_on&&!kat.st&&!team.kick){if(aim_on)best_offer(BEST_AIM,aim_hits,0,(float)t);aim_on=!aim_on;aim_hits=0;if(aim_on)show_fire=1;}}     /* not over another game, nor K's crash */
        else if(k=='r'||k=='R'){if(!race_on&&!kat.st&&!team.kick)resc_key=1;}
        else if(k=='d'||k=='D'||k=='b'||k=='B'){if(!resc.game&&!kat.st&&!team.kick)race_key=(k|32)=='d'?1:2;}
        else if(k=='k'||k=='K')kat.key=1;
        else if(k==' '&&aim_on)aim_fire=1;
        else if(k=='s'||k=='S'){saver=!saver;show_text=1;}
        else if(k=='m'||k=='M')song_key=1;
        else if(k==13&&race_menu())race_go=1;
        else if(k==13&&race_on==2&&race.st==1&&!race.heat);      /* the Enter that chose the boat, again */
        else if(k==13)return 1;
        return 0;
}
static int __attribute__((noinline, optimize("Os"))) skipped(double t)
{
    /* In the browser you have to click the canvas to start js-dos and give it focus, and that
       very click was still registered as "pressed" when the title came up -- so the intro was
       dismissed before a single frame of it was seen, and the whole title screen was invisible
       on the web.  Two guards: nothing counts for the first moment, and the button has to be
       seen up before a press counts, so a click that was already down cannot skip anything. */
    static int armed = 0;
    static double idle = 0;             /* left alone for a minute and a half it becomes a screen saver by itself; a key or the mouse ends that */
    static int mx, my;
#ifdef __wasm__
    {   /* the web page shows the touch controls this moment needs (web/web_plat.c) */
        extern void web_set_ui(int);
        web_set_ui(0x100 | (resc.game ? 2 : 0) | (race_on ? 4 : 0) | (race_on == 2 ? 0x400 : 0) | (kat.st ? 8 : 0) | (aim_on ? 16 : 0)
                   | (race_on && race_menu() ? 32 : 0) | (team.crash == 2 && !kat.st ? 64 : 0) | (saver ? 128 : 0)
                   | (wait_key ? wait_key << 16 : 0));      /* a game key waiting for the camera: the page lights its button */
    }
#endif
    if (t < 1.2) { if (kbhit()) getch(); mouse_poll(); idle = t; mx = mouse.x; my = mouse.y; return 0; }
    { static unsigned at_idle; unsigned l = music_title_loops();      /* a whole song gone by untouched */
      if (t - idle < .1) at_idle = l;
      if (!saver && t - idle > 60 && (l - at_idle >= 2 || t - idle > 300)) saver = 2; }
    if (title_saver_only) {             /* as a Windows screen saver is: the first key, click or real move of the mouse ends it */
        if (kbhit()) { getch(); return 1; }
        mouse_poll();
        return mouse.pressed || abs(mouse.x - mx) + abs(mouse.y - my) > 12;
    }
    { static int was; if (saver && !was) saver_t = t; was = saver; }
    if (race_on || resc.game || kat.st) game_t = t;
    else if (game_left) { game_left = 0; game_t = -9; }      /* nobody is holding a steering key: the next key counts at once */
    while (kbhit()) {                       /* every key that has come in: at one a frame a held key put the others seconds behind */
        int k = getch(), ext = !k || k == 0xE0;
        idle = t; text_gone = 1;
        if (ext) getch();                        /* an arrow or a function key: its second half is not a letter */
        if (saver && k != 13 && !(k && strchr("mMgGrRdDbBkK", k))) {       /* any key ends the screen saver, and does nothing else; M is the next song, a game's key that game, Enter goes in */
            if (t - saver_t > .8) { saver = 0; show_text = 1; }
            continue;
        }
        if (!ext && title_key(k, t)) return 1;
    }
    mouse_poll();
#ifdef __wasm__
    {   /* on a phone a tap is the move and the press at once: a tap on the hidden grid only shows it, a second one acts */
        int shown = !saver && (t - ic_seen <= 4 || opts);
#endif
    if (mouse.pressed || mouse.x != mx || mouse.y != my) {
        static int sx, sy;
        idle = t; mx = mouse.x; my = mouse.y; text_gone = 1; ic_seen = (float)t;
        if (saver) {                        /* so does the mouse, once it has really moved */
            if (t - saver_t < 1.2) { sx = mx; sy = my; }
            else if (mouse.pressed || abs(mx - sx) + abs(my - sy) > 8) { saver = 0; show_text = 1; armed = 0; }
        }
    }
    ic_hover = saver || (t - ic_seen > 4 && !opts) ? -1 : ic_at(mouse.x / 2, mouse.y / 2);
#ifdef __wasm__
        if (!shown && ic_hover >= 0 && mouse.pressed) armed = 0;
    }
#endif
    if (ic_hover >= 0 && mouse.pressed && armed) { armed = 0; return title_key(ic_key[ic_hover], t); }    /* a click on an icon is its key */
    if (ask_box[2] && mouse.pressed && armed && mouse.x / 2 >= ask_box[0] && mouse.x / 2 < ask_box[2] && mouse.y / 2 >= ask_box[1] && mouse.y / 2 < ask_box[3]) { armed = 0; ask_box[2] = 0; return title_key('k', t); }
    if (!aim_hold) {
        static double was; static float kx = TW / 2, ky = TH / 3;
        if (mouse_present()) { aim_x = mouse.x / 2; aim_y = mouse.y / 2; }
        else {                              /* no mouse: the arrows move the sight */
            float d = (float)(t - was) * 170; if (d > 20) d = 20;
            kx += (KEYD(SC_RIGHT) - KEYD(SC_LEFT)) * d; ky += (KEYD(SC_DOWN) - KEYD(SC_UP)) * d;
            kx = kx < 4 ? 4 : kx > TW - 4 ? TW - 4 : kx; ky = ky < 4 ? 4 : ky > TH - 4 ? TH - 4 : ky;
            aim_x = (int)kx; aim_y = (int)ky;
        }
        was = t;
    }
    if (resc.game || race_on || kat.st) { idle = t; if (!mouse.pressed) armed = 1; return 0; }      /* in the rescue only Enter goes in */
    if (!mouse.pressed) { armed = 1; return 0; }
    if (armed) gift_click = 1, touch.click = !aim_on;                  /* a present on its way down can be caught */
    if (aim_on) { if (armed) aim_fire = 1; armed = 0; return 0; }     /* in the aiming game a click is a rocket, and only Enter goes in */
    armed = 0; return 0;        /* only Enter goes in: the moon and Santa are marks now, not doors */
}

/* The tune that is not the module: the MIDI on the chip, or the carol on the little
   synthesiser where there is no chip.  Returns 1 when it is the chip that plays. */
/* The fireworks have a tune of their own: a fanfare in eleven bars, twenty seconds to the last note. */
static const char S_LEAD[] =
    "C5 .. G4 C5 E5 -- G5 -- A5 -- G5 E5 F5 -- -- .. D5 .. A4 D5 f5 -- A5 -- B5 -- A5 f5 G5 -- -- .. "
    "C6 -- B5 G5 A5 -- E5 -- F5 G5 A5 C6 B5 -- G5 -- E6 -- D6 C6 D6 -- B5 -- C6 -- A5 F5 a5 -- D6 -- "
    "C6 E5 G5 C6 E6 C6 G5 E5 F5 A5 C6 F6 D6 B5 G5 B5 C6 -- -- -- C6 -- -- --",
    S_HARM[] =
    "E4 .. .. E4 C5 -- E5 -- F5 -- E5 C5 A4 -- -- .. f4 .. .. f4 D5 -- f5 -- G5 -- f5 D5 B4 -- -- .. "
    "E5 -- D5 B4 C5 -- C5 -- A4 C5 F5 A5 G5 -- D5 -- G5 -- G5 E5 G5 -- G5 -- A5 -- F5 C5 F5 -- a5 -- "
    "E5 G4 C5 E5 G5 E5 C5 G4 A4 C5 F5 A5 G5 D5 B4 D5 E5 -- -- -- E5 -- -- --",
    S_BASS[] =
    "C3 .. C3 C3 G2 .. C3 .. F2 .. F2 F2 C3 .. F2 .. D3 .. D3 D3 A2 .. D3 .. G2 .. G2 G2 D3 .. G2 .. "
    "A2 .. A2 A2 E3 .. A2 .. F2 .. F2 F2 G2 .. G2 .. C3 .. C3 C3 G2 .. G2 .. F2 .. F2 F2 a2 .. a2 .. "
    "C3 .. C3 C3 C3 .. C3 .. F2 .. F2 F2 G2 .. G2 G2 C3 -- -- -- C2 -- -- --";

static int __attribute__((noinline, optimize("Os"))) chip_tune_start(void)
{
    if (fm_ready() && dat_find("fm_title") != NULL) { fm_select("fm_title"); return 1; }
    gmus_play(T_LEAD, T_HARM, T_BASS, T_DRUM, BPM, 0);
    return 0;
}

int title_saver_only;
int title_half = 1;             /* /nohalf on the command line turns it off, for a card or a monitor that will not have it */

/* With no sound card the module never moves on, and the show at the end of its round would never come: not taken then */
static double title_module(void) { return sb_present() ? music_title_start() : 0; }

void title_run(int shots)
{
    double t0, t, tshot = 0, fade0 = -1, tprev = 0, song0 = 0;      /* song0: when this song began */
    double tune_secs = 237.55, use_mod = 0;
    int shot = 0, i, running = 1, handed = 0, was_mute, use_fm, changed = 0;
    Rect full = {0, 0, SCR_W, SCR_H};
    unsigned char *half;
    int half_p = TW;

    camera_reset();fly_z=0;
    build_palette();
    build_tree();
    build_sky();
    for (i = 0; i < 11; i++) bulb_rate[i] = 1 / (4.5f + i * .47f);
    for (i = 0; i < 1024; i++) sintab[i] = (short)(sinf(i * 6.2831853f / 1024) * 1024);
    mask_text(msk, 128, 128, 16, "MERRY CHRISTMAS");
    ta_zoom2(msk2, 256, msk, 128, 16);                  /* 256x32 of chunky 2x pixels */
    build_city();
    build_mountains();
    build_aurora();
    build_sleigh();
    mask_text(mskb, 64, 64, 16, "2026");                /* the year, doubled twice over */
    ta_zoom2(mskb2, 128, mskb, 64, 16);
    ta_zoom2(mskb3, 256, mskb2, 128, 32);               /* 256x64, the glyphs 4x */
    dilate(msk2o, msk2, 256, 32);                       /* a black edge round both */
    dilate(mskb3o, mskb3, 256, 64);
    words_make(&w_merry, msk2, msk2o, 32);
    words_make(&w_year, mskb3, mskb3o, 64);

    memset(fb, 0, sizeof fb);
    memset(back, 0, (size_t)SCR_W * SCR_H);
    send_palette(0, 0, 1);
    vid_present(&full);
    half = shots || !title_half ? NULL : vid_half(&half_p);    /* the card doubles the picture, if it knows how */
    send_palette(0, 0, 1);
    /* (both screens are black already) */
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
        use_mod = turn ? title_module() : 0;   /* 0 when the module is not on this disk */
        cfg.lasttune = use_mod ? 1 : 0;
        cfg_save();
    }
    tune_secs = tune_seconds("fm_title");
    use_fm = use_mod ? 0 : chip_tune_start();
    wait_key=camera_hold=0;
    song_key=fire_key=saver=text_gone=opts=aim_on=aim_fire=resc_key=race_key=race_on=0;memset(&team,0,sizeof team);memset(&kat,0,sizeof kat);moon_dmg=0;moon_gone=-99;touch_moon=touch_tree=touch_star=touch_ferry=touch_plane=0;memset(&touch,0,sizeof touch);memset(&resc,0,sizeof resc);game_want=NO_GAME;ndl_gone=0;saver=title_saver_only;show_text=show_tree=show_aurora=show_fire=1;
    for (i = 0; i < 4; i++) sb_update();
#ifdef BOOT_TEST
    { extern void boot_mark(const char *); boot_mark("the opening scene made ready"); }
#endif
    now_reset();
    t0 = now_seconds();
    day_is=0;day_party=-9;day_next=day_rocket=0;snow_deep=0;
    best_new=best_game=-1;kat_spoilt=0;
    note_watch(1);mod_note_hook=note_emit;mod_drum_hook=note_drum;mid_note_hook=note_live;man_t=-99;

    { unsigned last_loop=0; int fm_round=0,show=0,next=0;double loop_seen=-1;
      float tree_on=1,aur_on=1,lvl=1;int disk=0,fired=0;     /* disk: the tapes' tunes are on, between two rounds of the title songs */
    while (running) {
        float bright = 1, ang, formed, plasma_in, star_in, title_in;
        int ox, oy, np = 0, nb = 0, nbulb = 0, starx = -1, stary = -1;
        static int slow, far_turn; int redo;
        double dt;

        t = now_seconds() - t0;
        dt = t - tprev;
PT(0)
                if (dt < 0 || dt > 0.25) dt = 0.016;        /* a hitch must not jump the flight */
        {   /* A machine that cannot keep thirty frames a second gets the cheap tricks below: the far
               picture every other frame, and half the fir's needles turned each frame. */
            static float pace = 0.02f;
            pace += ((float)dt - pace) * 0.05f;
            if (pace > 0.030f) slow = 1; else if (pace < 0.022f) slow = 0;
#ifdef TSLOW
            slow = 1;
#endif
            far_turn ^= 1;
            redo = !slow || camera.phase || camera.zoom > 1.001f || far_turn;
        }
        tprev = t;
        if (fade0 < 0 && !shots && skipped(t)) fade0 = t;         /* pressed: fade down and go in */
        if(wait_key && !camera.phase && !pan_y && !resc.game && !kat.st){int k=wait_key;wait_key=0;if(!saver)title_key(k,t);}
        camera_hold=aim_on || team.kick || team.crash==1 || kat.st || (team.crash==2 && team.crashed_t<20);     /* no closing show over these */
        while(fire_key>0){fireworks_add(1);fire_key--;}
        if(!show_fire){launch_left=0;for(i=0;i<NFW;i++)if(fireworks[i].rocket)fireworks[i].life=0;}
        {   /* what the keys turn on and off comes and goes gently */
            float d=(float)dt;
            tree_on=CLAMP01(tree_on+(show_tree&&!saver&&!resc.game&&!race_on&&!kat.st&&!aim_on?d:-d));
            aur_on=CLAMP01(aur_on+(show_aurora?d:-d)*.6f);
            {   /* The big letters are the title: there for twenty seconds, gone at the first touch, gone for
                   good once the fireworks have been.  After that the picture is left clean. */
                float tl=saver||text_gone||fired||(float)(t-camera.restart)-3.5f*BAR>30?0:1;
                lvl+=tl<lvl-d?-d:tl>lvl+d?d:tl-lvl;
            }
        }
        if (camera.phase == 2 && !show) {               /* the song stands aside for the fireworks ... */
            show = 1; fired = 1;
            if (use_fm) fm_service(0, 0, 1.0);
            gmus_play(S_LEAD, S_HARM, S_BASS, "k.hsk.hskkhsk.ss", 132, 0);
        }
        if (show && camera.phase != 2) {                /* ... and begins again as the camera goes up to the stars */
            show = 0; gmus_stop(); fw_gain = 0.12f;    /* the bangs are loud only the first time */
            if (saver || fired) next = 1;
            else if (use_mod) music_title_start();
            else if (use_fm) chip_tune_start();
            last_loop = 0; fm_round = 0; song0 = t;
        }
        if (song_key && !show && (saver || fired || disk)) { song_key = 0; next = 1; }       /* [M] there: on to the next tunes of the disk */
        if (saver) resc_tune = 0;       /* the saver's games keep the saver's own round of music */
        if (resc_tune == 1 || (resc_tune == 2 && (resc.game || race_on || kat.st) && disk > 0 && music_ended())) {       /* the rescue has its own music, round and round */
            resc_tune = 2; next = 0;
            if (use_mod) music_title_stop();
            if (use_fm) fm_service(0, 0, 1.0);
            gmus_stop();
            disk = music_game(race_on ? race_music() : kat.st == 1 ? 4 : kat.st ? 3 : 0) ? 1 : -1;
        } else if (resc_tune == 2 && !resc.game && !race_on && !kat.st) { resc_tune = 0; if (disk > 0) disk = -1; }      /* over: back to the title's song */
        if (next) {                     /* the screen saver's round: a title song, its fireworks, three tunes off the disk, the other title song */
            next = 0;
            if (use_mod) music_title_stop();
            if (use_fm) fm_service(0, 0, 1.0);
            gmus_stop();
            disk = music_shuffle(light_rand()); camera.plan = 0;
            if (!disk || !sb_present()) disk = -1;
        }
        if (disk && (disk < 0 || music_ended())) {
            disk = 0; music_load(-1); music_fm_service();
            use_mod = use_mod ? 0 : title_module();
            use_fm = use_mod ? 0 : chip_tune_start();
            last_loop = 0; fm_round = 0; handed = 0; song0 = t;
        }
        if (song_key && !show) {         /* CHANGE SONG [M]: from its beginning, with the picture left alone */
            song_key = 0;
            if (use_mod) {
                music_title_stop();
                use_mod = 0; use_fm = chip_tune_start(); changed = 1;
            } else if ((use_mod = title_module()) != 0) {
                if (use_fm) fm_service(0, 0, 1.0);
                gmus_stop();
                use_fm = 0; changed = 1;
            }                            /* no module on this disk: the song that is playing goes on */
            if (changed) { note_watch(1);camera.plan=0;last_loop=0;fm_round=0;handed = 0; song0 = t; cfg.lasttune = use_mod ? 1 : 0; }
        }
#ifdef TPERF
        if (t > TPERF && fade0 < 0) fade0 = t;
#endif
        if (((shots==1 && t > TEND+3.0) || (shots>1 && loop_seen>=0 && t-loop_seen>40)) && fade0 < 0) fade0 = t;     /* the photo run does not wait */
        if (fade0 >= 0 && t - fade0 > 0.8) break;
        if(use_mod && !show && !disk) {unsigned loops=music_title_loops();if(loops!=last_loop){camera.due=camera.phase || camera.plan;last_loop=loops;next=(saver || fired) && !camera.due;if(loop_seen<0)loop_seen=t;}}
        if(use_fm && !show && !disk && tune_secs>0) {int round=(int)((t-song0)/tune_secs);if(round>fm_round){camera.due=camera.phase || camera.plan;fm_round=round;next=(saver || fired) && !camera.due;if(loop_seen<0)loop_seen=t;}}
        if (show) fireworks_show((float)t-camera.start);
        else if (disk) music_fm_service();      /* a MIDI file from the folder plays on the MIDI device */
        else if (use_fm) fm_service(1, fmod(t - song0, tune_secs), 1.0);   /* once, to keep position honest */
        /* The module loops itself inside music_render and wants no clock from us -- but it
           must also be said out loud that nothing else may be started.  Without this the
           branch below fell through on the module's turn, because use_fm is false then, and
           loaded a random tape about 35 seconds in; that tape's first module took the one
           module player away from the title and the tune changed mid-screen. */
        else if (use_mod) ;
        else if (t - song0 > TEND && !handed) { handed = 1; gmus_stop(); title_music_next(); }
        else if (handed && music_ended()) title_music_next();

        /* ---- where we are in the piece ---- */
        {
            float q = CLAMP01((float)((t-camera.restart - PAN_T0) / (PAN_T1 - PAN_T0)));
            pan_y = (int)((1 - q * q * q * (q * (q * 6 - 15) + 10)) * PAN_H + 0.5f);       /* leaves gently, arrives gently */
        }
        {
            int active=launch_left,j;for(j=0;j<NFW;j++)if(fireworks[j].life>0)active++;
            float remain=disk?999:use_mod?(float)music_title_remaining():(float)(tune_secs-fmod(t-song0,tune_secs));
            camera_step((float)t,(float)dt,remain,&fly_z,active);
        }
        formed    = (float)((t-camera.restart - 4.0 * BAR) / (4.0 * BAR));         /* the fir gathers */
        plasma_in = (float)((t-camera.restart - 8.0 * BAR) / (2.0 * BAR));         /* the colour floods in */
        star_in   = (float)((t-camera.restart - 12.0 * BAR) / (1.0 * BAR));        /* the star catches */
        title_in  = (float)((t-camera.restart - 2.0 * BAR) / (1.5 * BAR));         /* the letters rise, early: the greeting comes first */
        formed = CLAMP01(formed);
        plasma_in = CLAMP01(plasma_in);
        star_in = CLAMP01(star_in);
        title_in = CLAMP01(title_in);
        title_in*=1-camera.hush;star_in*=(1-camera.hush)*tree_on;            /* they sink away before the fireworks */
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
PT(1)
                if (redo) {
            float ph = (float)t * 0.42f;
            int x, y;
            /* Half the columns each frame, even then odd.  The curtains move less than half a
               column in that time, so the eye cannot tell, and the dearest thing on the screen
               costs half as much. */
            static unsigned char skyb[TW * AUR_H];
            static int odd = 0;
            odd ^= 1;
            /* Where each wave stands at the left edge and how far it turns from one column to the next,
               as 32-bit circles that wrap by themselves.  It was three or four sinf() for each of five
               curtains in each column, and a Pentium takes a hundred clocks over every one. */
            static const float f[5] = {0.47f, 0.79f, 1.21f, 1.7f, 2.4f};
            static const float g[5] = {4.1f, 6.7f, 3.3f, 9.1f, 5.9f};
            static const float sp[5] = {0.31f, -0.23f, 0.17f, -0.37f, 0.11f};
            static const short b0[5] = {126, 104, 138, 92, 118};
            static unsigned char top[TW], end[TW];      /* what each column holds now, to be wiped */
            unsigned env[5], envs[5], ray[5], rays[5], edge, edges;
            int c, vis[5], mx = moon_x(fly_z);
            unsigned sw[5], sws[5], lean[5];
            /* Each curtain keeps its own time: on for about a quarter of it, so one or two hang there as a
               rule and now and then none.  And each has a slow swell running along it at its own pace,
               so that no two folds of it brighten, shimmer or sway together. */
            for (c = 0; c < 5; c++) {
                float q = (float)t / (17 + c * 5.3f) + c * 0.37f, w = ease((q - floorf(q) - 0.5f) * 2);
                int s0 = (int)q, a0 = lattice(c * 31 + 7, s0), a1 = lattice(c * 31 + 7, s0 + 1);
                a0 = a0 < 64 ? 150 + a0 * 106 / 64 : 0; a1 = a1 < 64 ? 150 + a1 * 106 / 64 : 0;
                vis[c] = (int)((a0 + (a1 - a0) * w) * aur_on);
                sws[c] = CIRCLE(0.031f + c * 0.007f);
                sw[c] = CIRCLE((float)t * (0.21f + c * 0.06f) + c * 1.9f) + (odd ? sws[c] / 2 : 0);
                lean[c] = CIRCLE((float)t * (0.17f + c * 0.05f) + c * 2.3f);
            }
            for (c = 0; c < 5; c++) {
                env[c] = CIRCLE(ph * f[c] + ph * sp[c] * 6.0f + odd * 0.025f * f[c]); envs[c] = CIRCLE(0.05f * f[c]);
                ray[c] = CIRCLE(ph * g[c] * 3.1f + ph * 2.0f + odd * 0.055f * g[c] * 3.1f); rays[c] = CIRCLE(0.11f * g[c] * 3.1f);
            }
            edge = CIRCLE(ph * 0.9f + ph * 1.3f + odd * 0.055f * 0.9f); edges = CIRCLE(0.11f * 0.9f);
            for (x = odd; x < TW; x += 2) {
                int bestc = 0, besta = 0, far = abs(x - mx) - 45;       /* and the moon is left a clear piece of sky */
                far = far < 0 ? 0 : far > 50 ? 256 : far * 5;
                /* The notes cannot wait for the end of the sky. */
                if ((x & 62) == 0) fm_tick();
                {   /* only what was there is wiped, not the whole height of the sky */
                    unsigned char *d = skyb + top[x] * TW + x;
                    for (y = top[x]; y < end[x]; y++, d += TW) *d = 0;
                    top[x] = end[x] = 0;
                }
                for (c = 0; c < 5; c++) {
                    /* where this curtain exists at all: a broad hump, zero between humps */
                    int e = sintab[env[c] >> 22], a;
                    if (e > 120 && vis[c] && far) {
                        e = (e - 120) * 1160 >> 10;
                        e = e * e >> 9; if (e > 1024) e = 1024;        /* a full green body, not only its violet edge */
                        e = e * (sintab[sw[c] >> 22] + 1100) >> 11;
                        e = (e * vis[c] >> 8) * far >> 8;
                        if (e > besta) {
                            a = e * (532 + (sintab[(ray[c] + ((unsigned)sintab[sw[c] >> 22] << 21)) >> 22] * 491 >> 10)) >> 10;       /* its striations */
                            if (a > besta) { besta = a; bestc = c; }
                        }
                    }
                    env[c] += envs[c]; ray[c] += rays[c]; sw[c] += sws[c];
                }
                if (besta > 20) {
                    const unsigned char *lev = aur_lev[bestc][(besta + 8) >> 4];
                    int foot = b0[bestc] + sintab[(edge + lean[bestc]) >> 22] * 13 / 1024, n = aur_len[bestc][(besta + 8) >> 4];    /* the lower edge waves */
                    unsigned char *d;
                    y = foot >= AUR_H ? foot - AUR_H + 1 : 0;
                    if (n > foot + 1) n = foot + 1;
                    d = skyb + (foot - y) * TW + x;
                    if (n > y) {
                        top[x] = (unsigned char)(foot - n + 1); end[x] = (unsigned char)(foot - y + 1);
                        for (; y < n; y++, d -= TW) *d = lev[y];
                    }
                }
                edge += edges;
            }
            {   /* the lights hang lower while we look up past them */
                int sh = PAN(55), rows = sh + AUR_H > TH ? TH - sh : AUR_H;
                memset(fb, 0, (size_t)sh * TW);
                memcpy(fb + (size_t)sh * TW, skyb, (size_t)rows * TW);
                memset(fb + (size_t)(sh + rows) * TW, 0, (size_t)(TH - sh - rows) * TW);
            }
PT(2)
                    draw_sky((float)t, fly_z);

PT(3)
                fm_tick();                              /* a step between each heavy pass */
        /* ---- the moon, then the mountains, then the city ---- */
        {
            float back = (float)t - moon_gone - MOON_AWAY, a = (float)t - moon_hit;
            int mx = moon_x(fly_z), my = 54 + PAN(40);
            if (back > 0) draw_moon(mx + (a < 1 ? (int)(sinf((float)t * 40) * 3) : 0), my, back < 3 ? (int)(back * 3) : 9);
            if (a < 1.6f && moon_dmg && back > 0) {          /* the piece that came off, falling */
                int px = mx + (int)(a * 14) - 7, py = my + 6 + (int)(a * a * 50);
                if (px > 0 && py < TH - 2 && px < TW - 2) vfill(px, px + 2 + (moon_dmg & 1), py, py + 2, P_SNOW + 6);
            }
        }
        {   /* where it is on the screen, when the camera has closed in */
            float up = camera.up;
            moon_at[0] = TW / 2 + (int)((moon_x(fly_z) - TW / 2) * camera.zoom);
            moon_at[1] = 150 + (int)((54 + PAN(40) - 150 + up) * camera.zoom);
        }
        draw_mountains(fly_z * 0.025f);
        airplane((float)t);
        draw_city(fly_z, (float)t);
        if (slow) memcpy(far_pic, fb, sizeof far_pic);     /* kept for the frame that does not draw it */
        } else memcpy(fb, far_pic, sizeof far_pic);
        note_drums(!camera.phase && t - man_t < 4 && now_seconds() - note_drum_last() < 1.5);   /* the closing show keeps its own timing */
        fireworks_draw((float)t,(float)dt,fly_z,note_poll(now_seconds()));
PT(4)
                if(camera.zoom>1.001f)memcpy(cam_back,fb,sizeof cam_back);
        rescue_back((float)t);          /* the saucer, when it has gone behind the front towers */
        draw_front(fly_z, (float)t);
        snow_caps(fly_z);
        draw_street(fly_z, (float)t);

        fm_tick();
PT(5)
#ifdef GIFT_TEST
        {   /* a scripted run for screenshots: rockets on Santa till the team is gone, presents often, one caught */
            static double nx = 9; static int caught = 0;
#ifdef K_TEST
#ifndef ASK_TEST
            if (nx < 1e8) { nx = 1e9; } if (t > 8 && t < 8.05) kat.key = 1;
#endif
#endif
            if (gift_next > t + 5) gift_next = (float)t + 5;
#ifdef ASK_TEST
            {   /* careless rockets: 34 px under the team, never on a reindeer; then the call for Katmai is clicked */
                static double ax = 9; static int asked;
                nx = 1e9; kat_auto = 1;
                if (t > ax && santa_at[0] > 60 && santa_at[0] < TW - 20 && !team.crash) { FILE *lg = fopen("GIFT.LOG", "a"); burst_new = 1; burst_x = santa_at[0] - 50; burst_y = santa_at[1] + 28; ax = t + 1.2;
                    if (lg) { fprintf(lg, "%.1f near miss at %.0f,%.0f gone %d\n", t, burst_x, burst_y, deer_gone()); fclose(lg); } }
                if (!asked && team.crash == 2 && team.crashed_t > 5 && ask_box[2]) { FILE *lg = fopen("GIFT.LOG", "a"); asked = 1;
                    if (lg) { fprintf(lg, "%.1f ask box %d,%d-%d,%d: K\n", t, ask_box[0], ask_box[1], ask_box[2], ask_box[3]); fclose(lg); } title_key('k', t); }
                if (asked && !kat.st && !team.crash && t > 40) fade0 = t;
            }
#endif
            if (t > nx && santa_at[0] > 40 && santa_at[0] < TW - 40 && !team.crash) { { int g, i2; for (g = 1; g <= NDEER && team.st[g]; g++); i2 = g - 1; burst_new = 1; burst_x = santa_at[0] - (24 + (i2 / 2) * 22 + (i2 & 1 ? 11 : 0) + (g == 6 ? 8 : 0) + 9); burst_y = santa_at[1] - 6 + (i2 & 1 ? 2 : -2); if (g > NDEER) burst_x = santa_at[0] + 3; } nx = t + 2.5; { FILE *lg = fopen("GIFT.LOG", "a"); if (lg) { fprintf(lg, "%.1f shot at %d,%d gone %d crash %d\n", t, santa_at[0], santa_at[1], deer_gone(), team.crash); fclose(lg); } } }
            for (i = 0; i < NGIFT; i++) if (!caught && t > 30 && gift[i].st == 1 && t - gift[i].t0 > .7) { aim_x = (int)(gift[i].wx - fly_z); aim_y = (int)gift[i].y; gift_click = 1; caught = 1; }
#ifdef KAT_PLAY
            kat_auto = 1; if (t > 420 || (kat.st == 0 && t > 60 && !team.crash)) fade0 = t;
#else
            if (t > 75) fade0 = t;
#endif
#ifdef K_TEST
            { static double nl = 12; if (t > nl) { FILE *lg = fopen("GIFT.LOG", "a"); int g, x, y, h; nl = t + 3;
              if (lg) { fprintf(lg, "%.0f kat st%d won%d at %d,%d off %.0f boats %d,%d %d,%d %d,%d:", t, kat.st, kat.won, (int)kat.x, (int)kat.y, fly_z, boat_bx[0], boat_by[0], boat_bx[1], boat_by[1], boat_bx[2], boat_by[2]);
                for (g = 1; g <= NDEER; g++) { int v = deer_at(g, fly_z, &x, &y, &h); fprintf(lg, " [%d st%d sp%d %s %d,%d]", g, team.st[g], team.spot[g], v ? "SEEN" : "-", x, y); }
                fprintf(lg, "\n"); fclose(lg); } } }
#ifndef KAT_PLAY
            if (t > 9 && kat.st) { kat.st = 0; game_want = NO_GAME; }     /* leave the game unstarted, to watch the scene */
#endif
#endif
        }
#endif
                /* ---- Santa, crossing the sky ---- */
        {
            float cyc;
            if (resc.need) {                    /* the rescue wants him over the town now */
                double c = fmod(t + 3.0 + santa_ph, 15.0);
                if (c > 7 || c < 1.5) santa_ph += 16.8 - c;
                resc.need = 0;
            }
            if (team.crash) santa_ph -= dt;    /* going down, or lying in the mountain: his crossing waits for him */
            cyc = (float)fmod(t + 3.0 + santa_ph, 15.0);
            santa_at[0] = -999;
            if (cyc < 11.0f && !camera.phase) {
                float f = cyc / 11.0f;
                float sx0 = TW + 60 - f * (TW + 150);        /* right to left, with the city */
                float sy0 = 46 + PAN(50) + sinf(f * 9.4f) * 7 - f * 10;
                float tilt = sinf(f * 6.2832f) * 0.13f;
                int pass = (int)((t + 3.0 + santa_ph) / 15.0), cat = lattice(pass, 5) < 51;        /* the cat leads one crossing in five */
                int gone = deer_gone(), crash_sc;     /* crash_sc: the rig's size, 1024 whole; it shrinks going away into the mountain */
                if (gone && !team.crash) { tilt += gone * .045f + sinf((float)t * 1.1f) * gone * .006f; sy0 += gone * 4 + f * gone * 6 + sinf((float)t * .8f) * gone * .7f; }    /* fewer to pull: it hangs off them, sinking, only just aloft; before the hit tests, so a rocket finds it where it is */
                if (t < team.spook && !team.crash) santa_ph += dt * .5;           /* spooked: they bolt (a little: he has to stay hittable) */
                if (race_on || resc.game > 1 || t < day_party + 3) ;     /* midnight and a winner's fireworks frighten nobody */
                else if (burst_new && !team.crash && fabsf(burst_x - sx0 - 3) < 30 && fabsf(burst_y - sy0 + 4) < 18) {
                    /* a rocket on Santa himself never brings him down (owner, 21 Dec): it only makes the team bolt.
                       Only the reindeer can be scared off, and the last of them going is what sends the sleigh down. */
                    team.spook = (float)t + 3;
                    team_force = 1; team_burst(burst_x, burst_y, sx0, sy0, (float)t); team_force = 0;     /* and the nearest reindeer has had enough (owner, 23 Dec: much easier) */
                    if (burst_new & 2) { aim_hits++; aim_what = "SANTA DUCKS! A REINDEER BOLTS!"; aim_said = (float)t; }
                } else if (burst_new && !team.crash && team_burst(burst_x, burst_y, sx0, sy0, (float)t) && (burst_new & 2)) {
                    aim_hits++; aim_what = "A REINDEER!"; aim_said = (float)t;
                }
                crash_sc = 1024;
                if (team.kick == 1 && !team.crash) { int k; team_force = 2; for (k = 0; k < NDEER; k++) team_burst(sx0 - 60, sy0, sx0, sy0, (float)t); team_force = 0; team.kick = 2; }
                if (team.crash == 1) {          /* no one left to pull: he glides on, down, into Mt Rainier's side or onto Alaskan Way */
                    float q;
                    if (!team.dest) {           /* always Mt Rainier (owner): the nearest one; if it lies behind him he turns for it */
                        int k, base = 250 - (int)(fly_z * 0.025f) % MTNW, rx = base;
                        for (k = -1; k <= 1; k++) { int c = base + k * MTNW; if (fabsf(c - team.c0x) < fabsf(rx - team.c0x)) rx = c; }
                        team.dest = 1; team.mir = rx > team.c0x;
                        team.tx = (float)rx + (team.mir ? -34 : 34); team.ty = (float)(MTN_BASE + PAN(70) - 59);
                        team.wrx = team.tx + fly_z * 0.025f;          /* where it is on the mountain, which hardly moves */
                    }
                    q = ((float)t - team.crash_t) / 3.0f;
                    if (q < 1) {                /* forward all the way: slowing along, dropping faster, nose a little down */
                        float qx = 1 - (1 - q) * (1 - q), qy = q * q * (3 - 2 * q);
                        sx0 = team.c0x + (team.tx - team.c0x) * qx;
                        sy0 = team.c0y + (team.ty - team.c0y) * qy;
                        tilt = -.16f * (q < .3f ? q / .3f : 1);
                        crash_sc = (int)(1024 * (1 - .74f * qx));      /* away into the distance */
                    } else {                    /* down */
                        float h = ((float)t - team.crash_t) - 3.0f;
                        sx0 = team.tx; sy0 = team.ty; crash_sc = 266; tilt = -.16f;
                        if (!team.boom) {       /* snow (or sleigh) everywhere */
                            int was = burst_new; float bx = burst_x, by = burst_y;
                            team.boom = 1; firework_burst(sx0, sy0 - 2, 4); team.sp_t = (float)t; team.sp_x = sx0; team.sp_y = sy0 - 4;    /* and out he jumps */
                            audio_sfx(SFX_FIREWORK); burst_new = was; burst_x = bx; burst_y = by;
                        }
                        if (h > 1.0f) team.done = 1;
                    }
                    if (team.mir) tilt = -tilt;
                    team.cx = sx0;
                }
                else if (team.crash == 2) {     /* the sleigh stays where it hit, in its crater, till Katmai has it back together */
                    float wx = fmodf(team.wrx - fly_z * 0.025f + MTNW * 64, (float)MTNW);
                    int k;
                    if (wx > TW + 20) wx -= MTNW;
                    if (kat.st >= 2 || (resc.sleigh && resc.game == 3 && resc.won > 0) || wx < -20 || pan_y) goto no_santa;   /* or it has been built again at the pier */
                    sx0 = wx; sy0 = team.ty; crash_sc = 266; tilt = team.mir ? .16f : -.16f;
                    for (k = -8; k <= 8; k++) { int h = (64 - k * k) / 24; vfill((int)sx0 + k, (int)sx0 + k + 1, (int)sy0 - h + 1, (int)sy0 + 2, k & 1 ? C_ROCK : P_CITY + 1); }  /* the crater */
                    for (k = 0; k < 7; k++) gpx((int)sx0 - 10 + k * 3 + (k & 1), (int)sy0 - 1 - (k % 3), P_SNOW + 11);      /* thrown snow */
                }
                santa_at[0] = (int)sx0; santa_at[1] = (int)sy0;
                /* One pixel a voxel, not a 2x2 block: the rig carries real detail now -- six
                   reindeer, antlers, a face -- and blocks turned all of it to porridge.  The
                   scale is 1.0 so neighbouring voxels land on neighbouring pixels and the
                   model stays solid rather than going to stipple. */
                /* In whole numbers, ten bits below the point, with the gallop out of the sine table:
                   2400 voxels a frame, and it was two sinf() and a handful of float turns for each. */
                int ca2 = (int)(cosf(tilt) * 1024), sa2 = (int)(sinf(tilt) * 1024);
                int bx = (int)(sx0 * 1024), by = (int)(sy0 * 1024);
                int v, nb2 = 0, gph = (int)(t * (t < team.spook ? 19 : 11) * 162.97), ox[10] = {0}, oy[10] = {0};
                int lean = gone * 110, shake = gone ? sintab[(int)(t * 7 * 162.97) & 1023] * (gone > 2 ? 2 : 1) : 0;
                int bob[8], nose = P_BAUBLE+3+(sinf((float)t*2.5f)>.25f);
                for (v = 0; v < 8; v++) bob[v] = sintab[(gph+v*130)&1023]*614>>10;
                for (v = 1; v <= NDEER; v++) {             /* one bolting off by himself, or one coming home */
                    float q = (float)t - team.at[v];
                    if (team.st[v] == 1) { ox[v] = (int)(-q * q * 40 - q * 30); oy[v] = (int)(-q * q * 35); }
                    else if (team.st[v] == 3) { q = 4 - q; if (q < 0) q = 0; ox[v] = (int)(q * q * 20); oy[v] = (int)(-q * q * 25); }
                }
                int gx0[10], gy0[10];       /* where each beast's body stands this frame, its bob turned with the rig */
                for (v = 0; v < 10; v++) { int b = v && v < 8 ? bob[v & 7] : 0; gx0[v] = bx + (b * sa2 >> 10); gy0[v] = by + (-b * ca2 >> 10); }
                for (v = 0; v < nvox; v++) {
                    {   /* the sleigh, and every part of the team but the legs: the sums below come down to this */
                        int g = vox[v].group, x = vox[v].x, y = vox[v].y;
                        if (!team.crash && (!g || (g < 7 && y >= 2 && team.st[g] != 2))) {
                            int color = vox[v].c;
                            if (g == 6 && color == P_BAUBLE + 4) color = nose;
                            if (nb2 >= NPT + 60) break;
                            projb[nb2 * 3] = ((gx0[g] + x * ca2 + y * sa2) >> 10) + ox[g];
                            projb[nb2 * 3 + 1] = ((gy0[g] + x * sa2 - y * ca2 + vox[v].z * 358) >> 10) + oy[g];
                            projb[nb2 * 3 + 2] = color; nb2++;
                            continue;
                        }
                    }
                    int mx = vox[v].x << 10, my = -(vox[v].y << 10);
                    int color=vox[v].c,g=vox[v].group;
                    if(g==7 && (!cat || team.crash))continue;          /* the cat minds none of it */
                    if(g && g<7 && team.st[g]==2)continue;
                    if(g>=8 && team.crash && (team.crash==2 || (float)t-team.crash_t>3))continue;     /* he has jumped: the wreck is empty */
                    if(g>=8){           /* Santa: hunched forward over the reins, shaking them */
                        int up=vox[v].y-3;
                        if(up>0)mx-=lean*up;
                        if(g==9){mx-=lean*4;my-=shake*(-vox[v].x>2?-vox[v].x-1:1)>>1;}
                    }else if(g){
                        int joint=(g==7?3:2)-vox[v].y;
                        my-=bob[g&7];
                        if(joint>0){            /* only the legs gallop */
                            int gallop=sintab[(gph+g*130+vox[v].z*13+((vox[v].x&1)?0:391))&1023];
                            mx+=gallop*joint*717>>10;my-=abs(gallop)*joint>>2;
                        }
                        if(g==6 && color==P_BAUBLE+4)color=nose;
                    }
                    if (team.crash && team.mir) mx = -mx;       /* turned round, for a mountain that lay behind */
                    if (crash_sc != 1024) { mx = mx * crash_sc >> 10; my = my * crash_sc >> 10; }
                    if (nb2 >= NPT + 60) break;
                    projb[nb2 * 3] = ((bx + ((mx * ca2 - my * sa2) >> 10)) >> 10) + ox[g];
                    projb[nb2 * 3 + 1] = ((by + ((mx * sa2 + my * ca2) >> 10) + vox[v].z * 358 * crash_sc / 1024) >> 10) + oy[g];
                    projb[nb2 * 3 + 2] = color; nb2++;
                }
                ta_points1(fb, TW, TW - 1, TH - 1, projb, nb2);
            }
            no_santa:;
        }
        if (!camera.phase) gifts_step((float)t, (float)dt, fly_z);
        day_step((float)t);
        best_step(race_on ? race_on - 1 : resc.game == 2 ? BEST_RESCUE : kat.st ? BEST_KATMAI : aim_on ? BEST_AIM : -1, (float)t);
        saver_play((float)t);           /* the screen saver plays the games itself, by turns */
#ifdef RESC_TEST
        { int q = resc_test((float)t); if (q && fade0 < 0) fade0 = t; }   /* a scripted run of the rescue, for its screenshots */
#endif
#ifdef RACE_TEST
        { int q = race_test((float)t); if (q && fade0 < 0) fade0 = t; }
#endif
#ifdef TOUCH_TEST
        { int q = touch_test((float)t, fly_z); if (q && fade0 < 0) fade0 = t; }
#endif
#ifdef HUNT_TEST
        { int q = hunt_test((float)t); if (q && fade0 < 0) fade0 = t; }
#endif
#ifdef SAVER_TEST
        { int q = saver_test((float)t); if (q && fade0 < 0) fade0 = t; }
#endif
#ifdef MIX_TEST
        { int q = mix_test((float)t); if (q && fade0 < 0) fade0 = t; }
#endif
        if (!camera.phase) rescue_step((float)t, (float)dt, fly_z);
        if (race_on != 2) race_step((float)t, (float)dt, fly_z);     /* the boats go on the water, once it is drawn */

        if (burst_new & 2) {            /* the aiming game's other two marks */
            float mx = burst_x - moon_x(fly_z), my = burst_y - 54 - PAN(40);
            if (fabsf(burst_x - plane_at[0]) < 16 && fabsf(burst_y - plane_at[1]) < 11) { plane_hit = (float)t; aim_hits++; aim_what = "THE PLANE!"; aim_said = (float)t; }
            else if (mx * mx + my * my < 18 * 18 && t - moon_gone > MOON_AWAY + 3) {
                moon_hit = (float)t; aim_hits++; aim_what = "THE MOON!"; aim_said = (float)t;
                if (++moon_dmg > 4) {                   /* the fifth: all of it */
                    moon_dmg = 0; moon_gone = (float)t; aim_what = "NO MORE MOON!";
                    firework_burst(burst_x - 5, burst_y + 3, 2); firework_burst(burst_x + 6, burst_y - 4, 0);
                }
            }
        }
        burst_new = 0;
        fm_tick();
PT(6)
                draw_waterfront(fly_z, (float)t);
        if (race_on == 2) race_step((float)t, (float)dt, fly_z);
        if (!camera.phase) katmai_step((float)t, (float)dt, fly_z);
        { int k_; for (k_ = 0; k_ < 128; k_++) key_hit[k_] = 0; }
        if (!camera.phase) rescue_fore((float)t, (float)dt, fly_z);      /* the saucer in front, the pier, the guns' light */
        if(camera.zoom>1.001f){          /* the front by itself, then both, each at its own size */
            int sea=SEA_Y<TH?SEA_Y*TW:TW*TH;
            memcpy(cam_front+sea,fb+sea,TW*TH-sea);
            memset(fb,0,sizeof fb);
            draw_front(fly_z, (float)t);snow_caps(fly_z);draw_street(fly_z, (float)t);
            memcpy(cam_front,fb,sea);
            cam_scale(cam_back,camera.zoom,1);
            cam_scale(cam_front,camera.fore,0);
        }

        snow_step((float)t, (float)dt, fly_z, 0);
PT(7)
                /* ---- the fir, and the snow going past it ---- */
        ang = (float)t * 0.55f;
        {
            float ca = cosf(ang), sa = sinf(ang);
            /* The fir keeps its size and its place; the words are drawn over it afterwards,
               which is the order that puts them in front. */
            float foc = 300;

            /* All of this in whole numbers, twelve bits below the point, and the divide looked up: it
               was nine float multiplies, a divide and three float-to-int turns for each of 2380 points,
               and the turns alone cost a Pentium more than the arithmetic. */
            static int ipt[NPT][3], stood, rec[2048];
            static short kx[NPT], ky[NPT]; static unsigned char kc[NPT]; static int stood2;
            int lazy = slow && stood2 > 2;
            int ica = (int)(ca * 4096), isa = (int)(sa * 4096), thr = (int)(64 * (1 - camera.hush) * tree_on + 0.999f);
            if (!rec[2047]) for (i = 90; i < 2048; i++) rec[i] = (int)(foc * 256 * 256 / i);   /* foc/d, 8 bits */
            if (formed < 1) stood = 0;
            stood2 = stood && thr >= 64 ? stood2 + 1 : 0;
PT(13)
            for (i = 0; i < NPT; i++) {
                int X, Y, Z, RX, d;
                float rz;
                int sx, sy, c;
                if (formed <= 0) break;                 /* the opening is snow alone */
                if (!stood) {                           /* gathering, or the first frame it stands */
                    ipt[i][0] = (int)((pt[i].sx + (pt[i].tx - pt[i].sx) * formed) * 4096);
                    ipt[i][1] = (int)((pt[i].sy + (pt[i].ty - pt[i].sy) * formed) * 4096);
                    ipt[i][2] = (int)((pt[i].sz + (pt[i].tz - pt[i].sz) * formed) * 4096);
                }
                if ((i * 37 & 63) >= thr) continue;
                if (lazy && ((i ^ far_turn) & 1) && pt[i].kind == 0) {      /* this needle's turn is the next frame */
                    sx = kx[i]; sy = ky[i];
                    if (sy < 0) continue;
                    proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = kc[i]; np++;
                    continue;
                }
                ky[i] = -1;
                X = ipt[i][0]; Y = ipt[i][1]; Z = ipt[i][2];
                if ((unsigned)(X + 60000) > 120000 || (unsigned)(Z + 60000) > 120000 || (unsigned)(Y + 120000) > 240000) continue;   /* still far out in the snow */
                RX = (X * ica - Z * isa) >> 12; Z = (X * isa + Z * ica) >> 12;
                d = (13517 + Z) >> 4;                   /* 3.3 away */
                if (d < 90 || d > 2047) continue;
                d = rec[d];
                sx = TW / 2 + (((RX >> 4) * d + (1 << 15)) >> 16);
                sy = 150 + (((Y >> 4) * d + (1 << 15)) >> 16);          /* its top stays on the screen */
                if (pt[i].kind == 0) {                  /* a needle, as nearly all of them are */
                    c = 21 + ((pt[i].lum * 778 - Z * 8) >> 12);     /* its own strength, and deeper on the far side */
                    c = P_TREE + (c < 0 ? 0 : c > 31 ? 31 : c);
                    proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = c; np++;
                    kx[i] = (short)sx; ky[i] = (short)((unsigned)sy < TH ? sy : -1); kc[i] = (unsigned char)c;
                    continue;
                }
                rz = Z * (1 / 4096.0f);
                switch (pt[i].kind) {
                case 1: {               /* a bulb: breathes slowly, on a phase of its own */
                    /* Each bulb on its own clock, and far enough apart that the eye reads
                       individual lights twinkling rather than the tree breathing. */
                    /* A bulb takes seconds over a breath, so its glow is worked out afresh only every
                       eighth frame, each bulb in its own turn; it was the dearest thing in the tree. */
                    static unsigned char glow[NPT];
                    static unsigned turn;
                    int b;
                    if (i == 0) turn++;
                    if (((i + turn) & 7) == 0 || !glow[i]) {
                        float clock=(float)t*bulb_rate[i%11]+i*.618f;
                        int slot=(int)clock;
                        float f=clock-slot;
                        int low=lattice(i,slot)%110, high=lattice(i,slot+1)%110;
                        glow[i]=(unsigned char)(1+122+low+(int)((high-low)*f*f*(3-2*f)));    /* 255 is full */
                    }
                    b=(glow[i]*1182+((13926-Z)*77>>5))>>16;      /* glow*4.6/255 + (3.4-rz)*.15 */
                    if (b < 0) b = 0;
                    if (b > 4) b = 4;
                    c = b;              /* the level; draw_bulb turns it into glass and filament */
                    break;
                }
                case 2:                 /* the star */
                    if (star_in <= 0.35f) continue;     /* unlit it is nothing, not a brown knot */
                    c = P_STAR + 6 + (int)(star_in * 17);
                    if (starx < 0) { starx = sx; stary = sy; }
                    break;
                case 3:                 /* the trunk: dark brown, not green */
                    c = P_SNTA + 5;
                    break;
                case 5:                 /* slightly larger corner dots */
                case 4:                 /* a present, in its wrapping */
                    c = (int)(2.7f - rz * 1.3f + pt[i].lum * 0.026f);
                    c = P_BAUBLE + pt[i].hue * 6 + (c < 0 ? 0 : c > 4 ? 4 : c);
                    break;
                default: c = P_TREE; break;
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
                } else if (pt[i].kind == 5) {       /* the corners of a parcel carry some weight ... */
                    projb[nb * 3] = sx; projb[nb * 3 + 1] = sy; projb[nb * 3 + 2] = c; nb++;
                } else {                                /* ... all else is a single pixel */
                    proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = c; np++;
                }
            }
PT(15)
            fm_tick();
PT(1)
            ta_points1(fb, TW, TW, TH, proj, np);
            ta_points(fb, TW, TW - 1, TH - 1, projb, nb);
PT(14)
            if (formed >= 1) stood = 1;
            touch.nb = stood ? nbulb : 0;           /* not while its lights are still on their way */
#ifdef TOUCH_TEST
            touch_n = touch.nb; touch_sx = starx; touch_sy = stary;
#endif
            for (i = 0; i < nbulb; i++) { int lit = touch_bulb(i, (float)t); draw_bulb(bulbx[i], bulby[i], bulbh[i], bulbl[i]); if (lit) touch_glint(bulbx[i], bulby[i]); }
        }

        fm_tick();
PT(8)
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

        touch_step((float)t, fly_z, starx, stary);
        snow_step((float)t, (float)dt, fly_z, 1);
        ox = oy = 0;
        /* ---- the title, filled with bars that slide up it ---- */
        if (show_text && title_in > 0 && lvl > 0.02f && !kat.st && !race_on && !resc.game) {     /* not over Katmai's game: it hid the things she fetches */
            int tx = (TW - 256) / 2;
            int ty = (int)(140 + (1 - title_in) * 160);
            int yy = (int)(176 + (1 - title_in) * 220);
            for (i = 0; i < 64; i++) {
                int v = ((int)(t * 110) + i * 5) & 63;
                rowcol[i] = (unsigned char)BARC(v);
            }
            if (lvl < 1) {
                words_ripple(&w_merry, TW / 2, 190, ty - 190, rowcol, lvl);
                words_ripple(&w_year, TW / 2, 190, yy - 190, rowcol, lvl);
            } else {
            if (ty > 0 && ty + 32 < TH) {
                words_draw(&w_merry, tx, ty, rowcol);
            }
            if (yy > 0 && yy + 64 < TH) {
                words_draw(&w_year, tx, yy, rowcol);
            }
            }
        }

        ask_box[2] = 0;
        if (show_text && !saver) {      /* a clean picture, but for a word now and then about where the keys are */
            static const char *const key[14] = {"ENTER  COME IN", "M  NEXT SONG", "S  SCREEN SAVER", "G  AIM FIREWORKS", "R  SAUCER RESCUE", "D  CAR RACE", "B  BOAT RACE", "K  KATMAI (TEAM ALL GONE)", "F  FIREWORK", "X  FIREWORKS OFF",
                                               "C  TREE", "A  AURORA", "N  SNOW", "T  NO TEXT"};
            if (opts) for (i = 0; i < 14; i++) small_text(12, 110 + i * 12, key[i], P_SNOW + 11);
            else if (resc.game) rescue_text((float)t);
            else if (race_on) race_text((float)t);      /* before Katmai's call, which shows whenever the sleigh is down */
            else if (aim_on) {
                char line[40];
                sprintf(line, "HITS %d   CLICK TO FIRE   [G] STOP", aim_hits);
                small_text(12, TH - 18, line, P_SNOW + 11);
                if (t - aim_said < 1.5) small_text(TW / 2 - (int)strlen(aim_what) * 4, 144, aim_what, P_SNTA + 6);
            }
            else if (kat.st) katmai_text((float)t);
            else if (team.crash == 2) ;         /* the call for Katmai, below, has the floor */
            else if (resc.out) rescue_text((float)t);
            else {      /* every key, scrolling along the foot; the way in is only one of them (owner, 21 Dec) */
                static const char tick[] = "[F] FIREWORKS    [G] AIM FIREWORKS    "
                    "[R] SAUCER RESCUE    [D] CAR RACE    [B] BOAT RACE    [K] KATMAI, ONCE THE REINDEER ARE SCATTERED    "
                    "[M] NEXT SONG    [S] SCREEN SAVER    [C] TREE    [A] AURORA    [N] SNOW    [X] FIREWORKS OFF    "
                    "[T] NO TEXT    [O] KEY LIST    CLICK ANYTHING YOU SEE    [ENTER] COME INSIDE         ";
                int g = (int)strlen(day_line) * 8, w = (int)(sizeof tick - 1) * 8 + g + TW, x = TW - (int)fmodf((float)t * 55, (float)w);
                small_text(x, TH - 18, day_line, P_STAR + 20);     /* the greeting of the day, then the keys */
                small_text(x + g, TH - 18, tick, P_SNOW + 11);
            }
            best_text((float)t);
            if (t < day_party && !(race_on && race.st < 2)) { static const char m[] = "MIDNIGHT!  IT'S CHRISTMAS DAY!"; if (fmodf((float)t, .8f) < .6f) small_text(TW / 2 - (int)(sizeof m - 1) * 4, 60, m, P_STAR + 20); }
            if (team.crash == 2 && !kat.st && !resc.game && !race_on && !opts && !camera.phase) katmai_ask((float)t);     /* over the aiming game's line too */
            if (wait_key) {                     /* heard, and coming */
                static const char *const wk[5] = {"AIM FIREWORKS", "SAUCER RESCUE", "CAR RACE", "BOAT RACE", "KATMAI"};
                char line[40]; const char *at = strchr("grdbk", wait_key);
                sprintf(line, "GET READY!  NEXT: %s", wk[at ? at - "grdbk" : 0]);
                small_text(TW / 2 - (int)strlen(line) * 4, TH - 34, line, P_STAR + 20);
            }
        }

        if (!saver && !shots && (t - ic_seen < 4 || opts)) icons_draw((float)t);     /* the icon grid, bottom right */
PT(9)
                if (!shots) draw_pointer((float)t);
        /* ---- out to the screen ---- */
        city_lights((float)t);
        send_palette(bright, camera.up * 0.023f, lvl);
PT(10)
                {
            int vp;
            unsigned char *card = shots ? NULL : vid_direct(&vp);
            if (half) {
                if (half_p == TW) copy_run(half, fb, TW * TH);
                else for (i = 0; i < TH; i++) copy_run(half + i * half_p, fb + i * TW, TW);
            } else if (card) ta_zoom2(card, vp, fb, TW, TH);       /* doubled straight onto the screen: one pass, not two */
            else { ta_zoom2(back, SCR_W, fb, TW, TH); vid_present(&full); }
        }
PT(11)
#ifdef GIFT_TEST
        { static double ns = 5; static int sn; if (t >= ns) { char nm[16]; sprintf(nm, "G%03d.BMP", sn++); ta_zoom2(back, SCR_W, fb, TW, TH); vid_screenshot(nm); ns = t + (t > 8 && t < 22 ? .5 : 1);
#ifdef KAT_PLAY
            if (t > 22) ns = t + 8;
#endif
#ifdef ASK_TEST
            ns = t + (team.crash || kat.st ? 2.5 : 6);
#endif
            } }
#endif
#if defined RESC_TEST || defined RACE_TEST || defined SAVER_TEST || defined MIX_TEST || defined HUNT_TEST || defined TOUCH_TEST
        if (rt_shot) { ta_zoom2(back, SCR_W, fb, TW, TH); vid_screenshot(rt_shot); rt_shot = NULL; }
#endif
                sb_update();

        PT(12)
        if (shots && (shots==1 || loop_seen>=0 || camera.phase || (camera.plan && camera.stop_at-t<20)) && t >= tshot) {
            char nm[32];
            sprintf(nm, "TITL%03d.BMP", shot++);
            vid_screenshot(nm);
            tshot = t + 1.5;
        }
    }

#ifdef TPERF
    {FILE *f=fopen("PERF.LOG","w");int k;double all=0;for(k=0;k<16;k++)all+=pt_acc[k];
     fprintf(f,"frames %ld fps %.1f ms %.2f fm %.2f\n",pt_n,pt_n/all,all*1000/pt_n,pt_fm*1000/pt_n);
     for(k=0;k<16;k++)fprintf(f,"%d %.2f\n",k,pt_acc[k]*1000/pt_n);fclose(f);}
#endif
#ifdef __wasm__
    { extern void web_set_ui(int); web_set_ui(0); }
#endif
    best_flush();
    note_watch(0);mod_note_hook=NULL;mod_drum_hook=NULL;mid_note_hook=NULL;note_drums(0);
    gmus_stop();
    if (use_fm) fm_service(0, 0, 1.0);
    }
    if (use_mod) music_title_stop();
    if (changed) cfg_save();        /* the next start takes its turn from the song last heard; saved here, not during the music */
    actl.mute = was_mute;
    music_play(0);
    music_load(-1);                 /* the room starts quiet, whatever the hold was playing */
    memset(back, 0, (size_t)SCR_W * SCR_H);
    { static unsigned char black[768]; vid_setpal(black); vid_half_end(); vid_setpal(black); }
    vid_present(&full);
}
