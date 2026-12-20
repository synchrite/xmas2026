/* The track list: the cassette lying below the deck, and beside it its case, with the titles
 * written by hand on the ruled card inside.
 *
 * The cards are drawn after scans of real ones that the owner supplied on 16 Dec 2026, one kind
 * to a tape: letters in black circles, big plain letters with boxes to tick, the chrome card
 * with its red rule and dotted lines, black index tabs under a red loop, the orange one, letters
 * in black squares, the smoked case.  The cassettes are drawn after photographs of his too
 * (assets/source/cassette).  Nothing is a picture, and the makers' names are not on them: the
 * brands are the house's own.  The titles are "written" with a small stroke font, wobbling a
 * little so they look done with a pen.  A click on one winds the tape to that track; the track
 * that is playing is marked in red, so this is the now-playing display as well. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

#define TW 386              /* one side of a cassette */
#define TH 230
static const Rect R = {8, 364, 784, TH};
#define CW 390              /* the case beside it */
#define CARD_X (R.x + R.w - CW)
#define K_X 15              /* the card within the case: its left edge, width, top and header */
#define K_W 360
#define K_Y 8
#define K_HEAD 47
#define PITCH cpitch        /* ten ruled lines, two to a track: what it is from, and what it is */
static int cpitch = 15, lpitch = 15;        /* how far apart this tape's card, and its label, are ruled */
#define COL(s) (K_X + 5 + (s) * (K_W / 2))
#define COL_W (K_W / 2 - 10)
#define LINE0 28            /* where the little figure on the label hangs from (linerart.h) */
#define L_TITLE 46          /* the label's rules: one for the name, and the last of those under it */
#define L_LAST 80
#define L_INK 36            /* where the writing on the label starts, and how far the short rules run */
#define L_SHORT (TW - 112)

/* Who wrote this tape out, and with what: a blue ballpoint, a black felt marker, a pencil, a green
   ballpoint, a black fine-liner held leaning backwards.  Ink; lean, in hundredths of a letter's
   width for each unit of height; whether the point is broad; the width of the hand, per cent. */
static const struct { unsigned char ink[3]; signed char lean; unsigned char heavy, wide; } pens[] = {
    {{ 30, 44,132}, 22, 0, 93}, {{ 24, 22, 26}, 6, 1, 112}, {{ 72, 72, 78}, 30, 0, 88},
    {{ 20,104, 64}, 14, 0, 97}, {{ 40, 36, 60}, -10, 0, 90}};
static const unsigned char pen_of[NUM_TAPES] = {0, 1, 2, 3, 4, 2, 1, 0, 3, 4, 1, 2, 0, 3};
static int pn, c_pen;

/* The pen font: each glyph is strokes of points "xy" on a 5 x 9 grid (x 0-4; y 0 = top of a
   capital, 6 = the line, 8 = below it).  A space separates strokes. */
static const char *pen[96] = {
    /* 32 */ "", "20 24 26 26", "10 12 30 32", "12 42 04 34 20 06 40 26", "", "", "46 11 10 20 21 05 16 26 44", "20 22",
    /* (  */ "30 12 14 36", "10 32 34 16", "12 34 32 14 23 23", "21 25 03 43", "26 17", "03 33", "16 16", "40 06",
    /* 0  */ "10 02 04 16 36 44 42 30 10", "11 20 26 16 36", "01 10 30 41 42 06 46", "01 10 30 41 42 33 13 33 44 45 36 16 05",
             "30 04 44 30 36", "40 00 03 33 44 45 36 16 05", "40 20 03 05 16 36 45 44 33 03", "00 40 16",
             "13 02 01 10 30 41 42 33 13 04 05 16 36 45 44 33", "06 26 43 41 30 10 01 02 13 43",
    /* :  */ "22 22 25 25", "22 22 26 17", "", "12 42 14 44", "", "01 10 30 41 22 24 26 26", "",
    /* A  */ "06 20 46 14 34", "06 00 30 41 32 03 33 44 45 36 06", "41 30 10 02 04 16 36 45", "00 06 26 44 42 20 00",
             "40 00 06 46 03 33", "40 00 06 03 33", "41 30 10 02 04 16 36 45 43 23", "00 06 40 46 03 43",
             "10 30 20 26 16 36", "20 40 30 35 26 16 05", "00 06 40 03 46", "00 06 46", "06 00 23 40 46", "06 00 46 40",
             "10 02 04 16 36 44 42 30 10", "06 00 30 41 42 33 03", "10 02 04 16 36 44 42 30 10 25 47", "06 00 30 41 42 33 03 23 46",
             "41 30 10 01 02 13 33 44 45 36 16 05", "00 40 20 26", "00 05 16 36 45 40", "00 26 40", "00 16 21 36 40",
             "00 46 40 06", "00 23 40 23 26", "00 40 06 46",
    /* [  */ "", "", "", "", "", "",
    /* a  */ "43 32 12 04 16 36 45 42 46", "00 06 03 12 32 44 36 16 05", "43 32 12 04 16 36 45", "40 46 43 32 12 04 16 36 45",
             "04 44 43 32 12 04 16 36 45", "30 20 11 16 02 32", "43 32 12 04 16 36 45 42 47 38 18 07", "00 06 03 12 32 43 46",
             "22 26 20 20", "32 37 28 18 30 30", "00 06 32 04 36", "20 26", "02 06 03 12 23 26 23 32 43 46", "02 06 03 12 32 43 46",
             "12 04 16 36 44 32 12", "02 08 03 12 32 44 36 16 05", "42 48 43 32 12 04 16 36 45", "02 06 04 12 32 43",
             "42 12 03 14 34 45 36 06", "10 15 26 36 02 32", "02 05 16 36 45 42 46", "02 26 42", "02 16 22 36 42",
             "02 46 42 06", "02 26 42 26 18 08", "02 42 06 46", "", "", "", "", ""};
/* strokes that start a new pen-down inside a glyph: where the listed point index begins a new stroke.
   Encoded per glyph as the number of points in each stroke, so one string can hold several strokes. */
static const char *pen_cut[96] = {
    "", "22", "22", "2222", "", "", "9", "2",
    "4", "4", "222", "22", "2", "2", "2", "2",
    "9", "32", "7", "76", "32", "9", "A", "3", "G", "A",
    "22", "22", "", "22", "", "62", "",
    "32", "65", "8", "7", "42", "32", "A", "222", "222", "25", "23", "3", "5", "4",
    "9", "7", "92", "72", "C", "22", "6", "3", "5", "22", "32", "4",
    "", "", "", "", "", "",
    "72", "27", "7", "27", "9", "42", "75", "25", "22", "42", "23", "2", "244", "25",
    "7", "27", "27", "24", "8", "42", "52", "3", "5", "22", "24", "4", "", "", "", "", ""};

static int c_ink, c_red, c_marker, c_hi;
static int inited = 0, hover = -1, shown_tape = -1;
static unsigned rs;
static float rnd1(void) { rs = rs * 1103515245u + 12345u; return ((rs >> 16) & 1023) / 511.5f - 1; }      /* -1 .. 1 */

static void line(int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy, e2;
    for (;;) {
        gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static int cut_len(char c) { return c >= 'A' ? c - 'A' + 10 : c - '0'; }

/* width of a string in grid units (title case is applied when drawing, not here) */
static int pen_units(const char *s) { int n = 0; for (; *s; s++) n += *s == ' ' ? 4 : 6; return n; }

/* write s with the pen on the rule at y, starting at x, in at most w pixels, the rules being row
   apart.  The letters stand gap pixels above the rule and their tails stop just short of it; the
   capitals are as tall as leaves the rule above clear too, and the hand only ever wanders upwards. */
static void pen_text(int x, int y, const char *s, int w, int row, int ink, int heavy, unsigned seed, int titlecase)
{
    int first = 1, caps = 0, gap = row > 17 ? 4 : 3, u = pen_units(s);
    float cx = (float)x, drift = 0, uy = (row - gap - 2.6f) / 6, ux = uy * pens[pn].wide / 100, lean = pens[pn].lean / 100.0f;
    if (u * ux > w) ux = w / (float)u;
    y -= gap; heavy |= pens[pn].heavy;
    rs = seed * 2654435761u + 99;
    for (; *s; s++) {
        int ch = (unsigned char)*s, pi = 0;
        const char *g, *cut;
        float jx = rnd1() * 0.5f, jy = rnd1() * 0.2f - 0.2f;
        if (ch == ' ') { cx += 4 * ux; first = 1; continue; }
        if (first) { int n = (int)strcspn(s, " -/()"); caps = (int)strcspn(s, "AEIOUY") >= n || (n == 2 && s[0] == 'I' && s[1] == 'I'); }      /* DKC, II: initials and numerals stay as they are */
        if (titlecase && ch >= 'A' && ch <= 'Z' && !first && !caps) ch += 32;
        first = ch == '/' || ch == '-' || ch == '(';
        if (ch < 32 || ch > 127) continue;
        g = pen[ch - 32]; cut = pen_cut[ch - 32];
        drift += rnd1() * 0.18f;                     /* the line of writing wanders a little */
        if (drift > 0) drift = 0;
        if (drift < -0.8f) drift = -0.8f;
        while (*cut) {
            int n = cut_len(*cut++), k, px = 0, py = 0;
            for (k = 0; k < n && g[0] && g[1]; k++) {
                int gx = g[0] - '0', gy = g[1] - '0';
                int qx = (int)(cx + (gx + (6 - gy) * lean) * ux + jx + 0.5f), qy = (int)(y - (6 - gy) * (gy > 6 ? (gap - 1) * 0.5f : uy) + jy + drift + 0.5f);
                if (k) { line(px, py, qx, qy, ink); if (heavy) line(px + 1, py, qx + 1, qy, ink); }
                else if (n == 1 || (g[2] == ' ' || !g[2])) gfx_pixel(qx, qy, ink);
                px = qx; py = qy;
                g += 2; if (*g == ' ') g++;
                pi++;
            }
        }
        cx += 6 * ux;
    }
}

Rect liner_rect(void) { return R; }

static Rect line_rect(int side, int i)
{
    Rect q;
    q.x = CARD_X + COL(side); q.w = COL_W;
    q.y = R.y + K_HEAD + i * 2 * PITCH + 1; q.h = 2 * PITCH - 1;
    return q;
}

/* which track line is under the pointer: side * 5 + index, or -1 */
int liner_hit(int x, int y)
{
    int s, i;
    for (s = 0; s < 2; s++) for (i = 0; i < 5; i++) {
        Rect q = line_rect(s, i);
        const char *t = shown_tape < 0 ? NULL : music_side_title(shown_tape, s, i);
        if ((t && *t) && rect_hit(&q, x, y)) return s * 5 + i;      /* a blank line is not a track */
    }
    return -1;
}
/* the pointer moved: returns 1 if the highlighted line changed (the card needs redrawing) */
int liner_hover(int x, int y) { int h = liner_hit(x, y); if (h == hover) return 0; hover = h; return 1; }

/* ---- the shell, drawn once when the tape changes and then only copied ---- */
extern unsigned char rom_font8[256 * 8];
static unsigned char face[2][TW * TH];
static int face_tape = -1;
static unsigned char *fp;

static int fw = TW;             /* how wide the picture being drawn is */
static void bx(int x, int y, int w, int h, int c)
{
    if (x < 0) { w += x; x = 0; }
    if (x + w > fw) w = fw - x;
    for (; w > 0 && h > 0; h--, y++) if (y >= 0 && y < TH) memset(fp + y * fw + x, c, w);
}
/* a ring from radius r0 out to r1, kept inside the rows y0..y1 */
static void rg(int cx, int cy, int r0, int r1, int c, int y0, int y1)
{
    int x, y;
    for (y = -r1; y <= r1; y++) for (x = -r1; x <= r1; x++) {
        int d = x * x + y * y, px = cx + x, py = cy + y;
        if (d <= r1 * r1 + r1 && d >= r0 * r0 && px >= 0 && px < fw && py >= y0 && py < y1) fp[py * fw + px] = (unsigned char)c;
    }
}
static void rnd_box(int x, int y, int w, int h, int r, int c)
{
    int j;
    for (j = 0; j < h; j++) {
        int k = j < r ? r - j : j >= h - r ? r - (h - 1 - j) : 0, in = k ? r - (int)sqrtf((float)(r * r - k * k)) : 0;
        bx(x + in, y + j, w - 2 * in, 1, c);
    }
}
static int tx(int x, int y, const char *t, int k, int lean, int c)       /* printed lettering, k times the size, leaning or not */
{
    int r, b, i, j;
    for (; *t; t++, x += 8 * k) for (r = 0; r < 8; r++) for (b = 0; b < 8; b++)
        if (rom_font8[(unsigned char)*t * 8 + r] & (0x80 >> b))
            for (j = 0; j < k; j++) for (i = 0; i < k; i++) {
                int px = x + b * k + i + (lean ? (7 * k - r * k - j) / 3 : 0), py = y + r * k + j;
                if (px >= 0 && px < fw && py >= 0 && py < TH) fp[py * fw + px] = (unsigned char)c;
            }
    return x;
}

/* shell, paper, the label's lower half, its accent, the ink its printing is in; how it is
   decorated; whether the shell is ribbed and screwed; what it says */
enum { D_STRIPES, D_BAND, D_RINGS, D_BLOCK, D_BARS, D_SLANT, D_GRAPH };
static const struct { unsigned char sh[3], pa[3], lo[3], ac[3], in[3], deco, rib, screws; const char *brand, *type; } look[] = {
    {{ 34, 32, 36}, {244,238,228}, {176,142, 96}, {240, 62, 36}, { 40, 30, 24}, D_STRIPES, 1, 0, "DANDY STEREO", "C-60"},
    {{232, 92, 34}, {236,242,232}, {236,242,232}, { 44,160, 84}, {250,248,240}, D_BAND,    0, 0, "LN JOLLY",     "C60"},
    {{226,222,212}, {240,240,236}, {240,240,236}, { 34,104,176}, { 20, 24, 40}, D_RINGS,   0, 0, "UNIVERSE",     "C-90"},
    {{198,196,192}, {244,242,236}, {240,240,236}, { 50, 90,170}, { 40, 60,140}, D_GRAPH,   0, 1, "REGAL",        "C-60"},
    {{ 30, 30, 34}, {236,240,240}, { 76,182,220}, { 30, 90,140}, { 16, 24, 36}, D_BLOCK,   0, 1, "FERRO",        "C-90"},
    {{222,212,180}, {246,240,212}, {242,196, 40}, { 24, 22, 24}, {242,196, 40}, D_BARS,    0, 1, "MASTER",       "C-60"},
    {{176,184,194}, {244,244,246}, {120,176,220}, {160, 90,180}, {236,240,248}, D_SLANT,   0, 1, "CRYSTAL",      "90"},
    {{204,202,192}, {240,240,228}, { 40,150, 84}, {236,240,228}, {240,244,232}, D_BLOCK,   0, 1, "EVERGREEN",    "90 MIN"},
    {{226,226,212}, {244,242,232}, {206, 34, 40}, {244,242,232}, {248,244,236}, D_BLOCK,   0, 0, "REALITY",      "90"},
    {{ 30, 28, 30}, {240,236,224}, {232, 86, 30}, { 40, 30, 28}, { 30, 22, 20}, D_BLOCK,   0, 0, "SQ DANDY",     "C60"}};
static const unsigned char look_of[NUM_TAPES] = {0, 1, 2, 9, 0, 0, 5, 8, 3, 4, 5, 6, 7, 8};
#define RGB(v) pal_nearest((v)[0], (v)[1], (v)[2])
#define MIX(v, k) pal_nearest((v)[0] * (k) / 100 > 255 ? 255 : (v)[0] * (k) / 100, (v)[1] * (k) / 100 > 255 ? 255 : (v)[1] * (k) / 100, (v)[2] * (k) / 100 > 255 ? 255 : (v)[2] * (k) / 100)

#define L_X 18                      /* the paper label */
#define L_Y 12
#define L_W (TW - 36)
#define L_H 166
#define ZONE 87                     /* where its written half ends and the printed half begins */
#define HUB_Y 112                   /* the reels: half way down the shell, as on a real one */
static void build_face(int tape, int side)
{
    int k = look_of[tape < 0 || tape >= NUM_TAPES ? 0 : tape], i, x, y, end = L_Y + L_H;
    int sh = RGB(look[k].sh), hi = MIX(look[k].sh, 135), lo = MIX(look[k].sh, 62), dk = MIX(look[k].sh, 38);
    int pa = RGB(look[k].pa), low = RGB(look[k].lo), ac = RGB(look[k].ac), in = RGB(look[k].in);
    int rule = MIX(look[k].pa, 74), gl = pal_nearest(226, 226, 222), gm = pal_nearest(150, 150, 150), brown = pal_nearest(70, 46, 34);
    fp = face[side]; fw = TW;
    memset(fp, 0, TW * TH);
    rnd_box(0, 0, TW, TH, 9, lo);
    rnd_box(0, 0, TW - 1, TH - 2, 9, hi);
    rnd_box(2, 2, TW - 4, TH - 5, 8, sh);
    if (look[k].rib) for (y = 5; y < TH - 6; y += 3) for (x = 5 + (y / 3 & 1); x < TW - 6; x += 3) { fp[y * TW + x] = (unsigned char)hi; fp[(y + 1) * TW + x + 1] = (unsigned char)PAL_BLACK; }
    if (look[k].deco == D_GRAPH) for (y = 6; y < TH - 6; y += 4) bx(5, y, TW - 10, 1, lo);
    if (look[k].deco == D_GRAPH) for (x = 7; x < TW - 6; x += 4) bx(x, 6, 1, TH - 12, lo);
    /* the raised foot, with the holes the machine's pins go in */
    for (y = 184; y < TH - 3; y++) {
        int in_ = (TH - y) / 5;
        bx(66 + in_, y, TW - 132 - 2 * in_, 1, y == 184 ? hi : sh);
        bx(64 + in_, y, 2, 1, dk); bx(TW - 66 - in_, y, 2, 1, dk);
    }
    if (look[k].rib) for (y = 188; y < TH - 6; y += 3) for (x = 78 + (y / 3 & 1); x < TW - 78; x += 3) fp[y * TW + x] = (unsigned char)hi;
    for (i = 0; i < 2; i++) {
        int q = i ? -1 : 1, c = TW / 2;
        rg(c - q * 88, 212, 0, 7, dk, 0, TH); rg(c - q * 88, 212, 0, 5, PAL_BLACK, 0, TH);
        rnd_box(c - q * 52 - 7, 203, 15, 14, 4, dk); rnd_box(c - q * 52 - 5, 205, 11, 10, 3, PAL_BLACK);
    }
    if (look[k].screws) for (i = 0; i < 5; i++) {
        int sx = i == 4 ? TW / 2 : i & 1 ? TW - 10 : 10, sy = i == 4 ? 198 : i & 2 ? TH - 12 : 10;
        rg(sx, sy, 0, 5, dk, 0, TH); rg(sx, sy, 0, 4, gm, 0, TH); bx(sx - 3, sy, 7, 1, PAL_BLACK); bx(sx, sy - 3, 1, 7, PAL_BLACK);
    }
    /* the label, its top corners cut off, on a hollow that throws a shadow */
    for (y = -2; y < L_H + 2; y++) { int c = y < 12 ? 12 - (y < 0 ? 0 : y) : 0; bx(L_X - 2 + c, L_Y + y, L_W + 4 - 2 * c, 1, dk); }
    for (y = 0; y < L_H; y++) { int c = y < 12 ? 12 - y : 0; bx(L_X + c, L_Y + y, L_W - 2 * c, 1, L_Y + y < ZONE ? pa : low); }
    switch (look[k].deco) {
    case D_STRIPES:
        for (i = 0; i < 8; i++) bx(L_X, ZONE + i * 9, L_W, 9, i & 1 ? low : ac);
        break;
    case D_BAND: bx(L_X, end - 19, L_W, 19, ac); break;
    case D_RINGS:
        bx(L_X + 12, L_Y, L_W - 24, 6, ac);
        for (i = 0; i < 2; i++) { int c = i ? TW - 120 : 120, q; for (q = 0; q < 8; q++) rg(c, HUB_Y, 24 + q * 7, 28 + q * 7, q & 1 ? ac : MIX(look[k].ac, 60), ZONE + 1, end - 19); }
        break;
    case D_BARS:
        for (i = 0; i < 6; i++) bx(L_X, ZONE + 2 + i * 11, L_W, 1 + i * 2 / 3 + (i > 3), ac);
        bx(L_X, end - 19, L_W, 19, ac);
        break;
    case D_SLANT:
        for (y = ZONE; y < end; y++) for (i = 0; i < 6; i++) {
            int a = L_X + 60 + i * 52 + (end - y) / 2, w = 44;
            if (a + w > L_X + L_W) w = L_X + L_W - a;
            bx(a, y, w, 1, i & 1 ? ac : MIX(look[k].lo, 82));
        }
        break;
    case D_GRAPH:
        for (y = ZONE; y < end - 18; y += 5) bx(L_X, y, L_W, 1, pal_nearest(204, 208, 220));
        for (x = L_X + 4; x < L_X + L_W; x += 5) bx(x, ZONE, 1, end - 18 - ZONE, pal_nearest(204, 208, 220));
        break;
    default: bx(L_X, ZONE, L_W, 1, look[k].deco == D_BLOCK ? MIX(look[k].lo, 60) : pal_nearest(96, 88, 84)); break;
    }
    /* the window: a black lozenge, two hubs, and the tape seen between them */
    rnd_box(TW / 2 - 114, HUB_Y - 22, 228, 44, 21, MIX(look[k].sh, 70));
    rnd_box(TW / 2 - 112, HUB_Y - 20, 224, 40, 20, k == 0 || k == 4 || k == 9 ? pal_nearest(22, 20, 24) : sh);
    rnd_box(TW / 2 - 40, HUB_Y - 13, 80, 25, 3, PAL_BLACK);
    {   /* a full reel on one side, an empty one on the other: which is which says what side this is */
        int big = side ? TW / 2 + 73 : TW / 2 - 73, small = side ? TW / 2 - 73 : TW / 2 + 73;
        for (y = HUB_Y - 11; y < HUB_Y + 10; y++) for (x = TW / 2 - 38; x < TW / 2 + 38; x++) {
            int d1 = (x - big) * (x - big) + (y - HUB_Y) * (y - HUB_Y), d2 = (x - small) * (x - small) + (y - HUB_Y) * (y - HUB_Y);
            fp[y * TW + x] = (unsigned char)(d1 < 80 * 80 ? (d1 / 260 & 1 ? brown : PAL_DGRAY) : d2 < 44 * 44 ? brown : gm);
        }
    }
    for (i = 0; i < 9; i++) bx(TW / 2 - 40 + i * 10, HUB_Y + 14, 1, i & 3 ? 2 : 4, gm);
    for (i = 0; i < 2; i++) {
        int c = i ? TW / 2 + 73 : TW / 2 - 73, q;
        rg(c, HUB_Y, 0, 17, PAL_BLACK, 0, TH); rg(c, HUB_Y, 0, 15, gl, 0, TH); rg(c, HUB_Y, 0, 11, pal_nearest(60, 56, 60), 0, TH);
        for (q = 0; q < 6; q++) { float a = q * 1.0472f + 0.3f; int px = c + (int)floorf(cosf(a) * 10 + 0.5f), py = HUB_Y + (int)floorf(sinf(a) * 10 + 0.5f); bx(px - 1, py - 1, 3, 3, gl); }
    }
    /* what is printed on it */
    bx(L_X + 12, L_TITLE, L_W - 24, 1, rule);               /* the short ones leave the corner for the little figure */
    for (y = L_LAST; y >= L_TITLE + 12; y -= lpitch) bx(L_X + 12, y, L_SHORT - L_X - 12, 1, rule);
    bx(L_X + 14, L_Y + 6, 17, 17, in == pa || look[k].deco == D_BARS || k >= 6 ? pal_nearest(96, 88, 84) : in); bx(L_X + 15, L_Y + 7, 15, 15, pa);
    tx(L_X + 19, L_Y + 11, side ? "B" : "A", 1, 0, c_marker);
    i = tx(L_X + 12, end - 17, look[k].brand, 2, 1, in);
    x = L_X + L_W - 14 - 16 * (int)strlen(look[k].type);
    tx(x, end - 17, look[k].type, 2, 0, look[k].deco == D_GRAPH || look[k].deco == D_RINGS ? pal_nearest(214, 44, 50) : in);
    if (x - i > 84) tx(i + 10, end - 12, "LOW NOISE", 1, 0, in);
}

/* ---- the case and its card ---- */
static unsigned char card[CW * TH];
enum { H_CIRCLE, H_PLAIN, H_CHROME, H_TAB, H_ORANGE, H_SQUARE };
/* paper, rules, accent; the header's kind; smoked plastic or clear; lines dotted; a crease in it */
static const struct { unsigned char pa[3], ru[3], ac[3], head, smoke, dots, worn; } kind[] = {
    {{236,232,222}, { 70, 70, 90}, { 24, 22, 28}, H_CIRCLE, 0, 0, 0},
    {{240,234,210}, {150,140,120}, {206, 50, 44}, H_CHROME, 0, 1, 0},
    {{222,222,226}, { 40, 40, 46}, { 24, 22, 28}, H_PLAIN,  0, 0, 0},
    {{240,226,194}, { 40, 44, 56}, {196, 26, 40}, H_TAB,    0, 0, 1},
    {{242,232,212}, {150,130,110}, {232,118, 34}, H_ORANGE, 0, 0, 0},
    {{238,234,230}, {120,112,120}, { 24, 22, 28}, H_SQUARE, 1, 0, 0},
    {{236,234,230}, {140,140,146}, { 60, 60, 70}, H_PLAIN,  1, 0, 0},
    {{212,218,180}, {120,140, 96}, { 60,104, 60}, H_SQUARE, 0, 0, 1},
    {{238,224,192}, {140,120, 96}, { 40, 32, 34}, H_ORANGE, 1, 0, 0}};
static const unsigned char kind_of[NUM_TAPES] = {0, 1, 2, 4, 0, 0, 3, 8, 5, 4, 3, 6, 7, 8};

static void tick(int x, int y, int on, int c) { bx(x, y, 7, 7, c); bx(x + 1, y + 1, 5, 5, on ? c_ink : RGB(kind[0].pa)); }
static void build_card(int tape)
{
    int k = kind_of[tape < 0 || tape >= NUM_TAPES ? 0 : tape], s, i, x, y, end = TH - 11;
    int pa = RGB(kind[k].pa), ru = RGB(kind[k].ru), ac = RGB(kind[k].ac), dark = c_marker, dim = MIX(kind[k].pa, 88);
    int sm = kind[k].smoke, wall = sm ? pal_nearest(58, 60, 72) : pal_nearest(186, 188, 204), lite = sm ? pal_nearest(130, 134, 150) : PAL_WHITE, edge = sm ? pal_nearest(26, 26, 32) : pal_nearest(120, 122, 140);
    fp = card; fw = CW;
    memset(fp, 0, sizeof card);
    /* the plastic: a box with a lid, hinged at the two top corners, ribbed down both sides */
    rnd_box(0, 0, CW, TH, 5, edge);
    rnd_box(1, 1, CW - 2, TH - 2, 4, wall);
    bx(4, 1, CW - 8, 1, lite); bx(1, 4, 1, TH - 10, lite); bx(CW - 3, 6, 1, TH - 14, edge);
    for (y = 70; y < TH - 14; y += 3) { bx(4, y, 9, 1, edge); bx(CW - 13, y, 9, 1, edge); }
    for (s = 0; s < 2; s++) {
        x = s ? CW - 13 : 3;
        bx(x, 5, 10, 54, edge); bx(x + 1, 6, 8, 52, wall); bx(x + 2, 8, 2, 46, lite); bx(x + 6, 12, 1, 40, edge); rg(x + 5, 12, 0, 3, lite, 0, TH); rg(x + 5, 12, 0, 1, edge, 0, TH);
    }
    /* the card */
    bx(K_X - 1, K_Y - 1, K_W + 2, end - K_Y + 2, edge);
    bx(K_X, K_Y, K_W, end - K_Y, pa);
    if (kind[k].worn) {                                     /* foxed and creased with forty years */
        unsigned q = 77 + k;
        for (i = 0; i < 70; i++) { q = q * 1103515245u + 12345u; x = K_X + 4 + (q >> 8) % (K_W - 14); y = K_Y + 4 + (q >> 20) % (end - K_Y - 8); bx(x, y, 1 + (q >> 5 & 3), 1, dim); bx(x + 1, y + 1, 2, 1, dim); }
        for (i = 0; i < 60; i++) { bx(K_X + K_W - 66 + i, end - 4 - i / 2 - (i % 9 > 5), 2, 1, dim); bx(K_X + K_W - 66 + i, end - 5 - i / 2 - (i % 9 > 5), 1, 1, PAL_WHITE); }
    }
    if (kind[k].head == H_ORANGE) for (s = 0; s < 2; s++) bx(COL(s) - 5, K_HEAD, 20, end - K_HEAD, MIX(kind[k].pa, k == 8 ? 90 : 93));
    for (i = 1;; i++) {                                     /* ruled, with room left at the foot */
        y = K_HEAD + i * PITCH;
        if (y > end - 9) break;
        if (kind[k].dots) { for (x = K_X + 2; x < K_X + K_W - 2; x += 2) fp[y * CW + x] = (unsigned char)ru; for (s = 0; s < 2; s++) bx(K_X + K_W / 2 - 2 + s * (K_W / 2 - 10), y - 1, 2, 2, dark); }
        else for (s = 0; s < 2; s++) bx(COL(s) - (kind[k].head == H_PLAIN || kind[k].head == H_TAB ? 5 : 1), y, kind[k].head == H_PLAIN || kind[k].head == H_TAB ? K_W / 2 : COL_W + 2, 1, ru);
    }
    switch (kind[k].head) {
    case H_CHROME:
        tx(K_X + 8, K_Y + 5, "CHROME", 1, 0, dark); tx(K_X + 9, K_Y + 5, "CHROME", 1, 0, dark);
        tx(K_X + 62, K_Y + 5, "playback NORMAL/EQ 120", 1, 0, dark);
        tx(K_X + 8, K_Y + 23, "Date", 1, 0, dark); bx(K_X + 42, K_Y + 31, 94, 1, dark);
        tx(K_X + 144, K_Y + 23, "Noise Red.", 1, 0, dark); bx(K_X + 226, K_Y + 31, 66, 1, dark);
        tx(K_X + 300, K_Y + 23, "No.", 1, 0, dark); bx(K_X + 324, K_Y + 31, 28, 1, dark);
        bx(K_X, K_HEAD - 5, K_W, 2, ac);
        break;
    case H_TAB:
        bx(K_X, K_Y, K_W, 20, MIX(kind[k].pa, 82));
        bx(K_X, K_Y, K_W, 3, ac);                           /* the red loop along the top */
        for (i = 0; i < 2; i++) rg(i ? K_X + 330 : K_X + 196, K_Y + 9, 6, 9, ac, K_Y + 3, K_Y + 20);
        bx(K_X + 196, K_Y + 15, 134, 3, ac); bx(K_X + 198, K_Y, 130, 14, MIX(kind[k].pa, 82));
        tx(K_X + 10, K_Y + 4, "DANDY", 2, 0, dark); tx(K_X + 210, K_Y + 5, "C-60  CASSETTE", 1, 0, dark);
        bx(K_X, K_HEAD, K_W, 1, dark);
        for (s = 0; s < 2; s++) { bx(COL(s) - 5, K_HEAD - 17, 70, 17, dark); rg(COL(s) + 6, K_HEAD - 9, 0, 6, pa, 0, TH); tx(COL(s) + 3, K_HEAD - 12, s ? "B" : "A", 1, 0, dark); tx(COL(s) + 18, K_HEAD - 12, "INDEX", 1, 0, pa); }
        bx(K_X + K_W / 2, K_HEAD - 17, 1, end - K_HEAD + 17, dark);
        break;
    case H_ORANGE:
        bx(K_X, K_Y, K_W, 21, ac); tx(K_X + K_W - 72, K_Y + 3, "C-90", 2, 0, pa); tx(K_X + 10, K_Y + 7, "DANDY INDEX", 1, 0, pa);
        for (s = 0; s < 2; s++) { tx(COL(s), K_Y + 27, s ? "SIDE B" : "SIDE A", 1, 0, dark); bx(COL(s) - 1, K_HEAD, COL_W + 2, 1, dark); }
        break;
    default:
        for (s = 0; s < 2; s++) {
            int c = COL(s);
            if (kind[k].head == H_CIRCLE) { rg(c + 11, K_Y + 15, 0, 11, dark, 0, TH); tx(c + 4, K_Y + 8, s ? "B" : "A", 2, 0, pa); }
            else if (kind[k].head == H_SQUARE) { bx(c, K_Y + 5, 20, 20, ac); tx(c + 2, K_Y + 7, s ? "B" : "A", 2, 0, pa); }
            else { tx(c + 3, K_Y + 7, s ? "B" : "A", 2, 0, dark); tx(c + 4, K_Y + 7, s ? "B" : "A", 2, 0, dark); }
            tx(c + 28, K_Y + 6, "DATE", 1, 0, dark);
            if (kind[k].head == H_CIRCLE) bx(c + 24, K_Y + 15, COL_W - 26, 1, dark);
            tx(c + 28, K_Y + 19, "NR", 1, 0, dark);
            tick(c + 64, K_Y + 19, 0, dark); tx(c + 75, K_Y + 19, "YES", 1, 0, dark); tick(c + 110, K_Y + 19, 1, dark); tx(c + 121, K_Y + 19, "NO", 1, 0, dark);
            bx(kind[k].head == H_PLAIN ? c - 5 : c - 1, K_HEAD - 1, kind[k].head == H_PLAIN ? K_W / 2 : COL_W + 2, kind[k].head == H_PLAIN ? 1 : 2, dark);
        }
        if (kind[k].head == H_PLAIN) { if (sm) for (y = K_HEAD + 3; y < end - 3; y += 5) bx(K_X + K_W / 2, y, 1, 2, dark); else bx(K_X + K_W / 2, K_Y + 2, 1, end - K_Y - 2, dark); }
    }
    /* the light on the lid: along the top, and the thumb notch at the foot */
    bx(K_X + 8, K_Y, K_W - 16, 1, PAL_WHITE);
    bx(CW / 2 - 56, TH - 7, 112, 4, lite); bx(CW / 2 - 54, TH - 6, 108, 3, wall);
}

/* a title on a card line: s up to n letters of it, squeezed if it must be */
static void pen_fit(int x, int y, const char *t, int n, int w, int row, int c, int heavy, unsigned seed)
{
    char b[64];
    if (n > 63) n = 63;
    memcpy(b, t, n); b[n] = 0;
    pen_text(x, y, b, w, row, c, heavy, seed, 1);
}

#include "linerart.h"

/* tape and side in the deck, the track at the tape head (0-4, or -1), and a short printed status */
void liner_draw(const Rect *clip, int tape, const char *title, int side, int track, const char *status)
{
    int s, i;
    static Asset a;
    int k = tape < 0 || tape >= NUM_TAPES ? 0 : tape;
    shown_tape = tape;
    cpitch = 14 + "102120210"[kind_of[k]] - '0';
    lpitch = 15 + "0121020112"[look_of[k]] - '0';
    pn = pen_of[k];
    if (!rect_overlap(clip, &R)) return;
    if (!inited) {
        inited = 1;
        c_ink = pal_nearest(30, 44, 132); c_red = pal_nearest(196, 30, 30);
        c_marker = pal_nearest(24, 22, 26); c_hi = pal_nearest(250, 226, 110);
    }
    if (face_tape != tape) { face_tape = tape; c_pen = RGB(pens[pn].ink); build_face(tape, 0); build_face(tape, 1); build_card(tape); }
    gfx_clip(clip);
    if (clip->x < R.x + TW) {                                /* the cassette, the side that is in the deck uppermost */
        const char *t = track >= 0 ? music_side_title(tape, side, track) : NULL;
        const char *playing_title=music_song_title();
        if(playing_title && *playing_title)t=playing_title;
        a.pix = face[side]; a.w = TW; a.h = TH;
        gfx_blit(&a, R.x, R.y);
        pen_text(R.x + L_INK + 20, R.y + L_TITLE, title, 226, 20, c_pen, 1, 7 + tape + side * 50, 0);
        if (t && *t) {
            const char *d = strstr(t, " - ");
            int m = d ? (int)(d - t) : (int)strlen(t);
            pen_fit(R.x + L_INK, R.y + L_LAST - lpitch, t, m, L_SHORT - L_INK - 6, lpitch, c_pen, 0, 900 + tape * 7 + track);
            if (d) pen_fit(R.x + L_INK + 10, R.y + L_LAST, d + 3, (int)strlen(d + 3), L_SHORT - L_INK - 16, lpitch, c_pen, 0, 950 + tape * 7 + track);
        }
        if(t && *t)cassette_doodle(R.x+TW-100,R.y+LINE0+23,t);
        gfx_fill(R.x + TW - 98, R.y + 20, 66, 11, c_red);
        gfx_text8(R.x + TW - 97 + (64 - 8 * (int)strlen(status)) / 2, R.y + 22, status, PAL_WHITE);
    }
    if (clip->x + clip->w <= CARD_X) return;
    a.pix = card; a.w = CW; a.h = TH;
    gfx_blit(&a, CARD_X, R.y);
    for (s = 0; s < 2; s++) for (i = 0; i < 5; i++) {
        const char *t = music_side_title(tape, s, i), *d;
        Rect q = line_rect(s, i);
        int by = R.y + K_HEAD + (i * 2 + 1) * PITCH, here = s == side && i == track, c = here ? c_red : c_pen, x = CARD_X + COL(s);
        char num[3] = {(char)('1' + i), '.', 0};
        if (!t || !*t) continue;                            /* ruled lines with nothing written on them */
        if (hover == s * 5 + i) { gfx_fill(q.x, q.y, q.w, PITCH - 1, c_hi); if (strstr(t, " - ")) gfx_fill(q.x, q.y + PITCH, q.w, PITCH - 1, c_hi); }    /* highlighter under the pointer */
        pen_text(x + 3, by, num, 99, PITCH, c, here, 400 + tape * 10 + s * 5 + i, 0);
        d = strstr(t, " - ");
        pen_fit(x + 20, by, t, d ? (int)(d - t) : (int)strlen(t), COL_W - 24, PITCH, c, here, 1000 + tape * 97 + s * 31 + i * 7);
        if (d) pen_fit(x + 30, by + PITCH, d + 3, (int)strlen(d + 3), COL_W - 34, PITCH, c, here, 1500 + tape * 97 + s * 31 + i * 7);
    }
}
