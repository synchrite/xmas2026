/* Looking out of the window: a full-screen night view with its own palette.
 * Clouds drift, chimney smoke curls, the snowman's scarf flaps, the village
 * lights twinkle, snow falls, and now and then a sleigh crosses the moon or a
 * skier comes down the hill. Animation is only drawn on the glass, never on
 * the window frame. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

static int is_open = 0;
static const Asset *plate, *wood, *woodh, *back_cur;
static int c_lite = PAL_LGRAY, c_dark = PAL_BLACK;

/* window frame drawn from a tiled wood sprite: border + two mullions */
#define FB 16
#define FM 10
static const int mull_x[2] = {262, 528};
static int on_frame(int x, int y)
{
    int i;
    if (x < FB || y < FB || x >= SCR_W - FB || y >= SCR_H - FB) return 1;
    for (i = 0; i < 2; i++) if (x >= mull_x[i] && x < mull_x[i] + FM) return 1;
    return 0;
}
#define GLASS(x, y) (!on_frame((x), (y)))
static const Asset *scarf[4], *smoke[4], *cloud[4], *light[4], *sleigh[4], *skier[4];
static int nscarf, nsmoke, ncloud, nlight, nsleigh, nskier;
static Rect r_snowman, r_cottage, r_moon, r_village;
static int chim_x, chim_y, neck_x, neck_y, vil_x, vil_y;
static float wind = 1, scarf_boost = 0, cottage_glow = 0;
static double t_now = 0, sleigh_t = -100, skier_t = -100, next_sleigh = 8, next_skier = 15;
typedef struct { float x, y, sp; int k; } Cloud;
static Cloud clouds[3];
typedef struct { float x, y, vy, ph; unsigned char sz; } Flake;
#define NFLAKE 260
static Flake fl[NFLAKE];
static int snow_level = 1;

static int load_set(const char *base, const Asset **out)
{
    char nm[24];
    int n = 0;
    for (n = 0; n < 4; n++) { sprintf(nm, "%s_%d", base, n); if (!(out[n] = dat_find(nm))) break; }
    return n;
}

void view_init(void)
{
    int i;
    Rect h;
    if (!dat_has_window) return;
    plate = dat_get("wv_plate"); wood = dat_get("wv_wood"); woodh = dat_get("wv_woodh"); back_cur = dat_find("c_back");
    c_lite = dat_hot("wv_lite").x; c_dark = dat_hot("wv_dark").x;
    nscarf = load_set("wv_scarf", scarf); nsmoke = load_set("wv_smoke", smoke); ncloud = load_set("wv_cloud", cloud);
    nlight = load_set("wv_light", light); nsleigh = load_set("wv_sleigh", sleigh); nskier = load_set("wv_skier", skier);
    h = dat_hot("wv_chimney"); chim_x = h.x; chim_y = h.y;
    h = dat_hot("wv_neck"); neck_x = h.x; neck_y = h.y;
    h = dat_hot("wv_village"); vil_x = h.x; vil_y = h.y;
    r_snowman = dat_hot("wv_snowman"); r_cottage = dat_hot("wv_cottage"); r_moon = dat_hot("wv_moon"); r_village = dat_hot("wv_villagebox");
    for (i = 0; i < 3; i++) { clouds[i].x = 120.0f + i * 280; clouds[i].y = 40.0f + (i % 2) * 38; clouds[i].sp = 6.0f + i * 2.5f; clouds[i].k = i % (ncloud ? ncloud : 1); }
    for (i = 0; i < NFLAKE; i++) { fl[i].x = (float)(rand() % SCR_W); fl[i].y = (float)(rand() % SCR_H); fl[i].vy = 20.0f + rand() % 40; fl[i].ph = (rand() % 628) / 100.0f; fl[i].sz = rand() % 4 == 0 ? 2 : 1; }
}

int view_is_open(void) { return is_open; }
void view_open(void) { if (dat_has_window && !is_open) { is_open = 1; audio_sfx(SFX_WHOOSH); dirty_all(); } }
void view_close(void) { if (is_open) { is_open = 0; audio_sfx(SFX_CLICK); dirty_all(); } }
const Asset *view_cursor(void) { return back_cur; }

void view_palette(unsigned char *pal)
{
    int i;
    memcpy(pal + 16 * 3, dat_palette2 + 16 * 3, 240 * 3);
    /* the cottage and village windows breathe a little with the fire inside */
    for (i = 16; i < 256; i++) {
        unsigned char *p = pal + i * 3;
        if (p[0] > p[2] + 40 && p[0] > 140) {
            float k = 0.9f + 0.1f * sinf((float)t_now * 3.1f + i) + cottage_glow * 0.25f;
            int r = (int)(p[0] * k), g = (int)(p[1] * k);
            p[0] = (unsigned char)(r > 255 ? 255 : r); p[1] = (unsigned char)(g > 255 ? 255 : g);
        }
    }
}

/* blit with transparency, only where the glass mask is set */
static void glass_blit(const Asset *a, int x, int y, int flip)
{
    int i, j;
    for (i = 0; i < a->h; i++) {
        int yy = y + i;
        if (yy < 0 || yy >= SCR_H) continue;
        for (j = 0; j < a->w; j++) {
            int xx = x + j;
            unsigned char c;
            if (xx < 0 || xx >= SCR_W || !GLASS(xx, yy)) continue;
            c = a->pix[i * a->w + (flip ? a->w - 1 - j : j)];
            if (c) gfx_pixel(xx, yy, c);
        }
    }
}

void view_update(double t, double dt)
{
    int i;
    t_now = t;
    if (!is_open) return;
    wind = 1.0f + 0.6f * sinf((float)t * 0.4f) + scarf_boost;
    if (scarf_boost > 0) scarf_boost -= (float)dt * 0.5f;
    if (cottage_glow > 0) cottage_glow -= (float)dt * 0.2f;
    for (i = 0; i < 3; i++) {
        clouds[i].x += clouds[i].sp * (float)dt * wind;
        if (ncloud && clouds[i].x - cloud[clouds[i].k]->w / 2 > SCR_W) { clouds[i].x = -(float)cloud[clouds[i].k]->w / 2; clouds[i].k = (clouds[i].k + 1) % ncloud; }
    }
    for (i = 0; i < NFLAKE; i++) {
        Flake *f = &fl[i];
        f->y += f->vy * (float)dt * (snow_level == 2 ? 2.0f : 1.0f);
        f->x += (12 * wind + 8 * sinf(f->ph + (float)t)) * (float)dt;
        if (f->y > SCR_H || f->x > SCR_W + 4) { f->y = -4; f->x = (float)(rand() % (SCR_W + 200)) - 200; }
    }
    if (t > next_sleigh && sleigh_t < 0) { sleigh_t = t; }
    if (sleigh_t >= 0 && t - sleigh_t > 9) { sleigh_t = -100; next_sleigh = t + 20 + rand() % 15; }
    if (t > next_skier && skier_t < 0) { skier_t = t; }
    if (skier_t >= 0 && t - skier_t > 7) { skier_t = -100; next_skier = t + 18 + rand() % 14; }
    dirty_all();
}

static void tile_rect(const Asset *t, int x, int y, int w, int h)
{
    int i, j;
    for (j = 0; j < h; j += t->h)
        for (i = 0; i < w; i += t->w) {
            Rect sub; sub.x = 0; sub.y = 0; sub.w = w - i < t->w ? w - i : t->w; sub.h = h - j < t->h ? h - j : t->h;
            gfx_blit_region(t, x + i, y + j, &sub);
        }
}

static void bevel(int x, int y, int w, int h)
{
    gfx_fill(x, y, w, 1, c_lite); gfx_fill(x, y, 1, h, c_lite);
    gfx_fill(x, y + h - 1, w, 1, c_dark); gfx_fill(x + w - 1, y, 1, h, c_dark);
}

static void draw_frame(void)
{
    int i;
    tile_rect(woodh, 0, 0, SCR_W, FB);
    tile_rect(woodh, 0, SCR_H - FB, SCR_W, FB);
    tile_rect(wood, 0, FB, FB, SCR_H - 2 * FB);
    tile_rect(wood, SCR_W - FB, FB, FB, SCR_H - 2 * FB);
    for (i = 0; i < 2; i++) tile_rect(wood, mull_x[i], FB, FM, SCR_H - 2 * FB);
    bevel(0, 0, SCR_W, SCR_H);
    bevel(FB - 1, FB - 1, SCR_W - 2 * FB + 2, SCR_H - 2 * FB + 2);
    for (i = 0; i < 2; i++) bevel(mull_x[i], FB, FM, SCR_H - 2 * FB);
    /* brass latch on the middle mullion pair */
    gfx_fill(mull_x[1] + 2, SCR_H / 2 - 12, FM - 4, 24, PAL_AMBER);
    gfx_fill(mull_x[1] + 3, SCR_H / 2 - 11, 1, 22, PAL_YELLOW);
}

void view_draw(const Rect *clip)
{
    int i, f, n;
    if (!is_open) return;
    gfx_clip(clip);
    {   /* background stored at half size: double every pixel */
        int y, x, y0 = clip->y, y1 = clip->y + clip->h, x0 = clip->x, x1 = clip->x + clip->w;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > SCR_W) x1 = SCR_W;
        if (y1 > SCR_H) y1 = SCR_H;
        for (y = y0; y < y1; y++) {
            const unsigned char *src = plate->pix + (y >> 1) * plate->w;
            unsigned char *d = back + y * SCR_W;
            for (x = x0; x < x1; x++) d[x] = src[x >> 1];
        }
    }
    /* clouds high in the sky */
    for (i = 0; i < 3 && ncloud; i++) {
        const Asset *c = cloud[clouds[i].k];
        glass_blit(c, (int)clouds[i].x - c->w / 2, (int)clouds[i].y, 0);
    }
    /* sleigh across the moon, right to left */
    if (sleigh_t >= 0 && nsleigh) {
        float u = (float)((t_now - sleigh_t) / 9.0);
        const Asset *s = sleigh[(int)(t_now * 8) % nsleigh];
        int x = (int)(SCR_W + 60 - u * (SCR_W + 220)), y = 70 + (int)(30 * sinf(u * 3.14159f)) - (int)(u * 30);
        glass_blit(s, x, y, 0);
    }
    /* village lights twinkle */
    if (nlight) { const Asset *l = light[(int)(t_now * 2.2) % nlight]; glass_blit(l, vil_x - l->w / 2, vil_y - l->h / 2, 0); }
    /* chimney smoke */
    if (nsmoke) { const Asset *s = smoke[(int)(t_now * 3) % nsmoke]; glass_blit(s, chim_x - s->w / 4, chim_y - s->h, 0); }
    /* skier coming down the hill, left to right */
    if (skier_t >= 0 && nskier) {
        float u = (float)((t_now - skier_t) / 7.0);
        const Asset *s = skier[(int)(t_now * 6) % nskier];
        int x = (int)(-60 + u * (SCR_W * 0.75f)), y = (int)(330 + u * 120);
        glass_blit(s, x - s->w / 2, y - s->h, 0);
    }
    /* scarf flapping in the wind */
    if (nscarf) {
        n = nscarf;
        f = (int)(t_now * (2.5f + wind * 3)) % n;
        if (wind < 0.9f) f = f % 2;
        glass_blit(scarf[f], neck_x - scarf[f]->w / 4, neck_y - scarf[f]->h / 3, 0);
    }
    /* snowfall on the glass */
    {
        int count = snow_level == 0 ? 80 : snow_level == 1 ? 160 : NFLAKE;
        for (i = 0; i < count; i++) {
            int x = (int)fl[i].x, y = (int)fl[i].y, dx, dy;
            for (dy = 0; dy < fl[i].sz; dy++)
                for (dx = 0; dx < fl[i].sz; dx++)
                    if (x + dx >= 0 && x + dx < SCR_W && y + dy >= 0 && y + dy < SCR_H && GLASS(x + dx, y + dy))
                        gfx_pixel(x + dx, y + dy, PAL_SNOW);
        }
    }
    draw_frame();
    gfx_text_shadow(22, SCR_H - 40, "Click the snowman, the cottage, the moon or the sky.  Click the frame or press Esc to step back.", PAL_WHITE);
}

int view_hover_glass(int x, int y) { return GLASS(x, y); }

int view_hover(int x, int y)
{
    return !GLASS(x, y) || rect_hit(&r_snowman, x, y) || rect_hit(&r_cottage, x, y) || rect_hit(&r_moon, x, y) || rect_hit(&r_village, x, y);
}

int view_mouse(void)
{
    int x = mouse.x, y = mouse.y;
    if (!is_open) return 0;
    if (!(mouse.pressed & 1)) return 1;
    if (!GLASS(x, y)) { view_close(); return 1; }
    if (rect_hit(&r_snowman, x, y)) { scarf_boost = 1.5f; audio_sfx(SFX_WHOOSH); return 1; }
    if (rect_hit(&r_cottage, x, y)) { cottage_glow = 1.0f; audio_sfx(SFX_JINGLE); return 1; }
    if (rect_hit(&r_moon, x, y)) { if (sleigh_t < 0) sleigh_t = t_now; audio_sfx(SFX_JINGLE); return 1; }
    if (rect_hit(&r_village, x, y)) { if (skier_t < 0) skier_t = t_now; audio_sfx(SFX_WHOOSH); return 1; }
    snow_level = (snow_level + 1) % 3;
    audio_sfx(SFX_WHOOSH);
    return 1;
}
