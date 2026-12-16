/* Clipped software drawing into the back buffer, plus dirty-rect tracking. */
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "xmas.h"

extern unsigned char rom_font[256 * 16];
extern unsigned char rom_font8[256 * 8];
static Rect clip = {0, 0, SCR_W, SCR_H};

const Rect *gfx_clip_rect(void) { return &clip; }

void gfx_clip(const Rect *r)
{
    clip = *r;
    if (clip.x < 0) { clip.w += clip.x; clip.x = 0; }
    if (clip.y < 0) { clip.h += clip.y; clip.y = 0; }
    if (clip.x + clip.w > SCR_W) clip.w = SCR_W - clip.x;
    if (clip.y + clip.h > SCR_H) clip.h = SCR_H - clip.y;
    if (clip.w < 0) clip.w = 0;
    if (clip.h < 0) clip.h = 0;
}

int rect_hit(const Rect *r, int x, int y)
{
    return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

int rect_overlap(const Rect *a, const Rect *b)
{
    return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

Rect rect_union(const Rect *a, const Rect *b)
{
    Rect r;
    int x1 = a->x + a->w > b->x + b->w ? a->x + a->w : b->x + b->w;
    int y1 = a->y + a->h > b->y + b->h ? a->y + a->h : b->y + b->h;
    r.x = a->x < b->x ? a->x : b->x;
    r.y = a->y < b->y ? a->y : b->y;
    r.w = x1 - r.x; r.h = y1 - r.y;
    return r;
}

/* intersect a w*h box at (x,y) with clip; returns 0 if empty */
static int cliprect(int *x, int *y, int *w, int *h, int *sx, int *sy)
{
    *sx = 0; *sy = 0;
    if (*x < clip.x) { *sx = clip.x - *x; *w -= *sx; *x = clip.x; }
    if (*y < clip.y) { *sy = clip.y - *y; *h -= *sy; *y = clip.y; }
    if (*x + *w > clip.x + clip.w) *w = clip.x + clip.w - *x;
    if (*y + *h > clip.y + clip.h) *h = clip.y + clip.h - *y;
    return *w > 0 && *h > 0;
}

void gfx_blit_opaque(const Asset *a, int x, int y)
{
    int w = a->w, h = a->h, sx, sy, row;
    if (!cliprect(&x, &y, &w, &h, &sx, &sy)) return;
    for (row = 0; row < h; row++)
        memcpy(back + (y + row) * SCR_W + x, a->pix + (sy + row) * a->w + sx, w);
}

void gfx_blit_region(const Asset *a, int x, int y, const Rect *sub)
{
    /* draw part sub (in asset coords) of a, placing asset origin at x,y */
    int dx = x + sub->x, dy = y + sub->y, w = sub->w, h = sub->h, sx, sy, row;
    if (!cliprect(&dx, &dy, &w, &h, &sx, &sy)) return;
    sx += sub->x; sy += sub->y;
    for (row = 0; row < h; row++)
        memcpy(back + (dy + row) * SCR_W + dx, a->pix + (sy + row) * a->w + sx, w);
}

void gfx_blit(const Asset *a, int x, int y)
{
    int w = a->w, h = a->h, sx, sy, row, col;
    if (!cliprect(&x, &y, &w, &h, &sx, &sy)) return;
    for (row = 0; row < h; row++) {
        unsigned char *d = back + (y + row) * SCR_W + x;
        const unsigned char *s = a->pix + (sy + row) * a->w + sx;
        /* four pixels at a time: sprites are mostly runs of solid or of empty pixels */
        for (col = 0; col + 4 <= w; col += 4) {
            unsigned long v;
            memcpy(&v, s + col, 4);
            if (!v) continue;
            if (((v - 0x01010101UL) & ~v & 0x80808080UL) == 0) { memcpy(d + col, &v, 4); continue; }     /* no zero byte */
            if (s[col]) d[col] = s[col];
            if (s[col + 1]) d[col + 1] = s[col + 1];
            if (s[col + 2]) d[col + 2] = s[col + 2];
            if (s[col + 3]) d[col + 3] = s[col + 3];
        }
        for (; col < w; col++) {
            unsigned char c = s[col];
            if (c) d[col] = c;
        }
    }
}

/* rotated/scaled sprite: pivot (a->px,a->py) lands on (dx,dy); index 0 transparent */
void gfx_blit_xform(const Asset *a, int dx, int dy, float ang, float sx, float sy)
{
    float c, s, fx0 = 1e9f, fx1 = -1e9f, fy0 = 1e9f, fy1 = -1e9f;
    int x0, y0, x1, y1, x, y, i, du, dv;
    /* Static wall art and idle props need no inverse transform. */
    if (ang == 0 && sx == 1 && sy == 1) { gfx_blit(a, dx - a->px, dy - a->py); return; }
    if (ang == 0 && sx == -1 && sy == 1) {              /* the cat facing left: a plain mirrored copy */
        x0 = dx + a->px - a->w + 1; y0 = dy - a->py; x1 = x0 + a->w; y1 = y0 + a->h;
        i = x1 - 1;                                     /* where column 0 lands */
        if (x0 < clip.x) x0 = clip.x;
        if (x1 > clip.x + clip.w) x1 = clip.x + clip.w;
        y = y0 < clip.y ? clip.y : y0;
        if (y1 > clip.y + clip.h) y1 = clip.y + clip.h;
        for (; y < y1; y++) {
            unsigned char *row = back + y * SCR_W;
            const unsigned char *src = a->pix + (y - y0) * a->w + (i - x0);
            for (x = x0; x < x1; x++) { unsigned char p = *src--; if (p) row[x] = p; }
        }
        return;
    }
    if ((sx < 0.02f && sx > -0.02f) || (sy < 0.02f && sy > -0.02f)) return;
    c = cosf(ang); s = sinf(ang);
    for (i = 0; i < 4; i++) {                           /* the box its four corners really need */
        float u = ((i & 1 ? a->w : 0) - a->px) * sx, v = ((i & 2 ? a->h : 0) - a->py) * sy;
        float fx = c * u - s * v, fy = s * u + c * v;
        if (fx < fx0) fx0 = fx;
        if (fx > fx1) fx1 = fx;
        if (fy < fy0) fy0 = fy;
        if (fy > fy1) fy1 = fy;
    }
    x0 = dx + (int)fx0 - 1; x1 = dx + (int)fx1 + 2; y0 = dy + (int)fy0 - 1; y1 = dy + (int)fy1 + 2;
    if (x0 < clip.x) x0 = clip.x;
    if (y0 < clip.y) y0 = clip.y;
    if (x1 > clip.x + clip.w) x1 = clip.x + clip.w;
    if (y1 > clip.y + clip.h) y1 = clip.y + clip.h;
    /* 16.16 steps along the row instead of a division and a floor for every pixel.  The sprite is
       convex, so a row enters it once and leaves it once. */
    du = (int)(c / sx * 65536); dv = (int)(-s / sy * 65536);
    for (y = y0; y < y1; y++) {
        unsigned char *row = back + y * SCR_W;
        float rx = x0 - dx, ry = y - dy;
        int u = (int)(((c * rx + s * ry) / sx + a->px) * 65536), v = (int)(((-s * rx + c * ry) / sy + a->py) * 65536), in = 0;
        for (x = x0; x < x1; x++, u += du, v += dv) {
            unsigned char p;
            if ((unsigned)(u >> 16) >= (unsigned)a->w || (unsigned)(v >> 16) >= (unsigned)a->h) { if (in) break; continue; }
            in = 1;
            p = a->pix[(v >> 16) * a->w + (u >> 16)];
            if (p) row[x] = p;
        }
    }
}

/* sprite drawn with each 3x3 cell pushed outward by k pixels (explode effect) */
void gfx_blit_burst(const Asset *a, int x, int y, float k)
{
    int u, v;
    for (v = 0; v < a->h; v++)
        for (u = 0; u < a->w; u++) {
            unsigned char p = a->pix[v * a->w + u];
            int cu = u * 3 / a->w - 1, cv = v * 3 / a->h - 1;
            if (p) gfx_pixel(x + u + (int)(cu * k * (1.0f + (cv & 1) * 0.3f)), y + v + (int)(cv * k + k * k * 0.02f), p);
        }
}

void gfx_blit_remap(const Asset *a, int x, int y, const unsigned char *map)
{
    int w = a->w, h = a->h, sx, sy, row, col;
    if (!cliprect(&x, &y, &w, &h, &sx, &sy)) return;
    for (row = 0; row < h; row++) {
        unsigned char *d = back + (y + row) * SCR_W + x;
        const unsigned char *s = a->pix + (sy + row) * a->w + sx;
        for (col = 0; col < w; col++) if (s[col]) d[col] = map[s[col]];
    }
}

void gfx_fill(int x, int y, int w, int h, int c)
{
    int sx, sy, row;
    if (!cliprect(&x, &y, &w, &h, &sx, &sy)) return;
    for (row = 0; row < h; row++) memset(back + (y + row) * SCR_W + x, c, w);
}

void gfx_pixel(int x, int y, int c)
{
    if (x >= clip.x && y >= clip.y && x < clip.x + clip.w && y < clip.y + clip.h)
        back[y * SCR_W + x] = (unsigned char)c;
}

void gfx_line(int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    for (;;) {
        gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int gfx_text_w(const char *s) { return (int)strlen(s) * 8; }

void gfx_text(int x, int y, const char *s, int c)
{
    if (y >= clip.y + clip.h || y + 16 <= clip.y || x >= clip.x + clip.w || x + (int)strlen(s) * 8 <= clip.x) return;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font + (unsigned char)*s * 16;
        int r, b;
        for (r = 0; r < 16; r++)
            for (b = 0; b < 8; b++)
                if (g[r] & (0x80 >> b)) gfx_pixel(x + b, y + r, c);
    }
}

void gfx_text8(int x, int y, const char *s, int c)
{
    if (y >= clip.y + clip.h || y + 8 <= clip.y || x >= clip.x + clip.w || x + (int)strlen(s) * 8 <= clip.x) return;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font8 + (unsigned char)*s * 8;
        int r, b;
        for (r = 0; r < 8; r++)
            for (b = 0; b < 8; b++)
                if (g[r] & (0x80 >> b)) gfx_pixel(x + b, y + r, c);
    }
}

void gfx_text_shadow(int x, int y, const char *s, int c)
{
    gfx_text(x + 1, y + 1, s, PAL_BLACK);
    gfx_text(x, y, s, c);
}

/* ------------------------------------------------------- dirty rects ---- */
#define MAXDIRTY 48
Rect dirty[MAXDIRTY];
int ndirty;

void dirty_add(int x, int y, int w, int h)
{
    Rect r; int i;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    r.x = x; r.y = y; r.w = w; r.h = h;
    for (i = 0; i < ndirty; i++) {
        if (rect_overlap(&dirty[i], &r)) {
            Rect u = rect_union(&dirty[i], &r);
            /* merge when it does not waste too much area */
            if (u.w * u.h <= dirty[i].w * dirty[i].h + r.w * r.h + 4096) {
                dirty[i] = u;
                return;
            }
        }
    }
    if (ndirty < MAXDIRTY) dirty[ndirty++] = r;
    else dirty_all();
}

void dirty_addr(const Rect *r) { dirty_add(r->x, r->y, r->w, r->h); }

void dirty_all(void)
{
    ndirty = 1;
    dirty[0].x = 0; dirty[0].y = 0; dirty[0].w = SCR_W; dirty[0].h = SCR_H;
}
