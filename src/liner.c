/* Cassette liner notes: the paper insert of the tape in the deck, opened flat above the
 * stereo.  Nothing here is a picture: the lined card is drawn with fills, and the track
 * titles are "written" on its lines with a small stroke font, wobbling a little so they
 * look written by hand.  A click on a line winds the tape to that track; the track that
 * is playing is marked in red, so the card is also the now-playing display. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

static const Rect R = {6, 4, 524, 118};      /* clear of the talk-tape monitor and the shelf PC at the top right */
#define SPINE_W 104
#define COL_W ((R.w - SPINE_W) / 2)
#define LINE0 34            /* first baseline below the card's top edge */
#define PITCH 17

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

static int c_paper, c_edge, c_fold, c_rule, c_print, c_ink, c_red, c_marker, c_hi;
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

/* write s with the pen: (x, y) is the start of the baseline; ux, uy pixels per grid unit */
static void pen_text(int x, int y, const char *s, float ux, float uy, int ink, int heavy, unsigned seed, int titlecase)
{
    float cx = (float)x, drift = 0;
    int first = 1;
    rs = seed * 2654435761u + 99;
    for (; *s; s++) {
        int ch = (unsigned char)*s, pi = 0;
        const char *g, *cut;
        float jx = rnd1() * 0.5f, jy = rnd1() * 0.55f;
        if (ch == ' ') { cx += 4 * ux; first = 1; continue; }
        if (titlecase && ch >= 'A' && ch <= 'Z' && !first) ch += 32;
        first = ch == '/' || ch == '-' || ch == '(';
        if (ch < 32 || ch > 127) continue;
        g = pen[ch - 32]; cut = pen_cut[ch - 32];
        drift += rnd1() * 0.18f;                     /* the line of writing wanders a little */
        if (drift > 1.2f) drift = 1.2f;
        if (drift < -1.2f) drift = -1.2f;
        while (*cut) {
            int n = cut_len(*cut++), k, px = 0, py = 0;
            for (k = 0; k < n && g[0] && g[1]; k++) {
                int gx = g[0] - '0', gy = g[1] - '0';
                int qx = (int)(cx + (gx + (6 - gy) * 0.22f) * ux + jx + 0.5f), qy = (int)(y - (6 - gy) * uy + jy + drift + 0.5f);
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
    q.x = R.x + SPINE_W + side * COL_W + 4; q.w = COL_W - 8;
    q.y = R.y + LINE0 + i * PITCH - 13; q.h = PITCH;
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

/* tape and side in the deck, the track at the tape head (0-4, or -1), and a short printed status */
void liner_draw(const Rect *clip, int tape, const char *title, int side, int track, const char *status)
{
    shown_tape = tape;
    int s, i;
    if (!rect_overlap(clip, &R)) return;
    if (!inited) {
        inited = 1;
        c_paper = pal_nearest(240, 230, 204); c_edge = pal_nearest(186, 172, 140); c_fold = pal_nearest(214, 202, 172);
        c_rule = pal_nearest(150, 172, 204); c_print = pal_nearest(120, 100, 84); c_ink = pal_nearest(30, 44, 132);
        c_red = pal_nearest(196, 30, 30); c_marker = pal_nearest(24, 22, 26); c_hi = pal_nearest(250, 236, 120);
    }
    gfx_clip(clip);
    gfx_fill(R.x + 3, R.y + 3, R.w, R.h, PAL_BLACK);                          /* its shadow on the wall */
    gfx_fill(R.x, R.y, R.w, R.h, c_paper);
    gfx_fill(R.x, R.y + R.h - 1, R.w, 1, c_edge); gfx_fill(R.x + R.w - 1, R.y, 1, R.h, c_edge);
    for (s = 0; s < 2; s++) {                                                 /* the folds */
        int fx = R.x + SPINE_W + s * COL_W;
        gfx_fill(fx - 1, R.y, 1, R.h, c_fold); gfx_fill(fx, R.y, 1, R.h, c_edge); gfx_fill(fx + 1, R.y, 2, R.h, c_fold);
    }
    /* the spine panel: the tape's name in marker, a little printing */
    {
        char a[20], b[20];
        const char *sp = strchr(title, ' ');
        int n = sp ? (int)(sp - title) : (int)strlen(title);
        if (n > 19) n = 19;
        memcpy(a, title, n); a[n] = 0;
        strncpy(b, sp ? sp + 1 : "", 19); b[19] = 0;
        {
            float ua = pen_units(a) * 1.9f > SPINE_W - 16 ? (SPINE_W - 16) / (float)pen_units(a) : 1.9f;
            float ub = pen_units(b) * 1.9f > SPINE_W - 16 ? (SPINE_W - 16) / (float)pen_units(b) : 1.9f;
            pen_text(R.x + 8, R.y + 34, a, ua, 2.4f, c_marker, 1, 7 + tape, 0);
            pen_text(R.x + 8, R.y + 60, b, ub, 2.4f, c_marker, 1, 91 + tape, 0);
        }
        gfx_fill(R.x + 8, R.y + 72, SPINE_W - 18, 1, c_rule);
        gfx_text8(R.x + 8, R.y + 80, "DANDY C-60", c_print);
        gfx_text8(R.x + 8, R.y + 92, "NR", c_print); gfx_fill(R.x + 30, R.y + 91, 9, 9, c_print); gfx_fill(R.x + 31, R.y + 92, 7, 7, c_paper);
        gfx_text8(R.x + 44, R.y + 92, "CrO2", c_print); gfx_fill(R.x + 80, R.y + 91, 9, 9, c_print); gfx_fill(R.x + 81, R.y + 92, 7, 7, c_paper);
        line(R.x + 81, R.y + 95, R.x + 84, R.y + 98, c_ink); line(R.x + 84, R.y + 98, R.x + 90, R.y + 89, c_ink);      /* a tick in the box */
        gfx_text8(R.x + 8, R.y + 105, status, c_red);
    }
    for (s = 0; s < 2; s++) {
        int x0 = R.x + SPINE_W + s * COL_W;
        gfx_text8(x0 + 10, R.y + 6, s ? "SIDE B" : "SIDE A", c_print);
        gfx_fill(x0 + 62, R.y + 13, COL_W - 72, 1, c_print);
        if (s == side) { gfx_fill(x0 + 10, R.y + 15, 48, 1, c_red); gfx_text8(x0 + COL_W - 74, R.y + 4, "IN DECK", c_red); }
        for (i = 0; i < 5; i++) {
            int by = R.y + LINE0 + i * PITCH, here = s == side && i == track, units, avail = COL_W - 40;
            const char *t = music_side_title(tape, s, i);
            char num[4];
            float ux;
            gfx_fill(x0 + 8, by + 2, COL_W - 16, 1, c_rule);
            if (!t || !*t) continue;                     /* a ruled line with nothing written on it */
            if (hover == s * 5 + i) gfx_fill(x0 + 6, by - 11, COL_W - 12, 14, c_hi);      /* highlighter under the pointer */
            num[0] = (char)('1' + i); num[1] = '.'; num[2] = 0;
            pen_text(x0 + 10, by, num, 1.25f, 1.45f, here ? c_red : c_ink, 0, 400 + tape * 10 + s * 5 + i, 0);
            units = pen_units(t);
            ux = units * 1.25f > avail ? avail / (float)units : 1.25f;
            pen_text(x0 + 28, by, t, ux, 1.45f, here ? c_red : c_ink, here, 1000 + tape * 97 + s * 31 + i * 7, 1);
            if (here) {                                                       /* a little arrow in the margin */
                line(x0 + 1, by - 5, x0 + 7, by - 5, c_red); line(x0 + 4, by - 8, x0 + 7, by - 5, c_red); line(x0 + 4, by - 2, x0 + 7, by - 5, c_red);
            }
        }
    }
}
