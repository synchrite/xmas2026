/* Wooden cassette rack - expanded tape selection view, drawn rather than painted.
 *
 * There was a painted rack: a 495x500 picture of a wooden unit with nine cassette spines in
 * it, 126,625 bytes packed, the second largest thing on the floppy.  The owner asked for it
 * to go and for the program to draw one instead, with only a few tapes, so that the SNES
 * conversions have somewhere to live.  The painted art is archived, not deleted.
 *
 * What is lost: the nine hand-painted spine labels, the holly and the pixel Santas and the
 * sunset.  They are lettered now instead.  The small crops of them that the deck shows in its
 * bay and window are built separately and are unaffected, so the artwork survives where it is
 * seen close up.
 *
 * The unit sizes itself to however many tapes have something on them, in as many columns as
 * it takes to fit the screen, so adding or removing a tape needs nothing here.
 */
#include <stdio.h>
#include <string.h>
#include "xmas.h"

#define SPINE_H  40             /* a spine, and the step from one to the next */
#define SPINE_P  47
#define COL_W   248             /* a column of spines, including its margins */

static int is_open = 0, hover = -1;
static Rect r_panel, r_tape[NUM_TAPES], r_caption;
static int n_shown, shown[NUM_TAPES];           /* the tapes that have anything on them */
static int ncols, percol;
static int c_rail, c_frame, c_back, c_lip, c_label, spine_col[NUM_TAPES];

void rack_init(void)
{
    r_caption.h = 20;
}

static int tape_shown(int i)
{
    int k;
    for (k = 0; k < n_shown; k++) if (shown[k] == i) return 1;
    return 0;
}

/* Worked out the first time the rack is opened, not in rack_init: whether a tape has
   anything on it is a question for the song book, which is not read until later. */
static void rack_setup(void)
{
    static int done = 0;
    int i, room, w, h;
    if (done) return;
    done = 1;
    for (i = 0; i < NUM_TAPES; i++) if (music_tape_used(i)) shown[n_shown++] = i;
    if (!n_shown) { shown[n_shown++] = 0; }
    room = (SCR_H - 76) / SPINE_P;                      /* spines that fit in one column */
    if (room < 1) room = 1;
    ncols = (n_shown + room - 1) / room;
    percol = (n_shown + ncols - 1) / ncols;             /* evened out over the columns */
    w = COL_W * ncols;
    h = 18 + percol * SPINE_P + 10;
    r_panel.x = (SCR_W - w) / 2;
    r_panel.y = (SCR_H - h) / 2 + 8;
    r_panel.w = w;
    r_panel.h = h;
    if (r_panel.y < 24) r_panel.y = 24;
    r_caption.x = r_panel.x;
    r_caption.y = r_panel.y - 20;
    r_caption.w = r_panel.w;
    /* walnut, as the painted unit was: a mid rail, a lit top, a shadowed plinth */
    c_rail  = pal_nearest(104, 62, 30);
    c_frame = pal_nearest(156,100, 52);
    c_back  = pal_nearest( 44, 24, 12);
    c_lip   = pal_nearest(182,126, 70);
    c_label = pal_nearest(236,232,216);
    for (i = 0; i < n_shown; i++) {
        static const unsigned char sp[6][3] = {{150, 26, 30}, {20, 86, 52}, {34, 56, 128},
                                               {124, 78, 24}, {86, 40, 96}, {28, 92, 104}};
        Rect *r = &r_tape[shown[i]];
        spine_col[i] = pal_nearest(sp[i % 6][0], sp[i % 6][1], sp[i % 6][2]);
        r->x = r_panel.x + 16 + (i / percol) * COL_W;
        r->y = r_panel.y + 14 + (i % percol) * SPINE_P;
        r->w = COL_W - 32;
        r->h = SPINE_H;
    }
}

void rack_open(void) { if (!is_open) { rack_setup(); is_open = 1; hover = -1; audio_sfx(SFX_CLICK); dirty_all(); } }
void rack_close(void) { if (is_open) { is_open = 0; dirty_all(); } }
int rack_is_open(void) { return is_open; }

static void dirty_tape(int i)
{
    if (i >= 0) dirty_add(r_tape[i].x - 4, r_tape[i].y - 4, r_tape[i].w + 8, r_tape[i].h + 8);
}

int rack_hover(int x, int y)
{
    int i;
    if (rect_hit(&r_panel, x, y)) return 1;

    for (i = 0; i < NUM_TAPES; i++) if (tape_shown(i) && rect_hit(&r_tape[i], x, y)) return 1;
    return 0;
}

int rack_mouse(void)
{
    int i, h = -1;
    if (!is_open) return 0;
    for (i = 0; i < NUM_TAPES; i++) if (tape_shown(i) && rect_hit(&r_tape[i], mouse.x, mouse.y)) h = i;
    if (h != hover) { dirty_tape(hover); dirty_tape(h); hover = h; }
    if (mouse.pressed & 1) {
        if (h >= 0 && deck_tape_needs_pc(h)) {
            /* the talking tape is no use without the computer it talks through: shut the
               rack so the message is seen, and point it at the presents under the tree */
            Rect g = dat_hot("h_gift1");
            rack_close();
            room_toast(g, "OPEN SOME PRESENTS FIRST.");
            say_line("Open some presents first.");
        } else if (h >= 0) {
            rack_close();
            deck_insert(h);
            deck_open();
        } else if (!rect_hit(&r_panel, mouse.x, mouse.y)) {
            rack_close();
        }
    }
    return 1;
}

void rack_update(double t, double dt) { (void)t; (void)dt; }

/* The unit: a walnut carcass, a well for the spines to stand in, a shelf board under each,
   and a spine with a paper label lettered with the tape's name. */
static void draw_rack(void)
{
    const Rect *u = &r_panel;
    int i;
    gfx_fill(u->x, u->y, u->w, u->h, c_rail);                       /* the carcass */
    gfx_fill(u->x, u->y, u->w, 3, c_lip);                           /* lit along the top */
    gfx_fill(u->x, u->y, 3, u->h, c_lip);
    gfx_fill(u->x + u->w - 4, u->y, 4, u->h, c_back);               /* shaded down the right */
    gfx_fill(u->x, u->y + u->h - 5, u->w, 5, c_back);
    for (i = 0; i < ncols; i++) {                                   /* a well for each column */
        int wx = u->x + 10 + i * COL_W;
        gfx_fill(wx, u->y + 11, COL_W - 20, u->h - 21, c_back);
        gfx_fill(wx, u->y + 11, COL_W - 20, 2, c_frame);
    }
    for (i = 0; i < n_shown; i++) {
        const Rect *r = &r_tape[shown[i]];
        const char *t = tape_titles[shown[i]];
        int lw = gfx_text_w(t), lh = r->h - 16;
        gfx_fill(r->x, r->y, r->w, r->h, spine_col[i]);             /* the tape's spine */
        gfx_fill(r->x, r->y, r->w, 2, c_label);                     /* its lit top edge */
        gfx_fill(r->x, r->y + r->h - 3, r->w, 3, PAL_BLACK);
        gfx_fill(r->x + 5, r->y + 5, r->w - 10, 1, PAL_AMBER);      /* a gold hairline */
        gfx_fill(r->x + 5, r->y + r->h - 8, r->w - 10, 1, PAL_AMBER);
        gfx_fill(r->x + 12, r->y + 7, r->w - 24, lh, c_label);      /* the paper */
        gfx_fill(r->x + 12, r->y + 7, r->w - 24, 1, PAL_WHITE);
        gfx_fill(r->x + 12, r->y + 6 + lh, r->w - 24, 1, PAL_BLACK);
        if (lw < r->w - 28) gfx_text(r->x + (r->w - lw) / 2, r->y + 7 + (lh - 14) / 2, t, PAL_BLACK);
        else gfx_text8(r->x + 15, r->y + 7 + (lh - 8) / 2, t, PAL_BLACK);
        gfx_fill(r->x - 4, r->y + r->h + 1, r->w + 8, 4, c_rail);   /* the shelf board under it */
        gfx_fill(r->x - 4, r->y + r->h + 1, r->w + 8, 1, c_frame);
    }
}

void rack_draw(const Rect *clip)
{
    Rect ov;
    if (!is_open) return;
    ov = rect_union(&r_panel, &r_caption);
    if (!rect_overlap(clip, &ov)) return;
    gfx_clip(clip);
    draw_rack();
    if (hover >= 0) {
        Rect r = r_tape[hover];
        int k;
        for (k = 0; k < 2; k++) {
            gfx_fill(r.x - 3 + k, r.y - 3 + k, r.w + 6 - 2 * k, 1, PAL_AMBER);
            gfx_fill(r.x - 3 + k, r.y + r.h + 2 - k, r.w + 6 - 2 * k, 1, PAL_AMBER);
            gfx_fill(r.x - 3 + k, r.y - 3 + k, 1, r.h + 6 - 2 * k, PAL_AMBER);
            gfx_fill(r.x + r.w + 2 - k, r.y - 3 + k, 1, r.h + 6 - 2 * k, PAL_AMBER);
        }
    }
    gfx_fill(r_caption.x + 2, r_caption.y + 1, gfx_text_w("Pick a tape for the Dandy deck") + 10, 18, PAL_BLACK);
    gfx_text(r_caption.x + 7, r_caption.y + 2, "Pick a tape for the Dandy deck", PAL_AMBER);
}
