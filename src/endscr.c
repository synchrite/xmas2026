/* The goodbye screen: an 80x25 colour text page in the style of 1990s shareware, written
 * straight into text-mode video memory when the program ends, with the cursor left on the
 * last line so the DOS prompt appears under it.  The ordering details and the BBS are
 * jokes (555 numbers, a North Pole address); the last line says so. */
#include <string.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/movedata.h>
#include "xmas.h"

static unsigned short cell[80 * 25];

static void put(int r, int c, int attr, const char *s)
{
    for (; *s && c < 80; s++, c++) cell[r * 80 + c] = (unsigned short)((unsigned char)*s | (attr << 8));
}
static void fill(int r0, int c0, int r1, int c1, int attr, int ch)
{
    int r, c;
    for (r = r0; r <= r1; r++) for (c = c0; c <= c1; c++) cell[r * 80 + c] = (unsigned short)(ch | (attr << 8));
}
static void box(int r0, int c0, int r1, int c1, int attr, int dbl)
{
    static const unsigned char set[2][6] = {{218, 191, 192, 217, 196, 179}, {201, 187, 200, 188, 205, 186}};
    const unsigned char *b = set[dbl];
    int i;
    for (i = c0 + 1; i < c1; i++) { fill(r0, i, r0, i, attr, b[4]); fill(r1, i, r1, i, attr, b[4]); }
    for (i = r0 + 1; i < r1; i++) { fill(i, c0, i, c0, attr, b[5]); fill(i, c1, i, c1, attr, b[5]); }
    fill(r0, c0, r0, c0, attr, b[0]); fill(r0, c1, r0, c1, attr, b[1]); fill(r1, c0, r1, c0, attr, b[2]); fill(r1, c1, r1, c1, attr, b[3]);
}

void end_screen(void)
{
    /* 5x5 block letters for the title */
    static const char *glyph[9][5] = {
        {"#...#", ".#.#.", "..#..", ".#.#.", "#...#"}, {"#...#", "##.##", "#.#.#", "#...#", "#...#"},
        {".###.", "#...#", "#####", "#...#", "#...#"}, {".####", "#....", ".###.", "....#", "####."},
        {".....", ".....", ".....", ".....", "....."},
        {"####.", "....#", ".###.", "#....", "#####"}, {".###.", "#..##", "#.#.#", "##..#", ".###."},
        {"####.", "....#", ".###.", "#....", "#####"}, {".###.", "#....", "####.", "#...#", ".###."}};
    static const unsigned char gcol[9] = {0x1C, 0x1A, 0x1C, 0x1A, 0, 0x1F, 0x1E, 0x1F, 0x1E};
    __dpmi_regs r;
    int i, j, k;

    fill(0, 0, 22, 79, 0x17, ' ');                              /* blue page */
    box(0, 0, 22, 79, 0x1B, 1);
    for (i = 0; i < 9; i++)                                     /* XMAS 2026 */
        for (j = 0; j < 5; j++)
            for (k = 0; k < 5; k++)
                if (glyph[i][j][k] == '#') fill(1 + j, 14 + i * 6 + k, 1 + j, 14 + i * 6 + k, gcol[i], 219);
    put(2, 5, 0x1F, "*"); put(4, 9, 0x1B, "."); put(5, 3, 0x1F, "."); put(2, 72, 0x1B, "."); put(4, 75, 0x1F, "*"); put(5, 70, 0x1F, "."); put(3, 77, 0x1B, "*");     /* a little snow */
    put(6, 13, 0x1E, "S H A R E W A R E   E D I T I O N");
    put(6, 51, 0x17, "(C) 2026 Dandy Radio Corp.");
    fill(7, 1, 7, 78, 0x13, 196);

    /* the computer, in text characters */
    box(8, 3, 15, 24, 0x17, 0);
    fill(9, 4, 14, 23, 0x02, ' ');
    put(9, 5, 0x0A, "C:\\>XMAS");
    put(10, 10, 0x0E, "*");
    put(11, 9, 0x0A, "/|\\");   put(11, 14, 0x0C, "MERRY");
    put(12, 8, 0x0A, "/o|o\\");  put(12, 14, 0x0C, "XMAS!");
    put(13, 7, 0x0A, "/_o|o_\\");
    put(14, 5, 0x0A, "C:\\>");  put(14, 9, 0x8A, "_");
    put(15, 4, 0x17, "\304 DANDY VGA \304");  put(15, 21, 0x1A, "\376");
    put(16, 9, 0x17, "\332\304\304\304\304\304\304\304\304\277");
    box(17, 3, 19, 24, 0x17, 0);
    put(18, 5, 0x17, "\260\260\260\260");  put(18, 11, 0x1F, "\315\315\315\315\315\315");  put(18, 19, 0x1E, "66");  put(18, 22, 0x1A, "\376");
    put(20, 2, 0x17, "\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334\334");  put(20, 25, 0x17, "\334\334");
    put(21, 2, 0x17, "\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337\337");  put(21, 25, 0x17, "\337\337");

    /* the pitch */
    put(8, 28, 0x1F, "THANK YOU FOR PLAYING THE SHAREWARE VERSION!");
    put(9, 28, 0x17, "You have just enjoyed episode 1 of 4. Register");
    put(10, 28, 0x17, "today and receive the FULL VERSION, including:");
    put(11, 29, 0x1A, "\376"); put(11, 31, 0x1B, "Episode 2: New Year's Leftovers");
    put(12, 29, 0x1A, "\376"); put(12, 31, 0x1B, "Episode 3: The Cat Strikes Back");
    put(13, 29, 0x1A, "\376"); put(13, 31, 0x1B, "Episode 4: Return of the Fruitcake");
    put(14, 29, 0x1A, "\376"); put(14, 31, 0x1B, "Printed manual and a hint sheet for the cat");
    put(15, 28, 0x1E, "Send $19.95 (check or money order, US funds) to:");
    put(16, 30, 0x1F, "Dandy Radio Corp., Dept. XMAS");
    put(17, 30, 0x1F, "1225 Reindeer Lane, North Pole  H0H 0H0");
    put(18, 28, 0x17, "Orders: 1-800-555-0126   Elves are standing by.");
    put(19, 28, 0x1D, "BBS:"); put(19, 33, 0x1F, "The Dandy Den  (907) 555-0125  28.8k  24h");
    put(20, 33, 0x17, "SysOp: S. Claus   FidoNet 1:2026/1225");
    put(21, 28, 0x1D, "WWW:"); put(21, 33, 0x1E, "http://www.synchrite.net");
    put(22, 3, 0x13, " Only joking: XMAS 2026 is free and this is all of it.  Merry Christmas! ");

    memset(&r, 0, sizeof r); r.x.ax = 3; __dpmi_int(0x10, &r);                  /* 80x25 colour text, clear */
    dosmemput(cell, 80 * 23 * 2, 0xB8000);
    memset(&r, 0, sizeof r); r.h.ah = 2; r.h.bh = 0; r.h.dh = 23; r.h.dl = 0; __dpmi_int(0x10, &r);     /* the prompt goes under it */
}
