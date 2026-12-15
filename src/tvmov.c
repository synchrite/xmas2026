/* The TV's movie channels: nine very rough pixel cartoons, each a few shots long, drawn in code
 * straight into the TV's flat picture (120 x 109 or so, sixteen colours).  They are our own
 * doodles "in the manner of" well-loved films: no names, no logos, no dialogue, nothing copied.
 * No artwork on the disk at all; the whole lot is a few kilobytes of drawing calls. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "xmas.h"

/* the channels, in the order they come round on the set */
enum { MOV_LIFE, MOV_HOME, MOV_SPOOKY, MOV_SHIP, MOV_TOYS, MOV_CLAY, MOV_ROBOT, MOV_SPACE, MOV_TREASURE,
       MOV_SLEIGH, MOV_SNOWMAN, MOV_GRUMP, MOV_RNOSE, MOV_GHOST, MOV_PUPPETS, MOV_NATURE, MOV_SHOP,
       MOV_WEATHER, MOV_YULE, MOV_ADS, MOV_KIDSTV, MOV_VARIETY, MOV_TOWER, MOV_SLAP,
       MOV_GAMESHOW, MOV_PARADE, MOV_MOUSECAT, MOV_GAMES, NMOV };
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
    MOV_RNOSE, PURPLE, 190, 150, 255, MOV_RNOSE, SKY, 150, 210, 255, MOV_RNOSE, BROWN, 150, 95, 55,
    MOV_GRUMP, GREEN, 120, 220, 60, MOV_GRUMP, DGREEN, 50, 130, 30, MOV_GRUMP, PURPLE, 190, 60, 190,
    MOV_GHOST, PURPLE, 110, 130, 200, MOV_GHOST, BLUE, 30, 50, 120, MOV_GHOST, SKY, 150, 200, 230,
    MOV_SHOP, PURPLE, 230, 60, 180, MOV_SHOP, SKY, 120, 230, 255, MOV_SHOP, BLUE, 30, 40, 120,
    MOV_VARIETY, PURPLE, 200, 60, 200, MOV_VARIETY, BLUE, 70, 30, 130, MOV_VARIETY, NAVY, 30, 6, 60,
    MOV_TOWER, BLUE, 70, 80, 110, MOV_TOWER, SKY, 170, 190, 220,
    255};

void tvmov_palette(int m, unsigned char *pal, float *level, float *col)
{
    int i;
    const unsigned char *o;
    for (i = 0; i < 16; i++) {
        int r = base_pal[i][0], g = base_pal[i][1], b = base_pal[i][2];
        if (m == MOV_LIFE) r = g = b = (r * 30 + g * 59 + b * 11) / 100;   /* the old film is black and white */
        else if (m == MOV_GHOST) { r = r * 4 / 5; g = g * 4 / 5; b = (b + 40 > 255) ? 255 : b + 40; }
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
static void Burst(int cx, int cy, int r, int n, double t, int c)    /* a ring of flying specks */
{
    int i;
    for (i = 0; i < n; i++) { float a = i * 6.2832f / n + (float)t; R(cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), 2, 2, c); }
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
    int i;
    if (shot == 0) {                    /* a man on a snowy bridge; an angel floats down */
        R(0, 0, W, H, NAVY); Stars(18, LGREY); Sea(82, t, BLUE, GREY);
        R(0, 62, W, 4, DGREY); R(0, 52, W, 1, GREY);
        for (i = 0; i < W; i += 12) { R(i, 52, 1, 10, GREY); Ln(i, 62, i + 12, 30, DGREY); Ln(i + 12, 62, i, 30, DGREY); }
        R(0, 30, W, 2, DGREY);
        Man(52, 62, 18, DGREY, K, SKIN, s > 5.5f, 0); R(48, 43, 8, 1, K); R(50, 41, 4, 2, K);
        { int ay = 8 + (int)(s * 5); if (ay > 36) ay = 36 + (int)(sinf((float)t * 2) * 2);
          Tri(78, ay + 4, 8, 6, WHITE); Tri(90, ay + 4, 8, 6, WHITE); Man(84, ay + 16, 14, WHITE, WHITE, SKIN, 2, 0); R(81, ay - 1, 6, 1, YELLOW); }
    } else if (shot == 1) {             /* running down the main street */
        R(0, 0, W, H, NAVY); Stars(12, LGREY);
        for (i = 0; i < 5; i++) {
            int x = i * 25 - 2, top = 44 - (i & 1) * 9;
            R(x, top, 22, 90 - top, i & 1 ? DGREY : GREY); Tri(x + 11, top - 8, 13, 8, WHITE);
            R(x + 4, top + 8, 5, 6, YELLOW); R(x + 13, top + 8, 5, 6, YELLOW); R(x + 8, 78, 6, 12, K);
        }
        R(0, 88, W, H - 88, LGREY);
        Man((int)(s * 17) - 8, 100, 20, DGREY, K, SKIN, 1, (float)t * 12);
        if (s > 2 && ((int)(s * 3) & 1)) Txc(6, "MERRY CHRISTMAS, EMPORIUM!", WHITE);
    } else if (shot == 2) {             /* home: the bell on the tree rings */
        float sw = sinf((float)t * 8);
        R(0, 0, W, 84, GREY); R(0, 84, W, H - 84, BROWN);
        R(87, 78, 4, 8, K); Tri(89, 22, 22, 22, DGREEN); Tri(89, 38, 26, 22, DGREEN); Tri(89, 54, 30, 26, DGREEN);
        for (i = 0; i < 12; i++) R(70 + hs(i) % 38, 40 + hs(i + 40) % 36, 2, 2, (i & 1) ? YELLOW : WHITE);
        Ci(89 + (int)(sw * 3), 34, 3, YELLOW); R(88 + (int)(sw * 4), 38, 2, 2, K);
        Man(30, 98, 30, DGREY, K, SKIN, 0, 0); Man(47, 98, 27, LGREY, LGREY, SKIN, 0, 0); Man(39, 99, 14, WHITE, GREY, SKIN, 1, 0);
        if (s > 1.5f) { int wy = 26 - (int)((s - 1.5f) * 4); Ln(84, wy - 2, 88, wy, WHITE); Ln(88, wy, 92, wy - 2, WHITE); }
        if (((int)(s * 2) & 1)) Tx(98, 26, "ATTA BOY, CLARENCE!", WHITE);
    } else if (shot == 3) {             /* the school dance: the floor parts over the pool */
        int o = s < 2 ? 0 : (int)((s - 2) * 9), fall = s > 3.4f, fy = 68 + (int)((s - 3.4f) * 20);
        if (o > 30) o = 30;
        if (fy > 94) fy = 94;
        R(0, 0, W, H, DGREY); R(0, 68, W, H - 68, K);
        for (i = 0; i < 7; i++) { R(2 + i * 17, 3, 15, 1, LGREY); Tri(10 + i * 17, 4, 4, 6, i & 1 ? LGREY : GREY); }
        R(10, 22, 30, 18, K); R(12, 24, 26, 14, GREY); R(76, 24, 34, 20, K); R(78, 26, 30, 16, LGREY);
        for (i = 0; i < 5; i++) R(14 + i * 24, 42, 3, 26, GREY);
        R(0, 68, 60 - o, H - 68, BROWN); R(60 + o, 68, 60 - o, H - 68, BROWN);
        R(0, 66, 60 - o, 2, LGREY); R(60 + o, 66, 60 - o, 2, LGREY);
        if (o > 6) for (i = 0; i < 5; i++) R(62 - o, 78 + i * 7, 2 * o - 4, 1, fall && i < 3 ? WHITE : DGREY);
        Man(16, 68, 22, DGREY, K, SKIN, 2, (float)t * 4); Man(30, 68, 20, LGREY, LGREY, SKIN, 1, (float)t * 4 + 2);
        Man(104, 68, 21, DGREY, K, SKIN, 2, (float)t * 4 + 1); Man(92, 68, 19, LGREY, LGREY, SKIN, 1, (float)t * 4);
        if (fall) {
            Man(53, fy, 20, DGREY, K, SKIN, 1, 0); Man(68, fy - 4, 18, LGREY, LGREY, SKIN, 1, 0);
            if (fy >= 94) { for (i = 0; i < 12; i++) R(44 + (int)(hs(i) % 34), 74 + (int)(hs(i + 7) % 16), 2, 2, WHITE);
                if (((int)(s * 3) & 1)) Txc(56, "SPLASH!", WHITE); }
        }
    } else if (shot == 4) {             /* the neighbours empty their pockets onto the table */
        int n = 2 + (int)(s * 2);
        R(0, 0, W, H, DGREY); R(0, 20, W, 2, GREY); R(84, 24, 28, 22, K); R(86, 26, 24, 18, GREY);
        for (i = 0; i < 5; i++) Man(12 + i * 24, 78, 30 + (int)(hs(i) % 5), i & 1 ? GREY : DGREY, K, SKIN, ((int)(t * 2 + i) & 3) ? 0 : 1, 0);
        R(0, 78, W, 7, BROWN); R(0, 85, W, H - 85, DGREY); R(0, 78, W, 1, LGREY);
        R(46, 68, 26, 10, DGREY); Ov(59, 68, 19, 4, DGREY); Ov(59, 67, 15, 3, GREY);
        for (i = 0; i < n && i < 20; i++) Ci(28 + (int)(hs(i * 3) % 62), 72 + (int)(hs(i * 3 + 1) % 5), 2, LGREY);
        if (s > 1) { int cy = 24 + (int)((s * 44)) % 44; Ci(26 + (int)(s * 11) % 70, cy, 2, WHITE); }
        if (s > 4 && ((int)(s * 2) & 1)) Txc(98, "MARY DID IT, GEORGE!", WHITE);
    } else if (shot == 5) {             /* a stone at the window of the big empty house */
        int fly = s > 2 && s < 3.2f, hit = s > 3.2f, px = 30 + (int)((s - 2) * 46);
        R(0, 0, W, H, NAVY); Stars(20, LGREY); Ci(22, 16, 8, LGREY);
        R(58, 26, 56, 62, DGREY); Tri(86, 10, 32, 17, GREY); R(56, 24, 60, 3, GREY);
        for (i = 0; i < 6; i++) { int wx = 64 + (i % 3) * 18, wy = 32 + (i / 3) * 24;
            R(wx, wy, 12, 16, K); if (!(hit && i == 1)) { R(wx + 5, wy, 2, 16, GREY); R(wx, wy + 7, 12, 2, GREY); } }
        R(0, 86, W, H - 86, LGREY);
        Man(16, 92, 24, DGREY, K, SKIN, fly || hit ? 1 : 0, 0); Man(30, 92, 22, LGREY, LGREY, SKIN, 2, 0);
        if (fly) R(px, 44 - (int)(sinf((s - 2) / 1.2f * 3.14f) * 12), 2, 2, WHITE);
        if (hit) { for (i = 0; i < 7; i++) R(78 + (int)(hs(i) % 14), 30 + (int)(hs(i + 4) % 20), 2, 1, WHITE);
            if (((int)(s * 3) & 1)) Txc(100, "A MILLION DOLLARS!", WHITE); }
    } else if (shot == 6) {             /* everyone wants their money at once */
        R(0, 0, W, H, GREY); R(0, 0, W, 16, DGREY);
        R(0, 54, W, 10, BROWN); R(0, 64, W, 4, DGREY);
        for (i = 0; i < 5; i++) { R(6 + i * 24, 20, 16, 34, DGREY); R(9 + i * 24, 24, 10, 22, K); R(9 + i * 24, 30, 10, 2, GREY); }
        for (i = 0; i < 8; i++) { int cx = 4 + i * 15, up = ((int)(t * 3) + i) & 1;
            Man(cx, 100, 24 + (int)(hs(i) % 6), i & 1 ? DGREY : K, K, SKIN, up ? 1 : 2, 0);
            if (up) R(cx + 4, 64, 6, 4, LGREY); }
        Man(96, 54, 22, LGREY, LGREY, SKIN, 2, 0);
        for (i = 0; i < 7; i++) Ci(84 + (int)(hs(i) % 26), 48 + (int)(hs(i + 3) % 6), 2, LGREY);
        if (((int)(s * 2) & 1)) Txc(6, "THE MONEY'S NOT HERE", WHITE);
    } else if (shot == 7) {             /* the boy through the ice, and a hand in after him */
        int pull = s > 3.6f;
        R(0, 0, W, 60, NAVY); Stars(14, LGREY); R(0, 60, W, H - 60, LGREY);
        Hill(64, 4, LGREY);
        for (i = 0; i < 5; i++) { Tri(10 + i * 26, 30, 8, 26, DGREY); R(9 + i * 26, 54, 3, 4, K); }
        R(40, 76, 44, 30, DGREY); for (i = 0; i < 9; i++) R(38 + (int)(hs(i) % 48), 74 + (int)(hs(i + 2) % 30), 4, 2, GREY);
        if (!pull) { Ci(60, 84, 5, SKIN); R(56, 78, 3, 7, K); R(64, 78, 3, 7, K);
            for (i = 0; i < 7; i++) R(50 + (int)(hs(i) % 22), 78 + (int)(hs(i + 5) % 10), 2, 2, WHITE); }
        else { Man(50, 88, 18, DGREY, K, SKIN, 1, 0); Man(68, 86, 14, GREY, K, SKIN, 1, 0); }
        Man(16, 72, 22, K, K, SKIN, 2, 0);
        if (((int)(s * 2) & 1)) Txc(6, pull ? "GOT YOU!" : "HOLD ON!", WHITE);
    } else {                            /* the wings arrive: a ring of light over the tree */
        int wy = 72 - (int)(s * 8), r = 10 + (int)(s * 3);
        if (wy < 14) wy = 14;
        R(0, 0, W, 86, GREY); R(0, 86, W, H - 86, BROWN);
        Tree(22, 90, 46, t, 1); Crowd(98, 5, 15, t);
        Tri(68, wy, 10, 12, WHITE); Tri(90, wy, 10, 12, WHITE); R(77, wy + 3, 4, 10, LGREY);
        for (i = 0; i < 14; i++) { float a2 = i * 0.449f + (float)t * 1.5f;
            R(79 + (int)(cosf(a2) * r), wy + 7 + (int)(sinf(a2) * r * 3 / 5), 2, 2, i & 1 ? WHITE : LGREY); }
        if (s > 3 && ((int)(s * 2) & 1)) Txc(100, "NO MAN IS A FAILURE", WHITE);
    }
    Snow(t, shot == 2 || shot == 3 || shot == 4 || shot == 6 ? 0 : 26, WHITE);
}

/* ---- 1: the kid left at home ---- */
static void mov_home(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* two burglars creep up on the house */
        R(0, 0, W, H, NAVY); Stars(16, LGREY); R(0, 86, W, H - 86, WHITE);
        R(34, 42, 62, 44, RED); Tri(65, 22, 38, 20, DGREY); R(27, 40, 77, 3, WHITE);
        for (i = 0; i < 4; i++) R(40 + (i & 1) * 38, 48 + (i >> 1) * 18, 10, 9, YELLOW);
        R(60, 66, 10, 20, BROWN); Ci(65, 72, 2, GREEN);
        R(0, 76, 20, 10, LGREY); R(14, 79, 5, 4, SKY); Ci(4, 87, 2, K); Ci(15, 87, 2, K);
        Man(14 + (int)(s * 3), 96, 20, K, K, SKIN, 0, (float)t * 5); Man(6 + (int)(s * 3), 98, 13, DGREY, K, SKIN, 0, (float)t * 5 + 2);
        Snow(t, 24, WHITE);
    } else if (shot == 1) {             /* hands on cheeks */
        int o = s > 1 ? 3 + ((int)(t * 10) & 1) : 1;
        R(0, 0, W, H, SKY); R(24, 6, 72, 80, LGREY); R(28, 10, 64, 72, WHITE); R(0, 88, W, H - 88, BLUE);
        R(48, 76, 24, 20, RED);
        Ci(60, 50, 17, SKIN); R(44, 30, 32, 9, YELLOW); R(46, 27, 26, 4, YELLOW);
        R(52, 45, 3, 3 + (s > 1), K); R(65, 45, 3, 3 + (s > 1), K); Ci(60, 58, o, K);
        Ci(43, 55, 5, SKIN); Ci(77, 55, 5, SKIN); R(39, 60, 8, 22, RED); R(73, 60, 8, 22, RED);
        if (s > 1 && ((int)(s * 4) & 1)) Txc(98, "AAAAH!", YELLOW);
    } else if (shot == 2) {             /* the paint can on the stairs */
        float a = s < 3.6f ? -0.9f : -0.9f + (s - 3.6f) * 3.2f;
        int cx, cy, bx, by, hit = s > 4.1f;
        if (a > 0.8f) a = 0.8f * cosf((s - 4.13f) * 2);
        R(0, 0, W, H, ORANGE);
        for (i = 0; i < 8; i++) R(i * 15, 42 + i * 8, 15, H, i & 1 ? BROWN : DGREY);
        Man(8, 42, 12, RED, BLUE, SKIN, 1, 0);
        cx = 52 + (int)(sinf(a) * 46); cy = (int)(cosf(a) * 46);
        Ln(52, 0, cx, cy, LGREY); R(cx - 4, cy, 8, 8, LGREY); R(cx - 4, cy + 2, 8, 2, RED);
        bx = hit ? 62 + (int)((s - 4.1f) * 14) : 112 - (int)(s * 12); if (bx > 112) bx = 112;
        by = 42 + (bx / 15) * 8;
        if (hit) { R(bx - 9, by - 4, 18, 4, K); R(bx + 9, by - 5, 5, 5, SKIN); } else Man(bx, by, 22, K, K, SKIN, 0, (float)t * 7);
        if (hit && s < 6) Txc(8, "THIRSTY FOR MORE?", WHITE);
    } else if (shot == 3) {             /* out of the front door on a sledge */
        int x = (int)(s * 16) - 10, y = 30 + (int)(s * 9);
        if (y > 86) y = 86;
        R(0, 0, W, H, SKY); R(0, 84, W, H - 84, WHITE);
        R(0, 0, 54, 86, RED); for (i = 0; i < 6; i++) R(4 + (i % 3) * 17, 8 + (i / 3) * 30, 11, 14, YELLOW);
        R(40, 44, 20, 42, BROWN); R(44, 48, 12, 30, DGREY); R(57, 62, 2, 2, YELLOW);
        for (i = 0; i < 5; i++) { R(58 + i * 13, 70 - i * 2, 13, 3, LGREY); R(58 + i * 13, 73 - i * 2, 3, 12, GREY); }
        R(70, 24, 46, 12, DGREEN); for (i = 0; i < 7; i++) R(72 + i * 6, 22, 3, 3, i & 1 ? RED : YELLOW);
        R(x - 7, y, 16, 2, BROWN); Ln(x - 7, y + 2, x + 9, y + 2, DGREY);
        Man(x, y, 18, RED, BLUE, SKIN, 1, 0); R(x - 4, y - 24, 9, 3, YELLOW);
        for (i = 0; i < 8; i++) R(x - 9 - (int)(hs(i + (int)(s * 9)) % 20), y - (int)(hs(i * 3) % 7), 2, 2, WHITE);
        if (s > 2 && ((int)(s * 3) & 1)) Txc(8, "WHOOOA!", WHITE);
    } else if (shot == 4) {             /* an enormous sundae in front of the television */
        int sc = 4 + (int)(s * 1.2f), mouth = ((int)(t * 3) & 1);
        R(0, 0, W, H, BROWN); R(0, 62, W, H - 62, RED);
        R(4, 10, 46, 38, DGREY); R(8, 14, 38, 30, SKY); R(14, 20, 10, 10, WHITE); R(30, 26, 12, 12, YELLOW);
        R(20, 48, 14, 4, DGREY);
        R(62, 26, 44, 36, DGREY); R(66, 30, 36, 28, LGREY);
        Man(74, 92, 34, RED, BLUE, SKIN, 1, 0);
        Ci(74, 64, 7, SKIN); R(71, 62, 2, 2, K); R(76, 62, 2, 2, K); R(72, 67, 5, 1 + mouth * 2, K);
        R(86, 70, 16, 24, SKY); TriD(94, 94, 8, 10, SKY);
        for (i = 0; i < sc && i < 9; i++) Ci(94 - (i & 1) * 5 + (i & 2) * 3, 68 - i * 5, 5, i % 3 == 0 ? WHITE : i % 3 == 1 ? BROWN : RED);
        Ci(94, 68 - sc * 5, 2, RED);
        if (((int)(s * 2) & 1)) Txc(100, "YA FILTHY ANIMAL!", WHITE);
    } else if (shot == 5) {             /* the little cars on the floor, and up go the feet */
        int slip = s > 3, fy = slip ? 86 - (int)(sinf((s - 3) * 2.2f) * 26) : 86;
        if (fy > 96) fy = 96;
        R(0, 0, W, H, NAVY); R(0, 70, W, H - 70, BROWN);
        R(0, 10, W, 2, DGREY); for (i = 0; i < 4; i++) { R(6 + i * 32, 12, 20, 30, DGREY); R(9 + i * 32, 15, 14, 24, BLUE); }
        for (i = 0; i < 9; i++) { int cx = 8 + i * 13, cy = 76 + (int)(hs(i) % 24);
            R(cx, cy, 8, 4, (int)(hs(i + 2) % 5) + RED); Ci(cx + 1, cy + 4, 1, K); Ci(cx + 6, cy + 4, 1, K); }
        if (!slip) Man(60, 86, 30, K, K, SKIN, 0, (float)t * 8);
        else {
            R(48, fy - 6, 26, 8, K); R(44, fy - 8, 6, 5, SKIN);
            Ln(76, fy - 4, 86, fy - 16, K); Ln(80, fy - 4, 90, fy - 14, K); R(85, fy - 20, 6, 5, DGREY); R(89, fy - 18, 6, 5, DGREY);
            for (i = 0; i < 6; i++) R(40 + (int)(hs(i) % 50), fy - 24 + (int)(hs(i + 3) % 10), 2, 2, YELLOW);
            if (((int)(s * 3) & 1)) Txc(10, "YEOW!", YELLOW);
        }
    } else if (shot == 6) {             /* a toy spider lands where nobody wants one */
        int drop = s > 2.6f, sy = drop ? 20 + (int)((s - 2.6f) * 26) : 14;
        if (sy > 58) sy = 58;
        R(0, 0, W, H, NAVY); R(0, 90, W, H - 90, BROWN);
        R(0, 0, W, 10, DGREY); R(76, 24, 40, 66, DGREY); R(80, 28, 32, 30, NAVY);
        Man(50, 100, 34, K, K, SKIN, drop && sy > 40 ? 1 : 0, 0);
        Ci(50, 70, 9, SKIN); R(46, 66, 3, 3, K); R(53, 66, 3, 3, K);
        if (drop && sy > 48) { Ov(50, 72, 5, 4, K); R(44, 62, 13, 2, K); }
        Ln(50, 0, 50, sy - 6, LGREY);
        { int ex = 50; Ov(ex, sy, 6, 4, K);
          for (i = 0; i < 4; i++) { Ln(ex - 5, sy - 1, ex - 12, sy - 6 + i * 4, K); Ln(ex + 5, sy - 1, ex + 12, sy - 6 + i * 4, K); }
          R(ex - 3, sy - 2, 2, 2, RED); R(ex + 1, sy - 2, 2, 2, RED); }
        Man(96, 100, 22, RED, BLUE, SKIN, 1, 0);
        if (drop && sy >= 58 && ((int)(s * 3) & 1)) Txc(8, "AAAARGH!", WHITE);
    } else if (shot == 7) {             /* the old neighbour, at the back of the church */
        R(0, 0, W, H, PURPLE); R(0, 92, W, H - 92, BROWN);
        for (i = 0; i < 3; i++) { int wx = 8 + i * 40; R(wx, 6, 26, 50, NAVY); Tri(wx + 13, 0, 13, 8, NAVY);
            R(wx + 4, 12, 7, 18, i & 1 ? RED : SKY); R(wx + 15, 12, 7, 18, i & 1 ? YELLOW : GREEN);
            R(wx + 4, 34, 18, 16, i & 1 ? GREEN : ORANGE); }
        for (i = 0; i < 3; i++) { R(4, 62 + i * 14, W - 8, 5, BROWN); R(4, 67 + i * 14, W - 8, 2, DGREY); }
        Man(24, 76, 22, DGREY, DGREY, SKIN, 0, 0); R(18, 56, 13, 4, LGREY);
        Man(44, 90, 20, RED, BLUE, SKIN, 0, 0);
        for (i = 0; i < 9; i++) { float u = fmodf((float)t * 0.5f + i * 0.11f, 1);
            R(70 + i * 5, 58 - (int)(u * 44), 2, 5, WHITE); R(72 + i * 5, 56 - (int)(u * 44), 3, 2, WHITE); }
        for (i = 0; i < 6; i++) R(84 + (i % 3) * 8, 70 + (i / 3) * 10, 3, 7, YELLOW);
        if (((int)(s * 2) & 1)) Txc(100, "SINGING", WHITE);
    } else {                            /* the pair of them swinging from a rope outside */
        float a = sinf((float)t * 2.2f) * 0.6f;
        int rx = 60 + (int)(sinf(a) * 36), ry = 20 + (int)(cosf(a) * 36);
        R(0, 0, W, H, NAVY); Stars(14, LGREY); R(0, 92, W, H - 92, WHITE);
        R(0, 0, 30, 92, DGREY); for (i = 0; i < 4; i++) R(4, 10 + i * 22, 20, 14, SKY);
        R(90, 0, 30, 92, BROWN); for (i = 0; i < 4; i++) R(96, 12 + i * 22, 18, 14, i == 1 ? YELLOW : DGREY);
        R(28, 18, 64, 2, LGREY);
        Ln(60, 20, rx, ry, LGREY);
        Man(rx, ry + 22, 18, K, K, SKIN, 1, 0); Man(rx + 2, ry + 36, 15, DGREY, K, SKIN, 1, 0);
        Ln(rx - 1, ry + 22, rx + 2, ry + 22, LGREY);
        R(96, 34, 18, 14, YELLOW); Ci(104, 41, 4, SKIN); R(102, 39, 1, 1, K); R(106, 39, 1, 1, K); R(102, 43, 5, 1, K);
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
    int i;
    if (shot == 0) {                    /* the van on the night road */
        int bob = (int)(sinf((float)t * 9) * 1);
        R(0, 0, W, H, NAVY); Stars(14, LGREY); Ci(96, 17, 9, YELLOW); Ci(92, 15, 2, ORANGE);
        Tri(18, 40, 40, 44, DGREEN); R(10, 22, 16, 22, K); Tri(18, 12, 10, 10, K); R(15, 28, 4, 5, YELLOW);
        R(0, 82, W, H - 82, DGREEN); R(0, 90, W, 12, DGREY);
        for (i = 0; i < 6; i++) R((i * 24 - (int)(t * 50) % 24 + 24) % 144 - 12, 95, 10, 1, YELLOW);
        for (i = 0; i < 3; i++) {
            int x = (i * 55 - (int)(t * 30) % 165 + 330) % 165 - 20;
            R(x, 58, 2, 26, K); Ln(x, 64, x - 7, 54, K); Ln(x + 1, 62, x + 8, 50, K); Ln(x - 4, 59, x - 5, 51, K);
        }
        R(40, 70 + bob, 42, 10, SKY); R(40, 80 + bob, 42, 7, GREEN); R(70, 72 + bob, 9, 6, WHITE);
        Ci(54, 78 + bob, 3, ORANGE); R(53, 77 + bob, 2, 2, YELLOW); Ci(49, 89, 3, K); Ci(73, 89, 3, K); R(82, 82 + bob, 2, 2, YELLOW);
        for (i = 0; i < 3; i++) Bird(30 + i * 28 + (int)(sinf((float)t + i) * 6), 30 + i * 7, t, K);
    } else if (shot == 1) {             /* the corridor chase, there and back again */
        int back = s > 4, x = back ? 130 - (int)((s - 4) * 38) : (int)(s * 38) - 20;
        R(0, 0, W, 86, PURPLE); R(0, 86, W, H - 86, BROWN);
        for (i = 0; i < 4; i++) { R(8 + i * 28, 36, 16, 50, BROWN); R(10 + i * 28, 38, 12, 20, DGREY); R(21 + i * 28, 62, 2, 2, YELLOW); }
        if (!back) { Ghost(x - 30, 98, t); Man(x, 98, 24, GREEN, BROWN, SKIN, 1, (float)t * 14); Dog(x + 16, 100, (float)t * 14); }
        else { Ghost(x - 26, 98, t); Dog(x + 10, 100, (float)t * 14); Man(x + 30, 98, 24, GREEN, BROWN, SKIN, 2, (float)t * 14); }
    } else if (shot == 2) {             /* the unmasking */
        int up = s > 3.5f ? (int)((s - 3.5f) * 30) : 0;
        R(0, 0, W, 86, PURPLE); R(0, 86, W, H - 86, BROWN);
        Man(14, 100, 22, BLUE, BLUE, SKIN, 0, 0); Man(25, 100, 20, PURPLE, PURPLE, SKIN, 0, 0); Man(36, 100, 18, ORANGE, RED, SKIN, s > 3.5f, 0);
        Man(47, 100, 22, GREEN, BROWN, SKIN, s > 3.5f, 0); Dog(60, 102, 0);
        if (up) { Man(92, 100, 30, GREY, DGREY, SKIN, 0, 0); R(89, 76, 6, 1, K); }
        if (up < 60) Ghost(92, 98 - up, up ? 0 : t);
        if (s > 4.5f) Txc(8, "JINKIES!", YELLOW); else if (((int)(s * 2) & 1)) Txc(8, "YOU MEDDLING KIDS!", WHITE);
    } else if (shot == 3) {             /* a sandwich taller than the dog */
        int n = 3 + (int)(s), bite = s > 5;
        R(0, 0, W, 80, YELLOW); R(0, 80, W, H - 80, BROWN); R(0, 78, W, 3, DGREY);
        for (i = 0; i < 3; i++) { R(6 + i * 40, 10, 30, 22, LGREY); R(9 + i * 40, 13, 24, 16, GREY); }
        for (i = 0; i < n && i < 10; i++) {
            int ly = 76 - i * 7, c = i % 4 == 0 ? BROWN : i % 4 == 1 ? GREEN : i % 4 == 2 ? RED : ORANGE;
            R(40 - (i & 1), ly, 34, 6, c); R(40 - (i & 1), ly, 34, 1, i & 1 ? YELLOW : WHITE);
        }
        R(38, 76 - n * 7 - 5, 38, 6, BROWN);
        if (bite) { Ci(76, 76 - n * 7, 10, YELLOW); Ci(70, 70, 7, YELLOW); }
        Dog(96, 92, (float)t * 4); Man(16, 96, 24, GREEN, BROWN, SKIN, 1, 0);
        if (bite && ((int)(s * 3) & 1)) Txc(8, "CHOMP!", BROWN);
    } else if (shot == 4) {             /* the trap: a crate, a stick and a long rope */
        int drop = s > 4.6f, cy = drop ? 60 + (int)((s - 4.6f) * 80) : 44, gx = 86 - (int)(s * 9);
        if (cy > 74) cy = 74;
        R(0, 0, W, 86, NAVY); R(0, 86, W, H - 86, DGREEN); Stars(12, LGREY);
        for (i = 0; i < 4; i++) { R(4 + i * 34, 52, 5, 34, BROWN); Ci(6 + i * 34, 48, 9, DGREEN); }
        R(44, cy - 20, 30, 20, BROWN); Fr(44, cy - 20, 30, 20, DGREY); R(44, cy - 11, 30, 2, DGREY);
        if (!drop) { R(58, cy + 1, 2, 16, BROWN); Ln(60, cy + 2, 108, 76, LGREY); R(50, 80, 14, 6, YELLOW); }
        if (gx > 44 && gx < 80 && !drop) Ghost(gx, 86, t);
        else if (!drop) Ghost(gx, 86, t);
        if (drop) { for (i = 0; i < 8; i++) R(40 + (int)(hs(i) % 40), cy + (int)(hs(i + 5) % 8), 2, 2, LGREY);
            if (((int)(s * 3) & 1)) Txc(16, "GOTCHA!", YELLOW); }
        Man(104, 86, 22, GREEN, BROWN, SKIN, drop ? 1 : 0, 0); Dog(94, 88, drop ? 0 : (float)t * 3);
    } else if (shot == 5) {             /* splitting up at the signpost */
        int go = s > 4;
        R(0, 0, W, 84, PURPLE); R(0, 84, W, H - 84, BROWN);
        for (i = 0; i < 3; i++) { R(2 + i * 44, 30, 32, 54, DGREY); R(6 + i * 44, 34, 24, 40, K);
            if (go && i != 1) R(6 + i * 44, 34, 24, 40, NAVY); }
        R(58, 30, 4, 54, BROWN); R(40, 34, 22, 5, LGREY); R(60, 42, 22, 5, LGREY);
        Tri(44, 36, 2, 3, K); Tri(78, 44, 2, 3, K);
        if (!go) { Man(20, 100, 22, BLUE, BLUE, SKIN, 2, 0); Man(34, 100, 20, PURPLE, PURPLE, SKIN, 2, 0);
            Man(74, 100, 20, ORANGE, RED, SKIN, 1, 0); Man(88, 100, 22, GREEN, BROWN, SKIN, 0, 0); Dog(102, 102, 0); }
        else { Man(10, 100, 22, BLUE, BLUE, SKIN, 0, (float)t * 12); Man(22, 100, 20, PURPLE, PURPLE, SKIN, 0, (float)t * 12 + 1);
            Man(96, 100, 20, ORANGE, RED, SKIN, 1, (float)t * 12); Man(108, 100, 22, GREEN, BROWN, SKIN, 1, (float)t * 12 + 2);
            Dog(60, 102, (float)t * 10); }
        if (((int)(s * 2) & 1)) Txc(8, go ? "LET'S SPLIT UP, GANG!" : "WHICH WAY?", YELLOW);
    } else if (shot == 6) {             /* the bubbling laboratory */
        R(0, 0, W, 86, DGREEN); R(0, 86, W, H - 86, DGREY);
        for (i = 0; i < 4; i++) { R(4 + i * 31, 10, 24, 30, K); R(7 + i * 31, 13, 18, 24, GREEN);
            for (shot = 0; shot < 3; shot++) R(9 + i * 31 + shot * 6, 16 + ((int)(t * 4) + shot) % 3 * 6, 4, 4, YELLOW); }
        shot = 6;
        R(0, 44, W, 5, DGREY);
        for (i = 0; i < 5; i++) { int fx = 10 + i * 24, fh = 10 + (int)(hs(i) % 10);
            R(fx, 86 - fh, 11, fh, i & 1 ? PURPLE : GREEN); R(fx + 4, 86 - fh - 8, 3, 8, LGREY);
            R(fx + (int)(hs(i + (int)(t * 6)) % 8), 86 - fh - 10, 2, 2, i & 1 ? PURPLE : GREEN); }
        Ghost(96, 86, t);
        Man(16, 102, 22, GREEN, BROWN, SKIN, 1, 0); Dog(32, 104, (float)t * 10);
        if (((int)(s * 2) & 1)) Txc(6, "BUBBLE BUBBLE", GREEN);
    } else if (shot == 7) {             /* out on the black water in a little boat */
        int x = 20 + (int)(sinf((float)t * 0.7f) * 10), up = s > 4;
        R(0, 0, W, 70, NAVY); Stars(18, LGREY); Ci(94, 18, 9, LGREY);
        for (i = 0; i < 5; i++) { R(2 + i * 27, 40, 5, 30, K); Ov(4 + i * 27, 38, 13, 6, K); }
        Sea(70, t, BLUE, SKY);
        R(x, 82, 34, 8, BROWN); TriD(x + 17, 90, 15, 5, BROWN);
        Man(x + 8, 82, 16, GREEN, BROWN, SKIN, up ? 1 : 0, 0); Man(x + 22, 82, 14, ORANGE, RED, SKIN, up ? 1 : 0, 0);
        Ln(x + 4, 84, x - 6, 92, BROWN); Ln(x + 30, 84, x + 40, 92, BROWN);
        if (up) { int gx = x + 54; Ov(gx, 84, 8, 7, DGREEN); R(gx - 4, 76, 3, 3, YELLOW); R(gx + 2, 76, 3, 3, YELLOW);
            for (i = 0; i < 4; i++) Ln(gx - 6 + i * 4, 80, gx - 8 + i * 5, 72, DGREEN);
            for (i = 0; i < 8; i++) R(gx - 10 + (int)(hs(i) % 22), 86 + (int)(hs(i + 2) % 8), 2, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, up ? "PADDLE! PADDLE!" : "QUIET NOW", WHITE);
    } else {                            /* the suit of armour walks off by itself */
        int step = (int)(s * 6) % 2, ax = 30 + (int)(s * 4);
        R(0, 0, W, 84, DGREY); R(0, 84, W, H - 84, BROWN);
        for (i = 0; i < 5; i++) { R(2 + i * 24, 20, 18, 26, BROWN); R(5 + i * 24, 23, 12, 20, i & 1 ? PURPLE : NAVY); }
        R(0, 46, W, 2, BROWN);
        R(ax - 6, 54, 13, 20, LGREY); R(ax - 5, 44, 11, 11, LGREY); R(ax - 3, 48, 7, 3, K);
        Tri(ax, 38, 5, 7, LGREY); R(ax - 8, 56, 3, 14 + step * 2, GREY); R(ax + 6, 56, 3, 14 - step * 2, GREY);
        R(ax - 5, 74, 4, 10 + step, GREY); R(ax + 2, 74, 4, 10 - step, GREY);
        Ln(ax + 10, 54, ax + 10, 76, LGREY); Tri(ax + 10, 46, 4, 9, LGREY);
        Man(96, 98, 24, GREEN, BROWN, SKIN, 1, (float)t * 14); Dog(80, 100, (float)t * 14);
        if (((int)(s * 3) & 1)) Txc(10, "ZOINKS!", WHITE);
    }
}

/* ---- 3: the great ship ---- */
static void Ship(int x, int y, float tilt)
{
    int c;
    for (c = 0; c < 80; c++) {
        int yo = y + (int)(tilt * (c - 40)), hh = c > 70 ? 80 - c : c < 4 ? 6 + c : 10;
        R(x + c, yo, 1, hh, K); if (hh > 8) R(x + c, yo + 8, 1, hh - 8, RED);
        if (c >= 10 && c < 66) R(x + c, yo - 5, 1, 5, WHITE);
        if ((c & 3) == 0 && c < 70) R(x + c, yo + 3, 1, 1, YELLOW);
        if (c >= 14 && c < 62 && (c - 14) % 14 < 5) { R(x + c, yo - 15, 1, 10, ORANGE); R(x + c, yo - 15, 1, 2, K); }
    }
}
static void mov_ship(int shot, float s, double t)
{
    int i, k;
    if (shot == 0) {                    /* steaming along at night */
        int x = (int)(s * 3) + 4;
        R(0, 0, W, H, NAVY); Stars(26, WHITE);
        for (i = 0; i < 4; i++) for (k = 0; k < 3; k++) Ci(x + 14 + i * 14 - k * 6 - (int)(fmodf((float)t * 6, 6)), 44 - k * 4, 2 + k, DGREY);
        Ship(x, 66, 0); Sea(76, t, BLUE, SKY);
    } else if (shot == 1) {             /* on the bow at sunset */
        R(0, 0, W, 30, RED); R(0, 30, W, 22, ORANGE); R(0, 52, W, 30, YELLOW); Ci(84, 80, 13, WHITE); Sea(80, t, BLUE, ORANGE);
        for (i = 0; i < 46; i++) R(0, 109 - i, 78 - i / 2 + (i > 40 ? (i - 40) * 3 : 0), 1, K);
        Ln(0, 58, 74, 62, LGREY); for (i = 0; i < 74; i += 8) Ln(i, 58 + i / 18, i, 64 + i / 18, LGREY);
        Man(66, 64, 17, DGREY, K, SKIN, 2, 0); Man(71, 64, 15, RED, RED, SKIN, 2, 0);
        Ln(69, 50, 64 + (int)(sinf((float)t * 7) * 1), 53, ORANGE);
        Bird(96, 22, t, K); Bird(106, 30, t, K); Bird(88, 34, t, K);
    } else if (shot == 2) {             /* the iceberg */
        float tilt = s > 3 ? (s - 3) * 0.06f : 0;
        int x = s < 3 ? (int)(s * 8) - 30 : -6, y = 66 + (s > 3 ? (int)((s - 3) * 2.5f) : 0);
        R(0, 0, W, H, NAVY); Stars(26, WHITE);
        Tri(98, 30, 22, 50, WHITE); Tri(104, 44, 12, 36, SKY); Tri(84, 56, 10, 24, LGREY);
        Ship(x, y, tilt); Sea(76, t, BLUE, SKY);
        if (s > 3.5f) { int bx = 20 + (int)((s - 3.5f) * 3), bb = (int)(sinf((float)t * 3) * 1.5f);
            R(bx, 82 + bb, 16, 4, BROWN); Man(bx + 5, 82 + bb, 8, RED, RED, SKIN, 1, 0); Man(bx + 11, 82 + bb, 8, DGREY, DGREY, SKIN, 0, 0); }
        if (s > 5 && ((int)(s * 3) & 1)) Txc(96, "ICEBERG, RIGHT AHEAD!", WHITE);
    } else if (shot == 3) {             /* the little band plays on, deck or no deck */
        float tl = s * 0.016f;
        int o = (int)(s * 2.4f);
        R(0, 0, W, H, NAVY); Stars(22, WHITE);
        for (i = 0; i < W; i++) R(i, 72 + (int)(tl * (i - 60)), 1, H, BROWN);
        for (i = 0; i < 7; i++) R(i * 18, 66 + (int)(tl * (i * 18 - 60)), 2, 7, LGREY);
        for (i = 0; i < 4; i++) {
            int mx = 26 + i * 20, my = 72 + (int)(tl * (mx - 60)) - o / 3;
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
        R(0, 0, W, H, BROWN); R(0, 0, W, 16, DGREY);
        for (i = 0; i < 5; i++) { R(10 + i * 24, 16, 6, 60, YELLOW); R(8 + i * 24, 12, 10, 5, LGREY); }
        for (i = 0; i < 9; i++) R(30 - i * 2, 60 + i * 5, 60 + i * 4, 5, LGREY);
        R(44, 20, 32, 30, DGREY); R(47, 23, 26, 24, NAVY); Ci(60, 34, 6, YELLOW);
        for (i = 0; i < 3; i++) Man(26 + i * 28, wl - 2 - i * 2, 20, i == 1 ? RED : DGREY, K, SKIN, 1, 0);
        R(0, wl, W, H - wl, BLUE);
        for (i = 0; i < W; i += 3) R(i, wl + (int)(sinf(i * 0.4f + (float)t * 4) * 1.5f), 3, 2, SKY);
        for (i = 0; i < 7; i++) R((int)(hs(i) % 110), wl + 4 + (int)(hs(i + 4) % 14), 3, 2, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "UP! UP!", WHITE);
    } else if (shot == 5) {             /* a lifeboat going down past the hull */
        int by = 20 + (int)(s * 9);
        R(0, 0, W, H, NAVY); Stars(16, WHITE);
        R(0, 0, 56, H, K); R(52, 0, 4, H, DGREY);
        for (i = 0; i < 9; i++) { R(16 + (i & 1) * 20, 6 + i * 11, 9, 7, YELLOW); }
        Ln(56, 10, 86, 10, DGREY); R(84, 8, 4, 5, DGREY);
        Ln(78, 12, 78, by, LGREY); Ln(94, 12, 94, by, LGREY);
        R(72, by, 28, 9, BROWN); TriD(86, by + 9, 13, 6, BROWN); R(72, by, 28, 2, LGREY);
        for (i = 0; i < 4; i++) Man(77 + i * 6, by + 2, 11, i & 1 ? RED : DGREY, K, SKIN, i == 3 ? 1 : 0, 0);
        Sea(96, t, BLUE, SKY);
        Snow(t, 12, WHITE);
        if (s > 4 && ((int)(s * 2) & 1)) Txc(100, "WOMEN AND CHILDREN FIRST", WHITE);
    } else if (shot == 6) {             /* down a corridor with the water coming after them */
        int wl = 100 - (int)(s * 7), x = 90 - (int)(s * 9);
        R(0, 0, W, H, BROWN);
        for (i = 0; i < 5; i++) { R(4 + i * 24, 20, 15, 46, DGREY); R(6 + i * 24, 23, 11, 20, K);
            R(16 + i * 24, 46, 2, 2, YELLOW); }
        R(0, 14, W, 4, DGREY); for (i = 0; i < 6; i++) Ci(10 + i * 20, 12, 3, YELLOW);
        R(0, 66, W, 6, DGREY);
        Man(x, 92, 26, RED, DGREY, SKIN, 1, (float)t * 14); Man(x + 14, 92, 24, LGREY, LGREY, SKIN, 1, (float)t * 14 + 2);
        R(0, wl, W, H - wl, BLUE);
        for (i = 0; i < W; i += 3) R(i, wl + (int)(sinf(i * 0.5f + (float)t * 6) * 2), 3, 3, SKY);
        for (i = 0; i < 9; i++) R((int)(hs(i) % 110), wl + 3 + (int)(hs(i + 3) % 10), 3, 2, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "THIS WAY!", WHITE);
    } else if (shot == 7) {             /* morning, and a boat comes looking */
        int x = -30 + (int)(s * 11);
        R(0, 0, W, 36, PURPLE); R(0, 36, W, 16, ORANGE); R(0, 52, W, 12, YELLOW);
        Ci(94, 60, 12, WHITE);
        Sea(64, t, BLUE, ORANGE);
        for (i = 0; i < 6; i++) { int fx = 10 + i * 20, fy = 72 + (i & 1) * 8; R(fx, fy, 9, 3, WHITE); }
        R(x, 74, 30, 8, DGREY); TriD(x + 15, 82, 13, 5, DGREY); R(x + 6, 66, 4, 9, DGREY);
        for (i = 0; i < 3; i++) Man(x + 8 + i * 8, 74, 12, i == 1 ? RED : K, K, SKIN, 2, 0);
        { int rx = 86; R(rx - 7, 86, 15, 4, WHITE); Ci(rx, 88, 6, WHITE); Ci(rx, 88, 3, BLUE);
          Man(rx + 12, 90, 12, RED, RED, SKIN, 1, 0); }
        for (i = 0; i < 4; i++) Bird(20 + i * 24, 20 + (i & 1) * 8, t, K);
        if (((int)(s * 2) & 1)) Txc(6, "I'LL NEVER LET GO", WHITE);
    } else {                            /* leaving the dock, streamers and waving */
        int x = (int)(s * 5);
        R(0, 0, W, 56, SKY); R(0, 56, W, 24, LGREY);
        for (i = 0; i < 6; i++) { R(2 + i * 21, 30 + (i & 1) * 8, 17, 26, GREY); R(5 + i * 21, 34 + (i & 1) * 8, 4, 5, NAVY); }
        Ship(x + 10, 60, 0); Sea(74, t, BLUE, WHITE);
        R(0, 80, W, H - 80, DGREY); R(0, 80, W, 2, BROWN);
        Crowd(96, 6, 16, t);
        for (i = 0; i < 10; i++) { int sx = 20 + i * 9, sy = 60 + (int)(sinf(sx * 0.4f + (float)t * 2) * 3);
            Ln(sx, sy, sx - 3, 80, (int)(hs(i) % 5) + RED); }
        for (i = 0; i < 14; i++) R((int)(hs(i * 7) % 120), 10 + (int)(hs(i + 2) % 40), 2, 2, (int)(hs(i) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(6, "A NIGHT TO REMEMBER", WHITE);
    }
}

/* ---- 4: the toys that come alive ---- */
static void Cowboy(int x, int y, int arms, float ph) { Man(x, y, 22, YELLOW, BLUE, SKIN, arms, ph); R(x - 5, y - 23, 10, 1, BROWN); R(x - 3, y - 25, 6, 2, BROWN); }
static void Spaceman(int x, int y, int arms, float ph, int wings)
{
    if (wings) { Ln(x - 3, y - 13, x - 14, y - 16, WHITE); Ln(x + 3, y - 13, x + 14, y - 16, WHITE); R(x - 15, y - 17, 2, 2, RED); R(x + 14, y - 17, 2, 2, RED); }
    Man(x, y, 22, WHITE, WHITE, SKIN, arms, ph); R(x - 3, y - 15, 6, 3, GREEN); R(x - 4, y - 17, 8, 1, PURPLE); R(x - 3, y - 6, 6, 1, GREEN);
}
static void mov_toys(int shot, float s, double t)
{
    int i;
    if (shot != 2) {                    /* the bedroom */
        R(0, 0, W, 84, SKY);
        for (i = 0; i < 7; i++) { int x = hs(i + 3) % 110, y = 6 + hs(i + 30) % 50; Ci(x, y, 3, WHITE); Ci(x + 4, y + 1, 3, WHITE); Ci(x + 8, y, 2, WHITE); }
        R(0, 84, W, H - 84, BROWN); R(66, 62, 54, 24, BLUE); R(66, 56, 54, 7, WHITE); R(64, 40, 3, 46, BROWN); Ci(65, 39, 3, BROWN);
        R(4, 28, 22, 58, BROWN); R(21, 58, 2, 2, YELLOW);
    }
    if (shot == 0) {                    /* alive... until the door opens */
        if (s < 4.5f) { Cowboy(36, 100, ((int)(s * 2) & 1) ? 1 : 2, (float)t * 6); Spaceman(52, 100, ((int)(s * 2) & 1) ? 2 : 1, (float)t * 6, 0); }
        else {
            R(6, 30, 18, 56, YELLOW); Man(15, 86, 30, RED, BLUE, SKIN, 0, 0);
            R(26, 97, 16, 3, YELLOW); R(42, 96, 4, 4, SKIN); R(41, 95, 2, 6, BROWN);
            R(48, 97, 16, 3, WHITE); R(64, 96, 4, 4, SKIN); R(54, 97, 3, 3, GREEN);
        }
    } else if (shot == 1) {             /* falling, with style */
        float u = s / 8;
        int x = 62 - (int)(u * 50), y = 40 - (int)(sinf(u * 3.1416f) * 26) + (int)(u * 60);
        if (u > 0.5f) x = 37 + (int)((u - 0.5f) * 110);
        if (y > 100) y = 100;
        Cowboy(96, 100, 1, 0); Spaceman(x, y, 2, 0, 1);
        if (s > 2 && s < 6) Txc(92, "FALLING WITH STYLE!", WHITE);
    } else if (shot == 2) {             /* the rocket and the moving van */
        int x = (int)(s * 9) - 6, fl = (int)(t * 20) & 1;
        R(0, 0, W, 60, SKY); R(0, 60, W, H - 60, GREEN); R(0, 74, W, 24, DGREY);
        for (i = 0; i < 6; i++) R((i * 24 - (int)(t * 90) % 24 + 24) % 144 - 12, 85, 12, 2, YELLOW);
        for (i = 0; i < 3; i++) { int tx = (i * 60 - (int)(t * 40) % 180 + 360) % 180 - 20; R(tx, 48, 3, 14, BROWN); Ci(tx + 1, 44, 7, DGREEN); }
        R(84, 56, 36, 26, WHITE); R(84, 64, 36, 4, RED); R(76, 68, 9, 14, RED); Ci(84, 84, 4, K); Ci(110, 84, 4, K);
        R(x, 52, 20, 5, RED); R(x + 20, 53, 3, 3, WHITE);
        R(x - 6 - fl * 3, 52, 6 + fl * 3, 5, fl ? YELLOW : ORANGE);
        Man(x + 6, 52, 9, YELLOW, BLUE, SKIN, 1, 0); Man(x + 13, 52, 9, WHITE, WHITE, SKIN, 2, 0);
        for (i = 0; i < 5; i++) R(x - 8 - (int)(hs(i + (int)(t * 12)) % 14), 50 + hs(i * 3 + (int)(t * 12)) % 9, 1, 1, YELLOW);
    } else if (shot == 3) {             /* the grabbing machine full of little green ones */
        int cx = 30 + (int)(s * 9), down = s > 4, cy = down ? 30 + (int)((s - 4) * 18) : 26;
        if (cx > 86) cx = 86;
        if (cy > 66) cy = 66;
        R(0, 0, W, H, DGREY); R(14, 8, 94, 94, YELLOW); R(18, 12, 86, 76, SKY); R(18, 88, 86, 14, RED);
        Fr(18, 12, 86, 76, DGREY);
        for (i = 0; i < 11; i++) {
            int gx = 24 + (i % 6) * 14, gy = 80 - (i / 6) * 11, up = ((int)(t * 2) + i) % 4 == 0;
            Ov(gx, gy - 5, 5, 5, GREEN); R(gx - 4, gy - 8, 2, 2, WHITE); R(gx - 1, gy - 9, 2, 2, WHITE); R(gx + 2, gy - 8, 2, 2, WHITE);
            Ln(gx - 5, gy - 2, gx - 7, gy - 6 - up * 4, GREEN); Ln(gx + 5, gy - 2, gx + 7, gy - 6 - up * 4, GREEN);
        }
        R(18, 12, 86, 4, DGREY); R(cx - 1, 16, 2, cy - 16, LGREY);
        Ln(cx - 1, cy, cx - 6, cy + 9, LGREY); Ln(cx + 1, cy, cx + 6, cy + 9, LGREY); R(cx - 4, cy - 4, 8, 5, GREY);
        if (down && cy >= 66) { Ov(cx, 72, 5, 5, GREEN); if (((int)(s * 3) & 1)) Txc(100, "THE CLAW!", WHITE); }
    } else if (shot == 4) {             /* the plastic soldiers down the stairs, scouting */
        int x = (int)(s * 9) + 2;
        R(0, 0, W, 64, BROWN); R(0, 64, W, H - 64, RED);
        for (i = 0; i < 3; i++) { R(8 + i * 40, 8, 26, 30, DGREY); R(11 + i * 40, 11, 20, 24, NAVY); }
        R(0, 60, W, 5, DGREY); R(0, 90, W, 3, BROWN);
        for (i = 0; i < 6; i++) {
            int sx = x - i * 17, sy = 88 + (i & 1) * 12;
            if (sx < -8 || sx > W + 8) continue;
            Man(sx, sy, 20, DGREEN, DGREEN, GREEN, i == 0 ? 1 : 0, (float)t * 9 + i);
            R(sx - 4, sy - 24, 9, 3, DGREEN);
            if (i == 0) { R(sx + 5, sy - 22, 4, 9, K); R(sx + 5, sy - 26, 2, 5, K); }
            if (i == 2) R(sx - 7, sy - 22, 15, 5, DGREEN);
        }
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 1.2f + i * 0.25f, 1); R(x + 10, 80 - (int)(u * 22), 2, 2, LGREY); }
        if (((int)(s * 2) & 1)) Txc(8, "ALL CLEAR", GREEN);
    } else if (shot == 5) {             /* the spring dog stretched from window to window */
        int st = (int)(sinf((float)t * 2) * 6), x;
        R(0, 0, W, H, NAVY); Stars(18, LGREY);
        R(0, 10, 34, 92, BROWN); R(86, 10, 34, 92, DGREY);
        for (i = 0; i < 3; i++) { R(6, 18 + i * 26, 20, 18, i == 0 ? YELLOW : NAVY); R(94, 18 + i * 26, 20, 18, i == 1 ? YELLOW : NAVY); }
        R(6, 44, 20, 18, SKY); R(94, 44, 20, 18, SKY);
        for (x = 30; x < 92; x += 4) R(x, 50 + (int)(sinf((x - 30) * 0.1f) * (10 + st)), 3, 5, ORANGE);
        R(22, 44, 12, 7, BROWN); R(26, 40, 4, 5, BROWN); R(30, 42, 3, 2, K); R(23, 46, 2, 2, K);
        R(86, 48, 12, 7, BROWN); R(96, 50, 4, 4, BROWN);
        Cowboy(14, 62, 1, 0); Spaceman(104, 62, 1, 0, 0);
        if (((int)(s * 2) & 1)) Txc(100, "HOLD ON!", WHITE);
    } else if (shot == 6) {             /* eyes in the toy box, after lights out */
        int open = s > 2.4f, lid = open ? 24 : 2;
        R(0, 0, W, H, NAVY); R(0, 92, W, H - 92, BROWN);
        R(0, 10, W, 3, DGREY); Ci(100, 22, 7, LGREY);
        R(18, 60, 84, 34, RED); R(16, 56, 88, 5, YELLOW);
        R(16, 56 - lid, 88, 5, YELLOW); Ln(18, 60, 20, 58 - lid, YELLOW); Ln(100, 60, 98, 58 - lid, YELLOW);
        if (!open) { for (i = 0; i < 5; i++) { int ex = 26 + i * 16;
                R(ex, 64, 3, 3, YELLOW); R(ex + 6, 64, 3, 3, YELLOW); } }
        else { Cowboy(34, 92, 1, 0); Spaceman(56, 92, 2, 0, 0);
            for (i = 0; i < 3; i++) { Ov(80 + i * 9, 88, 4, 4, GREEN); R(78 + i * 9, 84, 2, 2, WHITE); R(82 + i * 9, 84, 2, 2, WHITE); }
            if (((int)(s * 2) & 1)) Txc(100, "ALL CLEAR!", YELLOW); }
    } else if (shot == 7) {             /* across the road, hiding under the cones */
        int x = 4 + (int)(s * 11), car = (int)(t * 70) % 160 - 30;
        R(0, 0, W, 52, SKY); R(0, 52, W, 42, DGREY); R(0, 94, W, H - 94, GREEN);
        for (i = 0; i < 6; i++) R(2 + i * 21, 72, 13, 3, YELLOW);
        for (i = 0; i < 4; i++) { R(2 + i * 31, 26, 24, 26, GREY); R(6 + i * 31, 30, 7, 8, NAVY); R(16 + i * 31, 30, 7, 8, NAVY); }
        R(car, 56, 40, 12, RED); R(car + 8, 46, 22, 11, RED); R(car + 11, 48, 16, 7, SKY);
        Ci(car + 9, 70, 5, K); Ci(car + 31, 70, 5, K);
        for (i = 0; i < 3; i++) { int cx = x + i * 16;
            Tri(cx, 78, 7, 14, ORANGE); R(cx - 7, 92, 15, 3, ORANGE); R(cx - 4, 84, 9, 3, WHITE);
            R(cx - 3, 92, 2, 4, i == 0 ? BLUE : i == 1 ? WHITE : GREEN); R(cx + 2, 92, 2, 4, i == 0 ? BLUE : i == 1 ? WHITE : GREEN); }
        if (((int)(s * 2) & 1)) Txc(6, "WAIT... NOW!", WHITE);
    } else {                            /* the long drop towards a red glow, and a claw */
        int fy = 20 + (int)(s * 8), save = s > 5.6f;
        if (fy > 72) fy = 72;
        R(0, 0, W, H, K); R(0, 74, W, H - 74, RED);
        for (i = 0; i < 5; i++) Flame(12 + i * 24, 104, 18, 20 + (int)(sinf((float)t * 6 + i) * 8), t, i * 2);
        R(0, 70, W, 5, DGREY);
        for (i = 0; i < 8; i++) R(i * 17 - (int)(t * 26) % 17, 64, 12, 4, GREY);
        if (!save) { Cowboy(48, fy, 1, 0); Spaceman(70, fy - 4, 1, 0, 0);
            for (i = 0; i < 5; i++) R(30 + (int)(hs(i) % 60), fy + 10 + (int)(hs(i + 3) % 14), 2, 2, ORANGE); }
        else {
            int cy = 30 - (int)((s - 5.6f) * 12);
            R(44, 0, 3, cy + 18, LGREY); Ln(44, cy + 18, 38, cy + 26, LGREY); Ln(47, cy + 18, 53, cy + 26, LGREY);
            Cowboy(42, cy + 44, 1, 0); Spaceman(56, cy + 42, 2, 0, 0);
            if (((int)(s * 3) & 1)) Txc(8, "TO INFINITY AND BEYOND!", YELLOW);
        }
    }
}

/* ---- 5: the green clay fellow ---- */
static void Clay(int x, int y, int hh, float ph)
{
    int sw = (int)(sinf(ph) * 2), w = 7 + (22 - hh) / 2;
    if (hh > 12) { R(x - 4 + sw, y - 6, 4, 6, GREEN); R(x + 1 - sw, y - 6, 4, 6, GREEN); R(x - 6 + sw, y - 2, 5, 2, GREEN); R(x + 1 - sw, y - 2, 6, 2, GREEN); }
    R(x - w / 2, y - hh, w, hh - 5, GREEN);
    if (hh > 12) { R(x - 3, y - hh - 4, 3, 4, GREEN); R(x - 3, y - hh - 6, 2, 2, GREEN);
        Ln(x - w / 2 - 1, y - hh + 7, x - w / 2 - 4, y - hh + 12, GREEN); Ln(x + w / 2 + 1, y - hh + 7, x + w / 2 + 4, y - hh + 12, GREEN); }
    R(x - 2, y - hh + 2, 2, 2, WHITE); R(x + 1, y - hh + 2, 2, 2, WHITE); R(x - 1, y - hh + 6, 3, 1, RED);
}
static void Pony(int x, int y, float ph)
{
    int sw = (int)(sinf(ph) * 2);
    Ln(x - 6, y - 6, x - 6 + sw, y, ORANGE); Ln(x + 5, y - 6, x + 5 - sw, y, ORANGE); Ln(x - 3, y - 6, x - 3 - sw, y, ORANGE); Ln(x + 2, y - 6, x + 2 + sw, y, ORANGE);
    R(x - 8, y - 12, 16, 6, ORANGE); R(x + 6, y - 19, 4, 8, ORANGE); R(x + 7, y - 21, 8, 5, ORANGE); R(x + 5, y - 20, 2, 9, K); R(x + 12, y - 20, 1, 1, K);
    Ln(x - 8, y - 11, x - 12, y - 6, K);
}
static void mov_clay(int shot, float s, double t)
{
    int i;
    R(0, 0, W, 80, BLUE); R(0, 80, W, H - 80, LGREY);
    for (i = 0; i < 4; i++) { int x = 6 + i * 31, c = i == 0 ? RED : i == 1 ? YELLOW : i == 2 ? PURPLE : ORANGE; R(x, 66 - (i & 1) * 6, 14, 14 + (i & 1) * 6, c); R(x + 2, 68 - (i & 1) * 6, 10, 1, WHITE); }
    if (shot == 0) {                    /* out for a walk with the pony */
        int x = (int)(s * 17) - 14;
        Clay(x, 100, 22, (float)t * 8); Pony(x + 22, 100, (float)t * 8);
    } else if (shot == 1) {             /* squash into a ball, roll about, pop back */
        float k = s < 1.5f ? 1 - s / 1.5f : s > 6.5f ? (s - 6.5f) / 1.5f : 0;
        if (k > 0) Clay(40, 100, 8 + (int)(k * 14), 0);
        else { int x = 40 + (int)(sinf((s - 1.5f) / 5 * 3.1416f) * 60), a = x / 3;
            Ci(x, 94, 6, GREEN); R(x + (int)(cosf(a * 0.5f) * 4) - 1, 94 + (int)(sinf(a * 0.5f) * 4) - 1, 2, 2, WHITE); }
        Pony(98, 100, 0);
    } else if (shot == 2) {             /* into the storybook */
        int x = 12 + (int)(s * 11), in = x > 78;
        R(76, 44, 40, 56, RED); R(79, 47, 34, 50, WHITE);
        for (i = 0; i < 6; i++) R(83, 54 + i * 6, 26, 1, LGREY);
        if (!in) Clay(x, 100, 22, (float)t * 8);
        else { for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t * 3; R(96 + (int)(cosf(a) * (4 + (s - 6) * 9)), 72 + (int)(sinf(a) * (4 + (s - 6) * 9)), 2, 2, YELLOW); }
            Txc(8, "POP!", YELLOW); }
        Pony(30, 100, in ? (float)t * 10 : 0);
    } else if (shot == 3) {             /* straight through the wall, leaving his own shape in it */
        int x = 12 + (int)(s * 11), thru = x > 62;
        R(0, 0, W, 80, BLUE); R(0, 80, W, H - 80, LGREY);
        for (i = 0; i < 24; i++) R(56 + (i % 4) * 16 - (i / 4 & 1) * 8, 24 + (i / 4) * 13, 15, 12, RED);
        R(54, 20, W - 54, 4, DGREY);
        if (thru) { R(70, 72, 10, 28, BLUE); R(68, 60, 14, 14, BLUE); R(72, 52, 6, 8, BLUE);
            for (i = 0; i < 7; i++) R(60 + (int)(hs(i) % 34), 60 + (int)(hs(i + 4) % 40), 3, 2, RED); }
        Clay(thru ? 92 : x, 100, 22, (float)t * 8);
        if (thru && ((int)(s * 3) & 1)) Txc(8, "CRUNCH!", RED);
    } else if (shot == 4) {             /* he blows a trumpet and out comes a flower */
        int blow = s > 2.5f, g = blow ? (int)((s - 2.5f) * 6) : 0;
        R(0, 0, W, 80, BLUE); R(0, 80, W, H - 80, LGREY);
        for (i = 0; i < 5; i++) { R(4 + i * 26, 60, 10, 20, (int)(hs(i) % 5) + RED); R(6 + i * 26, 62, 6, 1, WHITE); }
        Clay(34, 100, 22, blow ? 0 : (float)t * 4);
        Ln(42, 86, 58, 82, YELLOW); Ln(42, 87, 58, 83, YELLOW); R(58, 78, 4, 10, YELLOW);
        if (g > 1) { R(66, 88 - g, 2, g, DGREEN);
            for (i = 0; i < 6; i++) { float a = i * 1.047f; Ci(67 + (int)(cosf(a) * 5), 88 - g + (int)(sinf(a) * 5), 2, i & 1 ? RED : PURPLE); }
            Ci(67, 88 - g, 2, YELLOW); }
        if (blow && ((int)(s * 4) & 1)) Txc(8, "PARP!", YELLOW);
    } else if (shot == 5) {             /* a flying machine made out of himself */
        int y = 70 - (int)(s * 5), fl = (int)(t * 10) & 1;
        R(0, 0, W, 86, BLUE); R(0, 86, W, H - 86, LGREY);
        for (i = 0; i < 5; i++) { Ov(10 + i * 26, 20 + (i & 1) * 14, 9, 4, WHITE); Ov(16 + i * 26, 19 + (i & 1) * 14, 6, 4, WHITE); }
        if (y < 20) y = 20;
        R(44, y, 26, 9, GREEN); Tri(70, y - 2, 4, 9, GREEN);
        R(34, y + 2, 12, 4, GREEN); R(50, y - 8, 20, 3, GREEN);
        Ln(42, y - 2 - fl * 3, 42, y + 11 + fl * 3, LGREY); Ln(41, y - 2 - fl * 3, 41, y + 11 + fl * 3, LGREY);
        R(54, y - 5, 4, 5, GREEN); R(55, y - 6, 2, 2, WHITE);
        Pony(84, 100, 0);
        for (i = 0; i < 4; i++) { R(6 + i * 31, 70, 14, 16, (int)(hs(i) % 5) + RED); R(8 + i * 31, 72, 10, 1, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "UP THERE!", GREEN);
    } else if (shot == 6) {             /* a cake that does not last long */
        int bite = (int)(s / 1.6f);
        R(0, 0, W, 80, BLUE); R(0, 80, W, H - 80, LGREY);
        R(10, 58, 100, 22, LGREY); R(8, 54, 104, 5, WHITE);
        { int cw = 50 - bite * 10; if (cw < 8) cw = 8;
          R(32, 36, cw, 18, BROWN); R(32, 32, cw, 5, WHITE); R(32, 44, cw, 3, RED);
          for (i = 0; i < 4 && i * 12 < cw; i++) { R(36 + i * 12, 24, 3, 9, YELLOW); if ((int)(t * 6) & 1) Tri(37 + i * 12, 18, 2, 5, ORANGE); } }
        Clay(18, 100, 24, 0);
        for (i = 0; i < 5; i++) R(84 + (int)(hs(i) % 24), 40 + (int)(hs(i + 2) % 14), 3, 2, BROWN);
        if (bite > 2 && ((int)(s * 3) & 1)) Txc(6, "ALL GONE", GREEN);
    } else {                            /* the pony flattens him; he pops back up */
        float k = s < 2 ? 0 : s < 5 ? 1 : (5.6f - s) / 0.6f;
        int flat = k > 0 && k <= 1;
        if (k < 0) k = 0;
        R(0, 0, W, 80, BLUE); R(0, 80, W, H - 80, LGREY);
        for (i = 0; i < 4; i++) { int x = 8 + i * 30; R(x, 62, 12, 18, i & 1 ? YELLOW : PURPLE); R(x + 2, 64, 8, 1, WHITE); }
        Pony(70, 100, s < 2 ? (float)t * 6 : 0);
        if (s > 1.4f && s < 2.2f) { Ln(58, 92, 46, 88, ORANGE); for (i = 0; i < 6; i++) R(40 + (int)(hs(i) % 16), 84 + (int)(hs(i + 2) % 12), 2, 2, YELLOW); }
        if (!flat) Clay(26, 100, 22 - (int)(k * 14), (float)t * 5);
        else { R(10, 96, 34, 4, GREEN); R(14, 94, 10, 2, GREEN); R(16, 92, 2, 2, WHITE); R(20, 92, 2, 2, WHITE);
            if (((int)(s * 3) & 1)) Txc(8, "OOF!", GREEN); }
    }
}

/* ---- 6: the robot who came alive ---- */
static void Robot(int x, int y, int brow, int arms, int lit)
{
    R(x - 10, y - 6, 20, 6, DGREY); Ci(x - 7, y - 3, 2, K); Ci(x, y - 3, 2, K); Ci(x + 7, y - 3, 2, K);
    R(x - 3, y - 19, 7, 13, LGREY); R(x - 1, y - 15, 3, 3, RED); R(x - 1, y - 26, 2, 7, GREY);
    R(x - 8, y - 33, 7, 7, LGREY); R(x + 1, y - 33, 7, 7, LGREY); R(x - 6, y - 31, 3, 3, lit ? YELLOW : K); R(x + 3, y - 31, 3, 3, lit ? YELLOW : K);
    Ln(x - 9, y - 35 - brow, x - 2, y - 35 + brow, GREY); Ln(x + 1, y - 35 + brow, x + 8, y - 35 - brow, GREY);
    if (arms) { Ln(x - 4, y - 17, x - 12, y - 28, GREY); Ln(x + 4, y - 17, x + 12, y - 28, GREY); R(x - 14, y - 30, 3, 3, GREY); R(x + 12, y - 30, 3, 3, GREY); }
    else { Ln(x - 4, y - 17, x - 11, y - 10, GREY); Ln(x + 4, y - 17, x + 11, y - 10, GREY); R(x + 11, y - 11, 3, 3, GREY); R(x - 13, y - 11, 3, 3, GREY); }
}
static void mov_robot(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* the storm */
        int zap = s > 3 && s < 3.7f, fl = zap && ((int)(t * 20) & 1);
        R(0, 0, W, H, fl ? WHITE : DGREY); R(0, 88, W, H - 88, K);
        R(4, 40, 40, 48, GREY); for (i = 0; i < 6; i++) R(9 + (i % 3) * 11, 46 + (i / 3) * 14, 6, 8, fl ? K : YELLOW);
        R(96, 30, 3, 58, K); Ln(97, 30, 76, 46, K);
        for (i = 0; i < 30; i++) { int x = (int)(hs(i) % 130 - t * 60 + 60000) % 130, y = (int)(hs(i + 50) % 109 + t * 160) % 109; Ln(x, y, x - 1, y + 3, SKY); }
        if (zap) { Ln(80, 0, 70, 18, YELLOW); Ln(70, 18, 80, 30, YELLOW); Ln(80, 30, 68, 54, YELLOW); Ln(81, 0, 71, 18, WHITE); }
        Robot(68 + (s > 5 ? (int)((s - 5) * 5) : 0), 98, s > 3.7f ? 2 : -1, s > 4.4f, s > 3);
    } else if (shot == 1) {             /* reading everything in sight */
        R(0, 0, W, 86, BROWN); R(0, 86, W, H - 86, DGREY);
        for (i = 0; i < 44; i++) R(4 + (i % 22) * 5, 10 + (i / 22) * 22, 4, 18, hs(i) % 6 + RED);
        R(0, 29, W, 3, K); R(0, 51, W, 3, K);
        for (i = 0; i < 5; i++) R(84, 82 - i * 4, 18, 4, hs(i + 9) % 6 + RED);
        Robot(52, 98, 1, 0, 1); R(40, 78, 24, 12, RED); R(42, 80, 20, 8, WHITE); Ln(52, 80, 52, 88, GREY);
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 1.6f + i * 0.25f, 1); R(52 + (int)(u * 50), 78 - (int)(sinf(u * 3.14f) * 40), 4, 3, WHITE); }
        if (((int)(s) & 1)) Txc(96, "NEED INPUT!", YELLOW);
    } else if (shot == 2) {             /* chasing a butterfly */
        int x = (int)(s * 9) + 4, bx = x + 26 + (int)(sinf((float)t * 3) * 6), by = 52 + (int)(sinf((float)t * 5) * 8), f = (int)(t * 12) & 1;
        R(0, 0, W, 70, SKY); Ci(100, 16, 8, YELLOW); R(0, 70, W, H - 70, GREEN);
        for (i = 0; i < 10; i++) { int fx = hs(i) % W, fy = 76 + hs(i + 20) % 30; R(fx, fy, 1, 4, DGREEN); R(fx - 1, fy - 2, 3, 2, i & 1 ? RED : YELLOW); }
        Robot(x, 98, 2, 1, 1);
        R(bx - 2 - f, by - f, 2 + f, 2, PURPLE); R(bx + 1, by - f, 2 + f, 2, PURPLE); R(bx, by, 1, 3, K);
        if (s > 4) Txc(6, "NUMBER FIVE IS ALIVE!", WHITE);
    } else if (shot == 3) {             /* dancing to the big radio */
        int b = ((int)(t * 4) & 1), lean = (int)(sinf((float)t * 4) * 5);
        R(0, 0, W, 86, PURPLE); R(0, 86, W, H - 86, BROWN);
        for (i = 0; i < 9; i++) { int gx = 6 + i * 13, gh = 10 + (int)((sinf((float)t * 6 + i) + 1) * 14);
            R(gx, 86 - gh, 9, gh, i & 1 ? SKY : BLUE); }
        R(4, 62, 34, 24, DGREY); Ci(13, 74, 6, K); Ci(29, 74, 6, K); Ci(13, 74, 2, LGREY); Ci(29, 74, 2, LGREY);
        R(8, 64, 26, 4, LGREY); R(10, 58, 2, 6, GREY);
        Robot(76 + lean, 98, b ? 3 : 1, b, 1);
        for (i = 0; i < 7; i++) { int nx = 40 + (int)(hs(i + (int)(t * 3)) % 40), ny = 30 + (int)(hs(i * 3) % 40);
            R(nx, ny, 2, 4, YELLOW); R(nx + 2, ny + 3, 3, 2, YELLOW); }
        if (((int)(s * 2) & 1)) Txc(6, "DISCO!", YELLOW);
    } else if (shot == 4) {             /* out among people in a hat and a long coat */
        int step = (int)(s * 4) % 2;
        R(0, 0, W, 70, SKY); R(0, 70, W, H - 70, LGREY);
        for (i = 0; i < 4; i++) { R(2 + i * 32, 10, 26, 60, i & 1 ? GREY : DGREY); R(6 + i * 32, 16, 18, 14, NAVY);
            R(6 + i * 32, 40, 18, 14, NAVY); R(10 + i * 32, 58, 10, 12, BROWN); }
        Man(16, 100, 28, RED, NAVY, SKIN, 0, (float)t * 5); Man(100, 100, 26, GREEN, DGREY, SKIN, 0, (float)t * 5 + 2);
        { int x = 58 + step;
          R(x - 12, 66, 24, 34, BROWN); R(x - 2, 68, 3, 30, DGREY);
          R(x - 10, 56, 20, 10, LGREY); R(x - 6, 58, 3, 3, YELLOW); R(x + 2, 58, 3, 3, YELLOW);
          R(x - 14, 50, 28, 4, DGREY); R(x - 9, 42, 18, 9, DGREY);
          Ln(x - 12, 72, x - 18, 84, GREY); Ln(x + 12, 72, x + 18, 84, GREY);
          R(x - 13, 100, 6, 4, DGREY); R(x + 7, 100, 6, 4, DGREY); }
        if (((int)(s * 2) & 1)) Txc(6, "JUST PASSING", WHITE);
    } else if (shot == 5) {             /* he has a go at painting */
        int n = (int)(s * 2);
        R(0, 0, W, 90, SKY); R(0, 90, W, H - 90, BROWN);
        R(70, 10, 46, 60, WHITE); Fr(70, 10, 46, 60, BROWN);
        if (n > 1) { R(80, 40, 26, 24, GREEN); Tri(93, 24, 15, 17, DGREEN); }
        if (n > 4) { Ci(104, 20, 6, YELLOW); }
        if (n > 7) for (i = 0; i < 5; i++) R(74 + i * 9, 64, 5, 5, (int)(hs(i) % 5) + RED);
        R(62, 44, 5, 46, BROWN); R(58, 88, 13, 4, BROWN);
        Robot(28, 98, 1, 1, 1);
        Ln(40, 76, 58, 60 - (n % 4) * 3, GREY); R(56, 56 - (n % 4) * 3, 4, 4, (int)(hs(n) % 5) + RED);
        for (i = 0; i < 5; i++) R(6 + i * 7, 96, 6, 6, (int)(hs(i) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(6, "NICE, YES?", YELLOW);
    } else if (shot == 6) {             /* switched off, then not */
        int back = s > 4.4f;
        R(0, 0, W, H, NAVY); R(0, 94, W, H - 94, DGREY);
        for (i = 0; i < 4; i++) { R(4 + i * 32, 14, 24, 40, DGREY); R(7 + i * 32, 17, 18, 34, K); }
        for (i = 0; i < 20; i++) R((int)(hs(i) % 110), 60 + (int)(hs(i + 3) % 34), 3, 2, GREY);
        Robot(60, 94, back ? 2 : -2, back, back);
        if (!back) { R(48, 70, 25, 3, GREY); for (i = 0; i < 5; i++) R(40 + i * 11, 88, 6, 4, DGREY); }
        else for (i = 0; i < 10; i++) { float a = i * 0.628f + (float)t * 2;
            R(60 + (int)(cosf(a) * 26), 68 + (int)(sinf(a) * 20), 2, 2, YELLOW); }
        if (((int)(s * 2) & 1)) Txc(6, back ? "NO DISASSEMBLE!" : "...", back ? YELLOW : GREY);
    } else {                            /* the truck chase, with a light from above */
        int x = 70 - (int)(s * 3), sx = 40 + (int)(sinf((float)t * 1.6f) * 30);
        R(0, 0, W, 78, NAVY); Stars(16, LGREY); R(0, 78, W, 18, DGREY); R(0, 96, W, H - 96, DGREEN);
        for (i = 0; i < 7; i++) R((i * 20 - (int)(t * 70) % 20 + 20) % 140 - 12, 88, 12, 2, YELLOW);
        for (i = 0; i < 20; i++) { int lx = sx - 14 + (int)(hs(i) % 28), ly = 20 + (int)(hs(i + 7) % 60);
            R(lx + (ly - 20) / 6, ly, 2, 2, YELLOW); }
        R(sx - 10, 10, 20, 7, DGREY); R(sx + 8, 12, 12, 3, DGREY); Ln(sx - 12, 6, sx + 12, 6, LGREY);
        R(sx - 2, 17, 5, 3, YELLOW);
        R(x, 60, 46, 22, RED); R(x + 46, 66, 16, 16, LGREY); R(x + 50, 68, 10, 7, SKY);
        Ci(x + 10, 84, 4, K); Ci(x + 52, 84, 4, K); Ci(x + 10, 84, 1, LGREY); Ci(x + 52, 84, 1, LGREY);
        Robot(x + 22, 60, 1, 1, 1);
        if (((int)(s * 3) & 1)) Txc(6, "FASTER!", WHITE);
    }
}

/* ---- 7: the space adventure ---- */
static void mov_space(int shot, float s, double t)
{
    static const char *crawl[] = {"A LONG TIME AGO", "IN A GALAXY", "FAR, FAR AWAY....", "", "IT IS A PERIOD OF", "CHRISTMAS.",
                                  "BRAVE ELVES WRAP", "PRESENTS IN SECRET", "WHILE THE CAT", "SLEEPS."};
    int i;
    R(0, 0, W, H, K);
    if (shot != 1) Stars(34, WHITE);
    if (shot == 0) {
        for (i = 0; i < 10; i++) { int y = 108 + i * 9 - (int)(s * 22); if (y > -6 && y < H) Txc(y, crawl[i], y < 22 ? BROWN : y < 44 ? ORANGE : YELLOW); }
    } else if (shot == 1) {             /* the little ship and the big one */
        int x = 70 + (int)(sinf((float)t * 1.3f) * 14), y = 34 + (int)(sinf((float)t * 2) * 8), bx = 30 + (int)(s * 3);
        for (i = 0; i < 30; i++) { int sx = (int)(hs(i) % 140 - t * (30 + i % 5 * 20) + 900000) % 140 - 10; R(sx, hs(i + 60) % 109, 2 + i % 3, 1, i & 3 ? LGREY : WHITE); }
        for (i = 0; i < 52; i++) R(bx - i, 72 - i / 5, 1, i / 2 + 2, i % 9 == 8 ? GREY : LGREY);
        R(bx - 34, 62, 8, 5, GREY); R(bx - 52, 74, 3, 20, SKY);
        R(x, y, 12, 4, WHITE); R(x + 12, y + 1, 4, 2, LGREY); R(x - 2, y - 2, 4, 8, GREY); R(x - 4, y + 1, 2, 2, SKY);
        if ((int)(t * 6) % 3 == 0) Ln(bx, 76, x - 6 + (int)(hs((int)(t * 6)) % 16), y + 12, GREEN);
        if ((int)(t * 6) % 4 == 1) Ln(x - 4, y + 3, bx - 10, 74, RED);
    } else if (shot == 2) {             /* the duel */
        float a = sinf((float)t * 5) * 0.7f, b = sinf((float)t * 5 + 2.4f) * 0.7f;
        int clash = fabsf(a + b) < 0.25f;
        R(0, 0, W, H, DGREY); R(0, 90, W, H - 90, K);
        for (i = 0; i < 5; i++) { R(6 + i * 24, 10, 12, 60, K); R(8 + i * 24, 14, 2, 52, i & 1 ? RED : WHITE); }
        Man(42, 98, 30, LGREY, BROWN, SKIN, 0, (float)t * 3); Tri(78, 70, 9, 26, K); Man(78, 98, 34, K, K, K, 0, (float)t * 3 + 2); R(74, 66, 2, 3, RED);
        Ln(47, 80, 47 + (int)(cosf(a - 0.6f) * 24), 80 - (int)(sinf(a + 0.9f) * 24), SKY); Ln(48, 80, 48 + (int)(cosf(a - 0.6f) * 24), 80 - (int)(sinf(a + 0.9f) * 24), WHITE);
        Ln(73, 80, 73 - (int)(cosf(b - 0.6f) * 24), 80 - (int)(sinf(b + 0.9f) * 24), RED); Ln(72, 80, 72 - (int)(cosf(b - 0.6f) * 24), 80 - (int)(sinf(b + 0.9f) * 24), ORANGE);
        if (clash) { Ci(60, 64, 4, WHITE); Ci(60, 64, 2, YELLOW); }
    } else if (shot == 3) {             /* the round station goes bang */
        if (s < 5) {
            int x = (int)(s * 30) - 10;
            Ci(64, 50, 28, GREY); Ci(52, 38, 7, DGREY); Ci(52, 38, 3, LGREY); R(36, 50, 57, 1, DGREY);
            for (i = 0; i < 14; i++) R(42 + hs(i) % 44, 30 + hs(i + 8) % 40, 2, 1, YELLOW);
            R(x, 88, 8, 3, WHITE); R(x - 2, 86, 3, 7, LGREY); R(x - 5, 89, 3, 1, ORANGE);
            if (s > 3.6f) Ln(x + 8, 88, 64, 60, GREEN);
        } else {
            int r = (int)((s - 5) * 22);
            Ci(64, 50, r, r > 44 ? K : YELLOW); if (r > 8) Ci(64, 50, r - 8, r > 50 ? K : ORANGE); if (r > 18) Ci(64, 50, r - 18, K);
            for (i = 0; i < 20; i++) { float a = i * 0.314f, k = r * (0.6f + (i & 3) * 0.2f); R(64 + (int)(cosf(a) * k), 50 + (int)(sinf(a) * k), 2, 2, WHITE); }
            if (s > 6) Txc(98, "GREAT SHOT, KID!", YELLOW);
        }
    } else if (shot == 4) {             /* down the trench */
        int x = 50 + (int)(sinf((float)t * 2) * 16), y = 60 + (int)(sinf((float)t * 3) * 6);
        R(0, 0, W, H, K);
        for (i = 0; i < 9; i++) {
            float u = fmodf((float)t * 0.7f + i * 0.111f, 1), d = 4 + u * u * 120;
            R(60 - (int)(d), 54 - (int)(d * 0.8f), 3, (int)(d * 1.6f), i & 1 ? GREY : LGREY);
            R(60 + (int)(d) - 3, 54 - (int)(d * 0.8f), 3, (int)(d * 1.6f), i & 1 ? GREY : LGREY);
            R(60 - (int)(d), 54 - (int)(d * 0.8f), (int)(d * 2), 2, DGREY);
            R(60 - (int)(d), 54 + (int)(d * 0.8f) - 2, (int)(d * 2), 2, DGREY);
        }
        Ci(60, 54, 3, K);
        for (i = 0; i < 5; i++) { float u = fmodf((float)t * 1.3f + i * 0.2f, 1);
            R(60 - (int)(u * 70), 54 + (int)(u * 30), 2 + (int)(u * 4), 2, GREEN);
            R(60 + (int)(u * 70), 54 + (int)(u * 26), 2 + (int)(u * 4), 2, GREEN); }
        R(x, y, 14, 4, LGREY); R(x + 4, y - 4, 6, 4, GREY); R(x - 4, y + 1, 4, 2, SKY);
        R(x - 2, y - 6, 2, 12, LGREY); R(x + 12, y - 6, 2, 12, LGREY);
        if (((int)(t * 8) & 3) == 0) { Ln(x + 14, y + 2, 60, 54, RED); Ln(x + 14, y + 4, 60, 56, RED); }
    } else if (shot == 5) {             /* the four-legged walkers on the snow */
        int i2, x = 118 - (int)(s * 7);
        R(0, 0, W, 64, LGREY); R(0, 64, W, H - 64, WHITE); Hill(70, 5, WHITE);
        for (i = 0; i < 3; i++) {
            int wx = x - i * 44, wy = 74 - i * 3, sc = 16 - i * 3;
            if (wx < -30 || wx > W + 30) continue;
            R(wx - sc, wy - sc, sc * 2, sc, DGREY); R(wx - sc + 2, wy - sc - 7, sc, 8, GREY);
            R(wx - sc + 3, wy - sc - 5, 4, 3, RED); R(wx - sc + 9, wy - sc - 5, 4, 3, RED);
            for (i2 = 0; i2 < 4; i2++) { int lx = wx - sc + 3 + i2 * (sc * 2 / 3), k = (int)(sinf((float)t * 3 + i2 * 1.6f + i) * 3);
                Ln(lx, wy, lx + k, wy + sc / 2, DGREY); Ln(lx + k, wy + sc / 2, lx + k - 2, wy + sc, DGREY); }
        }
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 1.1f + i * 0.25f, 1);
            Ln(x - 16, 66, x - 16 - (int)(u * 60), 66 + (int)(u * 20), GREEN); }
        R(18, 86, 16, 5, LGREY); R(20, 82, 8, 5, GREY); R(16, 88, 3, 6, DGREY); R(33, 88, 3, 6, DGREY);
        Ln(20, 84, 26, 70, LGREY);
        Snow(t, 20, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "HOLD THE LINE", GREEN);
    } else if (shot == 6) {             /* the small green teacher lifts the ship out of the swamp */
        int lift = s > 3, ly = lift ? 74 - (int)((s - 3) * 11) : 74;
        if (ly < 30) ly = 30;
        R(0, 0, W, 72, DGREEN); R(0, 72, W, H - 72, GREEN);
        for (i = 0; i < 7; i++) { R(2 + i * 18, 0, 5, 40 + (int)(hs(i) % 30), BROWN); Ov(4 + i * 18, 20, 12, 7, DGREEN); }
        for (i = 0; i < 20; i++) R((int)(hs(i * 3) % 120), 8 + (int)(hs(i) % 60), 1, 1, YELLOW);
        R(20, ly, 44, 9, LGREY); R(58, ly - 4, 12, 7, GREY); R(16, ly + 2, 6, 4, SKY); R(30, ly - 5, 14, 5, GREY);
        for (i = 0; i < 6; i++) R(22 + i * 7, ly + 9, 3, 2 + (int)(hs(i + (int)(t * 6)) % 4), BLUE);
        { int gx = 94, gy = 96;
          R(gx - 18, gy, 34, 6, BROWN);
          Ov(gx, gy - 8, 8, 8, BROWN); Ov(gx, gy - 18, 6, 7, GREEN);
          Tri(gx - 10, gy - 28, 4, 10, GREEN); Tri(gx + 10, gy - 28, 4, 10, GREEN);
          R(gx - 4, gy - 20, 2, 2, K); R(gx + 2, gy - 20, 2, 2, K); R(gx - 2, gy - 15, 3, 1, K);
          Ln(gx - 7, gy - 11, gx - 15, gy - 16 - (lift ? 6 : 0), GREEN); R(gx - 18, gy - 20 - (lift ? 6 : 0), 3, 3, GREEN); }
        if (lift && ((int)(s * 2) & 1)) Txc(6, "SIZE MATTERS NOT.", GREEN);
    } else {                            /* the jump to the stars, from inside */
        int jump = s > 3.4f;
        R(0, 0, W, H, K);
        for (i = 0; i < 40; i++) {
            int sx2 = (int)(hs(i) % 120), sy = (int)(hs(i + 40) % 70);
            if (!jump) R(sx2, sy, 1, 1, WHITE);
            else { int len = (int)((s - 3.4f) * 30); Ln(sx2, sy, 60 + (sx2 - 60) * (1 + len) / 2, 36 + (sy - 36) * (1 + len) / 2, WHITE); }
        }
        R(0, 0, W, 8, DGREY); R(0, 70, W, H - 70, DGREY);
        R(0, 8, 10, 62, GREY); R(110, 8, 10, 62, GREY);
        for (i = 0; i < 8; i++) R(2 + (i % 2) * 110, 12 + (i / 2) * 15, 6, 9, ((int)(t * 3) + i) & 1 ? RED : YELLOW);
        for (i = 0; i < 10; i++) R(10 + i * 10, 74, 7, 5, ((int)(t * 4) + i) % 3 == 0 ? GREEN : DGREY);
        Man(34, 102, 30, BROWN, BROWN, BROWN, 1, 0); R(26, 80, 17, 10, BROWN); R(30, 82, 3, 3, K); R(37, 82, 3, 3, K);
        R(24, 88, 21, 3, DGREY);
        Man(84, 102, 28, WHITE, BROWN, SKIN, 1, 0);
        R(60, 80, 8, 10, DGREY); R(62, 82, 4, 4, YELLOW);
        if (((int)(s * 2) & 1)) Txc(96, jump ? "YAHOO!" : "MAY THE FORCE BE WITH YOU", YELLOW);
    }
}

/* ---- 8: the kids and the pirate treasure ---- */
static void mov_treasure(int shot, float s, double t)
{
    static const unsigned char kc[4] = {RED, YELLOW, SKY, GREEN};
    int i;
    if (shot == 0) {                    /* bikes in the rain */
        R(0, 0, W, 60, GREY); Sea(56, t, BLUE, LGREY); Tri(100, 30, 60, 50, DGREEN); R(92, 22, 6, 14, WHITE); Tri(95, 16, 5, 6, RED); R(94, 25, 2, 2, YELLOW);
        R(0, 80, W, H - 80, DGREEN); R(0, 88, W, 12, DGREY);
        for (i = 0; i < 4; i++) {
            int x = (int)(s * 14) - 10 - i * 16, bob = (int)(sinf((float)t * 10 + i) * 1);
            Ci(x - 4, 94, 3, K); Ci(x + 5, 94, 3, K); Ci(x - 4, 94, 1, LGREY); Ci(x + 5, 94, 1, LGREY); Ln(x - 4, 94, x + 1, 88, LGREY); Ln(x + 1, 88, x + 5, 94, LGREY);
            Man(x, 90 + bob, 12, kc[i], BLUE, SKIN, 0, (float)t * 10 + i);
        }
        for (i = 0; i < 40; i++) { int x = (int)(hs(i) % 130 - t * 40 + 400000) % 130, y = (int)(hs(i + 70) % 109 + t * 150) % 109; Ln(x, y, x - 1, y + 3, LGREY); }
    } else if (shot == 1) {             /* the booby trap */
        int x = 108 - (int)(s * 14), bx = x + 46 - (int)(s * 2);
        float a = (float)t * 6;
        R(0, 0, W, H, K); Ci(60, 60, 44, DGREY); R(0, 90, W, H - 90, BROWN);
        for (i = 0; i < 7; i++) TriD(8 + i * 18, 0, 6, 14 + hs(i) % 16, BROWN);
        R(6, 70, 2, 20, WHITE); Ln(7, 74, 2, 82, WHITE); Ln(7, 74, 12, 82, WHITE); R(4, 64, 6, 6, WHITE); R(5, 66, 1, 2, K); R(8, 66, 1, 2, K); R(2, 62, 10, 2, K);
        Ci(bx, 78, 13, GREY); Ci(bx + (int)(cosf(a) * 7), 78 + (int)(sinf(a) * 7), 2, DGREY); Ci(bx - (int)(cosf(a) * 6), 78 - (int)(sinf(a) * 6), 1, K);
        for (i = 0; i < 4; i++) Man(x - i * 9, 98, 13 + (i & 1) * 3, kc[i], BLUE, SKIN, 1, (float)t * 14 + i);
        if (((int)(s * 3) & 1)) Txc(22, "HEY YOU GUYS!", YELLOW);
    } else if (shot == 2) {             /* the pirate ship in the cavern */
        int x = s > 4 ? 46 + (int)((s - 4) * 7) : 46;
        R(0, 0, W, H, NAVY); for (i = 0; i < 8; i++) TriD(6 + i * 16, 0, 7, 12 + hs(i + 3) % 14, DGREY);
        R(x + 14, 30, 2, 44, BROWN); R(x + 34, 36, 2, 38, BROWN); R(x + 4, 38, 22, 12, WHITE); R(x + 6, 54, 18, 12, WHITE); R(x + 27, 44, 16, 14, WHITE);
        R(x + 8, 42, 3, 4, NAVY); R(x + 30, 50, 4, 3, NAVY); R(x + 16, 26, 8, 5, K); R(x + 19, 27, 2, 2, WHITE);
        for (i = 0; i < 12; i++) R(x - 2 + i / 2, 72 + i, 54 - i, 1, BROWN);
        R(x + 50, 68, 8, 3, BROWN); R(x + 2, 76, 46, 1, YELLOW);
        Sea(82, t, BLUE, SKY); R(0, 92, 42, H - 92, BROWN);
        R(22, 84, 14, 9, BROWN); R(22, 84, 14, 2, YELLOW); R(28, 87, 2, 3, YELLOW); R(23, 81, 12, 3, YELLOW);
        for (i = 0; i < 6; i++) if ((hs(i + (int)(t * 6)) & 3) == 0) R(22 + hs(i) % 14, 76 + hs(i + 5) % 8, 1, 1, WHITE);
        for (i = 0; i < 3; i++) Man(5 + i * 6, 100, 12, kc[i], BLUE, SKIN, 1, 0);
        if (s < 4 && ((int)(s * 2) & 1)) Txc(100, "DOWN HERE IT'S OUR TIME", YELLOW);
    } else if (shot == 3) {             /* the map, by torchlight, in the cellar */
        int fl = ((int)(t * 6) & 7) != 0;
        R(0, 0, W, H, K);
        if (fl) { Ov(58, 62, 52, 40, BROWN); Ov(58, 62, 44, 33, YELLOW); }
        R(30, 44, 58, 44, fl ? WHITE : DGREY); Fr(30, 44, 58, 44, BROWN);
        for (i = 0; i < 16; i++) Ln(34 + (int)(hs(i) % 46), 48 + (int)(hs(i + 9) % 34), 36 + (int)(hs(i + 2) % 48), 50 + (int)(hs(i + 5) % 32), BROWN);
        for (i = 0; i < 9; i++) R(34 + i * 6, 82, 3, 1, BROWN);
        Ln(72, 60, 80, 70, RED); Ln(80, 60, 72, 70, RED); Ci(76, 65, 7, RED);
        for (i = 0; i < 4; i++) Man(8 + i * 34, 104, 16 + (i & 1) * 3, kc[i], BLUE, SKIN, i == 1 ? 1 : 0, 0);
        R(20, 40, 3, 10, DGREY); if (fl) { Tri(21, 26, 7, 14, YELLOW); R(19, 36, 6, 5, ORANGE); }
        if (((int)(s * 2) & 1)) Txc(8, "X MARKS THE SPOT", fl ? RED : DGREY);
    } else if (shot == 4) {             /* the water chute */
        int y = 20 + (int)(s * 11);
        if (y > 76) y = 76;
        R(0, 0, W, H, K);
        for (i = 0; i < 9; i++) TriD(4 + i * 15, 0, 6, 10 + (int)(hs(i) % 10), DGREY);
        for (i = 0; i < 60; i++) { int cx = 20 + i, cy = 14 + i * 4 / 3; R(cx - 10, cy, 20, 4, BLUE); R(cx - 10, cy, 20, 1, SKY); }
        R(0, 92, W, H - 92, BLUE); Sea(92, t, BLUE, WHITE);
        for (i = 0; i < 3; i++) { int ky = y + i * 7, kx = 20 + (ky - 14) * 3 / 4;
            if (ky > 94) continue;
            Man(kx, ky, 15, kc[i], BLUE, SKIN, 1, 0);
            R(kx - 7, ky - 2, 15, 3, WHITE); }
        for (i = 0; i < 10; i++) { int px = 20 + (y - 14) * 3 / 4 - 10 + (int)(hs(i + (int)(t * 8)) % 24);
            R(px, y - 14 + (int)(hs(i) % 16), 2, 2, WHITE); }
        if (((int)(s * 3) & 1)) Txc(8, "AAAAAH!", WHITE);
    } else if (shot == 5) {             /* the bones at the organ keep playing */
        int k = (int)(t * 6) % 7;
        R(0, 0, W, H, NAVY);
        R(20, 10, 80, 50, BROWN);
        for (i = 0; i < 12; i++) R(24 + i * 6, 14 - (i & 1) * 2, 4, 40 + (i & 1) * 4, i & 1 ? LGREY : GREY);
        R(16, 60, 88, 10, BROWN); for (i = 0; i < 14; i++) R(20 + i * 6, 62, 5, 6, i == k ? GREY : WHITE);
        for (i = 0; i < 7; i++) R(22 + i * 12, 62, 3, 4, K);
        R(44, 72, 32, 10, BROWN);
        { int bx = 60, by = 60;
          Ov(bx, by - 42, 6, 6, WHITE); R(bx - 4, by - 40, 2, 3, K); R(bx + 1, by - 40, 2, 3, K); R(bx - 3, by - 35, 7, 1, K);
          R(bx - 7, by - 34, 15, 20, WHITE); for (i = 0; i < 4; i++) R(bx - 7, by - 32 + i * 5, 15, 2, DGREY);
          Ln(bx - 7, by - 30, bx - 14, by - 4 + (k & 1) * 2, WHITE); Ln(bx + 7, by - 30, bx + 14, by - 4 - (k & 1) * 2, WHITE); }
        for (i = 0; i < 3; i++) Man(8 + i * 10, 100, 14, kc[i], BLUE, SKIN, 1, 0);
        for (i = 0; i < 6; i++) { float u = fmodf((float)t * 1.4f + i * 0.17f, 1);
            R(86 + i * 5, 50 - (int)(u * 30), 3, 2, YELLOW); R(88 + i * 5, 48 - (int)(u * 30), 2, 3, YELLOW); }
        if (((int)(s * 2) & 1)) Txc(96, "KEEP PLAYING", WHITE);
    } else {                            /* pockets full, and the ship goes out to sea */
        int x = 20 + (int)(s * 9);
        R(0, 0, W, 48, SKY); R(0, 48, W, 12, YELLOW); Ci(100, 48, 11, WHITE);
        Sea(58, t, BLUE, WHITE); R(0, 92, W, H - 92, BROWN);
        for (i = 0; i < 24; i++) R(2 + (i % 12) * 10, 94 + (i / 12) * 7, 5, 5, YELLOW);
        { R(x + 8, 24, 2, 34, BROWN); R(x + 2, 28, 14, 10, WHITE); R(x + 2, 40, 14, 10, WHITE);
          R(x + 10, 20, 7, 4, K); for (i = 0; i < 9; i++) R(x - 2 + i / 2, 56 + i, 26 - i, 1, BROWN); }
        for (i = 0; i < 4; i++) Man(10 + i * 26, 104, 17 + (i & 1) * 3, kc[i], BLUE, SKIN, 1, 0);
        for (i = 0; i < 8; i++) { float u = fmodf((float)t * 1.1f + i * 0.13f, 1);
            R(6 + i * 26 % 110, 96 - (int)(sinf(u * 3.14f) * 24), 3, 3, YELLOW); }
        if (((int)(s * 2) & 1)) Txc(6, "GOONIES NEVER SAY DIE!", YELLOW);
    }
}

/* ---- 9: the night flight with the reindeer ---- */
static void Sleigh(int x, int y, int n, float ph, double t)
{
    int i;
    for (i = 0; i < n; i++) Deer(x + 22 + i * 17, y, 15, ph + i * 1.3f, i == n - 1);
    Ln(x + 12, y - 8, x + 22 + (n - 1) * 17, y - 9, BROWN);
    TriD(x + 4, y - 14, 10, 10, RED); R(x - 6, y - 24, 6, 14, RED); R(x - 7, y - 4, 24, 2, LGREY);
    R(x - 4, y - 30, 14, 8, BROWN);
    Man(x + 4, y - 14, 16, RED, RED, SKIN, 1, 0); R(x, y - 32, 10, 3, WHITE);
    for (i = 0; i < 5; i++) R(x - 10 - i * 4, y - 20 + (int)(sinf((float)t * 4 + i) * 4), 2, 2, YELLOW);
}
static void mov_sleigh(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* across the moon, over the rooftops */
        int x = 124 - (int)(s * 15);
        R(0, 0, W, H, NAVY); Stars(26, WHITE); Ci(80, 26, 17, YELLOW); Ci(74, 20, 3, LGREY); Ci(86, 32, 4, LGREY);
        for (i = 0; i < 6; i++) { int bx = i * 22 - 6, bt = 72 + (i & 1) * 10;
            R(bx, bt, 20, H - bt, DGREY); Tri(bx + 10, bt - 9, 11, 9, WHITE); R(bx + 14, bt - 16, 4, 8, DGREY);
            R(bx + 4, bt + 6, 5, 6, YELLOW); }
        Sleigh(x, 52, 4, (float)t * 7, t);
        Snow(t, 20, WHITE);
    } else if (shot == 1) {             /* down the chimney, boots last */
        int d = (int)(s * 7);
        R(0, 0, W, 60, NAVY); Stars(18, WHITE); Ci(16, 14, 8, LGREY);
        for (i = 0; i < W; i++) R(i, 60 + abs(i - 60) / 2, 1, H, DGREY);
        for (i = 0; i < W; i += 6) R(i, 58 + abs(i - 60) / 2, 5, 3, WHITE);
        R(50, 30, 24, 32, BROWN); R(48, 26, 28, 5, GREY); R(50, 26, 24, 2, WHITE);
        if (d < 26) { int hy = 26 - d;
            R(54, hy, 16, 16, RED); R(52, hy + 16, 20, 4, WHITE);
            if (d < 14) { Ci(62, hy - 5, 6, SKIN); R(56, hy - 10, 13, 5, RED); Tri(62, hy - 18, 5, 9, RED); R(68, hy - 18, 3, 3, WHITE); }
        } else { R(54, 26, 7, 6, K); R(64, 26, 7, 6, K);
            if (((int)(s * 3) & 1)) Txc(8, "DOWN THE CHIMNEY HE CAME", WHITE); }
        Snow(t, 16, WHITE);
    } else if (shot == 2) {             /* stockings, a sack, and the biscuit */
        int bite = s > 4;
        R(0, 0, W, 86, BROWN); R(0, 86, W, H - 86, DGREY);
        Tree(26, 86, 50, t, 1);
        R(60, 46, 56, 6, BROWN); R(62, 52, 3, 34, BROWN); R(112, 52, 3, 34, BROWN);
        R(66, 32, 50, 14, DGREY); Fire(68, 84, 44, t);
        for (i = 0; i < 3; i++) { R(70 + i * 15, 46, 9, 12, i & 1 ? GREEN : RED); R(70 + i * 15, 56, 9, 4, WHITE); }
        R(96, 90, 22, 12, RED); R(96, 88, 22, 3, DGREY);
        Man(56, 100, 26, RED, RED, SKIN, 1, 0); R(52, 78, 10, 3, WHITE); Tri(56, 70, 4, 8, RED);
        R(16, 92, 14, 8, WHITE); if (!bite) Ci(23, 92, 4, YELLOW); else Ci(23, 92, 4, BROWN);
        R(34, 88, 7, 12, SKY); if (!bite) R(35, 90, 5, 9, WHITE);
        if (bite && ((int)(s * 2) & 1)) Txc(8, "THE STOCKINGS WERE HUNG", WHITE);
    } else if (shot == 3) {             /* the workshop bench */
        int b = (int)(t * 6) & 1;
        R(0, 0, W, 76, DGREEN); R(0, 76, W, H - 76, BROWN);
        for (i = 0; i < 4; i++) { R(2 + i * 31, 6, 26, 24, BROWN); R(5 + i * 31, 9, 20, 18, DGREY);
            for (shot = 0; shot < 3; shot++) R(7 + i * 31 + shot * 6, 12 + (shot & 1) * 8, 5, 5, (int)(hs(i * 3 + shot) % 5) + RED); }
        shot = 3;
        R(0, 72, W, 6, BROWN);
        for (i = 0; i < 6; i++) { int ex = 10 + i * 20, up = ((int)(t * 5) + i) & 1;
            Man(ex, 100, 22, i & 1 ? GREEN : RED, DGREEN, SKIN, up ? 1 : 0, 0);
            Tri(ex, 80, 4, 7, i & 1 ? GREEN : RED);
            R(ex + 5, 84 - up * 4, 5, 2, GREY); R(ex + 8, 82 - up * 4, 2, 5, BROWN);
            R(ex - 6, 70, 9, 4, (int)(hs(i) % 5) + RED); }
        for (i = 0; i < 7; i++) R((i * 18 - (int)(t * 30) % 18 + 18) % 126 - 6, 66, 10, 5, b ? YELLOW : ORANGE);
        if (((int)(s * 2) & 1)) Txc(100, "TAP TAP TAP", YELLOW);
    } else if (shot == 4) {             /* the very long list */
        int n = (int)(s * 2);
        R(0, 0, W, H, DGREY); R(0, 70, W, H - 70, BROWN);
        R(34, 0, 52, 70 + (int)(s * 5), WHITE); Fr(34, 0, 52, 70 + (int)(s * 5), LGREY);
        for (i = 0; i < 14; i++) { R(38, 8 + i * 6, 32 + (int)(hs(i) % 10), 2, DGREY);
            if (i < n) { Ln(74, 8 + i * 6, 77, 12 + i * 6, RED); Ln(77, 12 + i * 6, 82, 5 + i * 6, RED); } }
        Ov(60, 72 + (int)(s * 5), 28, 5, LGREY);
        Man(16, 96, 30, RED, RED, SKIN, 1, 0); R(10, 72, 13, 4, WHITE); Ci(16, 66, 6, SKIN); Tri(16, 54, 5, 9, RED);
        { int qy = 8 + (n % 14) * 6; Ln(96, qy + 14, 90, qy, BROWN); Ln(90, qy, 88, qy - 10, WHITE); }
        if (((int)(s * 2) & 1)) Txc(100, "TWICE OVER", WHITE);
    } else if (shot == 5) {             /* the reindeer get their supper */
        R(0, 0, W, 86, BROWN); R(0, 86, W, H - 86, YELLOW);
        for (i = 0; i < 6; i++) R(2 + i * 21, 0, 4, 86, DGREY);
        R(0, 12, W, 4, DGREY); R(86, 22, 28, 24, NAVY); Fr(86, 22, 28, 24, DGREY);
        for (i = 0; i < 3; i++) Deer(16 + i * 30, 96, 24, (float)t * 2 + i, i == 2);
        R(4, 88, 30, 10, BROWN); for (i = 0; i < 7; i++) R(6 + i * 4, 84, 3, 5, ORANGE);
        Man(100, 100, 26, RED, RED, SKIN, 1, 0); R(95, 78, 11, 3, WHITE);
        for (i = 0; i < 5; i++) R(86 + (int)(hs(i) % 24), 86 + (int)(hs(i + 2) % 10), 5, 2, ORANGE);
        if (((int)(s * 2) & 1)) Txc(6, "ON COMET! ON CUPID!", YELLOW);
    } else if (shot == 6) {             /* morning: boot prints, crumbs, and a carrot top */
        R(0, 0, W, 90, BROWN); R(0, 90, W, H - 90, LGREY);
        Tree(26, 90, 48, t, 1);
        R(60, 46, 56, 6, BROWN); R(62, 52, 3, 38, BROWN); R(112, 52, 3, 38, BROWN); R(66, 32, 50, 14, DGREY);
        for (i = 0; i < 3; i++) { R(70 + i * 15, 46, 9, 14, i & 1 ? GREEN : RED); R(70 + i * 15, 58, 9, 4, WHITE);
            Gift(70 + i * 15, 90, 11, 11, (int)(hs(i) % 5) + RED, WHITE); }
        for (i = 0; i < 5; i++) { R(6 + i * 11, 96 + (i & 1) * 6, 7, 4, GREY); }
        R(16, 84, 14, 7, WHITE); for (i = 0; i < 5; i++) R(17 + (int)(hs(i) % 12), 82 + (int)(hs(i + 2) % 4), 2, 2, BROWN);
        R(34, 86, 9, 4, ORANGE); R(42, 85, 5, 2, DGREEN);
        if (((int)(s * 2) & 1)) Txc(6, "HE CAME WITH A BOUND", YELLOW);
    } else {                            /* away over the sky */
        int x = -30 + (int)(s * 22), y = 70 - (int)(s * 7);
        R(0, 0, W, H, NAVY); Stars(30, WHITE);
        for (i = 0; i < 5; i++) { int bx = i * 26 - 4; R(bx, 88, 24, H - 88, DGREY); Tri(bx + 12, 80, 13, 9, WHITE); }
        Sleigh(x, y, 4, (float)t * 7, t);
        for (i = 0; i < 12; i++) R(x - 14 - i * 5, y - 16 + (int)(sinf((float)t * 3 + i * 0.6f) * 7), 2, 2, i & 1 ? YELLOW : WHITE);
        Snow(t, 18, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "TO ALL A GOOD NIGHT!", YELLOW);
    }
}

/* ---- 10: the snowman who came to life ---- */
static void mov_snowman(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* a boy builds him in the garden */
        int st = (int)(s / 1.5f), h = 12 + st * 8;
        R(0, 0, W, 66, SKY); R(0, 66, W, H - 66, WHITE); Hill(70, 4, WHITE);
        R(0, 10, 44, 56, RED); Tri(22, 0, 26, 11, DGREY); R(10, 24, 12, 14, YELLOW); R(28, 40, 12, 26, BROWN);
        for (i = 0; i < 3; i++) { R(50 + i * 26, 38, 4, 24, BROWN); Tri(52 + i * 26, 20, 11, 20, WHITE); }
        if (h > 32) Snowman(78, 102, 34, t, 0);
        else { Ov(78, 100, h / 2 + 6, h / 3 + 4, WHITE); if (h > 19) Ov(78, 92 - h / 3, h / 3 + 2, h / 4 + 2, WHITE); }
        Man(50, 102, 26, RED, BLUE, SKIN, 1, 0); R(45, 80, 11, 3, YELLOW);
        Snow(t, 14, WHITE);
    } else if (shot == 1) {             /* midnight: he turns and raises a hand */
        int wake = s > 3;
        R(0, 0, W, H, NAVY); Stars(22, WHITE); Ci(100, 16, 9, LGREY);
        R(0, 84, W, H - 84, WHITE);
        R(0, 6, 46, 78, DGREY); R(6, 42, 16, 22, wake ? YELLOW : NAVY); R(28, 42, 14, 22, NAVY); Tri(22, 0, 28, 8, DGREY);
        if (wake) { Man(14, 64, 18, RED, RED, SKIN, 1, 0); }
        Snowman(80, 96, 36, t, wake);
        if (wake) for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t * 2; R(80 + (int)(cosf(a) * 22), 70 + (int)(sinf(a) * 18), 2, 2, SKY); }
        Snow(t, 16, WHITE);
        if (wake && ((int)(s * 2) & 1)) Txc(8, "HELLO!", SKY);
    } else if (shot == 2) {             /* trouble in the kitchen */
        int on = ((int)(t * 4) & 1);
        R(0, 0, W, 84, SKY); R(0, 84, W, H - 84, LGREY);
        R(0, 30, W, 6, BROWN); for (i = 0; i < 6; i++) R(4 + i * 20, 18, 14, 12, (int)(hs(i) % 5) + RED);
        R(4, 52, 32, 32, WHITE); Fr(4, 52, 32, 32, LGREY); R(8, 56, 24, 16, on ? YELLOW : SKY); R(6, 76, 28, 5, GREY);
        R(84, 48, 32, 36, DGREY); R(88, 52, 24, 20, on ? ORANGE : K); R(86, 74, 28, 6, GREY);
        Snowman(56, 92, 34, t, 1);
        for (i = 0; i < 6; i++) R(40 + (int)(hs(i + (int)(t * 5)) % 44), 60 + (int)(hs(i * 3) % 30), 3, 3, SKY);
        R(48, 90, 18, 4, BLUE);
        if (((int)(s * 2) & 1)) Txc(6, "BRR! LOVELY!", SKY);
    } else if (shot == 3) {             /* hand in hand over the sea */
        int y = 40 + (int)(sinf((float)t * 1.2f) * 10), x = 20 + (int)(s * 9);
        R(0, 0, W, 76, NAVY); Stars(24, WHITE); Ci(26, 20, 12, LGREY);
        Sea(76, t, BLUE, SKY);
        for (i = 0; i < 4; i++) Bird(90 + i * 8 - (i & 1) * 20, 26 + i * 9, t, WHITE);
        Snowman(x, y + 22, 22, t, 0);
        Man(x + 16, y + 20, 18, RED, BLUE, SKIN, 2, 0); R(x + 12, y + 3, 9, 3, YELLOW);
        Ln(x + 6, y + 10, x + 12, y + 8, BROWN);
        for (i = 0; i < 10; i++) R((int)(hs(i * 5) % 120), (int)(hs(i) % 70), 1, 1, WHITE);
        Snow(t, 12, WHITE);
    } else if (shot == 4) {             /* a whole party of them, dancing */
        int i2;
        R(0, 0, W, H, NAVY); Stars(20, WHITE); R(0, 80, W, H - 80, WHITE); Hill(84, 3, WHITE);
        for (i = 0; i < 4; i++) { int sx = 14 + i * 30, bob = (int)(sinf((float)t * 4 + i * 1.5f) * 3);
            Snowman(sx, 104 + bob, 30 + (i & 1) * 4, t + i, 1); }
        for (i2 = 0; i2 < 9; i2++) { int lx = 6 + i2 * 14;
            R(lx, 20 + (int)(sinf(lx * 0.1f) * 3), 3, 3, (int)(hs(i2) % 5) + RED); }
        for (i2 = 0; i2 < W; i2 += 4) R(i2, 22 + (int)(sinf(i2 * 0.1f) * 3), 4, 1, DGREY);
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "DANCING!", SKY);
    } else if (shot == 5) {             /* a ride through the wood, very fast */
        int x = -20 + (int)(s * 20);
        R(0, 0, W, 72, NAVY); Stars(16, WHITE); R(0, 72, W, H - 72, WHITE); Hill(78, 4, WHITE);
        for (i = 0; i < 6; i++) { int tx = (int)(i * 24 - t * 40 + 600) % 144 - 12;
            Tri(tx, 24 + (i & 1) * 8, 11, 48, DGREEN); R(tx - 1, 70, 3, 4, BROWN); }
        R(x, 88, 26, 7, DGREY); Ci(x + 2, 98, 6, K); Ci(x + 24, 98, 6, K);
        Ci(x + 2, 98, 2, LGREY); Ci(x + 24, 98, 2, LGREY); R(x + 20, 80, 9, 9, DGREY);
        Snowman(x + 6, 88, 20, t, 0);
        Man(x + 18, 86, 16, RED, BLUE, SKIN, 1, 0); return;
        for (i = 0; i < 9; i++) R(x - 6 - i * 5, 84 + (int)(hs(i) % 12), 3, 2, WHITE);
        Snow(t, 18, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "HOLD ON TIGHT", SKY);
    } else if (shot == 6) {             /* the cat is not sure about any of this */
        int hiss = s > 3.4f;
        R(0, 0, W, 84, SKY); R(0, 84, W, H - 84, LGREY);
        R(0, 20, W, 4, BROWN); for (i = 0; i < 5; i++) R(6 + i * 24, 8, 14, 12, (int)(hs(i) % 5) + RED);
        R(78, 40, 40, 44, WHITE); Fr(78, 40, 40, 44, LGREY); R(98, 40, 2, 44, LGREY); R(78, 62, 40, 2, LGREY);
        Snowman(40, 100, 36, t, hiss);
        Cat(84, 100, DGREY, t);
        if (hiss) { for (i = 0; i < 7; i++) R(64 + (int)(hs(i) % 16), 78 + (int)(hs(i + 3) % 12), 2, 2, WHITE);
            if (((int)(s * 3) & 1)) Txc(6, "SSSSS!", DGREY); }
        Snow(t, 10, WHITE);
    } else {                            /* morning: a hat, a scarf, and a puddle */
        R(0, 0, W, 64, SKY); R(0, 64, W, H - 64, WHITE); Ci(96, 18, 10, YELLOW);
        R(0, 8, 44, 56, RED); Tri(22, 0, 26, 9, DGREY); R(10, 22, 12, 14, YELLOW);
        Ov(74, 98, 20, 7, LGREY); Ov(74, 97, 14, 4, SKY);
        R(66, 88, 16, 4, K); R(69, 83, 10, 6, K);
        R(60, 94, 24, 3, RED); R(84, 94, 5, 7, RED);
        R(72, 95, 2, 2, K); R(78, 96, 2, 2, K); R(75, 99, 3, 1, ORANGE);
        Man(36, 102, 26, RED, BLUE, SKIN, 0, 0); R(31, 80, 11, 3, YELLOW);
        if (((int)(s * 2) & 1)) Txc(8, "OH...", SKY);
    }
}

/* ---- 11: the green grump who took the village's Christmas ---- */
static void Grump(int x, int y, int h, int arms, int grin, double t)
{
    int w = h / 3, hd = h / 4;
    R(x - w / 2, y - h + hd, w, h - hd - 2, GREEN);
    for (hd = 0; hd < 8; hd++) R(x - w / 2 - 1 + hd * 2, y - h + h / 4 - 1 - (hd & 1), 2, 3, GREEN);
    hd = h / 4;
    Ov(x, y - h + hd / 2, hd * 3 / 4, hd / 2 + 2, GREEN);
    R(x - 3, y - h + hd / 2 - 2, 2, 2, YELLOW); R(x + 1, y - h + hd / 2 - 2, 2, 2, YELLOW);
    if (grin) { R(x - 4, y - h + hd / 2 + 2, 9, 2, WHITE); R(x - 1, y - h + hd / 2 + 2, 1, 2, K); }
    else R(x - 3, y - h + hd / 2 + 3, 7, 1, DGREEN);
    R(x - 4, y - 4, 5, 4, GREEN); R(x + 1, y - 4, 5, 4, GREEN);
    if (arms) { Ln(x - w / 2, y - h + hd + 2, x - w / 2 - 7, y - h + hd - 5, GREEN); Ln(x + w / 2, y - h + hd + 2, x + w / 2 + 7, y - h + hd - 5, GREEN); }
    else { Ln(x - w / 2, y - h + hd + 2, x - w / 2 - 5, y - h / 3, GREEN); Ln(x + w / 2, y - h + hd + 2, x + w / 2 + 5, y - h / 3, GREEN); }
    R(x - 2, y - h - 2, 5, 3, RED); Tri(x + 3, y - h - 6, 3, 5, RED); R(x + 4, y - h - 7, 3, 3, WHITE);
}
static void mov_grump(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* looking down from the cave at the lights below */
        R(0, 0, W, H, NAVY); Stars(22, WHITE);
        Mountain(24, 109, 50, 74, DGREY, LGREY); Mountain(94, 109, 44, 56, DGREY, LGREY);
        R(10, 40, 26, 18, K); Ov(23, 40, 14, 7, K);
        Grump(23, 58, 22, s > 4, 1, t);
        R(0, 86, W, H - 86, WHITE);
        for (i = 0; i < 9; i++) { int bx = 4 + i * 13; R(bx, 92, 10, 12, DGREY); Tri(bx + 5, 86, 6, 7, WHITE);
            R(bx + 3, 95, 4, 4, ((int)(t * 2) + i) & 3 ? YELLOW : ORANGE); }
        for (i = 0; i < 14; i++) R(2 + i * 9, 88 + (int)(sinf(i * 0.9f) * 2), 2, 2, (int)(hs(i) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(70, "HMPH.", GREEN);
    } else if (shot == 1) {             /* the dog with one antler pulls the sled */
        int x = -20 + (int)(s * 13);
        R(0, 0, W, 72, NAVY); Stars(16, WHITE); R(0, 72, W, H - 72, WHITE); Hill(76, 4, WHITE);
        Dog(x, 96, (float)t * 10); Ln(x + 6, 88, x + 6, 82, BROWN); Ln(x + 6, 82, x + 2, 76, BROWN); Ln(x + 6, 82, x + 10, 76, BROWN);
        Ln(x + 8, 92, x + 22, 94, LGREY);
        R(x + 22, 84, 34, 12, BROWN); R(x + 20, 96, 38, 2, LGREY);
        for (i = 0; i < 7; i++) Gift(x + 22 + (i % 4) * 9, 84 - (i / 4) * 10, 8, 9, (int)(hs(i) % 5) + RED, WHITE);
        Grump(x + 62, 96, 24, 0, 1, t);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "ONE MORE HOUSE", GREEN);
    } else if (shot == 2) {             /* a whole tree, up the chimney */
        int up = (int)(s * 5);
        R(0, 0, W, 90, PURPLE); R(0, 90, W, H - 90, BROWN);
        R(0, 0, W, 12, DGREY); R(78, 12, 26, 78, DGREY); R(82, 16, 18, 74, K);
        for (i = 0; i < 4; i++) { R(6 + i * 28, 20, 20, 16, DGREEN); R(10 + i * 28, 36, 12, 10, BROWN); }
        { int ty = 92 - up; Tri(90, ty - 36, 15, 36, DGREEN); R(88, ty - 2, 5, 6, BROWN);
          for (i = 0; i < 6; i++) R(84 + (int)(hs(i) % 12), ty - 30 + (int)(hs(i + 3) % 26), 2, 2, i & 1 ? RED : YELLOW); }
        Grump(50, 102, 26, 1, 1, t);
        if (((int)(s * 2) & 1)) Txc(8, "UP IT GOES", GREEN);
    } else if (shot == 3) {             /* the sled teeters on the clifftop */
        float tilt = s < 4 ? 0 : (s - 4) * 0.08f;
        int lift = s > 5.4f;
        R(0, 0, W, H, NAVY); Stars(20, WHITE);
        R(0, 70, 60, H - 70, WHITE); for (i = 0; i < 20; i++) R(56 + i / 3, 70 + i * 2, 6, 2, LGREY);
        { int sx = 44, sy = 62 + (int)(tilt * 40);
          R(sx, sy, 40, 13, BROWN); R(sx - 2, sy + 13, 44, 2, LGREY);
          for (i = 0; i < 8; i++) Gift(sx + 2 + (i % 4) * 10, sy - (i / 4) * 11, 9, 10, (int)(hs(i) % 5) + RED, WHITE);
          if (lift) { Grump(sx + 6, sy + 24, 26, 1, 0, t); for (i = 0; i < 9; i++) { float a = i * 0.7f + (float)t * 3;
                R(sx + 20 + (int)(cosf(a) * 20), sy - 6 + (int)(sinf(a) * 14), 2, 2, YELLOW); } }
          else Grump(28, 84, 24, 1, 0, t); }
        Dog(16, 92, 0);
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, lift ? "HEAVE!" : "AT THE EDGE", GREEN);
    } else if (shot == 4) {             /* the village sings anyway, in a ring */
        R(0, 0, W, 78, NAVY); Stars(18, WHITE); R(0, 78, W, H - 78, WHITE); Hill(82, 3, WHITE);
        for (i = 0; i < 7; i++) { int cx = 10 + i * 17, cy = 96 - (i == 3 ? 4 : 0);
            Man(cx, cy, 18 + (int)(hs(i) % 4), (int)(hs(i + 2) % 5) + RED, DGREY, SKIN, 2, 0);
            if (((int)(t * 2) + i) & 1) { R(cx + 5, cy - 26, 2, 4, YELLOW); R(cx + 7, cy - 27, 3, 2, YELLOW); } }
        for (i = 0; i < 10; i++) { float u = fmodf((float)t * 0.6f + i * 0.1f, 1);
            int nx = 8 + i * 12 + (int)(sinf(u * 6 + i) * 5), ny = 66 - (int)(u * 46);
            R(nx, ny, 2, 5, WHITE); R(nx + 2, ny - 1, 3, 2, WHITE); }
        R(0, 70, W, 2, DGREY);
        if (((int)(s * 2) & 1)) Txc(6, "LA LA LA LA", WHITE);
    } else if (shot == 5) {             /* a look through somebody else's window */
        int i2;
        R(0, 0, W, H, NAVY); Stars(20, WHITE); R(0, 92, W, H - 92, WHITE);
        R(16, 18, 88, 74, DGREY); R(22, 24, 76, 62, YELLOW); R(58, 18, 4, 74, DGREY); R(16, 52, 88, 4, DGREY);
        Tree(40, 84, 34, t, 1);
        for (i2 = 0; i2 < 3; i2++) Man(72 + i2 * 11, 84, 18 + (i2 & 1) * 5, (int)(hs(i2) % 5) + RED, DGREY, SKIN, 1, 0);
        Grump(10, 104, 26, 0, 0, t);
        for (i = 0; i < 5; i++) R(8 + (int)(hs(i) % 10), 60 + (int)(hs(i + 2) % 20), 2, 2, GREEN);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "SINGING? STILL?", GREEN);
    } else if (shot == 6) {             /* back down the hill with the whole lot */
        int x = -24 + (int)(s * 15);
        R(0, 0, W, 66, NAVY); Stars(18, WHITE); R(0, 66, W, H - 66, WHITE);
        for (i = 0; i < 24; i++) R(i * 5, 66 + i * 1, 6, 3, LGREY);
        Dog(x, 90, (float)t * 12); Ln(x + 8, 86, x + 24, 88, LGREY);
        R(x + 24, 76, 36, 12, BROWN); R(x + 22, 88, 40, 2, LGREY);
        for (i = 0; i < 8; i++) Gift(x + 24 + (i % 4) * 9, 76 - (i / 4) * 10, 8, 9, (int)(hs(i) % 5) + RED, WHITE);
        Grump(x + 66, 90, 26, 1, 1, t);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "BACK THEY GO", RED);
    } else {                            /* the heart grows and the feast goes on */
        float k = s < 4 ? 1 + s * 0.4f : 2.6f + sinf((float)t * 5) * 0.2f;
        int r = (int)(4 * k);
        R(0, 0, W, 84, PURPLE); R(0, 84, W, H - 84, BROWN);
        R(4, 58, W - 8, 10, BROWN); R(2, 68, W - 4, 3, DGREY);
        for (i = 0; i < 5; i++) { R(10 + i * 22, 50, 14, 8, (int)(hs(i) % 5) + RED); R(12 + i * 22, 46, 10, 5, YELLOW); }
        Ov(60, 44, 11, 7, BROWN); R(54, 38, 13, 7, BROWN);
        Grump(24, 100, 30, 1, 1, t); Dog(96, 102, 0);
        Ci(24 - r / 2, 62 - r, r, RED); Ci(24 + r / 2, 62 - r, r, RED); TriD(24, 62 - r, r + r / 2, r + r / 2, RED);
        Crowd(104, 4, 14, t);
        if (((int)(s * 2) & 1)) Txc(8, "THREE SIZES THAT DAY", RED);
    }
}

/* ---- 12: the little deer with the bright nose ---- */
static void mov_rnose(int shot, float s, double t)
{
    int i, gl = ((int)(t * 6) & 1);
    if (shot == 0) {                    /* the stable: the others turn away */
        R(0, 0, W, 94, DGREY); R(0, 94, W, H - 94, YELLOW);
        for (i = 0; i < 5; i++) R(2 + i * 25, 0, 3, 94, GREY);
        R(0, 10, W, 4, GREY); R(12, 20, 28, 22, NAVY); Fr(12, 20, 28, 22, GREY);
        for (i = 0; i < 9; i++) R(4 + (int)(hs(i) % 110), 96 + (int)(hs(i + 4) % 12), 7, 2, ORANGE);
        Deer(22, 94, 26, 0, 0); Deer(54, 94, 28, 0, 0);
        Deer(90, 96, 20, (float)t * 2, 1);
        if (gl) Ci(104, 80, 4, RED);
        if (((int)(s * 2) & 1)) Txc(6, "NOT YOU.", WHITE);
    } else if (shot == 1) {             /* out in the snow on his own */
        R(0, 0, W, H, NAVY); Stars(24, WHITE); R(0, 82, W, H - 82, WHITE); Hill(86, 5, WHITE);
        for (i = 0; i < 4; i++) { Tri(14 + i * 32, 50 + (i & 1) * 8, 11, 34, DGREEN); R(13 + i * 32, 84, 3, 4, BROWN); }
        Deer(58, 100, 18, (float)t * 3, 1);
        Ci(70, 86, gl ? 4 : 3, RED);
        for (i = 0; i < 10; i++) { float a = i * 0.628f; R(70 + (int)(cosf(a) * (gl ? 9 : 7)), 86 + (int)(sinf(a) * (gl ? 9 : 7)), 2, 2, ORANGE); }
        Snow(t, 20, WHITE);
    } else if (shot == 2) {             /* in the storm there is only the nose */
        int d = (int)(s * 3);
        R(0, 0, W, H, LGREY);
        for (i = 0; i < 90; i++) { int x = (int)(hs(i) % 140 - t * 90 + 900000) % 140 - 10, y = (int)(hs(i + 30) % 109 + t * 40) % 109;
            R(x, y, 3, 1, WHITE); }
        if (d > 2) { Deer(54, 100, 18, (float)t * 3, 0); }
        Ci(66, 86, gl ? 5 : 4, RED); Ci(66, 86, 2, ORANGE);
        for (i = 0; i < 20; i++) { float a = i * 0.314f; R(66 + (int)(cosf(a) * 12), 86 + (int)(sinf(a) * 12), 2, 2, ORANGE); }
        if (((int)(s * 2) & 1)) Txc(8, "WHO GOES THERE", WHITE);
    } else if (shot == 3) {             /* the island where the odd toys live */
        int b = (int)(t * 3) & 1;
        R(0, 0, W, 72, PURPLE); Stars(14, WHITE); R(0, 72, W, H - 72, WHITE); Hill(78, 4, WHITE);
        R(6, 44, 10, 28, SKY); Tri(11, 32, 8, 13, SKY); R(9, 50, 4, 4, YELLOW);
        { int tx = 30 + (int)(s * 5);
          R(tx, 84, 22, 12, RED); R(tx + 22, 88, 10, 8, RED); R(tx + 4, 78, 9, 7, DGREY);
          for (i = 0; i < 3; i++) { R(tx + 2 + i * 8, 96, 7, 7, YELLOW); R(tx + 3 + i * 8, 97, 5, 5, BROWN); } }
        { int bx = 82; R(bx, 86, 24, 9, BROWN); TriD(bx + 12, 95, 11, 5, BROWN); R(bx + 10, 74, 2, 12, BROWN);
          Tri(bx + 14, 74, 7, 12, WHITE); Ci(bx + 2, 100, 4, DGREY); Ci(bx + 20, 100, 4, DGREY); }
        { int dx = 58; Ov(dx, 96, 7, 6, SKY); Ov(dx, 86, 5, 5, SKY); R(dx - 3, 84, 2, 2, K); R(dx + 1, 84, 2, 2, K);
          Tri(dx, 76, 4, 6, b ? RED : YELLOW); }
        Snow(t, 12, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "THE ISLAND OF MISFIT TOYS", SKY);
    } else if (shot == 4) {             /* the team cannot see; the nose is asked for */
        R(0, 0, W, H, LGREY);
        for (i = 0; i < 70; i++) { int x = (int)(hs(i) % 140 - t * 70 + 900000) % 140 - 10; R(x, (int)(hs(i + 9) % 109), 3, 1, WHITE); }
        R(8, 50, 34, 16, RED); TriD(16, 66, 9, 7, RED); Man(22, 58, 15, RED, RED, SKIN, 2, 0); R(18, 44, 10, 3, WHITE);
        for (i = 0; i < 2; i++) Deer(54 + i * 20, 70, 16, (float)t * 4 + i, 0);
        Deer(96, 70, 16, (float)t * 4, 1); Ci(108, 58, gl ? 5 : 4, RED);
        for (i = 0; i < 16; i++) { float a = i * 0.39f; R(108 + (int)(cosf(a) * 14), 58 + (int)(sinf(a) * 14), 2, 2, ORANGE); }
        if (((int)(s * 2) & 1)) Txc(8, "LEAD THE WAY", RED);
    } else if (shot == 5) {             /* the helper who would rather look at teeth */
        int i2;
        R(0, 0, W, 88, GREEN); R(0, 88, W, H - 88, BROWN);
        R(0, 14, W, 4, DGREEN);
        for (i = 0; i < 4; i++) { R(6 + i * 30, 56, 22, 32, BROWN); R(9 + i * 30, 60, 16, 10, DGREY);
            for (i2 = 0; i2 < 3; i2++) R(10 + i * 30 + i2 * 6, 74, 4, 10, (int)(hs(i * 3 + i2) % 5) + RED); }
        Man(96, 100, 26, GREEN, DGREEN, SKIN, 1, 0); Tri(96, 70, 5, 8, GREEN);
        R(88, 56, 20, 14, WHITE); for (i = 0; i < 5; i++) R(90 + i * 4, 58, 3, 5, WHITE);
        R(92, 64, 3, 4, K); R(100, 64, 3, 4, K);
        Man(30, 100, 24, RED, DGREEN, SKIN, 0, 0); Tri(30, 72, 5, 8, RED);
        if (((int)(s * 2) & 1)) Txc(6, "I WANT TO BE A DENTIST!", WHITE);
    } else if (shot == 6) {             /* the big white one is friendlier than he looks */
        int friend = s > 4;
        R(0, 0, W, H, NAVY); Stars(18, WHITE); R(0, 84, W, H - 84, WHITE); Hill(88, 4, WHITE);
        for (i = 0; i < 3; i++) Mountain(16 + i * 46, 86, 28, 34 + (int)(hs(i) % 12), LGREY, WHITE);
        { int mx = 76; Ov(mx, 90, 17, 15, WHITE); Ov(mx, 68, 11, 11, WHITE);
          R(mx - 5, 64, 3, 3, SKY); R(mx + 2, 64, 3, 3, SKY);
          if (friend) { R(mx - 5, 72, 11, 3, WHITE); R(mx - 4, 72, 2, 3, K); }
          else { for (i = 0; i < 5; i++) Tri(mx - 6 + i * 3, 72, 1, 4, WHITE); }
          Ln(mx - 16, 84, mx - 26, friend ? 74 : 88, WHITE); Ln(mx + 16, 84, mx + 26, 88, WHITE); }
        Deer(24, 100, 20, friend ? 0 : (float)t * 6, 1); if (((int)(t * 6) & 1)) Ci(36, 86, 4, RED);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, friend ? "BUMBLES BOUNCE!" : "RUN!", WHITE);
    } else {                            /* away they go, the red light in front */
        int x = -40 + (int)(s * 22), y = 56 + (int)(sinf((float)t * 2) * 7);
        R(0, 0, W, H, NAVY); Stars(28, WHITE); Ci(22, 20, 10, LGREY);
        R(0, 92, W, H - 92, WHITE); Hill(96, 3, WHITE);
        for (i = 0; i < 4; i++) { Tri(10 + i * 34, 72, 9, 24, DGREEN); }
        for (i = 0; i < 3; i++) Deer(x + i * 18, y, 15, (float)t * 7 + i, 0);
        Deer(x + 54, y - 2, 15, (float)t * 7, 1); Ci(x + 66, y - 13, gl ? 4 : 3, RED);
        Ln(x - 4, y - 8, x + 54, y - 10, BROWN);
        TriD(x - 10, y - 14, 9, 9, RED); R(x - 18, y - 24, 6, 12, RED); Man(x - 10, y - 14, 14, RED, RED, SKIN, 1, 0);
        for (i = 0; i < 10; i++) R(x + 70 + i * 4, y - 13 + (int)(sinf((float)t * 4 + i) * 3), 2, 1, ORANGE);
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "OFF THEY GO", RED);
    }
}

/* ---- 13: the miser and the three night visitors ---- */
static void mov_ghosts(int shot, float s, double t)
{
    int i, fl = ((int)(t * 5) & 3) != 0;
    if (shot == 0) {                    /* one candle, two desks */
        R(0, 0, W, 88, DGREY); R(0, 88, W, H - 88, BROWN);
        R(0, 10, W, 3, GREY);
        R(6, 60, 44, 10, BROWN); R(10, 70, 4, 20, BROWN); R(42, 70, 4, 20, BROWN);
        R(70, 62, 44, 10, BROWN); R(74, 72, 4, 18, BROWN); R(106, 72, 4, 18, BROWN);
        Man(26, 60, 28, K, K, SKIN, 0, 0); Man(90, 62, 26, DGREY, DGREY, SKIN, 0, 0);
        R(84, 44, 13, 4, GREY);
        R(50, 52, 3, 10, WHITE); if (fl) { Tri(51, 44, 3, 8, YELLOW); Ci(51, 48, 7, YELLOW); }
        for (i = 0; i < 4; i++) R(58 + i * 14, 20, 10, 14, GREY);
        if (((int)(s * 2) & 1)) Txc(100, "BAH! HUMBUG!", WHITE);
    } else if (shot == 1) {             /* the chains at the door */
        int sh = (int)(sinf((float)t * 9) * 2);
        R(0, 0, W, H, DGREY); R(0, 90, W, H - 90, BROWN);
        R(60, 14, 44, 76, BROWN); Fr(60, 14, 44, 76, GREY); Ci(66, 54, 2, YELLOW);
        { int gx = 82 + sh;
          Ov(gx, 54, 15, 24, LGREY); Ov(gx, 30, 9, 9, LGREY);
          R(gx - 4, 28, 3, 4, K); R(gx + 2, 28, 3, 4, K); R(gx - 4, 36, 9, 3, K);
          for (i = 0; i < 7; i++) Ci(gx - 16 + i * 6, 62 + (int)(sinf(i * 0.9f + (float)t * 6) * 4), 2, GREY);
          for (i = 0; i < 5; i++) Ci(gx + 14, 40 + i * 9, 2, GREY); }
        Man(22, 96, 30, K, K, SKIN, 1, 0); R(16, 70, 13, 4, WHITE);
        R(8, 60, 3, 9, WHITE); if (fl) Ci(9, 58, 5, YELLOW);
        if (((int)(s * 2) & 1)) Txc(6, "THE CHAIN I FORGED IN LIFE", WHITE);
    } else if (shot == 2) {             /* the first visitor shows him a schoolroom */
        int r = 14 + (int)(s * 5);
        R(0, 0, W, H, K);
        Ci(70, 48, r > 40 ? 40 : r, WHITE); Ci(70, 48, (r > 40 ? 40 : r) - 3, LGREY);
        { int cr = (r > 36 ? 36 : r) - 6;
          if (cr > 6) { R(70 - cr, 48 - cr / 2, cr * 2, cr, BROWN);
            for (i = 0; i < 3; i++) R(70 - cr + 4 + i * (cr * 2 / 3), 48, 7, 7, DGREY);
            Man(70, 48 + cr / 2, cr / 2, DGREY, DGREY, SKIN, 0, 0); } }
        { int gx = 18; Ov(gx, 60, 9, 16, WHITE); Ov(gx, 42, 6, 7, WHITE); Tri(gx, 26, 5, 10, WHITE);
          R(gx - 3, 40, 2, 2, K); R(gx + 1, 40, 2, 2, K);
          for (i = 0; i < 9; i++) { float a = i * 0.7f + (float)t * 2; R(gx + (int)(cosf(a) * 14), 48 + (int)(sinf(a) * 20), 2, 2, WHITE); } }
        Man(100, 100, 30, K, K, SKIN, 2, 0); R(94, 74, 13, 4, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "NO. YOUR PAST.", WHITE);
    } else if (shot == 3) {             /* the big jolly one and a loaded table */
        R(0, 0, W, 86, DGREY); R(0, 86, W, H - 86, BROWN);
        R(0, 64, W, 8, BROWN); R(0, 72, W, 2, K);
        for (i = 0; i < 6; i++) { R(6 + i * 19, 54, 13, 10, i & 1 ? BROWN : ORANGE); Ov(12 + i * 19, 54, 7, 4, YELLOW); }
        Ov(60, 48, 13, 8, BROWN); R(54, 40, 13, 9, BROWN);
        { int gx = 34, gh = 44;
          R(gx - 14, 100 - gh, 28, gh, GREEN); Ov(gx, 100 - gh, 14, 7, GREEN);
          Ov(gx, 100 - gh - 8, 8, 8, SKIN); R(gx - 4, 100 - gh - 10, 2, 2, K); R(gx + 2, 100 - gh - 10, 2, 2, K);
          R(gx - 6, 100 - gh - 4, 13, 5, WHITE); Tri(gx, 100 - gh - 24, 7, 12, GREEN);
          for (i = 0; i < 7; i++) R(gx - 12 + i * 4, 100 - gh - 2 + (int)(hs(i) % 4), 3, 3, i & 1 ? RED : YELLOW);
          Ln(gx + 14, 100 - gh + 6, gx + 24, 100 - gh - 4, GREEN); }
        Man(94, 100, 30, K, K, SKIN, 1, 0); R(88, 74, 13, 4, WHITE);
        for (i = 0; i < 6; i++) { float u = fmodf((float)t * 0.8f + i * 0.17f, 1); R(50 + i * 11, 40 - (int)(u * 26), 2, 3, LGREY); }
        if (((int)(s * 2) & 1)) Txc(6, "KNOW ME BETTER, MAN!", YELLOW);
    } else if (shot == 4) {             /* the silent one points at a stone */
        int pt = s > 2.5f;
        R(0, 0, W, H, K); R(0, 84, W, H - 84, DGREY);
        for (i = 0; i < 5; i++) { int sx = 6 + i * 23, sh = 20 + (int)(hs(i) % 10);
            R(sx, 86 - sh, 15, sh, GREY); Ci(sx + 7, 86 - sh, 7, GREY); }
        R(48, 56, 20, 30, LGREY); Ci(58, 56, 10, LGREY);
        for (i = 0; i < 4; i++) R(52, 60 + i * 6, 12, 2, DGREY);
        { int gx = 90;
          Tri(gx, 30, 15, 26, K); R(gx - 13, 56, 26, 44, K); Fr(gx - 13, 56, 26, 44, DGREY); Tri(gx, 30, 15, 26, DGREY);
          Tri(gx, 34, 11, 20, K); R(gx - 10, 54, 20, 40, K);
          if (pt) { Ln(gx - 10, 62, 70, 70, LGREY); R(66, 68, 4, 4, LGREY); } }
        Man(22, 100, 28, K, K, SKIN, 1, 0); R(16, 76, 13, 4, WHITE);
        if (pt && ((int)(s * 2) & 1)) Txc(6, "OR OF THINGS THAT MAY BE?", WHITE);
    } else if (shot == 5) {             /* the clerk asks; the answer is no */
        R(0, 0, W, 88, DGREY); R(0, 88, W, H - 88, BROWN);
        R(0, 8, W, 3, GREY);
        R(60, 54, 50, 10, BROWN); R(64, 64, 4, 24, BROWN); R(102, 64, 4, 24, BROWN);
        Man(84, 54, 28, K, K, SKIN, 0, 0);
        Man(32, 92, 30, DGREY, DGREY, SKIN, 2, 0); R(26, 66, 13, 4, GREY);
        R(10, 86, 16, 12, DGREY); Ov(18, 86, 9, 4, DGREY); R(16, 78, 4, 9, GREY);
        for (i = 0; i < 6; i++) R(12 + (int)(hs(i) % 12), 82 + (int)(hs(i + 3) % 4), 3, 3, K);
        for (i = 0; i < 6; i++) R(44 + (int)(hs(i) % 10), 70 + i * 4, 2, 2, SKY);
        if (((int)(s * 2) & 1)) Txc(6, "ARE THERE NO PRISONS?", WHITE);
    } else if (shot == 6) {             /* a small chair by the fire, and a crutch */
        R(0, 0, W, 90, DGREY); R(0, 90, W, H - 90, BROWN);
        R(70, 40, 46, 50, K); Fire(74, 88, 38, t); R(66, 36, 54, 5, BROWN);
        for (i = 0; i < 3; i++) { R(76 + i * 14, 40, 9, 12, i & 1 ? GREEN : RED); R(76 + i * 14, 50, 9, 4, WHITE); }
        R(14, 70, 24, 6, BROWN); R(16, 76, 4, 16, BROWN); R(32, 76, 4, 16, BROWN); R(14, 54, 4, 18, BROWN); R(34, 54, 4, 18, BROWN);
        Man(26, 70, 20, SKY, DGREY, SKIN, 1, 0);
        Ln(42, 56, 42, 92, BROWN); Ln(38, 56, 46, 56, BROWN);
        Man(54, 96, 30, PURPLE, DGREY, SKIN, 2, 0);
        for (i = 0; i < 5; i++) { float u = fmodf((float)t * 0.7f + i * 0.2f, 1); R(46 + i * 7, 40 - (int)(u * 26), 2, 4, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "GOD BLESS US, EVERY ONE!", WHITE);
    } else {                            /* morning, the window, the goose, the dancing */
        int b = (int)(sinf((float)t * 6) * 3);
        R(0, 0, W, H, LGREY); R(0, 88, W, H - 88, BROWN);
        R(8, 10, 54, 70, WHITE); Fr(8, 10, 54, 70, BROWN); R(34, 10, 2, 70, BROWN); R(8, 44, 54, 2, BROWN);
        for (i = 0; i < 12; i++) R(10 + (int)(hs(i) % 50), 12 + (int)(hs(i + 3) % 66), 2, 2, LGREY);
        R(70, 24, 44, 10, BROWN); for (i = 0; i < 3; i++) { R(74 + i * 14, 34, 9, 12, i & 1 ? GREY : DGREY); }
        Man(40 + b, 100, 34, WHITE, WHITE, SKIN, 1, (float)t * 6); R(33 + b, 70, 15, 4, GREY);
        { int gx = 92; Ov(gx, 86, 13, 9, WHITE); Ov(gx - 10, 74, 5, 6, WHITE); R(gx - 14, 73, 4, 2, ORANGE);
          R(gx + 10, 80, 5, 4, WHITE); Ln(gx - 4, 95, gx - 5, 100, ORANGE); Ln(gx + 4, 95, gx + 5, 100, ORANGE); }
        if (((int)(s * 2) & 1)) Txc(6, "I WILL HONOUR CHRISTMAS", K);
    }
}

/* ---- 14: the felt puppet show ---- */
static void Pup(int x, int y, int h, int body, int open, int eyes, double t)
{
    int w = h * 2 / 3, b = (int)(sinf((float)t * 5 + x) * 2);
    y += b;
    R(x - w / 2, y - h + w, w, h - w, body);
    Ov(x, y - h + w / 2, w / 2 + 1, w / 2, body);
    if (open) { Ov(x, y - h + w / 2 + 2, w / 3, 3, K); R(x - w / 3, y - h + w / 2 + 2, w * 2 / 3, 1, WHITE); }
    else R(x - w / 4, y - h + w / 2 + 2, w / 2, 1, K);
    if (eyes) { Ci(x - 3, y - h + 1, 3, WHITE); Ci(x + 3, y - h + 1, 3, WHITE); R(x - 4, y - h + 1, 2, 2, K); R(x + 3, y - h + 1, 2, 2, K); }
    Ln(x - w / 2, y - h + w + 2, x - w / 2 - 5, y - h + w + 7 - b * 2, body);
    Ln(x + w / 2, y - h + w + 2, x + w / 2 + 5, y - h + w + 7 + b * 2, body);
}
static void mov_puppets(int shot, float s, double t)
{
    int i, o = ((int)(t * 6) & 1);
    R(0, 0, W, H, RED);
    if (shot != 3) { R(0, 0, W, 10, BROWN); R(0, 10, 16, H - 10, RED); R(104, 10, 16, H - 10, RED);
        for (i = 0; i < 4; i++) { R(2 + i * 4, 10, 2, H - 10, DGREY); R(106 + i * 4, 10, 2, H - 10, DGREY); } }
    if (shot == 0) {                    /* the green one sings, the band plays */
        R(16, 10, 88, 78, NAVY); R(16, 88, 88, H - 88, BROWN);
        for (i = 0; i < 9; i++) R(20 + i * 10, 14 + (int)(hs(i) % 10), 3, 3, (int)(hs(i + 2) % 5) + RED);
        Pup(44, 88, 40, GREEN, o, 1, t);
        R(40, 70, 9, 3, RED);
        Pup(78, 86, 26, BROWN, !o, 1, t + 1); R(70, 66, 16, 4, LGREY); R(76, 56, 3, 12, LGREY);
        Pup(96, 86, 22, PURPLE, o, 1, t + 2);
        for (i = 0; i < 5; i++) { float u = fmodf((float)t * 0.9f + i * 0.2f, 1);
            R(28 + i * 7, 60 - (int)(u * 44), 2, 5, YELLOW); R(30 + i * 7, 58 - (int)(u * 44), 3, 2, YELLOW); }
        if (((int)(s * 2) & 1)) Txc(100, "LA LA LA", YELLOW);
    } else if (shot == 1) {             /* the one in the dress, batting her lashes */
        int bl = ((int)(t * 3) & 3) == 0;
        R(16, 10, 88, 98, PURPLE);
        Pup(58, 92, 56, SKIN, 0, 0, t);
        Ci(52, 44, 5, WHITE); Ci(64, 44, 5, WHITE);
        if (!bl) { R(51, 43, 3, 3, K); R(63, 43, 3, 3, K); } else { R(48, 44, 9, 2, K); R(60, 44, 9, 2, K); }
        R(46, 36, 25, 4, YELLOW); R(44, 32, 29, 5, YELLOW); R(52, 56, 13, 3, RED);
        R(42, 74, 33, 18, PURPLE); R(40, 68, 37, 7, WHITE);
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 0.7f + i * 0.25f, 1); int hx = 84 + i * 6, hy = 80 - (int)(u * 50), r = 2 + (int)(u * 3);
            Ci(hx - r / 2, hy, r, RED); Ci(hx + r / 2, hy, r, RED); TriD(hx, hy, r + 1, r + 2, RED); }
        if (((int)(s * 2) & 1)) Txc(100, "OH DEAR", WHITE);
    } else if (shot == 2) {             /* the bear tells one, the kitchen replies */
        int thrown = s > 3;
        R(16, 10, 88, 80, BLUE); R(16, 90, 88, H - 90, BROWN);
        Pup(56, 90, 42, BROWN, o, 1, t); R(48, 56, 17, 4, RED); R(54, 50, 4, 8, RED);
        if (thrown) for (i = 0; i < 4; i++) { float u = fmodf((s - 3) * 0.5f + i * 0.25f, 1);
            int tx = 104 - (int)(u * 56), ty = 50 + (int)(u * u * 30);
            Ci(tx, ty, 4, RED); if (u > 0.85f) Burst(62, 52, 9, 7, t, RED); }
        if (((int)(s * 2) & 1)) Txc(100, thrown ? "WOCKA WOCKA!" : "HA HA HA", YELLOW);
    } else if (shot == 3) {             /* two old ones in the box, unimpressed */
        R(0, 0, W, H, NAVY);
        R(10, 40, 100, 69, BROWN); R(6, 34, 108, 8, YELLOW); R(10, 46, 100, 3, DGREY);
        for (i = 0; i < 7; i++) R(14 + i * 14, 50, 9, 59, DGREY);
        Pup(42, 70, 36, SKIN, o, 1, t); R(32, 46, 21, 5, WHITE); R(34, 52, 17, 4, WHITE);
        Pup(80, 70, 34, SKIN, !o, 1, t + 1); R(70, 48, 21, 5, LGREY); R(74, 54, 13, 3, LGREY);
        R(34, 62, 17, 4, GREY); R(72, 62, 17, 4, PURPLE);
        if (((int)(s * 2) & 1)) Txc(8, "GET OFF!", YELLOW);
    } else if (shot == 4) {             /* a chorus of hens */
        R(16, 10, 88, 80, DGREEN); R(16, 90, 88, H - 90, BROWN);
        for (i = 0; i < 4; i++) {
            int cx = 26 + i * 18, b = ((int)(t * 5) + i) & 1;
            Ov(cx, 86 - b * 3, 8, 7, WHITE); Ov(cx + 2, 76 - b * 3, 5, 5, WHITE);
            R(cx + 6, 75 - b * 3, 3, 2, ORANGE); R(cx + 3, 73 - b * 3, 2, 2, K);
            R(cx + 1, 69 - b * 3, 4, 3, RED);
            Ln(cx - 3, 93, cx - 4, 96, ORANGE); Ln(cx + 3, 93, cx + 4, 96, ORANGE);
        }
        for (i = 0; i < 5; i++) { float u = fmodf((float)t * 0.9f + i * 0.2f, 1);
            R(28 + i * 13, 56 - (int)(u * 40), 2, 5, WHITE); R(30 + i * 13, 54 - (int)(u * 40), 3, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(100, "BUCK BUCK BUCK", YELLOW);
    } else if (shot == 5) {             /* the stage cannot take it */
        int bang = s > 3.4f;
        R(16, 10, 88, 80, NAVY); R(16, 90, 88, H - 90, BROWN);
        if (!bang) { Pup(46, 90, 34, PURPLE, 1, 1, t); R(66, 70, 18, 20, DGREY); R(70, 74, 10, 8, RED);
            Ln(76, 70, 84, 56, BROWN); }
        else { for (i = 0; i < 20; i++) { float a = i * 0.314f, d = (s - 3.4f) * 26;
                R(60 + (int)(cosf(a) * d), 70 + (int)(sinf(a) * d * 0.7f), 3, 3, i & 1 ? YELLOW : ORANGE); }
            Pup(40, 94, 28, PURPLE, 1, 1, t); R(30, 56, 21, 5, DGREY);
            for (i = 0; i < 7; i++) R(60 + (int)(hs(i) % 40), 86 + (int)(hs(i + 2) % 14), 4, 3, DGREY); }
        if (((int)(s * 2) & 1)) Txc(100, bang ? "EVERY TIME" : "PRESS IT? NO...", YELLOW);
    } else {                            /* the whole lot of them, waving, in the snow */
        R(16, 10, 88, 80, NAVY); R(16, 90, 88, H - 90, BROWN);
        Stars(10, WHITE);
        for (i = 0; i < 5; i++) {
            static const unsigned char pc[5] = {GREEN, SKIN, BROWN, PURPLE, ORANGE};
            Pup(26 + i * 17, 92, 26 + (i & 1) * 8, pc[i], ((int)(t * 4) + i) & 1, 1, t + i);
        }
        Snow(t, 20, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "GOOD NIGHT!", YELLOW);
    }
}

/* ---- 15: the nature documentary ---- */
static void mov_nature(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* a huddle of birds in the blizzard */
        int sh = (int)(sinf((float)t * 1.5f) * 3);
        R(0, 0, W, 70, DGREEN); R(0, 70, W, H - 70, WHITE); Hill(74, 4, WHITE);
        for (i = 0; i < 11; i++) {
            int bx = 10 + i * 10 + (i & 1) * 3 + (i == 5 ? sh : 0), by = 96 + (i % 3) * 3;
            Ov(bx, by - 8, 5, 9, K); Ov(bx, by - 8, 3, 7, WHITE); Ov(bx, by - 17, 4, 4, K);
            R(bx - 1, by - 18, 2, 2, WHITE); R(bx + 3, by - 17, 3, 1, ORANGE);
        }
        for (i = 0; i < 60; i++) { int x = (int)(hs(i) % 140 - t * 80 + 900000) % 140 - 10; R(x, (int)(hs(i + 20) % 109), 3, 1, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "HUDDLE UP", WHITE);
    } else if (shot == 1) {             /* the great fish comes out of the water */
        float u = s / 8;
        int y = 96 - (int)(sinf(u * 3.1416f) * 60);
        R(0, 0, W, 60, DGREEN); R(0, 60, W, H - 60, BLUE); Sea(60, t, BLUE, SKY);
        for (i = 0; i < 20; i++) R((int)(hs(i) % 120), 6 + (int)(hs(i + 8) % 40), 2, 1, GREEN);
        { int wx = 60; Ov(wx, y, 26, 13, DGREEN); Ov(wx - 10, y + 6, 16, 7, PURPLE);
          Tri(wx + 20, y - 18, 7, 12, DGREEN); R(wx - 22, y - 4, 4, 4, WHITE);
          for (i = 0; i < 5; i++) R(wx - 20 + i * 9, y + 10, 7, 2, DGREEN); }
        for (i = 0; i < 14; i++) R(40 + (int)(hs(i) % 44), y + 12 + (int)(hs(i + 5) % 20), 3, 3, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "ONE BREATH", WHITE);
    } else if (shot == 2) {             /* the little white fox dives into the snow */
        float u = fmodf(s, 3.2f) / 3.2f;
        int fx = 30 + (int)(u * 50), fy = 86 - (int)(sinf(u * 3.1416f) * 26), in = u > 0.75f;
        R(0, 0, W, 72, GREEN); R(0, 72, W, H - 72, WHITE); Hill(76, 5, WHITE);
        for (i = 0; i < 5; i++) Tri(12 + i * 26, 30 + (i & 1) * 10, 10, 34, DGREEN);
        if (!in) { Ov(fx, fy, 9, 5, WHITE); Ov(fx + 8, fy - 5, 4, 4, WHITE);
            Tri(fx + 6, fy - 12, 2, 4, WHITE); Tri(fx + 10, fy - 12, 2, 4, WHITE);
            R(fx + 10, fy - 6, 1, 1, K); Ln(fx - 8, fy - 2, fx - 15, fy - 7, WHITE);
            Ln(fx - 4, fy + 4, fx - 5, fy + 9, WHITE); Ln(fx + 4, fy + 4, fx + 5, fy + 9, WHITE); }
        else { R(fx - 4, 88, 10, 5, WHITE); Ln(fx + 6, 88, fx + 13, 80, WHITE);
            for (i = 0; i < 9; i++) R(fx - 8 + (int)(hs(i) % 20), 80 + (int)(hs(i + 3) % 12), 2, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "LISTEN... POUNCE", WHITE);
    } else if (shot == 3) {             /* the lights over the mountains */
        int i2;
        R(0, 0, W, H, NAVY); Stars(30, WHITE);
        for (i = 0; i < 4; i++)
            for (i2 = 0; i2 < W; i2 += 2) {
                int y = 16 + i * 7 + (int)(sinf(i2 * 0.07f + (float)t * 1.2f + i) * 7);
                R(i2, y, 2, 10 - i * 2, i < 2 ? PURPLE : GREEN);
            }
        Mountain(22, 100, 40, 44, DGREY, WHITE); Mountain(64, 100, 34, 56, DGREY, WHITE); Mountain(104, 100, 36, 38, DGREY, WHITE);
        R(0, 98, W, H - 98, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "THE COLD SKY", GREEN);
    } else if (shot == 4) {             /* the herd crosses the frozen river */
        int x = -24 + (int)(s * 11);
        R(0, 0, W, 48, DGREEN); R(0, 48, W, 26, WHITE); R(0, 74, W, H - 74, BROWN);
        for (i = 0; i < 6; i++) { R(2 + i * 21, 30, 4, 18, DGREEN); Tri(4 + i * 21, 10, 9, 22, GREEN); }
        for (i = 0; i < 9; i++) R((int)(hs(i) % 110), 52 + (int)(hs(i + 4) % 18), 9, 2, SKY);
        for (i = 0; i < 4; i++) Deer(x + i * 28, 96 - (i & 1) * 6, 20 + (i & 1) * 4, (float)t * 4 + i, 0);
        for (i = 0; i < 20; i++) R((int)(hs(i * 3) % 120), 78 + (int)(hs(i) % 28), 2, 1, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "SOUTH, ALWAYS", WHITE);
    } else if (shot == 5) {             /* under the ice, looking up */
        int i2, x = 20 + (int)(s * 9);
        R(0, 0, W, 18, WHITE); R(0, 18, W, H - 18, BLUE);
        for (i = 0; i < 9; i++) R(2 + i * 14, 14, 11, 5, LGREY);
        for (i = 0; i < 30; i++) { float u = fmodf((float)t * 0.5f + i * 0.033f, 1);
            R((int)(hs(i) % 120), 100 - (int)(u * 80), 2, 2, SKY); }
        { Ov(x, 60, 15, 8, DGREY); Ov(x + 13, 54, 7, 6, DGREY);
          R(x + 16, 52, 2, 2, WHITE); Tri(x - 14, 48, 4, 8, DGREY);
          Ln(x - 15, 62, x - 24, 56, DGREY); Ln(x - 15, 62, x - 24, 68, DGREY); }
        for (i2 = 0; i2 < 5; i2++) Ci(x + 18 + i2 * 5, 50 - i2 * 4, 2, SKY);
        R(24, 8, 24, 8, DGREY); Ci(34, 6, 4, DGREY);
        if (((int)(s * 2) & 1)) Txc(100, "ONE LAST BREATH", WHITE);
    } else if (shot == 6) {             /* an owl, awake, in a snowy tree */
        int blink = ((int)(t * 2) & 7) == 0, turn = (int)(t * 0.7f) & 1;
        R(0, 0, W, H, NAVY); Stars(26, WHITE); Ci(96, 20, 10, LGREY);
        R(50, 48, 9, 61, BROWN); R(18, 54, 36, 5, BROWN); R(56, 68, 40, 5, BROWN);
        for (i = 0; i < 8; i++) R(16 + i * 12, 50 + (i & 1) * 16, 13, 4, WHITE);
        { int ox = 36, oy = 50;
          Ov(ox, oy - 10, 11, 13, BROWN); Ov(ox + (turn ? 4 : -4), oy - 24, 9, 8, BROWN);
          Ci(ox + (turn ? 1 : -7), oy - 26, 4, WHITE); Ci(ox + (turn ? 7 : -1), oy - 26, 4, WHITE);
          if (!blink) { R(ox + (turn ? 0 : -8), oy - 27, 3, 3, K); R(ox + (turn ? 6 : -2), oy - 27, 3, 3, K); }
          else { R(ox + (turn ? -2 : -10), oy - 26, 6, 2, K); R(ox + (turn ? 4 : -4), oy - 26, 6, 2, K); }
          Tri(ox + (turn ? 4 : -4), oy - 23, 2, 4, ORANGE);
          Tri(ox + (turn ? 1 : -7), oy - 34, 2, 5, BROWN); Tri(ox + (turn ? 7 : -1), oy - 34, 2, 5, BROWN); }
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(100, "AWAKE ALL NIGHT", WHITE);
    } else {                            /* one small bird on a branch */
        int hop = ((int)(t * 2) & 1), bx = 56 + hop * 3;
        R(0, 0, W, H, GREEN); R(0, 86, W, H - 86, WHITE);
        for (i = 0; i < 4; i++) { R(6 + i * 32, 40, 5, 46, BROWN); Ov(8 + i * 32, 36, 12, 5, WHITE); }
        R(20, 60, 80, 4, BROWN); for (i = 0; i < 80; i += 9) R(20 + i, 56, 7, 4, WHITE);
        Ov(bx, 52, 7, 6, RED); Ov(bx - 5, 44, 4, 4, DGREY); R(bx - 8, 43, 3, 2, ORANGE);
        R(bx - 6, 43, 1, 1, K); Ln(bx + 6, 52, bx + 13, 50, DGREY);
        Ln(bx - 2, 58, bx - 2, 60, ORANGE); Ln(bx + 2, 58, bx + 2, 60, ORANGE);
        Snow(t, 26, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "ALL WINTER LONG", WHITE);
    }
}

/* ---- 16: the shopping channel ---- */
static void mov_shop(int shot, float s, double t)
{
    int i, fl = ((int)(t * 4) & 1);
    R(0, 0, W, H, BLUE);
    if (shot != 2) {
        R(0, 0, W, 14, PURPLE); R(0, 92, W, H - 92, PURPLE);
        for (i = 0; i < 10; i++) R(2 + i * 12, 4, 8, 6, ((int)(t * 4) + i) & 3 ? SKY : WHITE);
        { int n = 480 - (int)(s * 9) - shot * 17;
          R(6, 96, 46, 9, K); R(60, 96, 54, 9, K);
          for (i = 0; i < 4; i++) R(9 + i * 11, 98, 8, 5, YELLOW);
          for (i = 0; i < 3; i++) R(64 + i * 15, 98, 11, 5, ((n / (i == 0 ? 100 : i == 1 ? 10 : 1)) % 10) & 1 ? SKY : WHITE); }
    }
    if (shot == 0) {                    /* the thing goes round and round */
        float a = (float)t * 1.6f;
        int w = 10 + (int)(fabsf(cosf(a)) * 22);
        R(0, 14, W, 78, NAVY);
        for (i = 0; i < 5; i++) Ci(60, 60, 44 - i * 9, i & 1 ? BLUE : NAVY);
        R(16, 76, 88, 6, GREY); Ov(60, 76, 44, 5, LGREY);
        R(60 - w / 2, 48, w, 28, LGREY); R(60 - w / 2, 48, w, 6, RED);
        R(60 - w / 4, 56, w / 2, 9, SKY); Ci(60 + w / 3, 70, 2, YELLOW);
        for (i = 0; i < 6; i++) { float b = i * 1.05f + (float)t * 2; R(60 + (int)(cosf(b) * 36), 56 + (int)(sinf(b) * 22), 2, 2, WHITE); }
        R(84, 22, 30, 20, RED); Tx(88, 26, "ONLY", WHITE); Tx(88, 34, "TODAY", YELLOW);
        if (fl) Txc(88, "BUT WAIT, THERE'S MORE!", YELLOW);
    } else if (shot == 1) {             /* two of them, very pleased, and a wall of boxes */
        R(0, 14, W, 78, SKY);
        for (i = 0; i < 12; i++) Gift(62 + (i % 4) * 15, 88 - (i / 4) * 15, 13, 14, (int)(hs(i) % 5) + RED, WHITE);
        Man(16, 90, 40, RED, DGREY, SKIN, ((int)(t * 2) & 1) ? 1 : 2, 0);
        Man(40, 90, 36, PURPLE, DGREY, SKIN, ((int)(t * 2) & 1) ? 2 : 1, 0);
        R(10, 56, 13, 4, YELLOW); R(36, 58, 11, 4, BROWN);
        for (i = 0; i < 4; i++) if (((int)(t * 5) + i) & 1) R(50 + i * 4, 30 + i * 6, 3, 3, WHITE);
        if (fl) Txc(20, "WHILE SUPPLIES LAST", WHITE);
    } else if (shot == 2) {             /* very close on a ring */
        R(0, 0, W, H, K);
        for (i = 0; i < 4; i++) Ci(60, 58, 40 - i * 10, i & 1 ? NAVY : BLUE);
        Ci(60, 72, 20, YELLOW); Ci(60, 72, 15, K);
        Tri(60, 26, 12, 14, SKY); TriD(60, 40, 12, 12, WHITE); R(48, 38, 24, 3, SKY);
        for (i = 0; i < 4; i++) { int a = ((int)(t * 3) + i) & 3; Ln(60 - 18 + a, 34 - 10, 60 + 18 - a, 34 + 10, WHITE); }
        Ln(44, 34, 76, 34, WHITE); Ln(60, 18, 60, 50, WHITE);
        R(80, 86, 36, 16, RED); Tx(84, 90, "WOW", WHITE); Tx(84, 96, "LOOK", YELLOW);
        if (fl) Txc(8, "SPARKLES!", WHITE);
    } else if (shot == 3) {             /* going, going: the number falls */
        int n = 40 - (int)(s * 5);
        R(0, 14, W, 78, NAVY);
        if (n < 0) n = 0;
        R(24, 26, 72, 44, K); Fr(24, 26, 72, 44, LGREY);
        for (i = 0; i < 2; i++) { int d = i ? n % 10 : n / 10, dx = 38 + i * 26;
            R(dx, 32, 18, 32, DGREY); R(dx + 2, 34, 14, 28, d & 1 ? SKY : WHITE);
            R(dx + 2, 46, 14, 3, DGREY); if (!(d & 2)) R(dx + 2, 34, 4, 12, DGREY); }
        R(10, 74, 30, 16, DGREY); Ov(25, 74, 15, 5, LGREY); R(22, 66, 5, 9, LGREY);
        for (i = 0; i < 5; i++) if (((int)(t * 6) + i) & 1) R(44 + i * 3, 78 - i * 3, 3, 3, SKY);
        Man(96, 90, 34, PURPLE, DGREY, SKIN, 1, 0);
        if (fl) Txc(96, "ACT NOW!", YELLOW);
    } else if (shot == 4) {             /* the people on the telephones */
        R(0, 14, W, 78, NAVY);
        for (i = 0; i < 6; i++) {
            int px = 6 + (i % 3) * 38, py = 46 + (i / 3) * 34, on = ((int)(t * 3) + i) % 4 == 0;
            R(px, py, 32, 26, DGREY); R(px + 2, py + 2, 28, 14, on ? SKY : BLUE);
            Man(px + 16, py + 26, 22, (int)(hs(i) % 5) + RED, DGREY, SKIN, 0, 0);
            R(px + 20, py + 6, 5, 9, K); if (on) R(px + 26, py + 4, 3, 3, RED);
        }
        if (fl) Txc(100, "OPERATORS ARE STANDING BY", YELLOW);
    } else if (shot == 5) {             /* a hill of boxes, going fast */
        int n = 18 - (int)(s * 2);
        R(0, 14, W, 78, SKY);
        if (n < 2) n = 2;
        for (i = 0; i < n; i++) Gift(6 + (i % 6) * 19, 90 - (i / 6) * 17, 16, 16, (int)(hs(i) % 5) + RED, WHITE);
        for (i = 0; i < 3; i++) { int hx = 100 - i * 8; if (((int)(t * 4) + i) & 1) R(hx, 40 + i * 9, 8, 3, WHITE); }
        Man(108, 90, 32, PURPLE, DGREY, SKIN, 1, 0);
        if (fl) Txc(20, "SUPPLIES ARE LIMITED", RED);
    } else {                            /* the demonstration goes wrong */
        int on = s > 2.4f;
        R(0, 14, W, 78, SKY);
        R(10, 78, 100, 6, BROWN); R(14, 84, 6, 8, BROWN); R(100, 84, 6, 8, BROWN);
        R(40, 60, 26, 18, LGREY); R(44, 56, 8, 5, GREY); R(44, 64, 18, 6, SKY); Ci(62, 74, 3, RED);
        Man(20, 78, 34, RED, DGREY, SKIN, on ? 1 : 2, 0); Man(98, 78, 32, PURPLE, DGREY, SKIN, on ? 1 : 0, 0);
        if (on) { for (i = 0; i < 26; i++) { float a = -2.2f + i * 0.09f, d = 10 + fmodf((float)t * 60 + i * 7, 46);
                R(53 + (int)(cosf(a) * d), 58 + (int)(sinf(a) * d), 3, 3, i & 1 ? WHITE : SKY); }
            R(10, 20, 46, 12, RED); Tx(14, 23, "OOPS", WHITE); }
        if (fl) Txc(96, on ? "IT DOES THAT" : "WATCH THIS", WHITE);
    }
}

/* ---- 17: the forecast ---- */
static void Map(int x, int y, int c, int edge)
{
    int i;
    for (i = 0; i < 44; i++) {
        int w = 30 + (int)(sinf(i * 0.22f) * 10) + (i > 30 ? (i - 30) : 0);
        R(x - w / 2 + (int)(sinf(i * 0.13f) * 6), y + i, w, 1, c);
        if (edge >= 0) { R(x - w / 2 + (int)(sinf(i * 0.13f) * 6), y + i, 1, 1, edge); R(x + w / 2 + (int)(sinf(i * 0.13f) * 6), y + i, 1, 1, edge); }
    }
}
static void Cloudy(int x, int y, int c, int snow, double t)
{
    int i;
    Ov(x, y, 9, 5, c); Ov(x - 6, y + 2, 5, 4, c); Ov(x + 6, y + 2, 5, 4, c);
    if (snow) for (i = 0; i < 4; i++) R(x - 6 + i * 4, y + 6 + ((int)(t * 9 + i * 3) % 9), 2, 2, WHITE);
}
static void mov_weather(int shot, float s, double t)
{
    int i;
    R(0, 0, W, H, NAVY);
    R(0, 0, W, 10, BLUE); R(0, 100, W, H - 100, BLUE);
    if (shot == 0) {                    /* the forecaster and the map */
        Map(50, 22, DGREEN, GREEN);
        for (i = 0; i < 4; i++) Cloudy(20 + ((i * 15 - (int)(t * 7)) % 60 + 60) % 60, 30 + (i & 1) * 22, LGREY, 1, t + i);
        Man(96, 98, 42, RED, DGREY, SKIN, ((int)(t * 1.5f) & 1) ? 2 : 0, 0);
        R(90, 62, 13, 4, BROWN);
        if (((int)(s * 2) & 1)) Txc(4, "OVERNIGHT", WHITE);
    } else if (shot == 1) {             /* close on the map: it all comes in from the sea */
        Map(60, 16, DGREEN, GREEN);
        for (i = 0; i < 6; i++) { int cx = ((int)(14 + i * 23 - t * 14) % 150 + 150) % 150 - 14;
            Cloudy(cx, 24 + (i % 3) * 24, i & 1 ? LGREY : GREY, 1, t + i); }
        for (i = 0; i < 4; i++) { int ax = ((int)(10 + i * 30 - t * 20) % 140 + 140) % 140 - 10;
            Ln(ax, 92, ax + 16, 92, WHITE); Ln(ax + 16, 92, ax + 11, 89, WHITE); Ln(ax + 16, 92, ax + 11, 95, WHITE); }
        if (((int)(s * 2) & 1)) Txc(4, "COMING IN", WHITE);
    } else if (shot == 2) {             /* the week, day by day */
        for (i = 0; i < 4; i++) {
            int bx = 4 + i * 29;
            R(bx, 18, 25, 74, BLUE); Fr(bx, 18, 25, 74, SKY);
            R(bx, 18, 25, 9, SKY);
            if (i == 0) { Ci(bx + 12, 46, 8, YELLOW); for (shot = 0; shot < 8; shot++) { float a = shot * 0.785f;
                    R(bx + 12 + (int)(cosf(a) * 12), 46 + (int)(sinf(a) * 12), 2, 2, YELLOW); } shot = 2; }
            else Cloudy(bx + 12, 42, i == 1 ? LGREY : WHITE, i > 1, t + i);
            R(bx + 4, 72, 17, 14, NAVY);
            R(bx + 6, 76, 4, 7, WHITE); R(bx + 12, 76, 4, 7, WHITE); R(bx + 10, 74, 3, 3, i > 1 ? SKY : WHITE);
        }
        if (((int)(s * 2) & 1)) Txc(4, "AND THEN MORE", WHITE);
    } else if (shot == 3) {             /* the wind */
        Map(56, 20, DGREEN, GREEN);
        for (i = 0; i < 5; i++) {
            int r = 10 + i * 9;
            Ci(44, 50, r, i & 1 ? SKY : BLUE);
        }
        Ci(44, 50, 6, WHITE);
        for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t * 2; int ax = 44 + (int)(cosf(a) * 42), ay = 50 + (int)(sinf(a) * 36);
            Ln(ax, ay, ax - (int)(cosf(a) * 9), ay - (int)(sinf(a) * 9), WHITE); }
        for (i = 0; i < 20; i++) R((int)(hs(i) % 120 + t * 50) % 130 - 5, 20 + (int)(hs(i + 6) % 70), 5, 1, WHITE);
        if (((int)(s * 2) & 1)) Txc(4, "AND BLOWY", WHITE);
    } else if (shot == 4) {             /* the roads, and how they are */
        Map(56, 18, DGREEN, GREEN);
        for (i = 0; i < 5; i++) { int rx = 18 + i * 17;
            Ln(rx, 90, rx + 8, 26, i & 1 ? RED : YELLOW); Ln(rx + 1, 90, rx + 9, 26, i & 1 ? RED : YELLOW); }
        for (i = 0; i < 4; i++) { int cx = 26 + i * 20, cy = 40 + (i & 1) * 24;
            R(cx, cy, 11, 5, WHITE); R(cx + 2, cy - 3, 6, 4, WHITE); R(cx - 3, cy + 1, 3, 3, RED); }
        for (i = 0; i < 20; i++) R((int)(hs(i) % 110), 20 + (int)(hs(i + 4) % 70), 2, 2, WHITE);
        if (((int)(s * 2) & 1)) Txc(4, "NOBODY IS MOVING", WHITE);
    } else if (shot == 5) {             /* somebody has to stand outside in it */
        int lean = (int)(sinf((float)t * 3) * 3);
        R(0, 10, W, 74, DGREY); R(0, 84, W, 16, WHITE);
        for (i = 0; i < 4; i++) { R(4 + i * 32, 16, 24, 50, GREY); R(8 + i * 32, 20, 7, 9, NAVY); R(18 + i * 32, 20, 7, 9, NAVY); }
        Man(50 + lean, 100, 36, RED, DGREY, SKIN, 1, 0); R(43 + lean, 72, 15, 4, BROWN);
        R(42 + lean, 66, 17, 5, GREEN);
        R(66 + lean, 78, 10, 4, K); Ln(70 + lean, 78, 74 + lean, 66, K);
        for (i = 0; i < 40; i++) { int x = (int)(hs(i) % 140 - t * 90 + 900000) % 140 - 10; R(x, (int)(hs(i + 7) % 100) + 6, 4, 1, WHITE); }
        if (((int)(s * 2) & 1)) Txc(4, "BACK TO YOU IN THE STUDIO", WHITE);
    } else {                            /* everything goes white; a shrug */
        int wh = (int)(s * 7);
        Map(50, 22, wh > 20 ? WHITE : DGREEN, wh > 20 ? LGREY : GREEN);
        if (wh <= 20) { for (i = 0; i < 44; i++) if (i < wh * 2) R(0, 22 + i, W, 1, WHITE); }
        for (i = 0; i < 30; i++) R((int)(hs(i) % 120), 14 + (int)(hs(i + 3) % 80), 2, 2, WHITE);
        Man(96, 98, 42, RED, DGREY, SKIN, 2, 0); R(90, 62, 13, 4, BROWN);
        for (i = 0; i < 9; i++) R(84 + (int)(hs(i) % 30), 20 + (int)(hs(i + 2) % 40), 2, 2, WHITE);
        if (((int)(s * 2) & 1)) Txc(4, "ALL OF IT, SNOW", WHITE);
        Snow(t, 24, WHITE);
    }
}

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
    int i;
    if (shot == 0) {                    /* the big red lorry, all lit up */
        int x = -40 + (int)(s * 22);
        R(0, 0, W, 74, NAVY); Stars(18, WHITE); R(0, 74, W, 16, WHITE); R(0, 90, W, H - 90, DGREY);
        for (i = 0; i < 5; i++) { Tri(10 + i * 27, 44, 9, 30, DGREEN); R(9 + i * 27, 72, 3, 4, BROWN); }
        for (i = 0; i < 7; i++) R((i * 20 - (int)(t * 50) % 20 + 20) % 140 - 12, 100, 12, 2, YELLOW);
        R(x, 56, 58, 28, RED); R(x + 58, 64, 18, 20, RED); R(x + 62, 66, 11, 8, SKY);
        R(x + 4, 62, 50, 12, WHITE); R(x + 8, 65, 42, 6, RED);
        for (i = 0; i < 20; i++) R(x + 2 + i * 3, 54 + (i & 1) * 32, 2, 2, ((int)(t * 4) + i) & 3 ? YELLOW : WHITE);
        Ci(x + 12, 86, 5, K); Ci(x + 46, 86, 5, K); Ci(x + 68, 86, 5, K);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "HOLIDAYS ARE COMING", RED);
    } else if (shot == 1) {             /* the bottle and the white bear */
        R(0, 0, W, H, NAVY); Stars(20, WHITE); R(0, 84, W, H - 84, WHITE); Hill(88, 3, WHITE);
        { int bx = 34, by = 92;
          R(bx - 9, by - 42, 19, 36, RED); Ov(bx, by - 6, 10, 5, RED);
          R(bx - 5, by - 52, 11, 11, RED); R(bx - 6, by - 56, 13, 5, LGREY);
          R(bx - 7, by - 34, 15, 12, WHITE); R(bx - 5, by - 31, 11, 2, RED); R(bx - 5, by - 27, 11, 2, RED);
          for (i = 0; i < 7; i++) R(bx - 6 + (int)(hs(i) % 12), by - 40 + ((int)(t * 20 + i * 5) % 30), 2, 2, WHITE); }
        { int cx = 84; Ov(cx, 94, 15, 11, WHITE); Ov(cx - 2, 76, 9, 9, WHITE);
          Ci(cx - 9, 70, 3, WHITE); Ci(cx + 5, 70, 3, WHITE);
          R(cx - 5, 74, 2, 2, K); R(cx + 1, 74, 2, 2, K); R(cx - 3, 79, 3, 2, K);
          R(cx - 8, 82, 17, 3, RED); Ln(cx + 12, 88, cx + 20, 84, WHITE); }
        Snow(t, 18, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "SHARE ONE", RED);
    } else if (shot == 2) {             /* a toy going round, and a delighted face */
        int sp = (int)(t * 9) % 4;
        R(0, 0, W, H, YELLOW);
        for (i = 0; i < 20; i++) R((int)(hs(i) % 120), (int)(hs(i + 5) % 109), 3, 3, i & 1 ? RED : SKY);
        R(20, 40, 44, 44, WHITE); Fr(20, 40, 44, 44, RED);
        { int rx = 42; R(rx - 10, 62, 20, 16, SKY); R(rx - 6, 50, 13, 12, SKY);
          R(rx - 4, 53, 3, 3, sp & 1 ? RED : K); R(rx + 1, 53, 3, 3, sp & 1 ? RED : K);
          R(rx - 3, 58, 7, 2, K); R(rx - 1, 44, 2, 6, GREY); R(rx - 3, 41, 6, 3, RED);
          Ln(rx - 10, 66, rx - 16 - sp, 58, SKY); Ln(rx + 10, 66, rx + 16 + sp, 58, SKY);
          R(rx - 8, 78, 6, 5, DGREY); R(rx + 3, 78, 6, 5, DGREY); }
        { int fx = 90; Ci(fx, 60, 18, SKIN); R(fx - 9, 54, 5, 5, K); R(fx + 4, 54, 5, 5, K);
          Ov(fx, 68, 9, 5, K); R(fx - 7, 66, 15, 2, WHITE);
          R(fx - 18, 42, 36, 6, BROWN); }
        if (((int)(s * 2) & 1)) Txc(100, "BATTERIES NOT INCLUDED", RED);
    } else if (shot == 3) {             /* something expensive in a small bottle */
        int i2;
        R(0, 0, W, H, K);
        for (i = 0; i < 40; i++) { int gx = (int)(hs(i) % 120), gy = (int)(hs(i + 9) % 109);
            if (((int)(t * 3) + i) & 1) R(gx, gy, 2, 2, PURPLE); }
        for (i2 = 0; i2 < 30; i2++) R(60 - 24 + i2, 109 - i2 * 2, 48 - i2 * 2 + i2, 2, NAVY);
        { int bx = 60, by = 70;
          R(bx - 13, by - 26, 27, 30, SKY); R(bx - 5, by - 34, 11, 9, LGREY); R(bx - 7, by - 38, 15, 5, YELLOW);
          R(bx - 9, by - 20, 19, 10, WHITE); R(bx - 6, by - 17, 13, 4, PURPLE);
          for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t; R(bx + (int)(cosf(a) * 26), by - 12 + (int)(sinf(a) * 22), 2, 2, WHITE); } }
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(14, "FOR HER. FOR HIM.", WHITE);
    } else if (shot == 4) {             /* breakfast, and a very cheerful sun */
        int sp = (int)(sinf((float)t * 3) * 7);
        R(0, 0, W, 60, SKY); R(0, 60, W, H - 60, YELLOW);
        Ci(96, 22, 14, YELLOW); R(90, 18, 3, 3, K); R(99, 18, 3, 3, K); Ov(96, 26, 6, 3, K);
        for (i = 0; i < 12; i++) { float a = i * 0.52f + (float)t; R(96 + (int)(cosf(a) * 19), 22 + (int)(sinf(a) * 19), 3, 3, YELLOW); }
        Ov(44, 86, 30, 14, WHITE); Ov(44, 82, 26, 10, BROWN); Ov(44, 96, 18, 4, LGREY);
        for (i = 0; i < 9; i++) Ci(30 + (int)(hs(i) % 30), 80 + (int)(hs(i + 3) % 6), 2, ORANGE);
        Ln(70, 66 + sp, 86, 50 + sp, LGREY); Ov(68, 68 + sp, 7, 4, LGREY);
        R(8, 50, 20, 30, RED); R(11, 54, 14, 10, WHITE); R(11, 68, 14, 4, YELLOW);
        if (((int)(s * 2) & 1)) Txc(100, "PART OF A COMPLETE BREAKFAST", RED);
    } else if (shot == 5) {             /* a dog and the only toy that matters */
        int b = ((int)(t * 4) & 1);
        R(0, 0, W, 70, GREEN); R(0, 70, W, H - 70, DGREEN);
        for (i = 0; i < 4; i++) { R(6 + i * 32, 10, 20, 40, BROWN); Ci(16 + i * 32, 10, 13, DGREEN); }
        Dog(40, 96, (float)t * 10); R(48, 86, 9, 5, RED);
        R(76, 92 - b * 4, 12, 7, RED); Ci(82, 92 - b * 4, 3, YELLOW);
        for (i = 0; i < 6; i++) R(60 + i * 5, 92 + (int)(hs(i) % 6), 3, 2, LGREY);
        R(6, 46, 22, 26, YELLOW); R(9, 50, 16, 8, RED); R(9, 60, 16, 8, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "HE KNOWS BEST", YELLOW);
    } else if (shot == 6) {             /* everything must go, says the loud man */
        int sh = ((int)(t * 6) & 1) * 2;
        R(0, 0, W, H, YELLOW);
        for (i = 0; i < 3; i++) { R(4 + i * 40, 76, 34, 18, (int)(hs(i) % 5) + RED); R(2 + i * 40, 70, 38, 8, BROWN);
            R(4 + i * 40, 94, 5, 8, BROWN); R(33 + i * 40, 94, 5, 8, BROWN); }
        R(0, 102, W, 7, BROWN);
        Man(60, 76 - sh, 34, RED, NAVY, SKIN, 2, 0); Ci(60, 46 - sh, 8, SKIN); Ov(60, 49 - sh, 4, 3, K);
        R(6, 6, 48, 18, RED); Tx(10, 10, "SALE", WHITE); Tx(10, 17, "SALE", YELLOW);
        for (i = 0; i < 7; i++) if (((int)(t * 5) + i) & 1) R(70 + i * 7, 10 + (i & 1) * 10, 5, 5, RED);
        if (((int)(s * 2) & 1)) Txc(96, "EVERYTHING MUST GO!", RED);
    } else {                            /* a car with a bow on it, in the drive */
        int x = -30 + (int)(s * 10), bob = (int)(sinf((float)t * 3) * 2);
        R(0, 0, W, 50, NAVY); Stars(14, WHITE); R(0, 50, W, 30, WHITE); R(0, 80, W, H - 80, LGREY);
        R(60, 14, 56, 40, RED); Tri(88, 2, 32, 13, DGREY); R(68, 24, 13, 13, YELLOW); R(92, 24, 13, 13, YELLOW);
        R(x, 68, 50, 14, BLUE); R(x + 10, 56, 28, 13, BLUE); R(x + 13, 59, 22, 9, SKY);
        Ci(x + 11, 83, 5, K); Ci(x + 39, 83, 5, K); R(x + 46, 70, 4, 3, YELLOW);
        R(x + 18, 48 + bob, 12, 8, RED); Tri(x + 18, 44 + bob, 5, 6, RED); Tri(x + 30, 44 + bob, 5, 6, RED);
        Man(96, 96, 28, GREEN, DGREY, SKIN, 1, 0);
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(8, "SURPRISE!", YELLOW);
    }
}

/* ---- 20: the children's programme ---- */
static void mov_kidstv(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* a little window and a puppet in it */
        int o = ((int)(t * 3) & 1);
        R(0, 0, W, H, SKY);
        for (i = 0; i < 5; i++) { Ci(10 + i * 26, 14 + (i & 1) * 8, 5, WHITE); Ci(16 + i * 26, 15 + (i & 1) * 8, 4, WHITE); }
        R(26, 36, 68, 56, RED); Tri(60, 22, 36, 15, BROWN);
        R(34, 44, 52, 40, NAVY); Fr(34, 44, 52, 40, YELLOW);
        Pup(60, 84, 32, GREEN, o, 1, t);
        R(0, 96, W, H - 96, GREEN);
        if (((int)(s * 2) & 1)) Txc(100, "HELLO FRIENDS", YELLOW);
    } else if (shot == 1) {             /* the cardigan, the shoes, the little trolley */
        int x = (int)(s * 12) - 6;
        R(0, 0, W, 86, YELLOW); R(0, 86, W, H - 86, RED);
        R(0, 10, W, 4, BROWN); for (i = 0; i < 4; i++) { R(8 + i * 30, 18, 20, 16, SKY); Fr(8 + i * 30, 18, 20, 16, BROWN); }
        R(70, 40, 44, 46, BROWN); R(74, 44, 36, 38, NAVY);
        Man(34, 94, 40, RED, BLUE, SKIN, ((int)(t * 2) & 1) ? 1 : 0, 0);
        R(24, 70, 21, 4, RED); R(30, 56, 9, 3, BROWN);
        R(20, 90, 9, 5, BROWN); R(40, 90, 9, 5, BROWN);
        R(x, 72, 14, 10, RED); Ci(x + 3, 84, 3, K); Ci(x + 11, 84, 3, K); R(x + 4, 68, 6, 5, YELLOW);
        for (i = 0; i < 6; i++) R(x + 16 + i * 5, 76, 4, 2, GREY);
        if (((int)(s * 2) & 1)) Txc(100, "WON'T YOU BE MY NEIGHBOR?", BROWN);
    } else if (shot == 2) {             /* blocks with letters and numbers */
        int n = 1 + (int)(s / 1.6f);
        R(0, 0, W, H, PURPLE); R(0, 88, W, H - 88, BROWN);
        for (i = 0; i < 6 && i < n; i++) {
            static const char *lt[6] = {"A", "B", "C", "ONE", "TWO", "SIX"};
            int bx = 6 + i * 19, by = 88 - (i & 1) * 20;
            R(bx, by - 18, 17, 18, (int)(hs(i) % 5) + RED); Fr(bx, by - 18, 17, 18, WHITE);
            Tx(bx + 3, by - 12, lt[i], WHITE);
        }
        Man(104, 100, 30, YELLOW, BLUE, SKIN, 1, 0);
        for (i = 0; i < 9; i++) if (((int)(t * 4) + i) & 1) R(4 + i * 13, 14 + (int)(hs(i) % 16), 3, 3, YELLOW);
        if (((int)(s * 2) & 1)) Txc(6, "BROUGHT TO YOU BY THE LETTER", WHITE);
    } else if (shot == 3) {             /* a crayon drawing filling in by itself */
        int n = (int)(s * 3);
        R(0, 0, W, H, WHITE); R(0, 92, W, H - 92, GREEN);
        if (n > 1) { R(30, 56, 44, 36, RED); Tri(52, 36, 28, 21, BROWN); }
        if (n > 4) { R(44, 70, 14, 22, BROWN); R(36, 62, 10, 9, SKY); R(60, 62, 10, 9, SKY); }
        if (n > 7) { Ci(100, 18, 11, YELLOW); for (i = 0; i < 8; i++) { float a = i * 0.785f;
                R(100 + (int)(cosf(a) * 15), 18 + (int)(sinf(a) * 15), 3, 3, YELLOW); } }
        if (n > 10) { R(10, 62, 4, 30, BROWN); Ci(12, 56, 10, GREEN); }
        if (n > 13) for (i = 0; i < 6; i++) Ci(16 + i * 17, 100, 3, i & 1 ? PURPLE : ORANGE);
        { int cx = 92 - (n % 4) * 3; R(cx, 96 - n * 2, 5, 14, ORANGE); Tri(cx + 2, 92 - n * 2, 3, 5, SKIN); }
        if (((int)(s * 2) & 1)) Txc(6, "WHAT SHALL WE DRAW", PURPLE);
    } else if (shot == 4) {             /* a cake that will not stand up straight */
        int lean = (int)(s * 2), fall = s > 5;
        R(0, 0, W, H, SKY); R(0, 86, W, H - 86, BROWN);
        R(0, 20, W, 4, BROWN); for (i = 0; i < 5; i++) R(8 + i * 24, 8, 14, 12, (int)(hs(i) % 5) + RED);
        R(16, 78, 88, 8, WHITE);
        if (!fall) for (i = 0; i < 3; i++) { int cw = 40 - i * 10, cx = 50 + (i + 1) * lean / 2;
            R(cx - cw / 2, 70 - i * 10, cw, 10, i & 1 ? BROWN : WHITE); R(cx - cw / 2, 70 - i * 10, cw, 2, RED); }
        else { for (i = 0; i < 9; i++) R(30 + (int)(hs(i) % 60), 62 + (int)(hs(i + 3) % 20), 7, 5, i & 1 ? BROWN : WHITE); }
        Man(104, 86, 32, YELLOW, BLUE, SKIN, fall ? 1 : 2, 0);
        if (((int)(s * 2) & 1)) Txc(100, fall ? "WE WILL TRY AGAIN" : "NEARLY...", BROWN);
    } else if (shot == 5) {             /* counting, out loud */
        int n = 1 + (int)(s / 1.3f);
        R(0, 0, W, 84, PURPLE); R(0, 84, W, H - 84, WHITE);
        for (i = 0; i < 6 && i < n; i++) {
            int bx = 12 + i * 18, b = ((int)(t * 3) + i) & 1;
            Ov(bx, 96 - b, 6, 7, K); Ov(bx, 86 - b, 5, 5, K); R(bx - 3, 90 - b, 6, 7, WHITE);
            R(bx - 2, 85 - b, 2, 2, WHITE); R(bx + 1, 85 - b, 2, 2, WHITE); R(bx + 3, 87 - b, 3, 2, ORANGE);
        }
        { static const char *num[6] = {"ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX"};
          Txc(14, num[(n > 6 ? 6 : n) - 1], YELLOW); }
        for (i = 0; i < n && i < 6; i++) R(10 + i * 18, 26, 13, 13, (int)(hs(i) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(100, "AH AH AH!", WHITE);
    } else {                            /* out on the street, with the tall yellow one */
        int o = ((int)(t * 3) & 1);
        R(0, 0, W, 72, SKY); R(0, 72, W, H - 72, LGREY);
        for (i = 0; i < 3; i++) { R(2 + i * 42, 10, 34, 62, BROWN); R(8 + i * 42, 16, 10, 12, NAVY);
            R(22 + i * 42, 16, 10, 12, NAVY); R(12 + i * 42, 46, 14, 26, DGREY);
            for (shot = 0; shot < 4; shot++) R(4 + i * 42 + shot * 8, 38, 6, 4, DGREY); }
        shot = 4;
        { int bx = 40; R(bx - 10, 62, 21, 36, YELLOW); Ov(bx, 56, 9, 9, YELLOW);
          Ci(bx - 4, 52, 3, WHITE); Ci(bx + 4, 52, 3, WHITE); R(bx - 4, 52, 2, 2, K); R(bx + 4, 52, 2, 2, K);
          Tri(bx, 42, 4, 8, YELLOW); R(bx - 2, 58, 8, 3, ORANGE);
          Ln(bx - 10, 72, bx - 17, 64 - o * 4, YELLOW); Ln(bx + 11, 72, bx + 18, 64 + o * 4, YELLOW);
          R(bx - 6, 98, 5, 5, ORANGE); R(bx + 4, 98, 5, 5, ORANGE); }
        { int gx = 92; R(gx - 11, 76, 23, 26, DGREY); R(gx - 13, 72, 27, 5, GREY);
          if (o) { R(gx - 13, 64, 27, 5, GREY); Ov(gx, 70, 7, 5, GREEN); R(gx - 3, 68, 2, 2, K); R(gx + 1, 68, 2, 2, K); } }
        if (((int)(s * 2) & 1)) Txc(100, "SUNNY DAY", YELLOW);
    }
}

/* ---- 21: the Christmas special with the snowy stage ---- */
static void Stage(double t)
{
    int i;
    R(0, 0, W, H, NAVY); R(0, 0, W, 12, PURPLE);
    for (i = 0; i < 9; i++) R(2 + i * 14, 2, 9, 8, ((int)(t * 3) + i) & 3 ? YELLOW : WHITE);
    for (i = 0; i < 7; i++) { int sx = 4 + i * 18, sy = 20 + (int)(hs(i) % 30);
        Ln(sx - 4, sy, sx + 4, sy, LGREY); Ln(sx, sy - 4, sx, sy + 4, LGREY); R(sx - 1, sy - 1, 3, 3, WHITE); }
    R(0, 90, W, H - 90, BROWN); R(0, 88, W, 3, LGREY);
}
static void mov_variety(int shot, float s, double t)
{
    int i;
    Stage(t);
    if (shot == 0) {                    /* the fellow in the dinner jacket */
        R(78, 48, 38, 42, DGREY); R(82, 60, 30, 30, K); Fire(84, 88, 26, t);
        R(76, 44, 42, 5, BROWN);
        Man(40, 90, 48, K, K, SKIN, ((int)(t * 1.5f) & 1) ? 2 : 0, 0);
        R(34, 56, 15, 10, WHITE); R(38, 58, 6, 8, K); R(36, 54, 11, 3, RED);
        R(24, 60, 6, 4, DGREY); R(22, 56, 4, 6, DGREY);
        for (i = 0; i < 5; i++) { float u = fmodf((float)t * 0.7f + i * 0.2f, 1);
            R(16 + i * 6, 54 - (int)(u * 40), 2, 5, WHITE); R(18 + i * 6, 52 - (int)(u * 40), 3, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(100, "AND A HAPPY ONE", YELLOW);
    } else if (shot == 1) {             /* the kick line */
        for (i = 0; i < 6; i++) {
            int dx = 10 + i * 20, up = ((int)(t * 4) + i) & 1;
            Man(dx, 90, 34, i & 1 ? RED : WHITE, SKIN, SKIN, 2, 0);
            if (up) Ln(dx + 2, 90, dx + 12, 74, SKIN); else Ln(dx - 2, 90, dx - 12, 74, SKIN);
            R(dx - 7, 68, 15, 5, i & 1 ? RED : WHITE); Tri(dx, 56, 4, 7, YELLOW);
        }
        if (((int)(s * 2) & 1)) Txc(16, "KICK! KICK!", YELLOW);
    } else if (shot == 2) {             /* the duet at the piano */
        R(14, 62, 56, 12, K); R(16, 74, 10, 16, K); R(58, 74, 10, 16, K);
        for (i = 0; i < 14; i++) R(18 + i * 4, 58, 3, 5, i % 7 == 2 || i % 7 == 5 ? K : WHITE);
        Man(84, 90, 40, RED, K, SKIN, 2, 0); Man(38, 90, 36, PURPLE, K, SKIN, 0, 0);
        R(78, 58, 13, 4, YELLOW);
        for (i = 0; i < 6; i++) { float u = fmodf((float)t * 0.8f + i * 0.17f, 1);
            R(56 + i * 9, 56 - (int)(u * 44), 2, 5, WHITE); R(58 + i * 9, 54 - (int)(u * 44), 3, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(16, "TOGETHER NOW", WHITE);
    } else if (shot == 3) {             /* a very large bauble comes down */
        int by = -30 + (int)(s * 13);
        if (by > 34) by = 34;
        R(58, 0, 3, by + 4, LGREY);
        Ci(60, by + 26, 24, RED); Ci(52, by + 18, 7, ORANGE); R(54, by, 13, 6, YELLOW);
        for (i = 0; i < 10; i++) { float a = i * 0.628f + (float)t * 2;
            R(60 + (int)(cosf(a) * 30), by + 26 + (int)(sinf(a) * 30), 2, 2, WHITE); }
        Man(16, 90, 38, PURPLE, K, SKIN, 1, 0); Man(104, 90, 38, GREEN, K, SKIN, 1, 0);
        if (((int)(s * 2) & 1)) Txc(100, "TA DAA!", YELLOW);
    } else if (shot == 4) {             /* the box, the saw, and the smile */
        int cut = s > 3.2f, gap = cut ? (int)((s - 3.2f) * 5) : 0;
        if (gap > 9) gap = 9;
        R(18, 66, 40, 22, BROWN); R(62 + gap, 66, 40, 22, BROWN);
        R(16, 62, 44, 5, YELLOW); R(60 + gap, 62, 44, 5, YELLOW);
        Ci(22, 60, 6, SKIN); R(20, 58, 2, 2, K); R(24, 58, 2, 2, K); R(20, 63, 5, 1, RED);
        R(98 + gap, 82, 8, 5, RED); R(104 + gap, 80, 6, 7, RED);
        if (!cut) { Ln(60, 50, 60, 70, LGREY); R(58, 46, 5, 5, DGREY); }
        Man(80, 62, 36, K, K, SKIN, 2, 0); R(74, 32, 13, 4, K); R(72, 28, 17, 4, K);
        if (((int)(s * 2) & 1)) Txc(100, cut ? "STILL SMILING" : "DO NOT WORRY", YELLOW);
    } else if (shot == 5) {             /* the children sing */
        for (i = 0; i < 8; i++) {
            int cx = 8 + i * 15, open = ((int)(t * 3) + i) & 1;
            Man(cx, 92 - (i & 1) * 4, 22 + (i & 1) * 4, (int)(hs(i) % 5) + RED, K, SKIN, 0, 0);
            R(cx - 4, 70 - (i & 1) * 4, 9, 3, WHITE);
            if (open) R(cx - 1, 76 - (i & 1) * 4, 3, 3, K);
        }
        for (i = 0; i < 7; i++) { float u = fmodf((float)t * 0.6f + i * 0.14f, 1);
            R(10 + i * 15, 60 - (int)(u * 46), 2, 5, WHITE); R(12 + i * 15, 58 - (int)(u * 46), 3, 2, WHITE); }
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(16, "SILENT, HOLY", WHITE);
    } else {                            /* everyone, and the snow comes down indoors */
        for (i = 0; i < 7; i++) {
            static const unsigned char vc[7] = {RED, WHITE, PURPLE, GREEN, YELLOW, SKY, ORANGE};
            int vx = 8 + i * 17, bob = (int)(sinf((float)t * 3 + i) * 2);
            Man(vx, 92 + bob, 28 + (i & 1) * 6, vc[i], K, SKIN, 1, 0);
        }
        Snow(t, 30, WHITE);
        if (((int)(s * 2) & 1)) Txc(16, "GOOD NIGHT ALL", YELLOW);
    }
}

/* ---- 22: the man in the office tower at Christmas ---- */
static void mov_tower(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* the tower at night; one floor goes up */
        int bang = s > 3.2f && s < 5.4f;
        R(0, 0, W, H, NAVY); Stars(16, LGREY);
        R(28, 6, 64, 103, BLUE);
        for (i = 0; i < 48; i++) { int wx = 32 + (i % 6) * 10, wy = 12 + (i / 6) * 12;
            R(wx, wy, 7, 8, (bang && wy > 50 && wy < 66) ? WHITE : (hs(i) & 3) ? NAVY : YELLOW); }
        if (bang) { for (i = 0; i < 16; i++) { float a = i * 0.39f;
                R(60 + (int)(cosf(a) * (14 + (s - 3.2f) * 26)), 58 + (int)(sinf(a) * (10 + (s - 3.2f) * 20)), 3, 3, i & 1 ? ORANGE : YELLOW); }
            R(30, 50, 60, 16, ORANGE); R(34, 54, 52, 9, YELLOW); }
        R(0, 100, W, H - 100, DGREY);
        for (i = 0; i < 3; i++) { R(2 + i * 40, 96, 22, 8, i == 1 ? RED : BLUE); Ci(7 + i * 40, 104, 3, K); Ci(19 + i * 40, 104, 3, K);
            if (((int)(t * 4) + i) & 1) R(8 + i * 40, 92, 5, 4, i == 1 ? RED : SKY); }
        { int hx = 10 + (int)(s * 5), r = (int)(t * 20) & 3;
          R(hx, 14, 14, 5, DGREY); R(hx + 12, 16, 7, 3, DGREY); Ln(hx + 2, 11, hx + 12, 11, LGREY);
          if (r & 1) Ln(hx - 6, 11, hx + 20, 11, LGREY); }
    } else if (shot == 1) {             /* along the duct with a little flame */
        int x = (int)(s * 12) - 10, fl = ((int)(t * 8) & 1);
        R(0, 0, W, H, K);
        R(0, 34, W, 44, DGREY); R(0, 34, W, 3, GREY); R(0, 74, W, 4, GREY);
        for (i = 0; i < 9; i++) { R(i * 14, 34, 2, 44, GREY); R(i * 14 + 6, 38, 3, 3, LGREY); }
        { R(x - 10, 62, 22, 10, WHITE); R(x + 10, 58, 9, 9, SKIN);
          Ln(x - 10, 66, x - 18, 70, WHITE); Ln(x - 8, 72, x - 16, 76, BLUE);
          R(x + 14, 56, 2, 2, K); if (fl) { Tri(x + 22, 52, 3, 6, YELLOW); R(x + 21, 58, 4, 4, LGREY); } }
        for (i = 0; i < 5; i++) R(10 + i * 26, 78 + (int)(hs(i) % 6), 4, 2, GREY);
        if (((int)(s * 2) & 1)) Txc(100, "COME OUT TO THE COAST", WHITE);
    } else if (shot == 2) {             /* on the glass, in bare feet */
        int st = ((int)(t * 2) & 1);
        R(0, 0, W, H, DGREY); R(0, 72, W, H - 72, GREY);
        for (i = 0; i < 4; i++) { R(4 + i * 32, 10, 24, 40, NAVY); Fr(4 + i * 32, 10, 24, 40, LGREY); }
        for (i = 0; i < 26; i++) { int gx = (int)(hs(i) % 110), gy = 76 + (int)(hs(i + 5) % 28);
            Tri(gx, gy, 2, 4, SKY); R(gx - 1, gy + 3, 3, 1, WHITE); }
        Man(56, 92, 34, WHITE, BLUE, SKIN, 1, (float)t * 3);
        R(50 - st, 92, 5, 3, SKIN); R(60 + st, 92, 5, 3, SKIN);
        for (i = 0; i < 4; i++) R(48 + i * 5, 96 + (int)(hs(i) % 6), 2, 2, RED);
        R(88, 50, 26, 22, GREEN); for (i = 0; i < 5; i++) R(90 + i * 5, 54 + (int)(hs(i) % 12), 3, 3, RED);
        if (((int)(s * 2) & 1)) Txc(6, "OW. OW. OW.", WHITE);
    } else if (shot == 3) {             /* the lift opens on a present nobody wanted */
        int o = s < 3 ? 0 : (int)((s - 3) * 11);
        if (o > 26) o = 26;
        R(0, 0, W, H, BROWN); R(0, 92, W, H - 92, DGREY);
        R(24, 10, 72, 82, LGREY); Fr(24, 10, 72, 82, GREY);
        R(28, 14, 64, 74, K);
        if (o) { Gift(44, 72, 32, 34, RED, WHITE); R(50, 36, 20, 4, GREEN);
            Man(76, 76, 22, GREEN, DGREY, SKIN, 1, 0); Tri(76, 50, 5, 9, RED); R(78, 50, 4, 3, WHITE); }
        R(28 - o, 14, 32, 74, GREY); R(60 + o, 14, 32, 74, GREY);
        R(28 - o + 28, 14, 3, 74, DGREY); R(60 + o, 14, 3, 74, DGREY);
        R(40, 2, 40, 7, DGREY); for (i = 0; i < 5; i++) R(44 + i * 7, 3, 5, 5, i == (int)(t) % 5 ? RED : K);
        if (((int)(s * 2) & 1)) Txc(100, "NOW I HAVE A MACHINE GUN", WHITE);
    } else if (shot == 4) {             /* off the roof, with a hose round his middle */
        int y = 10 + (int)(s * 11), sw = (int)(sinf((float)t * 4) * 7);
        R(0, 0, W, H, NAVY); Stars(12, LGREY);
        R(14, 0, 92, H, BLUE);
        for (i = 0; i < 40; i++) { int wx = 18 + (i % 5) * 18, wy = 4 + (i / 5) * 14;
            R(wx, wy, 12, 9, (hs(i) & 3) ? NAVY : YELLOW); }
        R(10, 0, 6, H, DGREY); R(104, 0, 6, H, DGREY);
        for (i = 0; i < y; i += 4) Ln(60 + (int)(sinf(i * 0.1f) * 4), i, 60 + (int)(sinf((i + 4) * 0.1f) * 4), i + 4, WHITE);
        Man(60 + sw, y + 22, 24, WHITE, BLUE, SKIN, 1, (float)t * 6);
        R(56 + sw, y + 8, 11, 3, YELLOW);
        for (i = 0; i < 9; i++) R(20 + (int)(hs(i) % 80), y + 30 + (int)(hs(i + 3) % 30), 2, 2, SKY);
        if (((int)(s * 2) & 1)) Txc(100, "DOWN WE GO", WHITE);
    } else if (shot == 5) {             /* the last lock gives way */
        int open = s > 3.6f, g = open ? (int)((s - 3.6f) * 30) : 0;
        R(0, 0, W, H, DGREY); R(0, 94, W, H - 94, BROWN);
        R(22, 10, 76, 84, GREY); Fr(22, 10, 76, 84, LGREY);
        R(30, 18, 60, 68, open ? YELLOW : DGREY);
        if (open) { for (i = 0; i < 14; i++) R(34 + (i % 7) * 8, 60 + (i / 7) * 12, 6, 10, ORANGE);
            for (i = 0; i < 10; i++) { float a = i * 0.628f + (float)t * 2;
                R(60 + (int)(cosf(a) * (14 + g / 3)), 50 + (int)(sinf(a) * (10 + g / 4)), 3, 3, WHITE); } }
        Ci(60, 50, 13, LGREY); Ci(60, 50, 9, GREY);
        for (i = 0; i < 4; i++) { float a = i * 1.57f + (float)t * (open ? 0.4f : 2.2f);
            Ln(60, 50, 60 + (int)(cosf(a) * 12), 50 + (int)(sinf(a) * 12), LGREY); }
        Man(108, 94, 30, DGREY, DGREY, SKIN, open ? 1 : 0, 0);
        if (((int)(s * 2) & 1)) Txc(100, open ? "ALL OF IT" : "ONE TO GO", open ? YELLOW : WHITE);
    } else if (shot == 6) {             /* two voices, a long way apart */
        int talk = ((int)(t * 3) & 1);
        R(0, 0, W, H, NAVY);
        R(0, 0, 58, H, DGREY); R(62, 0, 58, H, BROWN); R(58, 0, 4, H, K);
        for (i = 0; i < 4; i++) { R(4 + (i % 2) * 26, 10 + (i / 2) * 44, 22, 34, K); R(7 + (i % 2) * 26, 13 + (i / 2) * 44, 16, 28, BLUE); }
        R(66, 20, 50, 40, DGREY); R(70, 24, 42, 32, K);
        for (i = 0; i < 8; i++) R(72 + (i % 4) * 10, 28 + (i / 4) * 14, 7, 10, ((int)(t * 3) + i) & 3 ? NAVY : GREEN);
        Man(26, 100, 30, WHITE, BLUE, SKIN, 1, 0); R(32, 76, 5, 9, K); R(33, 70, 2, 6, K);
        Man(92, 100, 30, DGREY, DGREY, SKIN, 1, 0); R(84, 76, 5, 9, K); R(85, 70, 2, 6, K);
        if (talk) { for (i = 0; i < 3; i++) { R(38 + i * 4, 70 - i * 3, 3, 3, SKY); R(78 - i * 4, 70 - i * 3, 3, 3, RED); } }
        if (((int)(s * 2) & 1)) Txc(100, "WELCOME TO THE PARTY, PAL!", WHITE);
    } else {                            /* the office party, before all that */
        int i2;
        R(0, 0, W, 94, BROWN); R(0, 94, W, H - 94, DGREY);
        R(0, 10, W, 3, DGREY);
        for (i = 0; i < 4; i++) { R(4 + i * 30, 44, 24, 50, LGREY); R(7 + i * 30, 48, 18, 22, GREY); }
        for (i = 0; i < W; i += 6) { R(i, 16 + (int)(sinf(i * 0.12f) * 4), 5, 2, DGREEN); R(i + 2, 18 + (int)(sinf(i * 0.12f) * 4), 2, 2, (i / 6) & 1 ? RED : YELLOW); }
        Tree(100, 94, 36, t, 1);
        for (i2 = 0; i2 < 4; i2++) { int px = 14 + i2 * 22, bob = (int)(sinf((float)t * 3 + i2) * 2);
            Man(px, 94 + bob, 28, (int)(hs(i2) % 5) + RED, DGREY, SKIN, ((int)(t * 2) + i2) & 1 ? 1 : 0, 0);
            if (i2 == 1) { R(px + 5, 72, 5, 7, SKY); } if (i2 == 2) Tri(px, 62, 5, 8, RED); }
        R(50, 36, 22, 16, DGREY); R(53, 39, 16, 10, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "YIPPEE KI YAY", YELLOW);
    }
}

/* ---- 23: the bird and the hungry one, in the desert ---- */
static void Runner(int x, int y, double t)
{
    int l = (int)(t * 20) % 3;
    Ov(x, y - 9, 8, 5, PURPLE); Ov(x + 7, y - 17, 4, 4, PURPLE);
    Tri(x + 6, y - 24, 3, 6, PURPLE); R(x + 10, y - 18, 3, 1, ORANGE); R(x + 8, y - 18, 1, 1, K);
    Ln(x - 8, y - 10, x - 16, y - 16, SKY); Ln(x - 8, y - 8, x - 17, y - 10, SKY);
    R(x - 2 - l, y - 4, 3, 4, SKY); R(x + 2 + l, y - 4, 3, 4, SKY);
}
static void Lanky(int x, int y, int h, int arms, int c)
{
    int w = h / 4, ty = y - h + h / 4;
    Ln(x - 2, y - h / 2, x - 4, y - 2, c); Ln(x + 2, y - h / 2, x + 4, y - 2, c);
    R(x - 9, y - 2, 9, 3, c); R(x + 1, y - 2, 9, 3, c);
    Ov(x, y - h / 2 - 2, w, h / 4, c);
    Ln(x, y - h / 2 - w, x + 1, ty + 4, c); Ln(x + 1, y - h / 2 - w, x + 2, ty + 4, c);
    Ov(x + 3, ty, w - 1, w - 2, c); R(x + w, ty - 1, w + 2, 3, c); R(x + 2 * w + 1, ty - 1, 2, 2, K);
    R(x + 2, ty - 3, 2, 2, YELLOW); R(x + 5, ty - 3, 2, 2, YELLOW);
    Tri(x + 1, ty - 9, 2, 5, c); Tri(x + 5, ty - 9, 2, 5, c);
    Ln(x - 2, y - h / 2 - 4, x - 9, y - h / 2 - 6 - arms * 7, c); Ln(x + 3, y - h / 2 - 4, x + 10, y - h / 2 - 6 - arms * 7, c);
    Ln(x - 5, y - h / 2 + 2, x - 13, y - h / 2 + 6, c);
}
static void Desert(double t)
{
    int i;
    R(0, 0, W, 72, ORANGE); R(0, 72, W, H - 72, BROWN);
    for (i = 0; i < 3; i++) Mountain(16 + i * 46, 74, 26, 30 + (int)(hs(i) % 16), RED, -1);
    for (i = 0; i < 5; i++) { int cx = 8 + i * 27, ch = 14 + (int)(hs(i + 4) % 12);
        R(cx, 72 - ch, 4, ch, DGREEN); R(cx - 4, 72 - ch + 4, 4, 2, DGREEN); R(cx - 4, 72 - ch, 2, 6, DGREEN); }
    (void)t;
}
static void mov_slap(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* the bird goes past */
        int x = -20 + (int)(s * 28);
        Desert(t); R(0, 84, W, 6, DGREY);
        for (i = 0; i < 7; i++) R((i * 18 - (int)(t * 90) % 18 + 18) % 126 - 8, 86, 10, 2, YELLOW);
        Lanky(94, 100, 34, 0, BROWN);
        Runner(x, 98, t);
        for (i = 0; i < 6; i++) R(x - 10 - i * 7, 92 + (int)(hs(i) % 8), 4, 3, LGREY);
        if (((int)(s * 2) & 1)) Txc(6, "BEEP BEEP", SKY);
    } else if (shot == 1) {             /* the umbrella, and the thing from above */
        int ay = s < 4 ? -20 + (int)(s * 22) : 70;
        Desert(t);
        Lanky(60, 100, 34, 1, BROWN);
        Ln(50, 76, 70, 76, K); Ln(60, 76, 60, 66, K); Tri(60, 62, 12, 10, K);
        if (s < 4.4f) { R(ay > 66 ? 50 : 50, ay, 22, 14, DGREY); R(52, ay + 2, 18, 3, LGREY); }
        else { R(46, 94, 30, 10, DGREY); for (i = 0; i < 9; i++) R(40 + (int)(hs(i) % 42), 84 + (int)(hs(i + 3) % 14), 2, 2, WHITE);
            if (((int)(s * 3) & 1)) Txc(6, "CLANG", WHITE); }
    } else if (shot == 2) {             /* rocket skates */
        int x = -10 + (int)(s * 24), fl = (int)(t * 16) & 1;
        Desert(t); R(0, 84, W, 6, DGREY);
        Lanky(x, 96, 32, 1, BROWN);
        R(x - 12, 92, 12, 6, RED); R(x - 18 - fl * 5, 93, 7 + fl * 5, 4, fl ? YELLOW : ORANGE);
        for (i = 0; i < 9; i++) R(x - 24 - i * 6, 88 + (int)(hs(i) % 10), 4, 2, LGREY);
        Mountain(104, 96, 24, 56, RED, -1);
        if (((int)(s * 2) & 1)) Txc(6, "UH OH", WHITE);
    } else if (shot == 3) {             /* off the edge, and a moment to think about it */
        int fall = s > 4, y = fall ? 40 + (int)((s - 4) * 20) : 40;
        R(0, 0, W, 109, ORANGE);
        R(0, 54, 46, H - 54, BROWN); for (i = 0; i < 20; i++) R(42 + i / 2, 54 + i * 3, 5, 3, RED);
        for (i = 0; i < 3; i++) Mountain(70 + i * 24, 104, 20, 24 + (int)(hs(i) % 10), RED, -1);
        if (y < 104) { Lanky(68, y, 30, fall ? 1 : 0, BROWN);
            if (!fall) { R(76, y - 34, 20, 10, WHITE); Tx(78, y - 31, "GULP", K); } }
        else { for (i = 0; i < 10; i++) R(56 + (int)(hs(i) % 26), 96 + (int)(hs(i + 3) % 12), 2, 2, LGREY);
            if (((int)(s * 3) & 1)) Txc(6, "POOF", LGREY); }
    } else if (shot == 4) {             /* the tunnel that was painted on */
        int x = -14 + (int)(s * 22), thru = s > 3.4f;
        Desert(t);
        Mountain(86, 100, 36, 62, RED, -1);
        Ov(86, 92, 15, 20, K); Ov(86, 92, 11, 16, NAVY); R(76, 98, 21, 4, DGREY);
        if (!thru) Runner(x, 98, t);
        else { Lanky(x > 70 ? 70 : x, 100, 32, 1, BROWN);
            if (x > 70) { for (i = 0; i < 9; i++) R(66 + (int)(hs(i) % 20), 74 + (int)(hs(i + 2) % 20), 3, 3, YELLOW);
                if (((int)(s * 3) & 1)) Txc(6, "SPLAT", WHITE); } }
        if (((int)(s * 2) & 1) && !thru) Txc(6, "THAT WILL DO IT", WHITE);
    } else if (shot == 5) {             /* a very large catapult */
        int go = s > 3.6f;
        Desert(t);
        R(14, 70, 5, 30, BROWN); R(50, 70, 5, 30, BROWN); R(10, 66, 49, 5, BROWN);
        if (!go) { Ln(19, 68, 50, 68, LGREY); Ln(19, 68, 34, 86, LGREY); Ln(50, 68, 34, 86, LGREY);
            Ci(34, 86, 6, DGREY); Lanky(34, 94, 30, 1, BROWN); }
        else { Ln(19, 68, 50, 68, LGREY);
            Lanky(96 - (int)((s - 3.6f) * 6), 36, 28, 1, BROWN);
            for (i = 0; i < 7; i++) R(60 + i * 6, 40 + (int)(hs(i) % 10), 3, 2, LGREY); }
        Runner(100, 98, t);
        if (((int)(s * 2) & 1)) Txc(6, go ? "NOT AGAIN" : "STAND BACK", WHITE);
    } else if (shot == 6) {             /* the rock has its own ideas */
        int x = 110 - (int)(s * 16);
        float a = (float)t * 5;
        Desert(t); R(0, 84, W, 6, DGREY);
        Lanky(x - 26, 98, 30, 1, BROWN);
        Ci(x, 86, 15, GREY); Ci(x + (int)(cosf(a) * 8), 86 + (int)(sinf(a) * 8), 3, DGREY);
        Ci(x - (int)(cosf(a) * 7), 86 - (int)(sinf(a) * 7), 2, DGREY);
        for (i = 0; i < 6; i++) R(x + 18 + i * 5, 92 + (int)(hs(i) % 8), 3, 2, LGREY);
        if (((int)(s * 2) & 1)) Txc(6, "FASTER LEGS", WHITE);
    } else {                            /* the big one, with a snowy twist */
        int bang = s > 3, r = bang ? (int)((s - 3) * 24) : 0;
        Desert(t);
        if (!bang) { R(52, 86, 18, 14, DGREY); R(56, 80, 10, 7, RED); Ln(66, 82, 84, 70, BROWN);
            Lanky(96, 100, 32, 1, BROWN); R(88, 70, 7, 5, RED); }
        else {
            if (r < 46) { Ci(60, 88, r, YELLOW); if (r > 10) Ci(60, 88, r - 10, ORANGE); if (r > 22) Ci(60, 88, r - 22, RED); }
            for (i = 0; i < 14; i++) { float a = i * 0.449f; R(60 + (int)(cosf(a) * r), 88 + (int)(sinf(a) * r / 2), 3, 3, i & 1 ? WHITE : ORANGE); }
            if (s > 5) { Lanky(60, 100, 30, 1, DGREY); Snow(t, 26, WHITE);
                if (((int)(s * 2) & 1)) Txc(6, "MERRY ONE", WHITE); }
        }
    }
}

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
static void mov_gameshow(int shot, float s, double t)
{
    int i;
    R(0, 0, W, H, BLUE);
    if (shot == 0) {                    /* the big wheel */
        float a = (float)t * (s < 5 ? 3.0f - s * 0.5f : 0.2f);
        R(0, 0, W, 12, PURPLE); R(0, 94, W, H - 94, BROWN);
        for (i = 0; i < 10; i++) R(2 + i * 12, 3, 9, 7, ((int)(t * 4) + i) & 3 ? YELLOW : WHITE);
        Ci(54, 56, 38, YELLOW); Ci(54, 56, 34, WHITE);
        for (i = 0; i < 20; i++) { float b = i * 0.314f + a;
            Ln(54, 56, 54 + (int)(cosf(b) * 34), 56 + (int)(sinf(b) * 34), i & 1 ? GREEN : RED);
            R(54 + (int)(cosf(b + 0.15f) * 26) - 2, 56 + (int)(sinf(b + 0.15f) * 26) - 2, 5, 5, i & 1 ? WHITE : NAVY); }
        Ci(54, 56, 7, DGREY); Tri(54, 12, 4, 8, LGREY);
        Man(102, 94, 36, RED, DGREY, SKIN, 2, 0);
        if (((int)(s * 2) & 1)) Txc(100, "SPIN IT!", YELLOW);
    } else if (shot == 1) {             /* four at the podiums, calling out a price */
        int n = 100 + (int)(s * 97) * 7 % 900;
        R(0, 0, W, 16, PURPLE); R(0, 92, W, H - 92, BROWN);
        for (i = 0; i < 4; i++) {
            int px = 2 + i * 30, lit = ((int)(t * 2) % 4) == i;
            R(px, 66, 26, 26, lit ? YELLOW : NAVY); Fr(px, 66, 26, 26, LGREY);
            Digits(px + 1, 72, (n + i * 137) % 1000, 2, lit ? RED : SKY, K);
            Man(px + 13, 66, 26, (int)(hs(i) % 5) + RED, DGREY, SKIN, lit ? 1 : 0, 0);
        }
        R(28, 20, 64, 30, DGREY); R(32, 24, 56, 22, K); Digits(40, 28, (int)(s * 211) % 10000, 4, GREEN, K);
        if (((int)(s * 2) & 1)) Txc(102, "WITHOUT GOING OVER", WHITE);
    } else if (shot == 2) {             /* a shiny new car on a turntable */
        float a = (float)t * 1.4f;
        int w = 20 + (int)(fabsf(cosf(a)) * 30);
        R(0, 0, W, 14, PURPLE); R(0, 88, W, H - 88, DGREY);
        for (i = 0; i < 14; i++) R(1 + i * 9, 4, 6, 6, ((int)(t * 5) + i) & 3 ? YELLOW : WHITE);
        for (i = 0; i < 4; i++) Ci(60, 76, 48 - i * 11, i & 1 ? NAVY : BLUE);
        Ov(60, 86, 46, 7, LGREY);
        R(60 - w / 2, 62, w, 16, RED); R(60 - w / 3, 50, w * 2 / 3, 13, RED); R(60 - w / 3 + 2, 52, w * 2 / 3 - 4, 9, SKY);
        Ci(60 - w / 2 + 6, 80, 5, K); Ci(60 + w / 2 - 6, 80, 5, K);
        for (i = 0; i < 7; i++) { float b = i * 0.9f + (float)t * 3; R(60 + (int)(cosf(b) * 42), 64 + (int)(sinf(b) * 26), 3, 3, WHITE); }
        if (((int)(s * 2) & 1)) Txc(100, "A NEW CAR!", YELLOW);
    } else if (shot == 3) {             /* the climber goes up the slope */
        int st = (int)(s * 3), over = st > 15;
        R(0, 0, W, 90, NAVY); R(0, 90, W, H - 90, BROWN);
        for (i = 0; i < 20; i++) R(6 + i * 5, 88 - i * 4, 7, 4, i & 1 ? WHITE : LGREY);
        Ln(4, 92, 104, 12, DGREY);
        { int cx = 8 + (over ? 18 : st) * 5, cy = 84 - (over ? 18 : st) * 4;
          Man(cx, cy, 14, RED, BLUE, SKIN, 1, (float)t * 8);
          Tri(cx, cy - 20, 4, 5, GREEN); R(cx - 4, cy - 16, 9, 2, GREEN); }
        if (over) for (i = 0; i < 8; i++) R(100 + (int)(hs(i) % 18), 6 + (int)(hs(i + 3) % 20), 2, 2, YELLOW);
        for (i = 0; i < 4; i++) { float u = fmodf((float)t * 1.1f + i * 0.25f, 1);
            R(20 + i * 20, 40 - (int)(u * 24), 2, 5, WHITE); R(22 + i * 20, 38 - (int)(u * 24), 3, 2, WHITE); }
        Digits(90, 94, st * 37 % 1000, 3, GREEN, K);
        if (((int)(s * 2) & 1)) Txc(6, over ? "OH NO, THE TOP" : "UP AND UP", YELLOW);
    } else if (shot == 4) {             /* the disc comes down the pegboard */
        int i2, dy = (int)(s * 13), dx = 60 + (int)(sinf((float)s * 3) * 26);
        R(0, 0, W, 12, PURPLE); R(0, 96, W, H - 96, BROWN);
        R(14, 12, 92, 84, NAVY); Fr(14, 12, 92, 84, LGREY);
        for (i = 0; i < 7; i++) for (i2 = 0; i2 < 6; i2++) R(20 + i2 * 15 + (i & 1) * 7, 20 + i * 11, 3, 3, LGREY);
        for (i = 0; i < 5; i++) { R(16 + i * 18, 88, 2, 8, LGREY); Digits(19 + i * 18, 88, (i == 2 ? 5 : i) * 11 % 10, 1, GREEN, K); }
        if (dy < 84) Ci(dx, 16 + dy, 5, YELLOW);
        else { Ci(dx, 100, 5, YELLOW); for (i = 0; i < 8; i++) { float b = i * 0.785f + (float)t * 3;
                R(dx + (int)(cosf(b) * 14), 100 + (int)(sinf(b) * 8), 2, 2, WHITE); } }
        Man(112, 96, 28, RED, DGREY, SKIN, 2, 0);
        if (((int)(s * 2) & 1)) Txc(2, "PLINKO!", YELLOW);
    } else if (shot == 5) {             /* called down from the seats */
        int x = 10 + (int)(s * 13);
        R(0, 0, W, 14, PURPLE); R(0, 14, W, 54, NAVY); R(0, 68, W, H - 68, BROWN);
        for (i = 0; i < 10; i++) R(2 + i * 12, 4, 9, 7, ((int)(t * 5) + i) & 3 ? YELLOW : WHITE);
        for (i = 0; i < 18; i++) { int cx = 4 + (i % 9) * 13, cy = 30 + (i / 9) * 16;
            R(cx, cy, 9, 10, (int)(hs(i) % 5) + RED); Ci(cx + 4, cy - 2, 3, SKIN);
            if (((int)(t * 3) + i) & 1) { R(cx - 2, cy - 6, 3, 5, (int)(hs(i) % 5) + RED); R(cx + 8, cy - 6, 3, 5, (int)(hs(i) % 5) + RED); } }
        R(0, 64, W, 4, DGREY);
        Man(x, 100, 30, YELLOW, BLUE, SKIN, 1, (float)t * 12);
        Man(108, 100, 30, RED, DGREY, SKIN, 2, 0);
        for (i = 0; i < 9; i++) R((int)(hs(i * 3) % 120), 70 + (int)(hs(i) % 30), 3, 3, (int)(hs(i + 2) % 5) + RED);
        if (((int)(s * 2) & 1)) Txc(100, "COME ON DOWN!", YELLOW);
    } else {                            /* the doors open on the showcase */
        int o = s < 2.6f ? 0 : (int)((s - 2.6f) * 12);
        if (o > 30) o = 30;
        R(0, 0, W, 16, PURPLE); R(0, 96, W, H - 96, BROWN);
        for (i = 0; i < 10; i++) R(2 + i * 12, 4, 9, 8, ((int)(t * 4) + i) & 3 ? YELLOW : WHITE);
        R(16, 20, 88, 76, NAVY);
        if (o) { R(34, 60, 52, 16, WHITE); Tri(60, 48, 16, 13, RED); R(58, 36, 3, 14, BROWN);
            Ov(60, 82, 34, 7, BLUE); for (i = 0; i < 9; i++) { float b = i * 0.7f + (float)t * 2;
                R(60 + (int)(cosf(b) * 36), 60 + (int)(sinf(b) * 24), 3, 3, YELLOW); } }
        R(16 - o, 20, 44, 76, RED); R(60 + o, 20, 44, 76, RED);
        R(56 - o, 20, 4, 76, YELLOW); R(60 + o, 20, 4, 76, YELLOW);
        Crowd(104, 5, 12, t);
        if (((int)(s * 2) & 1)) Txc(100, o ? "A BOAT!" : "BEHIND THE DOORS", YELLOW);
    }
}

/* ---- 25: the parade ---- */
static void Paradest(double t)
{
    int i;
    R(0, 0, W, 66, SKY); R(0, 66, W, 20, DGREY); R(0, 86, W, H - 86, LGREY);
    for (i = 0; i < 5; i++) { int bx = i * 27 - 6; R(bx, 6, 23, 60, i & 1 ? BROWN : GREY);
        R(bx + 4, 12, 7, 9, NAVY); R(bx + 14, 12, 7, 9, NAVY); R(bx + 4, 30, 7, 9, NAVY); R(bx + 14, 30, 7, 9, NAVY); }
    R(0, 64, W, 3, DGREY);
    for (i = 0; i < 15; i++) { int cx = 2 + i * 8, cy = 98 + (int)(hs(i) % 5);
        R(cx, cy, 7, 11, (int)(hs(i + 2) % 5) + RED); Ci(cx + 3, cy - 2, 3, SKIN);
        if (hs(i + 7) & 1) R(cx + 1, cy - 6, 5, 3, (int)(hs(i) % 5) + RED); }
    (void)t;
}
static void mov_parade(int shot, float s, double t)
{
    int i;
    Paradest(t);
    if (shot == 0) {                    /* a very large balloon animal */
        int x = 110 - (int)(s * 13), b = (int)(sinf((float)t * 1.5f) * 3);
        Ov(x, 30 + b, 30, 18, YELLOW); Ov(x + 24, 16 + b, 13, 11, YELLOW);
        Ci(x + 20, 8 + b, 4, YELLOW); Ci(x + 30, 8 + b, 4, YELLOW);
        R(x + 20, 14 + b, 3, 3, K); R(x + 28, 14 + b, 3, 3, K); Ov(x + 26, 22 + b, 5, 3, K);
        Ov(x - 22, 40 + b, 9, 7, YELLOW);
        for (i = 0; i < 5; i++) Ln(x - 20 + i * 11, 46 + b, x - 24 + i * 12, 82, LGREY);
        for (i = 0; i < 5; i++) Man(x - 24 + i * 12, 86, 18, (int)(hs(i) % 5) + RED, DGREY, SKIN, 1, (float)t * 4 + i);
        if (((int)(s * 2) & 1)) Txc(100, "HOLD TIGHT", RED);
    } else if (shot == 1) {             /* the band */
        int x = 110 - (int)(s * 15), st = (int)(t * 5) & 1;
        for (i = 0; i < 6; i++) {
            int mx = x + i * 16 - (i & 1) * 5, my = 94 + (i & 1) * 6;
            if (mx < -10 || mx > W + 10) continue;
            Man(mx, my, 20, RED, WHITE, SKIN, 2, (float)t * 8 + i);
            R(mx - 4, my - 26, 9, 5, K); Tri(mx, my - 33, 3, 8, YELLOW);
            if (i % 3 == 0) { R(mx - 7, my - 18, 14, 10, WHITE); R(mx - 7, my - 18, 14, 2, RED);
                Ln(mx + 7, my - 20, mx + 12, my - 24 - st * 3, BROWN); }
            else if (i % 3 == 1) { Ln(mx + 3, my - 16, mx + 13, my - 22, YELLOW); R(mx + 12, my - 25, 5, 5, YELLOW); }
            else { R(mx + 2, my - 22, 3, 14, LGREY); Ln(mx, my - 24, mx + 9, my - 12, LGREY); }
        }
        for (i = 0; i < 6; i++) { float u = fmodf((float)t * 0.9f + i * 0.17f, 1);
            R(14 + i * 17, 60 - (int)(u * 40), 2, 5, WHITE); R(16 + i * 17, 58 - (int)(u * 40), 3, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "BOOM TARA", YELLOW);
    } else if (shot == 2) {             /* a float with a snow castle on it */
        int x = 110 - (int)(s * 12);
        R(x - 34, 72, 74, 18, RED); R(x - 36, 88, 78, 4, YELLOW);
        for (i = 0; i < 4; i++) Ci(x - 26 + i * 18, 94, 5, K);
        for (i = 0; i < 3; i++) { R(x - 26 + i * 22, 44, 18, 28, WHITE); Tri(x - 17 + i * 22, 30, 11, 15, SKY);
            R(x - 22 + i * 22, 56, 7, 16, SKY); }
        R(x - 30, 36, 66, 4, WHITE);
        Man(x, 44, 22, PURPLE, WHITE, SKIN, 1, 0); Tri(x, 20, 6, 9, YELLOW);
        for (i = 0; i < 12; i++) R(x - 34 + i * 7, 70, 3, 3, ((int)(t * 4) + i) & 3 ? YELLOW : WHITE);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "THE SNOW QUEEN", SKY);
    } else if (shot == 3) {             /* a huge round head goes by */
        int x = 110 - (int)(s * 12), b = (int)(sinf((float)t * 1.2f) * 3);
        Ci(x, 34 + b, 28, RED); Ci(x - 10, 28 + b, 6, WHITE); Ci(x + 10, 28 + b, 6, WHITE);
        R(x - 12, 26 + b, 4, 5, K); R(x + 8, 26 + b, 4, 5, K);
        Ov(x, 46 + b, 13, 6, K); R(x - 12, 44 + b, 25, 2, WHITE);
        Ci(x - 24, 14 + b, 7, RED); Ci(x + 24, 14 + b, 7, RED);
        for (i = 0; i < 5; i++) Ln(x - 20 + i * 10, 60 + b, x - 26 + i * 13, 82, LGREY);
        for (i = 0; i < 5; i++) Man(x - 26 + i * 13, 86, 18, (int)(hs(i + 2) % 5) + RED, DGREY, SKIN, 1, (float)t * 4 + i);
        if (((int)(s * 2) & 1)) Txc(100, "LOOK UP!", RED);
    } else if (shot == 4) {             /* the balloon meets a lamp post */
        int b = (int)(sinf((float)t * 2) * 2), caught = s > 3;
        Ov(54, 36 + b, 24, 15, GREEN); Ov(74, 26 + b, 10, 9, GREEN);
        Ci(70, 18 + b, 4, GREEN); Ci(80, 18 + b, 4, GREEN);
        R(72, 24 + b, 3, 3, K); R(79, 24 + b, 3, 3, K); Ov(78, 32 + b, 5, 3, K);
        R(96, 12, 4, 54, DGREY); Ci(98, 10, 5, YELLOW);
        if (caught) { Ln(78, 30 + b, 98, 16, GREEN); for (i = 0; i < 6; i++) R(84 + (int)(hs(i) % 16), 14 + (int)(hs(i + 2) % 16), 2, 2, WHITE); }
        for (i = 0; i < 4; i++) Ln(40 + i * 10, 50 + b, 34 + i * 13, 82, LGREY);
        for (i = 0; i < 4; i++) Man(34 + i * 13, 86, 18, (int)(hs(i) % 5) + RED, DGREY, SKIN, 1, (float)t * 5 + i);
        if (((int)(s * 2) & 1)) Txc(6, caught ? "MIND THE LAMP!" : "STEADY NOW", RED);
    } else if (shot == 5) {             /* batons, up and down */
        int x = 110 - (int)(s * 14);
        for (i = 0; i < 5; i++) {
            int mx = x + i * 18 - (i & 1) * 6, my = 92 + (i & 1) * 6, up = ((int)(t * 4) + i) & 1;
            if (mx < -10 || mx > W + 10) continue;
            Man(mx, my, 22, WHITE, SKIN, SKIN, 1, (float)t * 7 + i);
            R(mx - 5, my - 28, 11, 4, RED); Tri(mx, my - 36, 3, 8, RED);
            { int by = my - 40 - up * 10; R(mx + 6, by, 2, 9, YELLOW); R(mx + 5, by - 2, 4, 3, WHITE); }
        }
        Snow(t, 14, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "AND CATCH!", YELLOW);
    } else {                            /* the last float of all */
        int x = 118 - (int)(s * 13);
        R(x - 30, 70, 66, 20, BROWN); R(x - 32, 88, 70, 4, LGREY);
        for (i = 0; i < 4; i++) Ci(x - 22 + i * 16, 94, 5, K);
        for (i = 0; i < 16; i++) R(x - 30 + i * 4, 68, 3, 3, ((int)(t * 4) + i) & 3 ? YELLOW : WHITE);
        TriD(x - 12, 56, 11, 12, RED); R(x - 24, 44, 8, 14, RED);
        Man(x - 10, 56, 20, RED, RED, SKIN, 1, 0); R(x - 15, 32, 11, 3, WHITE); Tri(x - 10, 24, 4, 8, RED);
        Deer(x + 20, 70, 18, (float)t * 4, 0);
        for (i = 0; i < 9; i++) Gift(x - 30 + i * 7, 70, 6, 7, (int)(hs(i) % 5) + RED, WHITE);
        Snow(t, 20, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, "HERE HE COMES", RED);
    }
}

/* ---- 26: the cat and the mouse ---- */
static void Mus(int x, int y, int c, double t)
{
    int w = (int)(sinf((float)t * 8) * 2);
    Ov(x, y - 4, 7, 4, c); Ov(x + 6, y - 7, 4, 4, c);
    Ci(x + 4, y - 11, 3, c); Ci(x + 9, y - 11, 3, c);
    R(x + 8, y - 8, 1, 1, K); R(x + 10, y - 7, 2, 1, RED);
    Ln(x - 6, y - 5, x - 12 + w, y - 9, c);
}
static void mov_mousecat(int shot, float s, double t)
{
    int i;
    if (shot == 0) {                    /* waiting by the little round door */
        int out = s > 4;
        R(0, 0, W, 86, SKY); R(0, 86, W, H - 86, BROWN); R(0, 84, W, 3, DGREY);
        R(0, 20, W, 3, WHITE); for (i = 0; i < 4; i++) { R(8 + i * 30, 26, 18, 14, WHITE); Fr(8 + i * 30, 26, 18, 14, LGREY); }
        Ci(96, 86, 9, K); R(87, 78, 19, 9, K);
        Cat(44, 86, GREY, t);
        Ln(52, 72, 62, 56, BROWN); R(58, 50, 12, 9, DGREY);
        if (out) Mus(84, 86, BROWN, t);
        if (((int)(s * 2) & 1)) Txc(6, out ? "AH HA" : "SHH...", K);
    } else if (shot == 1) {             /* over the table and through the dishes */
        int x = 118 - (int)(s * 17);
        R(0, 0, W, 70, YELLOW); R(0, 70, W, H - 70, BROWN);
        for (i = 0; i < 4; i++) { R(6 + i * 30, 10, 22, 18, LGREY); R(9 + i * 30, 13, 16, 12, GREY); }
        R(0, 66, W, 6, WHITE); R(0, 72, W, 3, LGREY);
        for (i = 0; i < 5; i++) { Ov(14 + i * 24, 64, 8, 4, WHITE); if (i & 1) R(10 + i * 24, 56, 9, 9, SKY); }
        Mus(x, 64, BROWN, t);
        Cat(x + 26, 66, GREY, t);
        for (i = 0; i < 6; i++) { int dx = x + 34 + i * 7; R(dx, 40 - (int)(hs(i) % 14), 7, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "AFTER HIM", K);
    } else if (shot == 2) {             /* the pan, and a very flat face */
        int hit = s > 3.4f;
        R(0, 0, W, 84, GREEN); R(0, 84, W, H - 84, BROWN);
        R(0, 24, W, 4, BROWN); for (i = 0; i < 5; i++) R(6 + i * 24, 12, 13, 12, LGREY);
        if (!hit) { Cat(50, 96, GREY, t); Mus(96, 94, BROWN, t);
            Ov(86, 70, 11, 7, DGREY); Ln(76, 70, 62, 66, DGREY); }
        else { Ov(50, 92, 12, 9, GREY); R(38, 74, 25, 19, GREY); R(42, 78, 5, 5, WHITE); R(53, 78, 5, 5, WHITE);
            R(43, 79, 3, 3, K); R(54, 79, 3, 3, K); R(44, 88, 13, 2, K);
            Ov(66, 86, 11, 7, DGREY); Mus(96, 94, BROWN, t);
            for (i = 0; i < 9; i++) R(36 + (int)(hs(i) % 30), 62 + (int)(hs(i + 3) % 14), 2, 2, YELLOW);
            if (((int)(s * 3) & 1)) Txc(6, "CLANG!", YELLOW); }
    } else if (shot == 3) {             /* the trap gets the wrong tail */
        int snap = s > 4;
        R(0, 0, W, 84, SKY); R(0, 84, W, H - 84, BROWN);
        R(30, 88, 44, 7, BROWN); Fr(30, 88, 44, 7, DGREY);
        if (!snap) { R(30, 82, 44, 2, LGREY); Ci(52, 86, 4, YELLOW); Mus(88, 94, BROWN, t); Cat(14, 94, GREY, t); }
        else { R(30, 86, 44, 3, LGREY); Cat(20, 96, GREY, t);
            Ln(28, 90, 44, 88, GREY); for (i = 0; i < 10; i++) R(34 + (int)(hs(i) % 30), 70 + (int)(hs(i + 2) % 16), 2, 2, YELLOW);
            Mus(96, 92, BROWN, t); R(92, 80, 8, 7, YELLOW);
            if (((int)(s * 3) & 1)) Txc(6, "SNAP!", YELLOW); }
    } else if (shot == 4) {             /* the tail on the tree */
        int pull = s > 3.6f;
        R(0, 0, W, 86, NAVY); R(0, 86, W, H - 86, BROWN);
        Tree(40, 92, 60, t, 1);
        Cat(84, 94, GREY, t);
        Ln(76, 88, 62, 72, GREY);
        if (!pull) { Ci(62, 72, 4, RED); Mus(54, 70, BROWN, t); }
        else { Mus(50, 94, BROWN, t);
            Ln(76, 88, 56, 92, GREY);
            for (i = 0; i < 8; i++) R(60 + (int)(hs(i) % 24), 76 + (int)(hs(i + 4) % 16), 2, 2, YELLOW);
            if (((int)(s * 3) & 1)) Txc(6, "YEOWW", YELLOW); }
    } else if (shot == 5) {             /* a hole in the pudding */
        int out = s > 3.4f;
        R(0, 0, W, 84, PURPLE); R(0, 84, W, H - 84, BROWN);
        R(0, 18, W, 4, YELLOW); for (i = 0; i < 9; i++) R(5 + i * 13, 22, 3, 6, (int)(hs(i) % 5) + RED);
        R(16, 78, 88, 8, WHITE); Ov(58, 74, 24, 14, BROWN); Ov(58, 64, 17, 7, WHITE);
        Tri(58, 50, 5, 8, DGREEN); Ci(55, 58, 2, RED); Ci(62, 58, 2, RED);
        if (out) { Ov(66, 72, 5, 4, K); Mus(74, 74, BROWN, t); }
        Cat(22, 86, GREY, t);
        if (((int)(s * 2) & 1)) Txc(6, out ? "FROM THE INSIDE" : "WHERE IS HE?", WHITE);
    } else if (shot == 6) {             /* out of the window, into the snow */
        int fly = s > 3, x = fly ? 46 + (int)((s - 3) * 13) : 44, y = fly ? 50 + (int)((s - 3) * (s - 3) * 5) : 60;
        R(0, 0, W, 84, SKY); R(0, 84, W, H - 84, WHITE); Hill(90, 4, WHITE);
        R(0, 0, 40, 100, BROWN); R(4, 20, 30, 50, NAVY);
        if (fly) { for (i = 0; i < 9; i++) { Tri(6 + (i % 3) * 11, 24 + (i / 3) * 16, 3, 6, WHITE); } }
        if (y > 86) { Ov(x, 94, 13, 7, WHITE); R(x - 5, 88, 10, 6, GREY);
            for (i = 0; i < 9; i++) R(x - 10 + (int)(hs(i) % 24), 84 + (int)(hs(i + 2) % 10), 2, 2, WHITE); }
        else Cat(x, y, GREY, t);
        Mus(20, 70, BROWN, t);
        Snow(t, 16, WHITE);
        if (((int)(s * 2) & 1)) Txc(6, fly ? "AND OUT" : "NOT AGAIN", K);
    } else {                            /* dinner for two, in the end */
        R(0, 0, W, 84, RED); R(0, 84, W, H - 84, BROWN);
        R(0, 20, W, 3, YELLOW); for (i = 0; i < 9; i++) R(4 + i * 13, 23, 3, 7, (int)(hs(i) % 5) + RED);
        R(16, 78, 88, 8, WHITE); R(18, 86, 6, 18, BROWN); R(96, 86, 6, 18, BROWN);
        Ov(60, 74, 15, 7, BROWN); R(50, 70, 7, 5, YELLOW); R(72, 70, 9, 5, GREEN);
        Cat(30, 78, GREY, t); Mus(92, 76, BROWN, t);
        R(26, 62, 9, 3, RED); R(88, 64, 9, 3, GREEN);
        for (i = 0; i < 5; i++) { float u = fmodf((float)t * 0.8f + i * 0.2f, 1); R(40 + i * 10, 60 - (int)(u * 36), 2, 2, WHITE); }
        if (((int)(s * 2) & 1)) Txc(6, "JUST FOR TODAY", WHITE);
    }
}

/* ---- 27: the games channel ---- */
static void mov_games(int shot, float s, double t)
{
    int i, k;
    R(0, 0, W, H, K);
    if (shot == 0) {                    /* the jumping plumber */
        int x = (int)(s * 15) % 150 - 14, jy = (int)(fabsf(sinf((float)t * 4)) * 22);
        R(0, 0, W, H, SKY);
        for (i = 0; i < 4; i++) { int cx = (int)(14 + i * 34 - t * 6) % 160 - 20;
            Ov(cx, 16 + (i & 1) * 10, 9, 4, WHITE); Ov(cx + 7, 15 + (i & 1) * 10, 6, 4, WHITE); }
        R(0, 92, W, H - 92, ORANGE); for (i = 0; i < W; i += 8) { R(i, 92, 7, 7, BROWN); R(i + 4, 99, 7, 7, BROWN); }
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
            if (k < (int)(hs(i) % 4)) { R(46 + i * 8, 100 - k * 8, 7, 7, (int)(hs(i + k) % 5) + RED); Fr(46 + i * 8, 100 - k * 8, 7, 7, K); }
        for (i = 0; i < 4; i++) { int bx = 70 + (i % 2) * 8, by = fy + (i / 2) * 8;
            R(bx, by, 7, 7, SKY); Fr(bx, by, 7, 7, K); }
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
        for (i = 0; i < 5; i++) { Tri(8 + i * 26, 48, 7, 24, DGREEN); R(7 + i * 26, 70, 3, 3, BROWN); }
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
        R(0, 0, W, 40, PURPLE); R(0, 40, W, H - 40, GREEN);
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

const unsigned char tvmov_nshot[NMOV] = {9, 9, 9, 9, 9, 8, 8, 8, 7, 8, 8, 8, 8, 8, 7, 8, 7, 7, 5, 8, 7, 7, 8, 8, 7, 7, 8, 8};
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
    case 0: mov_life(shot, cyc, t); break;
    case 1: mov_home(shot, cyc, t); break;
    case 2: mov_spooky(shot, cyc, t); break;
    case 3: mov_ship(shot, cyc, t); break;
    case 4: mov_toys(shot, cyc, t); break;
    case 5: mov_clay(shot, cyc, t); break;
    case 6: mov_robot(shot, cyc, t); break;
    case 7: mov_space(shot, cyc, t); break;
    case 8: mov_treasure(shot, cyc, t); break;
    case MOV_SLEIGH: mov_sleigh(shot, cyc, t); break;
    case MOV_SNOWMAN: mov_snowman(shot, cyc, t); break;
    case MOV_GRUMP: mov_grump(shot, cyc, t); break;
    case MOV_RNOSE: mov_rnose(shot, cyc, t); break;
    case MOV_GHOST: mov_ghosts(shot, cyc, t); break;
    case MOV_PUPPETS: mov_puppets(shot, cyc, t); break;
    case MOV_NATURE: mov_nature(shot, cyc, t); break;
    case MOV_SHOP: mov_shop(shot, cyc, t); break;
    case MOV_WEATHER: mov_weather(shot, cyc, t); break;
    case MOV_YULE: mov_yule(shot, cyc, t); break;
    case MOV_ADS: mov_ads(shot, cyc, t); break;
    case MOV_KIDSTV: mov_kidstv(shot, cyc, t); break;
    case MOV_VARIETY: mov_variety(shot, cyc, t); break;
    case MOV_TOWER: mov_tower(shot, cyc, t); break;
    case MOV_SLAP: mov_slap(shot, cyc, t); break;
    case MOV_GAMESHOW: mov_gameshow(shot, cyc, t); break;
    case MOV_PARADE: mov_parade(shot, cyc, t); break;
    case MOV_MOUSECAT: mov_mousecat(shot, cyc, t); break;
    default: mov_games(shot, cyc, t); break;
    }
    if (cyc < 0.25f) { int y; for (y = 0; y < H; y += 2) R(0, y, W, 1, K); }      /* a blink between shots */
}
