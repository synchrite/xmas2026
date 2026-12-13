/* The goodbye screen: an 80x25 colour text page in the style of a scene release note, written
 * straight into text-mode video memory when the program ends, with the cursor left on the
 * last line so the DOS prompt appears under it.  The BBS and the "full version" are jokes
 * (a 555 number, payment by typing a card number down an unencrypted modem line); a dim last
 * line says so.  No prices are shown. */
#include <stdio.h>
#include <string.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/movedata.h>
#include "xmas.h"

static unsigned short cell[80 * 25];

static void put(int r, int c, int attr, const char *s)
{
    for (; *s && c < 80; s++, c++) if (c >= 0) cell[r * 80 + c] = (unsigned short)((unsigned char)*s | (attr << 8));
}
static void putc_(int r, int c, int attr, int ch) { if (c >= 0 && c < 80) cell[r * 80 + c] = (unsigned short)(ch | (attr << 8)); }
static void center(int r, int attr, const char *s) { put(r, (80 - (int)strlen(s)) / 2, attr, s); }
/* a line that fades in and out at the ends: shaded blocks, then a rule */
static void rule(int r, int attr)
{
    static const unsigned char fade[6] = {176, 176, 177, 177, 178, 219};
    int c;
    for (c = 0; c < 80; c++) {
        int e = c < 40 ? c : 79 - c;
        putc_(r, c, e < 6 ? (e < 2 ? 0x08 : attr & 7) : attr, e < 6 ? fade[e] : 223);
    }
}
/* "label ........ value" with dim dots */
static void entry(int r, int c, const char *tag, const char *label, const char *value)
{
    int i, n = (int)strlen(label);
    put(r, c, 0x08, "["); put(r, c + 1, 0x0D, tag); put(r, c + 1 + (int)strlen(tag), 0x08, "]");
    put(r, c + 7, 0x0B, label);
    for (i = c + 8 + n; i < c + 30; i++) putc_(r, i, 0x08, 250);
    put(r, c + 31, 0x0F, value);
}

void end_screen(void)
{
    static const char *glyph[9][5] = {
        {"#...#", ".#.#.", "..#..", ".#.#.", "#...#"}, {"#...#", "##.##", "#.#.#", "#...#", "#...#"},
        {".###.", "#...#", "#####", "#...#", "#...#"}, {".####", "#....", ".###.", "....#", "####."},
        {".....", ".....", ".....", ".....", "....."},
        {"####.", "....#", ".###.", "#....", "#####"}, {".###.", "#..##", "#.#.#", "##..#", ".###."},
        {"####.", "....#", ".###.", "#....", "#####"}, {".###.", "#....", "####.", "#...#", ".###."}};
    static const unsigned char shade[5] = {0x0F, 0x0B, 0x0B, 0x03, 0x09};      /* white down to deep blue */
    __dpmi_regs r;
    int i, j, k;

    for (i = 0; i < 80 * 25; i++) cell[i] = 0x0720;             /* black page */
    rule(0, 0x03);

    /* the logo: block letters, lit from above, with a soft shadow */
    for (i = 0; i < 9; i++)
        for (j = 0; j < 5; j++)
            for (k = 0; k < 5; k++)
                if (glyph[i][j][k] == '#') {
                    int rr = 2 + j, cc = 14 + i * 6 + k;
                    if ((cell[(rr + 1) * 80 + cc + 1] & 0xFF) == ' ') putc_(rr + 1, cc + 1, 0x08, 176);
                    putc_(rr, cc, shade[j], 219);
                }
    {   char line[120];
        sprintf(line, "\372:\372  d a n d y   r a d i o   c o r p  \372:\372  build %s  \372:\372", XMAS_BUILD);
        center(8, 0x08, line);
    }

    /* a small machine, still at its prompt */
    put(11, 8, 0x03, "\332\304\304\304\304\304\304\304\304\304\304\277");
    put(12, 8, 0x03, "\263"); put(12, 10, 0x0A, "C:\\>"); put(12, 14, 0x8A, "_"); put(12, 19, 0x03, "\263");
    put(13, 8, 0x03, "\263"); put(13, 10, 0x02, "xmas.exe"); put(13, 19, 0x03, "\263");
    put(14, 8, 0x03, "\300\304\304\304\304\302\302\304\304\304\304\331");
    put(15, 7, 0x03, "\332\304\304\304\304\304\301\301\304\304\304\304\304\277");
    put(16, 7, 0x03, "\263"); put(16, 9, 0x08, "\260\260\260"); put(16, 14, 0x0C, "66"); put(16, 18, 0x0A, "\376"); put(16, 20, 0x03, "\263");
    put(17, 7, 0x03, "\300\304\304\304\304\304\304\304\304\304\304\304\304\331");

    entry(11, 27, "bbs", "the dandy den", "(907) 555-0125");
    entry(12, 27, "sys", "sysop", "Dan J.");
    entry(13, 27, "spd", "28.8k v.34", "24h / 2 nodes");
    entry(15, 27, "www", "on the web", "synchrite.net");
    entry(17, 27, "reg", "full version", "episodes 2-4");
    put(18, 34, 0x08, "pay by modem: type your credit card number");
    put(19, 34, 0x08, "at the prompt \372 unencrypted \372 sysop won't peek");

    center(20, 0x03, "greets: the cat \372 dr. sbaitso \372 everyone still running dos");
    center(21, 0x08, "(only joking \372 it's free, and this is all of it \372 merry christmas)");
    rule(22, 0x03);

    memset(&r, 0, sizeof r); r.x.ax = 3; __dpmi_int(0x10, &r);                  /* 80x25 colour text, clear */
    dosmemput(cell, 80 * 23 * 2, 0xB8000);
    memset(&r, 0, sizeof r); r.h.ah = 2; r.h.bh = 0; r.h.dh = 23; r.h.dl = 0; __dpmi_int(0x10, &r);     /* the prompt goes under it */
}
