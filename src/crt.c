/* The talking computer's CRT: a little beige monitor that appears while the
 * XMAS TALK tape plays. The sentence types out word by word as it is spoken,
 * asides (the computer interrupting himself) show in amber, and the phosphor
 * glows with the loudness of the voice. Colours use palette slots 88..95.
 * The words appear on the real Dandy PC on the floor, and nowhere else: the tape
 * cannot be played until that present is open, so the old pop-up monitor that used
 * to float over the cassette deck is gone. */
#include <string.h>
#include <math.h>
#include "xmas.h"

#define C_BG     (PAL_GLINT0 + 0)
#define C_DIM    (PAL_GLINT0 + 1)
#define C_TEXT   (PAL_GLINT0 + 2)
#define C_HALO   (PAL_GLINT0 + 3)
#define C_CASE   (PAL_GLINT0 + 4)
#define C_SHADOW (PAL_GLINT0 + 5)
#define C_LIGHT  (PAL_GLINT0 + 6)
#define C_ASIDE  (PAL_GLINT0 + 7)

static const Rect r_mon = {534, 4, 260, 122};
static const Rect r_scr = {552, 16, 224, 80};
#define COLS 26
#define ROWS 9
/* While he is talking the machine comes forward four times the size, so the words can be read
   across a room.  BIG is where the enlarged sprite is drawn and SCALE how much bigger; the glass
   is the same patch of the sprite, measured out at the new size. */
#define PC_K 4
static Rect pc_big(void)                /* the whole enlarged machine */
{
    const Asset *pi = dat_find("pc_icon");
    Rect q = {0, 0, 0, 0};
    if (!pi) return q;
    q.w = pi->w * PC_K; q.h = pi->h * PC_K;
    q.x = (SCR_W - q.w) / 2;
    q.y = SCR_H - 8 - q.h;
    if (q.y < 0) q.y = 0;
    return q;
}
static Rect pc_glass(void)
{
    const Asset *pi = dat_find("pc_icon");
    Rect b = pc_big(), q = {0, 0, 0, 0};
    if (!pi) return q;
    q.x = b.x + 13 * PC_K; q.y = b.y + 6 * PC_K; q.w = 82 * PC_K; q.h = 52 * PC_K;
    return q;
}
static int on_pc(void) { return room_boxes_out() && pc_glass().w > 0; }
static int shown = 0;
static float glow = 0;
int crt_big_up(void) { return shown && on_pc(); }
static const char *last_text = NULL;

static void fill_round(int x, int y, int w, int h, int r, int c)
{
    int j;
    for (j = 0; j < h; j++) {
        int inset = 0;
        if (j < r) inset = r - (int)sqrtf((float)(r * r - (r - j) * (r - j)));
        else if (j >= h - r) inset = r - (int)sqrtf((float)(r * r - (j - (h - r - 1)) * (j - (h - r - 1))));
        gfx_fill(x + inset, y + j, w - 2 * inset, 1, c);
    }
}

int crt_hit(int x, int y) { (void)x; (void)y; return 0; }   /* no pop-up monitor to click any more */

void crt_update(void)
{
    const char *text; float prog, level; int aside;
    /* The enlarged machine fills the middle of the room, so it only comes up when the room is
       what you are looking at: with the deck or the rack open it would cover them. */
    int on = music_talk_status(&text, &prog, &level, &aside) && !games_is_open() && !pc_is_open()
             && !deck_is_open() && !rack_is_open() && on_pc();
    Rect r = r_mon;
    r.h += 14;
    if (on_pc()) r = pc_big();      /* the whole enlarged machine, not just its glass */
    glow += ((on ? level : 0) - glow) * 0.35f;
    if (on || shown) dirty_addr(&r);
    if (on != shown) { shown = on; dirty_all(); }
    if (on) last_text = text;
}

void crt_palette(unsigned char *pal)
{
    float g = glow;
    unsigned char *p = pal + PAL_GLINT0 * 3;
#define SET(i, r, gg, b) { int R = (int)(r), G = (int)(gg), B = (int)(b); p[(i)*3] = (unsigned char)(R > 255 ? 255 : R); p[(i)*3+1] = (unsigned char)(G > 255 ? 255 : G); p[(i)*3+2] = (unsigned char)(B > 255 ? 255 : B); }
    SET(0, 4 + 10 * g, 22 + 50 * g, 10 + 20 * g);          /* phosphor background */
    SET(1, 30 + 30 * g, 110 + 60 * g, 50 + 30 * g);        /* spoken text, dim */
    SET(2, 120 + 120 * g, 235 + 20 * g, 140 + 100 * g);    /* current word, bright */
    SET(3, 20 + 60 * g, 90 + 140 * g, 40 + 80 * g);        /* halo */
    SET(4, 206, 196, 168);                                 /* beige case */
    SET(5, 138, 128, 104);
    SET(6, 236, 230, 208);
    SET(7, 255, 170 + 60 * g, 40 + 40 * g);                /* amber asides */
#undef SET
}

/* the sentence so far, word-wrapped to cols and scrolled so its last rows fit in `rows` */
static int word_k = 1;              /* how many screen pixels to a font pixel */
extern unsigned char rom_font8[256 * 8];
static void big_char(int x, int y, int ch, int c)
{
    const unsigned char *g = rom_font8 + (unsigned char)ch * 8;
    int r, b;
    if (word_k == 1) { char t[2] = {(char)ch, 0}; gfx_text8(x, y, t, c); return; }
    for (r = 0; r < 8; r++)
        for (b = 0; b < 8; b++)
            if (g[r] & (0x80 >> b)) gfx_fill(x + b * word_k, y + r * word_k, word_k, word_k, c);
}
static void crt_words(int x0, int y0, int cols, int rows, const char *text, float prog, int aside)
{
    int n = (int)strlen(text), upto = (int)(prog * n * 1.06f) + 1, i, col, row, word_start, cur_end, pass, first = 0;
    char ch[2] = {0, 0};
    if (upto > n) upto = n;
    while (upto < n && text[upto] != ' ') upto++;            /* whole words */
    cur_end = upto;
    word_start = upto - 1;
    while (word_start > 0 && text[word_start - 1] != ' ') word_start--;
    for (pass = 0; pass < 2; pass++) {                       /* first count the rows, then draw the last ones */
        col = row = 0; i = 0;
        while (i < upto) {
            int ws = i, we = i;
            while (we < n && text[we] != ' ') we++;
            if (col + (we - ws) > cols && col > 0) { row++; col = 0; }
            for (; i < we && i < upto; i++, col++) {
                if (col >= cols) { row++; col = 0; }
                if (pass && row >= first) {
                    ch[0] = text[i];
                    big_char(x0 + col * 8 * word_k, y0 + (row - first) * 8 * word_k, ch[0],
                             aside ? C_ASIDE : (i >= word_start && i < cur_end ? C_TEXT : C_DIM));
                }
            }
            if (i < upto && text[i] == ' ') { i++; col++; }
            if (col >= cols) { row++; col = 0; }
        }
        if (!pass) first = row >= rows ? row - rows + 1 : 0;
    }
    if (((int)(now_seconds() * 3)) & 1)
        gfx_fill(x0 + col * 8 * word_k, y0 + (row - first) * 8 * word_k, 7 * word_k, 8 * word_k,
                 aside ? C_ASIDE : C_TEXT);     /* block cursor */
}

void crt_draw(const Rect *clip)
{
    const char *text; float prog, level; int aside;
    Rect r = r_mon;
    r.h += 14;
    if (on_pc()) r = pc_big();
    if (!shown || !rect_overlap(clip, &r)) return;
    if (!music_talk_status(&text, &prog, &level, &aside)) return;
    gfx_clip(clip);
    if (on_pc()) {                  /* the real machine, brought forward and blown up */
        const Asset *pi = dat_find("pc_icon");
        Rect b = pc_big(), g = pc_glass();
        /* pc_icon's pivot is its top-left corner, so that is what the enlarged copy is hung
           from -- handing it the middle of the box put three quarters of the machine off
           the bottom right of the screen. */
        if (pi) gfx_blit_xform(pi, b.x, b.y, 0, (float)PC_K, (float)PC_K);
        gfx_fill(g.x, g.y, g.w, g.h, C_BG);
        /* 24 pixels a letter: twelve to a line and seven lines, which keeps all of them on the glass.  They were 32 wide
           and wrapped as if they were 8, so the words ran off the monitor and stayed there, over the tree. */
        word_k = 3;
        crt_words(g.x + 5 * PC_K, g.y + 4 * PC_K, (g.w - 10 * PC_K) / (8 * word_k), (g.h - 8 * PC_K) / (8 * word_k), text, prog, aside);
        word_k = 1;
        return;
    }
    /* case, stand and screen */
    fill_round(r_mon.x + 80, r_mon.y + r_mon.h - 2, r_mon.w - 160, 10, 3, C_SHADOW);
    gfx_fill(r_mon.x + 50, r_mon.y + r_mon.h + 6, r_mon.w - 100, 4, C_CASE);
    fill_round(r_mon.x, r_mon.y, r_mon.w, r_mon.h, 10, C_SHADOW);
    fill_round(r_mon.x + 2, r_mon.y + 1, r_mon.w - 4, r_mon.h - 4, 10, C_CASE);
    gfx_fill(r_mon.x + 10, r_mon.y + 3, r_mon.w - 20, 2, C_LIGHT);
    fill_round(r_scr.x - 6, r_scr.y - 6, r_scr.w + 12, r_scr.h + 12, 12, C_HALO);
    fill_round(r_scr.x - 3, r_scr.y - 3, r_scr.w + 6, r_scr.h + 6, 10, C_SHADOW);
    fill_round(r_scr.x, r_scr.y, r_scr.w, r_scr.h, 9, C_BG);
    gfx_text8(r_mon.x + 14, r_mon.y + r_mon.h - 16, "DANDY PC", C_SHADOW);
    gfx_fill(r_mon.x + r_mon.w - 26, r_mon.y + r_mon.h - 14, 8, 4, glow > 0.05f ? PAL_GREEN : C_SHADOW);
    crt_words(r_scr.x + 6, r_scr.y + 6, COLS, ROWS - 1, text, prog, aside);       /* words appear as they are said */
    (void)last_text;
}
