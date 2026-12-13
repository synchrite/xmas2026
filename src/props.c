/* Animated room props: the breathing cat and her moods, wall cards and the
 * picture that fall to the floor, tree ornaments with their own tricks, and
 * the present that hides a bag of cat snacks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"


int pal_nearest(int r, int g, int b)
{
    int i, best = PAL_GEN0, bd = 1 << 30;
    for (i = PAL_GEN0; i < 256; i++) {
        int dr = dat_palette[i * 3] - r, dg = dat_palette[i * 3 + 1] - g, db = dat_palette[i * 3 + 2] - b;
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void fill_ellipse(int cx, int cy, int rx, int ry, int c)
{
    int y;
    for (y = -ry; y <= ry; y++) {
        int w = (int)(rx * sqrtf(1.0f - (float)(y * y) / (ry * ry + 0.01f)));
        gfx_fill(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

/* ============================================================ ornaments ==== */
enum { FX_SWING, FX_SHAKE, FX_EXPLODE, FX_DANCE, FX_SPIN, FX_HOP, FX_GROW, FX_RING, FX_DRIP, FX_GLOW, FX_FALL, FX_ROCKET };
static const struct { const char *name; int fx; float dur; int sfx; } orn_def[] = {
    {"orn_red", FX_SWING, 3.0f, SFX_CHIME}, {"orn_appl", FX_SHAKE, 1.2f, SFX_RATTLE},
    {"orn_slvr", FX_EXPLODE, 2.4f, SFX_BOOM}, {"orn_plad", FX_DANCE, 3.2f, SFX_JINGLE},
    {"orn_lamp", FX_SPIN, 2.0f, SFX_CHIME}, {"orn_fu", FX_SWING, 3.0f, SFX_GONG},
    {"star1", FX_SPIN, 2.0f, SFX_CHIME}, {"orn_star_a", FX_HOP, 1.5f, SFX_JUMP},
    {"orn_star_b", FX_GROW, 1.6f, SFX_POWER}, {"orn_bell", FX_RING, 1.6f, SFX_JINGLE},
    {"orn_icicle", FX_DRIP, 1.6f, SFX_TING}, {"orn_house", FX_GLOW, 4.0f, SFX_CHIME},
    {"orn_appl2", FX_FALL, 3.6f, SFX_BUMP}, {"orn_red2", FX_ROCKET, 2.8f, SFX_SHOOT},
};
#define NORN (int)(sizeof orn_def / sizeof orn_def[0])
static const Asset *orn_spr[NORN], *orn_bg[NORN];
static Rect orn_r[NORN];
static float orn_t[NORN];
static const int FLOOR_Y = 470;

static Rect orn_area(int i)
{
    Rect r = orn_r[i];
    int fx = orn_def[i].fx;
    r.x -= 26; r.y -= 26; r.w += 52; r.h += 52;
    if (fx == FX_FALL) { r.h = FLOOR_Y + 30 - r.y; }
    if (fx == FX_ROCKET) { r.h += r.y; r.y = 0; }
    if (fx == FX_GLOW) { r.y -= 40; r.h += 40; }
    if (fx == FX_DRIP) { r.h += 140; }
    if (r.y < 0) { r.h += r.y; r.y = 0; }
    return r;
}

static void orn_draw(int i, double now)
{
    const Asset *a = orn_spr[i];
    float t = orn_t[i] >= 0 ? (float)(now - orn_t[i]) : -1, D = orn_def[i].dur;
    int cx = a->x + a->w / 2, top = a->y, k;
    if (t < 0 || t > D) return;
    gfx_blit_opaque(orn_bg[i], orn_bg[i]->x, orn_bg[i]->y);
    switch (orn_def[i].fx) {
    case FX_SWING: gfx_blit_xform(a, cx, top, 0.5f * sinf(t * 6) * expf(-t * 1.1f), 1, 1); break;
    case FX_RING: gfx_blit_xform(a, cx, top, 0.45f * sinf(t * 16) * (1 - t / D), 1, 1); break;
    case FX_SHAKE: gfx_blit(a, a->x + (int)(3 * sinf(t * 70) * (1 - t / D)), a->y + (int)(1.5f * sinf(t * 53))); break;
    case FX_EXPLODE: {
        float k2 = t < 0.15f ? 0 : t < 1.2f ? (t - 0.15f) * 40 : t < 2.2f ? (2.2f - t) * 42 : 0;
        if (t < 0.15f) gfx_blit_xform(a, cx, top, 0, 1 + t * 1.5f, 1 + t * 1.5f);
        else gfx_blit_burst(a, a->x, a->y, k2);
        break; }
    case FX_DANCE: {
        float b = sinf(t * 14), sway = sinf(t * 7);
        int ox = (int)(6 * sway), oy = (int)(-3 * fabsf(b)) - 8;
        int bx = a->x + ox, by = a->y + oy + a->h;
        gfx_line(bx + a->w / 2 - 3, by - 2, bx + a->w / 2 - 5 - (int)(3 * b), by + 9, PAL_BLACK);
        gfx_line(bx + a->w / 2 + 3, by - 2, bx + a->w / 2 + 5 + (int)(3 * b), by + 9, PAL_BLACK);
        gfx_fill(bx + a->w / 2 - 8 - (int)(3 * b), by + 9, 5, 2, PAL_BLACK);
        gfx_fill(bx + a->w / 2 + 4 + (int)(3 * b), by + 9, 5, 2, PAL_BLACK);
        gfx_line(bx - 1, by - a->h / 2, bx - 6, by - a->h / 2 - 5 + (int)(4 * b), PAL_BLACK);
        gfx_line(bx + a->w, by - a->h / 2, bx + a->w + 5, by - a->h / 2 - 5 - (int)(4 * b), PAL_BLACK);
        gfx_blit_xform(a, cx + ox, top + oy, 0.3f * sway, 1, 1);
        break; }
    case FX_SPIN: { float c = cosf(t * 14); gfx_blit_xform(a, cx, top, 0, fabsf(c) < 0.08f ? 0.08f : c, 1); break; }
    case FX_HOP: gfx_blit(a, a->x, a->y - (int)(fabsf(sinf(t * 8)) * 12 * (1 - t / D))); break;
    case FX_GROW: { float s = 1 + 0.9f * sinf(3.14159f * t / D); gfx_blit_xform(a, cx, top, 0, s, s); break; }
    case FX_DRIP: {
        float s = 1 + 0.35f * sinf(3.14159f * t / D);
        gfx_blit_xform(a, cx, top, 0, 1, s);
        if (t > 0.5f) {
            float ft = t - 0.5f;
            int dy = (int)(a->h * s + 260 * ft * ft);
            gfx_fill(cx - 1, top + dy, 2, 3, PAL_CYAN); gfx_pixel(cx, top + dy - 1, PAL_WHITE);
        }
        break; }
    case FX_GLOW:
        gfx_blit(a, a->x, a->y);
        if (((int)(t * 6)) & 1 || t > 0.6f) {
            gfx_fill(cx - 3, a->y + a->h / 2, 3, 3, PAL_YELLOW); gfx_fill(cx + 2, a->y + a->h / 2, 3, 3, PAL_AMBER);
            gfx_fill(cx - 1, a->y + a->h * 3 / 4, 3, 4, PAL_YELLOW);
        }
        for (k = 0; k < 4; k++) {
            float pt = t * 0.8f - k * 0.3f;
            if (pt > 0 && pt < 1.5f) fill_ellipse(cx + 4 + (int)(sinf(pt * 3 + k) * 4), a->y - (int)(pt * 25), 2 + (int)(pt * 3), 1 + (int)(pt * 2), PAL_LGRAY);
        }
        break;
    case FX_FALL: {
        float y;
        int fy = FLOOR_Y - a->h;
        if (t < 0.8f) y = a->y + (fy - a->y) * (t / 0.8f) * (t / 0.8f);
        else if (t < 1.3f) y = fy - 14 * sinf(3.14159f * (t - 0.8f) / 0.5f);
        else if (t < 1.55f) y = fy - 5 * sinf(3.14159f * (t - 1.3f) / 0.25f);
        else if (t < 2.6f) y = fy;
        else y = fy + (a->y - fy) * ((t - 2.6f) / (D - 2.6f));
        gfx_blit_xform(a, cx + (t < 2.6f && t > 0.8f ? (int)((t - 0.8f) * 18) : 0), (int)y, t > 0.8f && t < 2.6f ? (t - 0.8f) * 2.5f : 0, 1, 1);
        break; }
    case FX_ROCKET: {
        float y;
        if (t < 0.4f) { gfx_blit(a, a->x + (int)(2 * sinf(t * 80)), a->y); break; }
        if (t < 1.3f) y = a->y - 400 * (t - 0.4f) * (t - 0.4f);
        else if (t < 1.8f) y = -100;
        else y = -80 + (a->y + 80) * (1 - (1 - (t - 1.8f) / (D - 1.8f)) * (1 - (t - 1.8f) / (D - 1.8f)));
        gfx_blit(a, a->x, (int)y);
        if (t < 1.3f) for (k = 0; k < 6; k++) gfx_pixel(cx - 2 + rand() % 5, (int)y + a->h + k * 2 + rand() % 3, k < 2 ? PAL_YELLOW : PAL_FIRE0 + 20);
        break; }
    }
}

/* ========================================================= wall items ==== */
enum { W_WALL, W_FALL, W_FLOOR, W_BACK, W_CARRIED };
#define NWALL 7
static const char *wall_names[NWALL] = {"card0", "card1", "card2", "card3", "card4", "card5", "frame"};
#define NIMG 10
static const char *img_msgs[NIMG] = {
    "\"Season's Greetings!\"", "\"Merry Christmas!\"", "\"Ho Ho Ho!\"", "\"Peace on Earth\"",
    "\"Happy Holidays from Dandy Radio\"", "\"Joyeux Noel!\"", "The lake painting comes down with a crash!",
    "Her kitten picture! Where did she find that?", "Santa Mario", "Peach Claus"};
static const char *photo_msgs[NWALL] = {NULL, "Mrs. Claus and her famous cookies", "Santa by the fire, 1987", NULL,
    "One of the workshop elves", NULL, NULL};
static const int floor_spot[NWALL][2] = {{292, 562}, {612, 566}, {356, 594}, {520, 580}, {680, 530}, {250, 590}, {440, 572}};
static const float floor_ang[NWALL] = {0.4f, -0.3f, 0.9f, -0.7f, 0.2f, 1.3f, -0.12f};
static const Asset *wall_spr[NWALL], *img_spr[NIMG];
static int slot_img[NWALL], repl[NWALL], stash_img = -1, carried_img = -1;
/* Spare pictures form a queue: each cat swap returns the carried picture to
 * the back, so every photo and displaced card stays in the normal rotation. */
static int spare_img[NIMG - NWALL], spare_count = 0, spare_pos = 0;
static int wall_state[NWALL];
static float wall_t[NWALL];
static float wx_[NWALL], wy_[NWALL], wa_[NWALL], wsy_[NWALL];   /* current pose (centre) */
static int guarded = -1, carried = -1, content = 0;
#define SPR(i) img_spr[slot_img[i]]

static void wall_pose(int i, double now)
{
    const Asset *a = wall_spr[i];
    float x0 = a->x + a->px, y0 = a->y + a->py, x1 = floor_spot[i][0], y1 = floor_spot[i][1];
    float t = (float)(now - wall_t[i]);
    if (guarded == i) { x1 = (float)dat_hot("cat_paw").x + 18; y1 = (float)dat_hot("cat_paw").y + 12; }
    switch (wall_state[i]) {
    case W_WALL: wx_[i] = x0; wy_[i] = y0; wa_[i] = 0; wsy_[i] = 1; break;
    case W_FALL: {
        float p = t / 1.6f; if (p > 1) p = 1;
        wx_[i] = x0 + (x1 - x0) * p + 28 * sinf(p * 9) * (1 - p);
        wy_[i] = y0 + (y1 - y0) * p * p;
        wa_[i] = 0.7f * sinf(p * 8) * (1 - p) + floor_ang[i] * p;
        wsy_[i] = 1 - 0.5f * p;
        if (p >= 1) { float q = (t - 1.6f) / 0.25f; if (q > 1) q = 1; wy_[i] -= 6 * sinf(q * 3.14159f); }
        break; }
    case W_BACK: {
        float p = t / 0.9f; if (p > 1) p = 1;
        p = 1 - (1 - p) * (1 - p);
        wx_[i] = x1 + (x0 - x1) * p; wy_[i] = y1 + (y0 - y1) * p - 60 * sinf(p * 3.14159f);
        wa_[i] = floor_ang[i] * (1 - p) + 6.2832f * p; wsy_[i] = 0.5f + 0.5f * p;
        break; }
    case W_FLOOR: wx_[i] = x1; wy_[i] = y1; wa_[i] = floor_ang[i]; wsy_[i] = 0.5f; break;
    }
}

static Rect wall_rect(int i)
{
    const Asset *a = SPR(i);
    int r = (a->w > a->h ? a->w : a->h) * 3 / 4 + 4;
    Rect rc; rc.x = (int)wx_[i] - r; rc.y = (int)wy_[i] - r; rc.w = 2 * r; rc.h = 2 * r;
    return rc;
}

static int floor_count(void)
{
    int i, n = 0;
    for (i = 0; i < NWALL; i++) if (wall_state[i] == W_FLOOR || wall_state[i] == W_FALL || wall_state[i] == W_CARRIED) n++;
    return n;
}

/* ================================================================= cat ==== */
enum { CS_SLEEP, CS_RISE, CS_TO_CARD, CS_PICK, CS_EXIT, CS_AWAY, CS_RETURN, CS_CIRCLE, CS_LIEDOWN, CS_GUARD,
       CS_BOXRISE, CS_TOBOX, CS_INBOX, CS_OUTBOX, CS_BOXLIE,         /* into the packing box and back */
       CS_SNACKRISE, CS_ZOOM };                                      /* fed: up, and a mad dash round the rug */
static int cat_state = CS_SLEEP;
static float cat_t0 = 0, walk_x = 0, walk_y = 0, walk_tx = 0, walk_ty = 0, walk_v = 0, walk_dist = 0, walk_dx = 1, walk_dy = 0, hearts_t = -10;
static int walk_face = 1;
static const Asset *cat_frame[4], *cat_bg;
static Rect cat_box, cat_eye[2], cat_paw;
static int fur[4], c_white, c_eye, c_pupil, c_nose, c_undies, c_band, c_shade;
static int eyes_mode = 0;       /* 0 closed (sprite), 1 open, 2 open looking at snacks */
static int last_breath = -1;

/* snack present */
static int present_open = 0;
static Rect r_present, r_bag;
/* The bag of Kitty Krunch: clicked in its present it lands on the floor and the cat, awake now, puts a paw
   on it.  Clicked there it is fed to her: she tears round the rug, runs out of the room and comes back with
   a photo, which she guards until it is clicked up onto the wall.  The first two feeds bring a photo each. */
static int bag_state = 0;           /* 0 in the present, 1 on the floor under her paw, 2 eaten (she is off) */
/* The third present: a pair of underwear.  Somebody wrapped it as a joke and the cat has taken
   to it.  Clicked on the carpet she puts them on; clicked on her she wriggles out of them, and
   any time they are loose and she leaves her rug she carries them in her mouth. */
static int undies_state = 0;        /* 0 still wrapped, 1 loose, 2 on the cat */
static float und_x = 0, und_y = 0;  /* where they are lying when she is not holding them */
static Rect r_gift3;
static const int UND_W = 30;        /* how wide they are across the waistband */
static int snack_run = 0, snack_runs = 0, xguard = -1;
static float walk_vmax = 75;
enum { XP_NONE, XP_CARRIED, XP_FLOOR, XP_BACK, XP_WALL };
static int xp_state[2];
static float xp_t[2];
static const Asset *xp_art[2];
static const float xp_wall[2][2] = {{312, 152}, {590, 140}}, xp_ang[2] = {-0.12f, 0.10f};
static Rect bag_floor_rect(void);
static void xp_pose(int k, double now, float *x, float *y, float *ang, float *sy);
static Rect xp_rect(int k, double now);

/* Her eyes, drawn open over the painting of her asleep: a dark lid all round, the
   eye inside it and a slit for the pupil, which slides across when she is watching
   something.  She keeps whatever breathing frame she is on while they are open. */
static void draw_eyes(int look)
{
    int i;
    for (i = 0; i < 2; i++) {
        Rect e = cat_eye[i];
        int x = e.x - 1, y = e.y - 1, w = e.w + 2, h = e.h + 2;
        int px = x + w / 2 - 1 + (look ? 2 : 0);
        gfx_fill(x, y, w, h, fur[0]);                           /* the lids */
        gfx_fill(x + 1, y + 1, w - 2, h - 2, c_eye);            /* the eye */
        gfx_fill(x, y + h / 2 - 1, 1, 2, fur[0]);               /* the corners, drawn out to a point */
        gfx_fill(x + w - 1, y + h / 2 - 1, 1, 2, fur[0]);
        gfx_fill(px, y + 1, 2, h - 2, c_pupil);                 /* the slit */
        gfx_pixel(x + 2, y + 1, PAL_WHITE);                     /* a catchlight */
    }
}

static void draw_paw(int x, int y)
{
    fill_ellipse(x, y, 6, 4, fur[2]);
    fill_ellipse(x, y - 1, 4, 2, fur[3]);
    gfx_fill(x - 2, y + 1, 1, 3, fur[0]); gfx_fill(x + 1, y + 1, 1, 3, fur[0]);
}

/* original procedural tabby, standing/walking; x = body centre, y = feet line */
static const Asset *cw_art[8], *cc_art[8], *cr_art[8], *cl_art[8], *cf_art[8], *cb_art[8], *stand_art, *present_art, *bag_art;
static int ncw = 0, ncc = 0, ncr = 0, ncl = 0, ncf = 0, ncb = 0;

static void draw_walk_cat_proc(int x, int y, int face, float ph, int carrying);
static void draw_undies_worn(int cx, int cy, int w, int face, int view);
static void draw_undies_carried(int cx, int cy, int w, int face);
static int undies_carried(void);
/* Her underwear on a drawn frame.  The seat of them sits on her haunch, which is a fifth
   of the frame behind her middle and half its height up; walking toward us she has her
   back to them, so they are not drawn at all. */
static void undies_on(const Asset *a, int x, int y, int face, int view)
{
    if (view == 1) return;                                  /* head on: hidden behind her */
    if (view == 2) draw_undies_worn(x + face * (a->w / 4), y - 30, a->w * 2 / 5, face, 2);
    else draw_undies_worn(x - face * (a->w / 5), y - 30, UND_W, face, 0);
}
/* The pair swinging from her mouth, on a drawn frame. */
static void undies_in_mouth(const Asset *a, int x, int y, int face)
{
    draw_undies_carried(x + face * (a->w * 2 / 5), y - a->h * 7 / 10, 18, face);
}
static void draw_walk_cat(int x, int y, int face, float ph, int carrying)
{
    const Asset **set = carrying >= 0 && ncc ? cc_art : cw_art;
    int n = carrying >= 0 && ncc ? ncc : ncw;
    /* walking toward or away from the viewer */
    if (fabsf(walk_dy) > fabsf(walk_dx) * 1.2f && ph != 0) {
        if (walk_dy > 0 && ncf) { set = cf_art; n = ncf; }
        else if (walk_dy < 0 && ncb) { set = cb_art; n = ncb; }
    }
    if (n) {
        const Asset *a = (ph == 0 && stand_art && carrying < 0) ? stand_art : set[((int)(walk_dist / 7.0f) % n + n) % n];
        int view = set == cf_art ? 1 : set == cb_art ? 2 : 0;
        gfx_blit_xform(a, x, y, 0, (float)face, 1);
        if (undies_state == 2) undies_on(a, x, y, face, view);
        else if (undies_carried()) undies_in_mouth(a, x, y, face);
        if (carrying >= 0 && !ncc) {
            const Asset *c = img_spr[carrying];
            gfx_blit_xform(c, x + face * (a->w / 2 - 6), y - a->h * 6 / 10, face * 0.5f, 0.45f, 0.45f);
        }
        return;
    }
    draw_walk_cat_proc(x, y, face, ph, carrying);
}

static void draw_walk_cat_proc(int x, int y, int face, float ph, int carrying)
{
    int k, hx = x + face * 30, hy = y - 31;
    float s = sinf(ph), c = cosf(ph);
    /* tail */
    for (k = 0; k < 22; k++) {
        float u = k / 22.0f;
        int tx = x - face * (28 + k), ty = y - 24 - (int)(18 * u * u) + (int)(3 * sinf(ph * 0.5f + u * 3));
        gfx_fill(tx - 2, ty - 2, 4, 4, (k / 4) & 1 ? fur[1] : fur[0]);
    }
    /* far legs */
    gfx_fill(x - 18 + (int)(4 * c), y - 14, 4, 14, fur[1]); gfx_fill(x + 14 - (int)(4 * c), y - 14, 4, 14, fur[1]);
    /* body */
    fill_ellipse(x, y - 22, 31, 11, fur[2]);
    fill_ellipse(x, y - 27, 26, 5, fur[3]);
    fill_ellipse(x + face * 6, y - 15, 18, 3, c_white);
    for (k = -22; k <= 22; k += 7) gfx_line(x + k, y - 32, x + k + face * 3, y - 18, fur[0]);
    /* near legs */
    gfx_fill(x - 22 - (int)(5 * s), y - 15, 5, 15, fur[2]); gfx_fill(x + 18 + (int)(5 * s), y - 15, 5, 15, fur[2]);
    gfx_fill(x - 23 - (int)(5 * s), y - 2, 7, 2, c_white); gfx_fill(x + 17 + (int)(5 * s), y - 2, 7, 2, c_white);
    /* head */
    fill_ellipse(hx, hy, 12, 10, fur[2]);
    for (k = 0; k < 7; k++) { gfx_fill(hx - 9 + k, hy - 10 - k, 1, k + 1, fur[1]); gfx_fill(hx + 3 + k, hy - 16 + k, 1, 7 - k, fur[1]); }
    gfx_line(hx - 4, hy - 9, hx - 2, hy - 3, fur[0]); gfx_line(hx + 4, hy - 9, hx + 2, hy - 3, fur[0]);
    fill_ellipse(hx + face * 4, hy + 4, 6, 4, c_white);
    gfx_fill(hx + face * 8 - 1, hy + 1, 3, 2, c_nose);
    gfx_fill(hx - 5 + face * 2, hy - 2, 3, 2, c_eye); gfx_fill(hx + 3 + face * 2, hy - 2, 3, 2, c_eye);
    gfx_pixel(hx - 4 + face * 2, hy - 2, c_pupil); gfx_pixel(hx + 4 + face * 2, hy - 2, c_pupil);
    if (carrying >= 0) {
        const Asset *a = img_spr[carrying];
        gfx_blit_xform(a, hx + face * 12, hy + 10, face * 0.5f, 0.45f, 0.45f);
    }
}

/* ---------------------------------------------------- her underwear ----
   A plain pair of Y-fronts: high waistband, narrow sides, leg openings cut high.
   They are drawn rather than blitted, so every frame of her can wear them, and
   they get a different shape in each of the three places they turn up -- slack
   and flat where they were dropped, hanging from her mouth while she carries
   them, and pulled over her haunch when she has them on. */
static void und_row(int x0, int x1, int y, int c)
{
    if (x1 >= x0) gfx_fill(x0, y, x1 - x0 + 1, 1, c);
}

/* Half the width of a brief at depth u: 0 at the waistband, 1 at the crotch.
   Nearly straight down the sides, then the leg openings sweep up and in. */
static int und_half(float u, int half0, int crotch)
{
    float t;
    if (u <= 0.42f) return (int)(half0 * (1.0f - 0.06f * u));
    t = (u - 0.42f) / 0.58f; if (t > 1) t = 1;
    return crotch + (int)((half0 * 0.94f - crotch) * sqrtf(1.0f - t * t));
}

/* Worn: from the side, or from behind (view 2).  cx, cy is the middle of the
   seat and w the width across the waistband. */
static void draw_undies_worn(int cx, int cy, int w, int face, int view)
{
    int h, y0, band, r, half0, crotch;
    if (w < 12) w = 12;
    h = w * 3 / 4; y0 = cy - h / 2; band = h / 6 < 2 ? 2 : h / 6;
    half0 = w / 2; crotch = w / 6 < 2 ? 2 : w / 6;
    for (r = 0; r < h; r++) {
        float u = r / (float)(h - 1);
        int half = und_half(u, half0, crotch);
        int mid = cx + (view == 2 ? 0 : (int)(face * u * w / 8));    /* side on, the crotch sits forward */
        und_row(mid - half, mid + half, y0 + r, r < band ? c_band : r == band ? c_shade : c_undies);
        if (r > band && r < h - 1) {                                /* the edges take the shadow */
            gfx_pixel(mid - half, y0 + r, c_shade); gfx_pixel(mid + half, y0 + r, c_shade);
        }
    }
    if (h >= 10) {                                                  /* the Y seam down the front */
        int sx = cx + (view == 2 ? 0 : face * w / 10), sy = y0 + band + 2, sh = h / 4;
        gfx_fill(sx, sy, 1, sh, c_shade);
        gfx_line(sx, sy + sh, sx - w / 5, y0 + h * 3 / 4, c_shade);
        gfx_line(sx, sy + sh, sx + w / 5, y0 + h * 3 / 4, c_shade);
    }
}

/* Dropped: flat on the carpet, the legs splayed where they fell and the waistband
   slack.  Same garment as the worn pair, with nothing in it to hold the shape. */
static void draw_undies_floor(int cx, int cy, int w)
{
    int h, y0, r, half0, band;
    if (w < 12) w = 12;
    h = w * 3 / 4; y0 = cy - h / 2; half0 = w / 2; band = 2;
    fill_ellipse(cx + 1, y0 + h - 1, half0 - 3, 1, c_shade);                /* its shadow on the carpet */
    for (r = 0; r < h; r++) {
        float u = r / (float)(h - 1);
        int half = (int)(half0 * (u <= 0.5f ? 1.0f - 0.06f * u : 0.97f));
        int mid = cx + (int)(u * w / 7) - w / 14;                           /* it fell askew */
        int notch = u > 0.40f ? (int)(half * 0.80f * (u - 0.40f) / 0.60f) : 0;
        int col = r < band ? c_band : r == band ? c_shade : c_undies;
        if (u > 0.88f) half = (int)(half * (1.0f - 0.55f * ((u - 0.88f) / 0.12f)));
        half += ((r * 7) % 3) - 1;                                          /* slack, nothing in it */
        if (half < 1) half = 1;
        if (notch > 0) {
            und_row(mid - half, mid - notch, y0 + r, col);
            und_row(mid + notch, mid + half, y0 + r, col);
        } else und_row(mid - half, mid + half, y0 + r, col);
    }
    gfx_line(cx - w / 5, y0 + band + 2, cx - w / 10, y0 + h / 2, c_shade);  /* a crease */
}

/* Carried: pinched in her teeth by the waistband, the seat swinging below it and
   the two leg openings hanging apart. */
static void draw_undies_carried(int cx, int cy, int w, int face)
{
    int h, r, half0;
    if (w < 10) w = 10;
    h = w * 3 / 2; half0 = w / 2;
    for (r = 0; r < h; r++) {
        float u = r / (float)(h - 1), v;
        int mid = cx + (int)(face * u * w / 5), half, col, notch = 0;
        if (u < 0.10f) { half = 1 + (int)((half0 - 1) * (u / 0.10f)); col = c_band; }
        else {
            v = (u - 0.10f) / 0.90f;
            half = (int)(half0 * (v <= 0.55f ? 1.0f - 0.08f * v : v > 0.90f ? 0.95f - 0.55f * ((v - 0.90f) / 0.10f) : 0.95f));
            col = v < 0.16f ? c_band : v < 0.22f ? c_shade : c_undies;
            if (v > 0.52f) notch = (int)(half * 0.78f * (v - 0.52f) / 0.48f);
        }
        if (half < 1) half = 1;
        if (notch > 0) {
            und_row(mid - half, mid - notch, cy + r, col);
            und_row(mid + notch, mid + half, cy + r, col);
        } else und_row(mid - half, mid + half, cy + r, col);
    }
    gfx_fill(cx - 1, cy, 3, 2, c_shade);                                    /* pinched where she holds them */
}

/* She takes them with her when she pads over to the packing box, and when the snacks
   send her tearing round the rug.  On a trip where she fetches a picture home her mouth
   is already full, so those she makes without them. */
static int undies_carried(void)
{
    return undies_state == 1 && (cat_state == CS_BOXRISE || cat_state == CS_TOBOX ||
           cat_state == CS_OUTBOX || cat_state == CS_SNACKRISE || cat_state == CS_ZOOM);
}

/* where the underwear is: in her mouth, lying where she left it, or on her */
static Rect undies_rect(void)
{
    Rect q;
    q.w = UND_W + 8; q.h = UND_W * 7 / 10 + 8;
    if (undies_state == 2) {               /* on her haunch, curled up or on her feet */
        if (cat_state == CS_SLEEP || cat_state == CS_GUARD) { q.x = cat_box.x + cat_box.w * 28 / 100 - q.w / 2; q.y = cat_box.y + cat_box.h * 60 / 100 - q.h / 2; }
        else { q.x = (int)walk_x - walk_face * 31 - q.w / 2; q.y = (int)walk_y - 30 - q.h / 2; }
    } else if (undies_carried()) {         /* swinging from her mouth */
        q.w = 26; q.h = 30;
        q.x = (int)walk_x + walk_face * 60 - q.w / 2; q.y = (int)walk_y - 56;
    } else {                               /* on the carpet, where she put them down */
        q.w = UND_W + 10; q.h = UND_W / 2 + 10;
        q.x = (int)und_x - q.w / 2; q.y = (int)und_y - q.h / 2;
    }
    return q;
}

static Rect walk_rect(void) { Rect r; r.x = (int)walk_x - 90; r.y = (int)walk_y - 110; r.w = 180; r.h = 116; return r; }

static void cat_dirty(void) { Rect r = cat_box; r.x -= 6; r.y -= 8; r.w += 12; r.h += 14; dirty_addr(&r); }

/* ====================================================== rainbow star ==== */
#define FMIN255(v) ((v) > 255 ? 255 : (v))
static unsigned char tint[6][256];
static int star_mode = 0;                      /* the star's lights: off or on */
static const Asset *treestar;          /* the star on the tip of the tree */
static Rect r_tstar;
static void star_tint_init(void)
{
    static const float hue[6][3] = {{1, 0.25f, 0.2f}, {1, 0.8f, 0.15f}, {0.3f, 1, 0.3f}, {0.25f, 0.9f, 1}, {0.4f, 0.4f, 1}, {1, 0.4f, 1}};
    int h, i;
    for (h = 0; h < 6; h++)
        for (i = 0; i < 256; i++) {
            const unsigned char *p = dat_palette + i * 3;
            float l = (p[0] * 0.3f + p[1] * 0.59f + p[2] * 0.11f) / 255.0f * 1.5f + 0.15f;
            if (l > 1.3f) l = 1.3f;
            tint[h][i] = (unsigned char)(i ? pal_nearest((int)FMIN255(255 * hue[h][0] * l), (int)FMIN255(255 * hue[h][1] * l), (int)FMIN255(255 * hue[h][2] * l)) : 0);
        }
}

/* the packing box on its side: where its floor meets its open end, and how far the curled cat is moved to lie in it */
static Rect box_in(void) { const Asset *h = dat_find("h_boxcat"); Rect q = {0, 0, 0, 0}; if (h) { q.x = h->x; q.y = h->y; q.w = h->w; q.h = h->h; } return q; }
int props_cat_in_box(void) { return cat_state == CS_INBOX; }
static float spot_x(void);
static float spot_y(void);
void props_cat_box(int go)
{
    Rect b = box_in();
    if (!b.w) return;
    if (go && cat_state == CS_SLEEP && floor_count() == 0) {
        cat_state = CS_BOXRISE; cat_t0 = (float)now_seconds(); walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0;
        audio_sfx(SFX_PURR); cat_dirty();
    } else if (!go && cat_state == CS_INBOX) {
        cat_state = CS_OUTBOX; walk_x = b.x + b.w / 2.0f; walk_y = (float)(b.y + b.h + 4); walk_v = 0; walk_face = -1;
        walk_tx = spot_x() + 20; walk_ty = spot_y();
        dirty_addr(&b);
    }
}
static float spot_x(void) { return cat_box.x + cat_box.w / 2.0f; }
static float spot_y(void) { return (float)(cat_box.y + cat_box.h - 2); }

/* The bag does not land on her: it goes down on the carpet just off the end of her rug. */
static Rect bag_floor_rect(void) { Rect q; q.w = 26; q.h = 30; q.x = cat_box.x + cat_box.w - 26; q.y = cat_box.y + cat_box.h + 2; return q; }
/* The bag out of its present and down onto the carpet, where she puts a paw on it.  It only
   goes down while she is asleep on her rug with nothing else to deal with; any other time it
   waits on the open present and a click sends it down later. */
static int bag_to_floor(void)
{
    Rect q;
    if (bag_state != 0 || cat_state != CS_SLEEP || floor_count() != 0) return 0;
    q = bag_floor_rect();
    bag_state = 1;
    dirty_addr(&q); dirty_addr(&r_bag); cat_dirty();
    return 1;
}
static void xp_pose(int k, double now, float *x, float *y, float *ang, float *sy)
{
    float fx = cat_paw.x + 18.0f, fy = cat_paw.y + 12.0f, p;
    *x = fx; *y = fy; *ang = 0.3f; *sy = 0.5f;
    if (xp_state[k] == XP_WALL) { *x = xp_wall[k][0]; *y = xp_wall[k][1]; *ang = xp_ang[k]; *sy = 1; }
    else if (xp_state[k] == XP_BACK) {
        p = (float)(now - xp_t[k]) / 0.9f; if (p > 1) p = 1;
        p = 1 - (1 - p) * (1 - p);
        *x = fx + (xp_wall[k][0] - fx) * p; *y = fy + (xp_wall[k][1] - fy) * p - 60 * sinf(p * 3.14159f);
        *ang = 0.3f * (1 - p) + (6.2832f + xp_ang[k]) * p; *sy = 0.5f + 0.5f * p;
    }
}
static Rect xp_rect(int k, double now)
{
    float x, y, a, sy;
    Rect q;
    int rr = xp_art[k] ? (xp_art[k]->w > xp_art[k]->h ? xp_art[k]->w : xp_art[k]->h) * 3 / 4 + 4 : 40;
    xp_pose(k, now, &x, &y, &a, &sy);
    q.x = (int)x - rr; q.y = (int)y - rr; q.w = 2 * rr; q.h = 2 * rr;
    return q;
}
/* feed her the bag that is under her paw */
static void snack_feed(double now)
{
    if (cat_state != CS_SLEEP || bag_state != 1) return;
    hearts_t = (float)now; audio_sfx(SFX_PURR);
    { Rect q = bag_floor_rect(); dirty_addr(&q); }
    if (snack_runs < 2 && xp_art[snack_runs]) {
        room_toast(cat_box, "Crunch crunch crunch... zoom!");
        bag_state = 2; snack_run = 1;
        cat_state = CS_SNACKRISE; cat_t0 = (float)now; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0;
    } else {
        room_toast(cat_box, "Crunch crunch crunch. Purrrr.");
        bag_state = 0; dirty_addr(&r_bag);
    }
    cat_dirty();
}

/* move the walking cat toward (walk_tx, walk_ty); returns 1 on arrival */
static int walk_step(double dt)
{
    float dx = walk_tx - walk_x, dy = walk_ty - walk_y, d = sqrtf(dx * dx + dy * dy), vmax = walk_vmax;
    if (d < 1.0f) { walk_x = walk_tx; walk_y = walk_ty; walk_v = 0; return 1; }
    walk_v += (float)dt * 160; if (walk_v > vmax) walk_v = vmax;
    if (walk_v > d * 3 + 18) walk_v = d * 3 + 18;
    {
        float st = walk_v * (float)dt;
        if (st > d) st = d;
        walk_dx = dx / d; walk_dy = dy / d;
        walk_x += walk_dx * st; walk_y += walk_dy * st; walk_dist += st;
    }
    return 0;
}


/* ================================================================ init ==== */
void props_init(void)
{
    int i;
    char nm[24];
    for (i = 0; i < NORN; i++) {
        sprintf(nm, "o_%s", orn_def[i].name); orn_spr[i] = dat_get(nm);
        sprintf(nm, "ob_%s", orn_def[i].name); orn_bg[i] = dat_get(nm);
        sprintf(nm, "h_%s", orn_def[i].name); orn_r[i] = dat_hot(nm);
        orn_t[i] = -100;
    }
    for (i = 0; i < NWALL; i++) {
        sprintf(nm, "w_%s", wall_names[i]); wall_spr[i] = dat_get(nm);
        wall_state[i] = W_WALL;
        wall_pose(i, 0);
    }
    for (i = 0; i < 4; i++) { sprintf(nm, "cat_%d", i); cat_frame[i] = dat_get(nm); }
    cat_bg = dat_get("cat_bg");
    cat_box = dat_hot("cat_box");
    cat_eye[0] = dat_hot("cat_eye0"); cat_eye[1] = dat_hot("cat_eye1");
    cat_paw = dat_hot("cat_paw");
    for (i = 0; i < 4; i++) { sprintf(nm, "cat_fur%d", i); fur[i] = dat_hot(nm).x; }
    c_white = pal_nearest(235, 228, 215); c_eye = pal_nearest(190, 200, 60); c_pupil = PAL_BLACK; c_nose = pal_nearest(220, 140, 140);
    c_undies = pal_nearest(214, 206, 188); c_band = pal_nearest(178, 40, 44); c_shade = pal_nearest(120, 112, 102);
    r_gift3 = dat_hot("h_gift3");
    {   /* The present with the game in it stands in front of this one, and their hotspots
           overlap: only the part of this box showing above it answers to a click. */
        Rect g2 = dat_hot("h_gift2");
        if (g2.y > r_gift3.y && g2.y < r_gift3.y + r_gift3.h) r_gift3.h = g2.y - r_gift3.y;
    }
    r_present = dat_hot("h_gift0");
    for (i = 0; i < 8; i++) {
        sprintf(nm, "cw_%d", i); if ((cw_art[ncw] = dat_find(nm)) != NULL) ncw++;
        sprintf(nm, "cc_%d", i); if ((cc_art[ncc] = dat_find(nm)) != NULL) ncc++;
        sprintf(nm, "cr_%d", i); if ((cr_art[ncr] = dat_find(nm)) != NULL) ncr++;
        sprintf(nm, "cl_%d", i); if ((cl_art[ncl] = dat_find(nm)) != NULL) ncl++;
        sprintf(nm, "cf_%d", i); if ((cf_art[ncf] = dat_find(nm)) != NULL) ncf++;
        sprintf(nm, "cb_%d", i); if ((cb_art[ncb] = dat_find(nm)) != NULL) ncb++;
    }
    for (i = 0; i < NWALL; i++) {
        img_spr[i] = wall_spr[i]; slot_img[i] = i;
        sprintf(nm, "repl_%s", wall_names[i]); repl[i] = dat_find(nm) != NULL;
    }
    xp_art[0] = dat_find("w_photoa"); if (!xp_art[0]) xp_art[0] = dat_find("w_kitten");
    xp_art[1] = dat_find("w_photob"); if (!xp_art[1]) xp_art[1] = dat_find("lt_polaroid");
    if (!xp_art[1]) xp_art[1] = xp_art[0];
    img_spr[7] = dat_find("w_kitten");
    img_spr[8] = dat_find("w_photoa");   /* Santa Mario */
    img_spr[9] = dat_find("w_photob");   /* Peach Claus */
    spare_count = spare_pos = 0;
    if (img_spr[7]) spare_img[spare_count++] = 7;
    /* Hang the polaroids immediately, keeping the old cards in the queue. */
    if (img_spr[8]) { spare_img[spare_count++] = slot_img[1]; slot_img[1] = 8; }
    if (img_spr[9]) { spare_img[spare_count++] = slot_img[2]; slot_img[2] = 9; }
    stash_img = spare_count ? spare_img[0] : -1;
    star_tint_init();
    treestar = dat_find("treestar");
    if (treestar) { r_tstar.x = treestar->x; r_tstar.y = treestar->y; r_tstar.w = treestar->w; r_tstar.h = treestar->h; }
    stand_art = dat_find("cat_standp");
    present_art = dat_find("present_open"); bag_art = dat_find("snackbag");
    r_bag.w = 22; r_bag.h = 26; r_bag.x = r_present.x + r_present.w / 2 - 11; r_bag.y = r_present.y - 18;
}

/* ============================================================== update ==== */
void props_update(double t, double dt)
{
    int i, n;
    (void)dt;
    for (i = 0; i < NORN; i++)
        if (orn_t[i] > -50) {
            Rect r = orn_area(i);
            dirty_addr(&r);
            if (t - orn_t[i] > orn_def[i].dur + 0.1) orn_t[i] = -100;
        }
    for (i = 0; i < NWALL; i++) {
        if (wall_state[i] == W_FALL || wall_state[i] == W_BACK) {
            Rect a = wall_rect(i), b;
            wall_pose(i, t);
            b = wall_rect(i);
            dirty_addr(&a); dirty_addr(&b);
            if (wall_state[i] == W_FALL && t - wall_t[i] > 1.9) { wall_state[i] = W_FLOOR; audio_sfx(i == 6 ? SFX_CLUNK : SFX_CLICK); }
            if (wall_state[i] == W_BACK && t - wall_t[i] > 0.9) {
                wall_state[i] = W_WALL; wall_pose(i, t); b = wall_rect(i); dirty_addr(&b);
            }
        }
    }
    n = floor_count();

    /* the cat */
    {
        int want_eyes = 0, frame;
        float period = n >= 1 && !content ? 2.0f : 3.2f;
        int overlay = deck_is_open() || rack_is_open() || games_is_open();
        if (cat_state != CS_SLEEP && cat_state != CS_GUARD && cat_state != CS_INBOX) { Rect wr = walk_rect(); dirty_addr(&wr); cat_dirty(); }
        walk_vmax = snack_run ? 170 : 75;
        { int k; for (k = 0; k < 2; k++) if (xp_state[k] == XP_BACK) { Rect q = xp_rect(k, t); q.x -= 12; q.y -= 12; q.w += 24; q.h += 24; dirty_addr(&q); if (t - xp_t[k] > 0.9) xp_state[k] = XP_WALL; } }
        switch (cat_state) {
        case CS_SLEEP:
            if (!overlay && rect_hit(&r_present, mouse.x, mouse.y) && !present_open) want_eyes = 1;
            if (!overlay && present_open && rect_hit(&r_bag, mouse.x, mouse.y)) want_eyes = 2;
            if (room_window_open()) want_eyes = 1;          /* a cold draught: she wakes while the window is open */
            if (bag_state == 1) want_eyes = 1;              /* guarding her snacks, wide awake */
            if (!content && n >= 3) want_eyes = ((int)(t * 0.7) % 4) ? 1 : 0;
            if (!content && n >= 5) want_eyes = 1;
            if (n == NWALL && !content) {
                cat_state = CS_RISE; cat_t0 = (float)t; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0;
                audio_sfx(SFX_PURR); room_toast(cat_box, "Mrrrp?");
                cat_dirty();
            }
            {                                 /* a few Zzz's drift up now and then while she sleeps */
                static double next_z = 20;
                if (!n && !room_window_open() && t > next_z) { room_zzz(); next_z = t + 35 + (rand() % 30); }
            }
            frame = (int)(fmod(t, period) / period * 4);
            frame = frame == 3 ? 1 : frame;
            if (!content && n >= 1 && n < 3 && fmod(t, 5.0) < 0.15) frame = 3;
            if (frame != last_breath || want_eyes != eyes_mode) { last_breath = frame; eyes_mode = want_eyes; cat_dirty(); }
            break;
        case CS_RISE:
            if (t - cat_t0 > (ncr ? ncr * 0.28 : 0.6)) {
                int best = -1; float bd = 1e9f;
                for (i = 0; i < 6; i++) if (wall_state[i] == W_FLOOR) {
                    float d = fabsf(floor_spot[i][0] - walk_x) + fabsf(floor_spot[i][1] - walk_y);
                    if (d < bd) { bd = d; best = i; }
                }
                carried = best < 0 ? 0 : best;
                walk_tx = floor_spot[carried][0] - 38.0f * (floor_spot[carried][0] > walk_x ? 1 : -1);
                walk_ty = floor_spot[carried][1] + 2.0f;
                walk_face = walk_tx > walk_x ? 1 : -1; walk_v = 0;
                cat_state = CS_TO_CARD;
            }
            break;
        case CS_TO_CARD: case CS_EXIT: case CS_RETURN:
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            if (walk_step(dt)) {
                if (cat_state == CS_TO_CARD) { cat_state = CS_PICK; cat_t0 = (float)t; walk_face = floor_spot[carried][0] > walk_x ? 1 : -1; }
                else if (cat_state == CS_EXIT) { cat_state = CS_AWAY; cat_t0 = (float)t; }
                else { cat_state = CS_CIRCLE; cat_t0 = (float)t; walk_dist = 0; }
            }
            break;
        case CS_PICK:
            if (t - cat_t0 > 0.6) {
                Rect r = wall_rect(carried);
                carried_img = slot_img[carried];
                wall_state[carried] = W_CARRIED; dirty_addr(&r);
                audio_sfx(SFX_CLICK);
                walk_tx = SCR_W + 110; walk_ty = spot_y() + 6; walk_face = 1; walk_v = 0; cat_state = CS_EXIT;
            }
            break;
        case CS_AWAY:
            if (t - cat_t0 > 2.8) {
                if (snack_run) xp_state[snack_runs] = XP_CARRIED;
                cat_state = CS_RETURN; walk_face = -1; walk_v = 0;
                walk_x = SCR_W + 110; walk_y = spot_y() + 6;
                walk_tx = spot_x() + 34; walk_ty = spot_y();
            }
            break;
        case CS_CIRCLE: {
            /* one lap round her spot before settling, ending facing right */
            float u = (float)((t - cat_t0) / 2.6), a, nx, ny, R = 34, Ry = 11;
            if (u >= 1) { cat_state = CS_LIEDOWN; cat_t0 = (float)t; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1; break; }
            a = u * 6.2832f;
            nx = spot_x() + R * cosf(a); ny = spot_y() + Ry * sinf(a);
            walk_dx = nx - walk_x; walk_dy = ny - walk_y;
            { float l = sqrtf(walk_dx * walk_dx + walk_dy * walk_dy) + 1e-3f; walk_dist += l; walk_dx /= l; walk_dy /= l; }
            walk_x = nx; walk_y = ny;
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            break; }
        case CS_LIEDOWN:
            if (snack_run && t - cat_t0 > (ncl ? ncl * 0.3 : 0.5)) {      /* back from her run with a photo */
                Rect r = walk_rect();
                xguard = snack_runs; xp_state[xguard] = XP_FLOOR; snack_runs++; snack_run = 0;
                bag_state = 0; dirty_addr(&r_bag);                          /* there is more in the bag */
                cat_state = CS_GUARD; eyes_mode = 1;
                dirty_addr(&r); cat_dirty(); r = xp_rect(xguard, t); dirty_addr(&r);
                room_toast(cat_box, "She brought you something.");
                break;
            }
            if (t - cat_t0 > (ncl ? ncl * 0.3 : 0.5)) {
                Rect r = walk_rect();
                guarded = carried; carried = -1;
                if (stash_img >= 0) {
                    slot_img[guarded] = stash_img;
                    spare_img[spare_pos] = carried_img;
                    spare_pos = (spare_pos + 1) % spare_count;
                    stash_img = spare_img[spare_pos];
                }
                wall_state[guarded] = W_FLOOR; wall_pose(guarded, t);
                cat_state = CS_GUARD; eyes_mode = 1;
                dirty_addr(&r); cat_dirty(); r = wall_rect(guarded); dirty_addr(&r);
                room_toast(cat_box, "Mine now.");
            }
            break;
        case CS_GUARD: {
            int fr = (int)(fmod(t, 3.2) / 3.2 * 4); fr = fr == 3 ? 1 : fr;
            if (fr != last_breath) { last_breath = fr; cat_dirty(); }
            break; }
        case CS_SNACKRISE:
            if (t - cat_t0 > (ncr ? ncr * 0.28 : 0.6)) { cat_state = CS_ZOOM; cat_t0 = (float)t; walk_dist = 0; }
            break;
        case CS_ZOOM: {                     /* two fast laps of the rug, then out of the room */
            float u = (float)((t - cat_t0) / 2.4), a, nx, ny;
            if (u >= 1) { walk_tx = SCR_W + 110; walk_ty = spot_y() + 6; walk_face = 1; walk_v = 60; cat_state = CS_EXIT; break; }
            a = u * 2 * 6.2832f;
            nx = spot_x() + 96 * cosf(a); ny = spot_y() + 4 + 20 * sinf(a);
            walk_dx = nx - walk_x; walk_dy = ny - walk_y;
            { float l = sqrtf(walk_dx * walk_dx + walk_dy * walk_dy) + 1e-3f; walk_dist += l; walk_dx /= l; walk_dy /= l; }
            walk_x = nx; walk_y = ny;
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            break; }
        case CS_BOXRISE:                    /* up from the rug, then over to the box */
            if (t - cat_t0 > (ncr ? ncr * 0.28 : 0.6)) {
                Rect b = box_in();
                walk_tx = b.x + b.w / 2.0f; walk_ty = (float)(b.y + b.h + 4); walk_v = 0; walk_face = 1;
                cat_state = CS_TOBOX;
            }
            break;
        case CS_TOBOX: case CS_OUTBOX:
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            if (walk_step(dt)) {
                Rect wr = walk_rect(); dirty_addr(&wr);
                if (cat_state == CS_TOBOX) {
                    Rect b = box_in(); cat_state = CS_INBOX; eyes_mode = 0; audio_sfx(SFX_PURR); room_toast(b, "If it fits, she sits."); dirty_addr(&b);
                    if (undies_state == 1) {        /* she takes them in with her and drops them by her side */
                        Rect u;
                        und_x = (float)(b.x + 26); und_y = (float)(b.y + b.h - 18);
                        u = undies_rect(); dirty_addr(&u);
                    }
                }
                else { cat_state = CS_BOXLIE; cat_t0 = (float)t; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1; }
            }
            break;
        case CS_INBOX: {
            int fr = (int)(fmod(t, 3.2) / 3.2 * 4); fr = fr == 3 ? 1 : fr;
            if (fr != last_breath) { Rect b = box_in(); last_breath = fr; dirty_addr(&b); }
            if (n == NWALL && !content) props_cat_box(0);          /* every picture is down: she comes out to deal with it */
            break; }
        case CS_BOXLIE:
            if (t - cat_t0 > (ncl ? ncl * 0.3 : 0.5)) { Rect wr = walk_rect(); cat_state = CS_SLEEP; eyes_mode = 0; dirty_addr(&wr); cat_dirty(); }
            break;
        }
    }
    {   static int held = 0;        /* rub out where they were lying the moment she lifts them */
        int now_held = undies_carried();
        if (now_held != held) { Rect u = undies_rect(); dirty_addr(&u); u.x = (int)und_x - 25; u.y = (int)und_y - 20; u.w = 50; u.h = 40; dirty_addr(&u); held = now_held; }
    }
    if (undies_carried()) {         /* she keeps hold of them, and they go down where she stops */
        und_x = walk_x + walk_face * 30; und_y = walk_y + 2;
        if (und_x < 40) und_x = 40;
        if (und_x > SCR_W - 40) und_x = (float)(SCR_W - 40);
    }
    if (t - hearts_t < 2.6) { Rect r = cat_box; r.y -= 60; r.h = 70; dirty_addr(&r); }
    if (star_mode && treestar) dirty_addr(&r_tstar);
}

/* ================================================================ draw ==== */
void props_draw(const Rect *clip, int layer)
{
    double now = now_seconds();
    int i;
    gfx_clip(clip);
    if (layer == 0) {
        for (i = 0; i < NWALL; i++) {
            /* the wall behind is plain painted wall: whatever hangs in a slot is drawn on top */
            if (wall_state[i] == W_WALL) gfx_blit_xform(SPR(i), (int)wx_[i], (int)wy_[i], 0, 1, 1);
        }
        for (i = 0; i < NORN; i++) orn_draw(i, now);
        if (treestar) {
            int ex, ey, ew, eh;
            if (star_mode) gfx_blit_remap(treestar, treestar->x, treestar->y, tint[(int)(now / 0.07) % 6]);
            else gfx_blit(treestar, treestar->x, treestar->y);
            /* two horizontal lines for eyes, the way a star with a face has them */
            ew = r_tstar.w / 6; if (ew < 3) ew = 3;
            eh = r_tstar.h / 16; if (eh < 2) eh = 2;
            ex = r_tstar.x + r_tstar.w / 2;
            ey = r_tstar.y + r_tstar.h / 2;
            gfx_fill(ex - ew - ew * 2 / 3, ey, ew, eh, PAL_BLACK);
            gfx_fill(ex + ew * 2 / 3, ey, ew, eh, PAL_BLACK);
        }
        /* snack present */
        if (present_open && present_art) {
            gfx_blit(present_art, present_art->x, present_art->y);
            if (bag_art && bag_state == 0) gfx_blit(bag_art, bag_art->x, bag_art->y);
        } else if (present_open && bag_state == 0 && rect_overlap(clip, &r_bag)) {
            int bx = r_bag.x, by = r_bag.y;
            gfx_fill(r_present.x + 6, r_present.y + 2, r_present.w - 12, 6, PAL_BLACK);
            gfx_fill(bx + 2, by + 4, 18, 20, pal_nearest(60, 120, 200));
            gfx_fill(bx + 2, by + 2, 18, 3, pal_nearest(200, 200, 210));
            gfx_fill(bx + 5, by + 11, 12, 6, PAL_YELLOW);
            gfx_line(bx + 6, by + 14, bx + 14, by + 14, PAL_RED); gfx_line(bx + 14, by + 14, bx + 16, by + 12, PAL_RED); gfx_line(bx + 14, by + 14, bx + 16, by + 16, PAL_RED);
            gfx_text8(bx - 4, by - 9, "YUM", PAL_WHITE);
        }
        /* floor items (under the cat) */
        for (i = 0; i < NWALL; i++)
            if (wall_state[i] == W_FLOOR) {
                Rect r = wall_rect(i);
                if (rect_overlap(clip, &r)) gfx_blit_xform(SPR(i), (int)wx_[i], (int)wy_[i], wa_[i], 1, wsy_[i]);
            }
        /* the cat in her spot */
        {
            Rect cb = cat_box; cb.y -= 6; cb.h += 10;
            if (rect_overlap(clip, &cb)) {
                if (cat_state == CS_SLEEP || cat_state == CS_GUARD) {
                    const Asset *f = cat_frame[last_breath < 0 ? 0 : last_breath];
                    /* She keeps whatever breathing frame she is on and simply opens her eyes:
                       the painted head-turn pose is a differently drawn cat and froze her. */
                    gfx_blit_opaque(cat_bg, cat_bg->x, cat_bg->y);
                    gfx_blit(f, f->x, f->y);
                    if (eyes_mode || cat_state == CS_GUARD) draw_eyes(eyes_mode == 2);
                    if (undies_state == 2) { Rect u = undies_rect(); draw_undies_worn(u.x + u.w / 2, u.y + u.h / 2, UND_W, 1, 0); }
                } else gfx_blit_opaque(cat_bg, cat_bg->x, cat_bg->y);
            }
        }
        {   /* photos she has brought: on the wall, or under her paw */
            int k;
            for (k = 0; k < 2; k++)
                if (xp_art[k] && (xp_state[k] == XP_WALL || xp_state[k] == XP_FLOOR)) {
                    float x, y, a, sy;
                    xp_pose(k, now, &x, &y, &a, &sy);
                    gfx_blit_xform(xp_art[k], (int)x, (int)y, a, 1, sy);
                    if (xp_state[k] == XP_WALL) { gfx_fill((int)x - 1, (int)y - xp_art[k]->h / 2 + 2, 3, 3, PAL_RED); }      /* a tack */
                    else draw_paw(cat_paw.x + 12, cat_paw.y + 6);
                }
        }
        if (undies_state == 1 && !undies_carried() && cat_state != CS_INBOX) {      /* lying where she left them */
            Rect u = undies_rect();
            if (rect_overlap(clip, &u)) draw_undies_floor((int)und_x, (int)und_y, UND_W);
        }
        if (bag_state == 1 && cat_state == CS_SLEEP) {      /* her snacks, on the floor, a paw on them */
            Rect q = bag_floor_rect();
            if (bag_art) gfx_blit(bag_art, q.x, q.y);
            else { gfx_fill(q.x + 2, q.y + 4, 18, 20, pal_nearest(60, 120, 200)); gfx_fill(q.x + 5, q.y + 11, 12, 6, PAL_YELLOW); }
        }
        if (cat_state == CS_GUARD && guarded >= 0) {
            Rect r = wall_rect(guarded);
            if (rect_overlap(clip, &r)) {
                gfx_blit_xform(SPR(guarded), (int)wx_[guarded], (int)wy_[guarded], wa_[guarded], 1, wsy_[guarded]);
                draw_paw(cat_paw.x + 12, cat_paw.y + 6);
            }
        }
    } else {
        for (i = 0; i < NWALL; i++)
            if (wall_state[i] == W_FALL || wall_state[i] == W_BACK) gfx_blit_xform(SPR(i), (int)wx_[i], (int)wy_[i], wa_[i], 1, wsy_[i]);
        if (cat_state == CS_INBOX) {            /* curled up in the box (its near flap is drawn over her afterwards) */
            Rect b = box_in();
            const Asset *f = cat_frame[last_breath < 0 ? 0 : last_breath];
            int ox = (b.x + b.w / 2) - (cat_box.x + cat_box.w / 2), oy = (b.y + b.h) - (cat_box.y + cat_box.h);
            gfx_blit(f, f->x + ox, f->y + oy);
            if (undies_state == 2) draw_undies_worn(cat_box.x + cat_box.w * 28 / 100 + ox, cat_box.y + cat_box.h * 60 / 100 + oy, UND_W, 1, 0);
            else if (undies_state == 1) draw_undies_floor((int)und_x, (int)und_y, UND_W);     /* she brought them in with her */
        }
        if (cat_state == CS_TOBOX || cat_state == CS_OUTBOX || cat_state == CS_ZOOM) draw_walk_cat((int)walk_x, (int)walk_y, walk_face, 1, -1);
        {   int k;
            for (k = 0; k < 2; k++) if (xp_art[k] && xp_state[k] == XP_BACK) { float x, y, a, sy; xp_pose(k, now, &x, &y, &a, &sy); gfx_blit_xform(xp_art[k], (int)x, (int)y, a, 1, sy); }
        }
        if (cat_state == CS_RISE || cat_state == CS_LIEDOWN || cat_state == CS_BOXRISE || cat_state == CS_BOXLIE || cat_state == CS_SNACKRISE) {
            int rising = cat_state == CS_RISE || cat_state == CS_BOXRISE || cat_state == CS_SNACKRISE;
            const Asset **set = rising ? cr_art : cl_art;
            int n = rising ? ncr : ncl;
            float per = rising ? 0.28f : 0.3f;
            if (n) {
                int k = (int)((now - cat_t0) / per); if (k >= n) k = n - 1;
                gfx_blit_xform(set[k], (int)spot_x(), (int)spot_y(), 0, 1, 1);
                if (undies_state == 2) undies_on(set[k], (int)spot_x(), (int)spot_y(), 1, 0);
                else if (undies_carried()) undies_in_mouth(set[k], (int)spot_x(), (int)spot_y(), 1);
            } else draw_walk_cat((int)walk_x, (int)walk_y, 1, 0, -1);
        } else if (cat_state >= CS_TO_CARD && cat_state <= CS_CIRCLE && cat_state != CS_AWAY) {
            float ph = cat_state == CS_PICK ? 0 : 1;
            int carry = (cat_state == CS_EXIT) ? carried_img : (cat_state == CS_RETURN || cat_state == CS_CIRCLE) ? (stash_img >= 0 ? stash_img : carried_img) : -1;
            if (snack_run) carry = cat_state == CS_EXIT ? -1 : (carry < 0 ? 0 : carry);      /* out with nothing, back with a photo */
            draw_walk_cat((int)walk_x, (int)walk_y, walk_face, ph, carry);
        }
        if (now - hearts_t < 2.6) {
            int k;
            for (k = 0; k < 4; k++) {
                float a = (float)(now - hearts_t) - k * 0.3f;
                int hx = cat_eye[1].x + (k - 2) * 10, hy = cat_box.y - (int)(a * 24);
                if (a < 0 || a > 2) continue;
                gfx_fill(hx, hy, 2, 2, PAL_RED); gfx_fill(hx + 3, hy, 2, 2, PAL_RED); gfx_fill(hx, hy + 1, 5, 2, PAL_RED);
                gfx_fill(hx + 1, hy + 3, 3, 1, PAL_RED); gfx_pixel(hx + 2, hy + 4, PAL_RED);
            }
        }
    }
}

/* =============================================================== input ==== */
int props_click(int x, int y)
{
    double now = now_seconds();
    int i;
    /* items on the floor go back up */
    for (i = 0; i < NWALL; i++)
        if (wall_state[i] == W_FLOOR) {
            const Asset *a = SPR(i);
            Rect r; r.w = a->w; r.h = a->h / 2 + 6; r.x = (int)wx_[i] - r.w / 2; r.y = (int)wy_[i] - r.h / 2;
            if (rect_hit(&r, x, y)) {
                wall_state[i] = W_BACK; wall_t[i] = (float)now; audio_sfx(SFX_WHOOSH);
                if (i == guarded) {
                    guarded = -1; cat_state = CS_SLEEP; content = 1; eyes_mode = 0;
                    cat_dirty(); room_toast(cat_box, "...zzz");
                }
                return 1;
            }
        }
    for (i = 0; i < NWALL; i++)
        if (wall_state[i] == W_WALL) {
            Rect r = dat_hot(i == 6 ? "h_frame" : (const char *[]){"h_card0", "h_card1", "h_card2", "h_card3", "h_card4", "h_card5"}[i]);
            if (rect_hit(&r, x, y)) {
                if (cat_state != CS_SLEEP && cat_state != CS_GUARD) return 1;
                wall_state[i] = W_FALL; wall_t[i] = (float)now; content = 0;
                audio_sfx(i == 6 ? SFX_RATTLE : SFX_WHOOSH);
                room_toast(r, photo_msgs[i] && slot_img[i] == i ? photo_msgs[i] : img_msgs[slot_img[i]]);
                { Rect wr2 = wall_rect(i); dirty_addr(&wr2); }
                return 1;
            }
        }
    if (treestar && rect_hit(&r_tstar, x, y)) {
        /* One toggle, and it leaves the music alone: it used to force the tape to a fixed
           150 beats a minute, which sped some songs up and slowed others down. */
        star_mode = !star_mode;
        room_star_mode(star_mode);
        audio_sfx(SFX_CHIME);
        room_toast(r_tstar, star_mode ? "Star power on!" : "Star power off.");
        dirty_addr(&r_tstar);
        return 1;
    }
    for (i = 0; i < NORN; i++)
        if (rect_hit(&orn_r[i], x, y)) {
            if (orn_t[i] > -50) return 1;
            orn_t[i] = (float)now;
            audio_sfx(orn_def[i].sfx);
            if (orn_def[i].fx == FX_GLOW || orn_def[i].fx == FX_SPIN) room_sparkle(orn_r[i]);
            return 1;
        }
    if (rect_hit(&r_present, x, y) && !present_open) {
        present_open = 1; audio_sfx(SFX_RATTLE);
        { Rect r = r_bag; r.y -= 12; r.h += 12; dirty_addr(&r); dirty_addr(&r_present); }
        /* the bag does not wait to be fished out of the box: it goes straight to the floor */
        if (bag_to_floor()) room_toast(cat_box, "Kitty Krunch! It lands on the carpet by her. Click it.");
        else room_toast(r_present, "A bag of Kitty Krunch! (click it)");
        return 1;
    }
    {   /* a photo she is guarding goes up on the wall; one on the wall says what it is */
        int k;
        for (k = 0; k < 2; k++) {
            Rect q = xp_rect(k, now);
            if (xp_state[k] == XP_FLOOR && cat_state == CS_GUARD && xguard == k && rect_hit(&q, x, y)) {
                xp_state[k] = XP_BACK; xp_t[k] = (float)now; xguard = -1;
                cat_state = CS_SLEEP; content = 1; eyes_mode = 0;
                audio_sfx(SFX_WHOOSH); cat_dirty(); dirty_addr(&q);
                room_toast(cat_box, "Up on the wall it goes.");
                return 1;
            }
            if (xp_state[k] == XP_WALL && rect_hit(&q, x, y)) {
                room_toast(q, dat_find("w_photoa") ? (k ? "Peach Claus!" : "Santa Mario!") : "A present from the cat.");
                audio_sfx(SFX_CLICK);
                return 1;
            }
        }
    }
    if (rect_hit(&r_gift3, x, y) && undies_state == 0) {        /* the present nobody wanted to open */
        Rect u;
        undies_state = 1;
        und_x = (float)(cat_box.x + cat_box.w / 3); und_y = (float)(cat_box.y + cat_box.h + 18);
        u = undies_rect();
        audio_sfx(SFX_RATTLE);
        room_toast(r_gift3, "A pair of underwear. Thanks, Aunt Mei.");
        dirty_addr(&r_gift3); dirty_addr(&u);
        return 1;
    }
    if (undies_state) {                             /* on the carpet she puts them on; on her they come off */
        Rect u = undies_rect();
        if (rect_hit(&u, x, y)) {
            Rect v;
            if (undies_state == 1) {
                undies_state = 2; audio_sfx(SFX_PURR); hearts_t = (float)now;
                { Rect w = walk_rect(); dirty_addr(&w); }
                room_toast(cat_box, "She is wearing them. She has no comment.");
            } else {
                undies_state = 1; audio_sfx(SFX_WHOOSH);
                if (cat_state == CS_SLEEP || cat_state == CS_GUARD) {
                    und_x = (float)(cat_box.x + cat_box.w / 3); und_y = (float)(cat_box.y + cat_box.h + 18);
                } else { und_x = walk_x + walk_face * 30; und_y = walk_y + 2; }
                room_toast(cat_box, "She wriggles out of them. Enough of that.");
            }
            v = undies_rect(); dirty_addr(&u); dirty_addr(&v); cat_dirty();
            return 1;
        }
    }
    if (bag_state == 1) {                           /* the bag under her paw: feed her */
        Rect q = bag_floor_rect();
        if (rect_hit(&q, x, y) || rect_hit(&cat_box, x, y)) { snack_feed(now); return 1; }
    }
    if (present_open && bag_state == 0 && rect_hit(&r_bag, x, y)) {
        if (bag_to_floor()) {                                   /* the bag goes down to the cat */
            audio_sfx(SFX_RATTLE);
            room_toast(cat_box, "The bag is on the carpet. Click it to feed her.");
        } else if (cat_state == CS_SLEEP) {
            hearts_t = (float)now; audio_sfx(SFX_PURR);
            room_toast(cat_box, "Crunch crunch crunch. Purrrr.");
        }
        return 1;
    }
    if (rect_hit(&cat_box, x, y)) {
        if (cat_state == CS_INBOX) { props_cat_box(0); room_toast(cat_box, "Here, kitty."); return 1; }      /* called back to her rug */
        if (cat_state == CS_SLEEP) { room_pet(); return 1; }
        if (cat_state == CS_GUARD) { room_toast(cat_box, "She keeps an eye on it."); return 1; }
        return 1;
    }
    return 0;
}

static int props_hover2(int x, int y);
int props_hover(int x, int y)
{
    if (treestar && rect_hit(&r_tstar, x, y)) return 1;
    return props_hover2(x, y);
}
static int props_hover2(int x, int y)
{
    int i;
    for (i = 0; i < NORN; i++) if (rect_hit(&orn_r[i], x, y)) return 1;
    for (i = 0; i < NWALL; i++)
        if (wall_state[i] == W_FLOOR) {
            const Asset *a = SPR(i);
            Rect r; r.w = a->w; r.h = a->h / 2 + 6; r.x = (int)wx_[i] - r.w / 2; r.y = (int)wy_[i] - r.h / 2;
            if (rect_hit(&r, x, y)) return 1;
        }
    if (present_open && rect_hit(&r_bag, x, y)) return 1;
    if (undies_state == 0 && rect_hit(&r_gift3, x, y)) return 1;
    if (undies_state) { Rect u = undies_rect(); if (rect_hit(&u, x, y)) return 1; }
    { int k; double nw = now_seconds(); for (k = 0; k < 2; k++) { Rect q = xp_rect(k, nw); if ((xp_state[k] == XP_WALL || xp_state[k] == XP_FLOOR) && rect_hit(&q, x, y)) return 1; } }
    if (rect_hit(&r_present, x, y) || rect_hit(&cat_box, x, y)) return 1;
    return 0;
}
