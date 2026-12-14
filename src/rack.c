/* Wooden cassette rack - expanded tape selection view. */
#include <stdio.h>
#include "xmas.h"

static int is_open = 0, hover = -1;
static const Asset *a_rack;
static Rect r_panel, r_tape[NUM_TAPES], r_caption;

/* The second shelf.  The painted rack holds nine tapes and there is no tenth slot in the
   picture, so the extra tapes get a unit of their own, drawn from rectangles beside it,
   in the painted rack's own colours - which are read out of the painted rack itself, so
   the two cannot drift apart.  It is there only when there is something on it: on a build
   without the owner's tracker modules those tapes do not exist, and with none of the extra
   tapes on it at all there is no shelf and the painted rack stays where it has always been.

   However many extra tapes there are, the shelf takes them: it lists the ones that are
   really there rather than counting from the first, so a tape with nothing on it leaves no
   hole; it gives each a spine colour from a cycle rather than from a table of three; and
   when a column would run off the bottom of the screen it starts another column beside it.
   Adding a tape is a line in tape_titles and nothing here. */
#define SHELF_MAX (NUM_TAPES - NUM_SHELF1)
static int shelf_n, dx;                  /* how many extra tapes, and how far the rack moves */
static int shelf_tape[SHELF_MAX];        /* shelf place -> tape, for the tapes that exist */
static Rect r_shelf;
static int c_frame, c_rail, c_back, c_lip, c_label;
static int spine_col[SHELF_MAX];
static int shelf_cols, shelf_percol, shelf_colw;

static int rack_pix(int x, int y)        /* a colour out of the painted rack */
{
    if (!a_rack || !a_rack->pix) return PAL_BLACK;
    if (x < 0) x = 0;
    if (x >= a_rack->w) x = a_rack->w - 1;
    if (y < 0) y = 0;
    if (y >= a_rack->h) y = a_rack->h - 1;
    return a_rack->pix[y * a_rack->w + x];
}

void rack_init(void)
{
    char nm[16];
    int i;
    a_rack = dat_get("rack");
    r_panel = dat_hot("rackpanel");
    for (i = 0; i < NUM_SHELF1; i++) { sprintf(nm, "tape%d", i); r_tape[i] = dat_hot(nm); }   /* only the painted ones are in the picture */
    r_caption.x = r_panel.x; r_caption.y = r_panel.y - 20; r_caption.w = r_panel.w; r_caption.h = 20;
    if (r_caption.y < 0) r_caption.y = 0;
}

static int shelf_place(int tape)          /* where this tape sits on the drawn shelf, or -1 */
{
    int k;
    for (k = 0; k < shelf_n; k++) if (shelf_tape[k] == tape) return k;
    return -1;
}
static int tape_shown(int i) { return i < NUM_SHELF1 || shelf_place(i) >= 0; }

/* Worked out the first time the rack is opened, not in rack_init: whether the extra tapes
   have anything on them is a question for the song book, which is not read until later. */
static void shelf_setup(void)
{
    int i;
    static int done = 0;
    if (done) return;
    done = 1;
    for (i = NUM_SHELF1; i < NUM_TAPES; i++) if (music_tape_used(i)) shelf_tape[shelf_n++] = i;
    if (!shelf_n) return;
    {
        int gap = 14, cw = 232, pitch = r_tape[1].y - r_tape[0].y, room, sw;
        room = (SCR_H - 6 - r_panel.y - 22) / (pitch > 0 ? pitch : 1);     /* tapes in one column */
        if (room < 1) room = 1;
        shelf_cols = (shelf_n + room - 1) / room;
        shelf_percol = (shelf_n + shelf_cols - 1) / shelf_cols;            /* evened out over them */
        shelf_colw = cw;
        sw = cw * shelf_cols;
        dx = -((sw + gap) / 2);                       /* both units together, still centred */
        r_shelf.x = r_panel.x + dx + r_panel.w + gap;
        r_shelf.y = r_panel.y;
        r_shelf.w = sw;
        r_shelf.h = 16 + shelf_percol * pitch + 6;    /* as tall as it needs to be, no more */
        if (r_shelf.x + r_shelf.w > SCR_W - 6) r_shelf.x = SCR_W - 6 - r_shelf.w;
        if (r_shelf.x < 2) { r_shelf.x = 2; }
        /* the painted rack's own woodwork, sampled: a side rail, the back between two
           spines, the lit top edge */
        c_rail  = rack_pix(6, a_rack->h / 2);                 /* a side rail */
        c_frame = rack_pix(a_rack->w / 2, 5);                 /* the lit top rail */
        c_back  = rack_pix(a_rack->w / 2, a_rack->h - 6);     /* the plinth, in shadow */
        c_lip   = rack_pix(12, 6);                            /* the bright corner */
        c_label = pal_nearest(236, 232, 216);
        {   /* a spine colour each, cycled, so any number of tapes gets one */
            static const unsigned char sp[6][3] = {{150, 26, 30}, {20, 86, 52}, {34, 56, 128},
                                                   {124, 78, 24}, {86, 40, 96}, {28, 92, 104}};
            for (i = 0; i < shelf_n; i++)
                spine_col[i] = pal_nearest(sp[i % 6][0], sp[i % 6][1], sp[i % 6][2]);
        }
    }
    r_panel.x += dx;
    r_caption.x = r_panel.x;
    for (i = 0; i < NUM_SHELF1; i++) r_tape[i].x += dx;
    for (i = 0; i < shelf_n; i++) {                 /* the drawn slots, in the same rhythm */
        Rect *r = &r_tape[shelf_tape[i]];
        *r = r_tape[0];
        r->x = r_shelf.x + 15 + (i / shelf_percol) * shelf_colw;
        r->w = shelf_colw - 30;
        r->y = r_shelf.y + 14 + (i % shelf_percol) * (r_tape[1].y - r_tape[0].y);
    }
}

void rack_open(void) { if (!is_open) { shelf_setup(); is_open = 1; hover = -1; audio_sfx(SFX_CLICK); dirty_all(); } }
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
    if (shelf_n && rect_hit(&r_shelf, x, y)) return 1;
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
        } else if (!rect_hit(&r_panel, mouse.x, mouse.y) && !(shelf_n && rect_hit(&r_shelf, mouse.x, mouse.y))) {
            rack_close();
        }
    }
    return 1;
}

void rack_update(double t, double dt) { (void)t; (void)dt; }

/* The drawn shelf: a carcass in the painted rack's wood, a shelf board under each tape,
   and a spine with a paper label, the way the painted ones are. */
static void draw_shelf(void)
{
    int i;
    const Rect *s = &r_shelf;
    gfx_fill(s->x, s->y, s->w, s->h, c_rail);                       /* the carcass */
    gfx_fill(s->x, s->y, s->w, 3, c_lip);                           /* lit along the top */
    gfx_fill(s->x, s->y, 3, s->h, c_lip);
    gfx_fill(s->x + s->w - 4, s->y, 4, s->h, c_back);               /* shaded down the right */
    gfx_fill(s->x, s->y + s->h - 5, s->w, 5, c_back);
    gfx_fill(s->x + 10, s->y + 11, s->w - 20, s->h - 21, c_back);   /* the well it stands in */
    gfx_fill(s->x + 10, s->y + 11, s->w - 20, 2, c_frame);
    for (i = 0; i < shelf_n; i++) {
        const Rect *r = &r_tape[shelf_tape[i]];
        const char *t = tape_titles[shelf_tape[i]];
        int lw = gfx_text_w(t), lh = r->h - 16;
        gfx_fill(r->x, r->y, r->w, r->h, spine_col[i]);             /* the tape's spine */
        gfx_fill(r->x, r->y, r->w, 2, c_label);                     /* its lit top edge */
        gfx_fill(r->x, r->y + r->h - 3, r->w, 3, PAL_BLACK);
        gfx_fill(r->x + 5, r->y + 5, r->w - 10, 1, PAL_AMBER);       /* a gold hairline, as painted */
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
    if (shelf_n) ov = rect_union(&ov, &r_shelf);
    if (!rect_overlap(clip, &ov)) return;
    gfx_clip(clip);
    gfx_blit_opaque(a_rack, a_rack->x + dx, a_rack->y);
    if (shelf_n) draw_shelf();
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
