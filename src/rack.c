/* Wooden cassette rack - expanded tape selection view, drawn rather than painted.
 *
 * There was a painted rack: a 495x500 picture of a wooden unit with nine cassette spines in
 * it, 126,625 bytes packed, the second largest thing on the floppy.  The owner asked for it
 * to go and for the program to draw one instead, with only a few tapes, so that the SNES
 * conversions have somewhere to live.  The painted art is archived, not deleted.
 *
 * The hand-painted spine labels went with it, and came back on 16 Dec 2026 as drawings made here:
 * holly, a pixel Santa, a cabin in the snow, a neon sunset and so on, each tape with a picture at
 * both ends of its title, after the owner's own sheet (assets/source/image(1).webp).
 *
 * The unit sizes itself to however many tapes have something on them, in as many columns as
 * it takes to fit the screen, so adding or removing a tape needs nothing here.
 */
#include <stdio.h>
#include <string.h>
#include "xmas.h"

#define SPINE_H  40             /* a spine, and the step from one to the next */
#define SPINE_P  47
#define COL_W   248             /* a column of spines, including its margins */

static int is_open = 0, hover = -1,layout_dirty=1;
void rack_refresh(void){layout_dirty=1;hover=-1;}
static Rect r_panel, r_tape[NUM_TAPES], r_caption;
static int n_shown, shown[NUM_TAPES];           /* the tapes that have anything on them */
static int ncols, percol;
static int c_rail, c_frame, c_back, c_lip;

void rack_init(void)
{
    r_caption.h = 20;
}

static int tape_shown(int i)
{
    int k;
    for (k = 0; k < n_shown; k++) if (shown[k] == i) return 1;
    return 0;
}

/* Worked out the first time the rack is opened, not in rack_init: whether a tape has
   anything on it is a question for the song book, which is not read until later. */
static void rack_setup(void)
{
    int i, room, w, h;
    if(!layout_dirty)return;
    layout_dirty=0;n_shown=0;memset(r_tape,0,sizeof r_tape);
    for (i = 0; i < NUM_TAPES; i++) if (music_tape_used(i)) shown[n_shown++] = i;
    if (!n_shown) { shown[n_shown++] = 0; }
    room = (SCR_H - 76) / SPINE_P;                      /* spines that fit in one column */
    if (room < 1) room = 1;
    ncols = (n_shown + room - 1) / room;
    percol = (n_shown + ncols - 1) / ncols;             /* evened out over the columns */
    w = COL_W * ncols;
    h = 18 + percol * SPINE_P + 10;
    r_panel.x = (SCR_W - w) / 2;
    r_panel.y = (SCR_H - h) / 2 + 8;
    r_panel.w = w;
    r_panel.h = h;
    if (r_panel.y < 24) r_panel.y = 24;
    r_caption.x = r_panel.x;
    r_caption.y = r_panel.y - 20;
    r_caption.w = r_panel.w;
    /* walnut, as the painted unit was: a mid rail, a lit top, a shadowed plinth */
    c_rail  = pal_nearest(104, 62, 30);
    c_frame = pal_nearest(156,100, 52);
    c_back  = pal_nearest( 44, 24, 12);
    c_lip   = pal_nearest(182,126, 70);
    for (i = 0; i < n_shown; i++) {
        Rect *r = &r_tape[shown[i]];
        r->x = r_panel.x + 16 + (i / percol) * COL_W;
        r->y = r_panel.y + 14 + (i % percol) * SPINE_P;
        r->w = COL_W - 32;
        r->h = SPINE_H;
    }
}

void rack_open(void) { if (!is_open) { rack_setup(); is_open = 1; hover = -1; audio_sfx(SFX_CLICK); dirty_all(); } }
void rack_close(void) { if (is_open) { is_open = 0; dirty_all(); } }
int rack_is_open(void) { return is_open; }

static void dirty_tape(int i)
{
    if (i >= 0) dirty_add(r_tape[i].x - 4, r_tape[i].y - 4, r_tape[i].w + 8, r_tape[i].h + 8);
}

int rack_hover(int x, int y)
{
    int i;
    if (rect_hit(&r_panel, x, y)) return 1;

    for (i = 0; i < NUM_TAPES; i++) if (tape_shown(i) && rect_hit(&r_tape[i], x, y)) return 1;
    return 0;
}

int rack_mouse(void)
{
    int i, h = -1;
    if (!is_open) return 0;
    for (i = 0; i < NUM_TAPES; i++) if (tape_shown(i) && rect_hit(&r_tape[i], mouse.x, mouse.y)) h = i;
    if (h != hover) { dirty_tape(hover); dirty_tape(h); hover = h; }
    if (mouse.pressed & 1) {
        if (h >= 0 && deck_tape_needs_pc(h)) {
            /* the talking tape is no use without the computer it talks through: shut the
               rack so the message is seen, and point it at the presents under the tree */
            Rect g = dat_hot("h_gift1");
            rack_close();
            room_toast(g, "OPEN SOME PRESENTS FIRST.");
            say_line("Open some presents first.");
        } else if (h >= 0) {
            rack_close();
            deck_insert(h);
            deck_open();
        } else if (!rect_hit(&r_panel, mouse.x, mouse.y)) {
            rack_close();
        }
    }
    return 1;
}

void rack_update(double t, double dt) { (void)t; (void)dt; }

/* ---- the pictures on the spines ---- */
extern unsigned char rom_font[256 * 16];
#define RGB pal_nearest
static void dsc(int cx, int cy, int r, int c) { int x, y; for (y = -r; y <= r; y++) for (x = -r; x <= r; x++) if (x * x + y * y <= r * r + r / 2) gfx_pixel(cx + x, cy + y, c); }
/* a picture in characters; pen says what colour each is, in pairs: letter, then index into col */
static void spr(int x, int y, const char *const *rows, int n, const char *pen, const int *col)
{
    int i, j; const char *q;
    for (j = 0; j < n; j++) for (i = 0; rows[j][i]; i++) if ((q = strchr(pen, rows[j][i])) != 0) gfx_pixel(x + i, y + j, col[q - pen]);
}
static void pine(int x, int y, int h, int c, int snow)      /* y is the foot */
{
    int i;
    for (i = 0; i < h; i++) {
        int w = i / 2 + 1 - (i % 5 == 4 ? 2 : 0) - (i % 5 == 3);
        gfx_fill(x - w, y - h + i, 2 * w + 1, 1, snow && i % 5 < 2 ? snow : c);
    }
    gfx_fill(x - 1, y, 2, 2, RGB(90, 56, 30));
}
static void peak(int x, int y, int h, int c, int snow)
{
    int i;
    for (i = 0; i < h; i++) { gfx_fill(x - i, y - h + i, i, 1, c); gfx_fill(x, y - h + i, i < 8 ? i + 1 : 9, 1, RGB(30, 40, 90)); if (i < h / 3 || (i < h / 2 && i % 2)) gfx_fill(x - i, y - h + i, i, 1, snow); }
}
static void note(int x, int y, int two, int c)
{
    dsc(x, y, 2, c); gfx_fill(x + 2, y - 11, 1, 11, c);
    if (two) { dsc(x + 9, y - 1, 2, c); gfx_fill(x + 11, y - 12, 1, 11, c); gfx_fill(x + 2, y - 12, 10, 2, c); }
    else { gfx_fill(x + 3, y - 11, 2, 2, c); gfx_fill(x + 5, y - 9, 1, 4, c); }
}
static void stars(int x, int y, int w, int h, int n, unsigned sd, int c) { for (; n > 0; n--) { sd = sd * 1103515245u + 12345u; gfx_pixel(x + (int)((sd >> 8) % w), y + (int)((sd >> 20) % h), c); } }
static void flake(int x, int y, int c) { int i; for (i = -3; i <= 3; i++) { gfx_pixel(x + i, y, c); gfx_pixel(x, y + i, c); if (i > -3 && i < 3) { gfx_pixel(x + i, y + i, c); gfx_pixel(x + i, y - i, c); } } }

enum { UPRIGHT, LEAN };
/* the title, centred: struck twice for weight, with a colour thrown behind it */
static void spine_name(int x, int w, int y, const char *t, int how, int c, int under)
{
    int n = (int)strlen(t), x0 = x + (w - n * 9) / 2, pass, i, j, k;
    for (pass = under ? 0 : 1; pass < 2; pass++) for (i = 0; i < n; i++) for (j = 2; j < 14; j++) for (k = 0; k < 8; k++) {
        int bit = rom_font[(unsigned char)t[i] * 16 + j];
        if (bit & (0x80 >> k)) gfx_fill(x0 + i * 9 + k + (how == LEAN ? (12 - j) / 3 : 0) + !pass, y + j + !pass, 2, 1, pass ? c : under);
    }
}

static const char *const holly[11] = {
    "g..g.......g..g", "gGgg..g.g..ggGg", ".gGGgg...ggGGg.", "ggGGGGg.gGGGGgg", ".ggGGGgrgGGGgg.", "..g.ggrRrgg.g..", "......rrr......", "....rrr.rrr....", "....rRr.rRr....", "....rrr.rrr....", "..............."};
static const char *const santa[20] = {
    ".....RRRRR......", "...RRRRRRRR.....", "..RRRRRRRRRRW...", "..WWWWWWWWWWW...", "..WffffKffKf....", "..WfffffffffF...", ".WWWffWWWWWF....", ".WWWWWWWWWWW....", "..WWWWWWWWW.....", ".RRRWWWWWRRRR...",
    "RRRRRWWWRRRRRRR.", "RRWRRRRWRRRRWWff", "ffWRRRRWRRRR.Wff", "ff.KKKKYKKKK....", "...RRRRRRRRR....", "..RRRRRRRRRRR...", "..RRRR...RRRR...", ".WWWW.....WWW...", "KKKK......KKKK..", "KKKKK.....KKKKK."};
static const char *const alien[8] = {"..g.....g..", "...g...g...", "..ggggggg..", ".gg.ggg.gg.", "ggggggggggg", "g.ggggggg.g", "g.g.....g.g", "...gg.gg..."};
static const char *const bell[15] = {
    ".......g.......", "......gYg......", ".....gYYYg.....", "....gYYYYYg....", "....gYwYYYg....", "...gYwYYYYYg...", "...gYwYYYYYg...", "...gYwYYYYYg...", "..gYYYYYYYYYg..", "..gYYYYYYYYYg..", ".gYYYYYYYYYYYg.", "gYYYYYYYYYYYYYg", "ggggggggggggggg", "......gDg......", ".......g......."};
static const char *const deer[14] = {
    "d..d............", ".dd.d...........", "d.dd............", "..dddd..........", "..dddddd........", "....ddd.......d.", "....dddddddddd..", ".....dddddddddd.", ".....dddddddddd.", ".....ddd....ddd.", "....d..d....d.d.", "...d...d...d..d.", "...d....d..d...d", "................"};
static const char *const castle[18] = {
    "K.K.K.......K.K.K", "KKKKK.......KKKKK", ".KKK....K....KKK.", ".KYK...KKK...KYK.", ".KKK..KKKKK..KKK.", ".KKK.K.K.K.K.KKK.", ".KKKKKKKKKKKKKKK.", ".KYKKKKKKKKKKKYK.", ".KKKKYKKYKKYKKKK.", ".KKKKKKKKKKKKKKK.", ".KKKKKKKKKKKKKKK.", ".KKKKKKKDKKKKKKK.", ".KYKKKKDDDKKKKYK.", ".KKKKKKDDDKKKKKK.", ".KKKKKKDDDKKKKKK.", "KKKKKKKDDDKKKKKKK", "KKKKKKKKKKKKKKKKK", "KKKKKKKKKKKKKKKKK"};
static const char *const bat[5] = {"k...k.k...k", "kk..kkk..kk", "kkkkkkkkkkk", ".kk.kkk.kk.", "..k..k..k.."};

/* x,y,w,h is the paper card inside the clear case */
static void spine_art(int tape, int x, int y, int w, int h)
{
    const char *t = tape_titles[tape];
    int wh = PAL_WHITE, bk = PAL_BLACK, rd = RGB(188, 30, 34), gr = RGB(24, 96, 50), gd = RGB(226, 180, 72), cr = RGB(240, 228, 200), nv = RGB(14, 20, 62), i, j;
    int e = x + w, b = y + h;
    switch (tape) {
    case 0: {                                               /* cream card, a red line round it, holly */
        int col[4] = {gr, RGB(52, 150, 70), rd, RGB(244, 120, 110)};
        gfx_fill(x, y, w, h, cr);
        gfx_fill(x + 3, y + 3, w - 6, 1, rd); gfx_fill(x + 3, b - 4, w - 6, 1, rd); gfx_fill(x + 3, y + 3, 1, h - 6, rd); gfx_fill(e - 4, y + 3, 1, h - 6, rd);
        for (i = 0; i < 4; i++) { int cx = i & 1 ? e - 9 : x + 5, cy = i & 2 ? b - 9 : y + 5; gfx_fill(cx, cy, 4, 1, rd); gfx_fill(cx, cy, 1, 4, rd); gfx_fill(cx + 3, cy, 1, 4, rd); gfx_fill(cx, cy + 3, 4, 1, rd); }
        spr(x + 12, y + 10, holly, 11, "gGrR", col); spr(e - 27, y + 10, holly, 11, "gGrR", col);
        spine_name(x, w, y + 6, t, LEAN, gr, 0);
        for (i = 0; i < 100; i++) gfx_fill(x + w / 2 - 50 + i, y + 22 + (i - 50) * (i - 50) / 1250, 1, 1 + (i > 20 && i < 70), rd);
        break; }
    case 1: {                                               /* a pixel Santa on the snow */
        int col[6] = {rd, wh, bk, RGB(244, 190, 150), gd, RGB(250, 170, 140)}, bl = RGB(50, 90, 190);
        gfx_fill(x, y, w, h, RGB(228, 226, 226));
        for (i = 0; i < w; i += 4) { gfx_fill(x + i, b - 5, 2, 2, bl); gfx_fill(x + i + 2, b - 3, 2, 2, bl); }
        spr(x + 14, b - 25, santa, 20, "RWKfYF", col);
        flake(x + 6, y + 6, bl); flake(x + 37, y + 8, bl); flake(e - 38, y + 7, bl); flake(e - 6, y + 8, bl);
        pine(e - 20, b - 7, 19, gr, 0); gfx_fill(e - 21, b - 28, 3, 3, gd); gfx_pixel(e - 22, b - 14, rd); gfx_pixel(e - 18, b - 11, gd); gfx_pixel(e - 20, b - 18, rd); gfx_pixel(e - 24, b - 9, bl); gfx_pixel(e - 16, b - 8, rd);
        spine_name(x, w, y + 6, t, UPRIGHT, rd, 0);
        break; }
    case 2: {                                               /* a cabin in the snow, mountains */
        int sn = RGB(190, 210, 244), dk = RGB(30, 60, 120);
        gfx_fill(x, y, w, h, nv); stars(x, y, w, h - 10, 40, 77, sn);
        peak(e - 22, b - 3, 12, RGB(70, 100, 180), wh); peak(e - 9, b - 3, 18, RGB(90, 120, 200), wh);
        gfx_fill(x, b - 4, w, 4, sn);
        pine(x + 6, b - 4, 20, dk, sn); x -= 4;
        gfx_fill(x + 16, b - 13, 17, 10, RGB(110, 62, 34)); gfx_fill(x + 19, b - 10, 4, 4, PAL_YELLOW); gfx_fill(x + 27, b - 10, 4, 4, PAL_YELLOW);
        for (i = 0; i < 6; i++) gfx_fill(x + 14 + i, b - 14 - i, 21 - 2 * i, 1, i < 5 ? wh : sn);
        gfx_fill(x + 28, b - 21, 3, 4, RGB(130, 60, 40)); for (i = 0; i < 4; i++) gfx_pixel(x + 30 + i + i / 2, b - 23 - i, RGB(120, 120, 150));
        x += 4;
        spine_name(x + 4, w, y + 3, t, LEAN, wh, RGB(70, 100, 190));
        gfx_fill(x + w / 2 - 50, y + 19, 112, 1, RGB(230, 60, 170)); gfx_fill(x + w / 2 - 26, y + 20, 60, 1, RGB(230, 60, 170));
        break; }
    case 8: {                                               /* graph paper, the computer, his voice */
        int ln = RGB(204, 200, 190), be = RGB(206, 196, 168), sh = RGB(130, 120, 100);
        gfx_fill(x, y, w, h, cr);
        for (i = 4; i < w; i += 6) gfx_fill(x + i, y, 1, h, ln);
        for (j = 3; j < h; j += 6) gfx_fill(x, y + j, w, 1, ln);
        gfx_fill(x + 8, y + 5, 20, 15, sh); gfx_fill(x + 8, y + 5, 19, 14, be); gfx_fill(x + 10, y + 7, 15, 10, RGB(12, 50, 26));
        gfx_fill(x + 12, y + 9, 8, 1, PAL_GREEN); gfx_fill(x + 12, y + 11, 11, 1, PAL_GREEN); gfx_fill(x + 12, y + 13, 5, 1, PAL_GREEN);
        gfx_fill(x + 6, y + 21, 24, 5, be); gfx_fill(x + 6, y + 26, 24, 1, sh); gfx_fill(x + 20, y + 23, 8, 1, bk); gfx_pixel(x + 8, y + 23, PAL_GREEN);
        gfx_fill(x + 32, y + 5, 13, 9, gr); gfx_fill(x + 33, y + 6, 11, 7, wh); gfx_fill(x + 34, y + 14, 2, 2, gr); for (i = 0; i < 3; i++) gfx_fill(x + 35 + i * 3, y + 9, 2, 2, gr);
        for (i = 0; i < 40; i++) { int a = 1 + (int)(((i * 37 + 11) % 23) * (i < 20 ? i : 40 - i) / 34); gfx_fill(e - 46 + i, y + h / 2 - a, 1, 2 * a, i & 1 ? gr : RGB(40, 140, 80)); }
        spine_name(x, w, y + 6, t, LEAN, RGB(30, 44, 140), 0);
        gfx_fill(x + w / 2 - 36, y + 22, 72, 1, rd);
        break; }
    case 3: {                                               /* SECRET BONUS: black and gold, the visitors' red star */
        static const char *const star[9] = {"....r....", "...rRr...", "rrrRRRrrr", ".rRRRRRr.", "..rRRRr..", "..rRrRr..", ".rRr.rRr.", ".rr...rr.", "........."};
        int col[2] = {rd, RGB(250, 110, 90)};
        gfx_fill(x, y, w, h, RGB(14, 12, 16));
        gfx_fill(x + 2, y + 2, w - 4, 1, gd); gfx_fill(x + 2, b - 3, w - 4, 1, gd); gfx_fill(x + 2, y + 2, 1, h - 4, gd); gfx_fill(e - 3, y + 2, 1, h - 4, gd);
        stars(x + 4, y + 4, w - 8, h - 8, 30, 31, RGB(120, 96, 40));
        spr(x + 9, y + 9, star, 9, "rR", col); spr(e - 18, y + 9, star, 9, "rR", col);
        spine_name(x, w, y + 6, t, LEAN, gd, rd);
        break; }
    case 9: {                                               /* a neon sun going down behind a grid */
        int pk = RGB(236, 50, 170), cy = RGB(60, 200, 226), pu = RGB(130, 40, 150), hz = b - 10;
        gfx_fill(x, y, w, h, RGB(18, 8, 44)); stars(x, y, w, h - 12, 46, 5, wh);
        for (j = -13; j <= 3; j++) if (j < -3 || j & 1) for (i = -14; i <= 14; i++) if (i * i + j * j <= 190) gfx_pixel(x + 26 + i, hz - 4 + j, j < -7 ? PAL_YELLOW : j < -2 ? RGB(250, 150, 50) : pk);
        gfx_fill(x, hz, w, b - hz, RGB(30, 8, 52));
        for (j = 0; j < 4; j++) gfx_fill(x, hz + j * (j + 3) / 2, w, 1, pk);
        for (i = -12; i <= 12; i++) for (j = hz; j < b; j++) { int px = x + w / 2 + i * (7 + (j - hz) * 2); if (px >= x && px < e) gfx_pixel(px, j, pu); }
        for (i = 0; i < 18; i++) { gfx_pixel(x + 44 - i / 3, hz - 1 - i % 5, cy); }
        for (i = 0; i < 22; i++) { int q = (i % 8) * 3 / 2 + i / 5; gfx_pixel(e - 24 - q, b - 27 + i, cy); gfx_pixel(e - 24 + q, b - 27 + i, cy); if (i % 8 == 7) gfx_fill(e - 24 - q, b - 27 + i, 2 * q + 1, 1, pk); }
        gfx_fill(e - 25, b - 6, 3, 4, cy);
        spine_name(x, w, y + 5, t, LEAN, RGB(250, 110, 210), RGB(40, 130, 200));
        break; }
    case 10: {                                              /* arcade: a pad, invaders, a red card with a gold key */
        int c1[1] = {RGB(90, 230, 120)}, c2[1] = {RGB(240, 90, 80)};
        gfx_fill(x, y, w, h, RGB(16, 16, 30)); stars(x, y, w, h, 30, 9, RGB(120, 130, 170));
        gfx_fill(x, y, w, 2, RGB(60, 200, 226)); gfx_fill(x, b - 2, w, 2, RGB(236, 50, 170));
        gfx_fill(x + 6, y + 9, 38, 16, RGB(70, 70, 76)); gfx_fill(x + 6, y + 9, 37, 15, RGB(200, 198, 190)); gfx_fill(x + 8, y + 12, 33, 10, RGB(40, 40, 44));
        gfx_fill(x + 11, y + 16, 8, 2, RGB(200, 198, 190)); gfx_fill(x + 14, y + 13, 2, 8, RGB(200, 198, 190)); gfx_fill(x + 22, y + 18, 3, 1, wh); gfx_fill(x + 27, y + 18, 3, 1, wh); dsc(x + 33, y + 17, 1, rd); dsc(x + 38, y + 17, 1, rd);
        spr(e - 40, y + 5, alien, 8, "g", c1); spr(e - 22, y + 5, alien, 8, "g", c2); spr(e - 31, y + 17, alien, 8, "g", c1);
        gfx_fill(e - 8, b - 8, 2, 4, PAL_YELLOW);
        spine_name(x, w, y + 8, t, UPRIGHT, PAL_YELLOW, rd);
        break; }
    case 11: {                                              /* a castle by moonlight */
        int c[3] = {RGB(16, 10, 26), PAL_YELLOW, RGB(120, 50, 30)}, kb[1] = {RGB(16, 10, 26)}, vi = RGB(84, 50, 128);
        gfx_fill(x, y, w, h, vi); for (j = 0; j < h; j++) gfx_fill(x, y + j, w, 1, j < h / 3 ? RGB(44, 26, 84) : j < h * 2 / 3 ? RGB(66, 38, 108) : vi);
        stars(x, y, w, h / 2, 22, 31, cr); dsc(e - 26, y + 12, 9, RGB(250, 236, 180)); dsc(e - 29, y + 9, 2, RGB(226, 204, 140)); dsc(e - 22, y + 15, 2, RGB(226, 204, 140));
        for (i = 0; i < w; i++) gfx_fill(x + i, b - 4 - (i * 7 % 13 > 8) - (i / 20 & 1), 1, 6, c[0]);
        spr(x + 14, b - 21, castle, 18, "KYD", c); spr(e - 42, y + 5, bat, 5, "k", kb); spr(e - 17, y + 19, bat, 5, "k", kb);
        spine_name(x, w, y + 6, t, UPRIGHT, RGB(250, 236, 180), c[0]);
        break; }
    case 12: {                                              /* sleigh bells: crimson and gold */
        int c[4] = {RGB(140, 90, 26), gd, wh, rd}, d[1] = {RGB(70, 36, 18)};
        gfx_fill(x, y, w, h, RGB(120, 16, 26)); stars(x, y, w, h, 40, 3, RGB(240, 200, 190));
        gfx_fill(x, y + 2, w, 1, gd); gfx_fill(x, b - 3, w, 1, gd);
        spr(x + 7, y + 10, bell, 15, "gYwD", c); spr(x + 25, y + 10, bell, 15, "gYwD", c);
        gfx_fill(x + 13, y + 7, 22, 3, gr); dsc(x + 23, y + 9, 2, rd); gfx_fill(x + 17, y + 11, 3, 5, gr); gfx_fill(x + 27, y + 11, 3, 5, gr);
        dsc(e - 26, y + 14, 12, RGB(244, 226, 170)); spr(e - 35, y + 9, deer, 13, "d", d);
        spine_name(x, w, y + 6, t, LEAN, gd, bk);
        break; }
    case 13: {                                              /* rock: bolts, a joystick */
        int gy = RGB(90, 90, 96);
        gfx_fill(x, y, w, h, RGB(26, 24, 28)); stars(x, y, w, h, 60, 12, gy);
        for (j = 0; j < 2; j++) for (i = 0; i < 20; i++) { int q = (i < 10 ? 12 - i : 21 - i), px = j ? e - 50 : x + 33; gfx_fill(px + q - (i >= 10) * 3, y + 6 + i, i >= 9 && i <= 11 ? 9 : 4, 1, i < 6 ? RGB(250, 110, 60) : rd); }
        gfx_fill(x + 8, b - 11, 24, 8, RGB(60, 58, 64)); gfx_fill(x + 8, b - 11, 24, 1, gy); gfx_fill(x + 15, b - 21, 3, 11, gy); dsc(x + 16, b - 22, 4, rd); gfx_pixel(x + 15, b - 24, wh); dsc(x + 26, b - 12, 2, PAL_YELLOW);
        gfx_fill(e - 34, y + 7, 28, 21, RGB(110, 100, 90)); gfx_fill(e - 33, y + 8, 26, 19, RGB(46, 42, 44)); gfx_fill(e - 33, y + 8, 26, 4, RGB(170, 150, 120)); for (i = 0; i < 5; i++) gfx_fill(e - 30 + i * 5, y + 9, 2, 2, bk);
        for (j = 0; j < 12; j++) for (i = j & 1; i < 22; i += 2) gfx_pixel(e - 31 + i, y + 14 + j, gy);
        spine_name(x, w, y + 7, t, UPRIGHT, cr, rd);
        break; }
    default:                                                /* a green card with a stave of notes */
        gfx_fill(x, y, w, h, RGB(10, 60, 44));
        for (i = 0; i < w; i++) for (j = 0; j < 4; j++) gfx_pixel(x + i, y + 10 + j * 4 + (i / 12 & 1), RGB(140, 110, 50));
        note(x + 10, y + 22, 1, gd); note(x + 32, y + 18, 0, gd); note(e - 40, y + 20, 0, gd); note(e - 22, y + 23, 1, gd);
        spine_name(x, w, y + 6, t, LEAN, gd, bk);
    }
}

/* The unit: a walnut carcass, a well for the spines to stand in, a shelf board under each,
   and a spine with a paper label lettered with the tape's name. */
static void draw_rack(const Rect *clip)
{
    const Rect *u = &r_panel;
    int i;
    gfx_fill(u->x, u->y, u->w, u->h, c_rail);                       /* the carcass */
    gfx_fill(u->x, u->y, u->w, 3, c_lip);                           /* lit along the top */
    gfx_fill(u->x, u->y, 3, u->h, c_lip);
    gfx_fill(u->x + u->w - 4, u->y, 4, u->h, c_back);               /* shaded down the right */
    gfx_fill(u->x, u->y + u->h - 5, u->w, 5, c_back);
    for (i = 0; i < ncols; i++) {                                   /* a well for each column */
        int wx = u->x + 10 + i * COL_W;
        gfx_fill(wx, u->y + 11, COL_W - 20, u->h - 21, c_back);
        gfx_fill(wx, u->y + 11, COL_W - 20, 2, c_frame);
    }
    for (i = 0; i < n_shown; i++) {
        const Rect *r = &r_tape[shown[i]];
        int k, cl = pal_nearest(150, 146, 166), cd = pal_nearest(84, 78, 98), cs = pal_nearest(214, 212, 228);
        Rect all = {r->x - 4, r->y - 4, r->w + 8, r->h + 10};
        if (!rect_overlap(clip, &all)) continue;
        /* the clear case: a ribbed grip at each end, light along its top edge */
        gfx_fill(r->x, r->y, r->w, r->h, cd);
        gfx_fill(r->x, r->y, r->w, 1, cs); gfx_fill(r->x, r->y + 1, r->w, 1, cl);
        gfx_fill(r->x, r->y + r->h - 2, r->w, 2, PAL_BLACK);
        for (k = 0; k < 2; k++) {
            int gx = k ? r->x + r->w - 7 : r->x + 1, q;
            gfx_fill(gx, r->y + 4, 6, r->h - 9, cl);
            for (q = 0; q < 8; q++) gfx_fill(gx + 1, r->y + 7 + q * 4, 4, 2, cd);
        }
        spine_art(shown[i], r->x + 8, r->y + 3, r->w - 16, r->h - 7);
        for (k = 0; k < 26; k++) gfx_pixel(r->x + 14 + k * 2, r->y + 3, cs);                /* a glint on the plastic */
        gfx_fill(r->x - 4, r->y + r->h + 1, r->w + 8, 4, c_rail);   /* the shelf board under it */
        gfx_fill(r->x - 4, r->y + r->h + 1, r->w + 8, 1, c_frame);
    }
}

void rack_draw(const Rect *clip)
{
    Rect ov;
    if (!is_open) return;
    ov = rect_union(&r_panel, &r_caption);
    if (!rect_overlap(clip, &ov)) return;
    gfx_clip(clip);
    draw_rack(clip);
    if (hover >= 0) {
        Rect r = r_tape[hover];
        int k;
        for (k = 0; k < 2; k++) {
            gfx_fill(r.x - 3 + k, r.y - 3 + k, r.w + 6 - 2 * k, 1, PAL_AMBER);
            gfx_fill(r.x - 3 + k, r.y + r.h + 2 - k, r.w + 6 - 2 * k, 1, PAL_AMBER);
            gfx_fill(r.x - 3 + k, r.y - 3 + k, 1, r.h + 6 - 2 * k, PAL_AMBER);
            gfx_fill(r.x + r.w + 2 - k, r.y - 3 + k, 1, r.h + 6 - 2 * k, PAL_AMBER);
        }
    }
    gfx_fill(r_caption.x + 2, r_caption.y + 1, gfx_text_w("Pick a tape for the Dandy deck") + 10, 18, PAL_BLACK);
    gfx_text(r_caption.x + 7, r_caption.y + 2, "Pick a tape for the Dandy deck", PAL_AMBER);
}
