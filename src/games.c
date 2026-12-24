/* Dandy Entertainment System - the built-in cartridges played on the TV.
 * Original Christmas games in four classic genres:
 *   SANTA'S SNOW DASH  side-scrolling platformer (10 levels, two of them under water; its own music)
 *   PRESENT STACK      falling-block puzzle
 *   COOKIE MAZE        maze chase
 *   SNOWBALL STORM     inertia shooter
 * Rendered into a 256x224 frame (NES resolution), shown 2x in a TV overlay
 * and scaled onto the room's TV. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "xmas.h"

#define GW 256
#define GH 224
#define SX 144
#define SY 88

extern unsigned char rom_font8[256 * 8];

/* 16-colour cartridge palette, lives in the TV palette slots */
enum { K, NIGHT, SKY, WHT, LGR, RED, DRED, GRN, DGRN, BRN, SKIN, YEL, ORG, BLU, CYN, PUR };
#define C(n) (PAL_TV0 + (n))
static const unsigned char gpal[48] = {
    0, 0, 0,  18, 22, 70,  92, 148, 252,  252, 252, 252,  176, 180, 196,  220, 40, 20,  130, 20, 10,
    20, 170, 40,  0, 84, 24,  140, 82, 30,  252, 190, 150,  248, 216, 20,  248, 124, 30,  30, 90, 240,
    90, 210, 252,  150, 70, 210 };

static unsigned char fb[GW * GH];
static int is_open = 0, has_frame = 0, game = -1, menu_sel = 0, paused = 0;
static double acc = 0;
static unsigned long fno = 0;
static int kl, kr, ku, kd, ka, kb, kst;           /* held */
static int pl_, pr_, pu_, pd_, pa_, pb_;          /* pressed this frame */
static int okl, okr, oku, okd, oka, okb;
static unsigned char cmap[128];

static const char *titles[4] = {"SANTA BRO", "CATCH THE PRESENTS", "BUILD A SNOWMAN", "JINGLE KEYS"};
#define N_ITEMS 4
static const char *item_title(int i) { return titles[i]; }
static int menu_y(int i) { return 72 + i * 24; }
static unsigned char oks[128];
static int anykey, lastkey, idle;      /* any new key this frame, which one, frames since the last key */

static int rnd(int n) { return rand() % n; }

/* ------------------------------------------------------------ draw ---- */
static void gclear(int c) { memset(fb, C(c), sizeof fb); }
static void gpix(int x, int y, int c) { if ((unsigned)x < GW && (unsigned)y < GH) fb[y * GW + x] = C(c); }
static void gfill(int x, int y, int w, int h, int c)
{
    int i;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > GW) w = GW - x;
    if (y + h > GH) h = GH - y;
    if (w <= 0 || h <= 0) return;
    for (i = 0; i < h; i++) memset(fb + (y + i) * GW + x, C(c), w);
}
static void gline(int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy, e2;
    for (;;) {
        gpix(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void gdisc(int cx, int cy, int r, int c)
{
    int x, y;
    for (y = -r; y <= r; y++) for (x = -r; x <= r; x++) if (x * x + y * y <= r * r + r) gpix(cx + x, cy + y, c);
}
static void gtext(int x, int y, const char *s, int c)
{
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font8 + (unsigned char)*s * 8;
        int r, b;
        for (r = 0; r < 8; r++) for (b = 0; b < 8; b++) if (g[r] & (0x80 >> b)) gpix(x + b, y + r, c);
    }
}
static void gtexts(int x, int y, const char *s, int c) { gtext(x + 1, y + 1, s, K); gtext(x, y, s, c); }
static void gtextc(int y, const char *s, int c) { gtexts((GW - (int)strlen(s) * 8) / 2, y, s, c); }

/* character-art sprites: '.' transparent, letters map to palette */
static void gspr(const char **rows, int w, int h, int x, int y, int flip)
{
    int i, j;
    for (i = 0; i < h; i++)
        for (j = 0; j < w; j++) {
            char ch = rows[i][flip ? w - 1 - j : j];
            if (ch != '.') gpix(x + j, y + i, cmap[(int)ch]);
        }
}
/* body rows (from 'split') drawn twice as tall: the "big" power-up form */
static void gspr_tall(const char **rows, int w, int h, int split, int x, int y, int flip)
{
    int i, j, yy = y;
    for (i = 0; i < h; i++) {
        int rep = i >= split ? 2 : 1, k;
        for (k = 0; k < rep; k++, yy++)
            for (j = 0; j < w; j++) {
                char ch = rows[i][flip ? w - 1 - j : j];
                if (ch != '.') gpix(x + j, yy, cmap[(int)ch]);
            }
    }
}

/* optional cartridge art from XMAS.DAT (nes_* assets); NULL -> built-in character art */
static const Asset *nes_art(const char *name, int frame)
{
    char nm[24];
    if (frame >= 0) sprintf(nm, "nes_%s_%02d", name, frame); else sprintf(nm, "nes_%s", name);
    return dat_find(nm);
}
static void gasset(const Asset *a, int x, int y, int flip)
{
    int i, j;
    for (i = 0; i < a->h; i++)
        for (j = 0; j < a->w; j++) {
            unsigned char c = a->pix[i * a->w + (flip ? a->w - 1 - j : j)];
            if (c && (unsigned)(x + j) < GW && (unsigned)(y + i) < GH) fb[(y + i) * GW + x + j] = c;
        }
}

static void init_cmap(void)
{
    cmap['K'] = K; cmap['N'] = NIGHT; cmap['A'] = SKY; cmap['W'] = WHT; cmap['L'] = LGR; cmap['R'] = RED;
    cmap['D'] = DRED; cmap['G'] = GRN; cmap['g'] = DGRN; cmap['B'] = BRN; cmap['S'] = SKIN; cmap['Y'] = YEL;
    cmap['O'] = ORG; cmap['U'] = BLU; cmap['C'] = CYN; cmap['P'] = PUR;
}

/* ---- original character art ---- */
static const char *santa_a[16] = {
    "......RRRRR.....", ".....RRRRRRRWW..", "....WWWWWWWW.WW.", "....SSKSSSKS....",
    "....SSSSSSSSS...", "...WWWSSOSSWWW..", "...WWWWWWWWWWW..", "....WWWWWWWWW...",
    "..RRRWWWWWWWRR..", ".RRRRRRWWRRRRRR.", ".SSRRRRRRRRRRSS.", "..KKKKKYYKKKKK..",
    "..RRRRRRRRRRRR..", "..RRRRR..RRRRR..", ".KKKKK....KKKKK.", ".KKKKK....KKKKK."};
static const char *santa_b[16] = {
    "......RRRRR.....", ".....RRRRRRRWW..", "....WWWWWWWW.WW.", "....SSKSSSKS....",
    "....SSSSSSSSS...", "...WWWSSOSSWWW..", "...WWWWWWWWWWW..", "....WWWWWWWWW...",
    "..RRRWWWWWWWRR..", ".RRRRRRWWRRRRRR.", ".SSRRRRRRRRRRSS.", "..KKKKKYYKKKKK..",
    "...RRRRRRRRRR...", "....RRRRRRRR....", "...KKKKKKKKK....", "..KKKK...KKKK..."};
static const char *santa_j[16] = {
    "......RRRRR..SS.", ".....RRRRRRRWSS.", "....WWWWWWWW.RR.", "....SSKSSSKS.RR.",
    "....SSSSSSSSSRR.", "...WWWSSOSSWWRR.", "...WWWWWWWWWWR..", "....WWWWWWWWW...",
    "..RRRWWWWWWWRR..", ".RRRRRRWWRRRRR..", ".SSRRRRRRRRRRR..", "..KKKKKYYKKKKK..",
    "..RRRRRRRRRRRR..", ".RRRRR....RRRRR.", "KKKKK......KKKK.", "KKKK........KKK."};
static const char *snowman_a[16] = {
    "......KKKK......", "......KKKK......", ".....KKKKKK.....", ".....WWWWWW.....",
    "....WKKWWKKW....", "....WWKWWKWW....", "....WWWOOWWW....", ".....RRRRRR.....",
    "...BWWWWWWWWB...", "..B.WWWKWWWW.B..", "...WWWWWWWWWW...", "...WWWWKWWWWW...",
    "...WWWWWWWWWW...", "....WWWWWWWW....", ".....WWWWWW.....", "................"};
static const char *snowman_b[16] = {
    "................", "......KKKK......", "......KKKK......", ".....KKKKKK.....",
    ".....WWWWWW.....", "....WKKWWKKW....", "....WWKWWKWW....", "....WWWOOWWW....",
    "..B..RRRRRR..B..", "...BWWWWWWWWB...", "....WWWKWWWW....", "...WWWWWWWWWW...",
    "...WWWWKWWWWW...", "...WWWWWWWWWW...", "....WWWWWWWW....", ".....WWWWWW....."};
static const char *penguin_a[16] = {
    "................", "......KKKK......", ".....KKKKKK.....", "....KKWKKWKK....",
    "....KKKOOKKK....", "....KKWWWWKK....", "...KKWWWWWWKK...", "..KKKWWWWWWKKK..",
    "..KK.WWWWWW.KK..", "....KWWWWWWK....", "....KWWWWWWK....", "....KRRRRRRK....",
    "....KKWWWWKK....", ".....KKKKKK.....", "....OOO..OOO....", "................"};
static const char *cocoa[16] = {
    "....W...W.......", ".....W...W......", "....W...W.......", ".....W...W......",
    "................", "..WWWWWWWWWW....", "..WBBBBBBBBW....", "..WBBBBBBBBWWW..",
    "..WRRRRRRRRW..W.", "..WWRWWRWWRW..W.", "..WRRRRRRRRW..W.", "..WWRWWRWWRWWW..",
    "..WRRRRRRRRW....", "...WWWWWWWW.....", "....WWWWWW......", "................"};

/* The fire flower: a poinsettia, red petals and a gold centre on a green stalk. */
static const char *flower[16] = {
    "................", "................", "......RRRR......", ".....RRRRRR.....",
    "....RRYYYYRR....", "....RRYWWYRR....", "....RRYWWYRR....", "....RRYYYYRR....",
    ".....RRRRRR.....", "......RRRR......", ".......gg.......", "......gggg......",
    ".....gg..gg.....", "....gg....gg....", ".......gg.......", "................"};

/* The starman: a five-pointed star with a face, the top of our tree come loose. */
static const char *starman[16] = {
    ".......WW.......", "......WYYW......", "......WYYW......", ".....WYYYYW.....",
    "WWWWWYYYYYYWWWWW", ".WYYYYYYYYYYYYW.", "..WYYKYYYYKYYW..", "...WYYYYYYYYW...",
    "....WYYYYYYW....", "....WYYYYYYW....", "...WYYWWWWYYW...", "...WYYW..WYYW...",
    "..WYYW....WYYW..", "..WYW......WYW..", "..WW........WW..", "................"};

/* The extra life: a green mushroom, the one you chase rather than catch. */
static const char *oneup[16] = {
    "................", "....WWWWWWWW....", "..WWGGGGGGGGWW..", "..WGGWWGGWWGGW..",
    ".WGGWWWGGWWWGGW.", ".WGGWWWGGWWWGGW.", "WGGGGWWGGWWGGGGW", "WGGGGGGGGGGGGGGW",
    "WWGGGGGGGGGGGGWW", "..WWWWWWWWWWWW..", "..WSSWWSSWWSSW..", "..WSSWWSSWWSSW..",
    "..WSSSSSSSSSSW..", "...WSSSSSSSSW...", "....WWWWWWWW....", "................"};

/* A packed snowball, thrown. */
static const char *ball8[8] = {
    "..WWWW..", ".WWWWWW.", "WWWWLWWW", "WWWLLWWW", "WWWWLWWW", "WWWWWWWW", ".WWWWWW.", "..WWWW.."};

/* ------------------------------------------------------------ input ---- */
static void read_pad(void)
{
    kl = KEYD(SC_LEFT); kr = KEYD(SC_RIGHT); ku = KEYD(SC_UP); kd = KEYD(SC_DOWN);
    ka = KEYD(SC_Z) || KEYD(SC_SPACE); kb = KEYD(SC_X) || KEYD(SC_CTRL) || KEYD(SC_ALT);
    kst = KEYD(SC_ENTER);
    pl_ = kl && !okl; pr_ = kr && !okr; pu_ = ku && !oku; pd_ = kd && !okd; pa_ = ka && !oka; pb_ = kb && !okb;
    okl = kl; okr = kr; oku = ku; okd = kd; oka = ka; okb = kb;
    {
        int i;
        anykey = 0;
        for (i = 2; i < 0x59; i++) {
            int d = KEYD(i);
            if (d && !oks[i] && i != SC_ENTER) { anykey = 1; lastkey = i; }
            oks[i] = (unsigned char)d;
        }
        for (i = 0; i < 128; i++) key_hit[i] = 0;
        if (anykey || kl || kr) idle = 0; else if (idle < 100000) idle++;
    }
}

/* ================================================== CARTRIDGE MUSIC ====
 * Two pulse voices, a triangle bass and noise drums, like the console it imitates.
 * A tune is four strings, one token per eighth note: a note (letter + octave, lower
 * case = sharp), "--" to hold, ".." for a rest; the drum string has one character per
 * eighth (k kick, s snare, h hat).  All tunes are original.  While the platformer is
 * on, the tape deck's music waits (see audio.c). */
typedef struct { const char *lead, *harm, *bass, *drum; short bpm, loop; } Tune;
enum { MU_VILLAGE, MU_CAVE, MU_ROOF, MU_LAKE, MU_STORM, MU_CLEAR, MU_DIE, MU_OVER, MU_WIN, MU_SEA };
static const Tune tunes[] = {
    {   /* village: bright and bouncy */
        "E5 G5 C6 G5 E5 G5 A5 G5 F5 A5 C6 A5 F5 A5 G5 -- E5 G5 C6 G5 E5 G5 A5 B5 C6 -- G5 -- E5 -- .. .. "
        "D5 F5 A5 F5 D5 F5 G5 F5 E5 G5 B5 G5 E5 G5 A5 -- F5 A5 C6 A5 G5 B5 D6 B5 C6 -- E6 -- C6 -- .. ..",
        ".. E4 .. E4 .. E4 .. E4 .. F4 .. F4 .. F4 .. D4 .. E4 .. E4 .. E4 .. E4 .. E4 .. E4 .. .. .. .. "
        ".. F4 .. F4 .. F4 .. F4 .. G4 .. G4 .. E4 .. E4 .. F4 .. F4 .. G4 .. G4 .. E4 .. G4 .. E4 .. ..",
        "C3 .. G3 .. C3 .. G3 .. F3 .. C3 .. F3 .. G3 .. C3 .. G3 .. C3 .. G3 .. C3 .. G3 .. C3 G3 C3 .. "
        "D3 .. A3 .. D3 .. A3 .. E3 .. B3 .. A3 .. E3 .. F3 .. C3 .. G3 .. D3 .. C3 .. G3 .. C3 .. .. ..",
        "khshkhsh", 150, 1 },
    {   /* cavern: slow, minor, with an echo */
        "A4 -- C5 -- E5 -- C5 -- B4 -- D5 -- E5 -- .. .. A4 -- C5 -- E5 -- A5 -- G5 -- E5 -- D5 -- .. .. "
        "F4 -- A4 -- C5 -- A4 -- E4 -- g4 -- B4 -- .. .. A4 C5 E5 A5 G5 E5 D5 B4 A4 -- -- -- .. .. .. ..",
        NULL,
        "A2 -- -- -- E3 -- -- -- G2 -- -- -- E3 -- -- -- A2 -- -- -- E3 -- -- -- C3 -- -- -- G2 -- -- -- "
        "F2 -- -- -- C3 -- -- -- E2 -- -- -- B2 -- -- -- A2 -- E3 -- A2 -- E3 -- A2 -- -- -- .. .. .. ..",
        "k...h...", 112, 1 },
    {   /* rooftops: a walking bass under a skipping tune */
        "F5 .. A5 C6 .. A5 F5 .. G5 .. a5 D6 .. a5 G5 .. A5 .. C6 F6 .. C6 A5 .. G5 -- E5 -- C5 -- .. .. "
        "F5 .. A5 C6 .. A5 F5 .. D5 .. F5 A5 .. F5 D5 .. G5 .. a5 D6 C6 a5 G5 E5 F5 -- -- -- .. .. C5 E5",
        ".. .. A4 .. .. A4 .. .. .. .. a4 .. .. a4 .. .. .. .. A4 .. .. A4 .. .. .. .. G4 .. .. G4 .. .. "
        ".. .. A4 .. .. A4 .. .. .. .. F4 .. .. F4 .. .. .. .. a4 .. .. G4 .. .. .. .. A4 .. .. .. .. ..",
        "F3 A3 C4 A3 F3 A3 C4 A3 G3 a3 D4 a3 G3 a3 D4 a3 F3 A3 C4 A3 F3 A3 C4 A3 C3 E3 G3 E3 C3 E3 G3 a3 "
        "F3 A3 C4 A3 F3 A3 C4 A3 D3 F3 A3 F3 D3 F3 A3 F3 G3 a3 D4 a3 C3 E3 G3 a3 F3 -- C3 -- F3 -- .. ..",
        "k.hsk.hs", 132, 1 },
    {   /* frozen lake: a skating waltz (six eighths to the bar) */
        "f5 -- A5 -- D6 -- c6 -- B5 -- A5 -- G5 -- B5 -- E6 -- D6 -- c6 -- A5 -- "
        "f5 -- A5 -- D6 -- E6 -- D6 -- B5 -- A5 -- G5 -- E5 -- D5 -- -- -- .. ..",
        ".. .. f4 .. f4 .. .. .. E4 .. E4 .. .. .. B3 .. B3 .. .. .. c4 .. c4 .. "
        ".. .. f4 .. f4 .. .. .. B3 .. B3 .. .. .. c4 .. c4 .. .. .. f4 .. f4 ..",
        "D3 -- A3 -- A3 -- A2 -- E3 -- E3 -- G2 -- D3 -- D3 -- A2 -- E3 -- E3 -- "
        "D3 -- A3 -- A3 -- G2 -- D3 -- D3 -- A2 -- E3 -- E3 -- D3 -- A3 -- D3 --",
        "k.h.h.", 138, 1 },
    {   /* blizzard and the last run: driving, minor */
        "E5 E5 G5 E5 B5 E5 G5 E5 D5 D5 f5 D5 A5 D5 f5 D5 C5 C5 E5 C5 G5 C5 E5 G5 B4 d5 f5 B5 A5 f5 d5 B4 "
        "E5 G5 B5 E6 D6 B5 G5 E5 C5 E5 G5 C6 B5 G5 E5 C5 A4 C5 E5 A5 G5 f5 E5 d5 E5 -- -- -- B4 -- E5 --",
        NULL,
        "E3 E3 E3 E3 E3 E3 E3 E3 D3 D3 D3 D3 D3 D3 D3 D3 C3 C3 C3 C3 C3 C3 C3 C3 B2 B2 B2 B2 B2 B2 B2 B2 "
        "E3 E3 E3 E3 E3 E3 E3 E3 C3 C3 C3 C3 C3 C3 C3 C3 A2 A2 A2 A2 B2 B2 B2 B2 E3 -- -- -- B2 -- E3 --",
        "k.s.k.ss", 160, 1 },
    { "C5 E5 G5 C6 E6 G6 E6 G6 C7 -- -- -- .. ..", NULL, "C3 -- G3 -- C4 -- G3 -- C4 -- -- -- .. ..", "k.k.k.k.s...", 200, 0 },   /* level clear */
    { "B4 .. F5 .. F5 E5 D5 C5 -- .. .. ..", NULL, "G2 .. .. .. G2 .. .. C2 -- .. .. ..", "s...........", 150, 0 },                      /* lost a life */
    { "C5 -- G4 -- E4 -- A4 B4 A4 g4 -- -- .. ..", NULL, "C3 -- -- -- G2 -- F2 -- -- E2 -- -- .. ..", "..............", 100, 0 },        /* game over */
    { "C5 E5 G5 C6 -- G5 C6 E6 -- C6 E6 G6 -- -- E6 G6 C7 -- -- -- G6 -- C7 -- -- -- .. ..",
      ".. C5 E5 G5 -- E5 G5 C6 -- G5 C6 E6 -- -- C6 E6 G6 -- -- -- E6 -- G6 -- -- -- .. ..",
      "C3 -- G3 -- C3 -- G3 -- C3 -- G3 -- F3 -- G3 -- C3 -- G3 -- C3 -- C3 -- -- -- .. ..", "k.s.k.s.k.s.k.s.k.s.kkss....", 168, 0 },                        /* you saved Christmas */
    {   /* under water: a slow, floating waltz */
        "C5 -- F5 -- A5 -- G5 -- F5 -- E5 -- D5 -- G5 -- a5 -- A5 -- G5 -- F5 -- "
        "C5 -- F5 -- A5 -- C6 -- a5 -- G5 -- A5 -- F5 -- D5 -- F5 -- -- -- .. ..",
        ".. .. A4 .. A4 .. .. .. G4 .. G4 .. .. .. a4 .. a4 .. .. .. A4 .. A4 .. "
        ".. .. A4 .. A4 .. .. .. G4 .. G4 .. .. .. F4 .. F4 .. .. .. A4 .. A4 ..",
        "F3 -- -- -- C3 -- C3 -- -- -- G3 -- G3 -- -- -- D3 -- F3 -- -- -- C3 -- "
        "F3 -- -- -- C3 -- C3 -- -- -- E3 -- D3 -- -- -- a2 -- F3 -- C3 -- F3 --",
        "h.....", 116, 1 },
};
static int mus_tune = -1, mus_step = -1, mus_done = 0, mus_fast = 0;
static float mus_left = 0, mus_nz_amp = 0, mus_nz_dec = 0, mus_nz_val = 0;
static int mus_nz_hold = 1, mus_nz_cnt = 0;
static unsigned mus_seed = 0x2026;
static struct { float ph, inc, amp, dec; } mv[3];

static void mus_set(int t) { if (t != mus_tune) { mus_tune = t; mus_step = -1; mus_left = 0; mus_done = 0; mv[0].amp = mv[1].amp = mv[2].amp = mus_nz_amp = 0; } }
static int mus_tok(const char *s, int i, float *hz)     /* 0 rest, 1 note, 2 hold */
{
    static const signed char semi[7] = {9, 11, 0, 2, 4, 5, 7};      /* A B C D E F G */
    int n = ((int)strlen(s) + 1) / 3, c, sharp;
    s += (i % n) * 3;
    if (s[0] == '.') return 0;
    if (s[0] == '-') return 2;
    c = s[0]; sharp = c >= 'a';
    if (sharp) c -= 32;
    if (c < 'A' || c > 'G') return 0;
    *hz = 440.0f * powf(2.0f, (semi[c - 'A'] + sharp - 9 + (s[1] - '4') * 12) / 12.0f);
    return 1;
}
static void mus_note(int v, const char *s, int step, float amp, float dec, int rate)
{
    float hz = 0;
    int k = mus_tok(s, step, &hz);
    if (k == 1) { mv[v].inc = hz / rate; mv[v].amp = amp; mv[v].dec = dec; }
    else if (k == 0) mv[v].amp = 0;
}
/* The Dandy PC's adventure borrows this little synthesiser for its title music, so the
   notes and the drum pattern are written the same way there. */
static Tune ext_tune;
static int ext_on = 0;
void gmus_play(const char *lead, const char *harm, const char *bass, const char *drum, int bpm, int loop)
{
    ext_tune.lead = lead; ext_tune.harm = harm; ext_tune.bass = bass; ext_tune.drum = drum;
    ext_tune.bpm = (short)bpm; ext_tune.loop = (short)loop;
    mus_step = -1; mus_left = 0; mus_done = 0; mus_fast = 0;
    mv[0].amp = mv[1].amp = mv[2].amp = 0; mus_nz_amp = 0;
    ext_on = 1;
}
void gmus_stop(void) { ext_on = 0; mv[0].amp = mv[1].amp = mv[2].amp = 0; mus_nz_amp = 0; }

/* While the game screen is open the tape deck waits (the platformer has music of its own). */
int games_music_on(void) { return is_open || ext_on; }
void games_music_render(float *L, float *R, int frames, int rate)
{
    const Tune *t;
    int i, v;
    if (ext_on) { if (mus_done) return; t = &ext_tune; }
    else {
        if (!is_open || mus_tune < 0 || mus_done || paused) return;
        t = &tunes[mus_tune];
    }
    for (i = 0; i < frames; i++) {
        float o;
        if (mus_left <= 0) {
            int n = ((int)strlen(t->lead) + 1) / 3;
            mus_step++;
            if (mus_step >= n) { if (t->loop) mus_step = 0; else { mus_done = 1; return; } }
            mus_left += rate * 30.0f / (t->bpm * (mus_fast ? 1.3f : 1.0f));
            {float hz; if(mus_tok(t->lead,mus_step,&hz)==1 || mus_tok(t->bass,mus_step,&hz)==1)note_emit(i);}
            mus_note(0, t->lead, mus_step, 0.15f, 0.99992f, rate);
            if (t->harm) mus_note(1, t->harm, mus_step, 0.085f, 0.9999f, rate);
            else if (mus_step > 0) mus_note(1, t->lead, mus_step - 1, 0.06f, 0.99985f, rate);     /* echo */
            mus_note(2, t->bass, mus_step, 0.22f, 0.99993f, rate);
            switch (t->drum[mus_step % (int)strlen(t->drum)]) {
            case 'k': mus_nz_amp = 0.30f; mus_nz_dec = 0.9982f; mus_nz_hold = 14; break;
            case 's': mus_nz_amp = 0.20f; mus_nz_dec = 0.9990f; mus_nz_hold = 3; break;
            case 'h': mus_nz_amp = 0.07f; mus_nz_dec = 0.9960f; mus_nz_hold = 1; break;
            }
        }
        mus_left -= 1;
        o = 0;
        for (v = 0; v < 3; v++) {
            if (mv[v].amp < 0.002f) continue;
            mv[v].ph += mv[v].inc; if (mv[v].ph >= 1) mv[v].ph -= 1;
            if (v == 2) o += (mv[v].ph < 0.5f ? 4 * mv[v].ph - 1 : 3 - 4 * mv[v].ph) * mv[v].amp;
            else o += (mv[v].ph < (v ? 0.5f : 0.25f) ? mv[v].amp : -mv[v].amp);
            mv[v].amp *= mv[v].dec;
        }
        if (mus_nz_amp > 0.002f) {
            if (++mus_nz_cnt >= mus_nz_hold) { mus_nz_cnt = 0; mus_seed = mus_seed * 1103515245u + 12345u; mus_nz_val = ((mus_seed >> 16) & 255) / 127.5f - 1; }
            o += mus_nz_val * mus_nz_amp; mus_nz_amp *= mus_nz_dec;
        }
        o *= 0.55f;                 /* about as loud as a tape */
        L[i] += o; R[i] += o;
    }
}

/* ================================================== SANTA'S SNOW DASH ==== */
#define LW 180
#define LH 14
enum { T_EMPTY, T_GROUND, T_BRICK, T_GIFT, T_GIFTP, T_USED, T_STONE, T_CHL, T_CHR, T_CHTL, T_CHTR, T_CANE, T_LIFE,
       T_STAR,          /* a brick with the star inside: looks like any other brick */
       T_UPBRICK };     /* a brick with the extra life inside */
enum { E_NONE, E_SNOWMAN, E_PENGUIN, E_POP, E_COCOA, E_DEBRIS, E_SQUASH, E_ICICLE, E_FISH, E_JELLY,
       E_FLOWER,        /* the fire flower: sits where it appeared */
       E_STAR,          /* the starman: bounces along the ground */
       E_1UP,           /* the extra life: walks away like the mushroom */
       E_BALL };        /* a snowball Santa has thrown */
typedef struct { int type, active, t; float x, y, vx, vy; int w, h; } Ent;
#define NENT 56
static unsigned char lv[LH][LW], bumpt[LH][LW];
static Ent ent[NENT];
static int lv_num, lv_goal, lv_cave;
#define NLEVELS 10
enum { BG_VILLAGE, BG_CAVE, BG_ROOFS, BG_WOODS, BG_LAKE, BG_SHOP, BG_STORM, BG_POLE, BG_SEA };
/* name, which map to build, tile set, backdrop, ice, wind, water, tune */
static const struct { const char *name; unsigned char map, cave, bg, ice, wind, water, tune; } themes[NLEVELS] = {
    {"FROSTY VILLAGE", 1, 0, BG_VILLAGE, 0, 0, 0, MU_VILLAGE}, {"ICICLE CAVERNS", 2, 1, BG_CAVE, 0, 0, 0, MU_CAVE},
    {"UNDER THE ICE", 9, 1, BG_SEA, 0, 0, 1, MU_SEA}, {"ROOFTOP RUN", 3, 0, BG_ROOFS, 0, 0, 0, MU_ROOF},
    {"CANDY CANE WOODS", 4, 0, BG_WOODS, 0, 0, 0, MU_VILLAGE}, {"FROZEN LAKE", 5, 0, BG_LAKE, 1, 0, 0, MU_LAKE},
    {"POLAR LAGOON", 10, 1, BG_SEA, 0, 0, 1, MU_SEA}, {"TOY WORKSHOP", 6, 1, BG_SHOP, 0, 0, 0, MU_CAVE},
    {"BLIZZARD PASS", 7, 0, BG_STORM, 0, 1, 0, MU_STORM}, {"NORTH POLE EXPRESS", 8, 0, BG_POLE, 0, 0, 0, MU_STORM}};
#define TH (themes[lv_num - 1])
static struct { float x, y, vx, vy; int big, ground, face, inv, w, h; float anim;
                int fire;        /* has the flower: X throws a snowball */
                int star;        /* ticks of starman left */
                int shot; } P;   /* a moment's wait between throws */
static int lives, canes, score, ptime, ptick, pst, pst_t, checkpoint;
static float camx;
enum { PS_CARD, PS_PLAY, PS_DIE, PS_CLEAR, PS_OVER, PS_WIN };

static int solid(int t) { return (t >= T_GROUND && t <= T_CHTR) || t == T_LIFE || t == T_STAR || t == T_UPBRICK; }   /* the hidden block is solid, though nothing is drawn there */
static int tile_at(float px, float py)
{
    int tx = (int)floorf(px / 16), ty = (int)floorf(py / 16);
    if (tx < 0 || tx >= LW) return T_STONE;
    if (ty < 0 || ty >= LH) return T_EMPTY;
    return lv[ty][tx];
}
static int solid_at(float px, float py) { return solid(tile_at(px, py)); }

static void L_ground(int x0, int x1) { int x; for (x = x0; x <= x1 && x < LW; x++) lv[12][x] = lv[13][x] = T_GROUND; }
static void L_set(int x, int y, int t) { if (x >= 0 && x < LW && y >= 0 && y < LH) lv[y][x] = (unsigned char)t; }
static void L_row(int x0, int x1, int y, int t) { int x; for (x = x0; x <= x1; x++) L_set(x, y, t); }
static void L_stairs(int x, int n, int up)
{
    int i, k;
    for (i = 0; i < n; i++) { int h = up ? i + 1 : n - i; for (k = 0; k < h; k++) L_set(x + i, 11 - k, T_STONE); }
}
static void L_chim(int x, int h)
{
    int k;
    for (k = 0; k < h; k++) { L_set(x, 11 - k, k == h - 1 ? T_CHTL : T_CHL); L_set(x + 1, 11 - k, k == h - 1 ? T_CHTR : T_CHR); }
}
static Ent *spawn(int type, float x, float y)
{
    int i;
    for (i = 0; i < NENT; i++)
        if (!ent[i].type) {
            Ent *e = &ent[i];
            memset(e, 0, sizeof *e);
            e->type = type; e->x = x; e->y = y; e->w = 14; e->h = 14;
            if (type == E_SNOWMAN) e->vx = -0.45f;
            if (type == E_PENGUIN) e->vx = -0.9f;
            if (type == E_SQUASH) e->t = 12;            /* a snowball's puff */
            if (type == E_POP || type == E_COCOA || type == E_DEBRIS) e->active = 1;
            return e;
        }
    return NULL;
}
static void L_ent(int type, int tx, int ty) { spawn(type, tx * 16 + 1.0f, ty * 16 + 2.0f); }
static void L_ic(int tx) { Ent *e = spawn(E_ICICLE, tx * 16 + 4.0f, 2 * 16.0f); if (e) { e->w = 8; e->h = 12; } }     /* hangs from the ceiling */
static void L_pyr(int x, int n) { L_stairs(x, n, 1); L_stairs(x + n, n, 0); }
/* swim levels: rock columns two tiles wide, up from the sea floor and down from the ice */
static void L_up(int x, int h) { int k; for (k = 0; k < h; k++) { L_set(x, 11 - k, T_STONE); L_set(x + 1, 11 - k, T_STONE); } }
static void L_dn(int x, int h) { int k; for (k = 0; k < h; k++) { L_set(x, 2 + k, T_STONE); L_set(x + 1, 2 + k, T_STONE); } }
static void L_sea(int type, int tx, int ty) { Ent *e = spawn(type, tx * 16.0f, ty * 16.0f); if (e) { e->t = tx * 7; e->vy = ty * 16.0f; e->vx = type == E_FISH ? -0.6f : 0; } }

/* Levels 3-8.  Rules kept throughout: gaps of three tiles at most, nothing taller than four
   tiles to climb in one jump, solid ground at tile 90 (the half-way restart). */
static void build_more(int n)
{
    switch (n) {
    case 3:     /* Rooftop Run: roofs and chimneys, a gap after every roof */
        L_ground(0, 14); L_ground(18, 30); L_ground(34, 41); L_ground(45, 58); L_ground(62, 70); L_ground(74, 96);
        L_ground(100, 108); L_ground(112, 125); L_ground(129, 137); L_ground(141, 179);
        L_chim(8, 2); L_row(10, 12, 8, T_CANE); L_row(15, 17, 9, T_CANE);
        L_chim(22, 3); L_set(26, 8, T_GIFT); L_ent(E_SNOWMAN, 28, 11); L_row(31, 33, 9, T_CANE);
        L_chim(37, 2); L_ent(E_PENGUIN, 40, 11);
        L_set(43, 8, T_LIFE);               /* the secret: nothing to see, until you jump there */
        L_row(47, 51, 8, T_BRICK); L_set(49, 8, T_GIFTP); L_row(48, 50, 4, T_CANE); L_chim(54, 4); L_ent(E_SNOWMAN, 52, 11);
        L_row(59, 61, 9, T_CANE); L_chim(65, 3); L_ent(E_PENGUIN, 68, 11); L_row(71, 73, 9, T_CANE);
        L_row(78, 82, 8, T_BRICK); L_set(80, 8, T_GIFT); L_row(84, 88, 5, T_BRICK); L_row(85, 87, 4, T_CANE);
        L_ent(E_SNOWMAN, 80, 11); L_ent(E_SNOWMAN, 86, 11); L_chim(93, 2); L_row(97, 99, 9, T_CANE);
        L_chim(103, 3); L_row(109, 111, 9, T_CANE);
        L_pyr(114, 3); L_set(117, 4, T_GIFT); L_ent(E_SNOWMAN, 122, 11); L_row(126, 128, 9, T_CANE);
        L_chim(132, 2); L_ent(E_PENGUIN, 135, 11); L_row(138, 140, 9, T_CANE);
        L_row(145, 149, 8, T_BRICK); L_set(147, 8, T_GIFT); L_ent(E_SNOWMAN, 150, 11); L_ent(E_SNOWMAN, 152, 11);
        L_stairs(156, 7, 1); lv_goal = 168;
        break;
    case 4:     /* Candy Cane Woods: platforms in tiers, canes everywhere */
        L_ground(0, 36); L_ground(40, 72); L_ground(76, 118); L_ground(122, 150); L_ground(154, 179);
        L_row(6, 9, 8, T_BRICK); L_set(7, 8, T_GIFT); L_row(12, 15, 5, T_BRICK); L_row(12, 15, 4, T_CANE);
        L_ent(E_SNOWMAN, 14, 11); L_ent(E_PENGUIN, 20, 11);
        L_stairs(24, 4, 1); L_row(28, 31, 8, T_BRICK); L_row(29, 30, 7, T_CANE); L_chim(34, 2); L_row(37, 39, 9, T_CANE);
        L_row(44, 48, 8, T_BRICK); L_set(46, 8, T_GIFTP); L_row(50, 54, 5, T_BRICK); L_row(51, 53, 4, T_CANE);
        L_ent(E_PENGUIN, 46, 11); L_ent(E_SNOWMAN, 56, 11); L_ent(E_SNOWMAN, 58, 11);
        L_chim(62, 3); L_chim(68, 4); L_ent(E_PENGUIN, 65, 11); L_row(73, 75, 9, T_CANE);
        L_pyr(80, 3); L_ent(E_SNOWMAN, 88, 11);
        L_row(94, 98, 8, T_BRICK); L_set(95, 8, T_GIFT); L_set(97, 8, T_GIFT); L_row(100, 104, 4, T_BRICK); L_row(101, 103, 3, T_CANE);
        L_ent(E_PENGUIN, 96, 11); L_ent(E_PENGUIN, 102, 11); L_ent(E_SNOWMAN, 108, 11); L_chim(112, 3); L_row(119, 121, 9, T_CANE);
        L_row(126, 130, 8, T_BRICK); L_set(128, 8, T_GIFTP); L_ent(E_SNOWMAN, 132, 11); L_ent(E_PENGUIN, 136, 11);
        L_stairs(140, 4, 1); L_row(144, 146, 8, T_STONE); L_row(151, 153, 9, T_CANE);
        L_stairs(158, 8, 1); lv_goal = 170;
        break;
    case 5:     /* Frozen Lake: long slippery runs and a lot of penguins */
        L_ground(0, 44); L_ground(47, 92); L_ground(95, 130); L_ground(133, 179);
        L_row(8, 10, 8, T_BRICK); L_set(9, 8, T_GIFT); L_ent(E_PENGUIN, 16, 11); L_ent(E_PENGUIN, 22, 11);
        L_chim(26, 2); L_row(30, 34, 8, T_CANE); L_ent(E_SNOWMAN, 36, 11); L_chim(40, 2); L_row(45, 46, 9, T_CANE);
        L_row(52, 56, 8, T_BRICK); L_set(54, 8, T_GIFTP); L_ent(E_PENGUIN, 58, 11); L_ent(E_PENGUIN, 62, 11); L_ent(E_PENGUIN, 66, 11);
        L_pyr(70, 2); L_row(71, 72, 7, T_CANE); L_chim(80, 3); L_ent(E_SNOWMAN, 84, 11); L_row(93, 94, 9, T_CANE);
        L_row(98, 102, 8, T_BRICK); L_set(100, 8, T_GIFT); L_row(104, 108, 4, T_BRICK); L_row(105, 107, 3, T_CANE);
        L_ent(E_PENGUIN, 100, 11); L_ent(E_PENGUIN, 110, 11); L_ent(E_SNOWMAN, 114, 11);
        L_chim(118, 2); L_chim(124, 3); L_row(131, 132, 9, T_CANE);
        L_ent(E_PENGUIN, 138, 11); L_ent(E_PENGUIN, 142, 11); L_row(144, 148, 8, T_BRICK); L_set(146, 8, T_GIFT);
        L_stairs(154, 6, 1); lv_goal = 166;
        break;
    case 6:     /* Toy Workshop: indoors, things fall from the ceiling */
        L_row(0, 176, 1, T_BRICK);
        L_ground(0, 30); L_ground(34, 64); L_ground(68, 100); L_ground(104, 134); L_ground(138, 179);
        L_row(6, 10, 8, T_BRICK); L_set(8, 8, T_GIFT); L_row(6, 10, 7, T_CANE); L_ent(E_SNOWMAN, 14, 11); L_ic(18); L_ic(22);
        L_stairs(24, 3, 1); L_row(27, 29, 9, T_STONE); L_row(31, 33, 8, T_CANE);
        L_row(38, 42, 8, T_BRICK); L_set(40, 8, T_GIFTP); L_ent(E_PENGUIN, 44, 11); L_ic(46); L_ic(50);
        L_chim(54, 3); L_row(58, 62, 6, T_BRICK); L_row(59, 61, 5, T_CANE); L_row(65, 67, 9, T_CANE);
        L_ent(E_SNOWMAN, 72, 11); L_ent(E_SNOWMAN, 74, 11); L_row(76, 80, 8, T_BRICK); L_set(78, 8, T_GIFT); L_ic(82); L_ic(85);
        L_chim(94, 2); L_ent(E_PENGUIN, 97, 11); L_row(101, 103, 9, T_CANE);
        L_row(108, 112, 8, T_BRICK); L_set(109, 8, T_GIFT); L_set(111, 8, T_GIFT); L_ic(114); L_ic(117); L_ic(120);
        L_ent(E_SNOWMAN, 122, 11); L_chim(126, 3); L_ent(E_PENGUIN, 130, 11); L_row(135, 137, 9, T_CANE);
        L_row(142, 146, 8, T_BRICK); L_set(144, 8, T_GIFTP); L_ic(148); L_ent(E_SNOWMAN, 150, 11);
        L_stairs(154, 7, 1); lv_goal = 166;
        break;
    case 7:     /* Blizzard Pass: up and down the drifts against the wind */
        L_ground(0, 26); L_ground(29, 58); L_ground(61, 92); L_ground(95, 126); L_ground(129, 179);
        L_pyr(8, 3); L_ent(E_SNOWMAN, 18, 11); L_ent(E_SNOWMAN, 20, 11); L_row(22, 24, 8, T_CANE); L_row(27, 28, 9, T_CANE);
        L_row(33, 37, 8, T_BRICK); L_set(35, 8, T_GIFTP); L_ent(E_PENGUIN, 38, 11); L_chim(41, 3);
        L_pyr(48, 4); L_set(51, 3, T_GIFT); L_row(59, 60, 9, T_CANE);
        L_ent(E_SNOWMAN, 66, 11); L_ent(E_SNOWMAN, 70, 11); L_row(72, 76, 8, T_BRICK); L_set(74, 8, T_GIFT);
        L_chim(80, 2); L_chim(85, 4); L_row(93, 94, 9, T_CANE);
        L_pyr(98, 5); L_ent(E_PENGUIN, 110, 11); L_ent(E_PENGUIN, 113, 11);
        L_row(116, 120, 8, T_BRICK); L_set(118, 8, T_GIFT); L_chim(123, 2); L_row(127, 128, 9, T_CANE);
        L_ent(E_SNOWMAN, 134, 11); L_ent(E_PENGUIN, 138, 11); L_pyr(142, 3); L_ent(E_SNOWMAN, 150, 11);
        L_stairs(156, 8, 1); lv_goal = 168;
        break;
    case 9:     /* Under the Ice: weave between rock columns; fish cross, jellyfish bob */
        L_row(0, 179, 1, T_STONE); L_ground(0, 179);
        L_up(14, 3); L_dn(22, 3); L_up(30, 4); L_dn(38, 4); L_up(46, 2); L_dn(46, 2); L_up(56, 5); L_dn(64, 5);
        L_up(72, 3); L_dn(72, 2); L_up(84, 4); L_dn(96, 4); L_up(104, 3); L_dn(104, 3); L_up(114, 5); L_dn(122, 5);
        L_up(132, 2); L_dn(140, 3); L_up(150, 4); L_dn(150, 2);
        L_row(17, 19, 6, T_CANE); L_row(25, 27, 9, T_CANE); L_row(33, 35, 4, T_CANE); L_row(49, 53, 7, T_CANE); L_row(59, 61, 3, T_CANE);
        L_row(67, 69, 10, T_CANE); L_row(76, 80, 6, T_CANE); L_row(87, 89, 4, T_CANE); L_row(99, 101, 9, T_CANE); L_row(108, 111, 6, T_CANE);
        L_row(117, 119, 3, T_CANE); L_row(125, 129, 10, T_CANE); L_row(135, 137, 5, T_CANE); L_row(143, 147, 8, T_CANE);
        L_set(42, 6, T_GIFTP); L_set(92, 7, T_GIFT); L_set(128, 5, T_GIFT);
        L_sea(E_FISH, 20, 6); L_sea(E_FISH, 34, 8); L_sea(E_FISH, 52, 4); L_sea(E_FISH, 62, 9); L_sea(E_FISH, 78, 4); L_sea(E_FISH, 94, 9);
        L_sea(E_FISH, 110, 4); L_sea(E_FISH, 130, 7); L_sea(E_FISH, 146, 4); L_sea(E_FISH, 160, 8);
        L_sea(E_JELLY, 27, 5); L_sea(E_JELLY, 60, 8); L_sea(E_JELLY, 100, 5); L_sea(E_JELLY, 137, 8);
        lv_goal = 166;
        break;
    case 10:    /* Polar Lagoon: tighter passages, ledges with presents, more company */
        L_row(0, 179, 1, T_STONE); L_ground(0, 179);
        L_up(12, 4); L_dn(18, 4); L_up(24, 5); L_dn(32, 5); L_up(40, 3); L_dn(40, 3); L_up(48, 5); L_dn(54, 4); L_up(60, 4); L_dn(60, 2);
        L_up(70, 2); L_dn(70, 4); L_up(78, 5); L_dn(86, 5); L_up(96, 3); L_dn(96, 3); L_up(106, 5); L_dn(112, 5); L_up(118, 4); L_dn(124, 4);
        L_up(132, 3); L_dn(132, 3); L_up(142, 5); L_dn(148, 5); L_up(154, 2); L_dn(154, 4);
        L_row(27, 30, 5, T_BRICK); L_set(28, 5, T_GIFT); L_row(64, 67, 8, T_BRICK); L_set(65, 8, T_GIFTP); L_row(99, 103, 6, T_BRICK); L_set(101, 6, T_GIFT);
        L_row(136, 139, 7, T_BRICK); L_set(137, 7, T_GIFT);
        L_row(14, 16, 3, T_CANE); L_row(20, 22, 9, T_CANE); L_row(35, 38, 9, T_CANE); L_row(43, 46, 6, T_CANE); L_row(50, 52, 3, T_CANE);
        L_row(56, 58, 9, T_CANE); L_row(73, 76, 9, T_CANE); L_row(81, 84, 3, T_CANE); L_row(89, 93, 9, T_CANE); L_row(108, 110, 3, T_CANE);
        L_row(114, 116, 9, T_CANE); L_row(120, 122, 4, T_CANE); L_row(126, 130, 9, T_CANE); L_row(144, 146, 3, T_CANE); L_row(150, 152, 9, T_CANE);
        L_sea(E_FISH, 16, 7); L_sea(E_FISH, 30, 9); L_sea(E_FISH, 44, 4); L_sea(E_FISH, 58, 6); L_sea(E_FISH, 68, 4); L_sea(E_FISH, 82, 8);
        L_sea(E_FISH, 92, 4); L_sea(E_FISH, 104, 9); L_sea(E_FISH, 116, 6); L_sea(E_FISH, 128, 4); L_sea(E_FISH, 140, 9); L_sea(E_FISH, 158, 6);
        L_sea(E_JELLY, 21, 6); L_sea(E_JELLY, 36, 5); L_sea(E_JELLY, 74, 6); L_sea(E_JELLY, 90, 5); L_sea(E_JELLY, 115, 6); L_sea(E_JELLY, 151, 6);
        lv_goal = 166;
        break;
    default:    /* North Pole Express: a bit of everything, and the sleigh at the end */
        L_ground(0, 20); L_ground(24, 46); L_ground(50, 70); L_ground(74, 96); L_ground(100, 118); L_ground(122, 144); L_ground(148, 179);
        L_row(5, 8, 8, T_BRICK); L_set(6, 8, T_GIFT); L_set(7, 8, T_GIFTP);
        L_ent(E_SNOWMAN, 12, 11); L_ent(E_PENGUIN, 15, 11); L_chim(17, 2); L_row(21, 23, 9, T_CANE);
        L_pyr(27, 3); L_ent(E_SNOWMAN, 36, 11); L_ent(E_SNOWMAN, 38, 11); L_chim(41, 4); L_row(47, 49, 9, T_CANE);
        L_row(53, 57, 8, T_BRICK); L_set(55, 8, T_GIFT); L_row(59, 63, 4, T_BRICK); L_row(60, 62, 3, T_CANE);
        L_ent(E_SNOWMAN, 60, 11); L_ent(E_PENGUIN, 64, 11); L_chim(67, 2); L_row(71, 73, 9, T_CANE);
        L_ent(E_SNOWMAN, 78, 11); L_ent(E_PENGUIN, 81, 11); L_chim(84, 3); L_row(88, 92, 8, T_BRICK); L_set(90, 8, T_GIFTP);
        L_row(97, 99, 9, T_CANE); L_pyr(103, 4); L_ent(E_SNOWMAN, 113, 11); L_ent(E_PENGUIN, 116, 11); L_row(119, 121, 9, T_CANE);
        L_chim(125, 3); L_chim(131, 4); L_ent(E_PENGUIN, 128, 11); L_row(136, 140, 8, T_BRICK); L_set(138, 8, T_GIFT);
        L_ent(E_SNOWMAN, 142, 11); L_row(145, 147, 9, T_CANE); L_ent(E_SNOWMAN, 152, 11); L_ent(E_PENGUIN, 155, 11);
        L_stairs(158, 8, 1); lv_goal = 170;
        break;
    }
}

static void build_level(int n)
{
    memset(lv, 0, sizeof lv); memset(bumpt, 0, sizeof bumpt); memset(ent, 0, sizeof ent);
    lv_cave = TH.cave;
    if (n > 2) { build_more(n); return; }
    if (n == 1) {
        L_ground(0, 68); L_ground(71, 85); L_ground(89, 152); L_ground(155, 179);
        L_set(16, 8, T_GIFT); L_row(20, 24, 8, T_BRICK); L_set(21, 8, T_GIFTP); L_set(23, 8, T_GIFT); L_set(22, 4, T_GIFT);
        L_chim(28, 2); L_chim(38, 3); L_chim(46, 4); L_chim(57, 4);
        L_set(36, 8, T_LIFE);               /* the secret: nothing to see there until you jump */
        L_row(31, 34, 8, T_CANE); L_row(48, 50, 6, T_CANE);
        L_ent(E_SNOWMAN, 22, 11); L_ent(E_SNOWMAN, 41, 11); L_ent(E_SNOWMAN, 51, 11); L_ent(E_SNOWMAN, 53, 11);
        L_row(77, 79, 8, T_BRICK); L_set(78, 8, T_GIFTP); L_row(80, 87, 4, T_BRICK); L_set(83, 4, T_STAR);
        L_row(69, 70, 9, T_CANE);
        L_ent(E_SNOWMAN, 81, 3); L_ent(E_SNOWMAN, 84, 3);
        L_row(91, 93, 4, T_BRICK); L_set(94, 4, T_GIFT); L_set(94, 8, T_BRICK);
        L_row(100, 101, 8, T_BRICK); L_set(101, 8, T_UPBRICK); L_set(106, 8, T_GIFT);
        L_set(109, 8, T_GIFT); L_set(109, 4, T_GIFTP); L_set(112, 8, T_GIFT);
        L_ent(E_SNOWMAN, 97, 11); L_ent(E_SNOWMAN, 99, 11); L_ent(E_PENGUIN, 106, 11);
        L_set(118, 8, T_BRICK); L_row(121, 123, 4, T_BRICK);
        L_ent(E_SNOWMAN, 115, 11); L_ent(E_SNOWMAN, 125, 11); L_ent(E_SNOWMAN, 127, 11);
        L_set(128, 4, T_BRICK); L_set(129, 4, T_GIFT); L_set(130, 4, T_GIFT); L_set(131, 4, T_BRICK); L_row(129, 130, 8, T_BRICK);
        L_stairs(134, 4, 1); L_stairs(140, 4, 0); L_stairs(148, 5, 1); L_stairs(155, 4, 0); L_row(153, 154, 6, T_CANE);
        L_chim(160, 2); L_ent(E_SNOWMAN, 158, 11);
        L_stairs(163, 8, 1);
        lv_goal = 174;
    } else {
        L_row(8, 160, 1, T_BRICK);
        L_ground(0, 40); L_ground(44, 60); L_ground(64, 65); L_ground(69, 92); L_ground(96, 120); L_ground(124, 140); L_ground(144, 179);
        L_row(12, 16, 8, T_BRICK); L_set(13, 8, T_GIFT); L_set(14, 8, T_GIFTP);  /* the first cocoa */
        L_set(20, 4, T_LIFE);               /* the secret: nothing to see there until you jump */
        L_row(22, 26, 6, T_BRICK); L_row(22, 26, 5, T_CANE);
        L_stairs(30, 3, 1); L_chim(36, 3); L_ent(E_SNOWMAN, 33, 11);
        L_row(41, 43, 8, T_STONE);
        L_set(48, 8, T_GIFT); L_set(49, 8, T_GIFT); L_set(50, 8, T_GIFT); L_ent(E_PENGUIN, 53, 11); L_ent(E_SNOWMAN, 57, 11);
        L_chim(64, 3); L_row(66, 68, 7, T_BRICK); L_row(66, 68, 6, T_CANE);
        L_row(74, 79, 8, T_BRICK); L_set(76, 8, T_GIFTP);   /* big by now: the flower */
        L_row(74, 79, 4, T_BRICK); L_set(78, 4, T_STAR); L_row(75, 78, 3, T_CANE);
        L_ent(E_PENGUIN, 75, 11); L_ent(E_PENGUIN, 81, 11); L_ent(E_SNOWMAN, 86, 11);
        L_stairs(100, 4, 1); L_stairs(106, 4, 0); L_ent(E_SNOWMAN, 111, 11); L_ent(E_PENGUIN, 115, 11);
        L_row(116, 119, 6, T_BRICK); L_set(117, 6, T_GIFT);
        L_row(121, 123, 9, T_STONE); L_row(121, 123, 7, T_CANE);
        L_chim(128, 2); L_chim(134, 3); L_ent(E_PENGUIN, 131, 11); L_ent(E_SNOWMAN, 138, 11);
        L_stairs(150, 8, 1);
        lv_goal = 162;
    }
}

static void plat_place_player(void)
{
    P.x = checkpoint ? 90 * 16 : 40; P.y = 11 * 16 - 14; P.vx = P.vy = 0; P.w = 12;
    P.h = P.big ? 24 : 14; P.y = 12 * 16 - P.h; P.face = 1; P.inv = 0; P.star = 0; P.shot = 0;
    camx = P.x - 112; if (camx < 0) camx = 0;
    ptime = 300; ptick = 0;
}

static void plat_start_level(void)
{
    build_level(TH.map);
    plat_place_player();
    pst = PS_CARD; pst_t = 120;
}

static void plat_new(void)
{
    lives = 3; canes = 0; score = 0; lv_num = 1; checkpoint = 0; P.big = 0; P.fire = 0; P.star = 0;
    plat_start_level();
}

static int overlap(float ax, float ay, int aw, int ah, float bx, float by, int bw, int bh)
{
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static void plat_die(void)
{
    if (pst != PS_PLAY) return;
    pst = PS_DIE; pst_t = 150; P.vy = -5; P.vx = 0; P.big = 0; P.fire = 0; P.star = 0;
    audio_sfx(SFX_DIE);
}

static void plat_hurt(void)
{
    if (P.inv || P.star) return;
    if (P.big) { P.big = 0; P.fire = 0; P.y += 10; P.h = 14; P.inv = 120; audio_sfx(SFX_BUMP); }
    else plat_die();
}

static void add_cane(void)
{
    canes++; score += 100; audio_sfx(SFX_COIN);
    if (canes >= 50) { canes -= 50; lives++; audio_sfx(SFX_POWER); }
}

static void bump(int tx, int ty)
{
    int t, i;
    if (tx < 0 || tx >= LW || ty < 0 || ty >= LH) return;
    t = lv[ty][tx];
    if (t == T_LIFE || t == T_UPBRICK) {     /* an extra life, hidden or bricked in */
        Ent *e;
        lv[ty][tx] = T_USED;
        e = spawn(E_1UP, tx * 16 + 1.0f, ty * 16 + 0.0f);
        if (e) { e->t = 16; e->w = 14; e->h = 16; }
        audio_sfx(SFX_POWER);
    }
    else if (t == T_STAR) {                  /* the starman, out of an ordinary-looking brick */
        Ent *e;
        lv[ty][tx] = T_USED;
        e = spawn(E_STAR, tx * 16 + 1.0f, ty * 16 + 0.0f);
        if (e) { e->t = 16; e->w = 14; e->h = 16; }
        audio_sfx(SFX_POWER);
    }
    else if (t == T_GIFT) { lv[ty][tx] = T_USED; spawn(E_POP, tx * 16 + 4.0f, ty * 16 - 8.0f)->vy = -4; add_cane(); }
    else if (t == T_GIFTP) {                 /* small: a mug of cocoa.  Already big: the flower. */
        Ent *e = spawn(P.big ? E_FLOWER : E_COCOA, tx * 16 + 1.0f, ty * 16 + 0.0f);
        if (e) { e->t = 16; e->w = 14; e->h = 16; }
        lv[ty][tx] = T_USED; audio_sfx(SFX_BUMP);
    }
    else if (t == T_BRICK && P.big) {
        lv[ty][tx] = T_EMPTY; score += 50; audio_sfx(SFX_BOOM);
        for (i = 0; i < 4; i++) {
            Ent *d = spawn(E_DEBRIS, tx * 16 + (i & 1) * 8.0f, ty * 16 + (i >> 1) * 8.0f);
            if (d) { d->vx = (i & 1) ? 1.2f : -1.2f; d->vy = (i >> 1) ? -3.0f : -4.5f; }
        }
    } else audio_sfx(SFX_BUMP);
    bumpt[ty][tx] = 8;
    for (i = 0; i < NENT; i++) {
        Ent *e = &ent[i];
        if ((e->type == E_SNOWMAN || e->type == E_PENGUIN) && overlap(e->x, e->y, e->w, e->h, tx * 16.0f, ty * 16 - 4.0f, 16, 6)) {
            e->type = E_DEBRIS; e->vy = -3; score += 100; audio_sfx(SFX_STOMP);
        }
    }
}

/* generic tile collision for a box moving by vx/vy; returns flags 1=hit wall 2=on ground */
static int move_box(float *x, float *y, int w, int h, float *vx, float *vy, int is_player)
{
    int f = 0;
    *x += *vx;
    if (*vx > 0 && (solid_at(*x + w, *y + 1) || solid_at(*x + w, *y + h - 1) || (h > 16 && solid_at(*x + w, *y + h / 2)))) {
        *x = floorf((*x + w) / 16) * 16 - w - 0.01f; f |= 1; if (is_player) *vx = 0;
    } else if (*vx < 0 && (solid_at(*x, *y + 1) || solid_at(*x, *y + h - 1) || (h > 16 && solid_at(*x, *y + h / 2)))) {
        *x = (floorf(*x / 16) + 1) * 16; f |= 1; if (is_player) *vx = 0;
    }
    *y += *vy;
    if (*vy >= 0) {
        if (solid_at(*x + 2, *y + h) || solid_at(*x + w - 2, *y + h)) { *y = floorf((*y + h) / 16) * 16 - h; *vy = 0; f |= 2; }
    } else if (solid_at(*x + 2, *y) || solid_at(*x + w - 2, *y)) {
        if (is_player) {
            float cx = *x + w / 2.0f;
            int tx = (int)floorf(cx / 16), ty = (int)floorf(*y / 16);
            if (!solid(tile_at(cx, *y))) tx = (int)floorf((solid_at(*x + 2, *y) ? *x + 2 : *x + w - 2) / 16);
            bump(tx, ty);
        }
        *y = (floorf(*y / 16) + 1) * 16; *vy = 0.5f;
    }
    return f;
}

static void plat_step(void)
{
    int i, falling;
    mus_fast = pst == PS_PLAY && ptime < 60;
    mus_set(pst == PS_PLAY ? TH.tune : pst == PS_CLEAR ? MU_CLEAR : pst == PS_DIE ? MU_DIE : pst == PS_OVER ? MU_OVER : pst == PS_WIN ? MU_WIN : -1);
    if (pst == PS_CARD) {
        /* level select: keys 1-8 on the title card */
        if (anykey && lastkey >= 2 && lastkey <= 1 + NLEVELS && lastkey - 1 != lv_num) { lv_num = lastkey - 1; checkpoint = 0; plat_start_level(); return; }
        if (--pst_t <= 0) pst = PS_PLAY;
        return;
    }
    if (pst == PS_OVER || pst == PS_WIN) { if (--pst_t <= 0 || (pst_t < 120 && (pa_ || kst))) game = -1; return; }
    if (pst == PS_DIE) {
        P.vy += 0.25f; P.y += P.vy;
        if (--pst_t <= 0) {
            lives--;
            if (lives < 0) { pst = PS_OVER; pst_t = 240; }
            else plat_start_level();
        }
        return;
    }
    if (pst == PS_CLEAR) {
        if (P.y < 12 * 16 - P.h) P.y += 2;
        else { P.vx = 1; P.x += P.vx; P.anim += 0.15f; }
        if (ptime > 0) { int u = ptime < 2 ? ptime : 2; ptime -= u; score += 10 * u; }
        if (--pst_t <= 0) {
            lv_num++; checkpoint = 0;
            if (lv_num > NLEVELS) { lv_num = NLEVELS; pst = PS_WIN; pst_t = 900; audio_sfx(SFX_POWER); }
            else plat_start_level();
        }
        return;
    }

    /* ---- player ---- */
    {
        float maxv = kb ? 2.6f : 1.6f, a = P.ground ? (TH.ice ? 0.06f : 0.12f) : 0.08f;
        int f;
        if (TH.wind && !P.ground) P.vx -= 0.014f;                 /* the blizzard pushes back in the air */
        if (TH.water) { maxv = kb ? 1.6f : 1.2f; a = 0.07f; }
        if (kl) { P.vx -= a; P.face = -1; }
        else if (kr) { P.vx += a; P.face = 1; }
        else { P.vx *= P.ground ? (TH.ice ? 0.975f : 0.84f) : 0.97f; if (fabsf(P.vx) < 0.05f) P.vx = 0; }
        if (P.vx > maxv) P.vx = maxv;
        if (P.vx < -maxv) P.vx = -maxv;
        if (TH.water) {             /* swimming: every press is a stroke upward, then a slow sink */
            if (pa_) { P.vy = -2.1f; P.ground = 0; audio_sfx(SFX_CLICK); }
            P.vy += 0.07f;
            if (P.vy > 1.3f) P.vy = 1.3f;
            if (P.y < 34) { P.y = 34; if (P.vy < 0) P.vy = 0; }
        } else {
        if (pa_ && P.ground) { P.vy = -(4.7f + fabsf(P.vx) * 0.3f); P.ground = 0; audio_sfx(SFX_JUMP); }
        P.vy += (ka && P.vy < 0) ? 0.19f : 0.45f;
        if (P.vy > 5) P.vy = 5;
        }
        P.h = P.big ? 24 : 14;
        f = move_box(&P.x, &P.y, P.w, P.h, &P.vx, &P.vy, 1);
        P.ground = (f & 2) != 0;
        if (P.x < camx) { P.x = camx; if (P.vx < 0) P.vx = 0; }
        if (fabsf(P.vx) > 0.1f) P.anim += fabsf(P.vx) * 0.08f;
        if (P.inv) P.inv--;
        if (P.star) P.star--;
        if (P.shot) P.shot--;
        if (P.fire && pb_ && !P.shot) {                 /* X throws a snowball */
            Ent *b = spawn(E_BALL, P.x + (P.face > 0 ? P.w : -6.0f), P.y + P.h / 2 - 4.0f);
            if (b) { b->w = 8; b->h = 8; b->vx = P.face * 3.0f; b->vy = -1.0f; b->t = 0; P.shot = 14; audio_sfx(SFX_SHOOT); }
        }
        if (P.y > LH * 16 + 8) { plat_die(); return; }
        /* candy canes */
        {
            int cx[2], cy[2], a2, b2;
            cx[0] = (int)(P.x + 2) / 16; cx[1] = (int)(P.x + P.w - 2) / 16;
            cy[0] = (int)(P.y + 2) / 16; cy[1] = (int)(P.y + P.h - 2) / 16;
            for (a2 = 0; a2 < 2; a2++) for (b2 = 0; b2 < 2; b2++)
                if (cy[b2] >= 0 && cy[b2] < LH && cx[a2] >= 0 && cx[a2] < LW && lv[cy[b2]][cx[a2]] == T_CANE) {
                    lv[cy[b2]][cx[a2]] = T_EMPTY; add_cane();
                }
        }
        if (P.x > 90 * 16) checkpoint = 1;
        if (P.x + P.w >= lv_goal * 16 + 6) {
            pst = PS_CLEAR; pst_t = 240; P.vx = 0; P.vy = 0; score += 1000 + (int)(11 * 16 - P.y) * 10;
            audio_sfx(SFX_JINGLE);
            return;
        }
        if (++ptick >= 24) { ptick = 0; if (--ptime <= 0) plat_die(); }
        {
            float target = P.x - 112;
            if (target > camx) camx = target;
            if (camx > LW * 16 - GW) camx = LW * 16 - GW;
        }
    }
    /* ---- entities ---- */
    falling = P.vy > 0;                     /* asked once: a stomp on one of two together must not make the other one bite */
    for (i = 0; i < NENT; i++) {
        Ent *e = &ent[i];
        if (!e->type) continue;
        if (!e->active) { if (e->x < camx + GW + 24) e->active = 1; else continue; }
        switch (e->type) {
        case E_SNOWMAN: case E_PENGUIN: {
            int f;
            e->vy += 0.35f; if (e->vy > 5) e->vy = 5;
            f = move_box(&e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
            if (f & 1) e->vx = -e->vx;
            e->t++;
            if (e->y > LH * 16 || e->x < camx - 80) { e->type = 0; break; }
            if (pst == PS_PLAY && overlap(P.x, P.y, P.w, P.h, e->x, e->y, e->w, e->h)) {
                if (P.star) {                           /* starman: they simply fall over */
                    e->type = E_DEBRIS; e->vy = -4; e->vx = 1.0f; score += 200; audio_sfx(SFX_STOMP);
                } else if (falling && P.y + P.h - e->y < 10) {
                    e->type = E_SQUASH; e->t = 30; P.vy = ka ? -5.0f : -3.5f; score += 200; audio_sfx(SFX_STOMP);
                } else plat_hurt();
            }
            break; }
        case E_ICICLE:      /* t: 0 hanging, 1..24 shaking, then falling */
            if (e->t == 0) { if (fabsf(P.x + P.w / 2 - (e->x + 4)) < 26 && P.y > e->y) e->t = 1; }
            else if (e->t < 24) e->t++;
            else {
                e->vy += 0.3f; if (e->vy > 5) e->vy = 5;
                e->y += e->vy;
                if (solid_at(e->x + 4, e->y + e->h) || e->y > LH * 16) { e->type = E_DEBRIS; e->vx = 0.8f; e->vy = -2; audio_sfx(SFX_BUMP); break; }
            }
            if (pst == PS_PLAY && e->t >= 24 && overlap(P.x, P.y, P.w, P.h, e->x, e->y, e->w, e->h)) { e->type = 0; plat_hurt(); }
            break;
        case E_FISH: case E_JELLY:      /* nothing under water can be stomped: keep clear */
            e->t++;
            if (e->type == E_FISH) { e->x += e->vx; e->y = e->vy + 10 * sinf(e->t * 0.05f); if (e->x < camx - 60) e->type = 0; }
            else e->y = e->vy + 26 * sinf(e->t * 0.03f);
            if (e->type && pst == PS_PLAY && overlap(P.x, P.y, P.w, P.h, e->x + 2, e->y + 3, 12, 10)) plat_hurt();
            break;
        case E_POP: e->y += e->vy; e->vy += 0.3f; if (++e->t > 26) e->type = 0; break;
        case E_COCOA:
            if (e->t > 0) { e->y -= 1; e->t--; if (!e->t) e->vx = 1.0f; }
            else {
                int f;
                e->vy += 0.35f;
                f = move_box(&e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
                if (f & 1) e->vx = -e->vx;
                if (e->y > LH * 16) e->type = 0;
            }
            if (e->type && overlap(P.x, P.y, P.w, P.h, e->x, e->y, e->w, e->h)) {
                e->type = 0; score += 1000; audio_sfx(SFX_POWER);
                if (!P.big) { P.big = 1; P.y -= 10; P.h = 24; }
            }
            break;
        case E_FLOWER:                  /* rises out of the block and stays put */
            if (e->t > 0) { e->y -= 1; e->t--; }
            if (overlap(P.x, P.y, P.w, P.h, e->x, e->y, e->w, e->h)) {
                e->type = 0; score += 1000; P.fire = 1; audio_sfx(SFX_POWER);
                if (!P.big) { P.big = 1; P.y -= 10; P.h = 24; }
            }
            break;
        case E_1UP:                     /* walks off like the cocoa, but worth a life */
            if (e->t > 0) { e->y -= 1; e->t--; if (!e->t) e->vx = 1.0f; }
            else {
                int f;
                e->vy += 0.35f;
                f = move_box(&e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
                if (f & 1) e->vx = -e->vx;
                if (e->y > LH * 16) e->type = 0;
            }
            if (e->type && overlap(P.x, P.y, P.w, P.h, e->x, e->y, e->w, e->h)) {
                e->type = 0; lives++; audio_sfx(SFX_POWER);
            }
            break;
        case E_STAR:                    /* bounces along the ground until it is caught */
            if (e->t > 0) { e->y -= 1; e->t--; if (!e->t) { e->vx = 1.2f; e->vy = -2.0f; } }
            else {
                int f;
                e->vy += 0.3f;
                if (e->vy > 4.0f) e->vy = 4.0f;
                f = move_box(&e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
                if (f & 1) e->vx = -e->vx;
                if (f & 2) e->vy = -3.4f;            /* the bounce that never dies down */
                if (e->y > LH * 16) e->type = 0;
            }
            if (e->type && overlap(P.x, P.y, P.w, P.h, e->x, e->y, e->w, e->h)) {
                e->type = 0; score += 1000; P.star = 600; audio_sfx(SFX_POWER);
            }
            break;
        case E_BALL: {                  /* Santa's snowball: bounces on, kills what it meets */
            int f, j;
            e->vy += 0.35f;
            if (e->vy > 4.0f) e->vy = 4.0f;
            f = move_box(&e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
            if (f & 2) e->vy = -3.0f;                /* skips along the ground */
            if ((f & 1) || ++e->t > 200 || e->x < camx - 32 || e->x > camx + GW + 32 || e->y > LH * 16) {
                spawn(E_SQUASH, e->x - 4, e->y - 4);
                e->type = 0;
                break;
            }
            for (j = 0; j < NENT; j++) {
                Ent *v = &ent[j];
                if ((v->type == E_SNOWMAN || v->type == E_PENGUIN) &&
                    overlap(e->x, e->y, e->w, e->h, v->x, v->y, v->w, v->h)) {
                    v->type = E_DEBRIS; v->vy = -3; score += 200; audio_sfx(SFX_STOMP);
                    spawn(E_SQUASH, e->x - 4, e->y - 4);
                    e->type = 0;
                    break;
                }
            }
            break;
        }
        case E_DEBRIS: e->x += e->vx; e->y += e->vy; e->vy += 0.3f; if (e->y > GH + 16) e->type = 0; break;
        case E_SQUASH: if (--e->t <= 0) e->type = 0; break;
        }
    }
    for (i = 0; i < LH * LW; i++) if (((unsigned char *)bumpt)[i]) ((unsigned char *)bumpt)[i]--;
}

static void draw_tile(int t, int x, int y, int tx, int ty)
{
    int i;
    {   /* cartridge art: tiles_16x16.png in tile-enum order, ground top variant first */
        static const signed char map[15] = {-1, 1, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10, -1, 2, 2};
        int f = map[t];
        const Asset *a;
        if (t == T_GROUND && (ty == 0 || lv[ty - 1][tx] != T_GROUND)) f = 0;
        if (lv_cave && f >= 0 && (a = nes_art("cave", f)) != NULL) { gasset(a, x, y, 0); return; }
        if (f >= 0 && (a = nes_art("tiles", f)) != NULL) { gasset(a, x, y, 0); return; }
    }
    switch (t) {
    case T_GROUND:
        gfill(x, y, 16, 16, lv_cave ? PUR : BRN);
        for (i = 0; i < 5; i++) gpix(x + (tx * 7 + i * 5) % 16, y + 4 + (ty * 3 + i * 7) % 12, lv_cave ? NIGHT : DRED);
        if (ty == 0 || lv[ty - 1][tx] != T_GROUND) {
            gfill(x, y, 16, 4, lv_cave ? CYN : WHT);
            gpix(x + (tx * 5) % 14, y + 4, lv_cave ? CYN : WHT); gpix(x + (tx * 5) % 14 + 1, y + 4, lv_cave ? CYN : WHT);
        }
        break;
    case T_BRICK:   /* gingerbread with icing */
        gfill(x, y, 16, 16, lv_cave ? BLU : BRN);
        gfill(x, y, 16, 1, WHT); gfill(x, y + 8, 16, 1, WHT);
        gfill(x + 4, y, 1, 8, WHT); gfill(x + 12, y + 8, 1, 8, WHT);
        gfill(x, y + 15, 16, 1, K);
        break;
    case T_GIFT: case T_GIFTP: {
        int glow = (fno / 8) % 4 == 0;
        gfill(x, y, 16, 16, RED); gfill(x, y, 16, 1, glow ? WHT : ORG);
        gfill(x + 7, y, 2, 16, YEL); gfill(x, y + 7, 16, 2, YEL);
        gpix(x + 5, y + 5, YEL); gpix(x + 10, y + 5, YEL); gpix(x + 6, y + 6, YEL); gpix(x + 9, y + 6, YEL);
        gfill(x, y + 15, 16, 1, DRED); gfill(x + 15, y, 1, 16, DRED);
        break; }
    case T_USED: gfill(x, y, 16, 16, DRED); gfill(x + 1, y + 1, 14, 14, BRN); gpix(x + 3, y + 3, K); gpix(x + 12, y + 3, K); gpix(x + 3, y + 12, K); gpix(x + 12, y + 12, K); break;
    case T_STONE: gfill(x, y, 16, 16, LGR); gfill(x, y, 16, 1, WHT); gfill(x, y + 15, 16, 1, NIGHT); gfill(x + 15, y, 1, 16, NIGHT); break;
    case T_CHL: case T_CHR: case T_CHTL: case T_CHTR: {
        int top = t == T_CHTL || t == T_CHTR;
        gfill(x, y, 16, 16, RED);
        for (i = 0; i < 16; i += 4) gfill(x, y + i, 16, 1, DRED);
        gfill(x + ((y / 4) & 1 ? 4 : 10), y, 1, 16, DRED);
        if (top) { gfill(x - (t == T_CHTL ? 2 : 0), y, 18, 5, WHT); gfill(x, y + 5, 16, 1, LGR); }
        break; }
    case T_CANE:
        for (i = 0; i < 10; i++) gpix(x + 9, y + 5 + i, (i / 2) & 1 ? WHT : RED);
        gpix(x + 8, y + 3, RED); gpix(x + 7, y + 3, WHT); gpix(x + 6, y + 4, RED); gpix(x + 6, y + 5, WHT); gpix(x + 9, y + 4, WHT);
        if ((fno / 10 + tx) % 6 == 0) gpix(x + 10, y + 4, YEL);
        break;
    }
}

static void draw_bg(void)
{
    int x, i, bg = TH.bg;
    if (bg == BG_CAVE) {
        gclear(K);
        for (i = -1; i < 12; i++) {
            int px = i * 28 - ((int)(camx * 0.4f) % 28), k, len = 14 + (i * 37 & 15);
            for (k = 0; k < len; k++) gfill(px + k / 4, 32 + k, (len - k) / 3 + 1, 1, k & 1 ? BLU : NIGHT);
            for (k = 0; k < 10; k++) gpix(px + 6, 160 + k * 3, PUR);
        }
        for (i = 0; i < 20; i++) gpix((i * 61 - (int)(camx * 0.4f)) & 255, 40 + (i * 37) % 120, (fno / 12 + i) % 5 ? NIGHT : CYN);
        return;
    }
    if (bg == BG_SEA) {             /* under the ice: light from above, weed on the floor, bubbles */
        for (i = 0; i < GH; i++) memset(fb + i * GW, C(i < 70 ? BLU : NIGHT), GW);
        for (i = 0; i < 6; i++) {
            int px = i * 52 - ((int)(camx * 0.2f) % 52), k;
            for (k = 0; k < 60; k += 2) gfill(px + k / 3, 34 + k, 10 - k / 8, 1, SKY);
        }
        for (i = -1; i < 12; i++) {
            int px = i * 26 - ((int)(camx * 0.6f) % 26), k, ht = 18 + (i * 29 & 15);
            for (k = 0; k < ht; k++) gpix(px + (int)(2 * sinf(k * 0.4f + fno * 0.05f + i)), 192 - k, k & 3 ? DGRN : GRN);
        }
        for (i = 0; i < 18; i++) {
            int bx = (i * 61 - (int)(camx * 0.5f)) & 255, by = 190 - (int)(fno * (1 + i % 3) / 2 + i * 37) % 160;
            gpix(bx, by, WHT); if (i & 1) gpix(bx + 1, by, CYN);
        }
        return;
    }
    if (bg == BG_SHOP) {            /* the workshop wall: planks, shelves of toys, a row of lit windows */
        gclear(DRED);
        for (i = 0; i < GH; i += 16) gfill(0, i, GW, 1, K);
        for (i = -1; i < 6; i++) {
            int px = i * 64 - ((int)(camx * 0.4f) % 64) + 8;
            gfill(px, 48, 28, 30, K); gfill(px + 2, 50, 24, 26, (fno / 40 + i) & 1 ? YEL : ORG); gfill(px + 13, 50, 2, 26, BRN); gfill(px + 2, 62, 24, 2, BRN);
            gfill(px + 34, 110, 26, 3, BRN);
            gfill(px + 36, 100, 6, 10, RED); gfill(px + 44, 102, 6, 8, GRN); gfill(px + 52, 98, 6, 12, BLU);
        }
        return;
    }
    /* outdoors: sky, stars, moon, then whatever the place has */
    gfill(0, 0, GW, GH, bg == BG_WOODS ? BLU : NIGHT);
    if (bg == BG_WOODS) gfill(0, 96, GW, 60, SKY);
    if (bg == BG_STORM) gfill(0, 0, GW, GH, BLU);
    if (bg != BG_STORM)
        for (i = 0; i < 40; i++) {
            int sx = ((i * 97 + 13) - (int)(camx * 0.05f)) % (GW + 40); if (sx < 0) sx += GW + 40;
            gpix(sx - 20, (i * 53) % 110 + 18, (fno / 16 + i) % 7 ? WHT : YEL);
        }
    if (bg != BG_STORM && bg != BG_WOODS) {
        int r = bg == BG_POLE ? 16 : 10, mx = 200 - (int)(camx * 0.02f) % 300;
        gdisc(mx, 40, r, YEL); if (bg != BG_POLE) gdisc(mx + 4, 37, r - 1, NIGHT);
    }
    if (bg == BG_LAKE || bg == BG_POLE)     /* northern lights */
        for (x = 0; x < GW; x += 2) {
            float wx = x + camx * 0.1f;
            int h = 60 + (int)(14 * sinf(wx * 0.03f + fno * 0.01f) + 6 * sinf(wx * 0.08f));
            gfill(x, h, 1, 10 + (int)(6 * sinf(wx * 0.05f + fno * 0.02f)), (x / 2 + fno / 20) % 3 ? GRN : CYN);
        }
    if (bg == BG_ROOFS) {           /* the town below: dark blocks with lit windows */
        for (i = -1; i < 9; i++) {
            int px = i * 36 - ((int)(camx * 0.3f) % 36), h = 40 + (i * 53 & 31), k;
            gfill(px, GH - 30 - h, 30, h + 30, K);
            for (k = 0; k < 4; k++) gfill(px + 4 + (k & 1) * 12, GH - 24 - h + (k >> 1) * 14 + 4, 6, 6, (i + k + fno / 60) % 3 ? YEL : NIGHT);
        }
        return;
    }
    if (bg == BG_LAKE) {            /* flat ice to the horizon */
        gfill(0, 150, GW, GH - 150, CYN); gfill(0, 150, GW, 2, WHT);
        for (i = 0; i < 14; i++) gfill((i * 47 - (int)(camx * 0.3f)) & 255, 160 + (i * 29) % 40, 14, 1, WHT);
        return;
    }
    for (x = 0; x < GW; x++) {      /* snowy hills */
        float wx = x + camx * 0.25f;
        int h = 130 + (int)(18 * sinf(wx * 0.018f) + 9 * sinf(wx * 0.05f + 1));
        if (bg == BG_STORM) h -= 20 + (int)(10 * sinf(wx * 0.011f));
        gfill(x, h, 1, GH - h, LGR);
        gfill(x, h, 1, 3, WHT);
        if (((int)wx * 7) % 23 == 0) gpix(x, h + 6 + ((int)wx % 11), WHT);
    }
    if (bg == BG_POLE)              /* striped poles along the way */
        for (i = -1; i < 5; i++) {
            int px = i * 72 - ((int)(camx * 0.5f) % 72) + 30, k;
            for (k = 0; k < 44; k++) gfill(px, 142 + k, 4, 1, (k / 4) & 1 ? RED : WHT);
            gdisc(px + 2, 140, 3, YEL);
        }
    else
        for (i = -1; i < (bg == BG_WOODS ? 16 : 8); i++) {   /* pine trees, mid parallax */
            int sp = bg == BG_WOODS ? 24 : 48, px = i * sp - ((int)(camx * 0.5f) % sp) + 20, k, ht = bg == BG_WOODS ? 36 + (i & 1) * 8 : 28;
            for (k = 0; k < ht; k++) gfill(px - k / 3, 178 - ht + k, k / 3 * 2 + 1, 1, k % 7 < 2 ? WHT : DGRN);
            gfill(px - 1, 178, 3, 8, BRN);
        }
    if (bg == BG_STORM)             /* snow driving across */
        for (i = 0; i < 70; i++) {
            int sx = (i * 37 + 9000 - (int)(fno * (3 + i % 3))) & 255, sy = (i * 53 + (int)(fno * (1 + i % 2))) % GH;
            gfill(sx, sy, 3, 1, WHT);
        }
}

static void draw_goal(void)
{
    int gx = lv_goal * 16 - (int)camx, k;
    if (gx < -80 || gx > GW + 16) return;
    gfill(gx + 7, 40, 2, 152, BRN);
    for (k = 0; k < 18; k++) gfill(gx + 8 - k / 2 - 2, 44 + k, k + 4, 1, k % 6 < 1 ? WHT : GRN);
    gpix(gx + 8, 41, YEL); gpix(gx + 7, 42, YEL); gpix(gx + 9, 42, YEL); gpix(gx + 8, 43, YEL);
    for (k = 0; k < 6; k++) gpix(gx + 4 + (k * 5) % 9, 50 + k * 2, (fno / 6 + k) & 1 ? RED : YEL);
    gfill(gx + 4, 188, 8, 4, LGR);
    if (lv_num == NLEVELS) {        /* the last stop: the sleigh, loaded and waiting */
        gx += 44;
        gfill(gx + 4, 168, 44, 16, RED); gfill(gx, 160, 10, 12, RED); gfill(gx + 4, 184, 48, 2, YEL); gfill(gx + 50, 176, 2, 10, YEL);
        gfill(gx + 8, 186, 2, 4, YEL); gfill(gx + 40, 186, 2, 4, YEL); gfill(gx + 2, 190, 52, 2, YEL);
        gdisc(gx + 30, 158, 11, BRN); gfill(gx + 24, 146, 12, 4, YEL);
        gfill(gx + 4, 168, 44, 2, WHT);
        for (k = 0; k < 2; k++) {       /* two reindeer */
            int rx = gx + 62 + k * 22;
            gfill(rx, 172, 14, 8, BRN); gfill(rx + 12, 164, 5, 9, BRN); gfill(rx + 1, 180, 2, 10, BRN); gfill(rx + 10, 180, 2, 10, BRN);
            gpix(rx + 17, 167, k ? RED : K); gfill(rx + 12, 160, 1, 4, ORG); gfill(rx + 15, 160, 1, 4, ORG);
        }
        return;
    }
    /* cottage */
    gx += 48;
    gfill(gx, 128, 64, 64, DRED);
    for (k = 0; k < 64; k += 8) gfill(gx, 128 + k, 64, 1, RED);
    for (k = 0; k < 36; k++) gfill(gx - 6 + k, 128 - k / 2, 76 - 2 * k, 1, k < 4 ? WHT : BRN);
    gfill(gx - 6, 124, 76, 5, WHT);
    gfill(gx + 44, 92, 10, 26, RED); gfill(gx + 42, 90, 14, 4, WHT);
    gfill(gx + 24, 160, 16, 32, BRN); gpix(gx + 36, 176, YEL);
    gfill(gx + 6, 144, 12, 12, (fno / 30) & 1 ? YEL : ORG); gfill(gx + 46, 144, 12, 12, YEL);
    gfill(gx + 11, 144, 2, 12, BRN); gfill(gx + 51, 144, 2, 12, BRN);
}

static void plat_draw(void)
{
    int tx, ty, i;
    char buf[48];
    if (pst == PS_CARD || pst == PS_OVER || pst == PS_WIN) {
        gclear(K);
        if (pst == PS_CARD) {
            sprintf(buf, "WORLD 1-%d", lv_num); gtextc(80, buf, WHT);
            gtextc(96, TH.name, CYN);
            gspr(santa_a, 16, 16, 100, 120, 0);
            sprintf(buf, "x %d", lives); gtext(124, 124, buf, WHT);
            gtextc(170, "KEYS 1-9 AND 0 PICK A LEVEL", LGR);
        } else if (pst == PS_OVER) {
            gtextc(96, "GAME OVER", RED); gtextc(120, "THE SNOWMEN WIN THIS YEAR", LGR);
        } else {
            gtextc(60, "YOU SAVED CHRISTMAS!", YEL);
            gtextc(84, "TEN LEVELS, EVERY CHIMNEY VISITED", WHT);
            sprintf(buf, "SCORE %06d", score); gtextc(110, buf, WHT);
            for (i = 0; i < 5; i++) gspr(i & 1 ? santa_b : santa_a, 16, 16, 56 + i * 30, 140 + (int)(4 * sinf(fno * 0.1f + i)), 0);
            gtextc(180, "THANK YOU FOR PLAYING", CYN);
        }
        return;
    }
    draw_bg();
    for (ty = 0; ty < LH; ty++)
        for (tx = (int)camx / 16; tx <= (int)camx / 16 + 17 && tx < LW; tx++) {
            int t = lv[ty][tx];
            if (t) draw_tile(t, tx * 16 - (int)camx, ty * 16 - (bumpt[ty][tx] > 4 ? 8 - bumpt[ty][tx] : bumpt[ty][tx]), tx, ty);
        }
    draw_goal();
    for (i = 0; i < NENT; i++) {
        Ent *e = &ent[i];
        int x = (int)e->x - (int)camx - 1, y = (int)e->y - 2;
        if (!e->type || !e->active) continue;
        switch (e->type) {
        case E_SNOWMAN: { const Asset *a = nes_art("snowman", (e->t / 12) & 1);
            if (a) gasset(a, x, y + 16 - a->h, e->vx > 0); else gspr((e->t / 12) & 1 ? snowman_b : snowman_a, 16, 16, x, y, e->vx > 0); break; }
        case E_PENGUIN: { const Asset *a = nes_art("penguin", (e->t / 6) & 1);
            if (a) gasset(a, x, y + 16 - a->h, e->vx > 0); else gspr(penguin_a, 16, 16, x, y + ((e->t / 6) & 1), e->vx > 0); break; }
        case E_ICICLE: { int k, sh = e->t > 0 && e->t < 24 ? ((e->t >> 1) & 1) : 0;
            for (k = 0; k < 12; k++) gfill(x + 1 + sh + k / 3, y + 2 + k, 8 - (k / 3) * 2, 1, k & 1 ? CYN : WHT); break; }
        case E_SQUASH: gfill(x + 2, y + 12, 12, 4, WHT); gfill(x + 5, y + 11, 6, 2, K); break;
        case E_FISH: {      /* a fat orange fish, tail flicking */
            int w = (e->t / 8) & 1;
            gfill(x + 2, y + 5, 10, 8, ORG); gfill(x + 3, y + 4, 8, 10, ORG); gfill(x + 4, y + 6, 6, 2, YEL);
            gfill(x + 12, y + 6 - w, 3, 6 + w * 2, RED); gpix(x + 4, y + 7, K); gpix(x + 3, y + 10, DRED); gpix(x + 4, y + 10, DRED);
            break; }
        case E_JELLY: {     /* a jellyfish */
            int k, w = (e->t / 10) & 1;
            gfill(x + 3, y + 2, 10, 2, PUR); gfill(x + 2, y + 4, 12, 5, PUR); gfill(x + 4, y + 3, 4, 2, WHT);
            for (k = 0; k < 4; k++) gfill(x + 3 + k * 3, y + 9, 1, 4 + ((k + w) & 1) * 2, CYN);
            break; }
        case E_POP: draw_tile(T_CANE, x - 4, y, 0, 0); break;
        case E_COCOA: { const Asset *a = nes_art("cocoa", -1); if (a) gasset(a, x, y, 0); else gspr(cocoa, 16, 16, x, y, 0); break; }
        case E_FLOWER: { const Asset *a = nes_art("flower", -1); if (a) gasset(a, x, y, 0); else gspr(flower, 16, 16, x, y, 0); break; }
        case E_1UP:    { const Asset *a = nes_art("oneup", -1);  if (a) gasset(a, x, y, 0); else gspr(oneup, 16, 16, x, y, 0); break; }
        case E_STAR:   { const Asset *a = nes_art("starman", -1); if (a) gasset(a, x, y, 0); else gspr(starman, 16, 16, x, y, 0); break; }
        case E_BALL:   gspr(ball8, 8, 8, x, y, 0); break;
        case E_DEBRIS: gfill(x, y, 6, 6, BRN); gpix(x + 1, y + 1, WHT); break;
        }
    }
    if (P.star) {                           /* the starman's twinkle, four sparks around him */
        int k, x0 = (int)P.x - (int)camx - 2;
        for (k = 0; k < 4; k++) {
            int a_ = (fno * 6 + k * 90) % 360;
            int sx = x0 + 7 + (int)(10 * cosf(a_ * 0.01745f));
            int sy = (int)P.y + P.h / 2 + (int)(12 * sinf(a_ * 0.01745f));
            gpix(sx, sy, ((fno + k) & 2) ? YEL : WHT);
            gpix(sx + 1, sy, ((fno + k) & 2) ? WHT : YEL);
        }
    }
    if (!(P.inv && (P.inv / 5 & 1)) && !(P.star && P.star < 120 && (P.star / 5 & 1))) {
        const char **spr = !P.ground && pst == PS_PLAY ? santa_j : ((int)P.anim & 1) ? santa_b : santa_a;
        int x = (int)P.x - (int)camx - 2;
        if (pst == PS_DIE) spr = santa_j;
        int fr = !P.ground && pst == PS_PLAY ? (TH.water ? 3 - ((fno / 10) & 1) : 3) : ((int)P.anim % 3);
        const Asset *a = pst == PS_DIE ? nes_art(P.big ? "santabig" : "santa", 4) : nes_art(P.big ? "santabig" : "santa", fr);
        if (a) gasset(a, x, (int)P.y + P.h - a->h + 1, P.face < 0);
        else if (P.big) gspr_tall(spr, 16, 16, 8, x, (int)P.y, P.face < 0);
        else gspr(spr, 16, 16, x, (int)P.y - 2, P.face < 0);
    }
    gfill(0, 0, GW, 18, K);
    sprintf(buf, "SANTA %06d", score); gtext(4, 2, buf, WHT);
    sprintf(buf, "x%02d", canes); draw_tile(T_CANE, 104, -2, 0, 0); gtext(118, 2, buf, WHT);
    sprintf(buf, "1-%d", lv_num); gtext(156, 2, buf, WHT);
    sprintf(buf, "T%03d", ptime); gtext(196, 2, buf, ptime < 60 ? RED : WHT);
    sprintf(buf, "LIVES %d", lives < 0 ? 0 : lives); gtext(4, 10, buf, LGR);
}

/* ====================================================== LITTLE ONES ====
 * Three games for very small players.  Nothing can be lost, any key does
 * something nice, and if nobody presses anything for a few seconds each game
 * plays itself, so it is fun just to watch. */
static void gspr2(const char **rows, int w, int h, int x, int y, int flip)      /* sprite at double size */
{
    int i, j;
    for (i = 0; i < h; i++)
        for (j = 0; j < w; j++) {
            char ch = rows[i][flip ? w - 1 - j : j];
            if (ch != '.') gfill(x + j * 2, y + i * 2, 2, 2, cmap[(int)ch]);
        }
}
static void snowfall(int n)
{
    int i;
    for (i = 0; i < n; i++)
        gpix((i * 97 + (int)(fno * (0.2f + (i % 3) * 0.15f))) % GW, (i * 53 + (int)(fno * (0.4f + (i % 4) * 0.2f))) % 190, WHT);
}
#define NSTAR 24
static struct { float x, y, vx, vy; int t, col; } stars[NSTAR];
static void star_burst(float x, float y, int n)
{
    static const int cols[5] = {YEL, WHT, CYN, ORG, RED};
    int i;
    for (i = 0; i < NSTAR && n; i++) if (stars[i].t <= 0) {
        stars[i].x = x; stars[i].y = y; stars[i].vx = (rnd(41) - 20) / 10.0f; stars[i].vy = -(rnd(30) + 8) / 10.0f;
        stars[i].t = 30 + rnd(20); stars[i].col = cols[rnd(5)]; n--;
    }
}
static void stars_step(void)
{
    int i;
    for (i = 0; i < NSTAR; i++) if (stars[i].t > 0) { stars[i].t--; stars[i].x += stars[i].vx; stars[i].y += stars[i].vy; stars[i].vy += 0.08f; }
}
static void stars_draw(void)
{
    int i;
    for (i = 0; i < NSTAR; i++) if (stars[i].t > 0) {
        gfill((int)stars[i].x - 1, (int)stars[i].y, 3, 1, stars[i].col); gfill((int)stars[i].x, (int)stars[i].y - 1, 1, 3, stars[i].col);
    }
}
static void kid_new(void) { memset(stars, 0, sizeof stars); }

/* ---------------------------------------------- CATCH THE PRESENTS ---- */
#define NGIFT 6
static struct { float x, y, vy; int col, state, t; } gift[NGIFT];       /* state 0 none, 1 falling, 2 resting in the snow */
static float c_x, c_sleigh;
static int c_count, c_face, c_drop, c_cheer;
static void catch_new(void) { kid_new(); memset(gift, 0, sizeof gift); c_x = 112; c_sleigh = -60; c_count = 0; c_drop = 40; c_cheer = 0; }
static void catch_step(void)
{
    static const int cols[5] = {RED, GRN, BLU, PUR, ORG};
    int i, target = -1;
    float best = 1e9f;
    c_sleigh += 0.8f;
    if (c_sleigh > GW + 60) c_sleigh = -60;
    if (--c_drop <= 0 && c_sleigh > 16 && c_sleigh < GW - 32) {
        for (i = 0; i < NGIFT; i++) if (!gift[i].state) {
            gift[i].state = 1; gift[i].x = c_sleigh + 8; gift[i].y = 44; gift[i].vy = 0.6f; gift[i].col = cols[rnd(5)];
            c_drop = 70 + rnd(50); break;
        }
    }
    for (i = 0; i < NGIFT; i++) if (gift[i].state == 1 && gift[i].y < best) { best = gift[i].y; target = i; }
    for (i = 0; i < NGIFT; i++) if (gift[i].state == 1 && (target < 0 || gift[i].y > gift[target].y)) target = i;   /* the lowest one */
    if (idle > 300 && target >= 0) {            /* nobody playing: Santa goes for the nearest present himself */
        float d = gift[target].x - 8 - c_x;
        if (d > 3) { c_x += 2; c_face = 0; } else if (d < -3) { c_x -= 2; c_face = 1; }
    } else {
        if (kl) { c_x -= 2.5f; c_face = 1; }
        if (kr) { c_x += 2.5f; c_face = 0; }
    }
    if (c_x < 0) c_x = 0;
    if (c_x > GW - 32) c_x = GW - 32;
    for (i = 0; i < NGIFT; i++) {
        if (gift[i].state == 1) {
            gift[i].y += gift[i].vy; if (gift[i].vy < 1.3f) gift[i].vy += 0.01f;
            if (gift[i].y > 150 && gift[i].y < 178 && gift[i].x > c_x - 12 && gift[i].x < c_x + 30) {
                gift[i].state = 0; c_count++; audio_sfx(SFX_COIN); star_burst(gift[i].x + 6, gift[i].y, 6);
                if (c_count % 10 == 0) { c_cheer = 120; audio_sfx(SFX_POWER); star_burst(GW / 2, 90, 20); }
            } else if (gift[i].y >= 180) { gift[i].y = 180; gift[i].state = 2; gift[i].t = 240; audio_sfx(SFX_BUMP); }
        } else if (gift[i].state == 2 && --gift[i].t <= 0) gift[i].state = 0;
    }
    if (c_cheer) c_cheer--;
}
static void catch_draw(void)
{
    char buf[24];
    int i, sx = (int)c_sleigh;
    gclear(NIGHT);
    snowfall(50);
    gdisc(214, 30, 14, WHT); gdisc(208, 26, 12, NIGHT);                 /* moon */
    gfill(0, 192, GW, 32, WHT); gfill(0, 192, GW, 2, LGR);
    /* the sleigh and one reindeer, crossing the sky */
    gfill(sx, 30, 26, 8, RED); gfill(sx - 2, 38, 30, 2, YEL); gfill(sx + 4, 22, 8, 8, DRED); gfill(sx + 6, 18, 5, 5, SKIN);
    gfill(sx + 34, 30, 16, 7, BRN); gfill(sx + 48, 24, 6, 7, BRN); gfill(sx + 36, 37, 2, 6, BRN); gfill(sx + 46, 37, 2, 6, BRN);
    gline(sx + 50, 24, sx + 48, 18, BRN); gline(sx + 52, 24, sx + 55, 18, BRN); gline(sx + 26, 33, sx + 34, 33, YEL);
    for (i = 0; i < NGIFT; i++) if (gift[i].state) {
        int x = (int)gift[i].x, y = (int)gift[i].y;
        gfill(x, y, 14, 12, gift[i].col); gfill(x + 6, y, 2, 12, YEL); gfill(x, y + 5, 14, 2, YEL);
        gfill(x + 4, y - 3, 3, 3, YEL); gfill(x + 8, y - 3, 3, 3, YEL);
    }
    gspr2((fno / 8) & 1 ? santa_b : santa_a, 16, 16, (int)c_x, 160, c_face);
    stars_draw();
    sprintf(buf, "PRESENTS %d", c_count); gtexts(8, 6, buf, WHT);
    if (c_cheer) gtextc(100, "HO HO HO!", (fno / 4) & 1 ? YEL : RED);
    if (idle > 300) gtextc(210, "PRESS LEFT OR RIGHT", (fno / 30) & 1 ? CYN : LGR);
}

/* ------------------------------------------------- BUILD A SNOWMAN ---- */
static int s_parts, s_wait, s_dance, s_auto;
static float s_drop;
static void snow_new(void) { kid_new(); s_parts = 0; s_wait = 0; s_dance = 0; s_drop = 0; s_auto = 0; }
static void snow_step(void)
{
    if (s_drop > 0) { s_drop -= 6; if (s_drop <= 0) { s_drop = 0; audio_sfx(SFX_BUMP); } }
    if (s_wait) s_wait--;
    if (s_dance) {
        if (--s_dance == 0) snow_new();
        else if (s_dance % 24 == 0) { star_burst(60 + rnd(136), 60 + rnd(80), 5); audio_sfx(SFX_TING); }
        return;
    }
    if (idle > 240) { if (++s_auto > 80) { s_auto = 0; anykey = 1; } } else s_auto = 0;
    if (anykey && !s_wait && s_drop == 0) {
        s_parts++; s_drop = 120; s_wait = 18; audio_sfx(SFX_JUMP);
        if (s_parts >= 8) { s_dance = 330; audio_sfx(SFX_POWER); star_burst(128, 80, 20); }
    }
}
static void snow_draw(void)
{
    static const char *names[9] = {"PRESS ANY KEY!", "A BIG SNOWBALL", "A MIDDLE SNOWBALL", "A HEAD", "TWO EYES AND A SMILE",
                                   "A CARROT NOSE", "A TOP HAT", "A WARM SCARF", "HELLO, SNOWMAN!"};
    int sway = s_dance ? (int)(6 * sinf(fno * 0.2f)) : 0, hop = s_dance ? (int)(4 * fabsf(sinf(fno * 0.2f))) : 0;
    int cx = 128 + sway, by = 188 - hop, i;
    gclear(SKY);
    gfill(0, 180, GW, 44, WHT);
    gdisc(40, 190, 40, WHT); gdisc(220, 196, 50, WHT);
    snowfall(40);
#define DROP(k) (s_parts == (k) && !s_dance ? (int)s_drop : 0)
    if (s_parts >= 1) { gdisc(cx - sway / 2, by - 30 - DROP(1), 34, LGR); gdisc(cx - sway / 2 - 2, by - 32 - DROP(1), 32, WHT); }
    if (s_parts >= 2) { gdisc(cx, by - 80 - DROP(2), 25, LGR); gdisc(cx - 2, by - 82 - DROP(2), 23, WHT);
                        for (i = 0; i < 3; i++) gdisc(cx, by - 92 + i * 12 - DROP(2), 2, K); }
    if (s_parts >= 3) { gdisc(cx + sway / 2, by - 120 - DROP(3), 18, LGR); gdisc(cx + sway / 2 - 1, by - 121 - DROP(3), 16, WHT); }
    if (s_parts >= 4) { int y = by - 124 - DROP(4), x = cx + sway / 2;
                        gdisc(x - 6, y, 2, K); gdisc(x + 6, y, 2, K);
                        for (i = -2; i <= 2; i++) gpix(x + i * 3, y + 10 - (i * i) / 2, K), gpix(x + i * 3 + 1, y + 10 - (i * i) / 2, K); }
    if (s_parts >= 5) { int y = by - 119 - DROP(5), x = cx + sway / 2; gfill(x, y, 12, 3, ORG); gfill(x + 10, y + 1, 5, 1, ORG); }
    if (s_parts >= 6) { int y = by - 150 - DROP(6), x = cx + sway / 2; gfill(x - 16, y + 12, 32, 4, K); gfill(x - 10, y - 8, 20, 20, K); gfill(x - 10, y + 6, 20, 3, RED); }
    if (s_parts >= 7) { int y = by - 104 - DROP(7), x = cx + sway / 4; gfill(x - 18, y, 36, 6, RED); gfill(x + 8, y + 4, 7, 22, RED); gfill(x + 8, y + 22, 7, 2, YEL); }
    if (s_parts >= 8) {            /* stick arms, waving */
        int w = (int)(8 * sinf(fno * 0.3f));
        gline(cx - 22, by - 84, cx - 50, by - 104 + w, BRN); gline(cx - 50, by - 104 + w, cx - 56, by - 112 + w, BRN);
        gline(cx + 22, by - 84, cx + 50, by - 104 - w, BRN); gline(cx + 50, by - 104 - w, cx + 56, by - 112 - w, BRN);
    }
#undef DROP
    stars_draw();
    gtextc(8, "BUILD A SNOWMAN", BLU);
    gtextc(206, names[s_parts > 8 ? 8 : s_parts], s_dance ? ((fno / 4) & 1 ? RED : BLU) : K);
}

/* ---------------------------------------------------- JINGLE KEYS ---- */
#define NBULB 14
static int j_glow[NBULB], j_star, j_auto, j_step, j_count;
static const signed char j_bx[NBULB] = {0, -14, 14, -26, 0, 26, -38, -12, 12, 38, -50, -24, 24, 50};
static const unsigned char j_by[NBULB] = {52, 74, 74, 98, 96, 98, 124, 122, 122, 124, 152, 150, 150, 152};
static void jingle_new(void) { kid_new(); memset(j_glow, 0, sizeof j_glow); j_star = 0; j_auto = 0; j_step = 0; j_count = 0; }
static void jingle_ring(int b)
{
    j_glow[b % NBULB] = 40; j_star = 20; j_count++;
    audio_sfx(SFX_CHIME);
    star_burst(128 + j_bx[b % NBULB], j_by[b % NBULB], 4);
}
static void jingle_step(void)
{
    static const char tune[] = "x.x.x...x.x.x...x.x.x.x.x.......";     /* a jingling rhythm for when it plays itself */
    int i;
    if (anykey) jingle_ring(lastkey * 5 + lastkey / 3);
    if (idle > 300 && ++j_auto >= 12) { j_auto = 0; if (tune[j_step % 32] == 'x') jingle_ring(j_step * 3); j_step++; }
    for (i = 0; i < NBULB; i++) if (j_glow[i]) j_glow[i]--;
    if (j_star) j_star--;
}
static void jingle_draw(void)
{
    static const int cols[5] = {RED, YEL, BLU, ORG, PUR};
    char buf[24];
    int i, y;
    gclear(NIGHT);
    snowfall(40);
    gfill(0, 196, GW, 28, WHT);
    gfill(120, 176, 16, 22, BRN);
    for (y = 0; y < 140; y++) {                 /* the tree, in three tiers */
        int tier = y / 47, w = 10 + (y - tier * 47) * (3 + tier) / 3 + tier * 14;
        gfill(128 - w / 2, 40 + y, w, 1, (y % 47) > 40 ? DGRN : GRN);
    }
    for (i = 0; i < NBULB; i++) {
        int x = 128 + j_bx[i], on = j_glow[i];
        if (on) gdisc(x, j_by[i], 5 + on / 8, WHT);
        gdisc(x, j_by[i], on ? 4 : 3, cols[i % 5]);
    }
    {   /* star on top */
        int c = j_star ? ((fno / 2) & 1 ? WHT : YEL) : YEL, r = j_star ? 9 : 7;
        gfill(128 - r, 36, r * 2 + 1, 3, c); gfill(127, 37 - r, 3, r * 2 + 1, c); gdisc(128, 37, 3, c);
    }
    stars_draw();
    gtextc(8, "JINGLE KEYS", YEL);
    sprintf(buf, "%d JINGLES", j_count); gtexts(8, 208, buf, K);
    gtexts(128, 208, "PRESS ANY KEYS!", (fno / 30) & 1 ? RED : BLU);
}

/* ============================================================ MENU ==== */
static void cart_menu_draw(void)
{
    int i;
    const Asset *title = nes_art("title", -1);
    if (title) {   /* full-screen title art, menu text drawn over it */
        gclear(K);
        gasset(title, 0, 0, 0);
        gtextc(41, "XMAS 2026", YEL);          /* the art's own banner line is left blank for this */
        for (i = 0; i < N_ITEMS; i++) {
            int y = menu_y(i);
            if (i == menu_sel) { gfill(36, y - 5, 184, 18, BLU); gspr(santa_a, 16, 16, 40, y - 4, 0); }
            gtexts(64, y, item_title(i), i == menu_sel ? WHT : LGR);
        }
        return;
    }
    gclear(NIGHT);
    for (i = 0; i < 70; i++) {
        int x = (i * 97 + (int)(fno * (0.3f + (i % 3) * 0.2f))) % GW, y = (i * 53 + (int)(fno * (0.5f + (i % 4) * 0.25f))) % GH;
        gpix(x, y, WHT);
    }
    gfill(0, 16, GW, 26, DRED);
    gtextc(20, "DANDY ENTERTAINMENT SYSTEM", YEL);
    gtextc(31, "XMAS 2026", WHT);
    for (i = 0; i < N_ITEMS; i++) {
        int y = menu_y(i);
        if (i == menu_sel) {
            gfill(36, y - 5, 184, 18, BLU);
            gspr((fno / 10) & 1 ? santa_b : santa_a, 16, 16, 40, y - 4, 0);
        }
        gtexts(64, y, item_title(i), i == menu_sel ? WHT : LGR);
    }
    gtextc(176, "ARROWS + ENTER TO PLAY", CYN);
    gtextc(190, "THREE GAMES FOR LITTLE ONES", LGR);
    gtextc(206, "(C) 2026 DANDY RADIO CORP", LGR);
}

static void start_game(int g)
{
    game = g; paused = 0;
    switch (g) {
    case 0: plat_new(); break;
    case 1: catch_new(); break;
    case 2: snow_new(); break;
    case 3: jingle_new(); break;
    }
    audio_sfx(SFX_POWER);
}

static void step(void)
{
    read_pad();
    fno++;
    if (paused) return;
    if (game != 0) mus_set(-1);
    if (game > 0) stars_step();
    switch (game) {
    case -1:
        if (pu_) { menu_sel = (menu_sel + N_ITEMS - 1) % N_ITEMS; audio_sfx(SFX_CLICK); }
        if (pd_) { menu_sel = (menu_sel + 1) % N_ITEMS; audio_sfx(SFX_CLICK); }
        if (pa_) start_game(menu_sel);
        break;
    case 0: plat_step(); break;
    case 1: catch_step(); break;
    case 2: snow_step(); break;
    case 3: jingle_step(); break;
    default: break;
    }
}

static void render(void)
{
    switch (game) {
    case -1: cart_menu_draw(); break;
    case 0: plat_draw(); break;
    case 1: catch_draw(); break;
    case 2: snow_draw(); break;
    case 3: jingle_draw(); break;
    default: break;
    }
    if (paused) { gfill(88, 100, 80, 20, K); gtextc(106, "PAUSE", WHT); }
    has_frame = 1;
}

/* ============================================================= API ==== */
static Rect r_bezel, r_screen, r_cap;

void games_init(void)
{
    init_cmap();
    r_screen.x = SX; r_screen.y = SY; r_screen.w = GW * 2; r_screen.h = GH * 2;
    r_bezel.x = SX - 18; r_bezel.y = SY - 18; r_bezel.w = GW * 2 + 36; r_bezel.h = GH * 2 + 36;
    r_cap.x = r_bezel.x; r_cap.y = r_bezel.y - 22; r_cap.w = r_bezel.w; r_cap.h = 22;
    gclear(K);
}

void games_reset(void) { game = -1; menu_sel = 0; paused = 0; has_frame = 0; gclear(K); }
int games_is_open(void) { return is_open; }
/* is this rectangle entirely behind the game's TV?  (then nothing under it needs drawing) */
int games_covers(const Rect *r) { return is_open && r->x >= r_bezel.x && r->y >= r_bezel.y && r->x + r->w <= r_bezel.x + r_bezel.w && r->y + r->h <= r_bezel.y + r_bezel.h; }
int games_has_frame(void) { return has_frame; }
int games_opaque(Rect *o) { if (is_open) *o = r_bezel; return is_open; }
void games_open(void) { int i; if (!is_open) { is_open = 1; acc = 0; for (i = 0; i < 128; i++) key_hit[i] = 0; read_pad(); render(); dirty_all(); } }
/* A cartridge slotted in from the room: straight into that game, no menu. */
void games_pick(int g) { if (g >= 0 && g < N_ITEMS) { menu_sel = g; start_game(g); render(); dirty_all(); } }
void games_close(void) { if (is_open) { is_open = 0; dirty_all(); } }

void games_palette(unsigned char *pal48) { memcpy(pal48, gpal, 48); }

/* the game's picture, shrunk to the room's television */
void games_tv_frame(unsigned char *d, int w, int h)
{
    static short col[SCR_W];
    int x, y;
    for (x = 0; x < w; x++) col[x] = (short)(x * GW / w);
    for (y = 0; y < h; y++) {
        const unsigned char *q = fb + (y * GH / h) * GW;
        for (x = 0; x < w; x++) *d++ = q[col[x]];
    }
}

void games_update(double dt)
{
    int n = 0;
    if (!is_open) return;
    acc += dt;
    while (acc >= 1.0 / 60 && n < 8) { step(); acc -= 1.0 / 60; n++; }
    if (acc > 0.1) acc = 0;
    if (n) { render(); dirty_addr(&r_screen); }
    { static int cap_game = -2; if (game != cap_game) { cap_game = game; dirty_addr(&r_cap); } }      /* the caption names the game */
}

void games_key(int k)
{
    if (k == 27) {
        if (game >= 0) { game = -1; paused = 0; audio_sfx(SFX_CLICK); }
        else games_close();
    } else if (k == 13) {
        if (game == -1) start_game(menu_sel);
        else if (game == 0 && (pst == PS_OVER || pst == PS_WIN)) game = -1;
        else if (game < 4) { paused = !paused; audio_sfx(SFX_CLICK); }      /* on a cartridge, Enter is its Start button */
    }
    dirty_addr(&r_cap);
}

int games_hover(int x, int y)
{
    if (!rect_hit(&r_bezel, x, y)) return 1;
    if (game == -1 && rect_hit(&r_screen, x, y)) {
        int gy = (y - SY) / 2, i;
        for (i = 0; i < N_ITEMS; i++) if (gy >= menu_y(i) - 5 && gy < menu_y(i) + 13) return 1;
    }
    return 0;
}

int games_mouse(void)
{
    if (!is_open) return 0;
    if (!(mouse.pressed & 1)) return 1;
    if (!rect_hit(&r_bezel, mouse.x, mouse.y)) { games_close(); return 1; }
    if (game == -1 && rect_hit(&r_screen, mouse.x, mouse.y)) {
        int gy = (mouse.y - SY) / 2, i;
        for (i = 0; i < N_ITEMS; i++)
            if (gy >= menu_y(i) - 5 && gy < menu_y(i) + 13) { menu_sel = i; start_game(i); break; }
    }
    return 1;
}

void games_draw(const Rect *clip)
{
    Rect ov;
    int x0, x1, y0, y1, y, x;
    if (!is_open) return;
    ov = rect_union(&r_bezel, &r_cap);
    if (!rect_overlap(clip, &ov)) return;
    gfx_clip(clip);
    if (clip->x < SX || clip->y < SY || clip->x + clip->w > SX + GW * 2 || clip->y + clip->h > SY + GH * 2) {
    /* TV bezel (not needed when only the picture is being redrawn) */
    gfx_fill(r_bezel.x, r_bezel.y, r_bezel.w, r_bezel.h, PAL_DGRAY);
    gfx_fill(r_bezel.x + 3, r_bezel.y + 3, r_bezel.w - 6, 2, PAL_GRAY);
    gfx_fill(r_bezel.x + 10, r_bezel.y + 10, r_bezel.w - 20, r_bezel.h - 20, PAL_BLACK);
    {
        const char *cap = game >= 0 ? item_title(game) : "DANDY ENTERTAINMENT SYSTEM";
        char line[96];
        sprintf(line, 0 ? "%s   ARROWS  Z=A  X=B  ENTER=START  TAB=SELECT  ESC=%s" : "%s   ARROWS  Z  X  ENTER=PAUSE  ESC=%s", cap, game >= 0 ? "MENU" : "CLOSE");
        gfx_fill(r_cap.x + 2, r_cap.y + 2, r_cap.w - 4, 19, PAL_BLACK);
        gfx_text(r_cap.x + 7, r_cap.y + 4, line, PAL_AMBER);
    }
    }
    x0 = clip->x > SX ? clip->x : SX;
    y0 = clip->y > SY ? clip->y : SY;
    x1 = clip->x + clip->w < SX + GW * 2 ? clip->x + clip->w : SX + GW * 2;
    y1 = clip->y + clip->h < SY + GH * 2 ? clip->y + clip->h : SY + GH * 2;
    /* The caption bar reaches past the picture, so a dirty rectangle can meet this view
       without meeting the picture at all.  Then x1 < x0, and the memcpy below would be
       asked for a negative run - which, as a length, is four thousand million bytes. */
    if (x1 <= x0 || y1 <= y0) return;
    for (y = y0; y < y1; y++) {
        const unsigned char *src = fb + ((y - SY) >> 1) * GW;
        unsigned char *dst = back + y * SCR_W;
        /* each game pixel is 2x2: the second line of a pair is a copy of the first */
        if (y > y0 && ((y - SY) & 1)) { memcpy(dst + x0, dst - SCR_W + x0, x1 - x0); continue; }
        x = x0;
        if ((x - SX) & 1) { dst[x] = src[(x - SX) >> 1]; x++; }
        for (; x + 1 < x1; x += 2) dst[x] = dst[x + 1] = src[(x - SX) >> 1];
        if (x < x1) dst[x] = src[(x - SX) >> 1];
    }
}
