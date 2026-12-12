/* The TV's movie channels: nine very rough pixel cartoons, each a few shots long, drawn in code
 * straight into the TV's flat picture (120 x 109 or so, sixteen colours).  They are our own
 * doodles "in the manner of" well-loved films: no names, no logos, no dialogue, nothing copied.
 * No artwork on the disk at all; the whole lot is a few kilobytes of drawing calls. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "xmas.h"

#define NMOV 9
static unsigned char *B;
static int W, H;

enum { K, NAVY, BLUE, SKY, WHITE, LGREY, GREY, DGREY, RED, ORANGE, YELLOW, GREEN, DGREEN, BROWN, SKIN, PURPLE };
static const unsigned char base_pal[16][3] = {
    {0, 0, 0}, {10, 14, 50}, {40, 70, 170}, {110, 170, 240}, {255, 255, 255}, {190, 195, 205}, {120, 125, 135},
    {60, 62, 70}, {215, 40, 40}, {240, 140, 40}, {250, 220, 70}, {60, 180, 70}, {20, 90, 40}, {120, 75, 40},
    {240, 190, 150}, {150, 80, 190}};

void tvmov_palette(int m, unsigned char *pal, float *level, float *col)
{
    int i;
    for (i = 0; i < 16; i++) {
        int r = base_pal[i][0], g = base_pal[i][1], b = base_pal[i][2];
        if (m == 0) r = g = b = (r * 30 + g * 59 + b * 11) / 100;      /* the old film is black and white */
        pal[i * 3] = r; pal[i * 3 + 1] = g; pal[i * 3 + 2] = b;
    }
    *level = 0.7f;
    col[0] = m == 0 ? 170 : 150; col[1] = m == 0 ? 170 : 150; col[2] = m == 0 ? 170 : 185;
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
    "22202" "61202" "00002";
static void Tx(int x, int y, const char *s, int c)
{
    for (; *s; s++, x += 4) {
        int g = *s >= 'A' && *s <= 'Z' ? *s - 'A' : *s == '!' ? 26 : *s == '?' ? 27 : *s == '.' ? 28 : -1, r, b;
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
        if (s > 2 && ((int)(s * 3) & 1)) Txc(6, "MERRY CHRISTMAS!", WHITE);
    } else {                            /* home: the bell on the tree rings */
        float sw = sinf((float)t * 8);
        R(0, 0, W, 84, GREY); R(0, 84, W, H - 84, BROWN);
        R(87, 78, 4, 8, K); Tri(89, 22, 22, 22, DGREEN); Tri(89, 38, 26, 22, DGREEN); Tri(89, 54, 30, 26, DGREEN);
        for (i = 0; i < 12; i++) R(70 + hs(i) % 38, 40 + hs(i + 40) % 36, 2, 2, (i & 1) ? YELLOW : WHITE);
        Ci(89 + (int)(sw * 3), 34, 3, YELLOW); R(88 + (int)(sw * 4), 38, 2, 2, K);
        Man(30, 98, 30, DGREY, K, SKIN, 0, 0); Man(47, 98, 27, LGREY, LGREY, SKIN, 0, 0); Man(39, 99, 14, WHITE, GREY, SKIN, 1, 0);
        if (s > 1.5f) { int wy = 26 - (int)((s - 1.5f) * 4); Ln(84, wy - 2, 88, wy, WHITE); Ln(88, wy, 92, wy - 2, WHITE); }
        if (((int)(s * 2) & 1)) Tx(98, 26, "DING!", WHITE);
    }
    Snow(t, shot == 2 ? 0 : 26, WHITE);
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
    } else {                            /* the paint can on the stairs */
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
        if (hit && s < 6) Txc(8, "BONK!", WHITE);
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
    } else {                            /* the unmasking */
        int up = s > 3.5f ? (int)((s - 3.5f) * 30) : 0;
        R(0, 0, W, 86, PURPLE); R(0, 86, W, H - 86, BROWN);
        Man(14, 100, 22, BLUE, BLUE, SKIN, 0, 0); Man(25, 100, 20, PURPLE, PURPLE, SKIN, 0, 0); Man(36, 100, 18, ORANGE, RED, SKIN, s > 3.5f, 0);
        Man(47, 100, 22, GREEN, BROWN, SKIN, s > 3.5f, 0); Dog(60, 102, 0);
        if (up) { Man(92, 100, 30, GREY, DGREY, SKIN, 0, 0); R(89, 76, 6, 1, K); }
        if (up < 60) Ghost(92, 98 - up, up ? 0 : t);
        if (s > 4.5f) Txc(8, "AHA!", YELLOW); else if (((int)(s * 2) & 1)) Txc(8, "BOO?", WHITE);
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
    } else {                            /* the iceberg */
        float tilt = s > 3 ? (s - 3) * 0.06f : 0;
        int x = s < 3 ? (int)(s * 8) - 30 : -6, y = 66 + (s > 3 ? (int)((s - 3) * 2.5f) : 0);
        R(0, 0, W, H, NAVY); Stars(26, WHITE);
        Tri(98, 30, 22, 50, WHITE); Tri(104, 44, 12, 36, SKY); Tri(84, 56, 10, 24, LGREY);
        Ship(x, y, tilt); Sea(76, t, BLUE, SKY);
        if (s > 3.5f) { int bx = 20 + (int)((s - 3.5f) * 3), bb = (int)(sinf((float)t * 3) * 1.5f);
            R(bx, 82 + bb, 16, 4, BROWN); Man(bx + 5, 82 + bb, 8, RED, RED, SKIN, 1, 0); Man(bx + 11, 82 + bb, 8, DGREY, DGREY, SKIN, 0, 0); }
        if (s > 5 && ((int)(s * 3) & 1)) Txc(96, "BRRR!", WHITE);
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
        if (s > 2 && s < 6) Txc(92, "WHEEE!", WHITE);
    } else {                            /* the rocket and the moving van */
        int x = (int)(s * 9) - 6, fl = (int)(t * 20) & 1;
        R(0, 0, W, 60, SKY); R(0, 60, W, H - 60, GREEN); R(0, 74, W, 24, DGREY);
        for (i = 0; i < 6; i++) R((i * 24 - (int)(t * 90) % 24 + 24) % 144 - 12, 85, 12, 2, YELLOW);
        for (i = 0; i < 3; i++) { int tx = (i * 60 - (int)(t * 40) % 180 + 360) % 180 - 20; R(tx, 48, 3, 14, BROWN); Ci(tx + 1, 44, 7, DGREEN); }
        R(84, 56, 36, 26, WHITE); R(84, 64, 36, 4, RED); R(76, 68, 9, 14, RED); Ci(84, 84, 4, K); Ci(110, 84, 4, K);
        R(x, 52, 20, 5, RED); R(x + 20, 53, 3, 3, WHITE);
        R(x - 6 - fl * 3, 52, 6 + fl * 3, 5, fl ? YELLOW : ORANGE);
        Man(x + 6, 52, 9, YELLOW, BLUE, SKIN, 1, 0); Man(x + 13, 52, 9, WHITE, WHITE, SKIN, 2, 0);
        for (i = 0; i < 5; i++) R(x - 8 - (int)(hs(i + (int)(t * 12)) % 14), 50 + hs(i * 3 + (int)(t * 12)) % 9, 1, 1, YELLOW);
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
    } else {                            /* into the storybook */
        int x = 12 + (int)(s * 11), in = x > 78;
        R(76, 44, 40, 56, RED); R(79, 47, 34, 50, WHITE);
        for (i = 0; i < 6; i++) R(83, 54 + i * 6, 26, 1, LGREY);
        if (!in) Clay(x, 100, 22, (float)t * 8);
        else { for (i = 0; i < 8; i++) { float a = i * 0.785f + (float)t * 3; R(96 + (int)(cosf(a) * (4 + (s - 6) * 9)), 72 + (int)(sinf(a) * (4 + (s - 6) * 9)), 2, 2, YELLOW); }
            Txc(8, "POP!", YELLOW); }
        Pony(30, 100, in ? (float)t * 10 : 0);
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
        if (((int)(s) & 1)) Txc(96, "MORE BOOKS!", YELLOW);
    } else {                            /* chasing a butterfly */
        int x = (int)(s * 9) + 4, bx = x + 26 + (int)(sinf((float)t * 3) * 6), by = 52 + (int)(sinf((float)t * 5) * 8), f = (int)(t * 12) & 1;
        R(0, 0, W, 70, SKY); Ci(100, 16, 8, YELLOW); R(0, 70, W, H - 70, GREEN);
        for (i = 0; i < 10; i++) { int fx = hs(i) % W, fy = 76 + hs(i + 20) % 30; R(fx, fy, 1, 4, DGREEN); R(fx - 1, fy - 2, 3, 2, i & 1 ? RED : YELLOW); }
        Robot(x, 98, 2, 1, 1);
        R(bx - 2 - f, by - f, 2 + f, 2, PURPLE); R(bx + 1, by - f, 2 + f, 2, PURPLE); R(bx, by, 1, 3, K);
        if (s > 4) Txc(6, "ALIVE!", WHITE);
    }
}

/* ---- 7: the space adventure ---- */
static void mov_space(int shot, float s, double t)
{
    static const char *crawl[] = {"A WHILE AGO", "IN A LIVING ROOM", "FAR FAR AWAY...", "", "IT IS A TIME OF", "CHRISTMAS.",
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
    } else {                            /* the round station goes bang */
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
            if (s > 6) Txc(98, "HOORAY!", YELLOW);
        }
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
        if (((int)(s * 3) & 1)) Txc(22, "RUN!", YELLOW);
    } else {                            /* the pirate ship in the cavern */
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
        if (s < 4 && ((int)(s * 2) & 1)) Txc(100, "TREASURE!", YELLOW);
    }
}

void tvmov_render(int m, double t, unsigned char *buf, int w, int h)
{
    static const unsigned char nshot[NMOV] = {3, 3, 3, 3, 3, 3, 3, 4, 3};
    float cyc;
    int shot;
    if (m < 0 || m >= NMOV) m = 0;
    B = buf; W = w; H = h;
    cyc = fmodf((float)fmod(t, 9600.0), nshot[m] * 8.0f); shot = (int)(cyc / 8); cyc -= shot * 8;
    switch (m) {
    case 0: mov_life(shot, cyc, t); break;
    case 1: mov_home(shot, cyc, t); break;
    case 2: mov_spooky(shot, cyc, t); break;
    case 3: mov_ship(shot, cyc, t); break;
    case 4: mov_toys(shot, cyc, t); break;
    case 5: mov_clay(shot, cyc, t); break;
    case 6: mov_robot(shot, cyc, t); break;
    case 7: mov_space(shot, cyc, t); break;
    default: mov_treasure(shot, cyc, t); break;
    }
    if (cyc < 0.25f) { int y; for (y = 0; y < H; y += 2) R(0, y, W, 1, K); }      /* a blink between shots */
}
