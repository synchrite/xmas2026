/* Wooden cassette rack - expanded tape selection view. */
#include <stdio.h>
#include "xmas.h"

static int is_open = 0, hover = -1;
static const Asset *a_rack;
static Rect r_panel, r_tape[NUM_TAPES], r_caption;

void rack_init(void)
{
    char nm[16];
    int i;
    a_rack = dat_get("rack");
    r_panel = dat_hot("rackpanel");
    for (i = 0; i < NUM_TAPES; i++) { sprintf(nm, "tape%d", i); r_tape[i] = dat_hot(nm); }
    r_caption.x = r_panel.x; r_caption.y = r_panel.y - 20; r_caption.w = r_panel.w; r_caption.h = 20;
    if (r_caption.y < 0) r_caption.y = 0;
}

void rack_open(void) { if (!is_open) { is_open = 1; hover = -1; audio_sfx(SFX_CLICK); dirty_all(); } }
void rack_close(void) { if (is_open) { is_open = 0; dirty_all(); } }
int rack_is_open(void) { return is_open; }

static void dirty_tape(int i)
{
    if (i >= 0) dirty_add(r_tape[i].x - 4, r_tape[i].y - 4, r_tape[i].w + 8, r_tape[i].h + 8);
}

int rack_hover(int x, int y)
{
    int i;
    if (!rect_hit(&r_panel, x, y)) return 1;
    for (i = 0; i < NUM_TAPES; i++) if (rect_hit(&r_tape[i], x, y)) return 1;
    return 0;
}

int rack_mouse(void)
{
    int i, h = -1;
    if (!is_open) return 0;
    for (i = 0; i < NUM_TAPES; i++) if (rect_hit(&r_tape[i], mouse.x, mouse.y)) h = i;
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

void rack_draw(const Rect *clip)
{
    Rect ov;
    if (!is_open) return;
    ov = rect_union(&r_panel, &r_caption);
    if (!rect_overlap(clip, &ov)) return;
    gfx_clip(clip);
    gfx_blit_opaque(a_rack, a_rack->x, a_rack->y);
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
