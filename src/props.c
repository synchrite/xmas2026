/* Animated room props: the breathing cat and her moods, wall cards and the
 * picture that fall to the floor, tree ornaments with their own tricks, and
 * the present that hides a bag of cat snacks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"
#include "catgait.h"


int pal_nearest(int r, int g, int b)
{
    /* the same few colours are asked for on every redraw: remember the answers */
    static unsigned key[128]; static unsigned char val[128];
    unsigned k = ((unsigned)(r & 255) << 16 | (unsigned)(g & 255) << 8 | (unsigned)(b & 255)) + 1;
    unsigned char *hit = &val[(k * 2654435761u) >> 25];
    int i, best = PAL_GEN0, bd = 1 << 30;
    if (key[hit - val] == k) return *hit;
    for (i = PAL_GEN0; i < 256; i++) {
        int dr = dat_palette[i * 3] - r, dg = dat_palette[i * 3 + 1] - g, db = dat_palette[i * 3 + 2] - b;
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    key[hit - val] = k; *hit = (unsigned char)best;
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
    if (fx == FX_EXPLODE) { r.x -= 32; r.y -= 32; r.w += 64; r.h += 88; }       /* the pieces fly wide, then drop */
    if (fx == FX_FALL) { r.h = FLOOR_Y + 30 - r.y; r.x -= 32; r.w += 64; }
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
enum { W_WALL, W_FALL, W_FLOOR, W_BACK, W_CARRIED, W_EMPTY };     /* W_EMPTY: a bare tack, waiting for its photo */
#define NWALL 7
static const char *wall_names[NWALL] = {"card0", "card1", "card2", "card3", "card4", "card5", "frame"};
#define NIMG 12
static const char *img_msgs[NIMG] = {
    "\"Season's Greetings!\"", "\"Merry Christmas!\"", "\"Ho Ho Ho!\"", "\"Peace on Earth\"",
    "\"Happy Holidays from Dandy Radio\"", "\"Joyeux Noel!\"", "The lake painting comes down with a crash!",
    "Her kitten picture! Where did she find that?", "Santa Mario", "Peach Claus",
    "Ruby the cardinal took this one herself.", "Hazel the squirrel, and a cookie."};      /* the visitors' photos (visitors.h) */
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
static unsigned char from_paw[NWALL];   /* on its way back up from under her paw, not from the floor */
static float wall_t[NWALL];
static float wx_[NWALL], wy_[NWALL], wa_[NWALL], wsy_[NWALL];   /* current pose (centre) */
static int guarded = -1, carried = -1, content = 0;
#define SPR(i) img_spr[slot_img[i]]

static void wall_pose(int i, double now)
{
    const Asset *a = wall_spr[i];
    float x0 = a->x + a->px, y0 = a->y + a->py, x1 = floor_spot[i][0], y1 = floor_spot[i][1];
    float t = (float)(now - wall_t[i]);
    if (guarded == i || (from_paw[i] && wall_state[i] == W_BACK)) { x1 = (float)dat_hot("cat_paw").x + 18; y1 = (float)dat_hot("cat_paw").y + 12; }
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

/* Santa Mario is one photo (owner, 22 December): his place on the garland is bare until the cat brings
   him on her first snack run and he is sent up; then he hangs there like any card */
static int mario_slot = -1;
static int wall_full(void)          /* how many slots have something to come down */
{
    int i, n = 0;
    for (i = 0; i < NWALL; i++) if (wall_state[i] != W_EMPTY) n++;
    return n;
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
       CS_SNACKRISE, CS_ZOOM,                                        /* fed: up, and a mad dash round the rug */
       CS_EAT,                                                       /* lying up on the rug with her head in the bag */
       CS_CHASERISE, CS_CHASE, CS_STARE, CS_CHASEHOME };             /* after a visitor (visitors.h), and home again */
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
   to it.  Clicked on the carpet she puts them on; clicked on her she wriggles out of them. */
static int undies_state = 0;        /* 0 still wrapped, 1 on the carpet, 2 in her mouth */
static int undies_run = 0;          /* she is doing laps with them */
static const Asset *undies_art = NULL;
static Rect r_gift3;
static const int UND_W = 26;        /* how wide they are lying on the carpet */
static int snack_run = 0, snack_runs = 0, xguard = -1;
static float walk_vmax = 75;
enum { XP_NONE, XP_CARRIED, XP_FLOOR, XP_BACK, XP_WALL };
static int xp_state[2];
static float xp_t[2];
static const Asset *xp_art[2];
static const float xp_wall[2][2] = {{312, 152}, {590, 140}}, xp_ang[2] = {-0.12f, 0.10f};
static Rect bag_floor_rect(void);
static float clampf01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void xp_pose(int k, double now, float *x, float *y, float *ang, float *sy);
static Rect xp_rect(int k, double now);

/* Open, but soft: an almond of warm amber under a heavy upper lid, a round dark pupil (a cat at ease,
   not a slit in a hard yellow box), and the smallest catch of firelight.  The owner found the old
   ones creepy. */
static void draw_eyes(int look)
{
    int i;
    for (i = 0; i < 2; i++) {
        Rect e = cat_eye[i];
        int cx = e.x + e.w / 2 + (look ? 1 : 0), y = e.y;
        gfx_fill(e.x + 1, y, e.w - 2, 1, fur[0]);                       /* the upper lid, sleepy */
        gfx_fill(e.x, y + 1, e.w, 2, c_eye);                            /* amber */
        gfx_fill(e.x, y + 1, 1, 2, fur[0]); gfx_fill(e.x + e.w - 1, y + 1, 1, 2, fur[0]);   /* almond corners */
        gfx_fill(cx - 1, y + 1, 2, 2, c_pupil);                         /* a round, soft pupil */
        gfx_pixel(cx - 1, y + 1, c_white);                              /* firelight in it */
        gfx_fill(e.x + 1, y + 3, e.w - 2, 1, fur[1]);                   /* the lower lid */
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
static void draw_undies(int cx, int cy, int w);
/* The briefs in her mouth on a drawn frame.  Her head is at the leading edge of the
   frame, about two thirds of the way up; walking away from us they are out of sight
   behind her. */
/* Her side-on walk and gallop are drawn by the program from the painted step cw_0 (catgait.c), a slice
   a pass while the room runs.  The feet are planted: she has to move exactly CG_WALK_PX / CG_RUN_PX a cycle. */
static int gait_on = 0;
static int is_gait(const Asset *a) { return gait_on && catgait_kind(a) == 1; }      /* a drawn side-on frame */
/* getting up and lying down take the drawn steps' time when she is drawn */
#define RISE_T (gait_on ? CG_RISE_N * CG_POSE_T : ncr ? ncr * 0.28 : 0.6)
#define LIE_T (gait_on ? CG_LIE_N * CG_POSE_T : ncl ? ncl * 0.3 : 0.5)
static void undies_on(const Asset *a, int x, int y, int face, int view)
{
    if (view == 2) return;                                  /* tail on: her head is away from us */
    if (view == 1) draw_undies(x, y - a->h * 2 / 5, 24);    /* head on: under her chin */
    else if (is_gait(a)) { int mx, my; catgait_mouth(a, &mx, &my); draw_undies(x + face * mx, y + my, 24); }    /* at her mouth */
    else draw_undies(x + face * (a->w * 2 / 5), y - a->h * 3 / 5, 24);
}
/* a photo held in her jaws on a drawn side-on frame: drawn before her, so her muzzle closes over its top */
static void held_in_jaws(const Asset *a, const Asset *c, int x, int y, int face)
{
    float mx, my, tl, sn, cs, ox = 3, oy = c->h * 0.45f * 0.40f;
    catgait_mouthf(a, &mx, &my, &tl); sn = sinf(tl); cs = cosf(tl);
    gfx_blit_xform(c, x + face * (int)(mx + ox * cs - oy * sn), y + (int)(my + ox * sn + oy * cs), face * (0.18f + tl), 0.45f, 0.45f);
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
        if (gait_on && ph == 0 && carrying < 0) { const Asset *s = catgait_stand(); if (s) a = s; }
        if (gait_on && ph != 0 && view) {               /* head-on or tail-on: drawn from cf_0 / cb_0 */
            const Asset *v = catgait_view(view == 2, (int)(walk_dist * CG_VIEW_N / CG_VIEW_PX));
            if (v) a = v;
        }
        if (set == cw_art && ph != 0 && gait_on) {      /* side on: the drawn gait, a gallop when she is dashing */
            const Asset *g = NULL;
            if (snack_run || cat_state == CS_ZOOM || cat_state == CS_CHASE || cat_state == CS_EXIT) g = catgait_get(1, (int)(walk_dist * CG_FRAMES / CG_RUN_PX));
            if (!g) g = catgait_get(0, (int)(walk_dist * CG_FRAMES / CG_WALK_PX));
            if (g) a = g;
        }
        {
            /* What she carries is held in her jaws: on a drawn side-on frame it hangs from the mouth of that frame,
               tipped with her head and bobbing with her stride, and is drawn first so her muzzle closes over its
               top.  Going away it is behind her head; coming towards us it hangs under her chin. */
            const Asset *c = carrying >= 100 ? xp_art[carrying - 100] : (carrying >= 0 && !ncc) ? img_spr[carrying] : NULL;
            int side = is_gait(a);
            if (side) {
                float mx, my, tl, sn, cs;
                catgait_mouthf(a, &mx, &my, &tl); sn = sinf(tl); cs = cosf(tl);
                if (c) held_in_jaws(a, c, x, y, face);
                if (undies_state == 2) draw_undies(x + face * (int)(mx + 2 * cs - 6 * sn), y + (int)(my + 2 * sn + 6 * cs), 24);
            } else if (view == 2 && c) gfx_blit_xform(c, x + face * 10, y - a->h + 22, face * 0.2f, 0.45f, 0.45f);
            gfx_blit_xform(a, x, y, 0, (float)face, 1);
            if (!side) {
                if (undies_state == 2) undies_on(a, x, y, face, view);
                if (c && view == 1) gfx_blit_xform(c, x + 2, y - a->h * 47 / 85 + (int)(c->h * 0.45f * 0.42f), 0.12f, 0.45f, 0.45f);    /* its top edge in her mouth, under the chin */
                else if (c && view == 0) gfx_blit_xform(c, x + face * (a->w / 2 - 6), y - a->h * 6 / 10, face * 0.5f, 0.45f, 0.45f);
            }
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

/* A pair of white briefs with a red waistband, drawn at (cx, cy) and w wide: on the carpet,
   or on the cat's hindquarters.  No sprite of her own, so every walking, rising and curled
   frame can wear them. */
static void draw_undies(int cx, int cy, int w)
{
    int h, x, y, band;
    if (w < 12) w = 12;
    if (undies_art) {                       /* the drawn pair */
        float k = w / (float)undies_art->w;
        gfx_blit_xform(undies_art, cx, cy, 0, k, k);
        return;
    }
    h = w * 5 / 9; x = cx - w / 2; y = cy - h / 2; band = h / 4 < 2 ? 2 : h / 4;
    fill_ellipse(cx, y + h / 2, w / 2, h / 2, c_undies);            /* the seat of them */
    gfx_fill(x + 1, y, w - 2, band, c_band);                        /* the waistband */
    gfx_fill(x + 1, y + band, w - 2, 1, c_shade);
    gfx_fill(cx - w / 6, y + band + 2, w / 3, 2, c_band);           /* a stripe, so they read at this size */
    fill_ellipse(cx, y + h, w / 6, 2, c_shade);                     /* the gap her legs come out of */
}

/* where the underwear is: on the carpet in front of her rug, or on her */
static Rect undies_rect(void)
{
    Rect q;
    if (undies_state == 2 && cat_state != CS_SLEEP && cat_state != CS_GUARD && cat_state != CS_EAT) {
        q.w = 30; q.h = 22;                 /* in her mouth, wherever she has got to */
        q.x = (int)walk_x - q.w / 2; q.y = (int)walk_y - 46;
        return q;
    }
    q.w = UND_W + 8; q.h = UND_W * 7 / 10 + 8;
    if (undies_state == 2) {               /* settled down again: right beside her */
        q.x = cat_box.x + cat_box.w * 3 / 4 - q.w / 2; q.y = cat_box.y + cat_box.h - q.h;
    } else { q.x = cat_box.x + cat_box.w / 2 - q.w / 2; q.y = cat_box.y + cat_box.h + 8; }
    return q;
}

/* What she covers while she is up: the real reach of her frames from their pivots, either way
   round, and a little more when something is in her mouth. */
static int reach_x = 2, reach_up = 2, reach_dn = 2;
static void reach_add(const Asset *a)
{
    int l, r;
    if (!a) return;
    l = a->px; r = a->w - a->px; if (r > l) l = r;
    if (l + 3 > reach_x) reach_x = l + 3;
    if (a->py + 2 > reach_up) reach_up = a->py + 2;
    if (a->h - a->py + 2 > reach_dn) reach_dn = a->h - a->py + 2;
}
static Rect walk_rect(void)
{
    Rect r;
    int x = reach_x + (carried >= 0 || snack_run || undies_state == 2 ? 18 : 0);
    r.x = (int)walk_x - x; r.y = (int)walk_y - reach_up; r.w = 2 * x; r.h = reach_up + reach_dn;
    return r;
}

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
int props_cat_box(int go)               /* 1: she goes (or comes back), 0: she will not */
{
    Rect b = box_in();
    if (!b.w) return 0;
    if (go && cat_state == CS_SLEEP && floor_count() == 0 && bag_state != 1) {      /* not while there is a bag of snacks under her paw */
        cat_state = CS_BOXRISE; cat_t0 = (float)now_seconds(); walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0;
        audio_sfx(SFX_PURR); cat_dirty();
        return 1;
    } else if (!go && cat_state == CS_INBOX) {
        cat_state = CS_OUTBOX; walk_x = b.x + b.w / 2.0f; walk_y = (float)(b.y + b.h + 4); walk_v = 0; walk_face = -1;
        walk_tx = spot_x() + 20; walk_ty = spot_y();
        dirty_addr(&b);
        return 1;
    }
    return 0;
}
static float spot_x(void) { return cat_box.x + cat_box.w / 2.0f; }
static float spot_y(void) { return (float)(cat_box.y + cat_box.h - 2); }

static Rect bag_floor_rect(void) { Rect q; q.w = 26; q.h = 30; q.x = cat_paw.x + 2; q.y = cat_paw.y - 16; return q; }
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
    float wx = xp_wall[k][0], wy = xp_wall[k][1], wa = xp_ang[k];
    if (k == 0 && mario_slot >= 0) { const Asset *a = wall_spr[mario_slot]; wx = (float)(a->x + a->px); wy = (float)(a->y + a->py); wa = 0; }
    if (xp_state[k] == XP_WALL) { *x = wx; *y = wy; *ang = wa; *sy = 1; }
    else if (xp_state[k] == XP_BACK) {
        p = (float)(now - xp_t[k]) / 0.9f; if (p > 1) p = 1;
        p = 1 - (1 - p) * (1 - p);
        *x = fx + (wx - fx) * p; *y = fy + (wy - fy) * p - 60 * sinf(p * 3.14159f);
        *ang = 0.3f * (1 - p) + (6.2832f + wa) * p; *sy = 0.5f + 0.5f * p;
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
/* ---- eating (24 December 2026) ----
   Fed, she comes up out of her curl into the sphinx, bats the bag over and puts her head down to it: a few bites,
   head up to chew, and again.  Then she is off round the rug (the first two feeds) or melts back into her curl.
   The poses are catgait.c's; the kibble is a few dots.  Everything is timed from cat_t0. */
#define EAT_IN (4 * CG_POSE_T)          /* curl, melting, sphinx, on the way down */
#define EAT_T 3.2f                      /* two rounds of bites and chewing */
#define EAT_ROUND 1.6f
#define EAT_BITES 1.04f                 /* of each round: head down, a bite every EAT_BITE_T */
#define EAT_BITE_T 0.26f
#define EAT_OUT (2 * CG_POSE_T)
static int eat_bite = -1;
static int snack_zoom(void) { return snack_runs < 2 && xp_art[snack_runs]; }        /* this feed sends her off for a photo */
static Rect eat_rect(void)              /* the bag, on its side in front of her, and the kibble (she herself is walk_rect) */
{
    Rect q; q.x = cat_paw.x - 6; q.y = cat_paw.y - 24; q.w = (int)spot_x() + 122 - q.x; q.h = (int)spot_y() + 10 - q.y;
    return q;
}
/* her frame u seconds in */
static const Asset *eat_frame(float u)
{
    const Asset *c = cat_frame[0];
    int k = (int)(u / CG_POSE_T);
    if (u < EAT_IN) return k < 3 ? catgait_rise(0, k, c, c->x - (int)spot_x(), c->y - (int)spot_y()) : catgait_eat(0);
    u -= EAT_IN;
    if (u < EAT_T) {
        float v = fmodf(u, EAT_ROUND);
        if (v < EAT_BITES) return catgait_eat(((int)(v * 2 / EAT_BITE_T) & 1) ? 2 : 1);
        return catgait_eat(((int)((v - EAT_BITES) / 0.14f) & 1) ? 0 : 3);
    }
    return u - EAT_T < CG_POSE_T ? catgait_eat(0) : catgait_rise(0, 2, NULL, 0, 0);
}
static void eat_step(double t)
{
    float u = (float)(t - cat_t0) - EAT_IN;
    if (u >= 0 && u < EAT_T) {                          /* a crunch at every bite */
        float v = fmodf(u, EAT_ROUND);
        int b = (int)(u / EAT_ROUND) * 16 + (v < EAT_BITES ? (int)(v / EAT_BITE_T) : 15);
        if (b != eat_bite) { eat_bite = b; if ((b & 15) != 15) audio_sfx(SFX_CHOMP); }
    }
    if (u < EAT_T + EAT_OUT) return;
    walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1;
    if (snack_zoom()) {                                 /* full of beans: on from the sphinx to the stretch, and away */
        bag_state = 2; snack_run = 1; cat_state = CS_SNACKRISE; cat_t0 = (float)t - 2 * CG_POSE_T;
        room_toast(cat_box, "...and zoom!");
    } else {                                            /* the sphinx melts back into the curl */
        bag_state = 0; dirty_addr(&r_bag);
        cat_state = CS_LIEDOWN; cat_t0 = (float)t - (CG_LIE_N - 3) * CG_POSE_T;
        audio_sfx(SFX_PURR);
    }
}
static void eat_draw(double now)
{
    float u = (float)(now - cat_t0), p, e, sx = spot_x(), sy = spot_y();
    const Asset *f;
    int i, n, mid = pal_nearest(206, 132, 62), dk = pal_nearest(70, 34, 18), lt = pal_nearest(250, 206, 130), gone = 0;
    Rect b = bag_floor_rect();
    if (u < 0) u = 0;
    p = clampf01(u / 0.45f); p = p * p * (3 - 2 * p);
    e = clampf01((u - EAT_IN - EAT_T) / EAT_OUT);       /* the last of it goes */
    if (bag_art && e < 1) {                             /* from under her paw it falls over in front of her, its mouth towards her */
        float x0 = b.x + bag_art->w / 2.0f, y0 = b.y + bag_art->h / 2.0f, x1 = sx + 96, y1 = sy - 10;
        float x = x0 + (x1 - x0) * p, y = y0 + (y1 - y0) * p - 9 * sinf(p * 3.14159f), an = -1.42f * p, k = 1 - e;
        float cx = bag_art->w / 2.0f - bag_art->px, cy = bag_art->h / 2.0f - bag_art->py, sn = sinf(an), cs = cosf(an);
        if (u > EAT_IN && u < EAT_IN + EAT_T) x += sinf(u * 24) * 0.8f;             /* it shakes as she roots about in it */
        gfx_blit_xform(bag_art, (int)(x - (cx * cs - cy * sn) * k), (int)(y - (cx * sn + cy * cs) * k), an, k, k);
    }
    f = eat_frame(u);
    if (f) gfx_blit_xform(f, (int)sx, (int)sy, 0, 1, 1);
    if (undies_state == 2) { Rect q = undies_rect(); draw_undies(q.x + q.w / 2, q.y + q.h / 2, UND_W); }
    if (u < 0.40f || !f) return;
    u -= EAT_IN;
    if (u > 0) gone = (int)(8 * u / EAT_T);
    for (i = 0, n = 8 - gone; i < n; i++) {             /* what spilt from the bag, fewer by the second */
        static const signed char at[8][2] = {{74, -1}, {81, -3}, {68, 0}, {87, 1}, {77, 3}, {83, 4}, {91, 5}, {70, 5}};
        int x = (int)sx + at[i][0], y = (int)sy + at[i][1];
        gfx_fill(x - 1, y - 1, 5, 4, dk); gfx_fill(x, y - 1, 3, 3, mid); gfx_fill(x, y - 1, 2, 1, lt);
    }
    if (u > 0 && u < EAT_T && fmodf(u, EAT_ROUND) < EAT_BITES) {        /* crumbs fly at a bite */
        float q = fmodf(fmodf(u, EAT_ROUND), EAT_BITE_T) / EAT_BITE_T;
        for (i = 0; i < 3; i++)
            gfx_fill((int)(sx + 74 + (i - 1) * 9 * q + i), (int)(sy - 9 - (22 + 6 * i) * q * (1 - q) + 8 * q * q), 2, 2, i & 1 ? mid : lt);
    }
}
/* feed her the bag that is under her paw */
static void snack_feed(double now)
{
    if (cat_state != CS_SLEEP || bag_state != 1) return;
    hearts_t = (float)now; audio_sfx(SFX_PURR);
    { Rect q = bag_floor_rect(); dirty_addr(&q); }
    if (gait_on && catgait_eat(1)) {                    /* she can be drawn eating it */
        audio_sfx(SFX_RATTLE); room_toast(cat_box, "Crunch crunch crunch...");
        cat_state = CS_EAT; cat_t0 = (float)now; eat_bite = -1; eyes_mode = 0;
        walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1;
        cat_dirty();
        return;
    }
    if (snack_zoom()) {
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

/* ============================================================ the brush ==== */
/* A wooden cat brush lies on the carpet between the hearth and the corner of the rug.  Clicked, it comes along with
   the pointer; moved over her while she sleeps it brushes her: she purrs, hearts go up, an ear twitches and tufts of
   fur drift off.  A click anywhere else, or the right button, puts it back.  Drawn by the program; nothing is saved,
   and while it lies there it costs nothing. */
#define BR_W 50
#define BR_H 17
#define BR_PX 15                        /* the middle of the bristles' end, which is what brushes */
#define BR_PY 15
#define BR_HX 288                       /* where it lies */
#define BR_HY 477
#define BR_GX -23                       /* the bristles from the pointer, so that the hand is on the handle */
#define BR_GY 13
#define NTUFT 10
static unsigned char br_pix[BR_W * BR_H];
static Asset br_art;
static int br_held = 0, br_lx, br_ly, br_done = 0;
static int tuft_lt;
static float br_x, br_y, br_tilt, br_run, br_fur, br_sum, br_purr = -9, br_ear = -9;
static struct { float x, y, vx, t; int c; } tuft[NTUFT];

static void brush_make(void)
{
    int x, y, rim = pal_nearest(52, 26, 14), dk = pal_nearest(104, 58, 28), md = pal_nearest(158, 98, 50), lt = pal_nearest(214, 152, 88);
    int b0 = pal_nearest(236, 218, 180), b1 = pal_nearest(150, 116, 78), red = PAL_RED;
    memset(br_pix, 0, sizeof br_pix); memset(&br_art, 0, sizeof br_art);
    strcpy(br_art.name, "brush"); br_art.w = BR_W; br_art.h = BR_H; br_art.px = BR_PX; br_art.py = BR_PY; br_art.pix = br_pix;
    for (x = 0; x < BR_W; x++) {
        /* the back: a long low hump over the bristles, narrowing to a handle with a round end */
        float u = (x + .5f) / BR_W, top, bot, e;
        if (x < 30) { e = (x + .5f - 15) / 15.5f; top = 8 - 7 * sqrtf(1 - e * e > 0 ? 1 - e * e : 0); bot = 9.6f; if (x > 24) { top = 2.6f + (x - 24) * .28f; } }
        else { e = x > 45 ? (x - 45) / 5.0f : 0; e = sqrtf(1 - e * e > 0 ? 1 - e * e : 0); top = 7.2f - 3.0f * e - .4f * u; bot = 6.8f + 2.8f * e; }
        for (y = 0; y < BR_H; y++) {
            float Y = y + .5f; int c = 0;
            if (Y >= top && Y <= bot) {
                float v = (Y - top) / (bot - top + .01f);
                c = v < .32f ? lt : v < .72f ? md : dk;
                if (Y - top < 1 || bot - Y < 1 || x == 0 || x == BR_W - 1) c = rim;
                else if (x >= 35 && x <= 37) c = red;                               /* a band of red ribbon */
                else if (v < .5f && (x * 7 + y * 3) % 11 == 0) c = md;              /* grain */
            } else if (x >= 3 && x <= 27 && Y > bot && Y < 15.6f - ((x == 3 || x == 27) ? 2 : 0)) c = (x & 1) ? b0 : Y > 13 ? b0 : b1;
            br_pix[y * BR_W + x] = (unsigned char)c;
        }
    }
    br_x = BR_HX; br_y = BR_HY; tuft_lt = pal_nearest(232, 206, 168);
}
static Rect brush_home(void) { Rect r; r.x = BR_HX - BR_PX - 2; r.y = BR_HY - BR_PY - 1; r.w = BR_W + 4; r.h = BR_H + 4; return r; }
static Rect brush_rect(void) { Rect r; r.x = (int)br_x - 32; r.y = (int)br_y - 34; r.w = 76; r.h = 54; return r; }
static Rect tuft_rect(int i) { Rect r; r.x = (int)tuft[i].x - 5; r.y = (int)tuft[i].y - 4; r.w = 11; r.h = 8; return r; }
/* is (x, y) on her fur? */
static int on_cat(int x, int y)
{
    const Asset *f = cat_frame[0];
    x -= f->x; y -= f->y;
    return cat_state == CS_SLEEP && f->pix && x >= 0 && y >= 0 && x < f->w && y < f->h && f->pix[y * f->w + x];
}
/* with the pointer there, is the brush on her?  The bristles or the hand: a finger points with the hand */
static int brushing(int x, int y) { return on_cat(x + BR_GX, y + BR_GY - 3) || on_cat(x + BR_GX + 9, y + BR_GY - 3) || on_cat(x, y); }
static void brush_drop(void)
{
    Rect a = brush_rect(), h = brush_home();
    if (!br_held) return;
    br_held = 0; br_x = BR_HX; br_y = BR_HY; br_tilt = 0;
    dirty_addr(&a); dirty_addr(&h);
    audio_sfx(SFX_CLICK);
}
static void brush_stroke(double t, float d)     /* d pixels of brushing at (br_x, br_y) */
{
    int i;
    br_run += d; br_fur += d; br_sum += d;
    if (br_fur > 34) {
        br_fur = 0; br_ear = (float)t;
        for (i = 0; i < NTUFT; i++) if (tuft[i].t <= 0) {
            tuft[i].x = br_x - 8 + rand() % 17; tuft[i].y = br_y - 4 - rand() % 5; tuft[i].vx = (float)(rand() % 31 - 15);
            tuft[i].t = 1.7f + (rand() % 8) * .1f; tuft[i].c = 1 + rand() % 3;
            break;
        }
    }
    if (br_run > 70 && t - br_purr > 1.5) {
        br_run = 0; br_purr = (float)t; audio_sfx(SFX_PURR);
        if (t - hearts_t > 2.6) hearts_t = (float)t;
    }
    if (br_sum > 1600 && !br_done) { br_done = 1; audio_sfx(SFX_CHIME); room_sparkle(cat_box); room_toast(cat_box, "Shiny as a new ornament. Purrrrr."); }
}
static void brush_update(double t, double dt)
{
    int i;
    for (i = 0; i < NTUFT; i++) if (tuft[i].t > 0) {    /* fur, floating off and settling */
        Rect r = tuft_rect(i); dirty_addr(&r);
        tuft[i].t -= (float)dt;
        if (tuft[i].t <= 0) continue;
        tuft[i].x += (tuft[i].vx + 9 * sinf(tuft[i].t * 6 + i)) * (float)dt;
        tuft[i].y += (tuft[i].t > 1.1f ? -20 : 13) * (float)dt;
        r = tuft_rect(i); dirty_addr(&r);
    }
    if (!br_held) return;
    if ((mouse.pressed & 2) || deck_is_open() || rack_is_open() || games_is_open() || pc_is_open() || cat_state != CS_SLEEP) { brush_drop(); return; }
    if (mouse.x != br_lx || mouse.y != br_ly) {
        float dx = (float)(mouse.x - br_lx), dy = (float)(mouse.y - br_ly), d = sqrtf(dx * dx + dy * dy);
        Rect r = brush_rect(); dirty_addr(&r);
        br_lx = mouse.x; br_ly = mouse.y; br_x = (float)(mouse.x + BR_GX); br_y = (float)(mouse.y + BR_GY);
        br_tilt = br_tilt * .6f + (dx > 14 ? 14 : dx < -14 ? -14 : dx) * .012f;
        if (brushing(mouse.x, mouse.y)) brush_stroke(t, d > 50 ? 50 : d);
        r = brush_rect(); dirty_addr(&r);
    }
}
static void brush_draw(const Rect *clip, int layer)
{
    int i;
    if (layer == 0) {                                   /* lying on the carpet, with its shadow */
        Rect h = brush_home();
        if (br_held || !rect_overlap(clip, &h)) return;
        gfx_fill(BR_HX - BR_PX + 2, BR_HY + 1, 27, 1, pal_nearest(60, 30, 24)); gfx_fill(BR_HX + 14, BR_HY - 1, 20, 1, pal_nearest(92, 48, 34));
        gfx_blit(&br_art, BR_HX - BR_PX, BR_HY - BR_PY);
        return;
    }
    for (i = 0; i < NTUFT; i++) if (tuft[i].t > 0) {
        int x = (int)tuft[i].x, y = (int)tuft[i].y, c = fur[tuft[i].c > 2 ? 3 : 2], lt = tuft_lt;
        if (tuft[i].t > .45f) {                         /* a curl of fluff, lit from above; at the end only its middle is left */
            gfx_fill(x - 2, y - 2, 4, 1, lt); gfx_fill(x - 3, y - 1, 6, 2, c); gfx_fill(x - 2, y + 1, 4, 1, fur[1]);
            gfx_pixel(x + 3, y - 2, c); gfx_pixel(x - 4, y + 1, c); gfx_fill(x - 1, y - 1, 2, 1, lt);
        } else { gfx_fill(x - 1, y - 1, 3, 1, lt); gfx_fill(x - 1, y, 3, 1, c); }
    }
    if (br_held) gfx_blit_xform(&br_art, (int)br_x, (int)br_y, br_tilt, 1, 1);
}
/* a click with the brush in hand, or on it; 1 if it was the brush's */
static int brush_click(int x, int y)
{
    Rect h = brush_home();
    if (br_held) {
        if (brushing(x, y)) brush_stroke(now_seconds(), 40);     /* a dab (all a tapping finger can do) */
        else brush_drop();
        return 1;
    }
    if (!rect_hit(&h, x, y)) return 0;
    if (cat_state != CS_SLEEP) { audio_sfx(SFX_CLICK); room_toast(h, "Her brush. Try it when she is asleep on her rug."); return 1; }
    br_held = 1; br_lx = x; br_ly = y; br_x = (float)(x + BR_GX); br_y = (float)(y + BR_GY); br_tilt = 0; br_run = br_fur = 0;
    dirty_addr(&h); h = brush_rect(); dirty_addr(&h);
    audio_sfx(SFX_CLICK); room_toast(h, "Brush the cat! Click away from her to put it down.");
    return 1;
}

#include "visitors.h"
#include "cookies.h"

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
    c_white = pal_nearest(235, 228, 215); c_eye = pal_nearest(196, 150, 62); c_pupil = PAL_BLACK; c_nose = pal_nearest(220, 140, 140);
    c_undies = pal_nearest(224, 220, 206); c_band = pal_nearest(190, 44, 48); c_shade = pal_nearest(132, 126, 118);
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
    if (ncw && catgait_begin(cw_art[0])) {
        Asset f;                            /* her drawn frames all have one size and pivot */
        memset(&f, 0, sizeof f); catgait_size(&f.w, &f.h, &f.px, &f.py);
        reach_add(&f); gait_on = 1;
        catgait_views(ncf ? cf_art[0] : NULL, ncb ? cb_art[0] : NULL);     /* her head-on and tail-on steps */
        catgait_view_size(0, &f.w, &f.h, &f.px, &f.py); reach_add(&f);
        catgait_view_size(1, &f.w, &f.h, &f.px, &f.py); reach_add(&f);
    }
    for (i = 0; i < 8; i++) { reach_add(cw_art[i]); reach_add(cc_art[i]); reach_add(cr_art[i]); reach_add(cl_art[i]); reach_add(cf_art[i]); reach_add(cb_art[i]); }
    if (!ncw) { reach_x = 90; reach_up = 110; reach_dn = 6; }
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
    if (img_spr[8] && xp_art[0] == img_spr[8]) { mario_slot = 1; wall_state[1] = W_EMPTY; }    /* until she brings him */
    if (img_spr[9]) { spare_img[spare_count++] = slot_img[2]; slot_img[2] = 9; }
    stash_img = spare_count ? spare_img[0] : -1;
    star_tint_init();
    treestar = dat_find("treestar");
    if (treestar) { r_tstar.x = treestar->x; r_tstar.y = treestar->y; r_tstar.w = treestar->w; r_tstar.h = treestar->h; }
    stand_art = dat_find("cat_standp");
    present_art = dat_find("present_open"); bag_art = dat_find("snackbag");
    undies_art = dat_find("undies");
    r_bag.w = 22; r_bag.h = 26; r_bag.x = r_present.x + r_present.w / 2 - 11; r_bag.y = r_present.y - 18;
    brush_make();
    cookies_init();
    critters_init();                    /* the visitors and their photos, drawn by the program */
    img_spr[SELFIE(CR_BIRD)] = critter_photo(CR_BIRD);
    img_spr[SELFIE(CR_SQUIRREL)] = critter_photo(CR_SQUIRREL);
}

/* ============================================================== update ==== */
void props_update(double t, double dt)
{
    int i, n;
    (void)dt;
    if (gait_on) {
        /* Her drawn frames, a slice at a time until all are made.  While she lies asleep nothing needs them yet, so
           they get a quarter of the machine and no more: each slice is followed by three times its own length of
           rest.  On a fast PC that is a slice nearly every frame, as before; on a slow one (or a slow browser) the
           room keeps its frame rate instead of halving it for the first minute. */
        static double gait_next;
        double a_ = now_seconds();
        if (a_ >= gait_next || (cat_state != CS_SLEEP && cat_state != CS_GUARD)) {
            double b_;
            if (!catgait_step()) critters_step();
            b_ = now_seconds();
            gait_next = b_ + (b_ - a_) * 3;
            if (perf_on) perf_upd[6] += b_ - a_;
        }
    }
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
        static int was_state = CS_SLEEP;
        /* where she was drawn last; where she is now is marked after she has moved.  Her spot on
           the rug only changes when what she is doing does. */
        if (cat_state != CS_SLEEP && cat_state != CS_GUARD && cat_state != CS_INBOX) { Rect wr = walk_rect(); dirty_addr(&wr); }
        if (cat_state == CS_EAT) { Rect er = eat_rect(); dirty_addr(&er); }
        if (cat_state != was_state) { was_state = cat_state; cat_dirty(); }
        walk_vmax = cat_state == CS_CHASE ? 230 : (snack_run || cat_state == CS_EXIT) ? 170 : 75;      /* off the screen she always runs */
        { int k; for (k = 0; k < 2; k++) if (xp_state[k] == XP_BACK) { Rect q = xp_rect(k, t); q.x -= 12; q.y -= 12; q.w += 24; q.h += 24; dirty_addr(&q); if (t - xp_t[k] > 0.9) {
                xp_state[k] = XP_WALL;
                if (k == 0 && mario_slot >= 0) {       /* he is on his own tack again: one of the garland's cards */
                    xp_state[0] = XP_NONE; wall_state[mario_slot] = W_WALL; wall_pose(mario_slot, t);
                    q = wall_rect(mario_slot); dirty_addr(&q); mario_slot = -1;
                }
            } } }
        switch (cat_state) {
        case CS_SLEEP:
            if (!overlay && rect_hit(&r_present, mouse.x, mouse.y) && !present_open) want_eyes = 1;
            if (!overlay && present_open && rect_hit(&r_bag, mouse.x, mouse.y)) want_eyes = 2;
            if (room_window_open()) want_eyes = 1;          /* a cold draught: she wakes while the window is open */
            if (bag_state == 1) want_eyes = 1;              /* guarding her snacks, wide awake */
            if (!content && n >= 3) want_eyes = ((int)(t * 0.7) % 4) ? 1 : 0;
            if (!content && n >= 5) want_eyes = 1;
            if (n == wall_full() && !content) {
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
            if (br_held && t - br_ear < 0.16) frame = 3;            /* an ear twitches under the brush */
            if (frame != last_breath || want_eyes != eyes_mode) { last_breath = frame; eyes_mode = want_eyes; cat_dirty(); }
            break;
        case CS_RISE:
            if (t - cat_t0 > RISE_T) {
                int best = -1; float bd = 1e9f;
                for (i = 0; i < 6; i++) if (wall_state[i] == W_FLOOR) {
                    float d = fabsf(floor_spot[i][0] - walk_x) + fabsf(floor_spot[i][1] - walk_y);
                    if (d < bd) { bd = d; best = i; }
                }
                if (best < 0) { cat_state = CS_LIEDOWN; cat_t0 = (float)t; walk_dx = 1; walk_dy = 0; walk_face = 1; break; }     /* all put back already: down again */
                carried = best;
                walk_tx = floor_spot[carried][0] - 38.0f * (floor_spot[carried][0] > walk_x ? 1 : -1);
                walk_ty = floor_spot[carried][1] + 2.0f;
                walk_face = walk_tx > walk_x ? 1 : -1; walk_v = 0;
                cat_state = CS_TO_CARD;
            }
            break;
        case CS_TO_CARD: case CS_EXIT: case CS_RETURN:
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            if (cat_state == CS_TO_CARD && wall_state[carried] != W_FLOOR) { carried = -1; walk_tx = spot_x(); walk_ty = spot_y(); walk_v = 0; cat_state = CS_CHASEHOME; break; }      /* it was put back up before she got there */
            if (walk_step(dt)) {
                if (cat_state == CS_TO_CARD) { cat_state = CS_PICK; cat_t0 = (float)t; walk_face = floor_spot[carried][0] > walk_x ? 1 : -1; }
                else if (cat_state == CS_EXIT) { cat_state = CS_AWAY; cat_t0 = (float)t; }
                else { cat_state = CS_CIRCLE; cat_t0 = (float)t; walk_dist = 0; }
            }
            break;
        case CS_PICK:
            if (wall_state[carried] != W_FLOOR) { carried = -1; walk_tx = spot_x(); walk_ty = spot_y(); walk_v = 0; cat_state = CS_CHASEHOME; break; }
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
            if (u > 0.85f) { R *= (1 - u) / 0.15f; Ry *= (1 - u) / 0.15f; }     /* in to the middle of it */
            if (u >= 1) { cat_state = CS_LIEDOWN; cat_t0 = (float)t; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1; break; }
            a = u * 6.2832f;
            nx = spot_x() + R * cosf(a); ny = spot_y() + Ry * sinf(a);
            walk_dx = nx - walk_x; walk_dy = ny - walk_y;
            { float l = sqrtf(walk_dx * walk_dx + walk_dy * walk_dy) + 1e-3f; walk_dist += l; walk_dx /= l; walk_dy /= l; }
            walk_x = nx; walk_y = ny;
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            break; }
        case CS_LIEDOWN:
            if (snack_run && t - cat_t0 > LIE_T) {      /* back from her run with a photo */
                Rect r = walk_rect();
                xguard = snack_runs; xp_state[xguard] = XP_FLOOR; snack_runs++; snack_run = 0;
                bag_state = 0; dirty_addr(&r_bag);                          /* there is more in the bag */
                cat_state = CS_GUARD; eyes_mode = 1;
                dirty_addr(&r); cat_dirty(); r = xp_rect(xguard, t); dirty_addr(&r);
                room_toast(cat_box, "She brought you something.");
                break;
            }
            if (t - cat_t0 > LIE_T && carried < 0) {
                Rect r = walk_rect();       /* nothing in her mouth but her own briefs: just settle */
                cat_state = CS_SLEEP; eyes_mode = 0;
                dirty_addr(&r); cat_dirty();
                break;
            }
            if (t - cat_t0 > LIE_T) {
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
        case CS_EAT:
            eat_step(t);
            break;
        case CS_SNACKRISE:
            if (t - cat_t0 > RISE_T) { cat_state = CS_ZOOM; cat_t0 = (float)t; walk_dist = 0; }
            break;
        case CS_ZOOM: {                     /* two fast laps of the rug, then out of the room */
            float u = (float)((t - cat_t0) / 2.4), a, nx, ny, R = 1;
            if (u < 0.12f) R = u / 0.12f;                                       /* out from her spot, not already at the edge */
            if (!snack_run && u > 0.88f) R = (1 - u) / 0.12f;                   /* and back in to it */
            if (u >= 1) {
                if (!snack_run) {           /* round the rug with her prize, then back down on it */
                    undies_run = 0;
                    cat_state = CS_LIEDOWN; cat_t0 = (float)t;
                    walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1;
                    break;
                }
                walk_tx = SCR_W + 110; walk_ty = spot_y() + 6; walk_face = 1; walk_v = 60; cat_state = CS_EXIT; break;
            }
            a = u * 2 * 6.2832f;
            nx = spot_x() + 96 * R * cosf(a); ny = spot_y() + (4 + 20 * sinf(a)) * R;
            walk_dx = nx - walk_x; walk_dy = ny - walk_y;
            { float l = sqrtf(walk_dx * walk_dx + walk_dy * walk_dy) + 1e-3f; walk_dist += l; walk_dx /= l; walk_dy /= l; }
            walk_x = nx; walk_y = ny;
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            break; }
        case CS_BOXRISE:                    /* up from the rug, then over to the box */
            if (t - cat_t0 > RISE_T) {
                Rect b = box_in();
                walk_tx = b.x + b.w / 2.0f; walk_ty = (float)(b.y + b.h + 4); walk_v = 0; walk_face = 1;
                cat_state = CS_TOBOX;
            }
            break;
        case CS_TOBOX: case CS_OUTBOX:
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            if (walk_step(dt)) {
                Rect wr = walk_rect(); dirty_addr(&wr);
                if (cat_state == CS_TOBOX) { Rect b = box_in(); cat_state = CS_INBOX; cat_t0 = (float)t; eyes_mode = 0; audio_sfx(SFX_PURR); room_toast(b, "If it fits, she sits."); dirty_addr(&b); }
                else { cat_state = CS_BOXLIE; cat_t0 = (float)t; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = 1; }
            }
            break;
        case CS_INBOX: {
            int fr = (int)(fmod(t, 3.2) / 3.2 * 4); fr = fr == 3 ? 1 : fr;
            if (fr != last_breath) { Rect b = box_in(); last_breath = fr; dirty_addr(&b); }
            if ((n == wall_full() && !content) || room_window_open() || t - cat_t0 > 90) props_cat_box(0);      /* every picture is down, a draught from the window, or long enough in there: she comes out */
            break; }
        case CS_BOXLIE:
            if (t - cat_t0 > LIE_T) { Rect wr = walk_rect(); cat_state = CS_SLEEP; eyes_mode = 0; dirty_addr(&wr); cat_dirty(); }
            break;
        case CS_CHASERISE:                  /* up off the rug: a visitor! */
            if (t - cat_t0 > RISE_T) { cat_state = CS_CHASE; walk_dist = 0; walk_v = 40; }
            break;
        case CS_CHASE:                      /* galloping after her, on the carpet as always (visitors.h sets the target) */
            walk_step(dt);
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            break;
        case CS_STARE:                      /* she got away: a long look at the window */
            walk_face = -1;
            if (t - cat_t0 > 1.8) { cat_state = CS_CHASEHOME; walk_tx = spot_x(); walk_ty = spot_y(); walk_v = 0; }
            break;
        case CS_CHASEHOME:
            if (fabsf(walk_dx) > 0.2f) walk_face = walk_dx > 0 ? 1 : -1;
            if (walk_step(dt)) { cat_state = CS_LIEDOWN; cat_t0 = (float)t; walk_dx = 1; walk_dy = 0; walk_face = 1; }
            break;
        }
    }
    visitors_update(t, dt);
    brush_update(t, dt);
    cookies_update(t);
    if (cat_state != CS_SLEEP && cat_state != CS_GUARD && cat_state != CS_INBOX) { Rect wr = walk_rect(); dirty_addr(&wr); }
    if (cat_state == CS_EAT) { Rect er = eat_rect(); dirty_addr(&er); }
    if (t - hearts_t < 3.2) { Rect r = cat_box; r.y -= 60; r.h = 70; dirty_addr(&r); }     /* past the 2.6 s they are drawn for: the last two used to stay on the bricks */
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
            if (wall_state[i] == W_EMPTY) {         /* the bare tack his photo hangs from */
                /* Where he hung the wallpaper has kept its colour: under his place each wall pixel of the room's picture
                   is drawn a shade lighter, the corner of the painted card there becomes wall, and the garland
                   string is left as it is. */
                static const Asset *rm;
                static int wc[4] = {-1, -1, -1, -1};
                const Asset *a = wall_spr[i], *m = SPR(i);
                int tx = a->x + a->px, ty = a->y + a->py - m->h / 2 + 2, px, py;
                { Rect q; q.x = tx - m->w / 2; q.y = ty - 2; q.w = m->w; q.h = m->h; if (!rect_overlap(clip, &q)) continue; }      /* not in the part being redrawn */
                if (wc[0] < 0) { wc[0] = pal_nearest(238, 120, 67); wc[1] = pal_nearest(229, 111, 62); wc[2] = pal_nearest(221, 104, 60); wc[3] = pal_nearest(208, 97, 57); rm = dat_find("room"); }
                if (rm) for (py = 1; py < m->h - 1; py++) for (px = 1; px < m->w - 1; px++) {
                    int X = tx - m->w / 2 + px, Y = ty - 2 + py, c, k;
                    if (X < 0 || Y < 0 || X >= rm->w || Y >= rm->h) continue;
                    c = rm->pix[Y * rm->w + X];
                    if (wall_state[0] == W_WALL) {      /* the poinsettia card's cut-out took a corner of the photo under him with it */
                        const Asset *n = SPR(0);
                        int sx = X - (int)wx_[0] + n->px, sy = Y - (int)wy_[0] + n->py;
                        if (sx >= 0 && sy >= 0 && sx < n->w && sy < n->h && n->pix[sy * n->w + sx]
                            && !(n == wall_spr[0] && sx >= 40 && sy * 100 > 4700 - (sx - 20) * 69)) continue;    /* the card itself stays */
                    }
                    k = c == wc[1] ? 0 : c == wc[2] ? 1 : c == wc[3] ? 2 : -1;
                    if (k < 0) { gfx_pixel(X, Y, c); continue; }    /* string, peg, the wall's lightest dots: as painted */
                    gfx_pixel(X, Y, wc[k]);
                }
                gfx_fill(tx - 1, ty, 3, 3, PAL_RED); gfx_pixel(tx - 1, ty, PAL_WHITE);
            }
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
        brush_draw(clip, 0);
        /* the cat in her spot */
        {
            Rect cb = cat_box; cb.y -= 6; cb.h += 10;
            if (rect_overlap(clip, &cb)) {
                if (cat_state == CS_SLEEP || cat_state == CS_GUARD) {
                    const Asset *f = cat_frame[last_breath < 0 ? 0 : last_breath];
                    gfx_blit_opaque(cat_bg, cat_bg->x, cat_bg->y);
                    /* Her body is always the breathing frame.  Waking her used to swap in a
                       whole separate drawing of a cat with its eyes open, which was a different
                       animal at a different height: hovering the snacks made her change size and
                       stop breathing.  She opens her eyes where she lies instead. */
                    gfx_blit(f, f->x, f->y);
                    if (eyes_mode || cat_state == CS_GUARD) draw_eyes(eyes_mode == 2);
                    if (undies_state == 2) { Rect u = undies_rect(); draw_undies(u.x + u.w / 2, u.y + u.h / 2, UND_W); }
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
        if (undies_state == 1) {                            /* unwrapped, waiting on the carpet */
            Rect u = undies_rect();
            if (rect_overlap(clip, &u)) draw_undies(u.x + u.w / 2, u.y + u.h / 2, UND_W);
        }
        if (bag_state == 1 && cat_state == CS_SLEEP) {      /* her snacks, on the floor, a paw on them */
            Rect q = bag_floor_rect();
            if (bag_art) gfx_blit(bag_art, q.x, q.y);
            else { gfx_fill(q.x + 2, q.y + 4, 18, 20, pal_nearest(60, 120, 200)); gfx_fill(q.x + 5, q.y + 11, 12, 6, PAL_YELLOW); }
            draw_paw(cat_paw.x + 14, cat_paw.y + 8);
        }
        if (cat_state == CS_GUARD && guarded >= 0) {
            Rect r = wall_rect(guarded);
            if (rect_overlap(clip, &r)) {
                gfx_blit_xform(SPR(guarded), (int)wx_[guarded], (int)wy_[guarded], wa_[guarded], 1, wsy_[guarded]);
                draw_paw(cat_paw.x + 12, cat_paw.y + 6);
            }
        }
    } else {
        cookies_draw(clip);                 /* on the hearth, behind the cat and the visitors */
        for (i = 0; i < NWALL; i++)
            if (wall_state[i] == W_FALL || wall_state[i] == W_BACK) gfx_blit_xform(SPR(i), (int)wx_[i], (int)wy_[i], wa_[i], 1, wsy_[i]);
        if (cat_state == CS_INBOX) {            /* curled up in the box (its near flap is drawn over her afterwards) */
            Rect b = box_in();
            const Asset *f = cat_frame[last_breath < 0 ? 0 : last_breath];
            int ox = (b.x + b.w / 2) - (cat_box.x + cat_box.w / 2), oy = (b.y + b.h) - (cat_box.y + cat_box.h);
            gfx_blit(f, f->x + ox, f->y + oy);
            if (undies_state == 2) draw_undies(cat_box.x + cat_box.w * 3 / 4 + ox, cat_box.y + cat_box.h - 12 + oy, UND_W);
        }
        if (cat_state == CS_TOBOX || cat_state == CS_OUTBOX || cat_state == CS_ZOOM) draw_walk_cat((int)walk_x, (int)walk_y, walk_face, 1, -1);
        {   int k;
            for (k = 0; k < 2; k++) if (xp_art[k] && xp_state[k] == XP_BACK) { float x, y, a, sy; xp_pose(k, now, &x, &y, &a, &sy); gfx_blit_xform(xp_art[k], (int)x, (int)y, a, 1, sy); }
        }
        visitors_draw(now, 0);              /* a dropped cassette, under her */
        if (vis_on && vis.who == CR_SQUIRREL && vis.y < walk_y && cat_state >= CS_CHASE) visitors_draw(now, 1);   /* behind her */
        if (cat_state == CS_EAT) eat_draw(now);
        if (cat_state == CS_RISE || cat_state == CS_LIEDOWN || cat_state == CS_BOXRISE || cat_state == CS_BOXLIE || cat_state == CS_SNACKRISE || cat_state == CS_CHASERISE) {
            int rising = cat_state == CS_RISE || cat_state == CS_BOXRISE || cat_state == CS_SNACKRISE || cat_state == CS_CHASERISE;
            const Asset **set = rising ? cr_art : cl_art;
            int n = rising ? ncr : ncl;
            float per = rising ? 0.28f : 0.3f;
            if (gait_on) {                      /* drawn: the curl melts into a sphinx, she stretches and stands; or back */
                int k = (int)((now - cat_t0) / CG_POSE_T), box = cat_state == CS_BOXRISE || cat_state == CS_BOXLIE;
                const Asset *c = cat_frame[0];
                const Asset *f = catgait_rise(!rising, k, box ? NULL : c, c->x - (int)spot_x(), c->y - (int)spot_y());
                if (f) {
                    /* lying down with what she brought: still in her mouth until she curls round it */
                    const Asset *h = snack_run ? (snack_runs < 2 ? xp_art[snack_runs] : NULL)
                                   : (cat_state == CS_LIEDOWN && carried >= 0) ? img_spr[stash_img >= 0 ? stash_img : carried_img] : NULL;
                    if (!rising && h && k < CG_LIE_N - 2 && is_gait(f)) held_in_jaws(f, h, (int)spot_x(), (int)spot_y(), 1);
                    gfx_blit_xform(f, (int)spot_x(), (int)spot_y(), 0, 1, 1);
                    if (undies_state == 2) undies_on(f, (int)spot_x(), (int)spot_y(), 1, 0);
                }
            } else if (n) {
                int k = (int)((now - cat_t0) / per); if (k >= n) k = n - 1;
                gfx_blit_xform(set[k], (int)spot_x(), (int)spot_y(), 0, 1, 1);
                if (undies_state == 2) undies_on(set[k], (int)spot_x(), (int)spot_y(), 1, 0);
            } else draw_walk_cat((int)walk_x, (int)walk_y, 1, 0, -1);
        } else if (cat_state >= CS_TO_CARD && cat_state <= CS_CIRCLE && cat_state != CS_AWAY) {
            float ph = cat_state == CS_PICK ? 0 : 1;
            int carry = (cat_state == CS_EXIT) ? carried_img : (cat_state == CS_RETURN || cat_state == CS_CIRCLE) ? (stash_img >= 0 ? stash_img : carried_img) : -1;
            if (snack_run) carry = cat_state == CS_EXIT ? -1 : snack_runs < 2 && xp_art[snack_runs] ? 100 + snack_runs : (carry < 0 ? 0 : carry);    /* out with nothing, back with the photo she brings */
            draw_walk_cat((int)walk_x, (int)walk_y, walk_face, ph, carry);
        } else if (cat_state >= CS_CHASE) draw_walk_cat((int)walk_x, (int)walk_y, walk_face, cat_state == CS_STARE ? 0 : 1, -1);
        if (!(vis_on && vis.who == CR_SQUIRREL && vis.y < walk_y && cat_state >= CS_CHASE)) visitors_draw(now, 1);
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
        brush_draw(clip, 1);
    }
}

/* =============================================================== input ==== */
int props_brush_held(void) { return br_held; }
int props_click(int x, int y)
{
    double now = now_seconds();
    int i;
    if (brush_click(x, y)) return 1;
    if (visitors_click(x, y)) return 1;
    if (cookies_click(x, y)) return 1;
    /* items on the floor go back up */
    for (i = 0; i < NWALL; i++)
        if (wall_state[i] == W_FLOOR) {
            const Asset *a = SPR(i);
            Rect r; r.w = a->w; r.h = a->h / 2 + 6; r.x = (int)wx_[i] - r.w / 2; r.y = (int)wy_[i] - r.h / 2;
            if (rect_hit(&r, x, y)) {
                wall_state[i] = W_BACK; wall_t[i] = (float)now; audio_sfx(SFX_WHOOSH);
                from_paw[i] = i == guarded;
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
                if (cat_state != CS_SLEEP && cat_state != CS_GUARD && cat_state != CS_INBOX) { audio_sfx(SFX_CLICK); room_toast(r, "Not while the cat is up."); return 1; }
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
        if (bag_to_floor()) room_toast(cat_box, "Kitty Krunch! It lands by her paw. Click it.");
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
        undies_state = 1; u = undies_rect();
        audio_sfx(SFX_RATTLE);
        room_toast(r_gift3, "A pair of white briefs.");
        dirty_addr(&r_gift3); dirty_addr(&u);
        return 1;
    }
    if (undies_state) {                 /* she takes them off round the room, or drops them */
        Rect u = undies_rect();
        if (rect_hit(&u, x, y)) {
            Rect v;
            if (undies_state == 1 && cat_state == CS_SLEEP) {
                undies_state = 2; undies_run = 1; audio_sfx(SFX_PURR); hearts_t = (float)now;
                room_toast(cat_box, "She has them. Off she goes.");
                cat_state = CS_SNACKRISE; cat_t0 = (float)now;
                walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0;
            } else if (undies_state == 2) {
                undies_state = 1; undies_run = 0; audio_sfx(SFX_WHOOSH);
                room_toast(cat_box, "She puts them down. For now.");
            } else {
                audio_sfx(SFX_CLICK);       /* she is busy; they stay where they are */
            }
            v = undies_rect(); dirty_addr(&u); dirty_addr(&v); cat_dirty();
            return 1;
        }
    }
    if (bag_state == 1 && cat_state == CS_SLEEP) {  /* the bag under her paw: feed her */
        Rect q = bag_floor_rect();
        if (rect_hit(&q, x, y) || rect_hit(&cat_box, x, y)) { snack_feed(now); return 1; }
    }
    if (present_open && bag_state == 0 && rect_hit(&r_bag, x, y)) {
        if (bag_to_floor()) {                                   /* the bag goes down to the cat */
            audio_sfx(SFX_RATTLE);
            room_toast(cat_box, "Her paw is on the bag. Click it to feed her.");
        } else if (cat_state == CS_SLEEP) {
            hearts_t = (float)now; audio_sfx(SFX_PURR);
            room_toast(cat_box, "Crunch crunch crunch. Purrrr.");
        }
        return 1;
    }
    if (rect_hit(&cat_box, x, y)) {
        if (cat_state == CS_INBOX) { props_cat_box(0); room_toast(cat_box, "Here, kitty."); return 1; }      /* called back to her rug */
        if (cat_state == CS_SLEEP) { room_pet(); return 1; }
        if (cat_state == CS_GUARD) { room_toast(cat_box, "She keeps her paw on it."); return 1; }
        return 1;
    }
    return 0;
}

static int props_hover2(int x, int y);
int props_hover(int x, int y)
{
    if (treestar && rect_hit(&r_tstar, x, y)) return 1;
    if (visitors_hover(x, y)) return 1;
    { Rect h = cookies_rect(); if (rect_hit(&h, x, y)) return 1; }
    { Rect h = brush_home(); if (br_held || rect_hit(&h, x, y)) return 1; }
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
