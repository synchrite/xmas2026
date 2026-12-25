/* The living room's visitors: while the window is open, now and then a cardinal (Ruby) flies in
   or a grey squirrel (Hazel) hops in off the sill.  Each takes a picture off the wall and hangs a
   photo of herself in its place, does her own mischief (Ruby pecks the red bauble on the tree,
   Hazel climbs the chimney breast for the picture and raids the presents), leaves the secret
   bonus cassette on the carpet and is chased back out of the window by the cat.

   Included by props.c: it works the cat (her chase states), the wall pictures (slot_img and the
   spare queue) and the tape on the floor.  Every animal, photo and the cassette are drawn by the
   program (critters.c); nothing here is a painted frame.  All positions are the room picture's. */
#include "critters.h"

enum { V_NONE, V_GO, V_WAIT };              /* what the current leg is: moving, or a pause */
#define VIS_GAP 30.0                        /* seconds between visits, at least */
static struct {
    int who, step, kind, face, slot, taken, carry, chase, done_tape;
    float t0, dur, x, y, x0, y0, x1, y1, arc, sc, sc0, sc1;
    float a, lap;                           /* where the squirrel's lap round the rug began, and where she is on it */
    float dist;                             /* how far she has gone: her gait frames go by it, so planted feet stay put */
} vis;
#ifndef VIS_FIRST
#define VIS_FIRST 0
#endif
static int vis_on = 0, vis_turn = VIS_FIRST, vis_seen = 0, vis_gate = 1;
static double vis_next = 0, vis_open_t = -1;
static int tape_st = 0;                     /* 0 none, 1 falling, 2 lying on the carpet */
static float tape_x, tape_y, tape_vy, tape_fy;
static int kib_n = 0;                       /* the cat's kibble Hazel has spilt, and where */
static float kib_x, kib_y;
static int orn_peck = -1;

#define SELFIE(w) (NIMG - 2 + (w))          /* their photos, after the painted pictures */
#define RUG_X (spot_x())
#define RUG_Y (spot_y() + 20)

static Rect vis_rect(void)
{
    Rect r; r.x = (int)vis.x - 74; r.y = (int)vis.y - 96; r.w = 148; r.h = 160;
    return r;
}
static Rect tape_rect(void) { Rect r; r.x = (int)tape_x - 20; r.y = (int)tape_y - 15; r.w = 40; r.h = 30; return r; }

/* the next leg: to (x, y) in dur seconds, rising arc pixels in the middle (a hop, a swoop) */
static void vis_go(double t, float x, float y, float dur, float arc)
{
    vis.kind = V_GO; vis.t0 = (float)t; vis.dur = dur;
    vis.x0 = vis.x; vis.y0 = vis.y; vis.x1 = x; vis.y1 = y; vis.arc = arc;
    vis.sc0 = vis.sc1 = vis.sc;
    if (fabsf(x - vis.x) > 2) vis.face = x > vis.x ? 1 : -1;
}
static void vis_wait(double t, float dur) { vis.kind = V_WAIT; vis.t0 = (float)t; vis.dur = dur; }
/* where the leg has got to; 1 once it is over */
static int vis_leg(double t)
{
    float p = (float)(t - vis.t0) / vis.dur;
    if (p > 1) p = 1;
    if (vis.kind == V_GO) {
        float e = vis.who == CR_BIRD ? p * p * (3 - 2 * p) : p;      /* she glides; Hazel scampers */
        vis.x = vis.x0 + (vis.x1 - vis.x0) * e;
        vis.y = vis.y0 + (vis.y1 - vis.y0) * e - vis.arc * 4 * p * (1 - p);
        vis.sc = vis.sc0 + (vis.sc1 - vis.sc0) * p;
    }
    return p >= 1;
}
static float run_time(float x, float y, float speed)
{
    float d = sqrtf((x - vis.x) * (x - vis.x) + (y - vis.y) * (y - vis.y));
    return d / speed + 0.05f;
}

/* Her picture goes up where another was: the one taken joins the queue of spare pictures the
   cat swaps from, so nothing is lost for good (it can come back down off the wall with her). */
static void vis_swap(double now)
{
    int i, best = -1, sel = SELFIE(vis.who);
    static const int bird_pick[6] = {1, 4, 2, 3, 0, 5}, sq_pick[4] = {2, 3, 1, 4};
    Rect a, b;
    if (!img_spr[sel]) return;
    for (i = 0; i < NWALL; i++) if (wall_state[i] == W_WALL && slot_img[i] == sel) return;   /* hers is up already */
    if (vis.slot >= 0 && wall_state[vis.slot] == W_WALL && slot_img[vis.slot] < SELFIE(0)) best = vis.slot;
    if (best < 0) for (i = 0; i < (vis.who == CR_BIRD ? 6 : 4); i++) {
        int s = vis.who == CR_BIRD ? bird_pick[i] : sq_pick[i];
        if (wall_state[s] == W_WALL && slot_img[s] < SELFIE(0)) { best = s; break; }
    }
    if (best < 0) return;
    a = wall_rect(best);
    vis.taken = slot_img[best];
    slot_img[best] = sel;
    for (i = 0; i < spare_count; i++) if (spare_img[i] == sel) break;     /* hers was in the queue: that place is the taken one's now */
    if (i < spare_count) spare_img[i] = vis.taken;
    else if (spare_count < NIMG - NWALL) spare_img[spare_count++] = vis.taken;
    if (spare_count) stash_img = spare_img[spare_pos % spare_count];
    b = wall_rect(best);
    dirty_addr(&a); dirty_addr(&b);
    vis.carry = 1;
    audio_sfx(vis.who == CR_BIRD ? SFX_CHIRP : SFX_CHITTER);
    room_toast(a, vis.who == CR_BIRD ? "Ruby swaps a picture for one of herself!" : "Hazel swaps a picture for one of herself!");
}

/* the cassette leaves her: it drops onto the carpet, once, until somebody picks it up */
static void vis_drop_tape(float x, float y, float floor_y)
{
    if (vis.done_tape || tape_st || music_secret || !critter_tape()) return;
    vis.done_tape = 1;
    tape_st = 1; tape_x = x; tape_y = y; tape_vy = 0; tape_fy = floor_y;
}

/* the cat: up off the rug and after her, if she is lying there with nothing else on */
static void vis_wake_cat(double t)
{
    if (cat_state != CS_SLEEP || snack_run || bag_state == 1 || undies_run) return;
    cat_state = CS_CHASERISE; cat_t0 = (float)t; walk_x = spot_x(); walk_y = spot_y(); walk_dx = 1; walk_dy = 0; walk_face = vis.x > walk_x ? 1 : -1;
    walk_v = 0; vis.chase = 1;
    audio_sfx(SFX_PURR); cat_dirty();
}
/* where the cat runs: wherever the visitor is, kept to the carpet she always walks on */
static void vis_cat_target(void)
{
    float tx = vis.x, ty = vis.who == CR_BIRD ? vis.y + 90 : vis.y + 2;
    if (vis.who == CR_SQUIRREL && vis.step == 18) {     /* on the lap she keeps to the same track, a third of a turn behind */
        tx = RUG_X + 125 * cosf(vis.lap - 1.9f); ty = RUG_Y + 32 * sinf(vis.lap - 1.9f);
    }
    if (tx < 250) tx = 250;
    if (tx > 700) tx = 700;
    if (ty < 530) ty = 530;
    if (ty > 585) ty = 585;
    walk_tx = tx; walk_ty = ty;
}
static void vis_end_chase(double t)
{
    vis.chase = 0;
    if (cat_state == CS_CHASE || cat_state == CS_CHASERISE) {
        cat_state = CS_STARE; cat_t0 = (float)t; walk_face = -1;      /* she watches the window */
    }
}

static void vis_start(double t)
{
    memset(&vis, 0, sizeof vis);
    vis.who = vis_turn; vis_turn ^= 1; vis_on = 1;
    vis.slot = -1; vis.taken = -1; vis.face = 1; vis.sc = 0.5f;
    if (vis.who == CR_BIRD) { vis.x = 158; vis.y = 112; }
    else { vis.x = 176; vis.y = 206; }
    vis.step = 0; vis_wait(t, 0.01f);
    audio_sfx(vis.who == CR_BIRD ? SFX_CHIRP : SFX_CHITTER);
    { Rect w = dat_hot("h_window"); room_toast(w, vis.who == CR_BIRD ? "A cardinal flies in at the window!" : "A squirrel hops in off the sill!"); }
}

/* Ruby the cardinal: in, a picture swapped, the red bauble pecked, the tape dropped, chased out */
static void bird_steps(double t)
{
    int i;
    if (!vis_leg(t)) {
        if (vis.step == 5 && orn_peck >= 0) {          /* (a leg runs while step is one past the case that set it) */       /* each peck sets the bauble swinging */
            int k = (int)((t - vis.t0) / 0.45);
            if (k != vis.a && k % 2 == 0) { if (orn_t[orn_peck] < -50) { orn_t[orn_peck] = (float)t; audio_sfx(SFX_TING); } else audio_sfx(SFX_CLICK); }
            vis.a = (float)k;
        }
        if (vis.step == 9) {                            /* hopping to and fro on the carpet, watching the cat */
            float nx = vis.x1 + 16 * sinf((float)(t - vis.t0) * 2.4f);
            if (fabsf(nx - vis.x) > 0.05f) vis.face = nx > vis.x ? 1 : -1;
            vis.x = nx;
        }
        if (vis.step == 9 && vis.chase && cat_state == CS_CHASE &&                 /* the cat is nearly on her: off */
            fabsf(walk_x - vis.x) < 120 && fabsf(walk_y - vis.y) < 60) vis.dur = (float)(t - vis.t0);
        return;
    }
    switch (vis.step++) {
    case 0: {                                           /* out of the window to the picture she wants */
        static const int pick[6] = {1, 4, 2, 3, 0, 5};
        for (i = 0; i < 6; i++) if (wall_state[pick[i]] == W_WALL && slot_img[pick[i]] < SELFIE(0)) { vis.slot = pick[i]; break; }
        if (vis.slot < 0) { vis.step = 3; vis_go(t, 380, 200, 1.6f, 30); vis.sc1 = 1; break; }
        vis_go(t, wx_[vis.slot] - 6, wy_[vis.slot] - 30, 2.0f, 40); vis.sc1 = 1;
        break; }
    case 1: vis_wait(t, 0.7f); break;                   /* hovering at it */
    case 2: vis_swap(t); vis_wait(t, 0.5f); break;
    case 3: vis_go(t, 626, 252, 1.6f, 36); break;      /* across to the tree: from here her beak meets the red bauble */
    case 4:
        orn_peck = -1;
        for (i = 0; i < NORN; i++) if (!strcmp(orn_def[i].name, "orn_red")) orn_peck = i;
        vis.face = 1; vis.a = -1; vis_wait(t, 2.7f);
        break;
    case 5: vis_go(t, 446, 500, 1.4f, 20); audio_sfx(SFX_CHIRP); break;   /* down over the carpet */
    case 6: vis_drop_tape(vis.x - 14, vis.y + 6, 556); vis_wait(t, 0.5f); break;
    case 7: vis_go(t, 462, 562, 0.6f, 10); break;      /* lands beside it: on the open rug, for the Dandy PC and its box stand from x 500 on */
    case 8: vis_wake_cat(t); vis.x1 = vis.x; vis.y1 = vis.y; vis_wait(t, vis.chase ? 6.0f : 1.2f); break;   /* hops about until the cat is close */
    case 9: vis_go(t, 470, 450, 0.9f, 40); vis.sc1 = 1; audio_sfx(SFX_CHIRP); break;
    case 10: vis_go(t, 300, 430, 0.9f, -20); break;
    case 11: vis_go(t, 210, 320, 0.8f, 0); break;
    case 12: vis_go(t, 158, 112, 0.9f, 0); vis.sc1 = 0.45f; vis_end_chase(t); break;
    default: vis_on = 0; break;
    }
}

/* Hazel the squirrel: off the sill, over the television, up the chimney breast to the pictures, down to
   the cat's present for a few of her Kitty Krunch, the tape, a lap of the rug with the cat behind her, and
   back up and out the way she came.  (A leg runs while vis.step is one past the case that set it up.) */
static void squirrel_steps(double t)
{
    int i;
    if (!vis_leg(t)) {
        if (vis.step == 18) {                                           /* the lap round the rug (the leg case 17 set) */
            float p = (float)(t - vis.t0) / vis.dur, nx, ny, ang = vis.lap = vis.a + p * 3.0f * 3.14159f;
            nx = RUG_X + 125 * cosf(ang); ny = RUG_Y + 32 * sinf(ang);
            if (p < 0.15f) { nx = vis.x0 + (nx - vis.x0) * p / 0.15f; ny = vis.y0 + (ny - vis.y0) * p / 0.15f; }    /* from where she stands onto the lap */
            vis.face = nx > vis.x ? 1 : -1;
            vis.x = nx; vis.y = ny;
        }
        return;
    }
    switch (vis.step++) {
    case 0: vis_go(t, 196, 210, 0.35f, 0); vis.sc1 = 1; break;          /* out onto the sill */
    case 1: vis_go(t, 216, 248, 0.35f, 14); break;                      /* the fruit bowl's rim */
    case 2: vis_go(t, 230, 290, 0.35f, 10); break;                      /* the top of the television */
    case 3: vis_go(t, 262, 474, 0.55f, 24); audio_sfx(SFX_BUMP); break; /* down to the floor */
    case 4: vis_go(t, 560, 452, run_time(560, 452, 300), 0); break;     /* along the hearth to the bricks */
    case 5: {                                           /* up the chimney breast */
        static const int pick[4] = {4, 3, 2, 1};
        for (i = 0; i < 4; i++) if (wall_state[pick[i]] == W_WALL && slot_img[pick[i]] < SELFIE(0)) { vis.slot = pick[i]; break; }
        vis_go(t, 560, 168, 1.3f, 0);                   /* (a climbing frame's pivot is her middle) */
        break; }
    case 6: vis_go(t, vis.slot >= 0 ? wx_[vis.slot] + 6 : 520, 194, run_time(vis.slot >= 0 ? wx_[vis.slot] + 6 : 520, 194, 220), 0); break;   /* along the mantel */
    case 7: vis_wait(t, 0.7f); break;                   /* up on her hind legs, reaching */
    case 8: vis_swap(t); vis_wait(t, 0.4f); break;
    case 9: vis_go(t, vis.x + 34, 548, 0.6f, 26); break;                 /* a leap down to the carpet */
    case 10: vis_go(t, (float)(r_present.x + 30), (float)(r_present.y + r_present.h + 8), run_time((float)(r_present.x + 30), (float)(r_present.y + r_present.h + 8), 280), 0); break;   /* to the cat's present */
    case 11:                                            /* up at it: the Kitty Krunch */
        vis.face = 1; vis_wait(t, 0.9f);
        if (!present_open) { Rect q = r_bag; present_open = 1; q.y -= 12; q.h += 12; dirty_addr(&q); dirty_addr(&r_present); }
        audio_sfx(SFX_RATTLE); room_toast(r_present, "Hazel has found the cat's Kitty Krunch!");
        break;
    case 12: kib_n = 4; kib_x = vis.x + 34; kib_y = vis.y + 2; audio_sfx(SFX_CHITTER); vis_wait(t, 1.2f); break;   /* a few spill out: head down */
    case 13: kib_n--; audio_sfx(SFX_CLICK); vis_wait(t, 1.2f); break;  /* one in her paws: crunch crunch */
    case 14: vis_wait(t, 1.0f); break;                                  /* and down for another */
    case 15: kib_n--; audio_sfx(SFX_CLICK); vis_wait(t, 1.0f); break;
    case 16:                                            /* the cat has woken to the sound of her snacks */
        kib_n = 0;
        vis_drop_tape(vis.x - 44 < 452 ? vis.x - 44 : 452, vis.y + 8, 552);
        vis_wake_cat(t);
        vis.a = atan2f((vis.y - RUG_Y) / 32, (vis.x - RUG_X) / 125);
        vis_wait(t, vis.chase ? 0.9f : 0.3f);
        break;
    case 17:                                            /* the lap: a turn and a half */
        vis.kind = V_GO; vis.t0 = (float)t; vis.dur = 3.6f; vis.arc = 0; vis.lap = vis.a; vis.sc0 = vis.sc1 = vis.sc; vis.x0 = vis.x; vis.y0 = vis.y;
        vis.x1 = RUG_X + 125 * cosf(vis.a + 3 * 3.14159f); vis.y1 = RUG_Y + 32 * sinf(vis.a + 3 * 3.14159f);
        break;
    case 18: vis_go(t, 262, 474, run_time(262, 474, 300), 0); audio_sfx(SFX_CHITTER); break;
    case 19: vis_go(t, 230, 290, 0.45f, 40); break;                     /* the big leap back onto the set */
    case 20: vis_go(t, 216, 248, 0.3f, 10); vis_end_chase(t); break;
    case 21: vis_go(t, 196, 210, 0.3f, 14); break;
    case 22: vis_go(t, 170, 190, 0.4f, 0); vis.sc1 = 0.5f; break;      /* and out */
    default: vis_on = 0; break;
    }
}

static void visitors_update(double t, double dt)
{
    Rect r;
    int overlay = deck_is_open() || rack_is_open() || games_is_open();
    if (vis_on) { r = vis_rect(); dirty_addr(&r); }
    if (tape_st) { r = tape_rect(); dirty_addr(&r); }
    if (kib_n) { Rect c; c.x = (int)kib_x - 10; c.y = (int)kib_y - 8; c.w = 24; c.h = 14; dirty_addr(&c); }
    /* the window: a visit now and then while it is open (the first time it is opened, always) */
    if (room_window_open()) {
        if (vis_open_t < 0) { vis_open_t = t; vis_gate = vis_seen < 2 || rand() % 3 != 0; }     /* both come once; after that, two openings in three */
        if (!vis_on && vis_gate && t - vis_open_t > 1.2 && t > vis_next && !overlay &&
            cat_state == CS_SLEEP && floor_count() == 0 && bag_state != 1)
            { vis_start(t); vis_seen++; }
    } else vis_open_t = -1;
    if (vis_on) {
        room_window_keep();
        float ox = vis.x, oy = vis.y;
        if (vis.who == CR_BIRD) bird_steps(t); else squirrel_steps(t);
        vis.dist += sqrtf((vis.x - ox) * (vis.x - ox) + (vis.y - oy) * (vis.y - oy)) / (vis.sc > 0.1f ? vis.sc : 1);
        if (vis.chase) vis_cat_target();
        if (!vis_on) { vis_next = t + VIS_GAP; vis_end_chase(t); vis.carry = 0; kib_n = 0; }
        if (vis_on) { r = vis_rect(); dirty_addr(&r); }
    }
    if (tape_st == 1) {                                 /* falling onto the carpet */
        tape_vy += (float)dt * 900; tape_y += tape_vy * (float)dt;
        if (tape_y >= tape_fy) { tape_y = tape_fy; tape_st = 2; audio_sfx(SFX_CLUNK); r = tape_rect(); room_toast(r, "She left a cassette! Click it."); }
        r = tape_rect(); dirty_addr(&r);
    }
}

/* the frame she shows now: gaits by the distance she has gone (critters.c), held poses by what she is doing */
static const Asset *vis_frame(double t)
{
    int st = vis.step, moving = vis.kind == V_GO;
    if (vis.who == CR_BIRD) {
        if (st == 6 && moving) return critter_still(CRP_GLIDE);        /* gliding down over the carpet */
        if (moving || st == 2 || st == 3) return critter_flap((int)(t * 36));
        if (st == 5) return critter_still(((int)((t - vis.t0) / 0.45) & 1) ? CRP_PERCH : CRP_PECK);
        if (st == 9) return fabsf(vis.x - vis.x1) > 1 ? critter_hop((int)(vis.dist * CR_BIRD_HOP_N / CR_BIRD_HOP_PX)) : critter_still(CRP_LOOK);
        return critter_still(CRP_PERCH);
    }
    if (st == 6 && moving) return critter_climb((int)(vis.dist * CR_SQ_CLIMB_N / CR_SQ_CLIMB_PX));
    if (moving) return critter_run((int)(vis.dist * CR_SQ_RUN_N / CR_SQ_RUN_PX));
    if (st == 8 || st == 9 || st == 12) return critter_still(CRP_REACH);       /* at the picture; at the present */
    if (st == 13 || st == 15) return critter_still(CRP_EAT);
    if (st == 14 || st == 16) return critter_still(((int)(t * 5) & 1) ? CRP_CHEW : CRP_SIT);
    return critter_still(CRP_SIT);
}

/* part 0: the tape and the paper scraps, under the cat; part 1: the visitor herself */
static void visitors_draw(double t, int part)
{
    if (part == 0) {
    if (kib_n) {                                        /* a little heap of the cat's kibble */
        int i, c = pal_nearest(92, 52, 30), h = pal_nearest(150, 96, 58);
        static const signed char at[4][2] = {{0, 0}, {-5, 1}, {5, 1}, {1, -3}};
        for (i = 0; i < kib_n; i++) { int x = (int)kib_x + at[i][0] - 2, y = (int)kib_y + at[i][1]; gfx_fill(x, y, 4, 3, c); gfx_fill(x, y, 2, 1, h); }
    }
    if (tape_st && critter_tape()) gfx_blit_xform(critter_tape(), (int)tape_x, (int)tape_y, tape_st == 1 ? 0.4f : -0.15f, 1, 1);
    return;
    }
    if (vis_on) {
        const Asset *f = vis_frame(t);
        if (vis.carry && vis.taken >= 0 && img_spr[vis.taken]) {        /* the picture she has taken */
            if (vis.who == CR_BIRD) gfx_blit_xform(img_spr[vis.taken], (int)vis.x - vis.face * 5, (int)vis.y + 8, vis.face * 0.15f, 0.42f * vis.sc, 0.42f * vis.sc);
            else if (vis.step >= 12 && vis.step <= 17) gfx_blit_xform(img_spr[vis.taken], (int)vis.x - vis.face * 58, (int)vis.y - 4, 1.2f, 0.4f, 0.4f);
        }
        if (f) gfx_blit_xform(f, (int)vis.x, (int)vis.y, 0, vis.face * vis.sc, vis.sc);
        if (vis.carry && vis.taken >= 0 && img_spr[vis.taken] && vis.who == CR_SQUIRREL && (vis.step < 12 || vis.step > 17) && vis.step != 6)
            gfx_blit_xform(img_spr[vis.taken], (int)vis.x + vis.face * 40, (int)vis.y - 17, vis.face * 0.35f, 0.38f * vis.sc, 0.38f * vis.sc);
    }
}

/* the cassette she left: picked up, it is on the rack and the shelf for the rest of the session */
static int visitors_click(int x, int y)
{
    Rect r = tape_rect();
    if (tape_st == 2 && rect_hit(&r, x, y)) {
        tape_st = 0; music_secret = 1;
        rack_refresh(); room_refresh_tapes();
        audio_sfx(SFX_JINGLE); room_sparkle(r);
        room_toast(r, "SECRET BONUS! It goes in the tape rack.");
        dirty_addr(&r);
        return 1;
    }
    if (vis_on && rect_hit(&(Rect){(int)vis.x - 44, (int)vis.y - 56, 88, 72}, x, y)) {      /* a word with the visitor */
        audio_sfx(vis.who == CR_BIRD ? SFX_CHIRP : SFX_CHITTER);
        room_toast(vis_rect(), vis.who == CR_BIRD ? "Ruby: chip, chip, chip!" : "Hazel: chk-chk-chk!");
        return 1;
    }
    return 0;
}
static int visitors_hover(int x, int y)
{
    Rect r = tape_rect();
    return (tape_st == 2 && rect_hit(&r, x, y)) || (vis_on && rect_hit(&(Rect){(int)vis.x - 44, (int)vis.y - 56, 88, 72}, x, y));
}
