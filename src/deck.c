/* Dandy Radio Corp integrated amplified cassette deck (close-up overlay). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "xmas.h"

enum { K_EJECT, K_STOP, K_REW, K_PLAY, K_FFWD, K_PAUSE, NKEYS };
enum { T_STOP, T_PLAY, T_REW, T_FFWD };
enum { N_BASS, N_TREBLE, N_BALANCE, N_VOLUME, NKNOBS };

static const char *key_names[NKEYS] = {"eject", "stop", "rew", "play", "ffwd", "pause"};
static const char *knob_names[NKNOBS] = {"bass", "treble", "balance", "volume"};

static int is_open = 0;
static int power = 0, door_open = 0, tape = -1, transport = T_STOP, paused = 0;
static int knob[NKNOBS] = {7, 7, 7, 10};
static int key_held = -1;                 /* momentary key under the mouse */
static float auto_close = 0;              /* door auto-close timer after insert */
static double tpos = 0;                   /* tape position in seconds */
static int side = 0;
#define TAPE_LEN (music_length())
#define COUNT_RATE 0.8
static float reel_angle = 0, needle[2] = {0, 0};
static int drag = -1, drag_y0, drag_x0, drag_v0, drag_moved;

/* the knobs and the reel hubs are drawn, not painted (src/knob.c) */
static Asset knob_art[NKNOBS], reel_art[8];
static int knob_drawn[NKNOBS];

/* The cassette's label, drawn: cream paper, a ruled line, and the tape's own name across it, so
   the label can never disagree with the lineup.  h may be less than the label's full height:
   that is the cassette caught turning over, and a name that does not fit is left off. */
#define LAB_W 160               /* seen in the open door */
#define LAB_H 15
#define WLAB_W 186              /* seen through the window */
#define WLAB_H 18
static void paper_label(int x, int y, int w, int h, int tape)
{
    const char *t = tape_titles[tape];
    gfx_fill(x, y, w, h, pal_nearest(238, 234, 216));
    if (h < 10) return;
    gfx_fill(x, y, w, 1, pal_nearest(255, 255, 240));
    gfx_fill(x, y + h - 2, w, 2, pal_nearest(176, 168, 148));
    if (h >= 18) gfx_text(x + (w - gfx_text_w(t)) / 2, y, t, PAL_BLACK);
    else gfx_text8(x + (w - (int)strlen(t) * 8) / 2, y + (h - 8) / 2, t, PAL_BLACK);
}

static const Asset *knob_face(int i)
{
    if (!knob_art[i].pix) return NULL;
    if (knob_drawn[i] != knob[i]) {
        knob_make(knob_art[i].pix, knob_art[i].w, knob[i] / 15.0f);
        knob_drawn[i] = knob[i];
    }
    return &knob_art[i];
}

static const Asset *a_deck, *a_meters_off, *a_lamp_off, *a_open, *a_lev_up, *a_lev_dn;

extern unsigned char rom_font8[256 * 8], rom_font[256 * 16];
/* The maker's badge: a black plate let into the brushed panel, in the manner of the hi-fi badges
   of the fifties and sixties.  A tuning fork stands in a gold ring, ringing; an arrow flies out
   of it under the name.  Drawn, not painted, so no dither ever touches it. */
#define BADGE_W 176
#define BADGE_H 32
static void deck_badge(int x, int y)
{
    static int gold, pale, deep;
    static const char *const big = "DANDY", *const small = "RADIO CORP";
    int i, r, b, px, cx = x + 17, cy = y + 16;
    if (!gold) { gold = pal_nearest(222, 176, 84); pale = pal_nearest(252, 236, 196); deep = pal_nearest(132, 84, 30); }
    for (r = 0; r < BADGE_H; r++) {                     /* the plate, its ends rounded, edged in gold */
        int in = r < 4 ? 4 - r : r > BADGE_H - 5 ? r - (BADGE_H - 5) : 0;
        gfx_fill(x + in, y + r, BADGE_W - 2 * in, 1, r < 1 ? pale : r > BADGE_H - 2 ? deep : gold);
        if (r > 0 && r < BADGE_H - 1) gfx_fill(x + in + 1, y + r, BADGE_W - 2 * in - 2, 1, PAL_BLACK);
    }
    for (r = -13; r <= 13; r++) for (b = -13; b <= 13; b++) {       /* the ring */
        int d = r * r + b * b;
        if (d <= 176 && d >= 128) gfx_pixel(cx + b, cy + r, r + b < -4 ? pale : r + b > 8 ? deep : gold);
    }
    /* the fork: two tines, the bend, the stem and its foot */
    gfx_fill(cx - 4, cy - 9, 2, 10, pale); gfx_fill(cx + 3, cy - 9, 2, 10, pale);
    gfx_fill(cx - 3, cy + 1, 2, 1, pale); gfx_fill(cx + 2, cy + 1, 2, 1, pale); gfx_fill(cx - 2, cy + 2, 5, 1, pale);
    gfx_fill(cx, cy + 3, 1, 6, pale); gfx_fill(cx - 1, cy + 8, 3, 2, pale);
    for (i = 0; i < 2; i++) for (r = -3; r <= 3; r++) {             /* and the note coming off it */
        int out = r * r > 4 ? 0 : 1;
        gfx_pixel(cx - 7 - i * 2 - out + (i && r * r > 8), cy - 5 + r, gold);
        gfx_pixel(cx + 8 + i * 2 + out - (i && r * r > 8), cy - 5 + r, gold);
    }
    /* DANDY: letters built for it, wide, leaning and joined by nothing but their slope.  Each is
       strokes on a 12 x 11 grid, four numbers apiece, drawn with a broad pen. */
    for (i = 0; big[i]; i++) {
        static const signed char D[] = {1,0,1,10, 1,0,8,0, 8,0,11,3, 11,3,11,7, 11,7,8,10, 8,10,1,10, -1};
        static const signed char A[] = {0,10,5,0, 5,0,7,0, 7,0,11,10, 3,6,9,6, -1};
        static const signed char N[] = {1,10,1,0, 1,0,11,10, 11,10,11,0, -1};
        static const signed char Y[] = {0,0,6,5, 12,0,6,5, 6,5,6,10, -1};
        const signed char *q = big[i] == 'D' ? D : big[i] == 'A' ? A : big[i] == 'N' ? N : Y;
        for (; *q >= 0; q += 4) {
            int n = abs(q[2] - q[0]) > abs(q[3] - q[1]) ? abs(q[2] - q[0]) : abs(q[3] - q[1]), k;
            for (k = 0; k <= 2 * n; k++) {
                r = q[1] + (q[3] - q[1]) * k / (2 * n);
                px = x + 40 + i * 24 + (q[0] * 4 + (q[2] - q[0]) * 4 * k / (2 * n)) * 5 / 16 + (10 - r) / 2;
                gfx_fill(px, y + 4 + r, 3, 1, r < 6 ? pale : gold);
                if (q[1] == q[3]) gfx_fill(px, y + 5 + r - 2 * (r == 10), 3, 1, r < 6 ? pale : gold);
            }
        }
    }
    /* the arrow, from the ring to the far end */
    gfx_fill(x + 33, y + 18, BADGE_W - 46, 1, gold);
    for (i = 0; i < 4; i++) gfx_fill(x + BADGE_W - 14 - i * 2, y + 18 - i, 2, 1 + 2 * i, gold);
    for (i = 0; i < 3; i++) gfx_fill(x + 34 + i * 4, y + 20 + i % 2, 3, 1, deep);      /* its feathers */
    for (i = 0; small[i]; i++) for (r = 0; r < 8; r++) for (b = 0; b < 8; b++)
        if (rom_font8[(unsigned char)small[i] * 8 + r] & (0x80 >> b)) gfx_pixel(x + 45 + i * 11 + b, y + 22 + r, pale);
}
static const Asset *a_doorwin, *a_bayview;
static const Asset *a_key[NKEYS][2], *a_reel[8], *a_dig[10][2];
static Rect r_panel, r_key[NKEYS], r_knob[NKNOBS], r_reel[2], r_dig[3], r_door, r_open, r_lever, r_vu[2], r_caption;
static Rect r_window, r_label;

void deck_init(void)
{
    char nm[24];
    int i, f;
    a_deck = dat_get("deck");
    a_meters_off = dat_get("d_meters_off");
    a_lamp_off = dat_get("d_lamp_off");
    a_doorwin = dat_get("d_doorwin");
    a_bayview = dat_get("d_bayview");
    r_window = dat_hot("d_window");
    r_label = dat_hot("d_label");
    a_open = dat_get("d_dooropen");
    a_lev_up = dat_get("d_lever_up");
    a_lev_dn = dat_get("d_lever_dn");
    for (i = 0; i < NKEYS; i++) {
        sprintf(nm, "k_%s_up", key_names[i]); a_key[i][0] = dat_get(nm);
        sprintf(nm, "k_%s_dn", key_names[i]); a_key[i][1] = dat_get(nm);
        sprintf(nm, "k_%s", key_names[i]); r_key[i] = dat_hot(nm);
    }
    for (i = 0; i < NKNOBS; i++) {
        sprintf(nm, "nk_%s", knob_names[i]); r_knob[i] = dat_hot(nm);
        knob_art[i].w = knob_art[i].h = r_knob[i].w;
        knob_art[i].x = r_knob[i].x; knob_art[i].y = r_knob[i].y;
        knob_art[i].pix = malloc((size_t)r_knob[i].w * r_knob[i].w);
        knob_drawn[i] = -1;
    }

    for (f = 0; f < 10; f++) {
        sprintf(nm, "g_%d", f); a_dig[f][0] = dat_get(nm);
        sprintf(nm, "g_%dh", f); a_dig[f][1] = dat_get(nm);
    }
    for (i = 0; i < 2; i++) { sprintf(nm, "hub%d", i); r_reel[i] = dat_hot(nm); }
    for (f = 0; f < 8; f++) {                     /* six-spoke hubs: eight frames over a sixth of a turn */
        int d = r_reel[0].w;
        reel_art[f].w = reel_art[f].h = d;
        reel_art[f].pix = malloc((size_t)d * d);
        if (reel_art[f].pix) reel_make(reel_art[f].pix, d, f * 3.14159265f / 24);
        a_reel[f] = &reel_art[f];
    }
    for (i = 0; i < 3; i++) { sprintf(nm, "digit%d", i); r_dig[i] = dat_hot(nm); }
    r_panel = dat_hot("deckpanel");
    r_door = dat_hot("d_door");
    r_open = dat_hot("d_dooropen");
    r_lever = dat_hot("d_lever");
    r_vu[0] = dat_hot("d_vu_l");
    r_vu[1] = dat_hot("d_vu_r");
    r_caption.x = r_panel.x; r_caption.y = r_panel.y - 24; r_caption.w = r_panel.w; r_caption.h = 22;
}

static double wind_to = -1;               /* a click on the liner card: wind the tape to this position, then play */
static float flip_t = -1;                 /* seconds into the automatic turn-over at the end of a side, or -1 */
static int flip_done = 0;
static int flip_blank = 0;                /* the turn-over found a blank side: stop instead of playing it */
static Rect overlay_rect(void) { Rect l = liner_rect(), u = rect_union(&r_panel, &r_caption); return rect_union(&u, &l); }
/* the track at the tape head (0-4) */
static int head_track(void)
{
    int i, t = 0;
    for (i = 1; i < 5; i++) if (music_entry_start(i) >= 0 && tpos >= music_entry_start(i) - 0.05) t = i;
    return t;
}

void deck_open(void) { if (!is_open) { is_open = 1; audio_sfx(SFX_CLICK); dirty_all(); } }
void deck_close(void) { if (is_open) { is_open = 0; drag = -1; key_held = -1; dirty_all(); } }
int deck_is_open(void) { return is_open; }
/* the largest rectangle of the deck picture, found by shrinking from its edges, that has no transparent pixel */
int deck_opaque(Rect *o)
{
    static Rect in;
    static int done = 0;
    if (!is_open) return 0;
    if (!done) {
        int x0 = 0, y0 = 0, x1 = a_deck->w, y1 = a_deck->h, changed = 1, x, y;
        done = 1;
        while (changed && x1 - x0 > 8 && y1 - y0 > 8) {
            changed = 0;
            for (x = x0; x < x1; x++) if (!a_deck->pix[y0 * a_deck->w + x]) { y0++; changed = 1; break; }
            for (x = x0; x < x1; x++) if (!a_deck->pix[(y1 - 1) * a_deck->w + x]) { y1--; changed = 1; break; }
            for (y = y0; y < y1; y++) if (!a_deck->pix[y * a_deck->w + x0]) { x0++; changed = 1; break; }
            for (y = y0; y < y1; y++) if (!a_deck->pix[y * a_deck->w + x1 - 1]) { x1--; changed = 1; break; }
        }
        in.x = a_deck->x + x0; in.y = a_deck->y + y0; in.w = x1 - x0; in.h = y1 - y0;
    }
    *o = in;
    return 1;
}

static void dirty_all_parts(void) { Rect r = overlay_rect(); dirty_addr(&r); }

/* the tape in the deck is what plays, whatever the Dandy PC played last */
static void own_tape(void) { if (tape >= 0 && music_from_queue()) music_load_side(tape, side); }

static void set_transport(int t)
{
    transport = t;
    if (t != T_PLAY) paused = 0;
    if (t == T_PLAY) { own_tape(); music_seek(tpos); }     /* before it starts: a side that had ended can start again */
    music_play(t == T_PLAY && !paused);
    dirty_all_parts();
}

/* XMAS TALK is the computer's own tape: it needs the Dandy PC, which is in a present
   until someone opens it.  Until then the deck declines the tape and says so out loud. */
int deck_tape_needs_pc(int t) { return t == 8 && !room_boxes_out(); }

void deck_stop(void)
{
    if (transport == T_PLAY || paused) { transport = T_STOP; paused = 0; music_play(0); dirty_all_parts(); }
}

void deck_insert(int t)
{
    tape = t; side = 0; wind_to = -1; flip_t = -1; flip_blank = 0;
    music_load_side(t, 0);
    tpos = 0;
    transport = T_STOP; paused = 0;
    if (!power) power = 1;
    door_open = 1;
    auto_close = 0.8f;
    audio_sfx(SFX_CLUNK);
    dirty_all_parts();
}

static int key_down(int k)
{
    if (k == key_held) return 1;
    switch (k) {
    case K_PLAY: return transport == T_PLAY;
    case K_REW: return transport == T_REW;
    case K_FFWD: return transport == T_FFWD;
    case K_PAUSE: return paused;
    }
    return 0;
}

static void press_key(int k)
{
    int ready = power && tape >= 0 && !door_open;
    wind_to = -1;
    if (flip_t >= 0) { flip_t = -1; flip_blank = 0; if (!flip_done) { side = !side; tpos = 0; music_load_side(tape, side); } ready = 0; }   /* a key during the turn-over: it finishes at once */
    audio_sfx(SFX_KEY);
    switch (k) {
    case K_EJECT:
        if (transport != T_STOP) set_transport(T_STOP);
        door_open = !door_open;
        auto_close = 0;
        audio_sfx(SFX_CLUNK);
        break;
    case K_STOP: set_transport(T_STOP); break;
    case K_PLAY:
        if (power && tape >= 0 && door_open) { door_open = 0; auto_close = 0; audio_sfx(SFX_CLUNK); ready = 1; }   /* PLAY shuts the door first */
        if (ready) set_transport(T_PLAY);
        break;
    case K_REW: if (ready) set_transport(transport == T_REW ? T_STOP : T_REW); break;
    case K_FFWD: if (ready) set_transport(transport == T_FFWD ? T_STOP : T_FFWD); break;
    case K_PAUSE:
        if (power) { paused = !paused; music_play(transport == T_PLAY && !paused); }
        break;
    }
    dirty_all_parts();
}

int deck_hover(int x, int y)
{
    int i;
    if (tape >= 0) {                              /* the liner card: lines light up under the pointer */
        Rect l = liner_rect();
        if (liner_hover(x, y)) dirty_addr(&l);
        if (rect_hit(&l, x, y)) return liner_hit(x, y) >= 0;
    }
    if (!rect_hit(&r_panel, x, y)) return 1;   /* click outside closes */
    for (i = 0; i < NKEYS; i++) if (rect_hit(&r_key[i], x, y)) return 1;
    for (i = 0; i < NKNOBS; i++) if (rect_hit(&r_knob[i], x, y)) return 1;
    if (rect_hit(&r_lever, x, y)) return 1;
    if (door_open && rect_hit(&r_open, x, y)) return 1;
    return 0;
}

int deck_mouse(void)
{
    int i;
    if (!is_open) return 0;
    if (drag >= 0) {
        if (mouse.buttons & 1) {
            int dv = (drag_y0 - mouse.y) / 6 + (mouse.x - drag_x0) / 6;
            int v = drag_v0 + dv;
            if (dv) drag_moved = 1;
            if (v < 0) v = 0;
            if (v > 15) v = 15;
            if (v != knob[drag]) { knob[drag] = v; dirty_addr(&r_knob[drag]); audio_sfx(SFX_CLICK); }
        } else {
            if (!drag_moved) {
                int dir = mouse.x < r_knob[drag].x + r_knob[drag].w / 2 ? -1 : 1;
                int v = knob[drag] + dir;
                if (v >= 0 && v <= 15) { knob[drag] = v; audio_sfx(SFX_CLICK); }
                dirty_addr(&r_knob[drag]);
            }
            drag = -1;
        }
        return 1;
    }
    if (key_held >= 0 && (mouse.released & 1)) {
        int k = key_held;
        key_held = -1;
        dirty_addr(&r_key[k]);
    }
    if (!(mouse.pressed & 1)) return 1;
    if (tape >= 0) {                              /* a click on a liner line winds the tape to that track */
        Rect l = liner_rect();
        if (rect_hit(&l, mouse.x, mouse.y)) {
            int h = liner_hit(mouse.x, mouse.y);
            if (h >= 0) {                         /* a title: switch on if need be, wind there, and play it */
                double target;
                power = 1; flip_t = -1; flip_blank = 0; own_tape();
                if (door_open) { door_open = 0; auto_close = 0; }
                if (h / 5 != side) { side = h / 5; tpos = 0; music_load_side(tape, side); audio_sfx(SFX_CLUNK); }
                target = music_entry_start(h % 5);
                if (target >= 0) {
                    audio_sfx(SFX_KEY);
                    if (fabs(target - tpos) < 1.0) { tpos = target; wind_to = -1; paused = 0; set_transport(T_PLAY); }
                    else { wind_to = target; set_transport(target > tpos ? T_FFWD : T_REW); }
                }
            }
            dirty_all_parts();
            return 1;
        }
    }
    if (!rect_hit(&r_panel, mouse.x, mouse.y)) { deck_close(); return 1; }
    for (i = 0; i < NKEYS; i++)
        if (rect_hit(&r_key[i], mouse.x, mouse.y)) {
            key_held = i;
            press_key(i);
            return 1;
        }
    for (i = 0; i < NKNOBS; i++)
        if (rect_hit(&r_knob[i], mouse.x, mouse.y)) {
            drag = i; drag_x0 = mouse.x; drag_y0 = mouse.y; drag_v0 = knob[i]; drag_moved = 0;
            return 1;
        }
    if (rect_hit(&r_lever, mouse.x, mouse.y)) {
        power = !power;
        if (!power) { transport = T_STOP; paused = 0; wind_to = -1; music_play(0); }
        audio_sfx(SFX_CLUNK);
        dirty_all_parts();
        return 1;
    }
    if (door_open && tape >= 0 && rect_hit(&r_open, mouse.x, mouse.y) && mouse.y < r_open.y + r_open.h / 2) {
        /* flip the cassette over */
        side = !side; tpos = 0; wind_to = -1;
        music_load_side(tape, side);
        audio_sfx(SFX_CLUNK);
        dirty_all_parts();
        return 1;
    }
    if (door_open && rect_hit(&r_open, mouse.x, mouse.y)) {
        deck_close();
        rack_open();
        return 1;
    }
    return 1;
}

void deck_update(double t, double dt)
{
    if(is_open && tape>=0)liner_animate(t,music_playing());
    float speed = 0;
    int i;
    (void)t;
    if (auto_close > 0) {
        auto_close -= (float)dt;
        if (auto_close <= 0) {
            door_open = 0;
            audio_sfx(SFX_CLUNK);
            if (power && tape >= 0) set_transport(T_PLAY);
            dirty_all_parts();
        }
    }
    if (power && tape >= 0 && !door_open) {
        if (transport == T_PLAY && !paused) speed = (float)music_tempo_ratio();
        else if (transport == T_FFWD) speed = 60;         /* a whole side in five seconds */
        else if (transport == T_REW) speed = -60;
    }
    if (games_music_on()) speed = 0;              /* the cassette stops while a video game is on, and carries on afterwards */
    if (speed != 0) {
        double prev = tpos;
        /* While playing, the counter follows the music itself (it may be held up, by speech being made or a
           game on screen); the tape is never yanked to match the clock, which made the talk tape repeat itself. */
        if (transport == T_PLAY) { double mp = music_pos(); tpos = mp > tpos || mp < tpos - 1.5 ? mp : tpos; }
        else tpos += speed * dt;
        if (tpos <= 0 && transport == T_REW) {           /* rewound to the start: stop, or play if the first title was asked for */
            int go = wind_to >= 0;
            tpos = 0; wind_to = -1; set_transport(go ? T_PLAY : T_STOP);
        }
        if (tpos < 0) tpos = 0;
        if (tpos >= TAPE_LEN) {
            int played_out = transport == T_PLAY;
            tpos = TAPE_LEN; wind_to = -1; set_transport(T_STOP);
            if (played_out && flip_t < 0) { flip_t = 0; flip_done = 0; audio_sfx(SFX_CLUNK); }      /* played to the end: turn it over */
        }
        if (wind_to >= 0 && ((transport == T_FFWD && tpos >= wind_to) || (transport == T_REW && tpos <= wind_to))) {
            tpos = wind_to; wind_to = -1; set_transport(T_PLAY);        /* arrived at the chosen track */
        }
        reel_angle += (float)((speed > 14 ? 14 : speed < -14 ? -14 : speed) * dt * 1.6);      /* the reels blur rather than strobe when winding */
        if (is_open && ((int)(prev * COUNT_RATE * 4) != (int)(tpos * COUNT_RATE * 4))) {
            for (i = 0; i < 3; i++) dirty_addr(&r_dig[i]);
        }
        if (is_open) { dirty_addr(&r_reel[0]); dirty_addr(&r_reel[1]); }
    }
    /* The end of a side: the deck turns the tape over by itself and plays the other side.
       0.0 stop, 0.4 door opens, 0.5-1.5 the cassette lifts, turns over and drops back, 1.7 door shuts, 2.1 play. */
    if (transport == T_PLAY && music_ended() && flip_t < 0) { tpos = TAPE_LEN; set_transport(T_STOP); audio_sfx(SFX_CLUNK); flip_t = 0; flip_done = 0; }
    if (flip_t >= 0) {
        float was = flip_t;
        flip_t += (float)dt;
        if (!power || tape < 0) flip_t = -1;
        else {
            if (was < 0.4f && flip_t >= 0.4f) { door_open = 1; auto_close = 0; audio_sfx(SFX_CLUNK); }
            if (!flip_done && flip_t >= 1.0f) {
                flip_done = 1; side = !side; tpos = 0; music_load_side(tape, side); audio_sfx(SFX_WHOOSH);
                /* Nothing is recorded on the side we just turned to.  An auto-reverse deck keeps
                   playing, so go back to the side that has the music and play that again.  Only a
                   tape with nothing on either side has nowhere to go: that one stops. */
                if (music_side_empty()) {
                    side = !side; music_load_side(tape, side);
                    flip_blank = music_side_empty();
                }
            }
            if (was < 1.7f && flip_t >= 1.7f) { door_open = 0; audio_sfx(SFX_CLUNK); }
            if (flip_t >= 2.1f) {
                flip_t = -1;
                if (flip_blank) {
                    flip_blank = 0; tpos = 0; set_transport(T_STOP);
                    if (!is_open) { Rect q = dat_hot("h_deck"); room_toast(q, "There is nothing recorded on this tape."); }
                } else {
                    set_transport(T_PLAY);
                    if (!is_open) { Rect q = dat_hot("h_deck"); room_toast(q, side ? "The tape turns over: side B." : "The tape turns over: side A."); }
                }
            }
        }
        if (is_open) dirty_all_parts();
    }
    {   /* refresh caption when the song changes */
        static int last_track = -1;
        int ht = tape >= 0 ? head_track() + side * 5 : -1;
        if (is_open && ht != last_track) { last_track = ht; dirty_all_parts(); }
    }

    /* audio controls follow the knobs */
    actl.bass = knob[N_BASS] / 15.0f;
    actl.treble = knob[N_TREBLE] / 15.0f;
    actl.balance = knob[N_BALANCE] / 15.0f;
    actl.volume = knob[N_VOLUME] / 15.0f;
    actl.mute = !power && !music_playing();       /* off, the tape is silent; a song from the Dandy PC is not the tape */

    for (i = 0; i < 2; i++) {
        float lvl = power ? (i ? actl.vu_r : actl.vu_l) : 0;
        float target = power ? -0.85f + 1.6f * sqrtf(lvl) : -0.95f;
        float k = (float)(dt * (target > needle[i] ? 14 : 5));
        if (k > 1) k = 1;
        needle[i] += (target - needle[i]) * k;
        if (is_open) dirty_addr(&r_vu[i]);
    }
}

static void draw_needle(int i, const Rect *clip)
{
    Rect face = r_vu[i], c;
    int cx, cy, len, x1, y1;
    float a = needle[i];
    face.x += 6; face.y += 6; face.w -= 12; face.h -= 12;
    if (!rect_overlap(clip, &face)) return;
    c.x = face.x > clip->x ? face.x : clip->x;
    c.y = face.y > clip->y ? face.y : clip->y;
    c.w = (face.x + face.w < clip->x + clip->w ? face.x + face.w : clip->x + clip->w) - c.x;
    c.h = (face.y + face.h < clip->y + clip->h ? face.y + face.h : clip->y + clip->h) - c.y;
    gfx_clip(&c);
    cx = r_vu[i].x + r_vu[i].w / 2;
    cy = r_vu[i].y + r_vu[i].h + r_vu[i].h / 3;
    len = r_vu[i].h + r_vu[i].h / 6;
    x1 = cx + (int)(sinf(a) * len);
    y1 = cy - (int)(cosf(a) * len);
    gfx_line(cx, cy, x1, y1, PAL_NEEDLE);
    gfx_line(cx + 1, cy, x1 + 1, y1, PAL_NEEDLE);
    gfx_line(cx + 2, cy, x1 + 2, y1, PAL_AMBERDIM);
    gfx_clip(clip);
}

void deck_draw(const Rect *clip)
{
    Rect ov = overlay_rect();
    int i;
    if (!is_open || !rect_overlap(clip, &ov)) return;
    gfx_clip(clip);
    gfx_blit(a_deck, a_deck->x, a_deck->y);
    {   /* small pieces redraw sixty times a second; lettering they do not touch is skipped */
        Rect q; q.x = a_deck->x + 530; q.y = a_deck->y + 15; q.w = BADGE_W; q.h = BADGE_H;
        if (rect_overlap(clip, &q)) deck_badge(q.x, q.y);
    }
    if (!power) {
        gfx_blit_opaque(a_meters_off, a_meters_off->x, a_meters_off->y);
        gfx_blit_opaque(a_lamp_off, a_lamp_off->x, a_lamp_off->y);
    }
    if (door_open) {
        gfx_blit_opaque(a_open, a_open->x, a_open->y);
        if (tape >= 0) {
            int lx = r_open.x + (r_open.w - LAB_W) / 2, ly = r_open.y + r_open.h / 6;
            if (flip_t >= 0.5f && flip_t < 1.5f) {
                /* turning over: the cassette lifts and is squeezed flat, then opens out again showing the other side */
                float p = flip_t - 0.5f, k = fabsf(cosf(p * 3.14159f));
                int hh = (int)(LAB_H * k + 0.5f), lift = (int)(14 * sinf(p * 3.14159f)), top = ly + (LAB_H - hh) / 2 - lift;
                if (hh > 0) { paper_label(lx, top, LAB_W, hh, tape); gfx_fill(lx, top - 1, LAB_W, 1, PAL_BLACK); gfx_fill(lx, top + hh, LAB_W, 1, PAL_BLACK); }
            } else paper_label(lx, ly, LAB_W, LAB_H, tape);
            if (flip_t >= 0) gfx_text8(lx + LAB_W - 14, ly + 3, side ? "B" : "A", PAL_BLACK);
        }
    } else if (rect_overlap(clip, &r_window)) {
        /* closed door: the cassette is seen only through the door window */
        int f = ((int)(reel_angle * 8 * 6 / 6.28318f) % 8 + 8) % 8;
        if (tape >= 0) {
            const Asset *c = cass_art(tape, power);      /* each tape has its own shell */
            gfx_fill(r_window.x, r_window.y, r_window.w, r_window.h, PAL_BLACK);
            gfx_blit_opaque(c, c->x, c->y);
            gfx_text8(r_label.x + 4, r_label.y + r_label.h - 30, side ? "B" : "A", PAL_BLACK);
            paper_label(r_label.x + (r_label.w - WLAB_W) / 2, r_label.y + r_label.h - WLAB_H - 1, WLAB_W, WLAB_H, tape);
            for (i = 0; i < 2; i++) gfx_blit(a_reel[f], r_reel[i].x, r_reel[i].y);
        } else {
            gfx_blit_opaque(a_bayview, a_bayview->x, a_bayview->y);
        }
        gfx_blit(a_doorwin, a_doorwin->x, a_doorwin->y);
    }
    {
        const Asset *lv = power ? a_lev_up : a_lev_dn;
        gfx_blit_opaque(lv, lv->x, lv->y);
    }
    for (i = 0; i < NKEYS; i++) {
        const Asset *k = a_key[i][key_down(i)];
        gfx_blit_opaque(k, k->x, k->y);
    }
    for (i = 0; i < NKNOBS; i++) {
        const Asset *k = knob_face(i);
        if (k) gfx_blit(k, k->x, k->y);
    }
    {
        double c = tpos * COUNT_RATE;
        int n = (int)c % 1000;
        double frac = c - floor(c);
        int d[3]; d[0] = n / 100; d[1] = n / 10 % 10; d[2] = n % 10;
        for (i = 0; i < 3; i++) {
            int rolling = 0;
            if (i == 2) rolling = frac > 0.5;
            else if (i == 1) rolling = d[2] == 9 && frac > 0.5;
            else rolling = d[2] == 9 && d[1] == 9 && frac > 0.5;
            gfx_blit_opaque(a_dig[d[i]][rolling], r_dig[i].x, r_dig[i].y);
        }
    }
    for (i = 0; i < 2; i++) draw_needle(i, clip);
    {   /* what the deck is doing is written on the cassettes too, and anything that moves in the room behind redraws through them */
        char cap[80];
        Rect l = liner_rect();
        const char *state = !power ? "POWER OFF" : door_open ? "DOOR OPEN" : paused ? "PAUSED" : wind_to >= 0 ? "WINDING" :
                            transport == T_PLAY ? "PLAYING" : transport == T_REW ? "REWIND" : transport == T_FFWD ? "FAST FWD" : "STOPPED";
        if (tape >= 0) {
            /* the cassette names the track; the caption only says which tape and what the deck is doing */
            if (rect_overlap(clip, &l)) liner_draw(clip, tape, tape_titles[tape], side, head_track(), state);
            gfx_clip(clip);
            sprintf(cap, "%s  SIDE %c  -  %s  (click a title on the card)", tape_titles[tape], side ? 'B' : 'A', state);
        }
        else strcpy(cap, power ? "NO TAPE - press EJECT and click the bay" : "Flip the POWER lever");
        gfx_fill(r_caption.x + 4, r_caption.y + 1, gfx_text_w(cap) + 10, 19, PAL_BLACK);
        gfx_fill(r_caption.x + r_caption.w - gfx_text_w("ESC closes") - 12, r_caption.y + 1, gfx_text_w("ESC closes") + 10, 19, PAL_BLACK);
        gfx_text(r_caption.x + 9, r_caption.y + 3, cap, PAL_AMBER);
        gfx_text(r_caption.x + r_caption.w - gfx_text_w("ESC closes") - 7, r_caption.y + 3, "ESC closes", PAL_LGRAY);
    }
}
