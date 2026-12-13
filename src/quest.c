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
#include "xmas.h"

#define QW 16                    /* tiles across a screen */
#define QH 13                    /* tiles down, under the bar */
#define TS 16                    /* a tile */
#define BAR 16                   /* the bar at the top */
#define SW (QW * TS)
#define SH (QH * TS)
#define WX 3                     /* screens across the world */
#define WY 3

enum { T_SNOW, T_TREE, T_ROCK, T_ICE, T_SLEIGH, T_HOUSE, T_HOLE, T_RAMP };
enum { M_OVER, M_SIDE, M_FLY, M_DRILL };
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

/* a present lying in the snow, where its snowman burst */
typedef struct { float x, y; int live; } Gift;
static Gift gift[WY][WX];
/* a puff of snow, so a burst snowman and a thrown snowball land with something to see */
#define NPUFF 8
static struct { float x, y, t; } puff[NPUFF];
static int puff_n;
static void add_puff(float x, float y)
{
    puff[puff_n % NPUFF].x = x; puff[puff_n % NPUFF].y = y; puff[puff_n % NPUFF].t = 1.0f;
    puff_n++;
}

static int rnd_(int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)n); }

static unsigned char *FB;
static int BASE;

/* ---- the three other games -------------------------------------------------------
 * The house leads to a dungeon seen from the side, the hole in the ice to a dig, and
 * the ramp to a flight.  Each is short, each is won by getting to the far end, and each
 * hands back a present.  They share Santa's position and a little gravity. */
void quest_new(void);
static int mode = M_OVER, prize, alone;        /* which game, which present it pays, on its own? */
static float vx, vy;                           /* for the ones with gravity */
static int on_ground, scroll;
static float dig_t;
#define DW 10                                  /* the dig, in blocks */
#define DH 24
static unsigned char dig[DH][DW];
#define NOBST 14
static struct { float x, y, h; int kind; } obst[NOBST];   /* chimneys to fly between */
static float fly_x;
static int won_leg[3];

static void leg_start(int m, int which)
{
    int i, j;
    mode = m; prize = which;
    vx = vy = 0; scroll = 0; on_ground = 0; dig_t = 0; fly_x = 0;
    if (m == M_SIDE) { px = 24; py = 120; }
    else if (m == M_DRILL) {
        px = (float)(DW / 2 * 24 - 12); py = (float)BAR;
        for (j = 0; j < DH; j++)
            for (i = 0; i < DW; i++) dig[j][i] = (unsigned char)(j < 2 ? 0 : 1 + rnd_(4));
    } else {
        px = 30; py = (float)(BAR + 80);
        for (i = 0; i < NOBST; i++) {
            obst[i].x = 180.0f + i * 110.0f;
            obst[i].h = (float)(40 + rnd_(70));
            obst[i].kind = rnd_(2);
        }
    }
}
static void leg_done(void)
{
    audio_sfx(SFX_JINGLE);
    if (alone) { done = 1; win_t = 0; return; }
    if (prize >= 0 && prize < 3 && !won_leg[prize]) { won_leg[prize] = 1; if (got < 3) got++; }
    mode = M_OVER;
    flash = 90;
}

/* Each of the three has its own place on the console's menu as well. */
void quest_cave(void) { quest_new(); alone = 1; leg_start(M_SIDE, -1); }
void quest_dig(void)  { quest_new(); alone = 1; leg_start(M_DRILL, -1); }
void quest_fly(void)  { quest_new(); alone = 1; leg_start(M_FLY, -1); }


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
    map_[0][0][3][3] = T_HOUSE;                    /* landmarks, so the screens tell themselves apart */
    map_[1][2][6][8] = T_HOLE;
    map_[2][1][5][4] = T_RAMP;
    map_[2][2][9][12] = T_HOUSE;
    sm[0][0][0].has_gift = 1;                      /* the three snowmen that matter */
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
    alone = 0;
    memset(won_leg, 0, sizeof won_leg);
    sx_ = sy_ = 1;
    px = (float)(7 * TS); py = (float)(BAR + 8 * TS);
    face = 0; walk_t = 0; hearts = 3; got = 0; done = 0; flash = 90; win_t = 0;   /* a moment to look around first */
    ball.live = 0;
    memset(gift, 0, sizeof gift);
    memset(puff, 0, sizeof puff);
    puff_n = 0;
}

/* ---- a step of the game ---- */
/* The dungeon, seen from the side: run right, jump the gaps, reach the present. */
static int side_solid(float x, float y)
{
    int c = (int)((x + scroll) / 24), r = (int)((y - BAR) / 24);
    if (r < 0 || r > 7) return 0;
    if (c < 0) return 1;
    if (c > 95) return 0;
    if (r == 7) return ((c / 7) & 3) != 2;                 /* a floor with gaps in it */
    if (r == 4 && ((c / 5) & 3) == 1) return 1;            /* ledges to jump to */
    if (r == 2 && ((c / 9) & 3) == 2) return 1;
    return 0;
}
static void side_step(int kl, int kr, int ka)
{
    float nx;
    vy += 0.55f;
    if (vy > 9) vy = 9;
    if (ka && on_ground) { vy = -7.6f; on_ground = 0; audio_sfx(SFX_JUMP); }
    nx = px + (kr ? 2.3f : kl ? -2.3f : 0);
    if (!side_solid(nx + 4, py + 8) && !side_solid(nx + 12, py + 8)) px = nx;
    py += vy;
    on_ground = 0;
    if (vy > 0 && (side_solid(px + 4, py + 16) || side_solid(px + 12, py + 16))) {
        py = (float)(((int)(py + 16 - BAR) / 24) * 24 + BAR - 16);
        vy = 0; on_ground = 1;
    }
    if (py > BAR + SH + 40) { px = 24; py = 120; vy = 0; scroll = 0; audio_sfx(SFX_BUMP); }
    if (px > SW / 2) { scroll += (int)(px - SW / 2); px = (float)(SW / 2); }
    if (scroll > 95 * 24 - SW) leg_done();
}

/* The dig: press a direction into a block and it is gone.  Nothing can crush you. */
static void drill_step(int kl, int kr, int ku, int kd)
{
    int c = (int)(px + 12) / 24, r = (int)(py + 12 - BAR) / 24, i, j;
    dig_t -= 1.0f / 60;
    if (dig_t > 0) return;
    if (kd && r + 1 < DH) { if (dig[r + 1][c]) { dig[r + 1][c] = 0; audio_sfx(SFX_STOMP); } py += 24; dig_t = 0.18f; }
    else if (kl && c > 0) { if (dig[r][c - 1]) { dig[r][c - 1] = 0; audio_sfx(SFX_STOMP); } px -= 24; dig_t = 0.18f; }
    else if (kr && c + 1 < DW) { if (dig[r][c + 1]) { dig[r][c + 1] = 0; audio_sfx(SFX_STOMP); } px += 24; dig_t = 0.18f; }
    else if (ku && r > 0 && !dig[r - 1][c]) { py -= 24; dig_t = 0.18f; }
    for (j = DH - 2; j >= 0; j--)                          /* anything with nothing under it falls */
        for (i = 0; i < DW; i++)
            if (dig[j][i] && !dig[j + 1][i] && (j + 1) * 24 + BAR != (int)py + 12 - ((int)py + 12 - BAR) % 24)
                { dig[j + 1][i] = dig[j][i]; dig[j][i] = 0; }
    if ((int)(py + 12 - BAR) / 24 >= DH - 1) leg_done();
}

/* The flight: tap to climb, let go to fall, through the gaps between the chimneys. */
static void fly_step(int ka)
{
    int i;
    vy += 0.36f;
    if (ka) vy = -3.4f;
    if (vy > 7) vy = 7;
    py += vy;
    fly_x += 2.6f;
    if (py < BAR) { py = (float)BAR; vy = 0; }
    if (py > BAR + SH - 20) { py = (float)(BAR + SH - 20); vy = 0; }
    for (i = 0; i < NOBST; i++) {
        float sx2 = obst[i].x - fly_x;
        if (sx2 < 40 && sx2 > -20) {
            float top = obst[i].kind ? (float)BAR : BAR + SH - obst[i].h;
            float bot = obst[i].kind ? BAR + obst[i].h : (float)(BAR + SH);
            if (px + 20 > sx2 && px < sx2 + 26 && py + 16 > top && py < bot) {
                py = (float)(BAR + 80); vy = 0; fly_x = 0; audio_sfx(SFX_BUMP);
                for (i = 0; i < NOBST; i++) obst[i].x = 180.0f + i * 110.0f;
                return;
            }
        }
    }
    if (fly_x > obst[NOBST - 1].x + 160) leg_done();
}

void quest_step(int kl, int kr, int ku, int kd, int ka)
{
    float sp = 1.7f, nx = px, ny = py;
    int i, moved = 0;
    if (done) {
        win_t += 1.0f / 60;
        if (ka && win_t > 1.0f) {
            if (alone) { int m = mode; quest_new(); alone = 1; leg_start(m, -1); }
            else quest_new();
        }
        return;
    }
    if (mode == M_SIDE) { side_step(kl, kr, ka); return; }
    if (mode == M_DRILL) { drill_step(kl, kr, ku, kd); return; }
    if (mode == M_FLY) { fly_step(ka); return; }
    if (flash > 0) flash--;

    if (kl) { nx -= sp; face = 2; moved = 1; }
    else if (kr) { nx += sp; face = 3; moved = 1; }
    if (ku) { ny -= sp; face = 1; moved = 1; }
    else if (kd) { ny += sp; face = 0; moved = 1; }
    if (moved) walk_t += 0.18f;

    if (!blocked(nx, py)) px = nx;
    if (!blocked(px, ny)) py = ny;

    /* off the edge: the next screen along */
    /* walking off one side arrives at the other side of the screen next door; at the edge
       of the world he simply stops.  (The clamp has to come second, or he is pushed back
       inside before he is ever far enough out to count as leaving.) */
    if (px < 0) { if (sx_ > 0) { sx_--; px = (float)(SW - 18); } else px = 0; }
    else if (px > SW - 16) { if (sx_ < WX - 1) { sx_++; px = 2; } else px = (float)(SW - 16); }
    if (py < BAR) { if (sy_ > 0) { sy_--; py = (float)(BAR + SH - 18); } else py = (float)BAR; }
    else if (py > BAR + SH - 16) { if (sy_ < WY - 1) { sy_++; py = (float)(BAR + 2); } else py = (float)(BAR + SH - 16); }

    /* a snowball, one at a time */
    if (ka && !ball.live) {
        ball.live = 1;
        audio_sfx(SFX_SHOOT);
        ball.x = px + 5; ball.y = py + 5;
        ball.dx = face == 2 ? -3.4f : face == 3 ? 3.4f : 0;
        ball.dy = face == 1 ? -3.4f : face == 0 ? 3.4f : 0;
    }
    if (ball.live) {
        ball.x += ball.dx; ball.y += ball.dy;
        if (ball.x < 0 || ball.x > SW - 6 || ball.y < BAR || ball.y > BAR + SH - 6 ||
            solid_at(sx_, sy_, ball.x + 3, ball.y + 3)) { if (ball.live) add_puff(ball.x - 4, ball.y - 4); ball.live = 0; }
    }
    for (i = 0; i < NPUFF; i++) if (puff[i].t > 0) puff[i].t -= 1.0f / 18;
    {   /* a present in the snow: walk over it */
        Gift *g = &gift[sy_][sx_];
        if (g->live && px + 14 > g->x && px + 2 < g->x + 14 && py + 15 > g->y && py + 4 < g->y + 14) {
            g->live = 0;
            if (got < 3) got++;
            audio_sfx(SFX_COIN);
        }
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
            add_puff(s->x + 2, s->y + 2);
            audio_sfx(SFX_STOMP);
            if (s->has_gift) { gift[sy_][sx_].x = s->x; gift[sy_][sx_].y = s->y + 2; gift[sy_][sx_].live = 1; }
        }
        if (!flash && px + 13 > s->x && px + 3 < s->x + 16 && py + 15 > s->y && py + 6 < s->y + 16) {
            flash = 60;
            audio_sfx(SFX_BUMP);
            px += face == 2 ? 14.0f : face == 3 ? -14.0f : 0;
            py += face == 1 ? 14.0f : face == 0 ? -14.0f : 0;
            if (--hearts <= 0) { hearts = 3; sx_ = sy_ = 1; px = (float)(7 * TS); py = (float)(BAR + 8 * TS); flash = 90; }
        }
    }

    /* home with all three */
    if (got >= 3 && sx_ == 1 && sy_ == 1) {
        float hx = (float)(7 * TS), hy = (float)(BAR + 6 * TS);
        if (px + 16 > hx - 8 && px < hx + 40 && py + 16 > hy - 8 && py < hy + 40) { done = 1; win_t = 0; audio_sfx(SFX_JINGLE); }
    }
}

/* ---- the picture ---- */
extern unsigned char rom_font8[256 * 8];
static unsigned long fno_;
static void text_(int x, int y, const char *s, int c)
{
    int i, r, b;
    for (i = 0; s[i]; i++)
        for (r = 0; r < 8; r++) {
            unsigned char bits = rom_font8[(unsigned char)s[i] * 8 + r];
            for (b = 0; b < 8; b++) if (bits & (0x80 >> b)) fill(x + i * 8 + b, y + r, 1, 1, c);
        }
}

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

static const int dig_col[5] = { WHT, SKY, GRN, ORG, PUR };
static void side_draw(void)
{
    int c, r;
    fill(0, BAR, SW, SH, NIGHT);
    for (r = 0; r < 8; r++)
        for (c = -1; c < QW + 1; c++) {
            int wx2 = (scroll / 24) + c, ox = c * 24 - (scroll % 24), oy = BAR + r * 24;
            if (!side_solid((float)(ox + 12 - scroll + scroll), (float)(oy + 12))) {
                if (!(wx2 >= 0 && ((r == 7 && ((wx2 / 7) & 3) != 2) ||
                      (r == 4 && ((wx2 / 5) & 3) == 1) || (r == 2 && ((wx2 / 9) & 3) == 2)))) continue;
            }
            fill(ox, oy, 24, 24, SKY);
            fill(ox, oy, 24, 3, CYN);
            fill(ox, oy + 21, 24, 3, BLU);
            fill(ox + 11, oy + 3, 2, 18, BLU);
        }
    for (c = 0; c < 10; c++) {                       /* icicles, for the look of the place */
        int ox = (c * 73 - (scroll / 2) % 730 + 730) % 730 - 20;
        if (ox < SW) { fill(ox, BAR, 4, 10 + (c % 3) * 6, CYN); fill(ox + 1, BAR, 2, 4, WHT); }
    }
    draw_santa((int)px, (int)py, 3, ((int)(px / 7)) & 1);
    fill(0, BAR + SH - 3, (int)((long)scroll * SW / (95 * 24)), 3, YEL);
}
static void drill_draw(void)
{
    int i, j;
    fill(0, BAR, SW, SH, NIGHT);
    for (j = 0; j < DH; j++)
        for (i = 0; i < DW; i++) {
            int oy = BAR + j * 24 - ((int)py - BAR) + 60;
            if (oy < BAR - 24 || oy > BAR + SH) continue;
            if (!dig[j][i]) continue;
            fill(i * 24, oy, 24, 24, dig_col[dig[j][i]]);
            fill(i * 24, oy, 24, 2, WHT);
            fill(i * 24, oy + 22, 24, 2, NIGHT);
            fill(i * 24 + 22, oy, 2, 24, NIGHT);
        }
    draw_santa((int)px, BAR + 60, 0, 0);
    fill(0, BAR, 3, (int)((long)((int)py - BAR) * SH / (DH * 24)), YEL);
}
static void fly_draw(void)
{
    int i;
    fill(0, BAR, SW, SH, SKY);
    for (i = 0; i < 40; i++) {                        /* snow going past */
        int sx2 = (int)(i * 37 - fly_x * 1.4f) % SW; if (sx2 < 0) sx2 += SW;
        fill(sx2, BAR + (i * 29) % SH, 2, 2, WHT);
    }
    for (i = 0; i < NOBST; i++) {
        int sx2 = (int)(obst[i].x - fly_x);
        if (sx2 < -30 || sx2 > SW) continue;
        if (obst[i].kind) { fill(sx2, BAR, 26, (int)obst[i].h, DRED); fill(sx2, BAR + (int)obst[i].h - 8, 26, 8, BRN); }
        else { fill(sx2, BAR + SH - (int)obst[i].h, 26, (int)obst[i].h, DRED); fill(sx2, BAR + SH - (int)obst[i].h, 26, 8, WHT); }
        fill(sx2, BAR, 2, obst[i].kind ? (int)obst[i].h : 0, K);
    }
    draw_sleigh((int)px - 8, (int)py);
    draw_santa((int)px, (int)py - 10, 3, 0);
    fill(0, BAR + SH - 3, (int)((long)fly_x * SW / (obst[NOBST - 1].x + 160)), 3, YEL);
}

void quest_draw(unsigned char *fb, int base)
{
    int x, y, i;
    FB = fb; BASE = base; fno_++;
    if (mode != M_OVER && !done) {
        if (mode == M_SIDE) side_draw();
        else if (mode == M_DRILL) drill_draw();
        else fly_draw();
        fill(0, 0, SW, BAR, NIGHT);
        text_(6, 4, mode == M_SIDE ? "THE ICE CAVE" : mode == M_DRILL ? "DIG DOWN" : "FLY THE SLEIGH", CYN);
        return;
    }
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
            else if (t == T_HOLE) {
                fill(ox - 4, oy, TS + 8, TS, CYN);
                fill(ox, oy + 2, TS, TS - 4, NIGHT);
                fill(ox + 2, oy + 4, TS - 4, 3, K);
            } else if (t == T_RAMP) {
                fill(ox - 6, oy + 10, TS + 12, 6, BRN);
                fill(ox - 2, oy + 5, TS + 4, 5, LGR);
                fill(ox + 2, oy, TS - 4, 5, WHT);
            }
        }
    if (sx_ == 1 && sy_ == 1) draw_sleigh(7 * TS, BAR + 6 * TS);
    for (i = 0; i < NSM; i++) {
        Snowman *s = &sm[sy_][sx_][i];
        if (s->alive) draw_snowman((int)s->x, (int)s->y, s->has_gift);
    }
    {   /* a present lying where its snowman burst */
        Gift *g = &gift[sy_][sx_];
        if (g->live) {
            int gx2 = (int)g->x, gy2 = (int)g->y, tw = ((int)(win_t * 0) + (fno_ / 10)) & 1;
            fill(gx2, gy2 + 2, 14, 11, PUR);
            fill(gx2 + 5, gy2 + 2, 4, 11, YEL);
            fill(gx2, gy2 + 6, 14, 3, YEL);
            fill(gx2 + 3, gy2 - 2, 8, 4, YEL);
            if (tw) { fill(gx2 - 3, gy2 + 4, 2, 2, WHT); fill(gx2 + 15, gy2 + 8, 2, 2, WHT); }
        }
    }
    for (i = 0; i < NPUFF; i++)
        if (puff[i].t > 0) {
            int r = (int)((1.0f - puff[i].t) * 12) + 2;
            fill((int)puff[i].x + 6 - r / 2, (int)puff[i].y + 6 - r / 2, r, r, puff[i].t > 0.5f ? WHT : LGR);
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
    {   /* where you are in the world, and where the sleigh is, so nobody gets lost */
        int mx = SW / 2 - 17, my = 3, gx2, gy2;
        for (gy2 = 0; gy2 < WY; gy2++)
            for (gx2 = 0; gx2 < WX; gx2++) {
                int bx = mx + gx2 * 12, by = my + gy2 * 4;
                fill(bx, by, 10, 3, gx2 == 1 && gy2 == 1 ? RED : LGR);
                if (gx2 == sx_ && gy2 == sy_) fill(bx + 2, by - 2, 6, 2, YEL);
            }
    }
    if (done) {
        int b = ((int)(win_t * 3)) & 1;
        fill(20, 70, 216, 72, NIGHT);
        fill(20, 70, 216, 2, YEL);
        fill(20, 140, 216, 2, YEL);
        fill(20, 70, 2, 72, YEL);
        fill(234, 70, 2, 72, YEL);
        text_(60, 84, "MERRY", YEL);
        text_(128, 84, "CHRISTMAS", YEL);
        text_(92, 104, "WELL DONE!", WHT);
        if (b) text_(60, 124, "PRESS Z TO PLAY AGAIN", CYN);
        draw_sleigh(40 + (int)(win_t * 26) % 200, 150);
    }
}

int quest_won(void) { return done; }
float quest_win_t(void) { return win_t; }
int quest_got(void) { return got; }
