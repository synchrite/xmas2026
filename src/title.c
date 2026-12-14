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

/* ---- the five assembly loops (src/titleasm.S) ---- */
void ta_plasma(unsigned char *dst, int w, int h, const unsigned char *cx,
               const unsigned char *cy, const unsigned char *map);
void ta_zoom2(unsigned char *dst, int dpitch, const unsigned char *src, int sw, int sh);
void ta_points(unsigned char *dst, int pitch, int xmax, int ymax, const int *pts, int n);
void ta_map(unsigned char *buf, int n, const unsigned char *map);
void ta_stencil(unsigned char *dst, int dpitch, const unsigned char *msk, int mpitch,
                int w, int h, const unsigned char *rowcol);

#define CLAMP01(v) ((v) < 0 ? 0 : (v) > 1 ? 1 : (v))

#define TW 400                  /* the intro's own resolution; doubled to the screen */
#define TH 300

/* ---- palette layout, ours alone while the intro runs ---- */
#define P_PLASMA  1             /* 64: deep blue - violet - ember - gold, dark at both ends */
#define P_TREE   65             /* 32: needle green, dark at the back to bright at the front */
#define P_SNOW   97             /* 16: grey to white, by distance */
#define P_BAUBLE 113            /* 24: four hues, six brightnesses, cycled to make them wink */
#define P_STAR   137            /* 32: gold to white */
#define P_BAR    169            /* 64: the bars of colour that slide up the letters */

static unsigned char fb[TW * TH];
static unsigned char pal[768];
static unsigned char cxt[TW], cyt[TH], pmap[256], fademap[256];
static unsigned char msk[128 * 16], msk2[256 * 32];
static unsigned char mskb[64 * 16], mskb2[128 * 32], mskb3[256 * 64];
static unsigned char rowcol[64];
static short sintab[1024];                      /* -1024..1024 */

#define NPT  2800
#define NSNOW 360
static struct { float tx, ty, tz, sx, sy, sz; unsigned char kind, hue; } pt[NPT];
static struct { float x, y, z; } snow[NSNOW];
/* Room for every point, plus the three extra plots a bulb or the star needs to come out as a
   4x4 block rather than a speck -- a bulb that cannot be seen is not a Christmas tree. */
static int proj[(NPT * 4 + NSNOW) * 3];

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
    ramp(P_PLASMA +  0, 16,   0,  0,  6,   18, 10, 48);
    ramp(P_PLASMA + 16, 16,  18, 10, 48,   62, 18, 54);
    ramp(P_PLASMA + 32, 16,  62, 18, 54,  112, 68, 30);
    ramp(P_PLASMA + 48, 16, 112, 68, 30,    0,  0,  6);
    ramp(P_TREE,   32,  18, 62,  28,  135, 255, 150);
    ramp(P_SNOW,   16,  40, 50,  70,  255, 255, 255);
    for (i = 0; i < 4; i++) {                   /* red, gold, blue, white baubles */
        static const unsigned char hue[4][3] = {{255, 40, 40}, {255, 190, 40}, {80, 140, 255}, {240, 240, 255}};
        ramp(P_BAUBLE + i * 6, 6, hue[i][0] / 5, hue[i][1] / 5, hue[i][2] / 5, hue[i][0], hue[i][1], hue[i][2]);
    }
    ramp(P_STAR,   32,  60, 45,  10,  255, 252, 220);
    /* the title's bars: gold, white, gold again, so a bar sweeping up reads as polished metal */
    ramp(P_BAR +  0, 16,  90, 50,  10,  255, 205,  70);
    ramp(P_BAR + 16, 16, 255, 205,  70,  255, 255, 255);
    ramp(P_BAR + 32, 16, 255, 255, 255,  255, 205,  70);
    ramp(P_BAR + 48, 16, 255, 205,  70,   90,  50,  10);
}

/* Before the plasma arrives the buffer is not cleared but faded, every index taking one step
   down its own ramp, which leaves a comet behind each flake of snow and a smear behind the
   needles as they fly into place.  The baubles and the star are cut straight to black so the
   fir does not smudge once it is turning. */
static void build_fademap(void)
{
    int i;
    memset(fademap, 0, sizeof fademap);
    for (i = 1; i < 64; i++) fademap[P_PLASMA + i] = (unsigned char)(P_PLASMA + i - 1);
    for (i = 1; i < 16; i++) fademap[P_SNOW + i] = (unsigned char)(P_SNOW + i - 1);
    for (i = 4; i < 32; i++) fademap[P_TREE + i] = (unsigned char)(P_TREE + i - 4);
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
            if ((i % 17) == 0) {                        /* a bulb, hung out on the surface */
                pt[i].kind = 1; pt[i].hue = (unsigned char)((i / 17) % 4);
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

/* the greet line, drawn small and straight into the buffer a character at a time */
static void small_text(int x, int y, const char *s, int c)
{
    int r, b;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font + (unsigned char)*s * 16;
        if (x > TW || x < -8) continue;
        for (r = 0; r < 16; r += 2)
            for (b = 0; b < 8; b++)
                if ((g[r] & (0x80 >> b)) && x + b >= 0 && x + b < TW && y + r / 2 >= 0 && y + r / 2 < TH)
                    fb[(y + r / 2) * TW + x + b] = (unsigned char)c;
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

#define BPM   160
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
    double t0, t, tshot = 0;
    int shot = 0, i, running = 1;
    Rect full = {0, 0, SCR_W, SCR_H};

    build_palette();
    build_fademap();
    build_tree();
    for (i = 0; i < 1024; i++) sintab[i] = (short)(sinf(i * 6.2831853f / 1024) * 1024);
    mask_text(msk, 128, 128, 16, "MERRY CHRISTMAS");
    ta_zoom2(msk2, 256, msk, 128, 16);                  /* 256x32 of chunky 2x pixels */
    mask_text(mskb, 64, 64, 16, "2026");                /* the year, doubled twice over */
    ta_zoom2(mskb2, 128, mskb, 64, 16);
    ta_zoom2(mskb3, 256, mskb2, 128, 32);               /* 256x64, the glyphs 4x */

    memset(fb, 0, sizeof fb);
    memset(back, 0, (size_t)SCR_W * SCR_H);
    send_palette(0);
    vid_present(&full);
    gmus_play(T_LEAD, T_HARM, T_BASS, T_DRUM, BPM, 0);
    for (i = 0; i < 4; i++) sb_update();
    now_reset();
    t0 = now_seconds();

    while (running) {
        float bright = 1, ang, formed, plasma_in, star_in, title_in;
        int np = 0, starx = -1, stary = -1;

        t = now_seconds() - t0;
        if (t > TEND + 1.2) break;
        if (!shots && skipped()) break;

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
        if (t > TEND) bright = (float)(1 - (t - TEND) / 1.2);

        /* ---- the background ---- */
        if (plasma_in > 0) {
            float ph = (float)t * 1.7f;
            int lo = (int)(64 * (1 - plasma_in));                   /* wash in from the dark end */
            for (i = 0; i < TW; i++)
                cxt[i] = (unsigned char)(((sintab[(int)(i * 2.1f + ph * 90) & 1023]
                                         + sintab[(int)(i * 5.3f - ph * 50) & 1023]) >> 4) + 128);
            for (i = 0; i < TH; i++)
                cyt[i] = (unsigned char)(((sintab[(int)(i * 3.4f - ph * 70) & 1023]
                                         + sintab[(int)(i * 1.3f + ph * 110) & 1023]) >> 4) + 128);
            for (i = 0; i < 256; i++) {
                int v = (sintab[(i * 4) & 1023] + 1024) * 63 / 2048;          /* fold the sum */
                v = v * v / 63;                         /* and bend it dark, leaving thin rims */
                v = lo + v * (64 - lo) / 64;
                v = (int)(v * (1 - 0.40f * title_in));
                pmap[i] = (unsigned char)(P_PLASMA + (v > 63 ? 63 : v));
            }
            ta_plasma(fb, TW, TH, cxt, cyt, pmap);
        } else {
            ta_map(fb, TW * TH, fademap);       /* fade, not clear: the snow leaves comets */
        }

        /* ---- the fir, and the snow going past it ---- */
        ang = (float)t * 0.55f;
        {
            float ca = cosf(ang), sa = sinf(ang);
            int tw = (int)(t * 6) & 7;
            for (i = 0; i < NPT; i++) {
                float x, y, z, rx, rz, d;
                int sx, sy, c;
                if (formed <= 0) break;                 /* the opening is snow alone */
                x = pt[i].sx + (pt[i].tx - pt[i].sx) * formed;
                y = pt[i].sy + (pt[i].ty - pt[i].sy) * formed;
                z = pt[i].sz + (pt[i].tz - pt[i].sz) * formed;
                rx = x * ca - z * sa; rz = x * sa + z * ca;
                d = 3.3f + rz + title_in * 0.45f;       /* it draws back as the words come up */
                if (d < 0.35f) continue;
                sx = TW / 2 + (int)(rx * 340 / d);
                sy = TH / 2 + 18 - (int)(title_in * 66) + (int)(y * 340 / d);
                switch (pt[i].kind) {
                case 1: {               /* a bauble: winks on its own count, brightest in front */
                    int b = 3 + (int)((3.4f - rz) * 0.9f);
                    if (((i / 17 + tw) & 7) < 3) b = 5;
                    if (b < 0) b = 0;
                    if (b > 5) b = 5;
                    c = P_BAUBLE + pt[i].hue * 6 + b;
                    break;
                }
                case 2:                 /* the star */
                    c = P_STAR + 8 + (int)(star_in * 23);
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
                proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = c; np++;
                if (pt[i].kind == 1 || pt[i].kind == 2) {
                    static const signed char o[3][2] = {{-2, 0}, {0, -2}, {-2, -2}};
                    int k;
                    for (k = 0; k < 3; k++) {
                        proj[np * 3] = sx + o[k][0]; proj[np * 3 + 1] = sy + o[k][1];
                        proj[np * 3 + 2] = c; np++;
                    }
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
                b = 15 - (int)(d * 2.1f);
                if (b < 1) b = 1;
                proj[np * 3] = sx; proj[np * 3 + 1] = sy; proj[np * 3 + 2] = P_SNOW + b; np++;
            }
            ta_points(fb, TW, TW - 1, TH - 1, proj, np);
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
                    fb[y * TW + x] = (unsigned char)(P_STAR + 31 - j * 20 / (int)(len + 1));
                }
            }
        }

        /* ---- the title, filled with bars that slide up it ---- */
        if (title_in > 0) {
            int tx = (TW - 256) / 2;
            int ty = (int)(176 + (1 - title_in) * 140);
            int yy = (int)(212 + (1 - title_in) * 200);
            for (i = 0; i < 64; i++) {
                int v = ((int)(t * 110) + i * 5) & 63;
                rowcol[i] = (unsigned char)(P_BAR + v);
            }
            if (ty > 0 && ty + 32 < TH)
                ta_stencil(fb + ty * TW + tx, TW, msk2, 256, 256, 32, rowcol);
            if (yy > 0 && yy + 64 < TH)
                ta_stencil(fb + yy * TW + tx, TW, mskb3, 256, 256, 64, rowcol);
            /* the greet, crawling along under it */
            {
                static const char *g = "     A MERRY CHRISTMAS TO YOU  *  FROM DANDY RADIO CORP  *  "
                                       "GREETINGS TO EVERYONE STILL LISTENING TO TAPES  *  ";
                int len = (int)strlen(g) * 8;
                int x = TW - (int)((t - 16.0 * BAR) * 70);
                while (x < -len) x += len;
                small_text(x, TH - 10, g, P_SNOW + 13);
                small_text(x + len, TH - 10, g, P_SNOW + 13);
            }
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
    memset(back, 0, (size_t)SCR_W * SCR_H);
    vid_present(&full);
    { static unsigned char black[768]; vid_setpal(black); }
}
