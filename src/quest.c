/* SANTA'S QUEST - a top-down Christmas adventure for the Dandy Entertainment System.
 *
 * Nine screens of snow, flipping one screenful at a time the way the old overhead
 * adventures did.  Santa walks with the arrows and throws snowballs with Z; a snowball
 * bursts a snowman, and three of the snowmen are sitting on a present.  Carry all three
 * back to the sleigh in the middle of the world and the game is won.
 *
 * It is meant for a three-year-old: nobody dies, nothing is hidden behind a puzzle, and
 * the presents are the only things on the map that glitter.  Being bumped costs a heart
 * and pushes Santa back a step; with no hearts left he wakes up at the sleigh with all
 * three again and keeps whatever he had found.
 *
 * Everything here is drawn from rectangles into the frame buffer games.c lends us, in the
 * sixteen colours of the cartridge palette, so it costs no artwork at all. */
#include <string.h>
#include <stdio.h>

#define QW 16                    /* tiles across a screen */
#define QH 13                    /* tiles down, under the bar */
#define TS 16                    /* a tile */
#define BAR 16                   /* the bar at the top */
#define SW (QW * TS)
#define SH (QH * TS)
#define WX 3                     /* screens across the world */
#define WY 3

enum { T_SNOW, T_TREE, T_ROCK, T_ICE, T_SLEIGH, T_HOUSE };
enum { K, NIGHT, SKY, WHT, LGR, RED, DRED, GRN, DGRN, BRN, SKIN, YEL, ORG, BLU, CYN, PUR };

static unsigned char map_[WY][WX][QH][QW];
static int sx_, sy_;                           /* which screen */
static float px, py;                           /* Santa, in pixels, top left of a 16x16 */
static int face;                               /* 0 down 1 up 2 left 3 right */
static float walk_t;
static int hearts, got, done, flash;
static float win_t;
static unsigned long seed = 2026;

typedef struct { float x, y; int dir, alive, has_gift; float t; } Snowman;
#define NSM 3
static Snowman sm[WY][WX][NSM];

typedef struct { float x, y, dx, dy; int live; } Ball;
static Ball ball;

static unsigned char *FB;
static int BASE;

static int rnd_(int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)n); }

/* ---- drawing, into the buffer games.c lends us ---- */
static void fill(int x, int y, int w, int h, int c)
{
    int i;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > BAR + SH) h = BAR + SH - y;
    if (w <= 0 || h <= 0) return;
    for (i = 0; i < h; i++) memset(FB + (y + i) * SW + x, (unsigned char)(BASE + c), (size_t)w);
}

/* ---- the world ---- */
static void build(void)
{
    int gx, gy, x, y, k;
    seed = 2026;
    memset(map_, 0, sizeof map_);
    for (gy = 0; gy < WY; gy++)
        for (gx = 0; gx < WX; gx++) {
            for (k = 0; k < 26; k++) {            /* trees and rocks, never on the border lane */
                x = 1 + rnd_(QW - 2); y = 1 + rnd_(QH - 2);
                map_[gy][gx][y][x] = (unsigned char)(rnd_(4) ? T_TREE : T_ROCK);
            }
            for (k = 0; k < 2; k++) {             /* a frozen pond, in one piece */
                int w = 3 + rnd_(3), h = 2 + rnd_(2), i2, j2;
                x = 2 + rnd_(QW - 4 - w); y = 2 + rnd_(QH - 4 - h);
                for (j2 = 0; j2 < h; j2++)
                    for (i2 = 0; i2 < w; i2++) map_[gy][gx][y + j2][x + i2] = T_ICE;
            }
            for (x = 0; x < QW; x++) {            /* a clear lane along each edge, so no screen can be sealed off */
                map_[gy][gx][0][x] = map_[gy][gx][QH - 1][x] = T_SNOW;
            }
            for (y = 0; y < QH; y++) map_[gy][gx][y][0] = map_[gy][gx][y][QW - 1] = T_SNOW;
            for (k = 0; k < NSM; k++) {
                Snowman *s = &sm[gy][gx][k];
                int tries = 0;
                do {                                  /* never within arm's reach of where Santa stands */
                    s->x = (float)(32 + rnd_(SW - 96));
                    s->y = (float)(BAR + 32 + rnd_(SH - 96));
                } while (gx == 1 && gy == 1 && ++tries < 20 &&
                         s->x > 7 * TS - 72 && s->x < 7 * TS + 72 &&
                         s->y > BAR + 8 * TS - 72 && s->y < BAR + 8 * TS + 72);
                s->dir = rnd_(4); s->alive = 1; s->has_gift = 0; s->t = (float)rnd_(60) / 30.0f;
            }
        }
    map_[1][1][6][7] = T_SLEIGH;                   /* home, in the middle of the world */
    map_[1][1][6][8] = T_SLEIGH;
    map_[0][0][3][3] = T_HOUSE;                    /* something to look at in the corners */
    map_[2][2][9][12] = T_HOUSE;
    sm[0][0][0].has_gift = 1;                      /* the three that matter */
    sm[1][2][0].has_gift = 1;
    sm[2][1][0].has_gift = 1;
    for (gy = 0; gy < WY; gy++)                    /* nothing stands on the sleigh */
        for (gx = 0; gx < WX; gx++) { (void)gx; }
}

static int solid_at(int gx, int gy, float fx, float fy)
{
    int tx = (int)fx / TS, ty = ((int)fy - BAR) / TS, t;
    if (tx < 0 || ty < 0 || tx >= QW || ty >= QH) return 0;
    t = map_[gy][gx][ty][tx];
    return t == T_TREE || t == T_ROCK || t == T_HOUSE;
}
static int blocked(float nx, float ny)
{
    return solid_at(sx_, sy_, nx + 3, ny + 8) || solid_at(sx_, sy_, nx + 12, ny + 8) ||
           solid_at(sx_, sy_, nx + 3, ny + 15) || solid_at(sx_, sy_, nx + 12, ny + 15);
}

void quest_new(void)
{
    build();
    sx_ = sy_ = 1;
    px = (float)(7 * TS); py = (float)(BAR + 8 * TS);
    face = 0; walk_t = 0; hearts = 3; got = 0; done = 0; flash = 90; win_t = 0;   /* a moment to look around first */
    ball.live = 0;
}

/* ---- a step of the game ---- */
void quest_step(int kl, int kr, int ku, int kd, int ka)
{
    float sp = 1.7f, nx = px, ny = py;
    int i, moved = 0;
    if (done) { win_t += 1.0f / 60; return; }
    if (flash > 0) flash--;

    if (kl) { nx -= sp; face = 2; moved = 1; }
    else if (kr) { nx += sp; face = 3; moved = 1; }
    if (ku) { ny -= sp; face = 1; moved = 1; }
    else if (kd) { ny += sp; face = 0; moved = 1; }
    if (moved) walk_t += 0.18f;

    if (!blocked(nx, py)) px = nx;
    if (!blocked(px, ny)) py = ny;

    /* off the edge: the next screen along */
    if (px < -6 && sx_ > 0) { sx_--; px = (float)(SW - 10); }
    else if (px > SW - 10 && sx_ < WX - 1) { sx_++; px = -6; }
    else if (px < 0) px = 0;
    else if (px > SW - 16) px = (float)(SW - 16);
    if (py < BAR - 6 && sy_ > 0) { sy_--; py = (float)(BAR + SH - 10); }
    else if (py > BAR + SH - 10 && sy_ < WY - 1) { sy_++; py = (float)(BAR - 6); }
    else if (py < BAR) py = (float)BAR;
    else if (py > BAR + SH - 16) py = (float)(BAR + SH - 16);

    /* a snowball, one at a time */
    if (ka && !ball.live) {
        ball.live = 1;
        ball.x = px + 5; ball.y = py + 5;
        ball.dx = face == 2 ? -3.4f : face == 3 ? 3.4f : 0;
        ball.dy = face == 1 ? -3.4f : face == 0 ? 3.4f : 0;
    }
    if (ball.live) {
        ball.x += ball.dx; ball.y += ball.dy;
        if (ball.x < 0 || ball.x > SW - 6 || ball.y < BAR || ball.y > BAR + SH - 6 ||
            solid_at(sx_, sy_, ball.x + 3, ball.y + 3)) ball.live = 0;
    }

    for (i = 0; i < NSM; i++) {
        Snowman *s = &sm[sy_][sx_][i];
        float mx, my;
        if (!s->alive) continue;
        s->t -= 1.0f / 60;
        if (s->t <= 0) { s->t = 1.0f + (float)rnd_(120) / 60.0f; s->dir = rnd_(4); }
        mx = s->x + (s->dir == 2 ? -0.55f : s->dir == 3 ? 0.55f : 0);
        my = s->y + (s->dir == 1 ? -0.55f : s->dir == 0 ? 0.55f : 0);
        if (!solid_at(sx_, sy_, mx + 8, my + 14) && mx > 4 && mx < SW - 20 && my > BAR + 4 && my < BAR + SH - 20) {
            s->x = mx; s->y = my;
        } else s->dir = rnd_(4);

        if (ball.live && ball.x + 6 > s->x && ball.x < s->x + 16 && ball.y + 6 > s->y && ball.y < s->y + 16) {
            s->alive = 0; ball.live = 0;
            if (s->has_gift && got < 3) got++;
        }
        if (!flash && px + 13 > s->x && px + 3 < s->x + 16 && py + 15 > s->y && py + 6 < s->y + 16) {
            flash = 60;
            px += face == 2 ? 14.0f : face == 3 ? -14.0f : 0;
            py += face == 1 ? 14.0f : face == 0 ? -14.0f : 0;
            if (--hearts <= 0) { hearts = 3; sx_ = sy_ = 1; px = (float)(7 * TS); py = (float)(BAR + 8 * TS); flash = 90; }
        }
    }

    /* home with all three */
    if (got >= 3 && sx_ == 1 && sy_ == 1) {
        float hx = (float)(7 * TS), hy = (float)(BAR + 6 * TS);
        if (px + 16 > hx - 8 && px < hx + 40 && py + 16 > hy - 8 && py < hy + 40) { done = 1; win_t = 0; }
    }
}

/* ---- the picture ---- */
static void draw_tree(int x, int y)
{
    fill(x + 6, y + 11, 4, 5, BRN);
    fill(x + 2, y + 7, 12, 5, DGRN);
    fill(x + 3, y + 3, 10, 5, GRN);
    fill(x + 5, y, 6, 4, GRN);
    fill(x + 3, y + 7, 12, 1, WHT);
    fill(x + 4, y + 3, 10, 1, WHT);
}
static void draw_rock(int x, int y)
{
    fill(x + 2, y + 6, 12, 8, LGR);
    fill(x + 4, y + 3, 8, 4, LGR);
    fill(x + 4, y + 3, 8, 1, WHT);
    fill(x + 2, y + 12, 12, 2, NIGHT);
}
static void draw_house(int x, int y)
{
    fill(x, y + 5, 16, 11, BRN);
    fill(x, y + 1, 16, 5, DRED);
    fill(x, y + 1, 16, 1, WHT);
    fill(x + 6, y + 9, 5, 7, DRED);
    fill(x + 2, y + 8, 3, 3, YEL);
    fill(x + 12, y + 8, 3, 3, YEL);
}
static void draw_sleigh(int x, int y)
{
    fill(x, y + 6, 32, 10, RED);
    fill(x, y + 6, 32, 2, DRED);
    fill(x + 22, y, 10, 8, RED);
    fill(x - 2, y + 17, 36, 2, YEL);
    fill(x + 2, y + 14, 3, 4, YEL);
    fill(x + 27, y + 14, 3, 4, YEL);
    fill(x + 4, y + 9, 16, 4, YEL);
}
static void draw_snowman(int x, int y, int gift)
{
    fill(x + 2, y + 9, 12, 7, WHT);
    fill(x + 4, y + 4, 8, 6, WHT);
    fill(x + 5, y, 6, 5, WHT);
    fill(x + 4, y - 2, 8, 2, K);
    fill(x + 6, y - 5, 4, 3, K);
    fill(x + 6, y + 1, 2, 1, K);
    fill(x + 9, y + 1, 2, 1, K);
    fill(x + 7, y + 3, 3, 1, ORG);
    fill(x + 5, y + 6, 1, 1, K);
    fill(x + 10, y + 6, 1, 1, K);
    if (gift) { fill(x + 3, y + 13, 10, 4, PUR); fill(x + 7, y + 13, 2, 4, YEL); }
}
static void draw_santa(int x, int y, int f, int step)
{
    int lean = step ? 1 : 0;
    fill(x + 3 + lean, y + 13, 4, 3, K);
    fill(x + 9 - lean, y + 13, 4, 3, K);
    fill(x + 3, y + 6, 10, 8, RED);
    fill(x + 3, y + 10, 10, 2, K);
    fill(x + 7, y + 10, 2, 2, YEL);
    fill(x + 1, y + 7, 2, 5, RED);
    fill(x + 13, y + 7, 2, 5, RED);
    if (f == 0) {                                  /* towards us */
        fill(x + 4, y + 1, 8, 5, SKIN);
        fill(x + 5, y + 3, 2, 1, K);
        fill(x + 9, y + 3, 2, 1, K);
        fill(x + 3, y + 5, 10, 2, WHT);
    } else if (f == 1) {                           /* away */
        fill(x + 4, y + 1, 8, 5, RED);
    } else {                                       /* side on */
        int d = f == 2 ? -1 : 1;
        fill(x + 4, y + 1, 8, 5, SKIN);
        fill(x + 7 + d * 3, y + 3, 2, 1, K);
        fill(x + 3, y + 5, 10, 2, WHT);
    }
    fill(x + 3, y, 10, 2, RED);
    fill(x + 2, y + 1, 12, 1, WHT);
    fill(x + 10, y - 3, 4, 3, RED);
    fill(x + 12, y - 5, 4, 3, WHT);
}

void quest_draw(unsigned char *fb, int base)
{
    int x, y, i;
    FB = fb; BASE = base;
    fill(0, BAR, SW, SH, WHT);                      /* snow, with a little tread in it */
    for (y = BAR + 3; y < BAR + SH; y += 7)
        for (x = ((y / 7) & 1) ? 0 : 4; x < SW; x += 11) fill(x, y, 2, 1, LGR);
    for (y = 0; y < QH; y++)                        /* the ponds first, so trees stand on them */
        for (x = 0; x < QW; x++)
            if (map_[sy_][sx_][y][x] == T_ICE) {
                int ox = x * TS, oy = BAR + y * TS;
                int up = y > 0 && map_[sy_][sx_][y - 1][x] == T_ICE;
                int dn = y < QH - 1 && map_[sy_][sx_][y + 1][x] == T_ICE;
                int le = x > 0 && map_[sy_][sx_][y][x - 1] == T_ICE;
                int ri = x < QW - 1 && map_[sy_][sx_][y][x + 1] == T_ICE;
                fill(ox, oy, TS, TS, CYN);
                if (!up) fill(ox, oy, TS, 2, SKY);   /* a rim where the pond ends */
                if (!dn) fill(ox, oy + TS - 2, TS, 2, SKY);
                if (!le) fill(ox, oy, 2, TS, SKY);
                if (!ri) fill(ox + TS - 2, oy, 2, TS, SKY);
                if (((x + y) & 3) == 0) fill(ox + 4, oy + 5, 7, 1, WHT);
            }
    for (y = 0; y < QH; y++)
        for (x = 0; x < QW; x++) {
            int t = map_[sy_][sx_][y][x], ox = x * TS, oy = BAR + y * TS;
            if (t == T_TREE) draw_tree(ox, oy);
            else if (t == T_ROCK) draw_rock(ox, oy);
            else if (t == T_HOUSE) draw_house(ox, oy);
        }
    if (sx_ == 1 && sy_ == 1) draw_sleigh(7 * TS, BAR + 6 * TS);
    for (i = 0; i < NSM; i++) {
        Snowman *s = &sm[sy_][sx_][i];
        if (s->alive) draw_snowman((int)s->x, (int)s->y, s->has_gift);
    }
    if (ball.live) { fill((int)ball.x, (int)ball.y, 6, 6, WHT); fill((int)ball.x + 1, (int)ball.y + 1, 3, 3, CYN); }
    if (!flash || (flash & 4)) draw_santa((int)px, (int)py, face, ((int)walk_t) & 1);

    fill(0, 0, SW, BAR, NIGHT);                     /* the bar */
    for (i = 0; i < 3; i++) {
        int hx = 6 + i * 12;
        if (i < hearts) { fill(hx, 5, 8, 5, RED); fill(hx + 1, 4, 2, 1, RED); fill(hx + 5, 4, 2, 1, RED); fill(hx + 2, 10, 4, 2, RED); }
        else fill(hx, 5, 8, 5, DRED);
    }
    for (i = 0; i < 3; i++) {
        int gx = SW - 40 + i * 12;
        fill(gx, 4, 9, 8, i < got ? PUR : NIGHT);
        fill(gx + 3, 4, 3, 8, i < got ? YEL : LGR);
        fill(gx, 7, 9, 2, i < got ? YEL : LGR);
    }
    if (done) {
        fill(28, 80, 200, 56, NIGHT);
        fill(28, 80, 200, 2, YEL);
        fill(28, 134, 200, 2, YEL);
    }
}

int quest_won(void) { return done; }
float quest_win_t(void) { return win_t; }
int quest_got(void) { return got; }
