/* The cassette shells, drawn rather than painted.
 *
 * There was one shell in the data file -- two 217x110 images, lit and unlit, 19,362 bytes
 * packed -- and every tape in the rack wore it.  The owner's references are twenty real
 * cassettes from the seventies and eighties, and the point of them is the variety: black,
 * orange, grey, cream, clear and green shells, labels in olive and teal and concentric
 * rings, side letters in circles or boxes, C-60 and C-90, ruled writing lines, screws in the
 * corners.  Painting fourteen of those would have cost something like 135 KB.  Drawn here
 * they cost the length of this file, and the shell is built once when the tape changes.
 *
 * The brands in the references are trademarks, so none of them appears: the marks are the
 * house brand, or invented, in the manner of the originals rather than copied from them.
 */
#include <string.h>
#include "xmas.h"

#define CW 217
#define CH 110

static unsigned char buf[CW * CH];
static Asset art;
static int built_tape = -2, built_lit = -1;

/* Each tape's shell.  shell: the plastic.  l0/l1: the label's ground and its band.  ink: the
   printing.  style 0 plain ruled, 1 a band across the top, 2 concentric rings round the hubs,
   3 stripes behind the window, 4 a clear shell with the reels showing. */
static const struct {
    unsigned char sr, sg, sb, r0, g0, b0, r1, g1, b1, ir, ig, ib, style, c90;
} design[NUM_TAPES] = {
    /* One shell per tape, by index.  The names here are the live ones in tape_titles; four
       tapes were renamed and two dropped on 15 Dec 2026, and these comments drifted out of
       step with them.  The dropped pair keep their rows so no index moves. */
    { 28, 26, 30, 236,230,206,  150, 30, 36,  30, 28, 26, 0, 0 },   /* 0  CHRISTMAS MIX     cream/red */
    {222,108, 34, 240,234,214,   32, 70,140,  26, 24, 22, 3, 1 },   /* 1  8-BIT ARCADE     orange */
    { 34, 34, 40, 198,206,212,   22, 92,164,  24, 24, 28, 2, 0 },   /* 2  CHRISTMAS 16-BIT grey/blue */
    { 24, 22, 34,  40, 34, 70,  216, 62,150,  236,232,240, 3, 1 },  /* 3  CHRISTMAS 80s    dark/magenta */
    {150, 28, 30, 226,206,140,  170, 32, 34,  40, 30, 24, 1, 0 },   /* 4  (dropped)        red/gold -- kept so no index moves */
    {214,206,186, 236,232,214,   28,104, 78,  32, 30, 26, 0, 0 },   /* 5  (dropped)        cream   -- kept so no index moves */
    { 26, 26, 28, 196,170, 70,   30, 30, 34,  28, 26, 24, 1, 1 },   /* 6  XMAS JAZZ        black/gold */
    { 30, 28, 30, 180, 36, 32,   28, 26, 28,  236,230,224, 3, 0 },  /* 7  XMAS ROCK        black/red */
    {232,228,216, 240,238,228,   60,120,180,  34, 34, 36, 0, 0 },   /* 8  XMAS TALK        white */
    { 40, 44, 52,  70,150,190,  236,232,214,  24, 26, 30, 2, 1 },   /* 9  BONUS STAGE      teal */
    {198,186,160, 220,214,186,  150, 44, 40,  40, 36, 30, 1, 0 },   /* 10 PLAYER TWO       beige */
    {186,196,204, 232,236,238,   40, 90,150,  30, 32, 36, 4, 0 },   /* 11 PLAYER THREE     clear */
    { 32, 86, 48, 226,232,214,   34,110, 56,  26, 30, 26, 2, 1 },   /* 12 SLEIGH BELLS     green */
    { 36, 34, 38, 226,206, 60,   32, 30, 32,  28, 26, 24, 3, 0 },   /* 13 PLAYER ONE       yellow/black */
};

static void box(int x, int y, int w, int h, int c)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > CW) w = CW - x;
    if (y + h > CH) h = CH - y;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) buf[(y + j) * CW + x + i] = (unsigned char)c;
}
static void ring(int cx, int cy, int r, int c)
{
    int x, y;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++) {
            int d = x * x + y * y;
            if (d <= r * r && d >= (r - 2) * (r - 2) &&
                cx + x >= 0 && cy + y >= 0 && cx + x < CW && cy + y < CH)
                buf[(cy + y) * CW + cx + x] = (unsigned char)c;
        }
}
static void disc(int cx, int cy, int r, int c)
{
    int x, y;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++)
            if (x * x + y * y <= r * r && cx + x >= 0 && cy + y >= 0 && cx + x < CW && cy + y < CH)
                buf[(cy + y) * CW + cx + x] = (unsigned char)c;
}

const Asset *cass_art(int tape, int lit)
{
    int sh, l0, l1, ink, hi, lo, win, i, st;
    if (tape < 0) tape = 0;
    if (tape >= NUM_TAPES) tape = NUM_TAPES - 1;
    if (tape == built_tape && lit == built_lit) return &art;
    built_tape = tape; built_lit = lit;
    st = design[tape].style;

    sh  = pal_nearest(design[tape].sr, design[tape].sg, design[tape].sb);
    hi  = pal_nearest(design[tape].sr / 2 + 128, design[tape].sg / 2 + 128, design[tape].sb / 2 + 128);
    lo  = pal_nearest(design[tape].sr / 2, design[tape].sg / 2, design[tape].sb / 2);
    l0  = pal_nearest(design[tape].r0, design[tape].g0, design[tape].b0);
    l1  = pal_nearest(design[tape].r1, design[tape].g1, design[tape].b1);
    ink = pal_nearest(design[tape].ir, design[tape].ig, design[tape].ib);
    /* the window: black when the deck is cold, amber when the lamp behind it is on */
    win = lit ? pal_nearest(190, 120, 40) : PAL_BLACK;

    memset(buf, 0, sizeof buf);
    /* Shell coordinates, taken from the hotspots rather than guessed: the door window shows
       only y 21..93 of the shell, the paper label sits at 13,10 and is 190x34, and the two hub
       openings are centred at 60,55 and 157,55.  Anything outside that strip is never seen
       through a closed door, so there is no point drawing a foot or corner screws. */
    box(0, 0, CW, CH, sh);                              /* the plastic */
    box(0, 18, CW, 2, hi);                              /* a moulding line catching the light */
    box(0, 92, CW, 2, lo);

    box(13, 10, 190, 34, l0);                           /* the paper label's ground */
    if (st == 1) box(13, 10, 190, 9, l1);               /* a band across the top of it */
    if (st == 3) { box(13, 12, 190, 3, l1); box(13, 38, 190, 3, l1); }   /* stripes */
    if (st == 2) { box(13, 10, 190, 34, l0); box(13, 24, 190, 6, l1); }  /* a centre rule */
    box(13, 43, 190, 1, ink);

    box(40, 46, 137, 26, PAL_BLACK);                    /* the tape, dark behind the hubs */
    /* The lamp is behind the tape, not in front of it: what you see through the slot is the
       ribbon lit from the back, so it stays dark with the glow escaping round its edges. */
    box(78, 48, 61, 22, win);
    box(80, 51, 57, 16, pal_nearest(44, 30, 22));       /* the ribbon itself */
    box(80, 51, 57, 1, lit ? pal_nearest(150, 96, 36) : PAL_DGRAY);
    if (st == 4) box(80, 51, 57, 16, pal_nearest(96, 74, 56));    /* a clear shell: tape shows */

    for (i = 0; i < 2; i++) {                           /* the two hub openings */
        int cx = i ? 157 : 60;
        disc(cx, 55, 21, PAL_BLACK);
        disc(cx, 55, 19, win);
        if (st == 2) ring(cx, 55, 25, l1);              /* concentric rings round the hubs */
    }
    box(0, 74, CW, 1, lo);                              /* the lip below the window */
    art.pix = buf;
    art.w = CW; art.h = CH;
    art.px = art.py = 0;
    art.x = 171; art.y = 225;       /* where the painted shell used to sit in the bay */
    strcpy(art.name, "cass");
    return &art;
}
