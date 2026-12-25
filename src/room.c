/* The living room: fire, window snow, tree lights, TV, lighting, hotspots. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

float room_brightness = 0.0f;

static const Asset *room, *logs;
static Rect r_fire, r_win, r_tv, r_screen;

/* ------------------------------------------------------------ fire ---- */
static unsigned char *heat;
static int fw, fh, seed_row;
static float *fire_prof;
static unsigned long fire_rng = 0x6d2b79f5UL;

/* Private 32-bit PRNG: avoid a libc rand() call for each heat cell. */
static unsigned long fire_random(void)
{
    fire_rng ^= (fire_rng << 13) & 0xffffffffUL;
    fire_rng ^= fire_rng >> 17;
    fire_rng ^= (fire_rng << 5) & 0xffffffffUL;
    return fire_rng;
}
static float stoke = 0, fire_level = 0.6f;
typedef struct { float x, y, vx, vy, life; } Spark;
#define NSPARK 24
static Spark sparks[NSPARK];

static int rnd(int n) { return rand() % n; }
static float frnd(void) { return (float)rand() / RAND_MAX; }

#define FIRE_TAB 16384
static unsigned char *fire_tab;
static void fire_init(void)
{
    int x;
    fw = r_fire.w; fh = r_fire.h;
    fire_prof = malloc(fw * sizeof *fire_prof);
    if (fire_prof) for (x = 0; x < fw; x++) {
        float prof = sinf((float)x / (fw - 1) * 3.14159f);
        fire_prof[x] = prof > 0 ? powf(prof, 0.7f) : 0;
    }
    heat = calloc(fw * (fh + 2), 1);
    /* What each cell of a row does, drawn once: bits 0-1 which of the three cells below it takes, bit 2 it cools,
       bit 3 it cools once more in a fire left alone.  A row reads a stretch of this from a place picked at random,
       which costs a third of working the same odds out afresh for every cell. */
    fire_tab = malloc(FIRE_TAB + fw);
    if (fire_tab) for (x = 0; x < FIRE_TAB + fw; x++) {
        unsigned long r = fire_random();
        fire_tab[x] = (unsigned char)((r % 3) | ((((r >> 4) % 9) < 4) << 2) | ((((r >> 8) & 15) == 0) << 3));
    }
    seed_row = (logs->y - r_fire.y) + logs->h / 3;
    if (seed_row > fh - 1) seed_row = fh - 1;
    if (seed_row < 8) seed_row = fh - 1;
}

static void fire_step(void)
{
    int x, y;
    float inten = 0.74f + stoke * 0.6f;        /* a good blaze, and more again once it is stoked */
    long sum = 0;
    unsigned char *seed = heat + seed_row * fw;
    int calm = stoke < 0.2f ? 8 : 0;
    for (x = 0; x < fw; x++) {
        float prof = fire_prof ? fire_prof[x] : sinf((float)x / (fw - 1) * 3.14159f);
        int v = 0;
        if (!fire_prof) prof = prof > 0 ? powf(prof, 0.7f) : 0;
        if (frnd() < 0.8f * prof * inten + 0.08f) v = 25 + rnd(7);
        else v = seed[x] > 5 ? seed[x] - 5 : 0;
        if (v > 31) v = 31;
        seed[x] = (unsigned char)v;
        sum += v;
    }
    for (y = seed_row - 1; y >= 0; y--) {
        unsigned char *row = heat + y * fw;
        unsigned char *below = heat + (y + 1) * fw;
        if (fire_tab && fw > 2) {
            const unsigned char *e = fire_tab + (fire_random() & (FIRE_TAB - 1));
            int k, v;
#define CELL(sx) v = below[sx] - ((k >> 2) & 1) - ((k & calm) != 0); row[x] = (unsigned char)(v < 0 ? 0 : v)
            x = 0; k = e[0]; CELL((k & 3) ? (k & 3) - 1 : 0);
            for (x = 1; x < fw - 1; x++) { k = e[x]; CELL(x + (k & 3) - 1); }
            k = e[x]; CELL((k & 3) == 2 ? x : x + (k & 3) - 1);
#undef CELL
        } else for (x = 0; x < fw; x++) {
            unsigned long r = fire_random();
            int sx = x + (int)(r % 3) - 1;
            int v;
            if (sx < 0) sx = 0;
            if (sx >= fw) sx = fw - 1;
            v = below[sx] - (((r >> 4) % 9) < 4) - (stoke < 0.2f && ((r >> 8) & 15) == 0);
            row[x] = (unsigned char)(v < 0 ? 0 : v);
        }
    }
    {
        float lvl = (float)sum / (fw * 31.0f);
        /* the room's firelight follows the flames closely, so the walls flicker with them */
        fire_level = fire_level * 0.55f + lvl * 0.45f * 1.75f;
        if (fire_level > 1) fire_level = 1;
    }
}

static void fire_draw(void)
{
    int x, y, i;
    const Rect *c = gfx_clip_rect();
    int x0 = c->x - r_fire.x, x1 = c->x + c->w - r_fire.x, y0 = c->y - r_fire.y, y1 = c->y + c->h - r_fire.y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > fw) x1 = fw;
    if (y1 > seed_row) y1 = seed_row;
    for (y = y0; y < y1; y++) {
        const unsigned char *row = heat + y * fw;
        unsigned char *d = back + (r_fire.y + y) * SCR_W + r_fire.x;
        for (x = x0; x < x1; x++) {
            int v = row[x];
            if (v >= 5) d[x] = (unsigned char)(PAL_FIRE0 + v);
        }
    }
    gfx_blit(logs, logs->x, logs->y);
    for (i = 0; i < NSPARK; i++) {
        if (sparks[i].life <= 0) continue;
        gfx_pixel((int)sparks[i].x, (int)sparks[i].y, sparks[i].life > 0.5f ? PAL_FIRE0 + 31 : PAL_FIRE0 + 24);
    }
}

static void sparks_update(double dt)
{
    int i;
    for (i = 0; i < NSPARK; i++) {
        Spark *s = &sparks[i];
        if (s->life > 0) {
            s->x += s->vx * dt; s->y += s->vy * dt; s->vy += 20 * dt; s->life -= dt;
            if (!rect_hit(&r_fire, (int)s->x, (int)s->y)) s->life = 0;
        } else if (frnd() < (0.01f + stoke * 0.15f) * (float)dt * 40) {
            s->x = r_fire.x + fw * (0.3f + 0.4f * frnd());
            s->y = r_fire.y + seed_row - 4;
            s->vx = (frnd() - 0.5f) * 20; s->vy = -40 - 50 * frnd(); s->life = 0.6f + frnd();
        }
    }
}

/* ------------------------------------------------------------ snow ---- */
static float win_ang = 0;          /* 0 = window shut, 1 = sashes swung fully open */
static int win_visible(int x, int y);
typedef struct { float x, y, vy, ph; unsigned char size, col; } Flake;
#define MAXFLAKE 420
static Flake flakes[MAXFLAKE];
static int nflakes = 160, snow_mode = 1;
static unsigned char *win_mask;
static const int snow_counts[3] = {70, 170, 400};

static void snow_reset(Flake *f, int top)
{
    f->x = r_win.x + frnd() * r_win.w;
    f->y = top ? r_win.y - frnd() * 20 : r_win.y + frnd() * r_win.h;
    f->size = frnd() < 0.3f ? 2 : 1;
    f->vy = (f->size == 2 ? 28 : 14) + frnd() * 16;
    f->ph = frnd() * 6.28f;
    f->col = frnd() < 0.5f ? PAL_SNOW : PAL_SNOW2;
}

static void snow_init(void)
{
    int x, y, i;
    win_mask = calloc(r_win.w * r_win.h, 1);
    for (y = 0; y < r_win.h; y++)
        for (x = 0; x < r_win.w; x++) {
            int c = room->pix[(r_win.y + y) * SCR_W + r_win.x + x];
            int r = dat_palette[c * 3], g = dat_palette[c * 3 + 1], b = dat_palette[c * 3 + 2];
            win_mask[y * r_win.w + x] = (b > r + 12 && b >= g) || (r > 150 && g > 165 && b > 200 && b >= r);
        }
    for (i = 0; i < MAXFLAKE; i++) snow_reset(&flakes[i], 0);
}

static void snow_update(double t, double dt)
{
    int i;
    float wind = 6 * sinf((float)t * 0.3f) + (snow_mode == 2 ? 25 : 0) + win_ang * 55;
    for (i = 0; i < nflakes; i++) {
        Flake *f = &flakes[i];
        f->y += f->vy * dt * (snow_mode == 2 ? 1.8f : 1.0f);
        f->x += (wind + 8 * sinf(f->ph + (float)t * 1.3f)) * dt * (f->size == 2 ? 1.0f : 0.6f);
        if (f->y > r_win.y + r_win.h || f->x < r_win.x - 4 || f->x > r_win.x + r_win.w + 4) snow_reset(f, 1);
    }
}

static void snow_draw(void)
{
    int i, dx, dy;
    for (i = 0; i < nflakes; i++) {
        const Flake *f = &flakes[i];
        for (dy = 0; dy < f->size; dy++)
            for (dx = 0; dx < f->size; dx++) {
                int x = (int)f->x + dx - r_win.x, y = (int)f->y + dy - r_win.y;
                if (x < 0 || y < 0 || x >= r_win.w || y >= r_win.h) continue;
                if (win_visible(x + r_win.x, y + r_win.y)) gfx_pixel(x + r_win.x, y + r_win.y, f->col);
            }
    }
}

/* ----------------------------------------------------- the room window ---- */
/* The casement sashes swing outwards on their outer hinges, letting a gust of
   snow into the room; a snowman stands outside (baked into the room picture and
   into w_outside) and now and then Santa's sleigh crosses the sky. */
static const Asset *w_out, *w_msk, *sleigh[8];
static int nsleigh;
static Rect r_open, r_sashl, r_sashr;
static float win_target = 0, win_hold = 0;
static float sl_x = -999, sl_y;
static double next_sleigh = 14;

#define NGUST 420
typedef struct { float x, y, vx, vy, life, age; unsigned char col; } Gust;
static Gust gust[NGUST];
static float gust_acc;
static Rect gust_box = {0, 0, 0, 0};

static int win_visible(int x, int y)
{
    if (win_ang > 0 && rect_hit(&r_open, x, y))
        return w_msk->pix[(y - r_open.y) * w_msk->w + (x - r_open.x)] != 0;
    if (!rect_hit(&r_win, x, y)) return 0;
    return win_mask[(y - r_win.y) * r_win.w + (x - r_win.x)];
}

static void window_init(void)
{
    char nm[24];
    w_out = dat_get("w_outside");
    w_msk = dat_get("w_mask");
    r_open = dat_hot("w_open"); r_sashl = dat_hot("w_sashl"); r_sashr = dat_hot("w_sashr");
    for (nsleigh = 0; nsleigh < 8; nsleigh++) {
        sprintf(nm, "s_sleigh%d", nsleigh);
        if (!(sleigh[nsleigh] = dat_find(nm))) break;
    }
}

void window_click(void)
{
    if (win_target > 0) { win_target = 0; audio_sfx(SFX_CLICK); return; }
    win_target = 1; win_hold = 7;
    audio_sfx(SFX_WHOOSH);
}

int room_window_open(void) { return win_ang > 0.15f; }
/* a visitor is in the room (props.c): the window stays open until it has gone back out */
void room_window_keep(void) { if (win_target > 0) { if (win_hold < 1) win_hold = 1; } else if (win_ang > 0) { win_target = 1; win_hold = 1; } }
void window_santa(void) { if (sl_x < -900 && nsleigh) next_sleigh = 0; }

static void window_update(double t, double dt)
{
    int i;
    float old = win_ang;
    /* sashes: eased swing */
    if (win_target > 0 && win_ang >= 1 && (win_hold -= (float)dt) <= 0) { win_target = 0; audio_sfx(SFX_CLICK); }
    if (win_ang < win_target) { win_ang += (float)dt * 1.4f; if (win_ang > 1) win_ang = 1; }
    if (win_ang > win_target) { win_ang -= (float)dt * 1.1f; if (win_ang < 0) win_ang = 0; }
    if (win_ang != old || win_ang > 0) dirty_addr(&r_open);
    if (old > 0 && win_ang == 0) dirty_addr(&r_win);

    /* snow blustering in through the open window */
    if (win_ang > 0.3f) {
        gust_acc += (float)dt * 230 * win_ang * (0.6f + 0.4f * sinf((float)t * 3.1f));
        for (i = 0; i < NGUST && gust_acc >= 1; i++)
            if (gust[i].life <= 0) {
                Gust *g = &gust[i];
                float cx = r_open.x + r_open.w * 0.5f;
                g->x = r_open.x + 10 + frnd() * (r_open.w - 20);
                g->y = r_open.y + 10 + frnd() * (r_open.h - 20);
                g->vx = 50 + frnd() * 150 + (g->x - cx) * 1.2f;
                g->vy = -25 + frnd() * 70;
                g->life = 1.2f + frnd() * 1.6f; g->age = 0;
                g->col = frnd() < 0.6f ? PAL_WHITE : PAL_SNOW;
                gust_acc -= 1;
            }
        if (gust_acc > 4) gust_acc = 4;
    }
    {
        int bx0 = 9999, by0 = 9999, bx1 = -1, by1 = -1;
        for (i = 0; i < NGUST; i++) {
            Gust *g = &gust[i];
            if (g->life <= 0) continue;
            g->age += (float)dt; g->life -= (float)dt;
            g->vy += 30 * (float)dt; g->vx *= 1 - 0.4f * (float)dt;
            g->x += g->vx * (float)dt + 12 * sinf(g->age * 5 + i) * (float)dt;
            g->y += g->vy * (float)dt;
            if (g->x < 0 || g->x > SCR_W - 3 || g->y < 0 || g->y > SCR_H - 3) { g->life = 0; continue; }
            if ((int)g->x < bx0) bx0 = (int)g->x;
            if ((int)g->y < by0) by0 = (int)g->y;
            if ((int)g->x + 3 > bx1) bx1 = (int)g->x + 3;
            if ((int)g->y + 3 > by1) by1 = (int)g->y + 3;
        }
        if (gust_box.w) dirty_addr(&gust_box);
        if (bx1 >= 0) { gust_box.x = bx0; gust_box.y = by0; gust_box.w = bx1 - bx0; gust_box.h = by1 - by0; dirty_addr(&gust_box); }
        else gust_box.w = 0;
    }

    /* Santa's fly-by */
    if (nsleigh && sl_x < -900 && t >= next_sleigh) { sl_x = (float)(r_win.x - sleigh[0]->w); sl_y = (float)(r_win.y + 26); }
    if (sl_x > -900) {
        sl_x += (float)dt * 30;
        sl_y = r_win.y + 26 - 8 * sinf((sl_x - r_win.x) / r_win.w * 3.14159f);
        if (sl_x > r_win.x + r_win.w) { sl_x = -999; next_sleigh = t + 40 + frnd() * 40; }
    }
}

static void blit_visible(const Asset *a, int x0, int y0)
{
    int x, y;
    for (y = 0; y < a->h; y++)
        for (x = 0; x < a->w; x++) {
            int c = a->pix[y * a->w + x];
            if (c && win_visible(x0 + x, y0 + y)) gfx_pixel(x0 + x, y0 + y, c);
        }
}

/* one sash, swung out on its hinge and seen at an angle */
static unsigned char *win_cache = NULL;      /* open window: outside view + sashes, r_open sized, 0 = room shows */
static void draw_sash(const Rect *s, int hinge_left)
{
    float ang = win_ang * 1.35f;                     /* up to ~77 degrees */
    int w = s->w, h = s->h, wv = (int)(w * cosf(ang) + 0.5f), dx, dy;
    float sn = sinf(ang);
    if (wv < 1) return;
    for (dx = 0; dx < wv; dx++) {
        float k = 1 - 0.16f * sn * dx / wv;         /* the free edge is further away */
        int hv = (int)(h * k), top = s->y + (h - hv) / 2;
        int sx = hinge_left ? dx * w / wv : w - 1 - dx * w / wv;
        int x = hinge_left ? s->x + dx : s->x + w - 1 - dx;
        for (dy = 0; dy < hv; dy++) {
            int sy = dy * h / hv, y = top + dy;
            if (y < r_open.y || y >= r_open.y + r_open.h || x < r_open.x || x >= r_open.x + r_open.w) continue;
            if (!w_msk->pix[(y - r_open.y) * w_msk->w + (x - r_open.x)]) continue;
            {   /* Only the sash's woodwork swings.  Its glass is clear: the outside view and the snow behind it
                   stay where they are and are not squeezed along with the frame. */
                int c = room->pix[(s->y + sy) * SCR_W + s->x + sx];
                const unsigned char *pp = dat_palette + c * 3;
                if (pp[0] > pp[2] + 18) win_cache[(y - r_open.y) * r_open.w + (x - r_open.x)] = (unsigned char)c;
            }
        }
    }
}

static void window_draw(const Rect *clip)
{
    if (win_ang > 0 && rect_overlap(clip, &r_open)) {
        /* The outside view with the swung sashes is kept in a buffer and only rebuilt while they move. */
        static float cache_ang = -1;
        int x, y, x0 = clip->x - r_open.x, x1 = clip->x + clip->w - r_open.x, y0 = clip->y - r_open.y, y1 = clip->y + clip->h - r_open.y;
        if (!win_cache) win_cache = malloc(r_open.w * r_open.h);
        if (win_cache && cache_ang != win_ang) {
            cache_ang = win_ang;
            for (y = 0; y < r_open.h; y++)
                for (x = 0; x < r_open.w; x++)
                    win_cache[y * r_open.w + x] = w_msk->pix[y * w_msk->w + x] ? w_out->pix[y * w_out->w + x] : 0;
            draw_sash(&r_sashl, 1); draw_sash(&r_sashr, 0);
        }
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > r_open.w) x1 = r_open.w;
        if (y1 > r_open.h) y1 = r_open.h;
        if (win_cache)
            for (y = y0; y < y1; y++) {
                const unsigned char *s = win_cache + y * r_open.w;
                unsigned char *d = back + (r_open.y + y) * SCR_W + r_open.x;
                for (x = x0; x < x1; x++) if (s[x]) d[x] = s[x];
            }
    }
    if (sl_x > -900) blit_visible(sleigh[((int)(now_seconds() * 8)) % nsleigh], (int)sl_x, (int)sl_y);
    snow_draw();
}

static void gust_draw(void)
{
    int i;
    for (i = 0; i < NGUST; i++) {
        const Gust *g = &gust[i];
        if (g->life <= 0) continue;
        gfx_pixel((int)g->x, (int)g->y, g->col);
        if (g->age > 0.25f && g->life > 0.3f) {     /* nearer flakes look bigger */
            gfx_pixel((int)g->x + 1, (int)g->y, g->col);
            gfx_pixel((int)g->x, (int)g->y + 1, g->col);
            gfx_pixel((int)g->x + 1, (int)g->y + 1, g->col);
        }
    }
}

/* ------------------------------------------------------- tree lights ---- */
enum { LM_CHASE, LM_TWINKLE, LM_STEADY, LM_FADE, LM_OFF, LM_COUNT };
static int light_mode = LM_CHASE;
static float bulb[4], bulb_target[4], star_burst = 0;
static int star_hold = 0;
static void glow_init(void);
static const unsigned char bulb_rgb[6][3] = {{255,50,40},{60,230,70},{60,110,255},{255,200,40},{255,70,200},{255,140,30}};

static void lights_update(double t, double dt)
{
    int g;
    for (g = 0; g < 4; g++) {
        float v = 1;
        switch (light_mode) {
        case LM_CHASE: v = ((int)(t * 3.0) % 4 == g) ? 1.0f : 0.28f; break;
        case LM_TWINKLE:
            if (frnd() < dt * 3) bulb_target[g] = 0.2f + 0.8f * frnd();
            v = bulb_target[g]; break;
        case LM_STEADY: v = 1; break;
        case LM_FADE: v = 0.55f + 0.45f * sinf((float)t * 1.6f + g * 1.5708f); break;
        case LM_OFF: v = 0.06f; break;
        }
        if (star_burst > 0) v = ((int)(t * 16) + g) & 1 ? 1.0f : 0.3f;
        bulb[g] += (v - bulb[g]) * (float)(dt * 12 > 1 ? 1 : dt * 12);
    }
    if (star_hold) star_burst = 0.5f;
    else if (star_burst > 0) star_burst -= dt;
}

/* ------------------------------------------------------------- TV ---- */
#define NMOV 16         /* the movie channels: rough pixel cartoons drawn in code (tvmov.c) */
enum { CH_ART, CH_BARS, CH_PLASMA, CH_GAME, CH_MOV0, CH_OFF = CH_MOV0 + NMOV, CH_COUNT };
#define IS_MOV(c) ((c) >= CH_MOV0 && (c) < CH_OFF)
void tvmov_palette(int m, unsigned char *pal, float *level, float *col);
void tvmov_render(int m, double t, unsigned char *buf, int w, int h);
#define CH_RAM CH_COUNT
static int ram_channel=-1;
static double ram_tv_start;
static int channel = CH_ART, next_channel = -1, nes_on = 0;
/* What is on: our own plain descriptions, never the real titles -- the pictures are only
   affectionate doodles in the manner of those films, and nothing on screen names them. */
static const char *const ch_names[CH_COUNT] = {
    "A painted snowy scene", "Colour bars", "Test pattern: plasma", "The game console",
    "It's a Wonderful Life", "Home Alone", "Scooby-Doo", "Titanic", "Gumby", "Short Circuit",
    "Star Wars", "The Goonies", "The Snowman", "A nature documentary", "The shopping channel",
    "The Yule Log", "The advert break", "Die Hard", "The Price Is Right", "The games channel",
    "Nothing on"};
static const char *tv_channel_name(int ch){return ch==CH_RAM?import_title(ram_channel):ch_names[ch];}
static int shelf_baked;
void room_refresh_tapes(void){shelf_baked=0;dirty_all();}
static Rect r_cap;
static int cap_on = 0, cap_ch = -1;
static int pc_out = 0;              /* the PC has been unwrapped */
static int cart_out = 0;            /* SANTA BRO is out of its present and lying by the console */
static float pc_pop = 0;            /* seconds left of its hop out of the box */
static float pc_box_t = 0;          /* seconds until the cat goes to investigate the empty box */
int room_boxes_out(void) { return pc_out; }
static float static_t = 0;
static unsigned char *tv_mask;
static unsigned char tvpal[48];
static float tv_level = 0.6f, tv_col[3] = {90, 120, 220};
static float game_x = 0, santa_y = 0, santa_vy = 0;
static const char *scroll_msg = "     MERRY CHRISTMAS 2026  *  HAPPY HOLIDAYS FROM DANDY RADIO CORP  *  "
                                "GREETINGS TO EVERYONE STILL RUNNING DOS  *  PEACE ON EARTH  *  ";

/* The TV stands at a slight angle, so its glass is not a rectangle: four corners, each edge bowed
   outward a little, corners rounded (from the converter, measured on the painting).  Every glass
   pixel gets the point of the flat picture it shows, so whatever is on the TV sits in the glass
   the way the painted picture does. */
static unsigned char *tv_buf, *tv_mu, *tv_mv;      /* the flat picture; per screen pixel, its picture x and y */
/* What the data file said the glass was, kept so we can tell if it ever stops saying it.
   A page fault on 13 Dec came down to this rectangle's height reading about 17.9 million
   while its width was still right, which let a draw run off the end of a 120x109 picture.
   Nothing here ever writes it after room_init, so if it changes, something else has, and
   the demo should say which rather than fault on a child's Christmas morning. */
static Rect r_screen0;
static int tv_stale = 1;
static void tv_fwd(const float *q, float u, float v, float *x, float *y)
{
    float e = 4 * v * (1 - v), f = 4 * u * (1 - u);
    *x = (q[0] * (1 - u) + q[2] * u) * (1 - v) + (q[6] * (1 - u) + q[4] * u) * v - q[10] * e * (1 - u) + q[11] * e * u;
    *y = (q[1] * (1 - u) + q[3] * u) * (1 - v) + (q[7] * (1 - u) + q[5] * u) * v - q[8] * f * (1 - v) + q[9] * f * v;
}
static void tv_init(void)
{
    const Asset *tq = dat_find("tv_quad");
    int W = r_screen.w, H = r_screen.h, x, y, i;
    float q[13] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8};
    tv_mask = calloc(W * H, 1); tv_buf = calloc(W * H, 1); tv_mu = calloc(W * H, 1); tv_mv = calloc(W * H, 1);
    q[2] = q[4] = (float)W; q[5] = q[7] = (float)H;                     /* without the quad: the plain rectangle */
    if (tq && tq->pix && tq->w * tq->h >= 26)
        for (i = 0; i < 13; i++) q[i] = (short)(tq->pix[i * 2] | (tq->pix[i * 2 + 1] << 8)) / 16.0f;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            float px = x + 0.5f, py = y + 0.5f, u = px / W, v = py / H, su, sv;
            for (i = 0; i < 6; i++) {                                   /* Newton: which (u,v) lands on this pixel */
                float fx, fy, ax, ay, bx, by, det, ex, ey;
                tv_fwd(q, u, v, &fx, &fy);
                tv_fwd(q, u + 0.01f, v, &ax, &ay);
                tv_fwd(q, u, v + 0.01f, &bx, &by);
                ax = (ax - fx) * 100; ay = (ay - fy) * 100; bx = (bx - fx) * 100; by = (by - fy) * 100;
                det = ax * by - bx * ay;
                if (det > -1e-4f && det < 1e-4f) break;
                ex = px - fx; ey = py - fy;
                u += (ex * by - bx * ey) / det; v += (ax * ey - ay * ex) / det;
                if (fabsf(ex) + fabsf(ey) < 2e-3f) break;       /* there: a last step moves it by less than a rounding */
            }
            su = fabsf(2 * u - 1); sv = fabsf(2 * v - 1);
            if (su > 1 || sv > 1) continue;
            if (q[12] == 8) { float a = su * su, b = sv * sv; a *= a; b *= b; if (a * a + b * b > 1) continue; }
            else if (powf(su, q[12]) + powf(sv, q[12]) > 1) continue;
            i = (int)(u * W); tv_mu[y * W + x] = (unsigned char)(i < 0 ? 0 : i >= W ? W - 1 : i);
            i = (int)(v * H); tv_mv[y * W + x] = (unsigned char)(i < 0 ? 0 : i >= H ? H - 1 : i);
            tv_mask[y * W + x] = 1;
        }
}

static void setp(int i, int r, int g, int b) { tvpal[i * 3] = r; tvpal[i * 3 + 1] = g; tvpal[i * 3 + 2] = b; }

static void tv_palette(double t)
{
    int i;
    int ch = static_t > 0 ? -1 : (channel == CH_GAME && !nes_on ? CH_ART : channel);
    if(ch==CH_RAM){import_tv_palette(ram_channel,tvpal);tv_level=.65f;tv_col[0]=tv_col[1]=tv_col[2]=150;return;}
    if (IS_MOV(ch)) { tvmov_palette(ch - CH_MOV0, tvpal, &tv_level, tv_col); return; }
    switch (ch) {
    case -1:
        for (i = 0; i < 16; i++) setp(i, i * 16, i * 16, i * 17);
        tv_level = 0.55f + 0.2f * frnd(); tv_col[0] = tv_col[1] = tv_col[2] = 200; break;
    case CH_BARS: {
        static const unsigned char bars[16][3] = {{0,0,0},{235,235,235},{235,235,16},{16,235,235},{16,235,16},
            {235,16,235},{235,16,16},{16,16,235},{10,10,60},{255,255,255},{200,30,30},{30,160,60},{255,210,60},
            {40,40,40},{120,120,120},{255,255,255}};
        for (i = 0; i < 16; i++) setp(i, bars[i][0], bars[i][1], bars[i][2]);
        tv_level = 0.9f; tv_col[0] = 200; tv_col[1] = 200; tv_col[2] = 200; break; }
    case CH_PLASMA:
        for (i = 0; i < 15; i++) {
            float a = (float)(i / 15.0 * 6.2832 + t * 1.5);
            setp(i, (int)(128 + 120 * sinf(a)), (int)(128 + 120 * sinf(a + 2.1f)), (int)(128 + 120 * sinf(a + 4.2f)));
        }
        setp(15, 255, 255, 255);
        tv_level = 0.8f;
        tv_col[0] = 128 + 120 * sinf((float)t * 1.5f); tv_col[1] = 128 + 120 * sinf((float)t * 1.5f + 2.1f);
        tv_col[2] = 128 + 120 * sinf((float)t * 1.5f + 4.2f); break;
    case CH_GAME:
        if (!nes_on) { for (i = 0; i < 16; i++) setp(i, i * 16, i * 16, i * 17); tv_level = 0.5f + 0.2f * frnd(); break; }
        games_palette(tvpal);
        tv_level = 0.75f; tv_col[0] = 80; tv_col[1] = 110; tv_col[2] = 220; break;
    case CH_OFF:
        for (i = 0; i < 16; i++) setp(i, 0, 0, 0);
        setp(15, 255, 255, 255);
        tv_level = 0.0f; break;
    default: /* CH_ART - the painted church scene */
        for (i = 0; i < 16; i++) setp(i, i * 10, i * 12, i * 16);
        tv_level = 0.6f + 0.04f * sinf((float)t * 7); tv_col[0] = 90; tv_col[1] = 120; tv_col[2] = 230; break;
    }
}

static const char *santa_spr[10] = {
    "..4444..", ".444444.", "..5555..", "..5055..", "..5555..", ".333333.", "44444444", "44888844", ".44..44.", ".00..00."};

/* The console's own attract picture, a row at a time.  Whatever depends only on the column is
   worked out once a frame: asking two remainders and a division of every pixel took 21 ms. */
static void game_rows(void)
{
    static const unsigned char remap[12] = {0, 1, 13, 3, 5, 10, 7, 9, 11, 14, 3, 8};
    static short hill[SCR_W], star[SCR_W];
    static unsigned char gift[SCR_W];
    int H = r_screen.h, W = r_screen.w, ground = H * 3 / 4, x, y, x0 = W / 4, y0 = ground - 20 - (int)santa_y;
    for (x = 0; x < W; x++) {
        int wx = x + (int)game_x, px = wx % 70;
        hill[x] = (short)(ground - 10 + (int)(6 * sinf(wx * 0.05f) + 4 * sinf(wx * 0.11f + 1)));
        star[x] = (short)(wx / 3 * 7 % 97);
        gift[x] = (unsigned char)(px < 50 || px >= 60 ? 0 : px == 54 ? 8 : 9);      /* a present every 70 px */
    }
    for (y = 0; y < H; y++) {
        unsigned char *d = tv_buf + y * W;
        int s0 = (97 - y * 13 % 97) % 97, sky = PAL_TV0 + remap[y < H / 3 ? 1 : 2];
        if (y >= ground) {
            for (x = 0; x < W; x++) d[x] = (unsigned char)(PAL_TV0 + remap[y == ground ? 3 : (x + y) & 3 ? 6 : 11]);
            continue;
        }
        for (x = 0; x < W; x++)
            d[x] = (unsigned char)(y >= hill[x] ? PAL_TV0 + remap[3] : star[x] == s0 ? PAL_TV0 + remap[10] : sky);
        if (y >= ground - 10)
            for (x = 0; x < W; x++) if (gift[x]) d[x] = (unsigned char)(PAL_TV0 + remap[y == ground - 6 ? 8 : gift[x]]);
    }
    for (y = 0; y < 20; y++)                            /* Santa, over the top of all of it */
        for (x = 0; x < 16 && y0 + y >= 0; x++) {
            char c = santa_spr[y / 2][x / 2];
            if (c != '.') tv_buf[(y0 + y) * W + x0 + x] = (unsigned char)(PAL_TV0 + remap[c - '0']);
        }
}

static void game_update(double dt)
{
    int W = r_screen.w;
    int px;
    game_x += (float)(60 * dt);
    px = (((int)game_x + W / 4 + 16) % 70 + 70) % 70;
    if (santa_y <= 0 && px > 30 && px < 50) santa_vy = 120;
    santa_vy -= (float)(380 * dt);
    santa_y += (float)(santa_vy * dt);
    if (santa_y < 0) { santa_y = 0; santa_vy = 0; }
}

/* snow over the TV's painted scene */
#define NTVSNOW 34
static struct { float x, y, vy, ph; int big; } tvsnow[NTVSNOW];
static void tv_snow_update(double t, double dt)
{
    static int seeded = 0;
    int i;
    for (i = 0; i < NTVSNOW; i++) {
        if (!seeded || tvsnow[i].y >= r_screen.h) {
            tvsnow[i].x = (float)(rand() % r_screen.w);
            tvsnow[i].y = seeded ? -1.0f : (float)(rand() % r_screen.h);
            tvsnow[i].vy = 9 + rand() % 14; tvsnow[i].ph = (rand() % 628) / 100.0f; tvsnow[i].big = (rand() & 3) == 0;
        }
        tvsnow[i].y += tvsnow[i].vy * (float)dt;
        tvsnow[i].x += sinf((float)t * 1.1f + tvsnow[i].ph) * 5 * (float)dt;
    }
    seeded = 1;
}
extern unsigned char rom_font[256 * 16];
static void tv_text(int x, int y, const char *s, int c)      /* ROM font into the flat picture */
{
    int W = r_screen.w, H = r_screen.h, row, col;
    for (; *s; s++, x += 8) {
        const unsigned char *g = rom_font + (unsigned char)*s * 16;
        if (x <= -8 || x >= W) continue;
        for (row = 0; row < 16; row++)
            if (y + row >= 0 && y + row < H)
                for (col = 0; col < 8; col++)
                    if ((g[row] & (0x80 >> col)) && x + col >= 0 && x + col < W) tv_buf[(y + row) * W + x + col] = (unsigned char)c;
    }
}
static void tv_render(double t, int ch)      /* the whole flat picture for this frame */
{
    int x, y, W = r_screen.w, H = r_screen.h;
    static float plasma_x[SCR_W], plasma_y[SCR_H];
    float step_s = sinf(0.049f), step_c = cosf(0.049f);
    int textx = W - (int)(t * 40) % (gfx_text_w(scroll_msg) + W);
    if(ch==CH_RAM){if(ram_tv_start<0)ram_tv_start=t;import_tv_render(ram_channel,t-ram_tv_start,tv_buf,W,H);return;}
    if (IS_MOV(ch)) { tvmov_render(ch - CH_MOV0, t, tv_buf, W, H); return; }
    if (ch == CH_PLASMA) {
        for (x = 0; x < W; x++) plasma_x[x] = sinf(x * 0.07f + (float)t);
        for (y = 0; y < H; y++) plasma_y[y] = sinf(y * 0.09f * 1.3f - (float)t * 1.1f);
    } else if (ch == CH_GAME && nes_on) {
        if (games_has_frame()) games_tv_frame(tv_buf, W, H);
        else { game_rows(); tv_text(6, 4, "PUSH START", PAL_TV0 + 3); }
        return;
    }
    for (y = 0; y < H; y++) {
        float wave_s = 0, wave_c = 0;
        unsigned char *d = tv_buf + y * W;
        if (ch == CH_PLASMA) {
            float phase = y * 0.09f * 0.7f + (float)t * 0.6f;
            wave_s = sinf(phase); wave_c = cosf(phase);
        }
        for (x = 0; x < W; x++) {
            int v = 0;
            float wave = wave_s;
            if (ch == CH_PLASMA) {
                float ns = wave_s * step_c + wave_c * step_s;
                wave_c = wave_c * step_c - wave_s * step_s; wave_s = ns;
            }
            switch (ch) {
            case -1: v = rand() & 15; break;
            case CH_BARS:
                if (y < H * 2 / 3) v = 1 + x * 7 / W;
                else if (y < H * 3 / 4) v = 8;
                else v = (x * 4 / W) & 1 ? 13 : 14;
                break;
            case CH_PLASMA: {
                float sm = plasma_x[x] + plasma_y[y] + wave;
                v = (int)((sm + 3) * 2.5f) % 15;
                break; }
            case CH_GAME:
                v = rand() & 15;
                break;
            case CH_OFF: v = (abs(x - W / 2) < 2 && abs(y - H / 2) < 2 && fmod(t, 1.0) < 0.5) ? 15 : 0; break;
            }
            d[x] = (unsigned char)(PAL_TV0 + v);
        }
    }
    if (ch == CH_PLASMA) {
        tv_text(textx + 1, H / 2 - 7, scroll_msg, PAL_TV0 + 0);
        tv_text(textx, H / 2 - 8, scroll_msg, PAL_TV0 + 15);
    } else if (ch == CH_BARS) {
        tv_text(W / 2 - 36, H * 2 / 3 - 22, "XMAS 2026", PAL_TV0 + 0);
    }
}
static void tv_draw(double t, const Rect *clip)
{
    int x, y, x0, x1, y0, y1, W = r_screen.w, H = r_screen.h, lines;
    int ch = static_t > 0 ? -1 : (channel == CH_GAME && !nes_on ? CH_ART : channel);
    if (ch == CH_ART) {             /* the painted snow scene: snow drifts down over it, inside the glass */
        for (x = 0; x < NTVSNOW; x++) {
            int fx = (int)tvsnow[x].x, fy = (int)tvsnow[x].y;
            if (fx < 0 || fy < 0 || fx >= r_screen.w || fy >= r_screen.h || !tv_mask[fy * r_screen.w + fx]) continue;
            gfx_pixel(r_screen.x + fx, r_screen.y + fy, tvsnow[x].big ? PAL_WHITE : PAL_SNOW2);
            if (tvsnow[x].big && fx + 1 < r_screen.w && tv_mask[fy * r_screen.w + fx + 1]) gfx_pixel(r_screen.x + fx + 1, r_screen.y + fy, PAL_SNOW2);
        }
        return;
    }
    if (tv_stale) {                 /* a television shows thirty pictures a second, and the test card only ever one */
        static int was = -99;
        static double at = -1;
        tv_stale = 0;
        if (ch != was || t < at || (ch != CH_BARS && t - at > 0.030)) { was = ch; at = t; tv_render(t, ch); }
    }
    x0 = clip->x - r_screen.x; if (x0 < 0) x0 = 0;
    y0 = clip->y - r_screen.y; if (y0 < 0) y0 = 0;
    x1 = clip->x + clip->w - r_screen.x; if (x1 > W) x1 = W;
    y1 = clip->y + clip->h - r_screen.y; if (y1 > H) y1 = H;
    lines = ch == CH_PLASMA || ch == -1 || (ch == CH_GAME && !nes_on);      /* scan lines on the soft pictures */
    for (y = y0; y < y1; y++) {
        unsigned char *d = back + (r_screen.y + y) * SCR_W + r_screen.x;
        const unsigned char *m = tv_mask + y * W, *mu = tv_mu + y * W, *mv = tv_mv + y * W;
        for (x = x0; x < x1; x++) {
            int c;
            if (!m[x]) continue;
            c = tv_buf[mv[x] * W + mu[x]];
            if (lines && (y & 1) && c > PAL_TV0 + 1) c--;
            d[x] = (unsigned char)c;
        }
    }
}

/* -------------------------------------------------- sparkles & misc ---- */
typedef struct { int x, y; float t; } Sparkle;
#define NSPARKLE 8
static Sparkle sparkle[NSPARKLE];
static float hint_t = 9.0f;
static double zzz_t = -100;
static int zzz_n = 2;               /* how many z's are drifting up: a couple on her own, a flurry when petted */
static char toast_msg[64];
static Rect r_toast;
static float toast_t = 0;
static Rect r_cat, r_hint;
static int santa_glow = 1, snowman_glow = 1;
static float glow = 1;

static Rect sparkle_rect(const Sparkle *s) { Rect r; r.x = s->x - 12; r.y = s->y - 12; r.w = 25; r.h = 25; return r; }

static void add_sparkle(Rect r)
{
    int i;
    for (i = 0; i < NSPARKLE; i++)
        if (sparkle[i].t <= 0) {
            sparkle[i].x = r.x + r.w / 2; sparkle[i].y = r.y + r.h / 2; sparkle[i].t = 1.2f;
            return;
        }
}

static void sparkles_draw(void)
{
    int i, k;
    for (i = 0; i < NSPARKLE; i++) {
        const Sparkle *s = &sparkle[i];
        int len;
        if (s->t <= 0) continue;
        len = (int)(11 * sinf(s->t / 1.2f * 3.14159f)) + 1;
        for (k = -len; k <= len; k++) {
            int c = abs(k) < len / 2 ? PAL_WHITE : PAL_YELLOW;
            gfx_pixel(s->x + k, s->y, c);
            gfx_pixel(s->x, s->y + k, c);
            if (abs(k) < len / 2) { gfx_pixel(s->x + k / 2, s->y + k / 2, PAL_YELLOW); gfx_pixel(s->x + k / 2, s->y - k / 2, PAL_YELLOW); }
        }
    }
}

static void zzz_draw(double t)
{
    int i;
    float a = (float)(t - zzz_t);
    if (a < 0 || a > 2.6f + zzz_n * 0.45f) return;
    for (i = 0; i < zzz_n; i++) {
        float b = a - i * 0.45f;
        if (b < 0 || b > 2.6f) continue;
        gfx_text_shadow(r_cat.x + r_cat.w - 30 + (int)(b * 10) + (i % 3) * 7, r_cat.y - 4 - (int)(b * 18), (i & 1) ? "Z" : "z", PAL_WHITE);
    }
}

static const char *hint = "Click everything!   C = Dandy PC   D = stereo   T = tapes   Esc = menu";

/* ------------------------------------------------------------- API ---- */
void room_toast(Rect near, const char *msg)
{
    if (toast_t > 0) dirty_addr(&r_toast);
    strncpy(toast_msg, msg, sizeof toast_msg - 1);
    r_toast.w = gfx_text_w(toast_msg) + 12; r_toast.h = 20;
    r_toast.x = near.x + near.w / 2 - r_toast.w / 2;
    r_toast.y = near.y - 24;
    if (r_toast.y < 4) r_toast.y = near.y + near.h + 4;
    if (r_toast.x < 4) r_toast.x = 4;
    if (r_toast.x + r_toast.w > SCR_W - 4) r_toast.x = SCR_W - 4 - r_toast.w;
    toast_t = 2.6f;
    dirty_addr(&r_toast);
}

int room_nes_on(void) { return nes_on; }
int room_over_window(int x, int y) { return rect_hit(&r_win, x, y); }
void room_sparkle(Rect r) { add_sparkle(r); }
void room_star_burst(void) { star_burst = 2.0f; }
void room_star_mode(int on) { star_hold = on; }
void room_pet(void) { zzz_t = now_seconds(); zzz_n = 7; audio_sfx(SFX_PURR); }
void room_zzz(void) { if (now_seconds() - zzz_t > 6) { zzz_t = now_seconds(); zzz_n = 2; } }

void room_init(void)
{
    room = dat_get("room");
    logs = dat_get("logs");
    r_fire = dat_hot("h_fire");
    r_win = dat_hot("h_window");
    r_tv = dat_hot("h_tv");
    r_screen = dat_hot("h_tvscreen");
    r_screen0 = r_screen;
    r_cat = dat_hot("h_cat");
    r_hint.w = gfx_text_w(hint) + 4; r_hint.h = 18; r_hint.x = (SCR_W - r_hint.w) / 2; r_hint.y = SCR_H - 22;
    fire_init();
    snow_init();
    window_init();
    tv_init();
    glow_init();
    nflakes = snow_counts[snow_mode];
    props_init();
}

/* ---- palette light.  The converter gave the pixels around the hearth (an inner and an
   outer ring) and the wall behind the treetop star their own palette entries.  Firelight and
   starlight are made by rewriting just those entries every frame: no pixel is redrawn. ---- */
static unsigned char clamp8(float v);
static int pz_h1[2], pz_h2[2], pz_s[2];      /* first index, count */
static float lit_h1 = 1, lit_h2 = 1, lit_s = 1;

static void glow_init(void)
{
    const Asset *a;
    if ((a = dat_find("pz_h1")) != NULL) { pz_h1[0] = a->x; pz_h1[1] = a->w; }
    if ((a = dat_find("pz_h2")) != NULL) { pz_h2[0] = a->x; pz_h2[1] = a->w; }
    if ((a = dat_find("pz_s")) != NULL) { pz_s[0] = a->x; pz_s[1] = a->w; }
}

static void glow_update(double t, double dt)
{
    /* follow the real flames: fire_level is how much heat is in the fire right now */
    float f = (fire_level - 0.5f) + stoke * 0.5f, k = (float)dt * 14;
    static float jit = 0, jit_t = 0;
    float t1;
    if ((jit_t -= (float)dt) <= 0) { jit = (frnd() - 0.5f) * 0.11f; jit_t = 0.07f + frnd() * 0.12f; }   /* the flames' own restlessness */
    t1 = 1.04f + 0.75f * f + jit;
    float t2 = 1.02f + 0.22f * f;
    float ts = star_hold ? 1.18f + 0.14f * sinf((float)t * 9.0f) : 1.10f + 0.03f * sinf((float)t * 1.3f);
    if (k > 1) k = 1;
    if (deck_is_open() || rack_is_open() || games_is_open() || menu_is_open() || pc_is_open()) { t1 = t2 = ts = 1; }   /* steady, and exactly as painted, under close-ups (their art uses these entries too) */
    lit_h1 += (t1 - lit_h1) * k; lit_h2 += (t2 - lit_h2) * k; lit_s += (ts - lit_s) * k;
}

static void light_range(unsigned char *pal, const int *z, float m, float warm)
{
    int i;
    for (i = z[0]; i < z[0] + z[1]; i++) {
        unsigned char *p = pal + i * 3;
        p[0] = clamp8(p[0] * m * (1 + warm)); p[1] = clamp8(p[1] * (1 + (m - 1) * 0.85f)); p[2] = clamp8(p[2] * (1 + (m - 1) * 0.5f));
    }
}

/* Nobody touching anything?  The TV surfs over to the game console now and then
   (and back to the painted programme after a while). */
static double idle_next = 40;
static int surf_to = -1;
static float surf_wait = 0;
/* The stockings: a click shakes one and its treat flies out onto the hearth (a candy cane from the left,
   a chocolate from the right), where it lies until it is clicked: picked up and eaten.  Then there is another. */
enum { TR_IN, TR_FLY, TR_FLOOR };
static struct { int st; float t; } treat[2];
static float stock_shake[2];
static const short treat_at[2][2] = {{322, 446}, {470, 450}};        /* where each lands, on the hearth floor */
static Rect stock_rect(int k) { return dat_hot(k ? "h_stock_r" : "h_stock_l"); }
static void treat_pos(int k, float *x, float *y, float *spin)
{
    Rect sr = stock_rect(k);
    float x0 = sr.x + sr.w / 2.0f, y0 = sr.y + 8.0f, p = treat[k].t / 0.8f;
    if (treat[k].st == TR_FLOOR || p >= 1) { *x = treat_at[k][0]; *y = treat_at[k][1]; *spin = 0; return; }
    *x = x0 + (treat_at[k][0] - x0) * p;
    *y = y0 + (treat_at[k][1] - y0) * p * p - 70 * sinf(p * 3.14159f) * (1 - p * 0.5f);
    *spin = p * 14;
}
static Rect treat_rect(int k) { Rect q; float x, y, sp; treat_pos(k, &x, &y, &sp); q.x = (int)x - 16; q.y = (int)y - 16; q.w = 32; q.h = 32; return q; }
static void treat_draw(int k)
{
    float x, y, sp;
    int cx, cy, i, flat;
    if (treat[k].st == TR_IN) return;
    treat_pos(k, &x, &y, &sp);
    cx = (int)x; cy = (int)y; flat = treat[k].st == TR_FLOOR || ((int)sp & 1);     /* tumbling: upright and lying by turns */
    if (k == 0) {                                   /* candy cane */
        for (i = 0; i < 20; i++) {
            int c = (i / 3) & 1 ? PAL_WHITE : PAL_RED;
            if (flat) gfx_fill(cx - 10 + i, cy, 1, 3, c); else gfx_fill(cx, cy - 10 + i, 3, 1, c);
        }
        if (flat) { gfx_fill(cx - 13, cy - 4, 3, 5, PAL_RED); gfx_fill(cx - 12, cy - 6, 6, 2, PAL_WHITE); gfx_fill(cx - 7, cy - 5, 2, 3, PAL_RED); }
        else { gfx_fill(cx + 1, cy - 13, 5, 3, PAL_RED); gfx_fill(cx + 5, cy - 11, 3, 6, PAL_WHITE); gfx_fill(cx, cy - 12, 2, 3, PAL_WHITE); }
        if (treat[k].st == TR_FLOOR) gfx_fill(cx - 9, cy + 3, 20, 1, pal_nearest(60, 30, 24));     /* its shadow */
    } else {                                        /* a chocolate, half out of its gold foil */
        int br = pal_nearest(96, 52, 28), dk = pal_nearest(58, 30, 16), go = pal_nearest(236, 190, 70);
        int w = flat ? 18 : 11, h = flat ? 10 : 15;
        gfx_fill(cx - w / 2, cy - h / 2, w, h, br);
        gfx_fill(cx - w / 2, cy - h / 2, w, 1, pal_nearest(150, 92, 54)); gfx_fill(cx - w / 2, cy + h / 2 - 1, w, 1, dk);
        gfx_fill(cx - w / 2 + w / 3, cy - h / 2 + 1, 1, h - 2, dk); gfx_fill(cx - w / 2 + 2 * w / 3, cy - h / 2 + 1, 1, h - 2, dk);
        gfx_fill(cx - w / 2 - 2, cy - h / 2 - 1, w / 2 + 1, h + 2, go); gfx_fill(cx - w / 2 - 2, cy - h / 2 - 1, w / 2 + 1, 1, PAL_WHITE);
        if (treat[k].st == TR_FLOOR) gfx_fill(cx - w / 2 - 1, cy + h / 2 + 1, w + 2, 1, pal_nearest(60, 30, 24));
    }
}
/* a stocking swinging from its hook: its rows are slid sideways, more toward the toe */
static void stock_draw(int k)
{
    Rect sr = stock_rect(k);
    const Rect *c = gfx_clip_rect();
    int y;
    float a = stock_shake[k], sw = 5 * sinf(a * 26) * (a / 0.7f);
    if (a <= 0) return;
    for (y = 0; y < sr.h; y++) {
        int off = (int)(sw * y / sr.h + (sw > 0 ? 0.5f : -0.5f)), x, yy = sr.y + y;
        if (yy < c->y || yy >= c->y + c->h || !off) continue;
        for (x = sr.x - 6; x < sr.x + sr.w + 6; x++) {
            int sx = x - off;
            if (x < c->x || x >= c->x + c->w) continue;
            if (sx < sr.x - 6) sx = sr.x - 6;
            if (sx >= sr.x + sr.w + 6) sx = sr.x + sr.w + 5;
            back[yy * SCR_W + x] = room->pix[yy * SCR_W + sx];
        }
    }
}

static void tv_switch(int ch);
void room_watch_import(int i)
{
    if(import_kind(i)!=IMPORT_TV)return;
    ram_channel=i;ram_tv_start=-1;channel=CH_RAM;next_channel=-1;static_t=0;tv_stale=1;cap_ch=-1;dirty_all();
}
void room_activity(void) { idle_next = now_seconds() + 40; surf_to = -1; }
static void tv_idle(double t, double dt)
{
    if(channel==CH_RAM)return;
    if (surf_to < 0) {
        if (t < idle_next || games_is_open() || pc_is_open()) return;
        /* idle: the game console, then a film, then back to the snowy scene, round and round */
        surf_to = channel == CH_GAME ? CH_MOV0 + rand() % NMOV : IS_MOV(channel) ? CH_ART : CH_GAME;
        idle_next = t + (surf_to == CH_GAME ? 50 : 45);
        surf_wait = 0;
    }
    if (static_t > 0) return;
    if (channel == surf_to) {
        if (surf_to == CH_GAME && !nes_on) {            /* the console switches itself on */
            const Asset *led = dat_find("nes_led_off");
            nes_on = 1;
            if (led) dirty_add(led->x, led->y, led->w, led->h);
        }
        surf_to = -1;
        return;
    }
    if ((surf_wait -= (float)dt) <= 0) {            /* flick through at most three channels on the way */
        int d = (surf_to - channel + CH_COUNT) % CH_COUNT;
        tv_switch(d > 3 ? (surf_to - 2 + CH_COUNT) % CH_COUNT : (channel + 1) % CH_COUNT); surf_wait = 0.9f;
    }
}

void room_update(double t, double dt)
{
    tv_stale = 1;
    if (r_screen.x != r_screen0.x || r_screen.y != r_screen0.y ||
        r_screen.w != r_screen0.w || r_screen.h != r_screen0.h) {
        static int told = 0;
        if (!told) {
            told = 1;
            fprintf(stderr, "tv: the glass moved from %d,%d %dx%d to %d,%d %dx%d - put back\n",
                    r_screen0.x, r_screen0.y, r_screen0.w, r_screen0.h,
                    r_screen.x, r_screen.y, r_screen.w, r_screen.h);
        }
        r_screen = r_screen0;
    }
    static double fire_acc = 0, tv_acc = 0, snow_acc = 0;
    int i;
    fire_acc += dt;
    if (fire_acc > 1.0 / 16) {          /* the flames step faster than they used to */
        fire_acc = 0;
        fire_step();
        dirty_add(r_fire.x, r_fire.y, r_fire.w, r_fire.h);
    }
    if (stoke > 0) stoke -= (float)(dt * 0.3);
    sparks_update(dt);

    snow_update(t, dt);
    window_update(t, dt);
    snow_acc += dt;
    if (snow_acc > 1.0 / 30) { snow_acc = 0; dirty_addr(&r_win); }

    lights_update(t, dt);

    if (static_t > 0) {
        static_t -= (float)dt;
        if (static_t <= 0 && next_channel >= 0) { channel = next_channel; next_channel = -1; }
        dirty_addr(&r_screen);
    }
    {   int k;
        for (k = 0; k < 2; k++) {
            if (stock_shake[k] > 0) { Rect q = stock_rect(k); q.x -= 8; q.w += 16; stock_shake[k] -= (float)dt; if (stock_shake[k] < 0) stock_shake[k] = 0; dirty_addr(&q); }
            if (treat[k].st == TR_FLY) {
                Rect q = treat_rect(k); dirty_addr(&q);
                treat[k].t += (float)dt;
                q = treat_rect(k); dirty_addr(&q);
                if (treat[k].t >= 0.8f) { treat[k].st = TR_FLOOR; audio_sfx(SFX_BUMP); }
            }
        }
    }
    if (pc_box_t > 0 && (pc_box_t -= (float)dt) <= 0) props_cat_box(1);
    if (pc_pop > 0) {
        Rect g = dat_hot("h_gift1"), p = dat_hot("h_pc"), u = rect_union(&g, &p);
        pc_pop -= (float)dt; if (pc_pop < 0) pc_pop = 0;
        u.y -= 70; u.h += 70; u.x -= 6; u.w += 12;
        dirty_addr(&u);
    }
    tv_idle(t, dt);
    glow_update(t, dt);
    if (channel == CH_GAME) game_update(dt);
    /* a game left on the cartridge shows its last frame on the TV: a still picture, so nothing to redraw each frame
       (closing the big game screen redraws the whole room) */
    tv_acc += dt;
    if (channel == CH_ART || (channel == CH_GAME && !nes_on)) tv_snow_update(t, dt);
    if (tv_acc > 1.0 / 25) {
        tv_acc = 0;
        /* animated pictures, and the painted scene too now that snow falls over it */
        if (channel != CH_BARS && channel != CH_GAME) dirty_addr(&r_screen);
        else if (channel == CH_GAME) dirty_addr(&r_screen);
    }

    for (i = 0; i < NSPARKLE; i++)
        if (sparkle[i].t > 0) {
            Rect r = sparkle_rect(&sparkle[i]);
            sparkle[i].t -= (float)dt;
            dirty_addr(&r);
        }
    if (t - zzz_t < 3.0 + zzz_n * 0.45) dirty_add(r_cat.x + r_cat.w - 40, r_cat.y - 80, 100, 90);
    if (toast_t > 0) { toast_t -= (float)dt; if (toast_t <= 0) dirty_addr(&r_toast); }
    {   /* hold Space and the set says what it is showing */
        int want = key_state[SC_SPACE] && !menu_is_open() && !pc_is_open() && !games_is_open();
        int ch = channel == CH_GAME && !nes_on ? CH_ART : channel;
        if (want != cap_on || (want && ch != cap_ch)) {
            if (cap_on) dirty_addr(&r_cap);
            cap_on = want; cap_ch = ch;
            if (want) {
                r_cap.w = gfx_text_w(tv_channel_name(ch)) + 12; r_cap.h = 20;
                r_cap.x = r_tv.x + r_tv.w / 2 - r_cap.w / 2;
                r_cap.y = r_tv.y + r_tv.h + 6;
                if (r_cap.x < 4) r_cap.x = 4;
                if (r_cap.x + r_cap.w > SCR_W - 4) r_cap.x = SCR_W - 4 - r_cap.w;
                if (r_cap.y + r_cap.h > SCR_H - 4) r_cap.y = r_tv.y - 26;
                dirty_addr(&r_cap);
            }
        }
    }
    if (hint_t > 0) {
        hint_t -= (float)dt;
        if (hint_t <= 0) dirty_addr(&r_hint);
    }
    {
        float target = 0.85f + 0.15f * sinf((float)t * 2.2f);
        glow += (target - glow) * 0.2f;
    }
    props_update(t, dt);
}

void room_draw(const Rect *clip)
{
    gfx_clip(clip);
    {   /* The little shelf of tapes is drawn from the live list, but the list is fixed once the
           program is up: draw it into the room picture the first time and never again. */
        if (!shelf_baked) {
            Rect all = {0, 0, SCR_W, SCR_H};
            int y;
            shelf_baked = 1;
            gfx_clip(&all);
            gfx_blit_opaque(room, 0, 0);
            cass_shelf_draw();
            for (y = 360; y < 504; y++) memcpy((unsigned char *)room->pix + y * SCR_W, back + y * SCR_W, 100);
            gfx_clip(clip);
        }
    }
    gfx_blit_opaque(room, 0, 0);
    stock_draw(0); stock_draw(1);
    PERF(0);
    props_draw(clip, 0);
    PERF(1);
    gfx_clip(clip);
    if (rect_overlap(clip, &r_fire)) fire_draw();
    PERF(2);
    if (rect_overlap(clip, &r_win)) window_draw(clip);
    PERF(3);
    if (rect_overlap(clip, &r_screen)) tv_draw(now_seconds(), clip);
    PERF(4);
    if (pc_out) {                   /* the opened present and the PC's packing boxes; the cat may be in the one on its side */
        const Asset *go = dat_find("gift1_open"), *bu = dat_find("box_up"), *bb = dat_find("box_sb");
        gfx_clip(clip);
        if (go) gfx_blit(go, go->x, go->y);
        if (bu) gfx_blit(bu, bu->x, bu->y);
        if (bb) gfx_blit(bb, bb->x, bb->y);
    }
    props_draw(clip, 1);
    gfx_clip(clip);
    treat_draw(0); treat_draw(1);
    if (pc_out) {                   /* in front of the cat: the box's near flap, and the PC on the floor */
        const Asset *pi = dat_find("pc_icon"), *bf = dat_find("box_sf");
        Rect g = dat_hot("h_gift1");
        if (bf) gfx_blit(bf, bf->x, bf->y);
        if (pi && !crt_big_up()) {      /* it has come forward to talk: its corner used to stick out below the big one */
            float k = pc_pop > 0 ? pc_pop / 0.7f : 0;                 /* 1 -> 0: hops out of the box and lands */
            int ox = (int)((g.x + g.w / 2 - pi->w / 2 - pi->x) * k), oy = (int)((g.y - 20 - pi->y) * k - 40 * sinf(3.14159f * (1 - k)) * (k > 0));
            gfx_blit(pi, pi->x + ox, pi->y + oy);
        }
    }
    if (cart_out) { const Asset *cs = dat_find("cart_sb"); if (cs) gfx_blit(cs, cs->x, cs->y); }
    sparkles_draw();
    gust_draw();
    zzz_draw(now_seconds());
    if (hint_t > 0 && rect_overlap(clip, &r_hint)) gfx_text_shadow(r_hint.x + 2, r_hint.y + 1, hint, PAL_WHITE);
    if (!nes_on) { const Asset *led = dat_find("nes_led_off"); if (led) gfx_blit(led, led->x, led->y); }
    PERF(5);
    if (cap_on && rect_overlap(clip, &r_cap)) {
        gfx_fill(r_cap.x, r_cap.y, r_cap.w, r_cap.h, PAL_BLACK);
        gfx_fill(r_cap.x, r_cap.y, r_cap.w, 1, PAL_AMBER);
        gfx_fill(r_cap.x, r_cap.y + r_cap.h - 1, r_cap.w, 1, PAL_AMBER);
        gfx_text(r_cap.x + 6, r_cap.y + 2, tv_channel_name(cap_ch), PAL_WHITE);
    }
    if (toast_t > 0 && rect_overlap(clip, &r_toast)) {
        gfx_fill(r_toast.x, r_toast.y, r_toast.w, r_toast.h, PAL_BLACK);
        gfx_fill(r_toast.x, r_toast.y, r_toast.w, 1, PAL_AMBER);
        gfx_fill(r_toast.x, r_toast.y + r_toast.h - 1, r_toast.w, 1, PAL_AMBER);
        gfx_text(r_toast.x + 6, r_toast.y + 2, toast_msg, PAL_WHITE);
    }
}

/* The Dandy PC starts wrapped in a present; once that is opened it sits on the floor. */
void room_unwrap_pc(void)
{
    Rect g = dat_hot("h_gift1"), p = dat_hot("h_pc"), u;
    if (pc_out) return;
    pc_out = 1; pc_pop = 0.7f; pc_box_t = 3.0f;
    u = rect_union(&g, &p); u.y -= 70; u.h += 70; u.x -= 6; u.w += 12;
    dirty_addr(&u);
    dirty_all();                    /* the boxes arrive too */
}

static void nes_power(int on)
{
    const Asset *led = dat_find("nes_led_off");
    if (nes_on == on) return;
    nes_on = on;
    audio_sfx(SFX_CLUNK);
    if (led) dirty_add(led->x, led->y, led->w, led->h);
    if (!on) { games_reset(); if (games_is_open()) games_close(); }
    dirty_addr(&r_screen);
}

/* Change channel.  Only a click on the TV itself gets the burst of static, picture and sound; when the TV
   surfs by itself while nobody is playing, or the console switches it over, it just changes. */
static void tv_switch_ex(int ch, int clicked)
{
    next_channel = ch;
    static_t = clicked ? 0.35f : 0.02f;
    if (clicked) audio_sfx(SFX_STATIC);
    dirty_addr(&r_screen);
}
static void tv_switch(int ch) { tv_switch_ex(ch, 0); }


int room_click(int x, int y)
{
    Rect r;
    int i;
    if (props_brush_held()) return props_click(x, y);      /* with the brush in hand a click strokes her or puts it back, whatever it is over */
    {   int k;
        for (k = 0; k < 2; k++) {
            Rect q = treat_rect(k), sr = stock_rect(k);
            if (treat[k].st == TR_FLOOR && rect_hit(&q, x, y)) {        /* picked up and eaten */
                treat[k].st = TR_IN; audio_sfx(SFX_CHOMP); add_sparkle(q); dirty_addr(&q);
                room_toast(q, k ? "Mmm. Chocolate." : "Crunch. Peppermint!");
                return 1;
            }
            if (rect_hit(&sr, x, y)) {                                  /* shake the stocking */
                stock_shake[k] = 0.7f; audio_sfx(SFX_JINGLE);
                if (treat[k].st == TR_IN) { treat[k].st = TR_FLY; treat[k].t = 0; room_toast(sr, k ? "A chocolate tumbles out!" : "A candy cane flies out!"); }
                else room_toast(sr, k ? "Empty. The chocolate is on the floor." : "Empty. The candy cane is on the floor.");
                return 1;
            }
        }
    }
    r = dat_hot("h_pc");
    if (pc_out && rect_hit(&r, x, y)) { pc_open(); return 1; }
    if (pc_out) {                               /* the packing boxes */
        r = dat_hot("h_boxcat");
        if (rect_hit(&r, x, y)) {
            if (props_cat_in_box()) { audio_sfx(SFX_PURR); room_toast(r, "Purrrr. If it fits, she sits."); }
            else room_toast(r, props_cat_box(1) ? "An empty box. The cat has noticed." : "An empty box. She is busy just now.");
            return 1;
        }
        r = dat_hot("h_boxup");
        if (rect_hit(&r, x, y)) {               /* packing foam, and the booklet that came with it */
            audio_sfx(SFX_BUMP);
            manual_open();
            return 1;
        }
    }
    r = dat_hot("h_gift1");
    if (!pc_out && rect_hit(&r, x, y)) {        /* this present holds the Dandy PC */
        room_unwrap_pc();
        audio_sfx(SFX_RATTLE); audio_sfx(SFX_CHIME);
        add_sparkle(r);
        room_toast(r, "A Dandy PC! Click it.");
        return 1;
    }
    if (props_click(x, y)) return 1;
    r = dat_hot("h_gift2");
    if (rect_hit(&r, x, y)) {                   /* this one holds a game for the console */
        Rect c = dat_hot("h_cart");
        if (cart_out) { audio_sfx(SFX_RATTLE); room_toast(r, "Just the box and a bit of ribbon now."); return 1; }
        cart_out = 1;
        audio_sfx(SFX_RATTLE); audio_sfx(SFX_CHIME);
        add_sparkle(r); add_sparkle(c);
        room_toast(c, "SANTA BRO, for the Dandy! It is by the console.");
        dirty_addr(&r); dirty_addr(&c);
        return 1;
    }
    r = dat_hot("h_cart");
    if (cart_out && rect_hit(&r, x, y)) {       /* slot it in and play it */
        if (!nes_on) nes_power(1);
        if (channel != CH_GAME) tv_switch(CH_GAME);
        games_open(); games_pick(0);
        audio_sfx(SFX_CLUNK);
        room_toast(r, "Clunk. Santa is on the television.");
        return 1;
    }
    r = dat_hot("h_santa");
    if (rect_hit(&r, x, y)) { santa_glow = !santa_glow; audio_sfx(SFX_JINGLE); add_sparkle(r); room_toast(r, "Ho ho ho!"); return 1; }
    r = dat_hot("h_snowman");
    if (rect_hit(&r, x, y)) { snowman_glow = !snowman_glow; audio_sfx(SFX_CHIME); add_sparkle(r); room_toast(r, "The snowman glows a little prouder."); return 1; }
    r = dat_hot("h_deck");
    if (rect_hit(&r, x, y)) { deck_open(); return 1; }
    r = dat_hot("h_rack");
    if (rect_hit(&r, x, y)) { rack_open(); return 1; }
    r = dat_hot("h_pad");
    if (rect_hit(&r, x, y)) {
        if (!nes_on) nes_power(1);
        if (channel != CH_GAME) tv_switch(CH_GAME);
        games_open();
        return 1;
    }
    r = dat_hot("h_nes");
    if (rect_hit(&r, x, y)) {
        nes_power(!nes_on);
        if (nes_on) { tv_switch(CH_GAME); room_toast(r, "Power on. Click the controller to play."); }
        else room_toast(r, "Power off.");
        return 1;
    }
    {
        static const struct { const char *h; int sfx; const char *msg; } items[] = {
            {"h_stock_l", SFX_JINGLE, "Something crinkly... a candy cane!"},
            {"h_stock_r", SFX_JINGLE, "A lump of coal. Wait, it's chocolate."},
            {"h_bow_l", SFX_CLICK, "Velvet bows, hung slightly crooked."},
            {"h_bow_r", SFX_CLICK, "Mom re-tied this one three times."},
            {"h_jar", SFX_TING, "Grandma's ginger jar. Don't touch!"},
            {"h_bowl", SFX_CHIME, "Glass ornaments. Fragile!"},
            {"h_tools", SFX_CLUNK, "You poke the logs. Sparks fly!"},
            {"h_gift1", SFX_RATTLE, "Just the box and some tissue paper now."},
            {"h_gift3", SFX_RATTLE, "An empty box and a lot of tissue paper."},
            {NULL, 0, NULL}};
        for (i = 0; items[i].h; i++) {
            r = dat_hot(items[i].h);
            if (rect_hit(&r, x, y)) {
                audio_sfx(items[i].sfx);
                room_toast(r, items[i].msg);
                if (!strcmp(items[i].h, "h_tools")) stoke = 1.2f;
                if (items[i].sfx == SFX_JINGLE || items[i].sfx == SFX_TING) add_sparkle(r);
                return 1;
            }
        }
    }
    if (rect_hit(&r_tv, x, y)) {
        int ch = ((next_channel >= 0 ? next_channel : channel) + 1) % CH_COUNT;
        if (ch == CH_GAME && !nes_on) ch = CH_MOV0;
        tv_switch_ex(ch, 1); return 1;
    }
    if (rect_hit(&r_fire, x, y)) { stoke = 1.5f; audio_sfx(SFX_WHOOSH); return 1; }
    if (rect_hit(&r_win, x, y)) {
        window_click(); return 1;
    }
    r = dat_hot("h_tree");
    if (rect_hit(&r, x, y)) { light_mode = (light_mode + 1) % LM_COUNT; audio_sfx(SFX_CLICK); return 1; }
    return 0;
}

int room_hover(int x, int y)
{
    { Rect q = dat_hot("h_pc"); if (pc_out && rect_hit(&q, x, y)) return 1; }
    { int k; for (k = 0; k < 2; k++) { Rect q = treat_rect(k); if (treat[k].st == TR_FLOOR && rect_hit(&q, x, y)) return 1; } }
    { Rect q = dat_hot("h_boxcat"), q2 = dat_hot("h_boxup"); if (pc_out && (rect_hit(&q, x, y) || rect_hit(&q2, x, y))) return 1; }
    { Rect q = dat_hot("h_cart"); if (cart_out && rect_hit(&q, x, y)) return 1; }
    static const char *hs[] = {"h_orn_red", "h_orn_appl", "h_orn_slvr", "h_orn_plad", "h_orn_lamp", "h_orn_fu",
        "h_star1", "h_santa", "h_snowman", "h_cat", "h_deck", "h_rack", "h_nes", "h_pad", "h_tv", "h_fire", "h_window",
        "h_stock_l", "h_stock_r", "h_frame", "h_bow_l", "h_bow_r", "h_card0", "h_card1", "h_card2", "h_card3",
        "h_card4", "h_card5", "h_jar", "h_bowl", "h_tools", "h_gift0", "h_gift1", "h_gift2", "h_gift3",
        "h_tree", NULL};
    int i;
    if (props_hover(x, y)) return 1;
    for (i = 0; hs[i]; i++) {
        Rect r = dat_hot(hs[i]);
        if (rect_hit(&r, x, y)) return 1;
    }
    return 0;
}

/* --------------------------------------------------------- palette ---- */
static unsigned char clamp8(float v) { return v < 0 ? 0 : v > 255 ? 255 : (unsigned char)v; }

void room_palette(unsigned char *pal, double t)
{
    int i, g, c;
    float tree_lvl = 0, tree_col[3] = {0, 0, 0};
    float fl = fire_level + stoke * 0.15f;
    float sg = santa_glow ? glow : 0.55f, wg = snowman_glow ? glow : 0.55f;
    float glowv = (sg + wg) * 0.5f;
    float br = room_brightness;
    memcpy(pal, dat_palette, 768);

    tv_palette(t);
    crt_palette(pal);
    if (games_is_open()) games_palette(tvpal);
    memcpy(pal + PAL_TV0 * 3, tvpal, 48);

    for (g = 0; g < 4; g++)
        for (c = 0; c < 6; c++) {
            unsigned char *p = pal + (PAL_BULB0 + g * 6 + c) * 3;
            float k = 0.12f + 0.88f * bulb[g];
            p[0] = clamp8(bulb_rgb[c][0] * k); p[1] = clamp8(bulb_rgb[c][1] * k); p[2] = clamp8(bulb_rgb[c][2] * k);
            tree_lvl += bulb[g] / 4;
            tree_col[0] += bulb_rgb[c][0] * bulb[g] / 24; tree_col[1] += bulb_rgb[c][1] * bulb[g] / 24;
            tree_col[2] += bulb_rgb[c][2] * bulb[g] / 24;
        }
    for (i = 0; i < 16; i++) {
        unsigned char *p = pal + (PAL_EMBER0 + i) * 3;
        float k = 0.75f + 0.25f * sinf((float)t * (2.0f + i * 0.37f) + i) + stoke * 0.2f;
        p[0] = clamp8(p[0] * k); p[1] = clamp8(p[1] * k); p[2] = clamp8(p[2] * k);
    }
    {
        /* lighting moves the whole scene palette evenly: a gentle warm firelight
         * pulse plus a faint TV / tree tint. Per-colour lighting made scattered
         * dithered dots flicker on every image, so it is not used. */
        int steady = deck_is_open() || rack_is_open() || games_is_open() || menu_is_open() || pc_is_open();
        float m = steady ? 1.05f : 1.05f + 0.09f * (fl - 0.6f);     /* matches the old lighting's average brightness */
        float warm = steady ? 0 : 0.03f * (fl - 0.5f);
        float tr = steady ? 0 : (tv_level * tv_col[0] + tree_col[0]) * 0.012f;
        float tg = steady ? 0 : (tv_level * tv_col[1] + tree_col[1]) * 0.012f;
        float tb = steady ? 0 : (tv_level * tv_col[2] + tree_col[2]) * 0.012f;
        (void)glowv;
        for (i = PAL_GEN0; i < 256; i++) {
            unsigned char *p = pal + i * 3;
            p[0] = clamp8(p[0] * m * (1 + warm) + tr);
            p[1] = clamp8(p[1] * m + tg);
            p[2] = clamp8(p[2] * m * (1 - warm) + tb);
        }
    }
    light_range(pal, pz_h1, lit_h1, 0.03f);          /* firelight, close to the hearth */
    light_range(pal, pz_h2, lit_h2, 0.02f);          /* firelight, further out */
    light_range(pal, pz_s, lit_s, 0.04f);            /* the wall behind the treetop star */
    (void)tree_lvl;
    if (br < 1) for (i = 3; i < 768; i++) pal[i] = (unsigned char)(pal[i] * br);
}
