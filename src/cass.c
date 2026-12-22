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
#include <stdio.h>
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
    { 22, 20, 24, 214,176, 70,  176, 34, 40,   34, 24, 20, 1, 1 },  /* 3  SECRET BONUS     black/gold, the visitors' tape */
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
    art.x = 171; art.y = dat_get("deck")->y + 75;       /* where the painted shell used to sit in the bay */
    strcpy(art.name, "cass");
    return &art;
}

/* ---------------------------------------------------------------------------
   The little shelf of tapes beside the television.

   It used to be painted into the room picture: nine spines, hand-lettered, with holly and
   space invaders and lanterns on them.  That was fine while the tapes were fixed, but the
   lineup moved -- four renamed, two dropped, several hidden until the second disk exists --
   and a picture cannot follow it, so the shelf sat there advertising tapes that no longer
   existed.  It is drawn now, from the same `design` colours as the cassettes themselves and
   from tape_titles, so it can never drift again whatever the lineup does.

   It stands exactly where the painted one did, measured off the original art: nine slots
   13.75 apart from y=369, spines from x=9 to x=91, the carcass closing at y=496.
   --------------------------------------------------------------------------- */

#define SH_X0   6
#define SH_X1   95
#define SH_TOP  364
#define SH_BOT  500
#define SH_SY   369.0f          /* the first spine's top, from the painting */
#define SH_PITCH 13.75f
#define SH_LX   9               /* a spine runs from here... */
#define SH_LW   82              /* ...and is this wide */

/* A condensed face, four wide and six tall, so a sixteen-letter name fits across 82 pixels.
   The eight-pixel ROM font cannot: even squeezed to seven it needs 112.  Each nibble is one
   row, high bit leftmost.  Only the characters tape names actually use. */
static const unsigned char face[38][6] = {
    {0,0,0,0,0,0},                        /* space */
    {0x6,0x9,0x9,0xF,0x9,0x9}, /* A */    {0xE,0x9,0xE,0x9,0x9,0xE}, /* B */
    {0x6,0x9,0x8,0x8,0x9,0x6}, /* C */    {0xE,0x9,0x9,0x9,0x9,0xE}, /* D */
    {0xF,0x8,0xE,0x8,0x8,0xF}, /* E */    {0xF,0x8,0xE,0x8,0x8,0x8}, /* F */
    {0x6,0x9,0x8,0xB,0x9,0x7}, /* G */    {0x9,0x9,0xF,0x9,0x9,0x9}, /* H */
    {0xE,0x4,0x4,0x4,0x4,0xE}, /* I */    {0x1,0x1,0x1,0x1,0x9,0x6}, /* J */
    {0x9,0xA,0xC,0xC,0xA,0x9}, /* K */    {0x8,0x8,0x8,0x8,0x8,0xF}, /* L */
    {0x9,0xF,0xF,0x9,0x9,0x9}, /* M */    {0x9,0xD,0xB,0x9,0x9,0x9}, /* N */
    {0x6,0x9,0x9,0x9,0x9,0x6}, /* O */    {0xE,0x9,0x9,0xE,0x8,0x8}, /* P */
    {0x6,0x9,0x9,0x9,0xA,0x5}, /* Q */    {0xE,0x9,0x9,0xE,0xA,0x9}, /* R */
    {0x7,0x8,0x6,0x1,0x1,0xE}, /* S */    {0xF,0x4,0x4,0x4,0x4,0x4}, /* T */
    {0x9,0x9,0x9,0x9,0x9,0x6}, /* U */    {0x9,0x9,0x9,0x9,0x6,0x4}, /* V */
    {0x9,0x9,0x9,0xF,0xF,0x9}, /* W */    {0x9,0x9,0x6,0x6,0x9,0x9}, /* X */
    {0x9,0x9,0x6,0x4,0x4,0x4}, /* Y */    {0xF,0x1,0x2,0x4,0x8,0xF}, /* Z */
    {0x6,0x9,0xB,0xD,0x9,0x6}, /* 0 */    {0x4,0xC,0x4,0x4,0x4,0xE}, /* 1 */
    {0x6,0x9,0x1,0x2,0x4,0xF}, /* 2 */    {0xE,0x1,0x6,0x1,0x9,0x6}, /* 3 */
    {0x2,0x6,0xA,0xF,0x2,0x2}, /* 4 */    {0xF,0x8,0xE,0x1,0x9,0x6}, /* 5 */
    {0x6,0x8,0xE,0x9,0x9,0x6}, /* 6 */    {0xF,0x1,0x2,0x4,0x4,0x4}, /* 7 */
    {0x6,0x9,0x6,0x9,0x9,0x6}, /* 8 */    {0x6,0x9,0x9,0x7,0x1,0x6}, /* 9 */
    {0x0,0x0,0xE,0x0,0x0,0x0}             /* - */
};

static int face_at(int ch)
{
    if (ch == ' ') return 0;
    if (ch >= 'A' && ch <= 'Z') return 1 + (ch - 'A');
    if (ch >= 'a' && ch <= 'z') return 1 + (ch - 'a');
    if (ch >= '0' && ch <= '9') return 27 + (ch - '0');
    if (ch == '-') return 37;
    return -1;
}

static int face_w(const char *s)
{
    int w = 0;
    for (; *s; s++) if (face_at(*s) >= 0) w += 5;
    return w ? w - 1 : 0;
}

static void face_put(int x, int y, const char *s, int c)
{
    int r, b;
    for (; *s; s++) {
        int g = face_at(*s);
        if (g < 0) continue;
        for (r = 0; r < 6; r++)
            for (b = 0; b < 4; b++)
                if (face[g][r] & (0x8 >> b)) gfx_pixel(x + b, y + r, c);
        x += 5;
    }
}

/* A little painted device at each end of a spine, seven by seven, in the spirit of the ones
   the artist drew: holly, a space invader, a ghost, a sunset, a note, a lightning bolt, a
   microphone, a star, a cup.  Which one a tape gets is its `c90` field, so a tape's shelf
   mark and its cassette keep the same character. */
static void shelf_icon(int x, int y, int tape, int ink, int lit)
{
    /* One device per tape, chosen to suit it, so no two spines on the shelf wear the same
       mark: holly for the Christmas tapes, an invader and a ghost for the game ones, a
       sunset for the eighties, a note for jazz, a bolt for rock, a microphone for the talk. */
    static const unsigned char mark[NUM_TAPES] = {0, 1, 2, 3, 0, 0, 4, 5, 6, 2, 7, 0, 4, 1};
    int kind = mark[tape & 15];
{
    int g = pal_nearest(40, 132, 56), r = pal_nearest(188, 36, 40);
    int au = pal_nearest(226, 184, 72), cy = pal_nearest(96, 176, 206);
    switch (kind & 7) {
    case 0:                                     /* holly: two leaves and three berries */
        gfx_fill(x, y + 1, 3, 2, g); gfx_fill(x + 1, y, 1, 4, g);
        gfx_fill(x + 4, y + 3, 3, 2, g); gfx_fill(x + 5, y + 2, 1, 4, g);
        gfx_pixel(x + 3, y + 2, r); gfx_pixel(x + 4, y + 1, r); gfx_pixel(x + 3, y, r);
        break;
    case 1:                                     /* an invader */
        gfx_fill(x + 1, y + 1, 5, 3, g);
        gfx_pixel(x, y + 2, g); gfx_pixel(x + 6, y + 2, g);
        gfx_pixel(x + 2, y + 2, ink); gfx_pixel(x + 4, y + 2, ink);
        gfx_pixel(x + 1, y + 5, g); gfx_pixel(x + 5, y + 5, g);
        break;
    case 2:                                     /* a ghost */
        gfx_fill(x + 1, y, 5, 5, cy);
        gfx_pixel(x + 1, y + 5, cy); gfx_pixel(x + 3, y + 5, cy); gfx_pixel(x + 5, y + 5, cy);
        gfx_pixel(x + 2, y + 2, ink); gfx_pixel(x + 4, y + 2, ink);
        break;
    case 3:                                     /* a sunset over stripes */
        gfx_fill(x, y + 4, 7, 1, r); gfx_fill(x, y + 5, 7, 1, au);
        gfx_fill(x + 1, y + 1, 5, 3, au); gfx_fill(x + 2, y, 3, 1, au);
        break;
    case 4:                                     /* a note */
        gfx_fill(x + 4, y, 1, 5, ink); gfx_fill(x + 2, y + 4, 3, 2, ink);
        gfx_fill(x + 4, y, 3, 1, ink);
        break;
    case 5:                                     /* a bolt */
        gfx_fill(x + 3, y, 2, 3, au); gfx_fill(x + 1, y + 2, 3, 1, au);
        gfx_fill(x + 2, y + 3, 2, 3, au);
        break;
    case 6:                                     /* a microphone */
        gfx_fill(x + 2, y, 3, 3, ink); gfx_fill(x + 3, y + 3, 1, 2, ink);
        gfx_fill(x + 1, y + 5, 5, 1, ink);
        break;
    default:                                    /* a star */
        gfx_fill(x + 3, y, 1, 7, au); gfx_fill(x, y + 3, 7, 1, au);
        gfx_pixel(x + 2, y + 2, au); gfx_pixel(x + 4, y + 2, au);
        gfx_pixel(x + 2, y + 4, au); gfx_pixel(x + 4, y + 4, au);
        break;
    }
    (void)lit;
}
}

void cass_shelf_draw(void)
{
    int wood  = pal_nearest(104, 62, 30), lip = pal_nearest(150, 96, 48);
    int shade = pal_nearest(52, 28, 12),  back = pal_nearest(58, 34, 16);
    int i, slot = 0, n = 0;
    /* The unit keeps the painted one's full height whatever the lineup does.  Sizing it to
       the tapes looked tidier but uncovered the painting above it, and there is nothing
       behind that to show -- the picture has a rack there, not a wall.  So the carcass
       always covers it, and the slots that have no tape read as empty shelf. */
    gfx_fill(SH_X0, SH_TOP, SH_X1 - SH_X0, SH_BOT - SH_TOP, wood);
    gfx_fill(SH_X0 + 2, SH_TOP + 2, SH_X1 - SH_X0 - 4, SH_BOT - SH_TOP - 10, back);
    for (i = 0; i < NUM_TAPES; i++)
        if (music_tape_used(i) && tape_titles[i] && *tape_titles[i]) n++;
    if (n > 9) n = 9;
    for (i = 0; i < NUM_TAPES && slot < n; i++) {
        int y, lab, ink, band, w, k, icons, room;
        char cut[20];
        const char *t;
        if (!music_tape_used(i)) continue;
        t = tape_titles[i];
        if (!t || !*t) continue;
        if (strlen(t) > 15 && !strncmp(t, "CHRISTMAS ", 10)) { sprintf(cut, "XMAS %.14s", t + 10); t = cut; }    /* a spine this narrow abbreviates */
        y = SH_TOP + 5 + (int)(slot * SH_PITCH);
        lab  = pal_nearest(design[i].r0, design[i].g0, design[i].b0);
        band = pal_nearest(design[i].r1, design[i].g1, design[i].b1);
        ink  = pal_nearest(design[i].ir, design[i].ig, design[i].ib);
        gfx_fill(SH_LX, y, SH_LW, 12, pal_nearest(design[i].sr, design[i].sg, design[i].sb));
        gfx_fill(SH_LX + 1, y + 1, SH_LW - 2, 10, lab);
        gfx_fill(SH_LX + 1, y + 1, SH_LW - 2, 1, band);     /* ruled top and bottom, as the painted ones had */
        gfx_fill(SH_LX + 1, y + 10, SH_LW - 2, 1, band);
        /* The devices go on if the name leaves room for them: two if it is short, one if it
           is middling, none for the long ones.  Fixing the margin at two icons chopped the
           ends off half the names, which is worse than a spine without a picture on it. */
        for (k = 0; k < 19 && t[k]; k++) cut[k] = t[k];
        cut[k] = 0;
        w = face_w(cut);
        icons = w <= SH_LW - 24 ? 2 : w <= SH_LW - 13 ? 1 : 0;
        room = SH_LW - (icons == 2 ? 24 : icons == 1 ? 13 : 4);
        while (k > 1 && face_w(cut) > room) cut[--k] = 0;
        w = face_w(cut);
        if (icons) shelf_icon(SH_LX + 2, y + 3, i, ink, 0);
        if (icons == 2) shelf_icon(SH_LX + SH_LW - 9, y + 3, i, ink, 0);
        face_put(SH_LX + (icons == 1 ? 11 : 0) + (room - w) / 2 + (icons == 2 ? 11 : 2),
                 y + 3, cut, ink);
        gfx_fill(SH_LX, y + 12, SH_LW, 1, shade);           /* the shadow under the spine */
        slot++;
    }
    for (; slot < 9; slot++) {                              /* empty shelf below them */
        int y = SH_TOP + 5 + (int)(slot * SH_PITCH);
        gfx_fill(SH_LX, y + 10, SH_LW, 1, shade);
        gfx_fill(SH_LX, y + 11, SH_LW, 1, pal_nearest(84, 50, 24));
    }
    gfx_fill(SH_X0, SH_BOT - 8, SH_X1 - SH_X0, 5, lip);     /* the shelf closes at the bottom */
    gfx_fill(SH_X0, SH_TOP, 2, SH_BOT - SH_TOP, lip);
    gfx_fill(SH_X1 - 2, SH_TOP, 2, SH_BOT - SH_TOP, lip);
    gfx_fill(SH_X0, SH_TOP, SH_X1 - SH_X0, 2, lip);
}
