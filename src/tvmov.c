/* The TV's movie channels: sixteen of them, 126 eight-second shots in all, drawn in code straight
 * into the TV's flat picture (120 x 109, sixteen colours).  They are our own pixel drawings of
 * remembered moments from well-loved films and programmes - pantomimes, nothing copied from a
 * real frame - and the set names the film when you hold Space (ch_names in room.c).
 * No artwork on the disk at all; the whole lot is a few kilobytes of drawing calls.
 *
 * Depth comes from weaving two colours rather than adding more, since there is no disk space for
 * more: see the note above Dth.  Two channels are deliberately left alone - the Yule Log, and the
 * games channel, whose screens stay flat because flat colour is what makes an 8-bit game read. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "xmas.h"

/* the channels, in the order they come round on the set */
enum { MOV_LIFE, MOV_HOME, MOV_SPOOKY, MOV_SHIP, MOV_CLAY, MOV_ROBOT, MOV_SPACE, MOV_TREASURE,
       MOV_SNOWMAN, MOV_NATURE, MOV_SHOP, MOV_YULE, MOV_ADS, MOV_TOWER, MOV_GAMESHOW, MOV_GAMES, NMOV };
static unsigned char *B;
static int W, H;

enum { K, NAVY, BLUE, SKY, WHITE, LGREY, GREY, DGREY, RED, ORANGE, YELLOW, GREEN, DGREEN, BROWN, SKIN, PURPLE };
static const unsigned char base_pal[16][3] = {
    {0, 0, 0}, {10, 14, 50}, {40, 70, 170}, {110, 170, 240}, {255, 255, 255}, {190, 195, 205}, {120, 125, 135},
    {60, 62, 70}, {215, 40, 40}, {240, 140, 40}, {250, 220, 70}, {60, 180, 70}, {20, 90, 40}, {120, 75, 40},
    {240, 190, 150}, {150, 80, 190}};

/* Most channels share the palette above.  A few want a different set of sixteen: the table below
 * swaps single entries for one channel each (channel, slot, r, g, b), which is far cheaper than a
 * palette per channel and lets the fire channel be all embers and the ice channel all blues. */
static const unsigned char pal_ovr[] = {
    MOV_YULE, NAVY, 40, 10, 4, MOV_YULE, BLUE, 90, 24, 6, MOV_YULE, SKY, 255, 160, 60, MOV_YULE, PURPLE, 160, 40, 10,
    MOV_YULE, GREEN, 190, 90, 20, MOV_YULE, DGREEN, 110, 40, 10, MOV_YULE, LGREY, 230, 120, 40,
    MOV_NATURE, PURPLE, 60, 230, 170, MOV_NATURE, GREEN, 80, 220, 200, MOV_NATURE, DGREEN, 20, 70, 90,
    MOV_NATURE, ORANGE, 255, 180, 120,
    MOV_SHOP, PURPLE, 230, 60, 180, MOV_SHOP, SKY, 120, 230, 255, MOV_SHOP, BLUE, 30, 40, 120,
    MOV_TOWER, BLUE, 70, 80, 110, MOV_TOWER, SKY, 170, 190, 220,
    255};

void tvmov_palette(int m, unsigned char *pal, float *level, float *col)
{
    int i;
    const unsigned char *o;
    for (i = 0; i < 16; i++) {
        int r = base_pal[i][0], g = base_pal[i][1], b = base_pal[i][2];
        if (m == MOV_LIFE) r = g = b = (r * 30 + g * 59 + b * 11) / 100;   /* the old film is black and white */
        pal[i * 3] = r; pal[i * 3 + 1] = g; pal[i * 3 + 2] = b;
    }
    for (o = pal_ovr; *o != 255; o += 5)
        if (o[0] == m) { pal[o[1] * 3] = o[2]; pal[o[1] * 3 + 1] = o[3]; pal[o[1] * 3 + 2] = o[4]; }
    *level = m == MOV_YULE ? 0.85f : 0.7f;
    col[0] = m == MOV_LIFE ? 170 : m == MOV_YULE ? 230 : 150;
    col[1] = m == MOV_LIFE ? 170 : m == MOV_YULE ? 120 : 150;
    col[2] = m == MOV_LIFE ? 170 : m == MOV_YULE ? 50 : 185;
}

/* ---- drawing ---- */
static void R(int x, int y, int w, int h, int c)
{
    int i;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return;
    for (i = 0; i < h; i++) memset(B + (y + i) * W + x, PAL_TV0 + c, w);
}
/* ---- shading ---------------------------------------------------------------------
 * Sixteen colours, and no room on the disk for more.  Depth comes from weaving two of
 * them instead: on a 120-wide picture a checker of two colours reads as a third, so a
 * sky can graduate rather than step, and a lit window can fall off into the dark.
 * Dth draws one woven band, d = 1 a quarter of b, 2 half, 3 three quarters.  Ramp
 * stacks solid bands with woven seams between them, which is a gradient for the price
 * of a few rows.  Both write whole rows, so they cost about what a fill costs. */
static void Dth(int x, int y, int w, int h, int a, int b, int d)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    for (j = 0; j < h; j++) {
        unsigned char *p = B + (y + j) * W + x;
        for (i = 0; i < w; i++) {
            int on = d == 2 ? ((i + j) & 1) : d == 1 ? (((i + j) & 1) && (j & 1)) : (((i + j) & 1) || (j & 1));
            p[i] = (unsigned char)(PAL_TV0 + (on ? b : a));
        }
    }
}
/* A vertical ramp through the given colours between y0 and y1: solid in the middle of
   each step, woven across the joins. */
static void Ramp(int y0, int y1, const unsigned char *c, int n)
{
    int i, span = (y1 - y0) / (n > 1 ? n - 1 : 1), seam = span / 2 < 6 ? span / 2 : 6;
    if (span <= 0) { R(0, y0, W, y1 - y0, c[0]); return; }
    for (i = 0; i < n - 1; i++) {
        int a = y0 + i * span, b = a + span;
        R(0, a, W, span, c[i]);
        if (seam > 0) {                                  /* three woven rows across the join */
            Dth(0, b - seam, W, seam / 3 + 1, c[i], c[i + 1], 1);
            Dth(0, b - seam + seam / 3 + 1, W, seam / 3 + 1, c[i], c[i + 1], 2);
            Dth(0, b - seam + 2 * (seam / 3 + 1), W, seam - 2 * (seam / 3 + 1), c[i], c[i + 1], 3);
        }
    }
    R(0, y0 + (n - 1) * span, W, y1 - (y0 + (n - 1) * span), c[n - 1]);
}
static void Ci(int cx, int cy, int r, int c);
/* The terminator on a ball: everything right of lx inside the circle, woven darker, so
   the edge stays round.  Dithering a rectangle over a sphere cuts a square out of it. */
static void CiSh(int cx, int cy, int r, int lx, int a, int b, int d)
{
    int y;
    for (y = -r; y <= r; y++) {
        int w = (int)sqrtf((float)(r * r - y * y) + 0.5f), x0 = cx - w, x1 = cx + w;
        if (x0 < lx) x0 = lx;
        if (x1 > x0) Dth(x0, cy + y, x1 - x0 + 1, 1, a, b, d);
    }
}
/* A soft halo: solid core, woven skirt.  Lamps, fire, a nose, an explosion. */
static void Glow(int cx, int cy, int r, int c, int back)
{
    int y;
    for (y = -r; y <= r; y++) {
        int w = (int)sqrtf((float)(r * r - y * y) + 0.5f);
        if (w <= 0) continue;
        Dth(cx - w, cy + y, 2 * w + 1, 1, back, c, w > r / 2 ? 1 : w > r / 4 ? 2 : 3);
    }
    Ci(cx, cy, r / 3, c);
}
static void Ci(int cx, int cy, int r, int c)
{
    int y;
    for (y = -r; y <= r; y++) { int w = (int)sqrtf((float)(r * r - y * y) + 0.5f); R(cx - w, cy + y, 2 * w + 1, 1, c); }
}
static void Ln(int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 400;
    while (n--) {
        R(x0, y0, 1, 1, c);
        if (x0 == x1 && y0 == y1) break;
        if (2 * e >= dy) { e += dy; x0 += sx; } else { e += dx; y0 += sy; }
    }
}
static void Tri(int cx, int top, int hw, int h, int c)       /* point up */
{
    int i;
    for (i = 0; i < h; i++) R(cx - i * hw / h, top + i, 2 * (i * hw / h) + 1, 1, c);
}
static void TriD(int cx, int top, int hw, int h, int c)      /* point down */
{
    int i;
    for (i = 0; i < h; i++) R(cx - (h - 1 - i) * hw / h, top + i, 2 * ((h - 1 - i) * hw / h) + 1, 1, c);
}
static const char font[] =
    "25755" "65656" "34443" "65556" "74647" "74644" "34553" "55755" "72227" "11152" "55655" "44447" "57755"
    "65555" "25552" "65644" "25563" "65655" "34216" "72222" "55557" "55552" "55775" "55255" "55222" "71247"
    "22202" "61202" "00002" "22000" "00022";
static void Tx(int x, int y, const char *s, int c)
{
    for (; *s; s++, x += 4) {
        int g = *s >= 'A' && *s <= 'Z' ? *s - 'A' : *s == '!' ? 26 : *s == '?' ? 27 : *s == '.' ? 28 :
                *s == '\'' ? 29 : *s == ',' ? 30 : -1, r, b;
        if (g < 0) continue;
        for (r = 0; r < 5; r++)
            for (b = 0; b < 3; b++)
                if ((font[g * 5 + r] - '0') & (4 >> b)) R(x + b, y + r, 1, 1, c);
    }
}
static void Txc(int y, const char *s, int c) { Tx((W - (int)strlen(s) * 4) / 2, y, s, c); }
static unsigned hs(unsigned i) { i *= 2654435761u; i ^= i >> 13; i *= 2246822519u; return i >> 8; }
static void Stars(int n, int c) { int i; for (i = 0; i < n; i++) R(hs(i * 2 + 1) % W, hs(i * 2 + 2) % (H * 2 / 3), 1, 1, c); }
static void Snow(double t, int n, int c)
{
    int i;
    for (i = 0; i < n; i++)
        R((int)(hs(i + 77) % W + sinf((float)t + i) * 3), (int)(hs(i + 9) % H + t * (7 + i % 6)) % H, 1, 1, c);
}
/* a little person, feet at (x,y), h tall.  arms: 0 down, 1 up, 2 out */
static void Man(int x, int y, int h, int body, int leg, int skin, int arms, float ph)
{
    int hd = h / 4 < 2 ? 2 : h / 4, bh = h * 3 / 8, lh = h - hd - bh, bw = hd + 1, sw = (int)(sinf(ph) * lh / 2), ty = y - lh - bh;
    Ln(x - bw / 4, y - lh, x - bw / 4 + sw, y, leg); Ln(x + bw / 4, y - lh, x + bw / 4 - sw, y, leg);
    R(x - bw / 2, ty, bw, bh, body);
    R(x - hd / 2, ty - hd, hd, hd, skin);
    if (arms == 0) { Ln(x - bw / 2 - 1, ty + 1, x - bw / 2 - 1, ty + bh - 1, body); Ln(x + bw - bw / 2, ty + 1, x + bw - bw / 2, ty + bh - 1, body); }
    else if (arms == 1) { Ln(x - bw / 2 - 1, ty + 1, x - bw / 2 - 2, ty - hd, body); Ln(x + bw - bw / 2, ty + 1, x + bw - bw / 2 + 1, ty - hd, body); }
    else { Ln(x - bw / 2 - 1, ty + 1, x - bw / 2 - bh, ty, body); Ln(x + bw - bw / 2, ty + 1, x + bw - bw / 2 + bh - 1, ty, body); }
}
static void Bird(int x, int y, double t, int c) { int f = sinf((float)t * 9 + x) > 0; Ln(x - 3, y - f, x, y + 1, c); Ln(x, y + 1, x + 3, y - f, c); }
static void Sea(int y, double t, int c, int foam)
{
    int x;
    R(0, y, W, H - y, c);
    for (x = 0; x < W; x += 2) R(x, y + (int)(sinf(x * 0.3f + (float)t * 2) * 1.5f), 2, 1, foam);
}

/* ---- shapes the channels share ---- */
static void Ov(int cx, int cy, int rx, int ry, int c)           /* filled ellipse */
{
    int y;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (y = -ry; y <= ry; y++) { int w = (int)(rx * sqrtf(1.0f - (float)(y * y) / (ry * ry)) + 0.5f); R(cx - w, cy + y, 2 * w + 1, 1, c); }
}
static void Fr(int x, int y, int w, int h, int c)               /* rectangle outline */
{
    R(x, y, w, 1, c); R(x, y + h - 1, w, 1, c); R(x, y, 1, h, c); R(x + w - 1, y, 1, h, c);
}
static void Flame(int x, int y, int w, int h, double t, int seed) /* a lick of fire, hottest inside */
{
    int i;
    for (i = 0; i < 3; i++) {
        int k, hh = h - i * h / 4, ww = w - i * w / 3, c = i == 0 ? RED : i == 1 ? ORANGE : YELLOW;
        for (k = 0; k < hh; k++) {
            float u = (float)k / hh, sw = sinf((float)t * 7 + k * 0.5f + seed + i) * (1.5f + u * 3);
            R(x + (int)sw - (int)(ww * (1 - u) / 2), y - k, 1 + (int)(ww * (1 - u)), 1, c);
        }
    }
}
static void Fire(int x, int y, int w, double t)                 /* logs with flames above them */
{
    int i;
    for (i = 0; i < 4; i++) Flame(x + w / 5 + i * w / 5, y, w / 4, 14 + (int)(sinf((float)t * 5 + i * 2) * 5) + (i == 1 || i == 2 ? 8 : 0), t, i * 3);
    R(x, y, w, 5, BROWN); R(x + w / 6, y - 3, w * 2 / 3, 4, DGREY); R(x, y + 3, w, 2, DGREY);
    for (i = 0; i < 6; i++) R(x + 3 + (int)(hs(i) % (unsigned)(w - 6)), y + 1 + (int)(hs(i + 11) % 3), 2, 1, (hs(i + (int)(t * 4)) & 1) ? ORANGE : RED);
}
static void Tree(int x, int y, int h, double t, int lit)        /* a little Christmas tree */
{
    int i, w = h / 2;
    R(x - 2, y - h / 7, 4, h / 7, BROWN);
    for (i = 0; i < 3; i++) Tri(x, y - h + i * h / 4, w - i * w / 4 + (i ? 2 : 0), h / 3, DGREEN);
    if (lit) for (i = 0; i < 9; i++) {
        int bx = x - w / 2 + (int)(hs(i * 3 + 1) % (unsigned)(w + 1)), by = y - h + 6 + (int)(hs(i * 3 + 2) % (unsigned)(h - 10));
        R(bx, by, 2, 2, ((int)(t * 3) + i) % 3 == 0 ? WHITE : (i & 1) ? RED : YELLOW);
    }
    Tri(x, y - h - 4, 3, 5, YELLOW);
}
static void Snowman(int x, int y, int h, double t, int wave)
{
    int r = h / 5, a = (int)(sinf((float)t * 5) * 4);
    Ov(x, y - r, r + 2, r, WHITE); Ov(x, y - r * 5 / 2 - 1, r, r - 1, WHITE); Ov(x, y - h + r - 1, r - 1, r - 1, WHITE);
    R(x - r + 1, y - h - 1, 2 * r - 2, 4, K); R(x - r + 3, y - h - 5, 2 * r - 6, 5, K);
    R(x - 2, y - h + r - 2, 2, 2, K); R(x + 1, y - h + r - 2, 2, 2, K); R(x, y - h + r + 1, 3, 1, ORANGE);
    R(x - r, y - h + r + 4, 2 * r + 1, 2, RED);
    Ln(x - r, y - r * 5 / 2, x - r - 5, y - r * 5 / 2 - (wave ? a : -2), BROWN);
    Ln(x + r, y - r * 5 / 2, x + r + 5, y - r * 5 / 2 - (wave ? -a : 2), BROWN);
}
static void Deer(int x, int y, int h, float ph, int nose)       /* a reindeer, feet at (x,y) */
{
    int sw = (int)(sinf(ph) * h / 5), b = h / 2;
    Ln(x - b / 2, y - b, x - b / 2 + sw, y, BROWN); Ln(x + b / 2, y - b, x + b / 2 - sw, y, BROWN);
    Ln(x - b / 3, y - b, x - b / 3 - sw, y, BROWN); Ln(x + b / 3, y - b, x + b / 3 + sw, y, BROWN);
    Ov(x, y - b - h / 7, b, h / 6, BROWN);
    R(x + b - 2, y - h + 2, h / 5, h / 3, BROWN); Ov(x + b + 1, y - h + 2, h / 5, h / 7, BROWN);
    Ln(x + b, y - h, x + b - 3, y - h - 6, BROWN); Ln(x + b - 3, y - h - 6, x + b - 6, y - h - 4, BROWN);
    Ln(x + b + 3, y - h, x + b + 5, y - h - 6, BROWN); Ln(x + b + 5, y - h - 6, x + b + 8, y - h - 4, BROWN);
    R(x + b + 2, y - h + 3, 1, 1, K);
    if (nose) R(x + b + (h / 5), y - h + 4, 2, 2, RED);
}
static void Hill(int y, int amp, int c)                         /* a rolling snowy horizon */
{
    int x;
    for (x = 0; x < W; x++) R(x, y + (int)(sinf(x * 0.055f) * amp + sinf(x * 0.13f + 1) * (amp / 3)), 1, H, c);
}
static void Crowd(int y, int n, int h, double t)                /* a row of little watchers */
{
    static const unsigned char cc[6] = {RED, BLUE, PURPLE, GREEN, ORANGE, YELLOW};
    int i;
    for (i = 0; i < n; i++)
        Man(6 + i * (W - 10) / (n - 1), y + (int)(hs(i) % 3), h + (int)(hs(i + 5) % 4), cc[hs(i + 2) % 6], DGREY, SKIN,
            ((int)(t * 2 + i) & 3) == 0 ? 1 : 0, 0);
}
static void Mountain(int cx, int base, int w, int hgt, int c, int cap)
{
    Tri(cx, base - hgt, w, hgt, c); if (cap) Tri(cx, base - hgt, w * 7 / 24, hgt / 4, cap);
}
static void Cat(int x, int y, int c, double t)                  /* a small animal, side on */
{
    int tl = (int)(sinf((float)t * 3) * 5);
    Ov(x, y - 6, 11, 6, c); Ov(x + 10, y - 13, 6, 6, c);
    Tri(x + 7, y - 20, 3, 5, c); Tri(x + 13, y - 20, 3, 5, c);
    R(x + 8, y - 14, 2, 2, WHITE); R(x + 12, y - 14, 2, 2, WHITE);
    R(x + 8, y - 14, 1, 2, K); R(x + 13, y - 14, 1, 2, K); R(x + 10, y - 10, 2, 1, RED);
    Ln(x - 10, y - 9, x - 15, y - 14 + tl, c); R(x - 7, y - 2, 3, 2, c); R(x + 5, y - 2, 3, 2, c);
}
static void Gift(int x, int y, int w, int h, int c, int rib)
{
    R(x, y - h, w, h, c); R(x + w / 2 - 1, y - h, 2, h, rib); R(x, y - h + h / 3, w, 2, rib);
    R(x + w / 2 - 4, y - h - 3, 3, 3, rib); R(x + w / 2 + 1, y - h - 3, 3, 3, rib);
}

/* ---- 0: the old black-and-white Christmas film ---- */
static void mov_life(int shot, float s, double t)
{
    static const unsigned char night[] = {K, K, DGREY, GREY};
    int i;
    /* Shot in black and white, because the film is: the whole channel works on one
       ramp from black to white, and the only warmth is the shape of a lit window. */
    if (shot == 0) {                    /* the bridge, snow falling, the angel comes down */
        Ramp(0, 58, night, 4);
        for (i = 0; i < 26; i++) {      /* far bank: a town reduced to lit windows */
            int x = (hs(i * 3) % W), y = 46 + hs(i * 5) % 8;
            R(x, y, 1, 1, hs(i) & 1 ? LGREY : GREY);
        }
        R(0, 54, W, 4, DGREY);
        Dth(0, 58, W, 10, DGREY, GREY, 2);                   /* water, catching the sky */
        R(0, 68, W, H - 68, K);
        for (i = 0; i < 9; i++) {                            /* the river's broken reflections */
            int x = (int)(hs(i * 7) % W), w = 3 + hs(i) % 7;
            R(x, 60 + hs(i * 2) % 7, w, 1, LGREY);
        }
        for (i = 0; i < W; i += 10) {                        /* the truss, receding to the right */
            int hgt = 18 - i / 14;
            Ln(i, 70, i + 10, 70 - hgt, K); Ln(i + 10, 70, i, 70 - hgt, K);
            R(i, 70 - hgt, 1, hgt, DGREY);
        }
        R(0, 69, W, 3, DGREY); R(0, 72, W, 2, K); R(0, 52, W, 1, GREY);
        Man(50, 70, 19, K, K, LGREY, s > 5.5f, 0);           /* a dark coat against the snow */
        R(45, 50, 11, 2, K); R(47, 47, 7, 3, K);
        { int ay = 6 + (int)(s * 5); if (ay > 34) ay = 34 + (int)(sinf((float)t * 2) * 2);
          Glow(84, ay + 10, 13, LGREY, K);
          Tri(78, ay + 4, 7, 7, WHITE); Tri(90, ay + 4, 7, 7, WHITE);
          Man(84, ay + 16, 14, WHITE, WHITE, WHITE, 2, 0); R(81, ay - 1, 6, 1, WHITE); }
        Snow(t, 34, WHITE); Snow(t * 0.5, 16, LGREY);
    } else if (shot == 1) {             /* running down the main street, shouting at the shops */
        Ramp(0, 40, night, 3);
        for (i = 0; i < 5; i++) {
            int x = i * 25 - 2, top = 40 - (i & 1) * 9, j;
            R(x, top, 22, 92 - top, i & 1 ? DGREY : GREY);
            Dth(x, top, 22, 6, i & 1 ? DGREY : GREY, K, 2);          /* eaves in shadow */
            Tri(x + 11, top - 9, 13, 9, WHITE);                      /* snow on the roof */
            for (j = 0; j < 2; j++) {
                R(x + 4 + j * 9, top + 10, 5, 6, LGREY);
                Dth(x + 3 + j * 9, top + 9, 7, 8, K, WHITE, 1);      /* the light spilling out */
                R(x + 4 + j * 9, top + 10, 5, 6, WHITE);
            }
            R(x + 8, 80, 6, 12, K);
        }
        R(0, 90, W, H - 90, LGREY); Dth(0, 90, W, 4, LGREY, WHITE, 2);
        for (i = 0; i < 5; i++) Dth(i * 25 + 2, 92, 16, 6, LGREY, GREY, 1);   /* light on the snow */
        Man((int)(s * 17) - 8, 101, 20, K, K, LGREY, 1, (float)t * 12);
        Snow(t, 20, WHITE);
        if (s > 2 && ((int)(s * 3) & 1)) Txc(6, "MERRY CHRISTMAS, EMPORIUM!", WHITE);
    } else if (shot == 2) {             /* home, everyone in, the bell on the tree */
        float sw = sinf((float)t * 8);
        R(0, 0, W, 86, GREY); Dth(0, 0, W, 20, GREY, LGREY, 1);      /* a wall, lit from the left */
        Dth(0, 60, W, 26, GREY, DGREY, 1);
        R(0, 86, W, H - 86, BROWN); Dth(0, 86, W, 4, BROWN, K, 2);
        R(87, 80, 4, 8, K);
        Tri(89, 22, 22, 22, DGREEN); Tri(89, 38, 26, 22, DGREEN); Tri(89, 54, 30, 26, DGREEN);
        Dth(70, 22, 38, 58, DGREEN, K, 1);                           /* the tree's shadowed side */
        Tri(89, 22, 22, 22, DGREEN); Tri(89, 38, 24, 20, DGREEN);
        for (i = 0; i < 14; i++) {
            int gx = 70 + hs(i) % 38, gy = 40 + hs(i + 40) % 36;
            Glow(gx, gy, 3, i & 1 ? YELLOW : WHITE, DGREEN);
        }
        Ci(89 + (int)(sw * 3), 34, 3, YELLOW); R(88 + (int)(sw * 4), 38, 2, 2, K);
        Man(30, 100, 30, DGREY, K, SKIN, 0, 0); Man(47, 100, 27, LGREY, LGREY, SKIN, 0, 0);
        Man(39, 101, 14, WHITE, GREY, SKIN, 1, 0);
        if (s > 1.5f) { int wy = 26 - (int)((s - 1.5f) * 4); Ln(84, wy - 2, 88, wy, WHITE); Ln(88, wy, 92, wy - 2, WHITE); }
        if (((int)(s * 2) & 1)) Tx(98, 26, "ATTA BOY, CLARENCE!", WHITE);
    } else if (shot == 3) {             /* the dance: the floor parts over the pool */
        int o = s < 2 ? 0 : (int)((s - 2) * 9), fall = s > 3.4f, fy = 68 + (int)((s - 3.4f) * 20);
        if (o > 30) o = 30;
        if (fy > 94) fy = 94;
        R(0, 0, W, H, DGREY); Dth(0, 0, W, 16, DGREY, GREY, 2);
        R(0, 68, W, H - 68, K);
        for (i = 0; i < 7; i++) { R(2 + i * 17, 3, 15, 1, LGREY); Tri(10 + i * 17, 4, 4, 6, i & 1 ? LGREY : GREY);
                                  Dth(4 + i * 17, 10, 12, 5, DGREY, LGREY, 1); }
        R(10, 22, 30, 18, K); R(12, 24, 26, 14, GREY); R(76, 24, 34, 20, K); R(78, 26, 30, 16, LGREY);
        for (i = 0; i < 5; i++) R(14 + i * 24, 42, 3, 26, GREY);
        R(0, 68, 60 - o, H - 68, BROWN); R(60 + o, 68, 60 - o, H - 68, BROWN);
        Dth(0, 68, 60 - o, 5, BROWN, LGREY, 1); Dth(60 + o, 68, 60 - o, 5, BROWN, LGREY, 1);
        R(0, 66, 60 - o, 2, LGREY); R(60 + o, 66, 60 - o, 2, LGREY);
        if (o > 6) { Dth(62 - o, 72, 2 * o - 4, H - 72, K, BLUE, 1);
                     for (i = 0; i < 5; i++) R(62 - o, 78 + i * 7, 2 * o - 4, 1, fall && i < 3 ? WHITE : DGREY); }
        Man(16, 68, 22, DGREY, K, SKIN, 2, (float)t * 4); Man(30, 68, 20, LGREY, LGREY, SKIN, 1, (float)t * 4 + 2);
        Man(104, 68, 21, DGREY, K, SKIN, 2, (float)t * 4 + 1); Man(92, 68, 19, LGREY, LGREY, SKIN, 1, (float)t * 4);
        if (fall) {
            Man(53, fy, 20, DGREY, K, SKIN, 1, 0); Man(68, fy - 4, 18, LGREY, LGREY, SKIN, 1, 0);
            if (fy >= 94) for (i = 0; i < 6; i++) R(50 + i * 4, 92 - hs(i) % 5, 2, 2, WHITE);
        }
    } else if (shot == 4) {             /* the run on the bank: a crowd at the counter */
        R(0, 0, W, H, GREY); Dth(0, 0, W, 24, GREY, LGREY, 1);
        R(0, 70, W, H - 70, DGREY); Dth(0, 70, W, 5, DGREY, K, 2);
        for (i = 0; i < 4; i++) { R(6 + i * 30, 10, 20, 44, DGREY); Dth(8 + i * 30, 12, 16, 40, DGREY, K, 1);
                                  R(10 + i * 30, 14, 12, 16, LGREY); }
        R(0, 54, W, 4, LGREY); R(0, 58, W, 12, GREY); Dth(0, 58, W, 12, GREY, DGREY, 1);
        Crowd(70, 9, 15, t);
        if (((int)(s * 2) & 1)) Txc(4, "THE MONEY'S NOT HERE", WHITE);
    } else if (shot == 5) {             /* the town he was never born into: hard light, hard shadow */
        R(0, 0, W, H, K);
        for (i = 0; i < 6; i++) {
            int x = i * 21, hgt = 30 + hs(i) % 26;
            R(x, H - 34 - hgt, 19, hgt, i & 1 ? DGREY : GREY);
            Dth(x, H - 34 - hgt, 19, hgt, i & 1 ? DGREY : GREY, K, 2);
            R(x + 2, H - 30 - hgt, 15, 8, i & 1 ? RED : ORANGE);
        }
        R(0, H - 34, W, 34, DGREY); Dth(0, H - 34, W, 6, DGREY, K, 2);
        for (i = 0; i < 5; i++) Glow(14 + i * 24, H - 30, 7, ORANGE, DGREY);
        Man(58, H - 10, 26, K, K, LGREY, 0, 0);
        Snow(t, 14, LGREY);
    } else if (shot == 6) {             /* the snowy bridge again, the angel gone */
        Ramp(0, 60, night, 4);
        R(0, 60, W, H - 60, K);
        for (i = 0; i < W; i += 10) { Ln(i, 70, i + 10, 56, K); Ln(i + 10, 70, i, 56, K); }
        R(0, 69, W, 3, DGREY);
        Man(58, 70, 19, K, K, LGREY, 1, 0);
        Glow(58, 44, 10, WHITE, K);
        Snow(t, 40, WHITE);
        if (((int)(s * 2) & 1)) Txc(92, "I WANT TO LIVE AGAIN", WHITE);
    } else if (shot == 7) {             /* the basket of money on the table */
        R(0, 0, W, H, DGREY); Dth(0, 0, W, 30, DGREY, GREY, 1);
        R(0, 72, W, H - 72, BROWN); Dth(0, 72, W, 4, BROWN, K, 2);
        Ov(60, 70, 34, 12, LGREY); Dth(28, 62, 64, 10, LGREY, GREY, 1);
        for (i = 0; i < 16; i++) R(32 + hs(i) % 56, 56 + hs(i + 3) % 12, 7, 4, WHITE);
        Glow(60, 40, 16, LGREY, DGREY);
        if (((int)(s * 2) & 1)) Txc(8, "NO MAN IS A FAILURE", WHITE);
    } else {                            /* the bell, and the last card */
        R(0, 0, W, H, K);
        Glow(60, 46, 26, LGREY, K);
        Ci(60, 44, 11, WHITE); R(49, 44, 22, 9, WHITE); Tri(60, 30, 4, 6, WHITE);
        R(58, 53, 4, 4, LGREY);
        if (((int)(s * 2) & 1)) Txc(86, "EVERY TIME A BELL RINGS", WHITE);
    }
}

/* ---- 1: the kid left at home ---- */
static void mov_home(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    int i;
    /* The house is the star of this one: brick with a dark side, and every window
       throwing a patch of yellow out onto the snow. */
    if (shot == 0) {                    /* two burglars creep up on the house */
        Ramp(0, 88, night, 4); Stars(16, LGREY);
        Dth(0, 82, W, 5, BLUE, LGREY, 2); Dth(0, 87, W, 5, LGREY, WHITE, 2); R(0, 92, W, H - 92, WHITE);
        R(34, 42, 62, 44, RED); Dth(34, 42, 18, 44, RED, K, 1);          /* the shaded gable end */
        Dth(34, 42, 62, 5, RED, K, 2);                                   /* under the eaves */
        Tri(65, 22, 38, 20, DGREY); Dth(47, 31, 36, 11, DGREY, K, 1);
        R(27, 40, 77, 3, WHITE); Tri(65, 23, 34, 7, WHITE);              /* snow along the ridge */
        for (i = 0; i < 4; i++) {                                        /* windows, and the light out of them */
            int wx = 40 + (i & 1) * 38, wy = 48 + (i >> 1) * 18;
            Dth(wx - 3, wy - 2, 16, 13, RED, YELLOW, 1);
            R(wx, wy, 10, 9, YELLOW); R(wx + 4, wy, 2, 9, ORANGE); R(wx, wy + 4, 10, 1, ORANGE);
        }
        R(60, 66, 10, 20, BROWN); Ci(65, 72, 2, GREEN);
        Glow(65, 62, 6, YELLOW, RED);                                    /* the porch lamp */
        Dth(55, 86, 21, 8, WHITE, YELLOW, 1);                            /* its pool on the snow */
        R(0, 76, 20, 10, LGREY); Dth(0, 76, 20, 4, LGREY, GREY, 2); R(14, 79, 5, 4, SKY);
        Ci(4, 87, 2, K); Ci(15, 87, 2, K);
        Man(14 + (int)(s * 3), 96, 20, K, K, SKIN, 0, (float)t * 5);
        Man(6 + (int)(s * 3), 98, 13, DGREY, K, SKIN, 0, (float)t * 5 + 2);
        Snow(t, 24, WHITE);
    } else if (shot == 1) {             /* hands on cheeks */
        int o = s > 1 ? 3 + ((int)(t * 10) & 1) : 1;
        R(0, 0, W, 88, SKY);
        for (i = 0; i < 7; i++) { R(0, 4 + i * 13, W, 1, WHITE); R(i * 18, 0, 1, 88, WHITE); }  /* tiles */
        R(22, 4, 76, 82, LGREY); Fr(22, 4, 76, 82, GREY);                /* the mirror */
        R(26, 8, 68, 74, WHITE); Dth(26, 8, 68, 12, WHITE, LGREY, 1);
        R(0, 88, W, H - 88, BLUE); Dth(0, 88, W, 4, BLUE, SKY, 2);
        R(48, 76, 24, 20, RED);
        Ci(60, 50, 17, SKIN); CiSh(60, 50, 17, 70, SKIN, BROWN, 1);      /* cheek in shadow */
        R(44, 30, 32, 9, YELLOW); R(46, 27, 26, 4, YELLOW); Dth(44, 36, 32, 3, YELLOW, ORANGE, 2);
        R(52, 44, 3, 4 + (s > 1), K); R(65, 44, 3, 4 + (s > 1), K);
        Ov(60, 59, o + 1, o + 3, K);                                     /* the mouth, wide open */
        Dth(60 - o, 56 - o, 2 * o + 2, 2, SKIN, BROWN, 1);
        Ov(44, 54, 7, 9, SKIN); Ov(76, 54, 7, 9, SKIN);                  /* both hands flat on the cheeks */
        for (i = 0; i < 4; i++) { R(39 + i * 3, 48 + (i & 1), 2, 10, SKIN); R(72 + i * 3, 48 + (i & 1), 2, 10, SKIN);
            R(40 + i * 3, 48 + (i & 1), 1, 10, BROWN); R(73 + i * 3, 48 + (i & 1), 1, 10, BROWN); }
        R(37, 62, 10, 20, RED); R(73, 62, 10, 20, RED); Dth(73, 62, 10, 20, RED, K, 1);
        if (s > 1 && ((int)(s * 4) & 1)) Txc(98, "AAAAH!", YELLOW);
    } else if (shot == 2) {             /* the paint can on the stairs */
        float a = s < 3.6f ? -0.9f : -0.9f + (s - 3.6f) * 3.2f;
        int cx, cy, bx, by, hit = s > 4.1f;
        if (a > 0.8f) a = 0.8f * cosf((s - 4.13f) * 2);
        R(0, 0, W, H, BROWN); Dth(0, 0, W, 30, BROWN, ORANGE, 1);        /* lamplight down the stairwell */
        Dth(0, 30, W, 18, BROWN, ORANGE, 2);
        for (i = 0; i < 8; i++) {                                        /* treads, each with its riser in shadow */
            R(i * 15, 42 + i * 8, 15, 4, i & 1 ? BROWN : DGREY);
            Dth(i * 15, 46 + i * 8, 15, H, i & 1 ? BROWN : DGREY, K, 1);
            R(i * 15, 42 + i * 8, 15, 1, i & 1 ? ORANGE : GREY);
        }
        Man(8, 42, 12, RED, BLUE, SKIN, 1, 0);
        cx = 52 + (int)(sinf(a) * 46); cy = (int)(cosf(a) * 46);
        Ln(52, 0, cx, cy, LGREY);
        Ci(cx, cy + 4, 5, LGREY); CiSh(cx, cy + 4, 5, cx + 1, LGREY, GREY, 2);
        R(cx - 5, cy + 2, 11, 2, RED);
        bx = hit ? 62 + (int)((s - 4.1f) * 14) : 112 - (int)(s * 12); if (bx > 112) bx = 112;
        by = 42 + (bx / 15) * 8;
        if (hit) {
            Glow(bx, by - 6, 11, YELLOW, BROWN);                             /* the bang */
            R(bx - 9, by - 4, 18, 4, K); R(bx + 9, by - 5, 5, 5, SKIN);
        } else Man(bx, by, 22, K, K, SKIN, 0, (float)t * 7);
        if (hit && s < 6) Txc(8, "THIRSTY FOR MORE?", WHITE);
    } else if (shot == 3) {             /* out of the front door on a sledge */
        int x = (int)(s * 16) - 10, y = 30 + (int)(s * 9);
        if (y > 86) y = 86;
        R(0, 0, W, 84, SKY); Dth(0, 60, W, 24, SKY, WHITE, 1);
        R(0, 84, W, H - 84, WHITE); Dth(0, 84, W, 4, WHITE, LGREY, 2);
        R(0, 0, 54, 86, RED); Dth(0, 0, 54, 6, RED, K, 2);
        for (i = 0; i < 6; i++) { int wx = 4 + (i % 3) * 17, wy = 8 + (i / 3) * 30;
            Dth(wx - 2, wy - 2, 15, 18, RED, YELLOW, 1); R(wx, wy, 11, 14, YELLOW); R(wx + 5, wy, 1, 14, ORANGE); }
        R(40, 44, 20, 42, BROWN); Dth(40, 44, 20, 42, BROWN, ORANGE, 2); /* the open door, light behind it */
        R(44, 48, 12, 30, DGREY); R(57, 62, 2, 2, YELLOW);
        for (i = 0; i < 5; i++) { R(58 + i * 13, 70 - i * 2, 13, 3, LGREY); R(58 + i * 13, 73 - i * 2, 3, 12, GREY);
            Dth(61 + i * 13, 73 - i * 2, 10, 11, WHITE, LGREY, 1); }
        R(70, 24, 46, 12, DGREEN); Dth(70, 30, 46, 6, DGREEN, K, 1);
        for (i = 0; i < 7; i++) Glow(74 + i * 6, 28, 4, i & 1 ? RED : YELLOW, DGREEN);
        R(x - 7, y, 16, 2, BROWN); Ln(x - 7, y + 2, x + 9, y + 2, DGREY);
        Man(x, y, 18, RED, BLUE, SKIN, 1, 0); R(x - 4, y - 24, 9, 3, YELLOW);
        for (i = 0; i < 8; i++) R(x - 9 - (int)(hs(i + (int)(s * 9)) % 20), y - (int)(hs(i * 3) % 7), 2, 2, WHITE);
        if (s > 2 && ((int)(s * 3) & 1)) Txc(8, "WHOOOA!", WHITE);
    } else if (shot == 4) {             /* an enormous sundae in front of the television */
        int sc = 4 + (int)(s * 1.2f), mouth = ((int)(t * 3) & 1);
        R(0, 0, W, 62, BROWN); Dth(0, 0, W, 20, BROWN, K, 1);
        R(0, 62, W, H - 62, RED); Dth(0, 62, W, 5, RED, K, 2);
        Glow(27, 29, 30, SKY, BROWN);                                    /* the set lighting the room */
        R(4, 10, 46, 38, DGREY); R(8, 14, 38, 30, SKY); Dth(8, 14, 38, 30, SKY, WHITE, 1);
        R(14, 20, 10, 10, WHITE); R(30, 26, 12, 12, YELLOW); R(20, 48, 14, 4, DGREY);
        R(62, 26, 44, 36, DGREY); R(66, 30, 36, 28, LGREY); Dth(66, 30, 36, 10, LGREY, WHITE, 1);
        Man(74, 92, 34, RED, BLUE, SKIN, 1, 0);
        Ci(74, 64, 7, SKIN); CiSh(74, 64, 7, 76, SKIN, BROWN, 1);
        R(71, 62, 2, 2, K); R(76, 62, 2, 2, K); R(72, 67, 5, 1 + mouth * 2, K);
        R(86, 70, 16, 24, SKY); TriD(94, 94, 8, 10, SKY); Dth(94, 70, 8, 24, SKY, BLUE, 1);
        for (i = 0; i < sc && i < 9; i++) {
            int bx = 94 - (i & 1) * 5 + (i & 2) * 3, by = 68 - i * 5, c = i % 3 == 0 ? WHITE : i % 3 == 1 ? BROWN : RED;
            Ci(bx, by, 5, c); CiSh(bx, by, 5, bx + 1, c, i % 3 == 0 ? LGREY : K, 1);
        }
        Ci(94, 68 - sc * 5, 2, RED);
        if (((int)(s * 2) & 1)) Txc(100, "YA FILTHY ANIMAL!", WHITE);
    } else if (shot == 5) {             /* the little cars on the floor, and up go the feet */
        int slip = s > 3, fy = slip ? 86 - (int)(sinf((s - 3) * 2.2f) * 26) : 86;
        if (fy > 96) fy = 96;
        R(0, 0, W, 70, NAVY); Dth(0, 40, W, 30, NAVY, BLUE, 1);
        R(0, 70, W, H - 70, BROWN); Dth(0, 70, W, 6, BROWN, K, 2);       /* skirting, in shadow */
        Dth(0, 86, W, 20, BROWN, ORANGE, 1);                             /* the floor catching the hall light */
        R(0, 10, W, 2, DGREY);
        for (i = 0; i < 4; i++) { R(6 + i * 32, 12, 20, 30, DGREY); R(9 + i * 32, 15, 14, 24, BLUE);
            Dth(9 + i * 32, 15, 14, 24, BLUE, SKY, 1); }
        for (i = 0; i < 9; i++) { int cx = 8 + i * 13, cy = 76 + (int)(hs(i) % 24), c = (int)(hs(i + 2) % 5) + RED;
            R(cx, cy, 8, 4, c); R(cx + 1, cy, 6, 1, YELLOW); Dth(cx, cy + 2, 8, 2, c, K, 1);
            Ci(cx + 1, cy + 4, 1, K); Ci(cx + 6, cy + 4, 1, K); }
        if (!slip) Man(60, 86, 30, K, K, SKIN, 0, (float)t * 8);
        else {
            R(48, fy - 6, 26, 8, K); R(44, fy - 8, 6, 5, SKIN);
            Ln(76, fy - 4, 86, fy - 16, K); Ln(80, fy - 4, 90, fy - 14, K);
            R(85, fy - 20, 6, 5, DGREY); R(89, fy - 18, 6, 5, DGREY);
            Glow(62, fy - 14, 13, YELLOW, NAVY);
            for (i = 0; i < 6; i++) R(40 + (int)(hs(i) % 50), fy - 24 + (int)(hs(i + 3) % 10), 2, 2, YELLOW);
            if (((int)(s * 3) & 1)) Txc(10, "YEOW!", YELLOW);
        }
    } else if (shot == 6) {             /* a toy spider lands where nobody wants one */
        int drop = s > 2.6f, sy = drop ? 20 + (int)((s - 2.6f) * 26) : 14;
        if (sy > 58) sy = 58;
        R(0, 0, W, 90, NAVY); Dth(0, 30, W, 60, NAVY, BLUE, 1);
        R(0, 90, W, H - 90, BROWN); Dth(0, 90, W, 4, BROWN, K, 2);
        R(0, 0, W, 10, DGREY);
        R(76, 24, 40, 66, DGREY); R(80, 28, 32, 30, NAVY); Dth(80, 28, 32, 30, NAVY, K, 1);
        Man(50, 100, 34, K, K, SKIN, drop && sy > 40 ? 1 : 0, 0);
        Ci(50, 70, 9, SKIN); CiSh(50, 70, 9, 52, SKIN, BROWN, 1);
        R(46, 66, 3, 3, K); R(53, 66, 3, 3, K);
        if (drop && sy > 48) { Ov(50, 72, 5, 4, K); R(44, 62, 13, 2, K); }
        Ln(50, 0, 50, sy - 6, LGREY);
        { int ex = 50; Ov(ex, sy, 6, 4, K); Dth(ex - 4, sy - 3, 6, 3, K, DGREY, 1);
          for (i = 0; i < 4; i++) { Ln(ex - 5, sy - 1, ex - 12, sy - 6 + i * 4, K); Ln(ex + 5, sy - 1, ex + 12, sy - 6 + i * 4, K); }
          R(ex - 3, sy - 2, 2, 2, RED); R(ex + 1, sy - 2, 2, 2, RED); }
        Man(96, 100, 22, RED, BLUE, SKIN, 1, 0);
        if (drop && sy >= 58 && ((int)(s * 3) & 1)) Txc(8, "AAAARGH!", WHITE);
    } else if (shot == 7) {             /* the old neighbour, at the back of the church */
        R(0, 0, W, 92, PURPLE); Dth(0, 0, W, 24, PURPLE, K, 1);          /* the vault, dark overhead */
        Dth(0, 56, W, 36, PURPLE, NAVY, 1);
        R(0, 92, W, H - 92, BROWN); Dth(0, 92, W, 4, BROWN, K, 2);
        for (i = 0; i < 3; i++) { int wx = 8 + i * 40;                   /* three lit windows */
            Glow(wx + 13, 28, 22, i & 1 ? RED : SKY, PURPLE);
            R(wx, 6, 26, 50, NAVY); Tri(wx + 13, 0, 13, 8, NAVY);
            R(wx + 4, 12, 7, 18, i & 1 ? RED : SKY); R(wx + 15, 12, 7, 18, i & 1 ? YELLOW : GREEN);
            R(wx + 4, 34, 18, 16, i & 1 ? GREEN : ORANGE);
            Dth(wx + 4, 44, 18, 6, i & 1 ? GREEN : ORANGE, K, 1);
            Fr(wx, 6, 26, 50, K); R(wx + 12, 6, 2, 50, K); }
        for (i = 0; i < 3; i++) { R(4, 62 + i * 14, W - 8, 5, BROWN); R(4, 62 + i * 14, W - 8, 1, ORANGE);
            R(4, 67 + i * 14, W - 8, 2, DGREY); }
        Man(24, 76, 22, DGREY, DGREY, SKIN, 0, 0); R(18, 56, 13, 4, LGREY);
        Man(44, 90, 20, RED, BLUE, SKIN, 0, 0);
        for (i = 0; i < 9; i++) { float u = fmodf((float)t * 0.5f + i * 0.11f, 1);
            R(70 + i * 5, 58 - (int)(u * 44), 2, 5, WHITE); R(72 + i * 5, 56 - (int)(u * 44), 3, 2, WHITE); }
        for (i = 0; i < 6; i++) { int lx = 84 + (i % 3) * 8, ly = 70 + (i / 3) * 10;
            R(lx, ly, 3, 7, YELLOW); Glow(lx + 1, ly - 2, 4, YELLOW, PURPLE); }
        if (((int)(s * 2) & 1)) Txc(100, "SINGING", WHITE);
    } else {                            /* the pair of them swinging from a rope outside */
        float a = sinf((float)t * 2.2f) * 0.6f;
        int rx = 60 + (int)(sinf(a) * 36), ry = 20 + (int)(cosf(a) * 36);
        Ramp(0, 92, night, 4); Stars(14, LGREY);
        R(0, 92, W, H - 92, WHITE); Dth(0, 92, W, 4, BLUE, WHITE, 2);
        R(0, 0, 30, 92, DGREY); Dth(24, 0, 6, 92, DGREY, K, 1);
        for (i = 0; i < 4; i++) { R(4, 10 + i * 22, 20, 14, SKY); Dth(4, 10 + i * 22, 20, 14, SKY, BLUE, 1); }
        R(90, 0, 30, 92, BROWN); Dth(90, 0, 5, 92, BROWN, K, 1);
        for (i = 0; i < 4; i++) R(96, 12 + i * 22, 18, 14, i == 1 ? YELLOW : DGREY);
        R(28, 18, 64, 2, LGREY);
        Ln(60, 20, rx, ry, LGREY);
        Man(rx, ry + 22, 18, K, K, SKIN, 1, 0); Man(rx + 2, ry + 36, 15, DGREY, K, SKIN, 1, 0);
        Ln(rx - 1, ry + 22, rx + 2, ry + 22, LGREY);
        Glow(104, 41, 16, YELLOW, BROWN);
        R(96, 34, 18, 14, YELLOW); Ci(104, 41, 4, SKIN);
        R(102, 39, 1, 1, K); R(106, 39, 1, 1, K); R(102, 43, 5, 1, K);
        Ln(96, 40, 90, 36, SKIN);
        Snow(t, 22, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "KEVIN!", WHITE);
    }
}

/* ---- 2: the spooky mystery cartoon ---- */
static void Dog(int x, int y, float ph)
{
    int sw = (int)(sinf(ph) * 3);
    Ln(x - 4, y - 4, x - 4 + sw, y, ORANGE); Ln(x + 4, y - 4, x + 4 - sw, y, ORANGE);
    R(x - 6, y - 9, 13, 5, ORANGE); R(x - 2, y - 9, 3, 2, K); R(x + 5, y - 14, 6, 6, ORANGE); R(x + 5, y - 15, 2, 3, K);
    R(x + 10, y - 11, 2, 2, K); R(x + 4, y - 9, 3, 1, SKY); Ln(x - 6, y - 8, x - 9, y - 12, ORANGE);
}
static void Ghost(int x, int y, double t)
{
    int i, b = (int)(sinf((float)t * 6) * 1.5f);
    y += b; Ci(x, y - 16, 6, WHITE); R(x - 6, y - 16, 13, 13, WHITE);
    for (i = 0; i < 3; i++) R(x - 6 + i * 5, y - 3, 3, 3, WHITE);
    R(x - 3, y - 18, 2, 3, K); R(x + 2, y - 18, 2, 3, K); Ln(x - 7, y - 12, x - 11, y - 18, WHITE); Ln(x + 7, y - 12, x + 11, y - 18, WHITE);
}
static void mov_spooky(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    static const unsigned char hall[] = {K, PURPLE, PURPLE, NAVY};
    int i;
    /* A cartoon, so the colours stay flat and bright - but the night behind them
       graduates, and anything that glows gets a skirt. */
    if (shot == 0) {                    /* the van on the night road */
        int bob = (int)(sinf((float)t * 9) * 1);
        Ramp(0, 82, night, 4); Stars(14, LGREY);
        Glow(96, 17, 15, YELLOW, NAVY); Ci(96, 17, 9, YELLOW); CiSh(96, 17, 9, 98, YELLOW, ORANGE, 1);
        Tri(18, 40, 40, 44, DGREEN); Dth(18, 44, 22, 40, DGREEN, K, 1);  /* the house on the hill */
        R(10, 22, 16, 22, K); Tri(18, 12, 10, 10, K);
        Glow(17, 30, 6, YELLOW, K); R(15, 28, 4, 5, YELLOW);
        R(0, 82, W, H - 82, DGREEN); Dth(0, 82, W, 5, DGREEN, K, 2);
        R(0, 90, W, 12, DGREY); Dth(0, 90, W, 3, DGREY, K, 2);
        for (i = 0; i < 6; i++) R((i * 24 - (int)(t * 50) % 24 + 24) % 144 - 12, 95, 10, 1, YELLOW);
        for (i = 0; i < 3; i++) {                                        /* bare trees going by */
            int x = (i * 55 - (int)(t * 30) % 165 + 330) % 165 - 20;
            R(x, 58, 2, 26, K); Ln(x, 64, x - 7, 54, K); Ln(x + 1, 62, x + 8, 50, K); Ln(x - 4, 59, x - 5, 51, K);
        }
        R(40, 70 + bob, 42, 10, SKY); Dth(40, 70 + bob, 42, 3, SKY, WHITE, 1);
        R(40, 80 + bob, 42, 7, GREEN); Dth(40, 84 + bob, 42, 3, GREEN, DGREEN, 2);
        R(70, 72 + bob, 9, 6, WHITE);
        Ci(54, 78 + bob, 3, ORANGE); R(53, 77 + bob, 2, 2, YELLOW);
        Ci(49, 89, 3, K); Ci(73, 89, 3, K); R(82, 82 + bob, 2, 2, YELLOW);
        Dth(84, 80 + bob, 30, 12, DGREEN, YELLOW, 1);                    /* the headlight throw */
        for (i = 0; i < 3; i++) Bird(30 + i * 28 + (int)(sinf((float)t + i) * 6), 30 + i * 7, t, K);
    } else if (shot == 1) {             /* the corridor chase, there and back again */
        int back = s > 4, x = back ? 130 - (int)((s - 4) * 38) : (int)(s * 38) - 20;
        Ramp(0, 86, hall, 4);
        R(0, 86, W, H - 86, BROWN); Dth(0, 86, W, 5, BROWN, K, 2);
        for (i = 0; i < 4; i++) {                                        /* doors, each with its own lamp */
            int dx = 8 + i * 28;
            Glow(dx + 13, 30, 13, YELLOW, PURPLE);
            R(dx, 36, 16, 50, BROWN); Dth(dx + 11, 36, 5, 50, BROWN, K, 1);
            R(dx + 2, 38, 12, 20, DGREY); Dth(dx + 2, 38, 12, 20, DGREY, K, 1);
            R(dx + 13, 62, 2, 2, YELLOW); Fr(dx, 36, 16, 50, K);
            Dth(dx + 1, 86, 14, 7, BROWN, YELLOW, 1);                    /* light under the door */
        }
        if (!back) { Ghost(x - 30, 98, t); Man(x, 98, 24, GREEN, BROWN, SKIN, 1, (float)t * 14); Dog(x + 16, 100, (float)t * 14); }
        else { Ghost(x - 26, 98, t); Dog(x + 10, 100, (float)t * 14); Man(x + 30, 98, 24, GREEN, BROWN, SKIN, 2, (float)t * 14); }
    } else if (shot == 2) {             /* the unmasking */
        int up = s > 3.5f ? (int)((s - 3.5f) * 30) : 0;
        Ramp(0, 86, hall, 4);
        R(0, 86, W, H - 86, BROWN); Dth(0, 86, W, 5, BROWN, K, 2);
        for (i = 0; i < 44; i++)                                         /* a spot widening down the wall */
            Dth(92 - 6 - i / 3, 42 + i, 13 + 2 * (i / 3), 1, PURPLE, LGREY, i > 30 ? 2 : 1);
        Man(14, 100, 22, BLUE, BLUE, SKIN, 0, 0); Man(25, 100, 20, PURPLE, PURPLE, SKIN, 0, 0);
        Man(36, 100, 18, ORANGE, RED, SKIN, s > 3.5f, 0);
        Man(47, 100, 22, GREEN, BROWN, SKIN, s > 3.5f, 0); Dog(60, 102, 0);
        if (up) { Man(92, 100, 30, GREY, DGREY, SKIN, 0, 0); R(89, 76, 6, 1, K);
                  Ci(92, 72, 6, SKIN); CiSh(92, 72, 6, 94, SKIN, BROWN, 1);
                  R(89, 70, 2, 2, K); R(94, 70, 2, 2, K); R(90, 75, 5, 1, K); }
        if (up < 60) Ghost(92, 98 - up, up ? 0 : t);
        if (s > 4.5f) Txc(8, "JINKIES!", YELLOW); else if (((int)(s * 2) & 1)) Txc(8, "YOU MEDDLING KIDS!", WHITE);
    } else if (shot == 3) {             /* a sandwich taller than the dog */
        int n = 3 + (int)(s), bite = s > 5;
        R(0, 0, W, 80, YELLOW); Dth(0, 0, W, 18, YELLOW, ORANGE, 1);     /* a kitchen, lit from above */
        R(0, 80, W, H - 80, BROWN); R(0, 78, W, 3, DGREY); Dth(0, 81, W, 5, BROWN, K, 2);
        for (i = 0; i < 3; i++) { R(6 + i * 40, 10, 30, 22, LGREY); Fr(6 + i * 40, 10, 30, 22, GREY);
            R(9 + i * 40, 13, 24, 16, GREY); Dth(9 + i * 40, 13, 24, 6, GREY, LGREY, 1);
            R(19 + i * 40, 30, 5, 2, DGREY); }
        for (i = 0; i < n && i < 10; i++) {                              /* the stack, each layer with a lip */
            int ly = 76 - i * 7, c = i % 4 == 0 ? BROWN : i % 4 == 1 ? GREEN : i % 4 == 2 ? RED : ORANGE;
            R(40 - (i & 1), ly, 34, 6, c); R(40 - (i & 1), ly, 34, 1, i & 1 ? YELLOW : WHITE);
            Dth(40 - (i & 1), ly + 4, 34, 2, c, K, 1);
        }
        R(38, 76 - n * 7 - 5, 38, 6, BROWN); R(38, 76 - n * 7 - 5, 38, 1, ORANGE);
        Dth(38, 76 - n * 7 - 1, 38, 2, BROWN, K, 1);
        if (bite) { Ci(76, 76 - n * 7, 10, YELLOW); Ci(70, 70, 7, YELLOW); }
        Dog(96, 92, (float)t * 4); Man(16, 96, 24, GREEN, BROWN, SKIN, 1, 0);
        if (bite && ((int)(s * 3) & 1)) Txc(8, "CHOMP!", BROWN);
    } else if (shot == 4) {             /* the trap: a crate, a stick and a long rope */
        int drop = s > 4.6f, cy = drop ? 60 + (int)((s - 4.6f) * 80) : 44, gx = 86 - (int)(s * 9);
        if (cy > 74) cy = 74;
        Ramp(0, 86, night, 4); Stars(12, LGREY);
        R(0, 86, W, H - 86, DGREEN); Dth(0, 86, W, 5, DGREEN, K, 2);
        for (i = 0; i < 4; i++) { R(4 + i * 34, 52, 5, 34, BROWN); Dth(7 + i * 34, 52, 2, 34, BROWN, K, 1);
            Ci(6 + i * 34, 48, 9, DGREEN); CiSh(6 + i * 34, 48, 9, 8 + i * 34, DGREEN, K, 1); }
        R(44, cy - 20, 30, 20, BROWN); Dth(44, cy - 20, 30, 6, BROWN, ORANGE, 1);
        Dth(44, cy - 8, 30, 8, BROWN, K, 1);
        Fr(44, cy - 20, 30, 20, DGREY); R(44, cy - 11, 30, 2, DGREY);
        if (!drop) { R(58, cy + 1, 2, 16, BROWN); Ln(60, cy + 2, 108, 76, LGREY); R(50, 80, 14, 6, YELLOW); }
        Ghost(gx, 86, t);
        if (drop) { Glow(58, cy + 2, 16, LGREY, NAVY);
            for (i = 0; i < 8; i++) R(40 + (int)(hs(i) % 40), cy + (int)(hs(i + 5) % 8), 2, 2, LGREY);
            if (((int)(s * 3) & 1)) Txc(16, "GOTCHA!", YELLOW); }
        Man(104, 86, 22, GREEN, BROWN, SKIN, drop ? 1 : 0, 0); Dog(94, 88, drop ? 0 : (float)t * 3);
    } else if (shot == 5) {             /* splitting up at the signpost */
        int go = s > 4;
        Ramp(0, 84, hall, 4);
        R(0, 84, W, H - 84, BROWN); Dth(0, 84, W, 5, BROWN, K, 2);
        for (i = 0; i < 3; i++) { int dx = 2 + i * 44;
            if (!go || i == 1) Dth(dx + 6, 24, 20, 10, PURPLE, LGREY, 1);
            R(dx, 30, 32, 54, DGREY); Dth(dx + 22, 30, 10, 54, DGREY, K, 1);
            R(dx + 4, 34, 24, 40, K);
            if (go && i != 1) { R(dx + 4, 34, 24, 40, NAVY); Dth(dx + 4, 34, 24, 40, NAVY, K, 1); }
            else Dth(dx + 4, 34, 24, 12, K, PURPLE, 1);
            Fr(dx, 30, 32, 54, K); }
        R(58, 30, 4, 54, BROWN); Dth(60, 30, 2, 54, BROWN, K, 1);
        R(40, 34, 22, 5, LGREY); R(60, 42, 22, 5, LGREY);
        Tri(44, 36, 2, 3, K); Tri(78, 44, 2, 3, K);
        if (!go) { Man(20, 100, 22, BLUE, BLUE, SKIN, 2, 0); Man(34, 100, 20, PURPLE, PURPLE, SKIN, 2, 0);
            Man(74, 100, 20, ORANGE, RED, SKIN, 1, 0); Man(88, 100, 22, GREEN, BROWN, SKIN, 0, 0); Dog(102, 102, 0); }
        else { Man(10, 100, 22, BLUE, BLUE, SKIN, 0, (float)t * 12); Man(22, 100, 20, PURPLE, PURPLE, SKIN, 0, (float)t * 12 + 1);
            Man(96, 100, 20, ORANGE, RED, SKIN, 1, (float)t * 12); Man(108, 100, 22, GREEN, BROWN, SKIN, 1, (float)t * 12 + 2);
            Dog(60, 102, (float)t * 10); }
        if (((int)(s * 2) & 1)) Txc(8, go ? "LET'S SPLIT UP, GANG!" : "WHICH WAY?", YELLOW);
    } else if (shot == 6) {             /* the bubbling laboratory */
        R(0, 0, W, 86, DGREEN); Dth(0, 0, W, 16, DGREEN, K, 1); Dth(0, 60, W, 26, DGREEN, K, 1);
        R(0, 86, W, H - 86, DGREY); Dth(0, 86, W, 4, DGREY, K, 2);
        for (i = 0; i < 4; i++) { R(4 + i * 31, 10, 24, 30, K); R(7 + i * 31, 13, 18, 24, GREEN);
            Dth(7 + i * 31, 13, 18, 24, GREEN, DGREEN, 1);
            for (shot = 0; shot < 3; shot++) R(9 + i * 31 + shot * 6, 16 + ((int)(t * 4) + shot) % 3 * 6, 4, 4, YELLOW);
            Fr(4 + i * 31, 10, 24, 30, DGREY); }
        shot = 6;
        R(0, 44, W, 5, DGREY); R(0, 44, W, 1, LGREY);
        for (i = 0; i < 5; i++) { int fx = 10 + i * 24, fh = 10 + (int)(hs(i) % 10), c = i & 1 ? PURPLE : GREEN;
            Glow(fx + 5, 86 - fh / 2, fh / 2 + 4, c, DGREEN);
            R(fx, 86 - fh, 11, fh, c); Dth(fx + 7, 86 - fh, 4, fh, c, K, 1); R(fx, 86 - fh, 11, 1, WHITE);
            R(fx + 4, 86 - fh - 8, 3, 8, LGREY);
            R(fx + (int)(hs(i + (int)(t * 6)) % 8), 86 - fh - 10, 2, 2, c); }
        Ghost(96, 86, t);
        Man(16, 102, 22, GREEN, BROWN, SKIN, 1, 0); Dog(32, 104, (float)t * 10);
        if (((int)(s * 2) & 1)) Txc(6, "BUBBLE BUBBLE", GREEN);
    } else if (shot == 7) {             /* out on the black water in a little boat */
        int x = 20 + (int)(sinf((float)t * 0.7f) * 10), up = s > 4;
        Ramp(0, 70, night, 4); Stars(18, LGREY);
        Glow(94, 18, 14, LGREY, NAVY); Ci(94, 18, 9, LGREY); CiSh(94, 18, 9, 96, LGREY, GREY, 1);
        for (i = 0; i < 5; i++) { R(2 + i * 27, 40, 5, 30, K); Ov(4 + i * 27, 38, 13, 6, K); }
        Sea(70, t, BLUE, SKY); Dth(0, 70, W, 8, BLUE, NAVY, 1);
        Dth(86, 72, 18, 30, BLUE, LGREY, 1);                             /* the moon on the water */
        R(x, 82, 34, 8, BROWN); Dth(x, 86, 34, 4, BROWN, K, 1); TriD(x + 17, 90, 15, 5, BROWN);
        Man(x + 8, 82, 16, GREEN, BROWN, SKIN, up ? 1 : 0, 0); Man(x + 22, 82, 14, ORANGE, RED, SKIN, up ? 1 : 0, 0);
        Ln(x + 4, 84, x - 6, 92, BROWN); Ln(x + 30, 84, x + 40, 92, BROWN);
        if (up) { int gx = x + 54; Glow(gx, 82, 14, DGREEN, BLUE);
            Ov(gx, 84, 8, 7, DGREEN); R(gx - 4, 76, 3, 3, YELLOW); R(gx + 2, 76, 3, 3, YELLOW);
            for (i = 0; i < 4; i++) Ln(gx - 6 + i * 4, 80, gx - 8 + i * 5, 72, DGREEN);
            for (i = 0; i < 8; i++) R(gx - 10 + (int)(hs(i) % 22), 86 + (int)(hs(i + 2) % 8), 2, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, up ? "PADDLE! PADDLE!" : "QUIET NOW", WHITE);
    } else {                            /* the suit of armour walks off by itself */
        int step = (int)(s * 6) % 2, ax = 30 + (int)(s * 4);
        R(0, 0, W, 84, DGREY); Dth(0, 0, W, 14, DGREY, K, 1); Dth(0, 60, W, 24, DGREY, K, 1);
        R(0, 84, W, H - 84, BROWN); Dth(0, 84, W, 5, BROWN, K, 2);
        for (i = 0; i < 5; i++) { R(2 + i * 24, 20, 18, 26, BROWN); Fr(2 + i * 24, 20, 18, 26, YELLOW);
            R(5 + i * 24, 23, 12, 20, i & 1 ? PURPLE : NAVY);
            Dth(5 + i * 24, 33, 12, 10, i & 1 ? PURPLE : NAVY, K, 1); }
        R(0, 46, W, 2, BROWN);
        R(ax - 6, 54, 13, 20, LGREY); Dth(ax + 1, 54, 6, 20, LGREY, GREY, 1);   /* polished, lit from the left */
        R(ax - 5, 44, 11, 11, LGREY); Dth(ax + 1, 44, 5, 11, LGREY, GREY, 1); R(ax - 3, 48, 7, 3, K);
        Tri(ax, 38, 5, 7, LGREY); R(ax - 8, 56, 3, 14 + step * 2, GREY); R(ax + 6, 56, 3, 14 - step * 2, GREY);
        R(ax - 5, 74, 4, 10 + step, GREY); R(ax + 2, 74, 4, 10 - step, GREY);
        Ln(ax + 10, 54, ax + 10, 76, LGREY); Tri(ax + 10, 46, 4, 9, LGREY);
        Man(96, 98, 24, GREEN, BROWN, SKIN, 1, (float)t * 14); Dog(80, 100, (float)t * 14);
        if (((int)(s * 3) & 1)) Txc(10, "ZOINKS!", WHITE);
    }
}

/* ---- 3: the great ship ---- */
/* Eighty columns of hull, each one a little stripe: black topsides, red below the
   waterline, a white row of boats, and a line of portholes that is the whole reason
   the ship reads at this size. */
static void Ship(int x, int y, float tilt)
{
    int c;
    for (c = 0; c < 80; c++) {
        int yo = y + (int)(tilt * (c - 40)), hh = c > 70 ? 80 - c : c < 4 ? 6 + c : 10;
        R(x + c, yo, 1, hh, K); if (hh > 8) R(x + c, yo + 8, 1, hh - 8, RED);
        if (hh > 4) R(x + c, yo + hh - 2, 1, 2, c & 1 ? K : RED);        /* the hull going into shadow */
        if (c >= 10 && c < 66) { R(x + c, yo - 5, 1, 5, WHITE); R(x + c, yo - 1, 1, 1, c & 1 ? WHITE : LGREY); }
        if ((c & 3) == 0 && c < 70) R(x + c, yo + 3, 1, 1, YELLOW);
        if (c >= 14 && c < 62 && (c - 14) % 14 < 5) {                    /* four funnels, lit on one side */
            R(x + c, yo - 15, 1, 10, (c - 14) % 14 < 2 ? ORANGE : BROWN); R(x + c, yo - 15, 1, 2, K);
        }
    }
}
static void mov_ship(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    static const unsigned char dusk[] = {PURPLE, RED, ORANGE, YELLOW};
    static const unsigned char dawn[] = {PURPLE, NAVY, RED, ORANGE, YELLOW};
    int i, k;
    if (shot == 0) {                    /* steaming along at night */
        int x = (int)(s * 3) + 4;
        Ramp(0, 76, night, 4); Stars(26, WHITE);
        for (i = 0; i < 4; i++) for (k = 0; k < 3; k++)
            Ci(x + 14 + i * 14 - k * 6 - (int)(fmodf((float)t * 6, 6)), 44 - k * 4, 2 + k, DGREY);
        Ship(x, 66, 0);
        Sea(76, t, BLUE, SKY); Dth(0, 76, W, 7, BLUE, NAVY, 1);
        for (i = 0; i < 14; i++) R(x + 8 + i * 4, 80 + (int)(hs(i) % 10), 2, 1, YELLOW);   /* portholes on the water */
    } else if (shot == 1) {             /* on the bow at sunset */
        Ramp(0, 80, dusk, 4);
        Glow(84, 80, 20, WHITE, YELLOW); Ci(84, 80, 13, WHITE);
        Sea(80, t, BLUE, ORANGE); Dth(74, 80, 22, 29, BLUE, ORANGE, 2);  /* the sun's path on the sea */
        for (i = 0; i < 46; i++) R(0, 109 - i, 78 - i / 2 + (i > 40 ? (i - 40) * 3 : 0), 1, K);
        Dth(0, 86, 60, 10, K, DGREY, 1);                                 /* the foredeck catching the light */
        Ln(0, 58, 74, 62, LGREY); for (i = 0; i < 74; i += 8) Ln(i, 58 + i / 18, i, 64 + i / 18, LGREY);
        Man(66, 64, 17, DGREY, K, SKIN, 2, 0); Man(71, 64, 15, RED, RED, SKIN, 2, 0);
        Ln(69, 50, 64 + (int)(sinf((float)t * 7) * 1), 53, ORANGE);
        Bird(96, 22, t, K); Bird(106, 30, t, K); Bird(88, 34, t, K);
    } else if (shot == 2) {             /* the iceberg */
        float tilt = s > 3 ? (s - 3) * 0.06f : 0;
        int x = s < 3 ? (int)(s * 8) - 30 : -6, y = 66 + (s > 3 ? (int)((s - 3) * 2.5f) : 0);
        Ramp(0, 76, night, 4); Stars(26, WHITE);
        Tri(98, 30, 22, 50, WHITE);                                      /* the berg, its far face in shadow */
        for (i = 0; i < 50; i++) Dth(98, 30 + i, i * 22 / 50 + 1, 1, WHITE, SKY, 2);
        Tri(104, 44, 12, 36, SKY); Tri(84, 56, 10, 24, LGREY);
        Dth(84, 70, 10, 10, LGREY, GREY, 1);
        Ship(x, y, tilt);
        Sea(76, t, BLUE, SKY); Dth(88, 76, 26, 10, BLUE, LGREY, 1);
        if (s > 3.5f) { int bx = 20 + (int)((s - 3.5f) * 3), bb = (int)(sinf((float)t * 3) * 1.5f);
            R(bx, 82 + bb, 16, 4, BROWN); Man(bx + 5, 82 + bb, 8, RED, RED, SKIN, 1, 0);
            Man(bx + 11, 82 + bb, 8, DGREY, DGREY, SKIN, 0, 0); }
        if (s > 5 && ((int)(s * 3) & 1)) Txc(96, "ICEBERG, RIGHT AHEAD!", WHITE);
    } else if (shot == 3) {             /* the little band plays on, deck or no deck */
        float tl = s * 0.016f;
        int o = (int)(s * 2.4f);
        Ramp(0, 70, night, 4); Stars(22, WHITE);
        for (i = 0; i < W; i++) {                                        /* the deck, tipping, planked */
            int dy = 72 + (int)(tl * (i - 60));
            R(i, dy, 1, H, BROWN); R(i, dy, 1, 1, i % 7 ? BROWN : K); R(i, dy + 12, 1, H, K);
        }
        for (i = 0; i < 7; i++) R(i * 18, 66 + (int)(tl * (i * 18 - 60)), 2, 7, LGREY);
        for (i = 0; i < 4; i++) {
            int mx = 26 + i * 20, my = 72 + (int)(tl * (mx - 60)) - o / 3;
            R(mx, my - 36, 1, 8, DGREY);                                 /* a deck lamp over each player */
            Glow(mx, my - 38, 5, YELLOW, NAVY);
            Dth(mx - 7, my - 22, 15, 22, K, DGREY, 1);                   /* its light down on the player */
            Man(mx, my, 20, i & 1 ? K : DGREY, K, SKIN, 2, 0);
            if (i == 0) { Ln(mx + 5, my - 16, mx + 12, my - 22, BROWN); R(mx + 11, my - 24, 4, 4, YELLOW); }
            else if (i == 1) { R(mx + 4, my - 20, 3, 12, BROWN); Ln(mx + 2, my - 22, mx + 9, my - 10, LGREY); }
            else if (i == 2) { Ln(mx + 4, my - 18, mx + 14, my - 18, YELLOW); R(mx + 13, my - 20, 4, 4, YELLOW); }
            else { R(mx - 6, my - 18, 12, 10, BROWN); R(mx - 5, my - 17, 10, 8, WHITE); }
        }
        for (i = 0; i < 6; i++) { float u = fmodf((float)t * 0.9f + i * 0.17f, 1);
            R(20 + i * 16, 40 - (int)(u * 26), 2, 3, WHITE); R(22 + i * 16, 38 - (int)(u * 26), 2, 2, WHITE); }
        Sea(96, t, BLUE, SKY);
        if (((int)(s * 2) & 1)) Txc(8, "IT HAS BEEN A PRIVILEGE", WHITE);
    } else if (shot == 4) {             /* the grand staircase, and the water coming up it */
        int wl = 100 - (int)(s * 9);
        R(0, 0, W, H, BROWN); Dth(0, 16, W, 22, BROWN, ORANGE, 1);       /* panelling, warm under the dome */
        Dth(0, 70, W, 40, BROWN, K, 1);
        R(0, 0, W, 16, DGREY); Dth(0, 10, W, 6, DGREY, K, 2);
        for (i = 0; i < 5; i++) { Glow(13 + i * 24, 20, 9, YELLOW, BROWN);
            R(10 + i * 24, 16, 6, 60, YELLOW); Dth(14 + i * 24, 16, 2, 60, YELLOW, BROWN, 1);
            R(8 + i * 24, 12, 10, 5, LGREY); }
        for (i = 0; i < 9; i++) { R(30 - i * 2, 60 + i * 5, 60 + i * 4, 5, LGREY);
            R(30 - i * 2, 60 + i * 5, 60 + i * 4, 1, WHITE); Dth(30 - i * 2, 63 + i * 5, 60 + i * 4, 2, LGREY, GREY, 1); }
        R(44, 20, 32, 30, DGREY); R(47, 23, 26, 24, NAVY); Dth(47, 23, 26, 24, NAVY, K, 1);
        Glow(60, 34, 9, YELLOW, NAVY); Ci(60, 34, 6, YELLOW);
        for (i = 0; i < 3; i++) Man(26 + i * 28, wl - 2 - i * 2, 20, i == 1 ? RED : DGREY, K, SKIN, 1, 0);
        R(0, wl, W, H - wl, BLUE); Dth(0, wl, W, 4, BLUE, SKY, 2);
        for (i = 0; i < W; i += 3) R(i, wl + (int)(sinf(i * 0.4f + (float)t * 4) * 1.5f), 3, 2, SKY);
        for (i = 0; i < 7; i++) R((int)(hs(i) % 110), wl + 4 + (int)(hs(i + 4) % 14), 3, 2, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "UP! UP!", WHITE);
    } else if (shot == 5) {             /* a lifeboat going down past the hull */
        int by = 20 + (int)(s * 9);
        Ramp(0, 96, night, 4); Stars(16, WHITE);
        R(0, 0, 56, H, K); R(52, 0, 4, H, DGREY); Dth(48, 0, 4, H, K, DGREY, 1);  /* the hull's turn */
        for (i = 0; i < 9; i++) { int px = 16 + (i & 1) * 20, py = 6 + i * 11;
            Dth(px - 3, py - 2, 15, 11, K, YELLOW, 1); R(px, py, 9, 7, YELLOW); }
        Ln(56, 10, 86, 10, DGREY); R(84, 8, 4, 5, DGREY);
        Ln(78, 12, 78, by, LGREY); Ln(94, 12, 94, by, LGREY);
        R(72, by, 28, 9, BROWN); Dth(72, by + 6, 28, 3, BROWN, K, 1);
        TriD(86, by + 9, 13, 6, BROWN); R(72, by, 28, 2, LGREY);
        for (i = 0; i < 4; i++) Man(77 + i * 6, by + 2, 11, i & 1 ? RED : DGREY, K, SKIN, i == 3 ? 1 : 0, 0);
        Sea(96, t, BLUE, SKY);
        Snow(t, 12, WHITE);
        if (s > 4 && ((int)(s * 2) & 1)) Txc(100, "WOMEN AND CHILDREN FIRST", WHITE);
    } else if (shot == 6) {             /* down a corridor with the water coming after them */
        int wl = 100 - (int)(s * 7), x = 90 - (int)(s * 9);
        R(0, 0, W, H, BROWN); Dth(0, 18, W, 18, BROWN, ORANGE, 1); Dth(0, 72, W, 38, BROWN, K, 1);
        for (i = 0; i < 5; i++) { R(4 + i * 24, 20, 15, 46, DGREY); Dth(15 + i * 24, 20, 4, 46, DGREY, K, 1);
            R(6 + i * 24, 23, 11, 20, K); R(16 + i * 24, 46, 2, 2, YELLOW); Fr(4 + i * 24, 20, 15, 46, K); }
        R(0, 14, W, 4, DGREY);
        for (i = 0; i < 6; i++) { Glow(10 + i * 20, 12, 7, YELLOW, BROWN); Ci(10 + i * 20, 12, 3, YELLOW); }
        R(0, 66, W, 6, DGREY); R(0, 66, W, 1, LGREY);
        Man(x, 92, 26, RED, DGREY, SKIN, 1, (float)t * 14); Man(x + 14, 92, 24, LGREY, LGREY, SKIN, 1, (float)t * 14 + 2);
        R(0, wl, W, H - wl, BLUE); Dth(0, wl, W, 4, BLUE, SKY, 2);
        for (i = 0; i < W; i += 3) R(i, wl + (int)(sinf(i * 0.5f + (float)t * 6) * 2), 3, 3, SKY);
        for (i = 0; i < 9; i++) R((int)(hs(i) % 110), wl + 3 + (int)(hs(i + 3) % 10), 3, 2, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "THIS WAY!", WHITE);
    } else if (shot == 7) {             /* morning, and a boat comes looking */
        int x = -30 + (int)(s * 11);
        Ramp(0, 64, dawn, 5);
        Glow(94, 60, 18, WHITE, YELLOW); Ci(94, 60, 12, WHITE);
        Sea(64, t, BLUE, ORANGE); Dth(84, 64, 22, 45, BLUE, ORANGE, 1);
        for (i = 0; i < 6; i++) { int fx = 10 + i * 20, fy = 72 + (i & 1) * 8; R(fx, fy, 9, 3, WHITE); }
        R(x, 74, 30, 8, DGREY); Dth(x, 79, 30, 3, DGREY, K, 1);
        TriD(x + 15, 82, 13, 5, DGREY); R(x + 6, 66, 4, 9, DGREY);
        for (i = 0; i < 3; i++) Man(x + 8 + i * 8, 74, 12, i == 1 ? RED : K, K, SKIN, 2, 0);
        { int rx = 86; R(rx - 7, 86, 15, 4, WHITE); Ci(rx, 88, 6, WHITE); Ci(rx, 88, 3, BLUE);
          Man(rx + 12, 90, 12, RED, RED, SKIN, 1, 0); }
        for (i = 0; i < 4; i++) Bird(20 + i * 24, 20 + (i & 1) * 8, t, K);
        if (((int)(s * 2) & 1)) Txc(6, "I'LL NEVER LET GO", WHITE);
    } else {                            /* leaving the dock, streamers and waving */
        int x = (int)(s * 5);
        R(0, 0, W, 56, SKY); Dth(0, 40, W, 16, SKY, WHITE, 1);
        R(0, 56, W, 24, LGREY);
        for (i = 0; i < 6; i++) { R(2 + i * 21, 30 + (i & 1) * 8, 17, 26, GREY);
            Dth(14 + i * 21, 30 + (i & 1) * 8, 5, 26, GREY, DGREY, 1);
            R(5 + i * 21, 34 + (i & 1) * 8, 4, 5, NAVY); }
        Ship(x + 10, 60, 0); Sea(74, t, BLUE, WHITE);
        R(0, 80, W, H - 80, DGREY); R(0, 80, W, 2, BROWN); Dth(0, 82, W, 6, DGREY, K, 1);
        Crowd(96, 6, 16, t);
        for (i = 0; i < 10; i++) { int sx = 20 + i * 9, sy = 60 + (int)(sinf(sx * 0.4f + (float)t * 2) * 3);
            Ln(sx, sy, sx - 3, 80, (int)(hs(i) % 5) + RED); }
        for (i = 0; i < 14; i++) R((int)(hs(i * 7) % 120), 10 + (int)(hs(i + 2) % 40), 2, 2, (int)(hs(i) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(6, "A NIGHT TO REMEMBER", WHITE);
    }
}

/* ---- 4: the toys that come alive ---- */
/* ---- 5: the green clay fellow ---- */
/* Plasticine on a lit tabletop: every lump gets a brighter top and a dark underside,
   which is the whole trick for making flat colour look like a thumbed-up shape. */
static void Clay(int x, int y, int hh, float ph)
{
    int sw = (int)(sinf(ph) * 2), w = 7 + (22 - hh) / 2;
    if (hh > 12) { R(x - 4 + sw, y - 6, 4, 6, GREEN); R(x + 1 - sw, y - 6, 4, 6, GREEN);
        R(x - 6 + sw, y - 2, 5, 2, GREEN); R(x + 1 - sw, y - 2, 6, 2, GREEN); }
    R(x - w / 2, y - hh, w, hh - 5, GREEN);
    Dth(x - w / 2, y - hh, w, 3, GREEN, YELLOW, 1);                      /* the light off the top */
    Dth(x + w / 2 - 2, y - hh, 2, hh - 5, GREEN, DGREEN, 1);             /* and the shaded flank */
    if (hh > 12) { R(x - 3, y - hh - 4, 3, 4, GREEN); R(x - 3, y - hh - 6, 2, 2, GREEN);
        Ln(x - w / 2 - 1, y - hh + 7, x - w / 2 - 4, y - hh + 12, GREEN);
        Ln(x + w / 2 + 1, y - hh + 7, x + w / 2 + 4, y - hh + 12, GREEN); }
    R(x - 2, y - hh + 2, 2, 2, WHITE); R(x + 1, y - hh + 2, 2, 2, WHITE); R(x - 1, y - hh + 6, 3, 1, RED);
}
static void Pony(int x, int y, float ph)
{
    int sw = (int)(sinf(ph) * 2);
    Ln(x - 6, y - 6, x - 6 + sw, y, ORANGE); Ln(x + 5, y - 6, x + 5 - sw, y, ORANGE);
    Ln(x - 3, y - 6, x - 3 - sw, y, ORANGE); Ln(x + 2, y - 6, x + 2 + sw, y, ORANGE);
    R(x - 8, y - 12, 16, 6, ORANGE); Dth(x - 8, y - 12, 16, 2, ORANGE, YELLOW, 1);
    Dth(x - 8, y - 8, 16, 2, ORANGE, RED, 1);
    R(x + 6, y - 19, 4, 8, ORANGE); R(x + 7, y - 21, 8, 5, ORANGE);
    R(x + 5, y - 20, 2, 9, K); R(x + 12, y - 20, 1, 1, K);
    Ln(x - 8, y - 11, x - 12, y - 6, K);
}
/* The set: a blue cyclorama, a grey table, and a row of toy blocks at the back. */
static void ClaySet(int flr, int bly, int bh)
{
    static const unsigned char cyc[] = {NAVY, BLUE, BLUE, SKY};
    int i;
    Ramp(0, flr, cyc, 4);
    R(0, flr, W, H - flr, LGREY); Dth(0, flr, W, 5, LGREY, GREY, 2);     /* the sweep into the floor */
    R(0, flr + 14, W, H, WHITE); Dth(0, flr + 11, W, 3, LGREY, WHITE, 2);
    for (i = 0; i < 4; i++) {
        int x = 6 + i * 31, c = i == 0 ? RED : i == 1 ? YELLOW : i == 2 ? PURPLE : ORANGE;
        int y = bly - (i & 1) * 6, h = flr + 4 - y;
        (void)bh;
        R(x, y, 14, h, c); R(x, y, 14, 2, WHITE);                        /* the lit top edge */
        Dth(x + 10, y, 4, h, c, K, 1);                                   /* the side in shadow */
        Dth(x, y + h - 2, 14, 2, c, K, 2);
    }
}
static void mov_clay(int shot, float s, double t)
{
    int i;
    ClaySet(80, 66, 14);
    if (shot == 0) {                    /* out for a walk with the pony */
        int x = (int)(s * 17) - 14;
        Clay(x, 100, 22, (float)t * 8); Pony(x + 22, 100, (float)t * 8);
    } else if (shot == 1) {             /* squash into a ball, roll about, pop back */
        float k = s < 1.5f ? 1 - s / 1.5f : s > 6.5f ? (s - 6.5f) / 1.5f : 0;
        if (k > 0) Clay(40, 100, 8 + (int)(k * 14), 0);
        else { int x = 40 + (int)(sinf((s - 1.5f) / 5 * 3.1416f) * 60), a = x / 3;
            Ci(x, 94, 6, GREEN); CiSh(x, 94, 6, x + 1, GREEN, DGREEN, 1);
            Dth(x - 3, 88, 5, 2, GREEN, YELLOW, 1);
            R(x + (int)(cosf(a * 0.5f) * 4) - 1, 94 + (int)(sinf(a * 0.5f) * 4) - 1, 2, 2, WHITE); }
        Pony(98, 100, 0);
    } else if (shot == 2) {             /* into the storybook */
        int x = 12 + (int)(s * 11), in = x > 78;
        R(76, 44, 40, 56, RED); Dth(108, 44, 8, 56, RED, K, 1);
        R(79, 47, 34, 50, WHITE); Dth(79, 47, 34, 6, WHITE, LGREY, 1);
        for (i = 0; i < 6; i++) R(83, 54 + i * 6, 26, 1, LGREY);
        R(95, 47, 2, 50, LGREY);                                         /* the gutter between the pages */
        if (!in) Clay(x, 100, 22, (float)t * 8);
        else { Glow(96, 72, 10 + (int)((s - 6) * 6), YELLOW, WHITE);
            for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t * 3;
                R(96 + (int)(cosf(a) * (4 + (s - 6) * 9)), 72 + (int)(sinf(a) * (4 + (s - 6) * 9)), 2, 2, YELLOW); }
            Txc(8, "POP!", YELLOW); }
        Pony(30, 100, in ? (float)t * 10 : 0);
    } else if (shot == 3) {             /* straight through the wall, leaving his own shape in it */
        int x = 12 + (int)(s * 11), thru = x > 62;
        ClaySet(80, 66, 14);
        for (i = 0; i < 24; i++) { int bx = 56 + (i % 4) * 16 - (i / 4 & 1) * 8, by = 24 + (i / 4) * 13;
            R(bx, by, 15, 12, RED); R(bx, by, 15, 1, ORANGE); Dth(bx + 11, by, 4, 12, RED, K, 1); }
        R(54, 20, W - 54, 4, DGREY);
        if (thru) { R(70, 72, 10, 28, BLUE); R(68, 60, 14, 14, BLUE); R(72, 52, 6, 8, BLUE);
            Dth(68, 52, 4, 48, BLUE, K, 2);                              /* the hole's ragged inner edge */
            for (i = 0; i < 7; i++) R(60 + (int)(hs(i) % 34), 60 + (int)(hs(i + 4) % 40), 3, 2, RED); }
        Clay(thru ? 92 : x, 100, 22, (float)t * 8);
        if (thru && ((int)(s * 3) & 1)) Txc(8, "CRUNCH!", RED);
    } else if (shot == 4) {             /* he blows a trumpet and out comes a flower */
        int blow = s > 2.5f, g = blow ? (int)((s - 2.5f) * 6) : 0;
        ClaySet(80, 60, 20);
        Clay(34, 100, 22, blow ? 0 : (float)t * 4);
        Ln(42, 86, 58, 82, YELLOW); Ln(42, 87, 58, 83, YELLOW);
        R(58, 78, 4, 10, YELLOW); Dth(60, 78, 2, 10, YELLOW, ORANGE, 1);
        if (g > 1) { R(66, 88 - g, 2, g, DGREEN);
            for (i = 0; i < 6; i++) { float a = i * 1.047f; int c = i & 1 ? RED : PURPLE;
                Ci(67 + (int)(cosf(a) * 5), 88 - g + (int)(sinf(a) * 5), 2, c); }
            Glow(67, 88 - g, 4, YELLOW, RED); }
        if (blow && ((int)(s * 4) & 1)) Txc(8, "PARP!", YELLOW);
    } else if (shot == 5) {             /* a flying machine made out of himself */
        int y = 70 - (int)(s * 5), fl = (int)(t * 10) & 1;
        ClaySet(86, 70, 16);
        for (i = 0; i < 5; i++) { Ov(10 + i * 26, 20 + (i & 1) * 14, 9, 4, WHITE);
            Ov(16 + i * 26, 19 + (i & 1) * 14, 6, 4, WHITE);
            Dth(3 + i * 26, 22 + (i & 1) * 14, 20, 2, WHITE, SKY, 1); }
        if (y < 20) y = 20;
        R(44, y, 26, 9, GREEN); Dth(44, y, 26, 2, GREEN, YELLOW, 1); Dth(44, y + 7, 26, 2, GREEN, DGREEN, 1);
        Tri(70, y - 2, 4, 9, GREEN);
        R(34, y + 2, 12, 4, GREEN); R(50, y - 8, 20, 3, GREEN);
        Ln(42, y - 2 - fl * 3, 42, y + 11 + fl * 3, LGREY); Ln(41, y - 2 - fl * 3, 41, y + 11 + fl * 3, LGREY);
        R(54, y - 5, 4, 5, GREEN); R(55, y - 6, 2, 2, WHITE);
        Pony(84, 100, 0);
        if (((int)(s * 2) & 1)) Txc(6, "UP THERE!", GREEN);
    } else if (shot == 6) {             /* a cake that does not last long */
        int bite = (int)(s / 1.6f);
        ClaySet(80, 66, 14);
        R(10, 58, 100, 22, LGREY); Dth(10, 74, 100, 6, LGREY, GREY, 1);
        R(8, 54, 104, 5, WHITE); Dth(8, 57, 104, 2, WHITE, LGREY, 1);
        { int cw = 50 - bite * 10; if (cw < 8) cw = 8;
          R(32, 36, cw, 18, BROWN); Dth(32 + cw - 4, 36, 4, 18, BROWN, K, 1);
          R(32, 32, cw, 5, WHITE); Dth(32, 35, cw, 2, WHITE, LGREY, 1);
          R(32, 44, cw, 3, RED);
          for (i = 0; i < 4 && i * 12 < cw; i++) { R(36 + i * 12, 24, 3, 9, YELLOW);
            if ((int)(t * 6) & 1) { Glow(37 + i * 12, 20, 5, ORANGE, BLUE); Tri(37 + i * 12, 18, 2, 5, YELLOW); } } }
        Clay(18, 100, 24, 0);
        for (i = 0; i < 5; i++) R(84 + (int)(hs(i) % 24), 40 + (int)(hs(i + 2) % 14), 3, 2, BROWN);
        if (bite > 2 && ((int)(s * 3) & 1)) Txc(6, "ALL GONE", GREEN);
    } else {                            /* the pony flattens him; he pops back up */
        float k = s < 2 ? 0 : s < 5 ? 1 : (5.6f - s) / 0.6f;
        int flat = k > 0 && k <= 1;
        if (k < 0) k = 0;
        ClaySet(80, 62, 18);
        Pony(70, 100, s < 2 ? (float)t * 6 : 0);
        if (s > 1.4f && s < 2.2f) { Ln(58, 92, 46, 88, ORANGE); Glow(48, 90, 11, YELLOW, LGREY);
            for (i = 0; i < 6; i++) R(40 + (int)(hs(i) % 16), 84 + (int)(hs(i + 2) % 12), 2, 2, YELLOW); }
        if (!flat) Clay(26, 100, 22 - (int)(k * 14), (float)t * 5);
        else { R(10, 96, 34, 4, GREEN); Dth(10, 96, 34, 1, GREEN, YELLOW, 1); R(14, 94, 10, 2, GREEN);
            R(16, 92, 2, 2, WHITE); R(20, 92, 2, 2, WHITE);
            if (((int)(s * 3) & 1)) Txc(8, "OOF!", GREEN); }
    }
}

/* ---- 6: the robot who came alive ---- */
/* He is made of metal, so every plate gets a bright edge and a dark underside, and
   his eyes throw a little light of their own. */
static void Robot(int x, int y, int brow, int arms, int lit)
{
    R(x - 10, y - 6, 20, 6, DGREY); R(x - 10, y - 6, 20, 1, GREY);       /* the tracks */
    Ci(x - 7, y - 3, 2, K); Ci(x, y - 3, 2, K); Ci(x + 7, y - 3, 2, K);
    R(x - 3, y - 19, 7, 13, LGREY); Dth(x + 2, y - 19, 2, 13, LGREY, GREY, 1);
    R(x - 1, y - 15, 3, 3, RED); R(x - 1, y - 26, 2, 7, GREY);
    R(x - 8, y - 33, 7, 7, LGREY); R(x + 1, y - 33, 7, 7, LGREY);        /* the two eye barrels */
    Dth(x - 3, y - 33, 2, 7, LGREY, GREY, 1); Dth(x + 6, y - 33, 2, 7, LGREY, GREY, 1);
    if (lit) { Glow(x - 5, y - 30, 4, YELLOW, LGREY); Glow(x + 4, y - 30, 4, YELLOW, LGREY); }
    R(x - 6, y - 31, 3, 3, lit ? YELLOW : K); R(x + 3, y - 31, 3, 3, lit ? YELLOW : K);
    Ln(x - 9, y - 35 - brow, x - 2, y - 35 + brow, GREY); Ln(x + 1, y - 35 + brow, x + 8, y - 35 - brow, GREY);
    if (arms) { Ln(x - 4, y - 17, x - 12, y - 28, GREY); Ln(x + 4, y - 17, x + 12, y - 28, GREY);
                R(x - 14, y - 30, 3, 3, GREY); R(x + 12, y - 30, 3, 3, GREY); }
    else { Ln(x - 4, y - 17, x - 11, y - 10, GREY); Ln(x + 4, y - 17, x + 11, y - 10, GREY);
           R(x + 11, y - 11, 3, 3, GREY); R(x - 13, y - 11, 3, 3, GREY); }
}
static void mov_robot(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    int i;
    if (shot == 0) {                    /* the storm - left exactly as it was */
        int zap = s > 3 && s < 3.7f, fl = zap && ((int)(t * 20) & 1);
        R(0, 0, W, H, fl ? WHITE : DGREY); R(0, 88, W, H - 88, K);
        R(4, 40, 40, 48, GREY); for (i = 0; i < 6; i++) R(9 + (i % 3) * 11, 46 + (i / 3) * 14, 6, 8, fl ? K : YELLOW);
        R(96, 30, 3, 58, K); Ln(97, 30, 76, 46, K);
        for (i = 0; i < 30; i++) { int x = (int)(hs(i) % 130 - t * 60 + 60000) % 130, y = (int)(hs(i + 50) % 109 + t * 160) % 109; Ln(x, y, x - 1, y + 3, SKY); }
        if (zap) { Ln(80, 0, 70, 18, YELLOW); Ln(70, 18, 80, 30, YELLOW); Ln(80, 30, 68, 54, YELLOW); Ln(81, 0, 71, 18, WHITE); }
        Robot(68 + (s > 5 ? (int)((s - 5) * 5) : 0), 98, s > 3.7f ? 2 : -1, s > 4.4f, s > 3);
    } else if (shot == 1) {             /* reading everything in sight */
        R(0, 0, W, 86, BROWN); Dth(0, 0, W, 12, BROWN, K, 1);
        R(0, 86, W, H - 86, DGREY); Dth(0, 86, W, 4, DGREY, K, 2);
        for (i = 0; i < 44; i++) {                                       /* shelves of books, each spine lit */
            int bx = 4 + (i % 22) * 5, by = 10 + (i / 22) * 22, c = hs(i) % 6 + RED;
            R(bx, by, 4, 18, c); R(bx, by, 1, 18, i & 1 ? WHITE : YELLOW); Dth(bx + 3, by, 1, 18, c, K, 2);
        }
        R(0, 29, W, 3, K); R(0, 51, W, 3, K); R(0, 29, W, 1, BROWN); R(0, 51, W, 1, BROWN);
        for (i = 0; i < 5; i++) R(84, 82 - i * 4, 18, 4, hs(i + 9) % 6 + RED);
        Robot(52, 98, 1, 0, 1);
        R(40, 78, 24, 12, RED); R(42, 80, 20, 8, WHITE); Dth(42, 84, 20, 4, WHITE, LGREY, 1);
        Ln(52, 80, 52, 88, GREY);
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 1.6f + i * 0.25f, 1);
            R(52 + (int)(u * 50), 78 - (int)(sinf(u * 3.14f) * 40), 4, 3, WHITE); }
        if (((int)(s) & 1)) Txc(96, "NEED INPUT!", YELLOW);
    } else if (shot == 2) {             /* chasing a butterfly */
        static const unsigned char day[] = {BLUE, SKY, SKY, WHITE};
        int x = (int)(s * 9) + 4, bx = x + 26 + (int)(sinf((float)t * 3) * 6);
        int by = 52 + (int)(sinf((float)t * 5) * 8), f = (int)(t * 12) & 1;
        Ramp(0, 70, day, 4);
        Glow(100, 16, 13, YELLOW, SKY); Ci(100, 16, 8, YELLOW);
        R(0, 70, W, H - 70, GREEN); Dth(0, 70, W, 5, GREEN, DGREEN, 2);  /* the field receding */
        Dth(0, 92, W, 18, GREEN, YELLOW, 1);
        for (i = 0; i < 10; i++) { int fx = hs(i) % W, fy = 76 + hs(i + 20) % 30;
            R(fx, fy, 1, 4, DGREEN); R(fx - 1, fy - 2, 3, 2, i & 1 ? RED : YELLOW); }
        Robot(x, 98, 2, 1, 1);
        R(bx - 2 - f, by - f, 2 + f, 2, PURPLE); R(bx + 1, by - f, 2 + f, 2, PURPLE); R(bx, by, 1, 3, K);
        if (s > 4) Txc(6, "NUMBER FIVE IS ALIVE!", WHITE);
    } else if (shot == 3) {             /* dancing to the big radio */
        int b = ((int)(t * 4) & 1), lean = (int)(sinf((float)t * 4) * 5);
        R(0, 0, W, 86, PURPLE); Dth(0, 0, W, 16, PURPLE, K, 1);
        R(0, 86, W, H - 86, BROWN); Dth(0, 86, W, 4, BROWN, K, 2);
        for (i = 0; i < 9; i++) { int gx = 6 + i * 13, gh = 10 + (int)((sinf((float)t * 6 + i) + 1) * 14);
            int c = i & 1 ? SKY : BLUE;                                  /* the bars on the display */
            R(gx, 86 - gh, 9, gh, c); R(gx, 86 - gh, 9, 2, WHITE); Dth(gx + 6, 86 - gh, 3, gh, c, NAVY, 1); }
        R(4, 62, 34, 24, DGREY); R(4, 62, 34, 1, LGREY); Dth(4, 80, 34, 6, DGREY, K, 1);
        Ci(13, 74, 6, K); Ci(29, 74, 6, K); Ci(13, 74, 2, LGREY); Ci(29, 74, 2, LGREY);
        R(8, 64, 26, 4, LGREY); R(10, 58, 2, 6, GREY);
        Robot(76 + lean, 98, b ? 3 : 1, b, 1);
        for (i = 0; i < 7; i++) { int nx = 40 + (int)(hs(i + (int)(t * 3)) % 40), ny = 30 + (int)(hs(i * 3) % 40);
            R(nx, ny, 2, 4, YELLOW); R(nx + 2, ny + 3, 3, 2, YELLOW); }
        if (((int)(s * 2) & 1)) Txc(6, "DISCO!", YELLOW);
    } else if (shot == 4) {             /* out among people in a hat and a long coat */
        static const unsigned char day[] = {BLUE, SKY, SKY};
        int step = (int)(s * 4) % 2;
        Ramp(0, 70, day, 3);
        R(0, 70, W, H - 70, LGREY); Dth(0, 70, W, 4, LGREY, GREY, 2); Dth(0, 90, W, 20, LGREY, WHITE, 1);
        for (i = 0; i < 4; i++) { int bx = 2 + i * 32, c = i & 1 ? GREY : DGREY;
            R(bx, 10, 26, 60, c); R(bx + 23, 10, 3, 60, i & 1 ? DGREY : K);   /* a plain shaded return */
            R(bx + 4, 16, 18, 14, NAVY); R(bx + 4, 16, 18, 4, SKY);           /* sky in the top of the glass */
            R(bx + 4, 40, 18, 14, NAVY); R(bx + 4, 40, 18, 4, SKY);
            R(bx + 8, 58, 10, 12, BROWN); }
        Man(16, 100, 28, RED, NAVY, SKIN, 0, (float)t * 5); Man(100, 100, 26, GREEN, DGREY, SKIN, 0, (float)t * 5 + 2);
        { int x = 58 + step;                                             /* the long coat and the hat */
          R(x - 12, 66, 24, 34, BROWN); Dth(x + 5, 66, 7, 34, BROWN, K, 1); R(x - 2, 68, 3, 30, DGREY);
          R(x - 10, 56, 20, 10, LGREY); Dth(x + 4, 56, 6, 10, LGREY, GREY, 1);
          Glow(x - 5, 59, 4, YELLOW, LGREY); Glow(x + 3, 59, 4, YELLOW, LGREY);
          R(x - 6, 58, 3, 3, YELLOW); R(x + 2, 58, 3, 3, YELLOW);
          R(x - 14, 50, 28, 4, DGREY); R(x - 9, 42, 18, 9, DGREY); Dth(x + 3, 42, 6, 9, DGREY, K, 1);
          Ln(x - 12, 72, x - 18, 84, GREY); Ln(x + 12, 72, x + 18, 84, GREY);
          R(x - 13, 100, 6, 4, DGREY); R(x + 7, 100, 6, 4, DGREY); }
        if (((int)(s * 2) & 1)) Txc(6, "JUST PASSING", WHITE);
    } else if (shot == 5) {             /* he has a go at painting */
        static const unsigned char day[] = {BLUE, SKY, SKY};
        int n = (int)(s * 2);
        Ramp(0, 90, day, 3);
        R(0, 90, W, H - 90, BROWN); Dth(0, 90, W, 4, BROWN, K, 2);
        R(70, 10, 46, 60, WHITE); Dth(70, 10, 46, 8, WHITE, LGREY, 1); Fr(70, 10, 46, 60, BROWN);
        if (n > 1) { R(80, 40, 26, 24, GREEN); Dth(100, 40, 6, 24, GREEN, DGREEN, 1);
                     Tri(93, 24, 15, 17, DGREEN); }
        if (n > 4) { Glow(104, 20, 9, YELLOW, WHITE); Ci(104, 20, 6, YELLOW); }
        if (n > 7) for (i = 0; i < 5; i++) R(74 + i * 9, 64, 5, 5, (int)(hs(i) % 5) + RED);
        R(62, 44, 5, 46, BROWN); Dth(65, 44, 2, 46, BROWN, K, 1); R(58, 88, 13, 4, BROWN);
        Robot(28, 98, 1, 1, 1);
        Ln(40, 76, 58, 60 - (n % 4) * 3, GREY); R(56, 56 - (n % 4) * 3, 4, 4, (int)(hs(n) % 5) + RED);
        for (i = 0; i < 5; i++) R(6 + i * 7, 96, 6, 6, (int)(hs(i) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(6, "NICE, YES?", YELLOW);
    } else if (shot == 6) {             /* switched off, then not */
        int back = s > 4.4f;
        Ramp(0, 94, night, 4);
        R(0, 94, W, H - 94, DGREY); Dth(0, 94, W, 3, DGREY, K, 2);
        for (i = 0; i < 4; i++) { R(4 + i * 32, 14, 24, 40, DGREY); Dth(22 + i * 32, 14, 6, 40, DGREY, K, 1);
            R(7 + i * 32, 17, 18, 34, K);
            if (back) Dth(7 + i * 32, 17, 18, 34, K, YELLOW, 1); }     /* the lab wakes up with him */
        for (i = 0; i < 20; i++) R((int)(hs(i) % 110), 60 + (int)(hs(i + 3) % 34), 3, 2, GREY);
        Robot(60, 94, back ? 2 : -2, back, back);
        if (!back) { R(48, 70, 25, 3, GREY); for (i = 0; i < 5; i++) R(40 + i * 11, 88, 6, 4, DGREY); }
        else { Glow(60, 68, 24, YELLOW, NAVY);
            for (i = 0; i < 10; i++) { float a = i * 0.628f + (float)t * 2;
                R(60 + (int)(cosf(a) * 26), 68 + (int)(sinf(a) * 20), 2, 2, YELLOW); } }
        if (((int)(s * 2) & 1)) Txc(6, back ? "NO DISASSEMBLE!" : "...", back ? YELLOW : GREY);
    } else {                            /* the truck chase, with a light from above */
        int x = 70 - (int)(s * 3), sx = 40 + (int)(sinf((float)t * 1.6f) * 30);
        Ramp(0, 78, night, 4); Stars(16, LGREY);
        R(0, 78, W, 18, DGREY); Dth(0, 78, W, 4, DGREY, K, 2);
        R(0, 96, W, H - 96, DGREEN); Dth(0, 96, W, 3, DGREEN, K, 2);
        for (i = 0; i < 7; i++) R((i * 20 - (int)(t * 70) % 20 + 20) % 140 - 12, 88, 12, 2, YELLOW);
        for (i = 0; i < 60; i++) {                                       /* the searchlight cone */
            int cy = 20 + i, hw = 4 + i / 5;
            Dth(sx - hw + (cy - 20) / 6, cy, 2 * hw, 1, NAVY, YELLOW, i > 40 ? 1 : i > 20 ? 2 : 3);
        }
        R(sx - 10, 10, 20, 7, DGREY); R(sx - 10, 10, 20, 1, LGREY);
        R(sx + 8, 12, 12, 3, DGREY); Ln(sx - 12, 6, sx + 12, 6, LGREY);
        R(sx - 2, 17, 5, 3, YELLOW);
        R(x, 60, 46, 22, RED); R(x, 60, 46, 2, ORANGE); Dth(x, 76, 46, 6, RED, K, 1);
        R(x + 46, 66, 16, 16, LGREY); R(x + 50, 68, 10, 7, SKY);
        Ci(x + 10, 84, 4, K); Ci(x + 52, 84, 4, K); Ci(x + 10, 84, 1, LGREY); Ci(x + 52, 84, 1, LGREY);
        Robot(x + 22, 60, 1, 1, 1);
        if (((int)(s * 3) & 1)) Txc(6, "FASTER!", WHITE);
    }
}

/* ---- 7: the space adventure ---- */
static void mov_space(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* the crawl, going away from us */
        static const char *const ln[] = {"A LONG TIME AGO", "IN A GALAXY", "FAR, FAR AWAY....", "",
                                         "IT IS A PERIOD OF", "CHRISTMAS.", "BRAVE ELVES WRAP",
                                         "PRESENTS IN SECRET", "WHILE THE CAT", "SLEEPS."};
        R(0, 0, W, H, K); Stars(40, WHITE); Stars(26, LGREY);
        for (i = 0; i < 10; i++) {
            int y = H + 4 - (int)(s * 13) + i * 11;
            if (y > 2 && y < H - 2) Txc(y, ln[i], YELLOW);
        }
    } else if (shot == 1) {             /* the big ship comes over, and keeps coming */
        int x = -150 + (int)(s * 40);
        R(0, 0, W, H, K); Stars(44, WHITE); Stars(20, GREY);
        for (i = 0; i < 46; i++) {      /* the wedge, nose first, in bands so it has a belly */
            int w = i * 3, y = 30 + i;
            R(x + 150 - w / 2, y, w, 1, i < 6 ? LGREY : i < 26 ? GREY : DGREY);
        }
        for (i = 0; i < 9; i++) R(x + 56 + i * 8, 46 + i, 5, 2, DGREY);     /* surface detail */
        R(x + 96, 40, 20, 9, LGREY); R(x + 100, 42, 12, 4, K);              /* the bridge tower */
        R(x + 102, 34, 3, 6, LGREY); R(x + 110, 34, 3, 6, LGREY);           /* its two domes */
        for (i = 0; i < 3; i++) Glow(x + 34 + i * 13, 76, 6, SKY, K);       /* engines */
    } else if (shot == 2) {             /* two blades in the dark */
        float a = sinf((float)t * 2.2f);
        R(0, 0, W, H, K);
        for (i = 0; i < 5; i++) R(i * 26 + 6, 0, 3, H, DGREY);              /* a corridor behind */
        Dth(0, 0, W, H, K, DGREY, 1);
        Man(40, 86, 30, K, K, K, 2, 0); Man(80, 86, 32, DGREY, DGREY, K, 2, 0);
        { int x0 = 46, y0 = 62, x1 = 46 + (int)(a * 10) + 14, y1 = 24;
          Glow((x0 + x1) / 2, (y0 + y1) / 2, 12, RED, K);
          Ln(x0, y0, x1, y1, RED); Ln(x0 + 1, y0, x1 + 1, y1, WHITE); Ln(x0 + 2, y0, x1 + 2, y1, RED); }
        { int x0 = 74, y0 = 62, x1 = 74 - (int)(a * 10) - 14, y1 = 26;
          Glow((x0 + x1) / 2, (y0 + y1) / 2, 12, SKY, K);
          Ln(x0, y0, x1, y1, SKY); Ln(x0 + 1, y0, x1 + 1, y1, WHITE); Ln(x0 + 2, y0, x1 + 2, y1, SKY); }
    } else if (shot == 3) {             /* the moon that is not a moon */
        R(0, 0, W, H, K); Stars(36, WHITE);
        Ci(58, 54, 34, LGREY);
        CiSh(58, 54, 34, 50, LGREY, GREY, 1);                /* the curve away from the light */
        CiSh(58, 54, 34, 66, GREY, DGREY, 2);
        CiSh(58, 54, 34, 80, DGREY, K, 2);                   /* the limb, falling into night */
        Ci(44, 40, 10, GREY); Ci(44, 40, 7, DGREY); Ci(44, 40, 3, K);       /* the dish */
        for (i = -33; i <= 33; i++)                          /* the equatorial trench, on the ball */ if (i * i < 34 * 34) R(58 + i, 54, 1, 1, i > 8 ? K : DGREY);
        for (i = 0; i < 6; i++) R(30 + i * 11, 53, 4, 1, K);
        if (s > 3) { Ln(0, 96, 44, 44, GREEN); Ln(118, 96, 46, 44, GREEN); }
    } else if (shot == 4) {             /* down the trench */
        int z = (int)(s * 40) % 40;
        R(0, 0, W, H, K);
        R(0, 0, W, H, DGREY);                                /* both walls, close enough to touch */
        Dth(0, 0, W, H, DGREY, GREY, 1);
        for (i = 8; i > 0; i--) {       /* rungs of plating rushing past, to a point */
            int d = i * 8 + z % 8, w = 460 / (d + 5), hgt = 380 / (d + 5);
            if (w > 62) w = 62;
            if (hgt > 56) hgt = 56;
            Fr(60 - w, 54 - hgt, w * 2, hgt * 2, i & 1 ? LGREY : K);
        }
        R(0, 0, 14, H, K); R(106, 0, 14, H, K);              /* the lips of the trench */
        Dth(14, 0, 8, H, K, DGREY, 2); Dth(98, 0, 8, H, K, DGREY, 2);
        R(54, 48, 12, 12, K); Glow(60, 54, 6, ORANGE, K);
        if (s > 4) { Ln(30, H, 58, 56, RED); Ln(90, H, 62, 56, RED); }
        Txc(98, "STAY ON TARGET", LGREY);
    } else if (shot == 5) {             /* the walkers on the ice */
        static const unsigned char ice[] = {SKY, LGREY, WHITE};
        Ramp(0, 60, ice, 3);
        R(0, 60, W, H - 60, WHITE); Dth(0, 60, W, 8, WHITE, LGREY, 1);
        for (i = 0; i < 3; i++) {       /* heavy legs, small head: all silhouette */
            int x = 12 + i * 38, bob = (int)(sinf((float)t * 2 + i) * 1.5f);
            R(x, 40 + bob, 24, 11, DGREY); Dth(x, 40 + bob, 24, 4, DGREY, GREY, 1);
            R(x + 3, 51 + bob, 4, 13, DGREY); R(x + 16, 51 + bob, 4, 13, DGREY);
            R(x + 2, 64, 6, 2, DGREY); R(x + 15, 64, 6, 2, DGREY);
            R(x + 20, 34 + bob, 9, 7, DGREY); R(x + 22, 36 + bob, 5, 2, RED);
        }
        for (i = 0; i < 7; i++) R(hs(i * 5) % W, 66 + hs(i) % 30, 3, 1, LGREY);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "HOLD THE LINE", WHITE);
    } else if (shot == 6) {             /* through the trees, very fast */
        R(0, 0, W, 54, SKY); Dth(0, 0, W, 54, SKY, WHITE, 1);
        R(0, 54, W, H - 54, DGREEN); Dth(0, 54, W, 10, DGREEN, GREEN, 2);
        for (i = 0; i < 9; i++) {       /* trunks whipping past: thin, so the chase stays visible */
            int x = (int)(i * 26 - fmod(t * 150, 26.0)) % 130 - 6, w = 2 + (i & 1);
            R(x, 0, w, H, BROWN); Dth(x, 0, 1, H, BROWN, K, 2);
        }
        for (i = 0; i < 5; i++) R(0, 60 + i * 9, W, 2, GREEN);
        R(44, 62, 30, 6, LGREY); R(48, 58, 10, 5, DGREY); Glow(42, 65, 5, ORANGE, DGREEN);
        Man(60, 62, 12, BROWN, BROWN, SKIN, 0, 0);
    } else {                            /* the last card, over the stars */
        R(0, 0, W, H, K); Stars(50, WHITE); Stars(24, GREY);
        for (i = 0; i < 3; i++) Glow(24 + i * 36, 40 + (i & 1) * 14, 7, i == 1 ? YELLOW : SKY, K);
        if (((int)(s * 2) & 1)) Txc(78, "MAY THE FORCE BE WITH YOU", YELLOW);
    }
}

/* ---- 8: the kids and the pirate treasure ---- */
static void mov_treasure(int shot, float s, double t)
{
    static const unsigned char dusk[] = {NAVY, BLUE, PURPLE, ORANGE};
    int i;
    if (shot == 0) {                    /* the coast, the lighthouse, the rain coming in */
        Ramp(0, 56, dusk, 4);
        R(0, 56, W, 14, BLUE); Sea(62, t, BLUE, WHITE);
        R(0, 70, W, H - 70, DGREEN); Dth(0, 70, W, 12, DGREEN, GREEN, 1);
        Mountain(26, 72, 54, 34, DGREEN, 0); Dth(4, 40, 44, 32, DGREEN, K, 1);
        R(88, 28, 9, 30, LGREY); Dth(88, 28, 9, 30, LGREY, GREY, 1);
        R(86, 24, 13, 5, DGREY); Glow(92, 26, 9, YELLOW, NAVY);
        R(84, 58, 18, 12, BROWN);
        for (i = 0; i < 7; i++) Ln(14 + i * 18, 0, 8 + i * 18, 40, GREY);   /* rain, only against the sky */
    } else if (shot == 1) {             /* the boulder in the tunnel */
        R(0, 0, W, H, K);
        for (i = 0; i < 8; i++) { Tri(i * 16, 0, 9, 22, DGREY); TriD(i * 16 + 8, H - 22, 9, 22, DGREY); }
        Dth(0, 0, W, H, K, DGREY, 1);
        R(0, 84, W, H - 84, BROWN); Dth(0, 84, W, 6, BROWN, K, 2);
        { int bx = 92 - (int)(s * 9); Ci(bx, 58, 23, GREY);
          CiSh(bx, 58, 23, bx, GREY, DGREY, 2); CiSh(bx, 58, 23, bx + 12, DGREY, K, 2);
          Dth(bx - 20, 44, 12, 12, GREY, LGREY, 1); }
        Man(18, 84, 20, RED, BLUE, SKIN, 1, (float)t * 14);
        Man(32, 84, 18, YELLOW, BROWN, SKIN, 1, (float)t * 14 + 2);
        Man(45, 84, 17, GREEN, DGREY, SKIN, 1, (float)t * 14 + 4);
        if (((int)(s * 3) & 1)) Txc(6, "RUN!", WHITE);
    } else if (shot == 2) {             /* the ship in the cavern */
        R(0, 0, W, H, K);
        for (i = 0; i < 9; i++) Tri(i * 14, 0, 8, 16 + hs(i) % 10, DGREY);
        Dth(0, 0, W, 40, K, DGREY, 1);
        R(0, 74, W, H - 74, NAVY); Dth(0, 74, W, 8, NAVY, BLUE, 2);
        for (i = 0; i < 10; i++) R(hs(i * 3) % W, 78 + hs(i) % 24, 4, 1, SKY);
        R(26, 56, 68, 18, BROWN); TriD(26, 74, 0, 0, BROWN);                 /* the hull */
        for (i = 0; i < 7; i++) R(30 + i * 9, 60, 4, 4, K);                  /* gun ports */
        Dth(26, 56, 68, 18, BROWN, K, 1);
        R(26, 56, 68, 3, LGREY);
        R(44, 18, 3, 38, BROWN); R(66, 24, 3, 32, BROWN);                    /* masts */
        R(32, 24, 26, 14, LGREY); R(58, 30, 22, 12, LGREY);                  /* sails, torn */
        Dth(32, 24, 26, 14, LGREY, DGREY, 1); Dth(58, 30, 22, 12, LGREY, DGREY, 1);
        Ln(45, 18, 90, 48, GREY); Ln(45, 18, 20, 48, GREY);
        Glow(16, 62, 11, ORANGE, K); Glow(104, 62, 11, ORANGE, K);
        if (((int)(s * 2) & 1)) Txc(96, "DOWN HERE IT'S OUR TIME", WHITE);
    } else if (shot == 3) {             /* the map, held up to a torch */
        R(0, 0, W, H, K); Dth(0, 0, W, H, K, BROWN, 1);
        R(12, 10, 96, 86, YELLOW); Dth(12, 10, 96, 86, YELLOW, ORANGE, 1);
        for (i = 0; i < 10; i++) { R(12, 10 + i * 9, 2, 5, K); R(106, 14 + i * 9, 2, 5, K); }
        Dth(12, 10, 96, 8, ORANGE, BROWN, 2); Dth(12, 88, 96, 8, ORANGE, BROWN, 2);
        for (i = 0; i < 5; i++) Ln(20 + i * 8, 76 - i * 9, 36 + i * 11, 64 - i * 8, BROWN);
        Ci(84, 30, 4, RED); Ln(80, 26, 88, 34, RED); Ln(88, 26, 80, 34, RED);
        Ov(40, 60, 16, 8, ORANGE); Dth(26, 54, 30, 12, ORANGE, BROWN, 1);
        Glow(96, 84, 10, ORANGE, YELLOW);
        if (((int)(s * 2) & 1)) Txc(4, "X MARKS THE SPOT", WHITE);
    } else if (shot == 4) {             /* the water slide */
        R(0, 0, W, H, K);
        for (i = 0; i < 7; i++) Tri(i * 18 + 4, 0, 10, 20, DGREY);
        Dth(0, 0, W, H, K, NAVY, 1);
        for (i = 0; i < 9; i++) { int y = i * 12; R(10 + i * 11, y, 26, 10, SKY); Dth(10 + i * 11, y, 26, 4, SKY, WHITE, 2); }
        { int k = (int)(s * 2) % 9; Man(22 + k * 11, 10 + k * 12, 11, RED, BLUE, SKIN, 1, 0); }
        for (i = 0; i < 12; i++) R(hs(i * 5) % W, hs(i * 7) % H, 2, 1, WHITE);
    } else if (shot == 5) {             /* the bone organ: play it wrong and the floor goes */
        R(0, 0, W, H, K); Dth(0, 0, W, H, K, DGREY, 1);
        R(18, 18, 84, 56, BROWN); Dth(18, 18, 84, 56, BROWN, K, 1);
        R(20, 20, 80, 8, DGREY);
        for (i = 0; i < 15; i++) {      /* the keys, one pressed */
            int pressed = i == ((int)(s * 2) % 15);
            R(22 + i * 5, 30 + pressed, 4, 34, pressed ? LGREY : WHITE);
            if (i % 3) R(24 + i * 5, 30 + pressed, 2, 20, K);
        }
        R(18, 66, 84, 8, BROWN);
        Glow(10, 40, 9, ORANGE, K); Glow(110, 40, 9, ORANGE, K);
        R(0, 86, W, H - 86, K);
        for (i = 0; i < 6; i++) R(i * 21, 86, 18, 3, i == 2 ? K : GREY);
        if (((int)(s * 2) & 1)) Txc(96, "KEEP PLAYING", WHITE);
    } else {                            /* out on the beach, the ship behind them */
        static const unsigned char dawn[] = {NAVY, PURPLE, ORANGE, YELLOW};
        Ramp(0, 52, dawn, 4);
        Glow(92, 50, 16, YELLOW, ORANGE);
        R(0, 52, W, 18, BLUE); Sea(58, t, BLUE, WHITE);
        R(0, 70, W, H - 70, YELLOW); Dth(0, 70, W, 10, YELLOW, BROWN, 1);
        R(60, 34, 2, 20, K); R(50, 38, 20, 10, K); R(48, 50, 26, 6, K);      /* the ship, far out */
        for (i = 0; i < 5; i++) Man(16 + i * 18, 92, 16 + (i & 1) * 3, i & 1 ? RED : GREEN, BLUE, SKIN, 1, 0);
        for (i = 0; i < 9; i++) R(hs(i * 3) % W, 84 + hs(i) % 18, 2, 2, LGREY);
        if (((int)(s * 2) & 1)) Txc(6, "GOONIES NEVER SAY DIE!", WHITE);
    }
}

/* ---- 9: the night flight with the reindeer ---- */
/* ---- 10: the snowman who came to life ---- */
static void mov_snowman(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    static const unsigned char day[] = {BLUE, SKY, SKY, WHITE};
    int i;
    if (shot == 0) {                    /* a boy builds him in the garden */
        int st = (int)(s / 1.5f), h = 12 + st * 8;
        Ramp(0, 66, day, 4);
        R(0, 66, W, H - 66, WHITE); Dth(0, 66, W, 5, SKY, WHITE, 2); Hill(70, 4, WHITE);
        R(0, 10, 44, 56, RED); Dth(32, 10, 12, 56, RED, K, 1); Dth(0, 10, 44, 5, RED, K, 2);
        Tri(22, 0, 26, 11, DGREY); R(0, 9, 46, 2, WHITE);
        Dth(7, 21, 18, 18, RED, YELLOW, 1); R(10, 24, 12, 14, YELLOW);
        R(28, 40, 12, 26, BROWN); Dth(36, 40, 4, 26, BROWN, K, 1);
        for (i = 0; i < 3; i++) { R(50 + i * 26, 38, 4, 24, BROWN); Tri(52 + i * 26, 20, 11, 20, WHITE);
            Dth(52 + i * 26, 30, 11, 10, WHITE, SKY, 1); }
        if (h > 32) Snowman(78, 102, 34, t, 0);
        else { Ov(78, 100, h / 2 + 6, h / 3 + 4, WHITE); if (h > 19) Ov(78, 92 - h / 3, h / 3 + 2, h / 4 + 2, WHITE); }
        Man(50, 102, 26, RED, BLUE, SKIN, 1, 0); R(45, 80, 11, 3, YELLOW);
        Snow(t, 14, WHITE);
    } else if (shot == 1) {             /* midnight: he turns and raises a hand */
        int wake = s > 3;
        Ramp(0, 84, night, 4); Stars(22, WHITE);
        Glow(100, 16, 14, LGREY, NAVY); Ci(100, 16, 9, LGREY); CiSh(100, 16, 9, 102, LGREY, GREY, 1);
        R(0, 84, W, H - 84, WHITE); Dth(0, 84, W, 4, BLUE, WHITE, 2);
        R(0, 6, 46, 78, DGREY); Dth(34, 6, 12, 78, DGREY, K, 1); Tri(22, 0, 28, 8, DGREY);
        if (wake) Dth(2, 38, 24, 30, DGREY, YELLOW, 1);
        R(6, 42, 16, 22, wake ? YELLOW : NAVY); R(28, 42, 14, 22, NAVY);
        if (wake) { Man(14, 64, 18, RED, RED, SKIN, 1, 0);
                    Dth(0, 84, 34, 10, WHITE, YELLOW, 1); }             /* window light on the snow */
        Snowman(80, 96, 36, t, wake);
        if (wake) for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t * 2;
            R(80 + (int)(cosf(a) * 22), 70 + (int)(sinf(a) * 18), 2, 2, SKY); }
        Snow(t, 16, WHITE);
        if (wake && ((int)(s * 2) & 1)) Txc(8, "HELLO!", SKY);
    } else if (shot == 2) {             /* trouble in the kitchen */
        int on = ((int)(t * 4) & 1);
        R(0, 0, W, 84, SKY); Dth(0, 0, W, 14, SKY, BLUE, 1);
        R(0, 84, W, H - 84, LGREY); Dth(0, 84, W, 4, LGREY, GREY, 2);
        R(0, 30, W, 6, BROWN); R(0, 30, W, 1, ORANGE);
        for (i = 0; i < 5; i++) R(4 + i * 20, 18, 14, 12, (int)(hs(i) % 5) + RED);
        R(4, 52, 32, 32, WHITE); Dth(28, 52, 8, 32, WHITE, LGREY, 1); Fr(4, 52, 32, 32, LGREY);
        if (on) Glow(20, 64, 15, YELLOW, WHITE);
        R(8, 56, 24, 16, on ? YELLOW : SKY); R(6, 76, 28, 5, GREY);
        R(84, 48, 32, 36, DGREY); Dth(108, 48, 8, 36, DGREY, K, 1);
        if (on) Glow(100, 62, 15, ORANGE, DGREY);
        R(88, 52, 24, 20, on ? ORANGE : K); R(86, 74, 28, 6, GREY);
        Snowman(56, 92, 34, t, 1);
        for (i = 0; i < 6; i++) R(40 + (int)(hs(i + (int)(t * 5)) % 44), 60 + (int)(hs(i * 3) % 30), 3, 3, SKY);
        R(48, 90, 18, 4, BLUE);
        if (((int)(s * 2) & 1)) Txc(6, "BRR! LOVELY!", SKY);
    } else if (shot == 3) {             /* hand in hand over the sea - the one everybody knows */
        int y = 40 + (int)(sinf((float)t * 1.2f) * 10), x = 20 + (int)(s * 9);
        Ramp(0, 76, night, 4); Stars(24, WHITE);
        Glow(26, 20, 18, LGREY, NAVY); Ci(26, 20, 12, LGREY); CiSh(26, 20, 12, 29, LGREY, GREY, 1);
        Sea(76, t, BLUE, SKY); Dth(0, 76, W, 8, BLUE, NAVY, 1);
        for (i = 0; i < 33; i++)                                         /* the moon's path, spreading at the near end */
            Dth(26 - 3 - i / 3, 76 + i, 7 + 2 * (i / 3), 1, BLUE, LGREY, i > 20 ? 2 : 1);
        for (i = 0; i < 4; i++) Bird(90 + i * 8 - (i & 1) * 20, 26 + i * 9, t, WHITE);
        Snowman(x, y + 22, 22, t, 0);
        Man(x + 16, y + 20, 18, RED, BLUE, SKIN, 2, 0); R(x + 12, y + 3, 9, 3, YELLOW);
        Ln(x + 6, y + 10, x + 12, y + 8, BROWN);                         /* their joined hands */
        for (i = 0; i < 10; i++) R((int)(hs(i * 5) % 120), (int)(hs(i) % 70), 1, 1, WHITE);
        Snow(t, 12, WHITE);
    } else if (shot == 4) {             /* a whole party of them, dancing */
        int i2;
        Ramp(0, 80, night, 4); Stars(20, WHITE);
        R(0, 80, W, H - 80, WHITE); Dth(0, 80, W, 4, BLUE, WHITE, 2); Hill(84, 3, WHITE);
        for (i2 = 0; i2 < W; i2 += 4) R(i2, 22 + (int)(sinf(i2 * 0.1f) * 3), 4, 1, DGREY);
        for (i2 = 0; i2 < 9; i2++) { int lx = 6 + i2 * 14, ly = 20 + (int)(sinf(lx * 0.1f) * 3);
            Glow(lx + 1, ly + 1, 5, (int)(hs(i2) % 5) + RED, NAVY);
            R(lx, ly, 3, 3, (int)(hs(i2) % 5) + RED); }
        for (i = 0; i < 4; i++) { int sx = 14 + i * 30, bob = (int)(sinf((float)t * 4 + i * 1.5f) * 3);
            Snowman(sx, 104 + bob, 30 + (i & 1) * 4, t + i, 1); }
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "DANCING!", SKY);
    } else if (shot == 5) {             /* a ride through the wood, very fast */
        int x = -20 + (int)(s * 20);
        Ramp(0, 72, night, 4); Stars(16, WHITE);
        R(0, 72, W, H - 72, WHITE); Dth(0, 72, W, 4, BLUE, WHITE, 2); Hill(78, 4, WHITE);
        for (i = 0; i < 6; i++) { int tx = (int)(i * 24 - t * 40 + 600) % 144 - 12;
            Tri(tx, 24 + (i & 1) * 8, 11, 48, DGREEN); Dth(tx, 40 + (i & 1) * 8, 11, 32, DGREEN, K, 1);
            R(tx - 1, 70, 3, 4, BROWN); }
        for (i = 0; i < 9; i++) R(x - 6 - i * 5, 84 + (int)(hs(i) % 12), 3, 2, WHITE);   /* thrown-up snow */
        R(x, 88, 26, 7, DGREY); R(x, 88, 26, 1, LGREY);
        Ci(x + 2, 98, 6, K); Ci(x + 24, 98, 6, K);
        Ci(x + 2, 98, 2, LGREY); Ci(x + 24, 98, 2, LGREY); R(x + 20, 80, 9, 9, DGREY);
        Snowman(x + 6, 88, 20, t, 0);
        Man(x + 18, 86, 16, RED, BLUE, SKIN, 1, 0);
        Snow(t, 18, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "HOLD ON TIGHT", SKY);
    } else if (shot == 6) {             /* the cat is not sure about any of this */
        int hiss = s > 3.4f;
        R(0, 0, W, 84, SKY); Dth(0, 0, W, 14, SKY, BLUE, 1);
        R(0, 84, W, H - 84, LGREY); Dth(0, 84, W, 4, LGREY, GREY, 2);
        R(0, 20, W, 4, BROWN); R(0, 20, W, 1, ORANGE);
        for (i = 0; i < 5; i++) R(6 + i * 24, 8, 14, 12, (int)(hs(i) % 5) + RED);
        R(78, 40, 40, 44, WHITE); Dth(78, 40, 40, 8, WHITE, SKY, 1);     /* daylight at the top of the glass */
        Fr(78, 40, 40, 44, LGREY); R(98, 40, 2, 44, LGREY); R(78, 62, 40, 2, LGREY);
        Snowman(40, 100, 36, t, hiss);
        Cat(84, 100, DGREY, t);
        if (hiss) { for (i = 0; i < 7; i++) R(64 + (int)(hs(i) % 16), 78 + (int)(hs(i + 3) % 12), 2, 2, WHITE);
            if (((int)(s * 3) & 1)) Txc(6, "SSSSS!", DGREY); }
        Snow(t, 10, WHITE);
    } else {                            /* morning: a hat, a scarf, and a puddle */
        static const unsigned char morn[] = {SKY, SKY, WHITE};
        Ramp(0, 64, morn, 3);
        R(0, 64, W, H - 64, WHITE); Dth(0, 64, W, 4, SKY, WHITE, 2);
        Glow(96, 18, 15, YELLOW, SKY); Ci(96, 18, 10, YELLOW);
        R(0, 8, 44, 56, RED); Dth(32, 8, 12, 56, RED, K, 1); Tri(22, 0, 26, 9, DGREY);
        Dth(7, 19, 18, 18, RED, YELLOW, 1); R(10, 22, 12, 14, YELLOW);
        Ov(74, 98, 20, 7, LGREY); Ov(74, 97, 14, 4, SKY); Dth(60, 95, 28, 3, WHITE, LGREY, 1);
        R(66, 88, 16, 4, K); R(69, 83, 10, 6, K);
        R(60, 94, 24, 3, RED); R(84, 94, 5, 7, RED);
        R(72, 95, 2, 2, K); R(78, 96, 2, 2, K); R(75, 99, 3, 1, ORANGE);
        Man(36, 102, 26, RED, BLUE, SKIN, 0, 0); R(31, 80, 11, 3, YELLOW);
        if (((int)(s * 2) & 1)) Txc(8, "OH...", SKY);
    }
}

/* ---- 11: the green grump who took the village's Christmas ---- */
/* ---- 12: the little deer with the bright nose ---- */
/* ---- 13: the miser and the three night visitors ---- */
/* ---- 14: the felt puppet show ---- */
/* ---- 15: the nature documentary ---- */
static void mov_nature(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    static const unsigned char cold[] = {DGREEN, GREEN, SKY};
    int i;
    if (shot == 0) {                    /* a huddle of birds in the blizzard */
        int sh = (int)(sinf((float)t * 1.5f) * 3);
        Ramp(0, 70, cold, 3);
        R(0, 70, W, H - 70, WHITE); Dth(0, 70, W, 5, SKY, WHITE, 2); Hill(74, 4, WHITE);
        for (i = 0; i < 11; i++) {
            int bx = 10 + i * 10 + (i & 1) * 3 + (i == 5 ? sh : 0), by = 96 + (i % 3) * 3;
            Ov(bx, by - 8, 5, 9, K); Ov(bx, by - 8, 3, 7, WHITE);
            Dth(bx + 1, by - 14, 4, 12, WHITE, LGREY, 1);                /* the breast, rounding away */
            Ov(bx, by - 17, 4, 4, K);
            R(bx - 1, by - 18, 2, 2, WHITE); R(bx + 3, by - 17, 3, 1, ORANGE);
        }
        for (i = 0; i < 60; i++) { int x = (int)(hs(i) % 140 - t * 80 + 900000) % 140 - 10;
            R(x, (int)(hs(i + 20) % 109), 3, 1, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "HUDDLE UP", WHITE);
    } else if (shot == 1) {             /* the great fish comes out of the water */
        float u = s / 8;
        int y = 96 - (int)(sinf(u * 3.1416f) * 60);
        Ramp(0, 60, cold, 3);
        Sea(60, t, BLUE, SKY); Dth(0, 60, W, 8, SKY, BLUE, 1); Dth(0, 86, W, 23, BLUE, NAVY, 1);
        for (i = 0; i < 20; i++) R((int)(hs(i) % 120), 6 + (int)(hs(i + 8) % 40), 2, 1, GREEN);
        { int wx = 60;
          Ov(wx, y, 26, 13, DGREEN); Dth(wx - 26, y - 13, 52, 8, DGREEN, GREEN, 1);   /* wet back in the light */
          Ov(wx - 10, y + 6, 16, 7, PURPLE);
          Tri(wx + 20, y - 18, 7, 12, DGREEN); R(wx - 22, y - 4, 4, 4, WHITE);
          for (i = 0; i < 5; i++) R(wx - 20 + i * 9, y + 10, 7, 2, DGREEN); }
        for (i = 0; i < 14; i++) R(40 + (int)(hs(i) % 44), y + 12 + (int)(hs(i + 5) % 20), 3, 3, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "ONE BREATH", WHITE);
    } else if (shot == 2) {             /* the little white fox dives into the snow */
        float u = fmodf(s, 3.2f) / 3.2f;
        int fx = 30 + (int)(u * 50), fy = 86 - (int)(sinf(u * 3.1416f) * 26), in = u > 0.75f;
        Ramp(0, 72, cold, 3);
        R(0, 72, W, H - 72, WHITE); Dth(0, 72, W, 5, SKY, WHITE, 2); Hill(76, 5, WHITE);
        for (i = 0; i < 5; i++) { Tri(12 + i * 26, 30 + (i & 1) * 10, 10, 34, DGREEN);
            Dth(12 + i * 26, 46 + (i & 1) * 10, 10, 18, DGREEN, K, 1); }
        if (!in) { Ov(fx, fy, 9, 5, WHITE); Dth(fx - 9, fy + 1, 18, 4, WHITE, LGREY, 1);
            Ov(fx + 8, fy - 5, 4, 4, WHITE);
            Tri(fx + 6, fy - 12, 2, 4, WHITE); Tri(fx + 10, fy - 12, 2, 4, WHITE);
            R(fx + 10, fy - 6, 1, 1, K); Ln(fx - 8, fy - 2, fx - 15, fy - 7, WHITE);
            Ln(fx - 4, fy + 4, fx - 5, fy + 9, WHITE); Ln(fx + 4, fy + 4, fx + 5, fy + 9, WHITE); }
        else { R(fx - 4, 88, 10, 5, WHITE); Ln(fx + 6, 88, fx + 13, 80, WHITE);
            for (i = 0; i < 9; i++) R(fx - 8 + (int)(hs(i) % 20), 80 + (int)(hs(i + 3) % 12), 2, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "LISTEN... POUNCE", WHITE);
    } else if (shot == 3) {             /* the lights over the mountains */
        int i2;
        Ramp(0, 100, night, 4); Stars(30, WHITE);
        for (i = 0; i < 4; i++)                                          /* the curtain, thin at its foot */
            for (i2 = 0; i2 < W; i2 += 2) {
                int y = 16 + i * 7 + (int)(sinf(i2 * 0.07f + (float)t * 1.2f + i) * 7), c = i < 2 ? PURPLE : GREEN;
                int hgt = 9 - i * 2;
                R(i2, y, 2, hgt, c);
                Dth(i2, y + hgt, 2, 3, c, NAVY, 2); Dth(i2, y + hgt + 3, 2, 4, c, NAVY, 1);
            }
        Mountain(22, 100, 40, 44, DGREY, WHITE); Mountain(64, 100, 34, 56, DGREY, WHITE);
        Mountain(104, 100, 36, 38, DGREY, WHITE);
        Dth(0, 74, W, 26, DGREY, K, 1);                                  /* the mountains' dark feet */
        R(0, 98, W, H - 98, WHITE); Dth(0, 96, W, 3, DGREY, WHITE, 2);
        if (((int)(s * 2) & 1)) Txc(100, "THE COLD SKY", GREEN);
    } else if (shot == 4) {             /* the herd crosses the frozen river */
        int x = -24 + (int)(s * 11);
        Ramp(0, 48, cold, 3);
        R(0, 48, W, 26, WHITE); Dth(0, 48, W, 4, SKY, WHITE, 2);
        R(0, 74, W, H - 74, BROWN); Dth(0, 74, W, 4, WHITE, BROWN, 2);
        for (i = 0; i < 6; i++) { R(2 + i * 21, 30, 4, 18, DGREEN); Tri(4 + i * 21, 10, 9, 22, GREEN);
            Dth(4 + i * 21, 20, 9, 12, GREEN, DGREEN, 1); }
        for (i = 0; i < 9; i++) R((int)(hs(i) % 110), 52 + (int)(hs(i + 4) % 18), 9, 2, SKY);
        for (i = 0; i < 4; i++) Deer(x + i * 28, 96 - (i & 1) * 6, 20 + (i & 1) * 4, (float)t * 4 + i, 0);
        for (i = 0; i < 20; i++) R((int)(hs(i * 3) % 120), 78 + (int)(hs(i) % 28), 2, 1, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "SOUTH, ALWAYS", WHITE);
    } else if (shot == 5) {             /* under the ice, looking up */
        static const unsigned char deep[] = {SKY, BLUE, BLUE, NAVY};
        int i2, x = 20 + (int)(s * 9);
        R(0, 0, W, 18, WHITE); Ramp(18, H, deep, 4);                     /* light fails with depth */
        for (i = 0; i < 9; i++) { R(2 + i * 14, 14, 11, 5, LGREY); Dth(2 + i * 14, 18, 11, 4, LGREY, SKY, 1); }
        for (i = 0; i < 30; i++) { float u = fmodf((float)t * 0.5f + i * 0.033f, 1);
            R((int)(hs(i) % 120), 100 - (int)(u * 80), 2, 2, SKY); }
        { Ov(x, 60, 15, 8, DGREY); Dth(x - 15, 52, 30, 5, DGREY, LGREY, 1);
          Ov(x + 13, 54, 7, 6, DGREY);
          R(x + 16, 52, 2, 2, WHITE); Tri(x - 14, 48, 4, 8, DGREY);
          Ln(x - 15, 62, x - 24, 56, DGREY); Ln(x - 15, 62, x - 24, 68, DGREY); }
        for (i2 = 0; i2 < 5; i2++) Ci(x + 18 + i2 * 5, 50 - i2 * 4, 2, SKY);
        R(24, 8, 24, 8, DGREY); Ci(34, 6, 4, DGREY);                     /* the hole, seen from below */
        Dth(20, 16, 32, 8, SKY, WHITE, 1);
        if (((int)(s * 2) & 1)) Txc(100, "ONE LAST BREATH", WHITE);
    } else if (shot == 6) {             /* an owl, awake, in a snowy tree */
        int blink = ((int)(t * 2) & 7) == 0, turn = (int)(t * 0.7f) & 1;
        Ramp(0, H, night, 4); Stars(26, WHITE);
        Glow(96, 20, 15, LGREY, NAVY); Ci(96, 20, 10, LGREY); CiSh(96, 20, 10, 99, LGREY, GREY, 1);
        R(50, 48, 9, 61, BROWN); Dth(56, 48, 3, 61, BROWN, K, 1);
        R(18, 54, 36, 5, BROWN); R(56, 68, 40, 5, BROWN);
        for (i = 0; i < 8; i++) { R(16 + i * 12, 50 + (i & 1) * 16, 13, 4, WHITE);
            Dth(16 + i * 12, 54 + (i & 1) * 16, 13, 2, WHITE, LGREY, 1); }
        { int ox = 36, oy = 50;
          Ov(ox, oy - 10, 11, 13, BROWN); Dth(ox + 4, oy - 22, 7, 24, BROWN, K, 1);
          Dth(ox - 10, oy - 18, 7, 14, BROWN, ORANGE, 1);                /* moonlight down one flank */
          Ov(ox + (turn ? 4 : -4), oy - 24, 9, 8, BROWN);
          Ci(ox + (turn ? 1 : -7), oy - 26, 4, WHITE); Ci(ox + (turn ? 7 : -1), oy - 26, 4, WHITE);
          if (!blink) { R(ox + (turn ? 0 : -8), oy - 27, 3, 3, K); R(ox + (turn ? 6 : -2), oy - 27, 3, 3, K); }
          else { R(ox + (turn ? -2 : -10), oy - 26, 6, 2, K); R(ox + (turn ? 4 : -4), oy - 26, 6, 2, K); }
          Tri(ox + (turn ? 4 : -4), oy - 23, 2, 4, ORANGE);
          Tri(ox + (turn ? 1 : -7), oy - 34, 2, 5, BROWN); Tri(ox + (turn ? 7 : -1), oy - 34, 2, 5, BROWN); }
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "AWAKE ALL NIGHT", WHITE);
    } else {                            /* one small bird on a branch */
        static const unsigned char wood[] = {DGREEN, GREEN, GREEN, SKY};
        int hop = ((int)(t * 2) & 1), bx = 56 + hop * 3;
        Ramp(0, 86, wood, 4);
        R(0, 86, W, H - 86, WHITE); Dth(0, 86, W, 4, GREEN, WHITE, 2);
        for (i = 0; i < 4; i++) { R(6 + i * 32, 40, 5, 46, BROWN); Dth(9 + i * 32, 40, 2, 46, BROWN, K, 1);
            Ov(8 + i * 32, 36, 12, 5, WHITE); }
        R(20, 60, 80, 4, BROWN); R(20, 60, 80, 1, ORANGE);
        for (i = 0; i < 80; i += 9) { R(20 + i, 56, 7, 4, WHITE); Dth(20 + i, 59, 7, 1, WHITE, LGREY, 1); }
        Ov(bx, 52, 7, 6, RED); Dth(bx - 7, 53, 14, 4, RED, K, 1);
        Ov(bx - 5, 44, 4, 4, DGREY); R(bx - 8, 43, 3, 2, ORANGE);
        R(bx - 6, 43, 1, 1, K); Ln(bx + 6, 52, bx + 13, 50, DGREY);
        Ln(bx - 2, 58, bx - 2, 60, ORANGE); Ln(bx + 2, 58, bx + 2, 60, ORANGE);
        Snow(t, 26, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "ALL WINTER LONG", WHITE);
    }
}

/* ---- 16: the shopping channel ---- */
static void mov_shop(int shot, float s, double t)
{
    static const unsigned char sweep[] = {NAVY, BLUE, BLUE, SKY};       /* a studio cyclorama */
    static const unsigned char bright[] = {SKY, SKY, WHITE};
    int i, fl = ((int)(t * 4) & 1);
    R(0, 0, W, H, BLUE);
    if (shot != 2) {
        R(0, 0, W, 14, PURPLE); Dth(0, 10, W, 4, PURPLE, K, 2);
        R(0, 92, W, H - 92, PURPLE); Dth(0, 92, W, 3, PURPLE, K, 2);
        for (i = 0; i < 10; i++) { int on = ((int)(t * 4) + i) & 3;
            R(2 + i * 12, 4, 8, 6, on ? SKY : WHITE); R(2 + i * 12, 4, 8, 1, WHITE); }
        { int n = 480 - (int)(s * 9) - shot * 17;
          R(6, 96, 46, 9, K); R(60, 96, 54, 9, K);
          for (i = 0; i < 4; i++) R(9 + i * 11, 98, 8, 5, YELLOW);
          for (i = 0; i < 3; i++) R(64 + i * 15, 98, 11, 5, ((n / (i == 0 ? 100 : i == 1 ? 10 : 1)) % 10) & 1 ? SKY : WHITE); }
    }
    if (shot == 0) {                    /* the thing goes round and round */
        float a = (float)t * 1.6f;
        int w = 10 + (int)(fabsf(cosf(a)) * 22);
        Ramp(14, 92, sweep, 4);
        for (i = 0; i < 5; i++) Ci(60, 60, 44 - i * 9, i & 1 ? BLUE : NAVY);
        Glow(60, 58, 40, SKY, BLUE);                                     /* the key light on the turntable */
        R(16, 76, 88, 6, GREY); R(16, 76, 88, 1, LGREY);
        Ov(60, 76, 44, 5, LGREY); Dth(16, 78, 88, 4, GREY, K, 1);
        R(60 - w / 2, 48, w, 28, LGREY); Dth(60 + w / 6, 48, w / 3, 28, LGREY, GREY, 1);
        R(60 - w / 2, 48, w, 6, RED); R(60 - w / 2, 48, w, 1, ORANGE);
        R(60 - w / 4, 56, w / 2, 9, SKY); Ci(60 + w / 3, 70, 2, YELLOW);
        for (i = 0; i < 6; i++) { float b = i * 1.05f + (float)t * 2;
            R(60 + (int)(cosf(b) * 36), 56 + (int)(sinf(b) * 22), 2, 2, WHITE); }
        R(84, 22, 30, 20, RED); Dth(84, 38, 30, 4, RED, K, 1);
        Tx(88, 26, "ONLY", WHITE); Tx(88, 34, "TODAY", YELLOW);
        if (fl) Txc(88, "BUT WAIT, THERE'S MORE!", YELLOW);
    } else if (shot == 1) {             /* two of them, very pleased, and a wall of boxes */
        Ramp(14, 92, bright, 3);
        Dth(0, 80, W, 12, SKY, WHITE, 1);                                /* the floor turning up */
        for (i = 0; i < 12; i++) { int gx = 62 + (i % 4) * 15, gy = 88 - (i / 4) * 15, c = (int)(hs(i) % 5) + RED;
            Gift(gx, gy, 13, 14, c, WHITE); Dth(gx + 9, gy - 14, 4, 14, c, K, 1); }
        Man(16, 90, 40, RED, DGREY, SKIN, ((int)(t * 2) & 1) ? 1 : 2, 0);
        Man(40, 90, 36, PURPLE, DGREY, SKIN, ((int)(t * 2) & 1) ? 2 : 1, 0);
        R(10, 56, 13, 4, YELLOW); R(36, 58, 11, 4, BROWN);
        for (i = 0; i < 4; i++) if (((int)(t * 5) + i) & 1) R(50 + i * 4, 30 + i * 6, 3, 3, WHITE);
        if (fl) Txc(20, "WHILE SUPPLIES LAST", WHITE);
    } else if (shot == 2) {             /* very close on a ring */
        R(0, 0, W, H, K);
        for (i = 0; i < 4; i++) Ci(60, 58, 40 - i * 10, i & 1 ? NAVY : BLUE);
        Glow(60, 58, 42, BLUE, K);
        Ci(60, 72, 20, YELLOW); CiSh(60, 72, 20, 62, YELLOW, ORANGE, 1); /* the gold band, turning away */
        Ci(60, 72, 15, K);
        Glow(60, 34, 16, WHITE, NAVY);                                   /* the stone, catching everything */
        Tri(60, 26, 12, 14, SKY); TriD(60, 40, 12, 12, WHITE); R(48, 38, 24, 3, SKY);
        for (i = 0; i < 4; i++) { int a = ((int)(t * 3) + i) & 3; Ln(60 - 18 + a, 24, 60 + 18 - a, 44, WHITE); }
        Ln(44, 34, 76, 34, WHITE); Ln(60, 18, 60, 50, WHITE);
        R(80, 86, 36, 16, RED); Dth(80, 98, 36, 4, RED, K, 1);
        Tx(84, 90, "WOW", WHITE); Tx(84, 96, "LOOK", YELLOW);
        if (fl) Txc(8, "SPARKLES!", WHITE);
    } else if (shot == 3) {             /* going, going: the number falls */
        int n = 40 - (int)(s * 5);
        Ramp(14, 92, sweep, 4);
        if (n < 0) n = 0;
        R(24, 26, 72, 44, K); Fr(24, 26, 72, 44, LGREY);
        Glow(60, 48, 40, NAVY, BLUE);
        for (i = 0; i < 2; i++) { int d = i ? n % 10 : n / 10, dx = 38 + i * 26;
            R(dx, 32, 18, 32, DGREY); R(dx + 2, 34, 14, 28, d & 1 ? SKY : WHITE);
            Dth(dx + 2, 56, 14, 6, d & 1 ? SKY : WHITE, GREY, 1);        /* the flap's lower half, shaded */
            R(dx + 2, 46, 14, 3, DGREY); if (!(d & 2)) R(dx + 2, 34, 4, 12, DGREY); }
        R(10, 74, 30, 16, DGREY); Dth(10, 84, 30, 6, DGREY, K, 1);
        Ov(25, 74, 15, 5, LGREY); R(22, 66, 5, 9, LGREY);
        for (i = 0; i < 5; i++) if (((int)(t * 6) + i) & 1) R(44 + i * 3, 78 - i * 3, 3, 3, SKY);
        Man(96, 90, 34, PURPLE, DGREY, SKIN, 1, 0);
        if (fl) Txc(96, "ACT NOW!", YELLOW);
    } else if (shot == 4) {             /* the people on the telephones */
        Ramp(14, 92, sweep, 4);
        for (i = 0; i < 6; i++) {
            int px = 6 + (i % 3) * 38, py = 46 + (i / 3) * 34, on = ((int)(t * 3) + i) % 4 == 0;
            R(px, py, 32, 26, DGREY); R(px, py, 32, 1, LGREY); Dth(px + 24, py, 8, 26, DGREY, K, 1);
            if (on) Glow(px + 16, py + 9, 18, SKY, DGREY);
            R(px + 2, py + 2, 28, 14, on ? SKY : BLUE);
            Man(px + 16, py + 26, 22, (int)(hs(i) % 5) + RED, DGREY, SKIN, 0, 0);
            R(px + 20, py + 6, 5, 9, K); if (on) R(px + 26, py + 4, 3, 3, RED);
        }
        if (fl) Txc(100, "OPERATORS ARE STANDING BY", YELLOW);
    } else if (shot == 5) {             /* a hill of boxes, going fast */
        int n = 18 - (int)(s * 2);
        Ramp(14, 92, bright, 3);
        Dth(0, 80, W, 12, SKY, WHITE, 1);
        if (n < 2) n = 2;
        for (i = 0; i < n; i++) { int gx = 6 + (i % 6) * 19, gy = 90 - (i / 6) * 17, c = (int)(hs(i) % 5) + RED;
            Gift(gx, gy, 16, 16, c, WHITE); Dth(gx + 11, gy - 16, 5, 16, c, K, 1); }
        for (i = 0; i < 3; i++) { int hx = 100 - i * 8; if (((int)(t * 4) + i) & 1) R(hx, 40 + i * 9, 8, 3, WHITE); }
        Man(108, 90, 32, PURPLE, DGREY, SKIN, 1, 0);
        if (fl) Txc(20, "SUPPLIES ARE LIMITED", RED);
    } else {                            /* the demonstration goes wrong */
        int on = s > 2.4f;
        Ramp(14, 92, bright, 3);
        R(10, 78, 100, 6, BROWN); R(10, 78, 100, 1, ORANGE); Dth(10, 81, 100, 3, BROWN, K, 1);
        R(14, 84, 6, 8, BROWN); R(100, 84, 6, 8, BROWN);
        R(40, 60, 26, 18, LGREY); Dth(60, 60, 6, 18, LGREY, GREY, 1);
        R(44, 56, 8, 5, GREY); R(44, 64, 18, 6, SKY); Ci(62, 74, 3, RED);
        Man(20, 78, 34, RED, DGREY, SKIN, on ? 1 : 2, 0); Man(98, 78, 32, PURPLE, DGREY, SKIN, on ? 1 : 0, 0);
        if (on) { Glow(53, 58, 22, WHITE, SKY);
            for (i = 0; i < 26; i++) { float a = -2.2f + i * 0.09f, d = 10 + fmodf((float)t * 60 + i * 7, 46);
                R(53 + (int)(cosf(a) * d), 58 + (int)(sinf(a) * d), 3, 3, i & 1 ? WHITE : SKY); }
            R(10, 20, 46, 12, RED); Dth(10, 28, 46, 4, RED, K, 1); Tx(14, 23, "OOPS", WHITE); }
        if (fl) Txc(96, on ? "IT DOES THAT" : "WATCH THIS", WHITE);
    }
}

/* ---- 17: the forecast ---- */
/* ---- 18: the log on the fire, and nothing else ---- */
static void mov_yule(int shot, float s, double t)
{
    int i;
    (void)s;
    R(0, 0, W, H, K);
    if (shot == 0) {                    /* the whole hearth */
        R(0, 0, W, 20, DGREEN); R(0, 18, W, 5, BROWN);
        R(4, 23, 10, 86, DGREEN); R(106, 23, 10, 86, DGREEN);
        for (i = 0; i < 3; i++) { R(22 + i * 28, 23, 11, 15, i & 1 ? GREEN : SKY); R(22 + i * 28, 36, 11, 5, WHITE); }
        R(0, 98, W, H - 98, BROWN);
        Fire(26, 94, 68, t);
        for (i = 0; i < 10; i++) { float u = fmodf((float)t * 0.8f + i * 0.1f, 1);
            R(30 + (int)(hs(i) % 60), 92 - (int)(u * 50), 2, 2, u > 0.6f ? PURPLE : SKY); }
    } else if (shot == 1) {             /* closer, the logs and the embers */
        R(0, 86, W, H - 86, BROWN);
        for (i = 0; i < 3; i++) { R(6 + i * 7, 88 + i * 5, 108 - i * 14, 8, BROWN); R(8 + i * 7, 90 + i * 5, 104 - i * 14, 3, DGREY); }
        Fire(6, 92, 108, t);
        for (i = 0; i < 16; i++) { float u = fmodf((float)t * 0.6f + i * 0.0625f, 1);
            R(10 + (int)(hs(i) % 100) + (int)(sinf(u * 6 + i) * 6), 90 - (int)(u * 80), 2, 2, u > 0.5f ? PURPLE : SKY); }
        for (i = 0; i < 20; i++) if ((hs(i + (int)(t * 5)) & 3) == 0) R(10 + (int)(hs(i) % 100), 92 + (int)(hs(i + 7) % 8), 2, 2, SKY);
    } else if (shot == 2) {             /* a log goes on */
        int ly = s < 4 ? -20 + (int)(s * 22) : 86;
        if (ly > 86) ly = 86;
        R(0, 92, W, H - 92, BROWN);
        Fire(14, 96, 92, t);
        R(30, ly, 46, 10, BROWN); R(32, ly + 2, 42, 3, DGREY);
        if (ly < 86) { R(20, ly - 2, 12, 6, SKIN); R(8, ly - 4, 14, 9, RED); }
        for (i = 0; i < 12; i++) { float u = fmodf((float)t * 0.7f + i * 0.08f, 1);
            R(20 + (int)(hs(i) % 80), 90 - (int)(u * 70), 2, 2, u > 0.5f ? PURPLE : SKY); }
    } else if (shot == 3) {             /* the stockings move in the heat */
        int sw = (int)(sinf((float)t * 2) * 2);
        R(0, 0, W, 26, BROWN); R(0, 26, W, 4, DGREEN);
        for (i = 0; i < 4; i++) { R(14 + i * 26 + sw, 30, 12, 18, i & 1 ? GREEN : SKY); R(14 + i * 26 + sw, 46, 12, 5, WHITE); }
        R(0, 96, W, H - 96, BROWN);
        Fire(10, 100, 100, t);
        for (i = 0; i < 12; i++) { float u = fmodf((float)t * 0.6f + i * 0.08f, 1);
            R(14 + (int)(hs(i) % 90), 94 - (int)(u * 60), 2, 2, u > 0.5f ? PURPLE : SKY); }
    } else {                            /* someone comes and sits in front of it */
        R(0, 92, W, H - 92, BROWN);
        Fire(14, 96, 92, t);
        Cat(72, 108, DGREY, t);
        for (i = 0; i < 12; i++) { float u = fmodf((float)t * 0.7f + i * 0.08f, 1);
            R(20 + (int)(hs(i) % 80), 94 - (int)(u * 70), 2, 2, u > 0.5f ? PURPLE : SKY); }
    }
}

/* ---- 19: the advert break ---- */
static void mov_ads(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    int i;
    if (shot == 0) {                    /* the big red lorry, all lit up */
        int x = -40 + (int)(s * 22);
        Ramp(0, 74, night, 4); Stars(18, WHITE);
        R(0, 74, W, 16, WHITE); Dth(0, 74, W, 4, BLUE, WHITE, 2);
        R(0, 90, W, H - 90, DGREY); Dth(0, 90, W, 3, DGREY, K, 2);
        for (i = 0; i < 5; i++) { Tri(10 + i * 27, 44, 9, 30, DGREEN);
            Dth(10 + i * 27, 58, 9, 16, DGREEN, K, 1); R(9 + i * 27, 72, 3, 4, BROWN); }
        for (i = 0; i < 7; i++) R((i * 20 - (int)(t * 50) % 20 + 20) % 140 - 12, 100, 12, 2, YELLOW);
        Dth(x - 6, 74, 76, 16, WHITE, YELLOW, 1);                        /* all those bulbs on the snow */
        R(x, 56, 58, 28, RED); R(x, 56, 58, 2, ORANGE); Dth(x, 78, 58, 6, RED, K, 1);
        R(x + 58, 64, 18, 20, RED); R(x + 62, 66, 11, 8, SKY);
        R(x + 4, 62, 50, 12, WHITE); R(x + 8, 65, 42, 6, RED);
        for (i = 0; i < 20; i++) { int lx = x + 2 + i * 3, ly = 54 + (i & 1) * 32;
            int on = ((int)(t * 4) + i) & 3;
            Glow(lx, ly, 3, on ? YELLOW : WHITE, RED); R(lx, ly, 2, 2, on ? YELLOW : WHITE); }
        Ci(x + 12, 86, 5, K); Ci(x + 46, 86, 5, K); Ci(x + 68, 86, 5, K);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "HOLIDAYS ARE COMING", RED);
    } else if (shot == 1) {             /* the bottle and the white bear */
        Ramp(0, 84, night, 4); Stars(20, WHITE);
        R(0, 84, W, H - 84, WHITE); Dth(0, 84, W, 4, BLUE, WHITE, 2); Hill(88, 3, WHITE);
        { int bx = 34, by = 92;
          R(bx - 9, by - 42, 19, 36, RED); Dth(bx + 4, by - 42, 6, 36, RED, K, 1);  /* glass, dark at one edge */
          Dth(bx - 9, by - 42, 4, 36, RED, ORANGE, 1);                   /* and a highlight down the other */
          Ov(bx, by - 6, 10, 5, RED);
          R(bx - 5, by - 52, 11, 11, RED); R(bx - 6, by - 56, 13, 5, LGREY);
          R(bx - 7, by - 34, 15, 12, WHITE); R(bx - 5, by - 31, 11, 2, RED); R(bx - 5, by - 27, 11, 2, RED);
          for (i = 0; i < 7; i++) R(bx - 6 + (int)(hs(i) % 12), by - 40 + ((int)(t * 20 + i * 5) % 30), 2, 2, WHITE); }
        { int cx = 84; Ov(cx, 94, 15, 11, WHITE); Dth(cx + 4, 86, 11, 17, WHITE, LGREY, 1);
          Ov(cx - 2, 76, 9, 9, WHITE); Dth(cx + 2, 70, 5, 13, WHITE, LGREY, 1);
          Ci(cx - 9, 70, 3, WHITE); Ci(cx + 5, 70, 3, WHITE);
          R(cx - 5, 74, 2, 2, K); R(cx + 1, 74, 2, 2, K); R(cx - 3, 79, 3, 2, K);
          R(cx - 8, 82, 17, 3, RED); Ln(cx + 12, 88, cx + 20, 84, WHITE); }
        Snow(t, 18, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "SHARE ONE", RED);
    } else if (shot == 2) {             /* a toy going round, and a delighted face */
        int sp = (int)(t * 9) % 4;
        R(0, 0, W, H, YELLOW); Dth(0, 0, W, 20, YELLOW, ORANGE, 1);
        for (i = 0; i < 20; i++) R((int)(hs(i) % 120), (int)(hs(i + 5) % 109), 3, 3, i & 1 ? RED : SKY);
        R(20, 40, 44, 44, WHITE); Dth(20, 40, 44, 8, WHITE, LGREY, 1); Fr(20, 40, 44, 44, RED);
        { int rx = 42; R(rx - 10, 62, 20, 16, SKY); Dth(rx + 4, 62, 6, 16, SKY, BLUE, 1);
          R(rx - 6, 50, 13, 12, SKY); Dth(rx + 3, 50, 4, 12, SKY, BLUE, 1);
          R(rx - 4, 53, 3, 3, sp & 1 ? RED : K); R(rx + 1, 53, 3, 3, sp & 1 ? RED : K);
          R(rx - 3, 58, 7, 2, K); R(rx - 1, 44, 2, 6, GREY); R(rx - 3, 41, 6, 3, RED);
          Ln(rx - 10, 66, rx - 16 - sp, 58, SKY); Ln(rx + 10, 66, rx + 16 + sp, 58, SKY);
          R(rx - 8, 78, 6, 5, DGREY); R(rx + 3, 78, 6, 5, DGREY); }
        { int fx = 90; Ci(fx, 60, 18, SKIN); CiSh(fx, 60, 18, fx + 6, SKIN, BROWN, 1);
          R(fx - 9, 54, 5, 5, K); R(fx + 4, 54, 5, 5, K);
          Ov(fx, 68, 9, 5, K); R(fx - 7, 66, 15, 2, WHITE);
          R(fx - 18, 42, 36, 6, BROWN); }
        if (((int)(s * 2) & 1)) Txc(100, "BATTERIES NOT INCLUDED", RED);
    } else if (shot == 3) {             /* something expensive in a small bottle */
        int i2;
        R(0, 0, W, H, K);
        for (i = 0; i < 40; i++) { int gx = (int)(hs(i) % 120), gy = (int)(hs(i + 9) % 109);
            if (((int)(t * 3) + i) & 1) R(gx, gy, 2, 2, PURPLE); }
        for (i2 = 0; i2 < 30; i2++) R(60 - 24 + i2, 109 - i2 * 2, 48 - i2 * 2 + i2, 2, NAVY);
        Glow(60, 64, 34, NAVY, K);                                       /* the one soft light on it */
        { int bx = 60, by = 70;
          R(bx - 13, by - 26, 27, 30, SKY); Dth(bx + 5, by - 26, 9, 30, SKY, BLUE, 1);
          Dth(bx - 13, by - 26, 4, 30, SKY, WHITE, 1);                   /* the edge of the glass */
          R(bx - 5, by - 34, 11, 9, LGREY); R(bx - 7, by - 38, 15, 5, YELLOW);
          R(bx - 9, by - 20, 19, 10, WHITE); R(bx - 6, by - 17, 13, 4, PURPLE);
          for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t;
            R(bx + (int)(cosf(a) * 26), by - 12 + (int)(sinf(a) * 22), 2, 2, WHITE); } }
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(14, "FOR HER. FOR HIM.", WHITE);
    } else if (shot == 4) {             /* breakfast, and a very cheerful sun */
        static const unsigned char morn[] = {SKY, SKY, WHITE};
        int sp = (int)(sinf((float)t * 3) * 7);
        Ramp(0, 60, morn, 3);
        R(0, 60, W, H - 60, YELLOW); Dth(0, 60, W, 5, WHITE, YELLOW, 2);
        Glow(96, 22, 20, YELLOW, SKY);
        Ci(96, 22, 14, YELLOW); R(90, 18, 3, 3, K); R(99, 18, 3, 3, K); Ov(96, 26, 6, 3, K);
        for (i = 0; i < 12; i++) { float a = i * 0.52f + (float)t;
            R(96 + (int)(cosf(a) * 19), 22 + (int)(sinf(a) * 19), 3, 3, YELLOW); }
        Ov(44, 86, 30, 14, WHITE); Dth(44, 86, 30, 14, WHITE, LGREY, 1);
        Ov(44, 86, 28, 12, WHITE);
        Ov(44, 82, 26, 10, BROWN); Dth(44, 84, 26, 8, BROWN, K, 1);
        Ov(44, 96, 18, 4, LGREY);
        for (i = 0; i < 9; i++) Ci(30 + (int)(hs(i) % 30), 80 + (int)(hs(i + 3) % 6), 2, ORANGE);
        Ln(70, 66 + sp, 86, 50 + sp, LGREY); Ov(68, 68 + sp, 7, 4, LGREY);
        R(8, 50, 20, 30, RED); Dth(23, 50, 5, 30, RED, K, 1);
        R(11, 54, 14, 10, WHITE); R(11, 68, 14, 4, YELLOW);
        if (((int)(s * 2) & 1)) Txc(100, "PART OF A COMPLETE BREAKFAST", RED);
    } else if (shot == 5) {             /* a dog and the only toy that matters */
        static const unsigned char lawn[] = {GREEN, GREEN, DGREEN};
        int b = ((int)(t * 4) & 1);
        Ramp(0, 70, lawn, 3);
        R(0, 70, W, H - 70, DGREEN); Dth(0, 86, W, 24, DGREEN, GREEN, 1);
        for (i = 0; i < 4; i++) { R(6 + i * 32, 10, 20, 40, BROWN); Dth(20 + i * 32, 10, 6, 40, BROWN, K, 1);
            Ci(16 + i * 32, 10, 13, DGREEN); CiSh(16 + i * 32, 10, 13, 18 + i * 32, DGREEN, K, 1); }
        Dog(40, 96, (float)t * 10); R(48, 86, 9, 5, RED);
        R(76, 92 - b * 4, 12, 7, RED); Ci(82, 92 - b * 4, 3, YELLOW);
        for (i = 0; i < 6; i++) R(60 + i * 5, 92 + (int)(hs(i) % 6), 3, 2, LGREY);
        R(6, 46, 22, 26, YELLOW); Dth(23, 46, 5, 26, YELLOW, ORANGE, 1);
        R(9, 50, 16, 8, RED); R(9, 60, 16, 8, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "HE KNOWS BEST", YELLOW);
    } else if (shot == 6) {             /* everything must go, says the loud man */
        int sh = ((int)(t * 6) & 1) * 2;
        R(0, 0, W, H, YELLOW); Dth(0, 0, W, 24, YELLOW, ORANGE, 1);
        for (i = 0; i < 3; i++) { int c = (int)(hs(i) % 5) + RED;
            R(4 + i * 40, 76, 34, 18, c); Dth(4 + i * 40, 88, 34, 6, c, K, 1);
            R(2 + i * 40, 70, 38, 8, BROWN); R(2 + i * 40, 70, 38, 1, ORANGE);
            R(4 + i * 40, 94, 5, 8, BROWN); R(33 + i * 40, 94, 5, 8, BROWN); }
        R(0, 102, W, 7, BROWN); Dth(0, 102, W, 2, BROWN, K, 2);
        Man(60, 76 - sh, 34, RED, NAVY, SKIN, 2, 0);
        Ci(60, 46 - sh, 8, SKIN); CiSh(60, 46 - sh, 8, 62, SKIN, BROWN, 1); Ov(60, 49 - sh, 4, 3, K);
        R(6, 6, 48, 18, RED); Dth(6, 20, 48, 4, RED, K, 1);
        Tx(10, 10, "SALE", WHITE); Tx(10, 17, "SALE", YELLOW);
        for (i = 0; i < 7; i++) if (((int)(t * 5) + i) & 1) R(70 + i * 7, 10 + (i & 1) * 10, 5, 5, RED);
        if (((int)(s * 2) & 1)) Txc(96, "EVERYTHING MUST GO!", RED);
    } else {                            /* a car with a bow on it, in the drive */
        int x = -30 + (int)(s * 10), bob = (int)(sinf((float)t * 3) * 2);
        Ramp(0, 50, night, 4); Stars(14, WHITE);
        R(0, 50, W, 30, WHITE); Dth(0, 50, W, 4, BLUE, WHITE, 2);
        R(0, 80, W, H - 80, LGREY); Dth(0, 80, W, 3, WHITE, LGREY, 2);
        R(60, 14, 56, 40, RED); Dth(60, 14, 56, 5, RED, K, 2);
        Tri(88, 2, 32, 13, DGREY); R(59, 13, 58, 2, WHITE);
        Dth(65, 22, 19, 17, RED, YELLOW, 1); R(68, 24, 13, 13, YELLOW);
        Dth(89, 22, 19, 17, RED, YELLOW, 1); R(92, 24, 13, 13, YELLOW);
        Dth(56, 50, 60, 10, WHITE, YELLOW, 1);                           /* the windows on the drive */
        R(x, 68, 50, 14, BLUE); R(x, 68, 50, 2, SKY); Dth(x, 78, 50, 4, BLUE, NAVY, 1);
        R(x + 10, 56, 28, 13, BLUE); R(x + 13, 59, 22, 9, SKY); Dth(x + 29, 59, 6, 9, SKY, BLUE, 1);
        Ci(x + 11, 83, 5, K); Ci(x + 39, 83, 5, K); R(x + 46, 70, 4, 3, YELLOW);
        R(x + 18, 48 + bob, 12, 8, RED); Tri(x + 18, 44 + bob, 5, 6, RED); Tri(x + 30, 44 + bob, 5, 6, RED);
        Man(96, 96, 28, GREEN, DGREY, SKIN, 1, 0);
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "SURPRISE!", YELLOW);
    }
}

/* ---- 20: the children's programme ---- */
/* ---- 21: the Christmas special with the snowy stage ---- */
/* ---- 22: the man in the office tower at Christmas ---- */
static void mov_tower(int shot, float s, double t)
{
    static const unsigned char night[] = {K, NAVY, NAVY, BLUE};
    int i;
    if (shot == 0) {                    /* the tower at night; one floor goes up */
        int bang = s > 3.2f && s < 5.4f;
        Ramp(0, 100, night, 4); Stars(16, LGREY);
        R(28, 6, 64, 103, BLUE); Dth(80, 6, 12, 103, BLUE, NAVY, 1);     /* the tower's shaded face */
        Dth(28, 6, 6, 103, BLUE, SKY, 1);
        for (i = 0; i < 48; i++) { int wx = 32 + (i % 6) * 10, wy = 12 + (i / 6) * 12;
            int lit = !(hs(i) & 3);
            if (bang && wy > 50 && wy < 66) { R(wx, wy, 7, 8, WHITE); continue; }
            R(wx, wy, 7, 8, lit ? YELLOW : NAVY);
            if (lit) { R(wx, wy + 5, 7, 3, ORANGE);                      /* the room deeper in, warmer */
                       Dth(wx - 1, wy - 1, 9, 1, BLUE, YELLOW, 1); } }
        if (bang) {
            Glow(60, 58, 34, ORANGE, NAVY);                              /* the fireball out of the floor */
            for (i = 0; i < 16; i++) { float a = i * 0.39f;
                R(60 + (int)(cosf(a) * (14 + (s - 3.2f) * 26)), 58 + (int)(sinf(a) * (10 + (s - 3.2f) * 20)), 3, 3, i & 1 ? ORANGE : YELLOW); }
            R(30, 50, 60, 16, ORANGE); Dth(26, 48, 68, 20, ORANGE, YELLOW, 2); R(34, 54, 52, 9, YELLOW); }
        R(0, 100, W, H - 100, DGREY); Dth(0, 100, W, 3, DGREY, K, 2);
        for (i = 0; i < 3; i++) { R(2 + i * 40, 96, 22, 8, i == 1 ? RED : BLUE);
            R(2 + i * 40, 96, 22, 1, LGREY);
            Ci(7 + i * 40, 104, 3, K); Ci(19 + i * 40, 104, 3, K);
            if (((int)(t * 4) + i) & 1) { Glow(10 + i * 40, 94, 6, i == 1 ? RED : SKY, DGREY);
                R(8 + i * 40, 92, 5, 4, i == 1 ? RED : SKY); } }
        { int hx = 10 + (int)(s * 5), r = (int)(t * 20) & 3;
          R(hx, 14, 14, 5, DGREY); R(hx + 12, 16, 7, 3, DGREY); Ln(hx + 2, 11, hx + 12, 11, LGREY);
          if (r & 1) Ln(hx - 6, 11, hx + 20, 11, LGREY); }
    } else if (shot == 1) {             /* along the duct with a little flame */
        int x = (int)(s * 12) - 10, fl = ((int)(t * 8) & 1);
        R(0, 0, W, H, K);
        R(0, 34, W, 44, DGREY);                                          /* the duct, lit only by the lighter */
        Dth(0, 34, W, 8, DGREY, K, 1); Dth(0, 68, W, 10, DGREY, K, 1);
        R(0, 34, W, 3, GREY); R(0, 74, W, 4, GREY);
        for (i = 0; i < 9; i++) { R(i * 14, 34, 2, 44, GREY); R(i * 14 + 6, 38, 3, 3, LGREY); }
        if (fl) Glow(x + 22, 56, 22, ORANGE, DGREY);
        { R(x - 10, 62, 22, 10, WHITE); Dth(x - 10, 68, 22, 4, WHITE, LGREY, 1);
          R(x + 10, 58, 9, 9, SKIN); Dth(x + 15, 58, 4, 9, SKIN, BROWN, 1);
          Ln(x - 10, 66, x - 18, 70, WHITE); Ln(x - 8, 72, x - 16, 76, BLUE);
          R(x + 14, 56, 2, 2, K); if (fl) { Tri(x + 22, 52, 3, 6, YELLOW); R(x + 21, 58, 4, 4, LGREY); } }
        for (i = 0; i < 5; i++) R(10 + i * 26, 78 + (int)(hs(i) % 6), 4, 2, GREY);
        if (((int)(s * 2) & 1)) Txc(100, "COME OUT TO THE COAST", WHITE);
    } else if (shot == 2) {             /* on the glass, in bare feet */
        int st = ((int)(t * 2) & 1);
        R(0, 0, W, H, DGREY); Dth(0, 0, W, 16, DGREY, K, 1);
        R(0, 72, W, H - 72, GREY); Dth(0, 72, W, 4, DGREY, GREY, 2);
        for (i = 0; i < 4; i++) { R(4 + i * 32, 10, 24, 40, NAVY); Dth(4 + i * 32, 10, 24, 10, NAVY, BLUE, 1);
            Fr(4 + i * 32, 10, 24, 40, LGREY); }
        for (i = 0; i < 26; i++) { int gx = (int)(hs(i) % 110), gy = 76 + (int)(hs(i + 5) % 28);
            Tri(gx, gy, 2, 4, SKY); R(gx - 1, gy + 3, 3, 1, WHITE); }
        Man(56, 92, 34, WHITE, BLUE, SKIN, 1, (float)t * 3);
        R(50 - st, 92, 5, 3, SKIN); R(60 + st, 92, 5, 3, SKIN);
        for (i = 0; i < 4; i++) R(48 + i * 5, 96 + (int)(hs(i) % 6), 2, 2, RED);
        R(88, 50, 26, 22, GREEN); Dth(106, 50, 8, 22, GREEN, DGREEN, 1);
        for (i = 0; i < 5; i++) Glow(91 + i * 5, 55 + (int)(hs(i) % 12), 3, RED, GREEN);
        if (((int)(s * 2) & 1)) Txc(6, "OW. OW. OW.", WHITE);
    } else if (shot == 3) {             /* the lift opens on a present nobody wanted */
        int o = s < 3 ? 0 : (int)((s - 3) * 11);
        if (o > 26) o = 26;
        R(0, 0, W, H, BROWN); Dth(0, 0, W, 18, BROWN, K, 1);
        R(0, 92, W, H - 92, DGREY); Dth(0, 92, W, 3, DGREY, K, 2);
        R(24, 10, 72, 82, LGREY); Dth(24, 10, 72, 6, LGREY, WHITE, 1); Fr(24, 10, 72, 82, GREY);
        R(28, 14, 64, 74, K);
        if (o) { Dth(28, 14, 64, 74, K, DGREY, 1);                       /* the car's dim interior */
            Gift(44, 72, 32, 34, RED, WHITE); R(50, 36, 20, 4, GREEN);
            Man(76, 76, 22, GREEN, DGREY, SKIN, 1, 0); Tri(76, 50, 5, 9, RED); R(78, 50, 4, 3, WHITE); }
        R(28 - o, 14, 32, 74, GREY); Dth(28 - o, 14, 32, 74, GREY, LGREY, 1);
        R(60 + o, 14, 32, 74, GREY); Dth(60 + o, 14, 32, 74, GREY, DGREY, 1);
        R(28 - o + 28, 14, 3, 74, DGREY); R(60 + o, 14, 3, 74, DGREY);
        R(40, 2, 40, 7, DGREY);
        for (i = 0; i < 5; i++) R(44 + i * 7, 3, 5, 5, i == (int)(t) % 5 ? RED : K);
        if (((int)(s * 2) & 1)) Txc(100, "NOW I HAVE A MACHINE GUN", WHITE);
    } else if (shot == 4) {             /* off the roof, with a hose round his middle */
        int y = 10 + (int)(s * 11), sw = (int)(sinf((float)t * 4) * 7);
        Ramp(0, H, night, 4); Stars(12, LGREY);
        R(14, 0, 92, H, BLUE); Dth(90, 0, 16, H, BLUE, NAVY, 1); Dth(14, 0, 8, H, BLUE, SKY, 1);
        for (i = 0; i < 40; i++) { int wx = 18 + (i % 5) * 18, wy = 4 + (i / 5) * 14, lit = !(hs(i) & 3);
            R(wx, wy, 12, 9, lit ? YELLOW : NAVY);
            if (lit) { R(wx, wy + 6, 12, 3, ORANGE);
                       Dth(wx - 1, wy - 1, 14, 1, BLUE, YELLOW, 1); } }
        R(10, 0, 6, H, DGREY); R(104, 0, 6, H, DGREY);
        for (i = 0; i < y; i += 4) Ln(60 + (int)(sinf(i * 0.1f) * 4), i, 60 + (int)(sinf((i + 4) * 0.1f) * 4), i + 4, WHITE);
        Man(60 + sw, y + 22, 24, WHITE, BLUE, SKIN, 1, (float)t * 6);
        R(56 + sw, y + 8, 11, 3, YELLOW);
        for (i = 0; i < 9; i++) R(20 + (int)(hs(i) % 80), y + 30 + (int)(hs(i + 3) % 30), 2, 2, SKY);
        if (((int)(s * 2) & 1)) Txc(100, "DOWN WE GO", WHITE);
    } else if (shot == 5) {             /* the last lock gives way */
        int open = s > 3.6f, g = open ? (int)((s - 3.6f) * 30) : 0;
        R(0, 0, W, H, DGREY); Dth(0, 0, W, 14, DGREY, K, 1);
        R(0, 94, W, H - 94, BROWN); Dth(0, 94, W, 3, BROWN, K, 2);
        R(22, 10, 76, 84, GREY); Dth(22, 10, 76, 6, GREY, LGREY, 1); Fr(22, 10, 76, 84, LGREY);
        if (open) Glow(60, 50, 44, YELLOW, GREY);                        /* the vault letting go its light */
        R(30, 18, 60, 68, open ? YELLOW : DGREY);
        if (open) { for (i = 0; i < 14; i++) R(34 + (i % 7) * 8, 60 + (i / 7) * 12, 6, 10, ORANGE);
            for (i = 0; i < 10; i++) { float a = i * 0.628f + (float)t * 2;
                R(60 + (int)(cosf(a) * (14 + g / 3)), 50 + (int)(sinf(a) * (10 + g / 4)), 3, 3, WHITE); } }
        else Dth(30, 18, 60, 68, DGREY, K, 1);
        Ci(60, 50, 13, LGREY); CiSh(60, 50, 13, 62, LGREY, GREY, 1); Ci(60, 50, 9, GREY);
        for (i = 0; i < 4; i++) { float a = i * 1.57f + (float)t * (open ? 0.4f : 2.2f);
            Ln(60, 50, 60 + (int)(cosf(a) * 12), 50 + (int)(sinf(a) * 12), LGREY); }
        Man(108, 94, 30, DGREY, DGREY, SKIN, open ? 1 : 0, 0);
        if (((int)(s * 2) & 1)) Txc(100, open ? "ALL OF IT" : "ONE TO GO", open ? YELLOW : WHITE);
    } else if (shot == 6) {             /* two voices, a long way apart */
        int talk = ((int)(t * 3) & 1);
        R(0, 0, W, H, NAVY);
        R(0, 0, 58, H, DGREY); Dth(0, 0, 58, 14, DGREY, K, 1);
        R(62, 0, 58, H, BROWN); Dth(62, 0, 58, 14, BROWN, K, 1);
        R(58, 0, 4, H, K);
        for (i = 0; i < 4; i++) { int wx = 4 + (i % 2) * 26, wy = 10 + (i / 2) * 44;
            R(wx, wy, 22, 34, K); R(wx + 3, wy + 3, 16, 28, BLUE); Dth(wx + 3, wy + 3, 16, 28, BLUE, NAVY, 1); }
        R(66, 20, 50, 40, DGREY); R(70, 24, 42, 32, K);
        for (i = 0; i < 8; i++) { int gx = 72 + (i % 4) * 10, gy = 28 + (i / 4) * 14, on = !(((int)(t * 3) + i) & 3);
            if (on) Glow(gx + 3, gy + 5, 7, GREEN, K);
            R(gx, gy, 7, 10, on ? GREEN : NAVY); }
        Man(26, 100, 30, WHITE, BLUE, SKIN, 1, 0); R(32, 76, 5, 9, K); R(33, 70, 2, 6, K);
        Man(92, 100, 30, DGREY, DGREY, SKIN, 1, 0); R(84, 76, 5, 9, K); R(85, 70, 2, 6, K);
        if (talk) { for (i = 0; i < 3; i++) { R(38 + i * 4, 70 - i * 3, 3, 3, SKY); R(78 - i * 4, 70 - i * 3, 3, 3, RED); } }
        if (((int)(s * 2) & 1)) Txc(100, "WELCOME TO THE PARTY, PAL!", WHITE);
    } else {                            /* the office party, before all that */
        int i2;
        R(0, 0, W, 94, BROWN); Dth(0, 0, W, 12, BROWN, K, 1); Dth(0, 60, W, 34, BROWN, ORANGE, 1);
        R(0, 94, W, H - 94, DGREY); Dth(0, 94, W, 3, DGREY, K, 2);
        R(0, 10, W, 3, DGREY);
        for (i = 0; i < 4; i++) { R(4 + i * 30, 44, 24, 50, LGREY); Dth(22 + i * 30, 44, 6, 50, LGREY, GREY, 1);
            R(7 + i * 30, 48, 18, 22, GREY); }
        for (i = 0; i < W; i += 6) { R(i, 16 + (int)(sinf(i * 0.12f) * 4), 5, 2, DGREEN);
            Glow(i + 3, 19 + (int)(sinf(i * 0.12f) * 4), 3, (i / 6) & 1 ? RED : YELLOW, BROWN);
            R(i + 2, 18 + (int)(sinf(i * 0.12f) * 4), 2, 2, (i / 6) & 1 ? RED : YELLOW); }
        Tree(100, 94, 36, t, 1);
        for (i2 = 0; i2 < 4; i2++) { int px = 14 + i2 * 22, bob = (int)(sinf((float)t * 3 + i2) * 2);
            Man(px, 94 + bob, 28, (int)(hs(i2) % 5) + RED, DGREY, SKIN, ((int)(t * 2) + i2) & 1 ? 1 : 0, 0);
            if (i2 == 1) R(px + 5, 72, 5, 7, SKY);
            if (i2 == 2) Tri(px, 62, 5, 8, RED); }
        R(50, 36, 22, 16, DGREY); R(53, 39, 16, 10, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "YIPPEE KI YAY", YELLOW);
    }
}

/* ---- 23: the bird and the hungry one, in the desert ---- */
/* ---- 24: the prices game show ---- */
static void Digits(int x, int y, int n, int d, int c, int bg)
{
    int i, k;
    for (i = d - 1; i >= 0; i--) {
        int v = n % 10, dx = x + (d - 1 - i) * 11;
        n /= 10;
        R(dx, y, 9, 15, bg);
        for (k = 0; k < 7; k++) {
            static const unsigned char seg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
            if (!(seg[v] & (1 << k))) continue;
            if (k == 0) R(dx + 2, y + 1, 5, 2, c);
            else if (k == 1) R(dx + 7, y + 2, 2, 5, c);
            else if (k == 2) R(dx + 7, y + 8, 2, 5, c);
            else if (k == 3) R(dx + 2, y + 12, 5, 2, c);
            else if (k == 4) R(dx, y + 8, 2, 5, c);
            else if (k == 5) R(dx, y + 2, 2, 5, c);
            else R(dx + 2, y + 6, 5, 2, c);
        }
    }
}
/* A row of chase bulbs along a pelmet: the whole look of a 1970s game-show set. */
static void Chase(int x, int y, int n, int pitch, double t, int back)
{
    int i;
    for (i = 0; i < n; i++) {
        int on = !(((int)(t * 4) + i) & 3), lx = x + i * pitch;
        Glow(lx + 4, y + 3, 5, on ? WHITE : YELLOW, back);
        R(lx, y, 8, 7, on ? WHITE : YELLOW); R(lx, y, 8, 1, WHITE);
    }
}
static void mov_gameshow(int shot, float s, double t)
{
    int i;
    R(0, 0, W, H, BLUE);
    if (shot == 0) {                    /* the big wheel */
        float a = (float)t * (s < 5 ? 3.0f - s * 0.5f : 0.2f);
        R(0, 0, W, 12, PURPLE); Dth(0, 9, W, 3, PURPLE, K, 2);
        R(0, 12, W, 82, BLUE); Dth(0, 12, W, 24, BLUE, NAVY, 1);        /* the set falling away behind */
        R(0, 94, W, H - 94, BROWN); Dth(0, 94, W, 3, BROWN, K, 2);
        Chase(2, 3, 10, 12, t, PURPLE);
        Glow(54, 56, 46, SKY, BLUE);                                     /* the light on the wheel */
        Ci(54, 56, 38, YELLOW); Ci(54, 56, 34, WHITE);
        for (i = 0; i < 20; i++) { float b = i * 0.314f + a;
            Ln(54, 56, 54 + (int)(cosf(b) * 34), 56 + (int)(sinf(b) * 34), i & 1 ? GREEN : RED);
            R(54 + (int)(cosf(b + 0.15f) * 26) - 2, 56 + (int)(sinf(b + 0.15f) * 26) - 2, 5, 5, i & 1 ? WHITE : NAVY); }
        CiSh(54, 56, 38, 68, WHITE, LGREY, 1);                           /* the wheel turning out of the light */
        Ci(54, 56, 7, DGREY); Tri(54, 12, 4, 8, LGREY);
        Man(102, 94, 36, RED, DGREY, SKIN, 2, 0);
        if (((int)(s * 2) & 1)) Txc(100, "SPIN IT!", YELLOW);
    } else if (shot == 1) {             /* four at the podiums, calling out a price */
        int n = 100 + (int)(s * 97) * 7 % 900;
        R(0, 0, W, 16, PURPLE); Dth(0, 12, W, 4, PURPLE, K, 2);
        R(0, 16, W, 76, BLUE); Dth(0, 16, W, 22, BLUE, NAVY, 1);
        R(0, 92, W, H - 92, BROWN); Dth(0, 92, W, 3, BROWN, K, 2);
        for (i = 0; i < 4; i++) {
            int px = 2 + i * 30, lit = ((int)(t * 2) % 4) == i;
            if (lit) Glow(px + 13, 78, 24, YELLOW, BLUE);
            R(px, 66, 26, 26, lit ? YELLOW : NAVY);
            Dth(px + 19, 66, 7, 26, lit ? YELLOW : NAVY, K, 1);          /* the podium's shaded cheek */
            Fr(px, 66, 26, 26, LGREY);
            Digits(px + 1, 72, (n + i * 137) % 1000, 2, lit ? RED : SKY, K);
            Man(px + 13, 66, 26, (int)(hs(i) % 5) + RED, DGREY, SKIN, lit ? 1 : 0, 0);
        }
        R(28, 20, 64, 30, DGREY); Dth(28, 20, 64, 4, DGREY, LGREY, 1);
        R(32, 24, 56, 22, K); Glow(60, 35, 26, GREEN, K);
        Digits(40, 28, (int)(s * 211) % 10000, 4, GREEN, K);
        if (((int)(s * 2) & 1)) Txc(102, "WITHOUT GOING OVER", WHITE);
    } else if (shot == 2) {             /* a shiny new car on a turntable */
        float a = (float)t * 1.4f;
        int w = 20 + (int)(fabsf(cosf(a)) * 30);
        R(0, 0, W, 14, PURPLE); Dth(0, 11, W, 3, PURPLE, K, 2);
        R(0, 14, W, 74, BLUE); Dth(0, 14, W, 22, BLUE, NAVY, 1);
        R(0, 88, W, H - 88, DGREY); Dth(0, 88, W, 3, DGREY, K, 2);
        Chase(1, 4, 14, 9, t, PURPLE);
        for (i = 0; i < 4; i++) Ci(60, 76, 48 - i * 11, i & 1 ? NAVY : BLUE);
        Glow(60, 72, 44, SKY, BLUE);
        Ov(60, 86, 46, 7, LGREY); Dth(14, 88, 92, 4, LGREY, GREY, 1);
        R(60 - w / 2, 62, w, 16, RED); R(60 - w / 2, 62, w, 2, ORANGE);  /* the body, top-lit */
        Dth(60 + w / 6, 62, w / 3, 16, RED, K, 1);
        R(60 - w / 3, 50, w * 2 / 3, 13, RED); R(60 - w / 3 + 2, 52, w * 2 / 3 - 4, 9, SKY);
        Dth(60 + w / 9, 52, w / 4, 9, SKY, BLUE, 1);
        Ci(60 - w / 2 + 6, 80, 5, K); Ci(60 + w / 2 - 6, 80, 5, K);
        for (i = 0; i < 7; i++) { float b = i * 0.9f + (float)t * 3;
            R(60 + (int)(cosf(b) * 42), 64 + (int)(sinf(b) * 26), 3, 3, WHITE); }
        if (((int)(s * 2) & 1)) Txc(100, "A NEW CAR!", YELLOW);
    } else if (shot == 3) {             /* the climber goes up the slope */
        int st = (int)(s * 3), over = st > 15;
        R(0, 0, W, 90, NAVY); Dth(0, 40, W, 50, NAVY, BLUE, 1);
        R(0, 90, W, H - 90, BROWN); Dth(0, 90, W, 3, BROWN, K, 2);
        for (i = 0; i < 20; i++) { R(6 + i * 5, 88 - i * 4, 7, 4, i & 1 ? WHITE : LGREY);
            R(6 + i * 5, 88 - i * 4, 7, 1, WHITE); }
        Ln(4, 92, 104, 12, DGREY);
        { int cx = 8 + (over ? 18 : st) * 5, cy = 84 - (over ? 18 : st) * 4;
          Man(cx, cy, 14, RED, BLUE, SKIN, 1, (float)t * 8);
          Tri(cx, cy - 20, 4, 5, GREEN); R(cx - 4, cy - 16, 9, 2, GREEN); }
        if (over) { Glow(108, 14, 18, YELLOW, NAVY);
            for (i = 0; i < 8; i++) R(100 + (int)(hs(i) % 18), 6 + (int)(hs(i + 3) % 20), 2, 2, YELLOW); }
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 1.1f + i * 0.25f, 1);
            R(20 + i * 20, 40 - (int)(u * 24), 2, 5, WHITE); R(22 + i * 20, 38 - (int)(u * 24), 3, 2, WHITE); }
        Digits(90, 94, st * 37 % 1000, 3, GREEN, K);
        if (((int)(s * 2) & 1)) Txc(6, over ? "OH NO, THE TOP" : "UP AND UP", YELLOW);
    } else if (shot == 4) {             /* the disc comes down the pegboard */
        int i2, dy = (int)(s * 13), dx = 60 + (int)(sinf((float)s * 3) * 26);
        R(0, 0, W, 12, PURPLE); Dth(0, 9, W, 3, PURPLE, K, 2);
        R(0, 12, W, 84, BLUE);
        R(0, 96, W, H - 96, BROWN); Dth(0, 96, W, 3, BROWN, K, 2);
        R(14, 12, 92, 84, NAVY); Dth(14, 12, 92, 14, NAVY, BLUE, 1); Fr(14, 12, 92, 84, LGREY);
        for (i = 0; i < 7; i++) for (i2 = 0; i2 < 6; i2++) R(20 + i2 * 15 + (i & 1) * 7, 20 + i * 11, 3, 3, LGREY);
        for (i = 0; i < 5; i++) { R(16 + i * 18, 88, 2, 8, LGREY);
            Digits(19 + i * 18, 88, (i == 2 ? 5 : i) * 11 % 10, 1, GREEN, K); }
        if (dy < 84) { Glow(dx, 16 + dy, 8, YELLOW, NAVY); Ci(dx, 16 + dy, 5, YELLOW);
                       CiSh(dx, 16 + dy, 5, dx + 1, YELLOW, ORANGE, 1); }
        else { Glow(dx, 100, 12, YELLOW, BROWN); Ci(dx, 100, 5, YELLOW);
            for (i = 0; i < 8; i++) { float b = i * 0.785f + (float)t * 3;
                R(dx + (int)(cosf(b) * 14), 100 + (int)(sinf(b) * 8), 2, 2, WHITE); } }
        Man(112, 96, 28, RED, DGREY, SKIN, 2, 0);
        if (((int)(s * 2) & 1)) Txc(2, "PLINKO!", YELLOW);
    } else if (shot == 5) {             /* called down from the seats */
        int x = 10 + (int)(s * 13);
        R(0, 0, W, 14, PURPLE); Dth(0, 11, W, 3, PURPLE, K, 2);
        R(0, 14, W, 54, NAVY); Dth(0, 52, W, 16, NAVY, K, 1);            /* the house, dark at the front */
        R(0, 68, W, H - 68, BROWN); Dth(0, 68, W, 4, BROWN, ORANGE, 1);
        Chase(2, 3, 10, 12, t, PURPLE);
        for (i = 0; i < 18; i++) { int cx = 4 + (i % 9) * 13, cy = 30 + (i / 9) * 16, c = (int)(hs(i) % 5) + RED;
            R(cx, cy, 9, 10, c); R(cx, cy, 9, 1, WHITE); Ci(cx + 4, cy - 2, 3, SKIN);
            if (((int)(t * 3) + i) & 1) { R(cx - 2, cy - 6, 3, 5, c); R(cx + 8, cy - 6, 3, 5, c); } }
        R(0, 64, W, 4, DGREY);
        Man(x, 100, 30, YELLOW, BLUE, SKIN, 1, (float)t * 12);
        Man(108, 100, 30, RED, DGREY, SKIN, 2, 0);
        for (i = 0; i < 9; i++) R((int)(hs(i * 3) % 120), 70 + (int)(hs(i) % 30), 3, 3, (int)(hs(i + 2) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(100, "COME ON DOWN!", YELLOW);
    } else {                            /* the doors open on the showcase */
        int o = s < 2.6f ? 0 : (int)((s - 2.6f) * 12);
        if (o > 30) o = 30;
        R(0, 0, W, 16, PURPLE); Dth(0, 12, W, 4, PURPLE, K, 2);
        R(0, 16, W, 80, BLUE);
        R(0, 96, W, H - 96, BROWN); Dth(0, 96, W, 3, BROWN, K, 2);
        Chase(2, 4, 10, 12, t, PURPLE);
        R(16, 20, 88, 76, NAVY);
        if (o) { Glow(60, 60, 42, SKY, NAVY);
            R(34, 60, 52, 16, WHITE); Dth(34, 70, 52, 6, WHITE, LGREY, 1);
            Tri(60, 48, 16, 13, RED); R(58, 36, 3, 14, BROWN);
            Ov(60, 82, 34, 7, BLUE); Dth(28, 84, 64, 4, BLUE, SKY, 1);
            for (i = 0; i < 9; i++) { float b = i * 0.7f + (float)t * 2;
                R(60 + (int)(cosf(b) * 36), 60 + (int)(sinf(b) * 24), 3, 3, YELLOW); } }
        R(16 - o, 20, 44, 76, RED); Dth(16 - o, 20, 44, 76, RED, K, 1);  /* velour, folded */
        R(60 + o, 20, 44, 76, RED); Dth(60 + o, 20, 44, 76, RED, K, 1);
        for (i = 0; i < 5; i++) { R(20 - o + i * 9, 20, 2, 76, ORANGE); R(64 + o + i * 9, 20, 2, 76, ORANGE); }
        R(56 - o, 20, 4, 76, YELLOW); R(60 + o, 20, 4, 76, YELLOW);
        Crowd(104, 5, 12, t);
        if (((int)(s * 2) & 1)) Txc(100, o ? "A BOAT!" : "BEHIND THE DOORS", YELLOW);
    }
}

/* ---- 25: the parade ---- */
/* ---- 26: the cat and the mouse ---- */
/* ---- 27: the games channel ----
 * These screens stay flat on purpose.  A Pac-Man maze or an Invaders field with a
 * graduated sky would look less like the real thing, not more: the machines had flat
 * colour and that is what the eye recognises.  The only shading here is shading those
 * machines themselves did - a bevel on a falling block, the two-tone grass the NES
 * drew with its own checker, and a banded road running to a dithered horizon. */
static void mov_games(int shot, float s, double t)
{
    int i, k;
    R(0, 0, W, H, K);
    if (shot == 0) {                    /* the jumping plumber */
        int x = (int)(s * 15) % 150 - 14, jy = (int)(fabsf(sinf((float)t * 4)) * 22);
        R(0, 0, W, H, SKY);
        for (i = 0; i < 4; i++) { int cx = (int)(14 + i * 34 - t * 6) % 160 - 20;
            Ov(cx, 16 + (i & 1) * 10, 9, 4, WHITE); Ov(cx + 7, 15 + (i & 1) * 10, 6, 4, WHITE); }
        for (i = 0; i < 3; i++) { int hx = (int)(10 + i * 48 - t * 3) % 170 - 25;   /* the hills along the back */
            Tri(hx, 72, 20, 20, DGREEN); R(hx - 4, 88, 9, 4, DGREEN); }
        R(0, 92, W, H - 92, ORANGE);
        for (i = 0; i < W; i += 8) { R(i, 92, 7, 7, BROWN); R(i + 4, 99, 7, 7, BROWN);
            R(i, 92, 7, 1, ORANGE); R(i + 4, 99, 7, 1, ORANGE); }
        for (i = 0; i < 3; i++) { R(24 + i * 30, 52, 11, 11, ORANGE); Fr(24 + i * 30, 52, 11, 11, BROWN);
            if (i == 1) Tx(27 + i * 30, 55, "?", WHITE); }
        R(84, 72, 13, 20, DGREEN); R(82, 68, 17, 6, GREEN);
        { Ov(68, 70, 5, 4, BROWN); R(66, 62, 9, 4, RED); R(67, 66, 7, 4, K); R(66, 72, 3, 2, K); }
        R(x, 92 - jy - 14, 9, 9, RED); R(x, 92 - jy - 5, 9, 5, BLUE);
        R(x, 92 - jy - 19, 9, 5, RED); R(x + 1, 92 - jy - 16, 6, 3, SKIN); R(x + 8, 92 - jy - 15, 3, 2, SKIN);
        if (((int)(s * 2) & 1)) Txc(8, "LEVEL ONE", WHITE);
    } else if (shot == 1) {             /* the muncher in the maze */
        int mx = (int)(s * 13) % 130 - 8, o = ((int)(t * 8) & 1);
        for (i = 0; i < 6; i++) for (k = 0; k < 5; k++) if ((i + k) & 1) Fr(4 + i * 19, 6 + k * 20, 15, 16, BLUE);
        for (i = 0; i < 24; i++) R(6 + (i % 12) * 10, 46 + (i / 12) * 24, 3, 3, YELLOW);
        for (i = 0; i < 3; i++) { int gx = 20 + i * 34 + (int)(sinf((float)t + i) * 10), gy = 30 + (i & 1) * 40;
            Ov(gx, gy, 7, 7, i == 0 ? RED : i == 1 ? SKY : ORANGE); R(gx - 7, gy, 15, 8, i == 0 ? RED : i == 1 ? SKY : ORANGE);
            for (k = 0; k < 4; k++) R(gx - 7 + k * 4, gy + 8, 2, 2, i == 0 ? RED : i == 1 ? SKY : ORANGE);
            R(gx - 4, gy - 2, 3, 3, WHITE); R(gx + 2, gy - 2, 3, 3, WHITE); }
        Ci(mx, 70, 8, YELLOW); if (o) { Tri(mx + 4, 62, 8, 8, K); } else R(mx + 4, 66, 8, 8, K);
        R(4, 2, 30, 1, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "READY!", YELLOW);
    } else if (shot == 2) {             /* the falling blocks */
        int fy = (int)(fmodf(s, 2.6f) * 26);
        R(44, 2, 68, 105, NAVY); Fr(42, 0, 72, 109, LGREY);
        for (i = 0; i < 8; i++) for (k = 0; k < 3; k++)
            if (k < (int)(hs(i) % 4)) { int bx = 46 + i * 8, by = 100 - k * 8, c = (int)(hs(i + k) % 5) + RED;
                R(bx, by, 7, 7, c); R(bx, by, 7, 1, WHITE); R(bx, by, 1, 7, WHITE);
                R(bx, by + 6, 7, 1, K); R(bx + 6, by, 1, 7, K); }
        for (i = 0; i < 4; i++) { int bx = 70 + (i % 2) * 8, by = fy + (i / 2) * 8;
            R(bx, by, 7, 7, SKY); R(bx, by, 7, 1, WHITE); R(bx, by, 1, 7, WHITE);
            R(bx, by + 6, 7, 1, NAVY); R(bx + 6, by, 1, 7, NAVY); }
        Tx(4, 8, "SCORE", LGREY); Digits(2, 16, (int)(s * 740) % 1000, 3, GREEN, K);
        Tx(4, 44, "NEXT", LGREY); R(4, 52, 7, 7, PURPLE); R(11, 52, 7, 7, PURPLE); R(11, 59, 7, 7, PURPLE);
        if (((int)(s * 2) & 1)) Tx(4, 80, "LINE!", SKY);
    } else if (shot == 3) {             /* the rows of invaders */
        int o = ((int)(t * 2) & 1), sx = 20 + (int)(fabsf(sinf((float)t * 0.8f)) * 70), n = 5 - (int)(s / 2);
        for (i = 0; i < 5; i++) for (k = 0; k < n && k < 5; k++) {
            int ax = 10 + i * 22 + o * 3, ay = 10 + k * 13, c = k == 0 ? SKY : k < 3 ? GREEN : PURPLE;
            R(ax, ay, 11, 6, c); R(ax + 2, ay - 3, 7, 3, c);
            R(ax + 2, ay + 1, 2, 2, K); R(ax + 7, ay + 1, 2, 2, K);
            R(ax - 2 + o * 2, ay + 6, 3, 3, c); R(ax + 10 - o * 2, ay + 6, 3, 3, c);
        }
        for (i = 0; i < 4; i++) { R(10 + i * 30, 84, 18, 7, GREEN); R(14 + i * 30, 80, 10, 5, GREEN); }
        R(sx, 96, 17, 7, WHITE); R(sx + 7, 92, 3, 5, WHITE);
        for (i = 0; i < 3; i++) { int by = 92 - ((int)(t * 90) + i * 30) % 80; R(sx + 8, by, 2, 5, WHITE); }
        for (i = 0; i < 2; i++) { int by = ((int)(t * 50) + i * 40) % 90; R(30 + i * 50, by, 2, 4, RED); }
        if (((int)(s * 2) & 1)) Txc(100, "SCORE", WHITE);
    } else if (shot == 4) {             /* two bats and a ball */
        int by = 20 + (int)(fabsf(sinf((float)t * 1.7f)) * 64), bx = 10 + (int)(fabsf(sinf((float)t * 1.1f)) * 96);
        for (i = 0; i < 12; i++) R(59, 4 + i * 9, 2, 5, WHITE);
        R(4, by - 8, 4, 22, WHITE); R(112, 100 - by - 8, 4, 22, WHITE);
        R(bx, by, 4, 4, WHITE);
        Digits(36, 6, (int)(s) % 10, 1, WHITE, K); Digits(72, 6, (int)(s * 2) % 10, 1, WHITE, K);
        if (((int)(s * 2) & 1)) Txc(100, "BEEP. BOOP.", WHITE);
    } else if (shot == 5) {             /* two ducks, one dog */
        int hit = ((int)(s) & 3) == 2, dx = 20 + (int)(s * 11) % 90;
        R(0, 0, W, 72, SKY); R(0, 72, W, 16, GREEN); R(0, 88, W, H - 88, DGREEN);
        Dth(0, 86, W, 4, GREEN, DGREEN, 2);                              /* the console's own checker */
        for (i = 0; i < 5; i++) { Tri(8 + i * 26, 48, 7, 24, DGREEN); R(7 + i * 26, 70, 3, 3, BROWN); }
        for (i = 0; i < 14; i++) R(2 + i * 9, 90 + (i & 1) * 7, 5, 3, GREEN);
        if (!hit) { int by = 24 + (int)(sinf((float)t * 2) * 10);
            Ov(dx, by, 7, 5, SKY); Ov(dx + 6, by - 4, 4, 4, SKY); R(dx + 9, by - 4, 3, 2, ORANGE);
            Ln(dx - 2, by - 4, dx - 8, by - 9 - ((int)(t * 8) & 1) * 3, WHITE); }
        else { Ov(50, 80, 9, 7, BROWN); Ov(50, 70, 6, 6, BROWN); R(47, 68, 2, 2, K); R(52, 68, 2, 2, K);
            Ov(50, 74, 5, 3, K); Ln(42, 76, 36, 72, BROWN); Ln(58, 76, 64, 72, BROWN);
            Ov(64, 80, 6, 4, SKY); }
        R(34, 96, 11, 9, DGREY); R(44, 98, 14, 4, DGREY);
        Tx(4, 4, "SHOT", WHITE); Digits(30, 2, (int)(s * 3) % 10, 1, WHITE, K);
        if (((int)(s * 2) & 1) && hit) Txc(100, "HE IS LAUGHING", WHITE);
    } else if (shot == 6) {             /* round the bend at speed */
        int i2, bend = (int)(sinf((float)t * 0.7f) * 26);
        R(0, 0, W, 40, PURPLE); Dth(0, 30, W, 10, PURPLE, GREEN, 1);     /* haze at the horizon */
        R(0, 40, W, H - 40, GREEN);
        for (i = 0; i < 34; i++) if (((i + (int)(t * 12)) / 5) & 1) R(0, 40 + i * 2, W, 2, DGREEN);
        for (i = 0; i < 34; i++) {
            int w = 4 + i * 3, cx = 60 + bend * (34 - i) / 34;
            R(cx - w, 40 + i * 2, w * 2, 2, DGREY);
            if (((i + (int)(t * 12)) / 4) & 1) R(cx - 1, 40 + i * 2, 3, 2, WHITE);
            if (i > 10) { R(cx - w - 3, 40 + i * 2, 3, 2, ((i + (int)(t * 12)) / 3) & 1 ? RED : WHITE);
                R(cx + w, 40 + i * 2, 3, 2, ((i + (int)(t * 12)) / 3) & 1 ? RED : WHITE); }
        }
        for (i2 = 0; i2 < 3; i2++) R(8 + i2 * 46, 24, 10, 16, DGREEN);
        R(44, 92, 32, 12, RED); R(50, 84, 20, 9, RED); R(53, 86, 14, 5, K);
        R(40, 98, 8, 8, K); R(72, 98, 8, 8, K);
        Digits(2, 2, (int)(s * 97) % 1000, 3, GREEN, K);
        if (((int)(s * 2) & 1)) Txc(100, "LAP TWO", WHITE);
    } else {                            /* hopping across the road */
        int fy = 96 - ((int)(s * 3) % 7) * 13;
        R(0, 0, W, 20, NAVY); R(0, 20, W, 46, DGREY); R(0, 66, W, 10, GREEN); R(0, 76, W, 28, BLUE);
        R(0, 100, W, H - 100, GREEN);
        for (i = 0; i < 3; i++) { int cx = (int)(i * 42 + t * 40) % 150 - 20;
            R(cx, 24 + i * 13, 24, 9, (int)(hs(i) % 5) + RED); R(cx + 4, 20 + i * 13, 13, 5, SKY); }
        for (i = 0; i < 3; i++) { int lx = (int)(i * 40 - t * 26 + 600) % 150 - 24;
            R(lx, 80 + (i % 2) * 12, 34, 7, BROWN); }
        for (i = 0; i < 5; i++) R(2 + i * 24, 2, 17, 14, DGREEN);
        Ov(58, fy, 6, 5, GREEN); R(55, fy - 5, 3, 3, GREEN); R(61, fy - 5, 3, 3, GREEN);
        R(55, fy - 4, 2, 2, WHITE); R(62, fy - 4, 2, 2, WHITE);
        Ln(52, fy + 2, 48, fy + 6, DGREEN); Ln(64, fy + 2, 68, fy + 6, DGREEN);
        if (((int)(s * 2) & 1)) Txc(100, "HOP!", GREEN);
    }
}

const unsigned char tvmov_nshot[NMOV] = {9, 9, 9, 9, 8, 8, 8, 7, 8, 8, 7, 5, 8, 8, 7, 8};
const int tvmov_count = NMOV;

void tvmov_render(int m, double t, unsigned char *buf, int w, int h)
{
    float cyc;
    int shot;
    if (m < 0 || m >= NMOV) m = 0;
    /* Everything below draws through R(), which clips to W and H, so a frame can only go
       astray if the picture it is handed is itself wrong.  A page fault on 13 Dec was exactly
       that: the clipping was intact in the generated code, and the destination was still far
       outside a 120x109 picture, which means the pointer was bad before we were called.  So
       refuse an implausible one and say so once, rather than write wherever it points. */
    if (!buf || w < 8 || h < 8 || w > 1024 || h > 1024) {
        static int told = 0;
        if (!told) { told = 1; fprintf(stderr, "tv: refusing a bad picture (%p, %dx%d)\n", (void *)buf, w, h); }
        return;
    }
    B = buf; W = w; H = h;
    cyc = fmodf((float)fmod(t, 9600.0), tvmov_nshot[m] * 8.0f); shot = (int)(cyc / 8); cyc -= shot * 8;
    switch (m) {
    case MOV_LIFE: mov_life(shot, cyc, t); break;
    case MOV_HOME: mov_home(shot, cyc, t); break;
    case MOV_SPOOKY: mov_spooky(shot, cyc, t); break;
    case MOV_SHIP: mov_ship(shot, cyc, t); break;
    case MOV_CLAY: mov_clay(shot, cyc, t); break;
    case MOV_ROBOT: mov_robot(shot, cyc, t); break;
    case MOV_SPACE: mov_space(shot, cyc, t); break;
    case MOV_TREASURE: mov_treasure(shot, cyc, t); break;
    case MOV_SNOWMAN: mov_snowman(shot, cyc, t); break;
    case MOV_NATURE: mov_nature(shot, cyc, t); break;
    case MOV_SHOP: mov_shop(shot, cyc, t); break;
    case MOV_YULE: mov_yule(shot, cyc, t); break;
    case MOV_ADS: mov_ads(shot, cyc, t); break;
    case MOV_TOWER: mov_tower(shot, cyc, t); break;
    case MOV_GAMESHOW: mov_gameshow(shot, cyc, t); break;
    default: mov_games(shot, cyc, t); break;
    }
    if (cyc < 0.25f) { int y; for (y = 0; y < H; y += 2) R(0, y, W, 1, K); }      /* a blink between shots */
}
