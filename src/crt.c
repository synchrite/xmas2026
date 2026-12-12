/* The talking computer's CRT: a little beige monitor that appears while the
 * XMAS TALK tape plays. The sentence types out word by word as it is spoken,
 * asides (the computer interrupting himself) show in amber, and the phosphor
 * glows with the loudness of the voice. Colours use palette slots 88..95. */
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
static int shown = 0;
static float glow = 0;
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

int crt_hit(int x, int y) { return shown && rect_hit(&r_mon, x, y); }

void crt_update(void)
{
    const char *text; float prog, level; int aside;
    int on = music_talk_status(&text, &prog, &level, &aside) && !games_is_open() && !pc_is_open();
    Rect r = r_mon;
    r.h += 14;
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

void crt_draw(const Rect *clip)
{
    const char *text; float prog, level; int aside;
    Rect r = r_mon;
    int n, upto, i, col, row, word_start, cur_end;
    char line[COLS + 1];
    r.h += 14;
    if (!shown || !rect_overlap(clip, &r)) return;
    if (!music_talk_status(&text, &prog, &level, &aside)) return;
    gfx_clip(clip);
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
    /* words appear as they are said */
    n = (int)strlen(text);
    upto = (int)(prog * n * 1.06f) + 1;
    if (upto > n) upto = n;
    while (upto < n && text[upto] != ' ') upto++;            /* whole words */
    cur_end = upto;
    word_start = upto - 1;
    while (word_start > 0 && text[word_start - 1] != ' ') word_start--;
    col = row = 0; i = 0;
    while (i < upto && row < ROWS - 1) {
        /* word wrap */
        int ws = i, we = i;
        while (we < n && text[we] != ' ') we++;
        if (col + (we - ws) > COLS && col > 0) { row++; col = 0; }
        if (row >= ROWS - 1) break;
        for (; i < we && i < upto; i++, col++) {
            line[0] = text[i]; line[1] = 0;
            gfx_text8(r_scr.x + 6 + col * 8, r_scr.y + 6 + row * 8,
                      line, aside ? C_ASIDE : (i >= word_start && i < cur_end ? C_TEXT : C_DIM));
        }
        if (i < upto && text[i] == ' ') { i++; col++; }
        if (col >= COLS) { row++; col = 0; }
    }
    /* blinking block cursor */
    if (((int)(now_seconds() * 3)) & 1) gfx_fill(r_scr.x + 6 + col * 8, r_scr.y + 6 + row * 8, 7, 8, aside ? C_ASIDE : C_TEXT);
    (void)last_text;
}
