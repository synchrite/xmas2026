/* DANDY PC - OWNER'S MANUAL
 *
 * The little booklet that came in the box, drawn in the engine: cream paper, a double rule
 * round the edge, and a pen-and-ink diagram on every page.  Nothing here is artwork - the
 * diagrams are line drawings in code, and every line is laid down with a small deterministic
 * wobble so they read as drawn by hand rather than ruled by a machine.  That costs the floppy
 * nothing but the code, and it means the manual is as crisp as the screen it is shown on.
 *
 * Opened with F1 from the PC's own menu, or by clicking the empty DANDY PC box on the floor.
 * Left and right (or the arrow keys, or a click on either half of the page) turn the leaves;
 * Esc puts it down.
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <keys.h>
#include "xmas.h"

#define PAGES 10
static int open_ = 0, page = 0;
static int c_paper, c_ink, c_faint, c_rule, c_red;

/* ------------------------------------------------------------ the pen ---- */
/* A hand will never draw two lines quite alike.  This gives every line the same wobble every
   time it is drawn (so nothing crawls between frames) by seeding from the endpoints. */
static unsigned wob_seed;
static int wob(int k)
{
    wob_seed = wob_seed * 1664525u + 1013904223u;
    return (int)((wob_seed >> 16) % (unsigned)(2 * k + 1)) - k;
}
static void ink(int x, int y, int c)
{
    if (x >= 0 && y >= 0 && x < SCR_W && y < SCR_H) gfx_pixel(x, y, c);
}
/* a pen stroke: the line wanders by a pixel on its way, and presses a little at the ends */
static void pen(int x0, int y0, int x1, int y1, int c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int i;
    wob_seed = (unsigned)(x0 * 73856093 ^ y0 * 19349663 ^ x1 * 83492791 ^ y1 * 2654435761u);
    if (n < 1) n = 1;
    for (i = 0; i <= n; i++) {
        int x = x0 + dx * i / n, y = y0 + dy * i / n;
        int j = (i * 7) / (n + 1);          /* the wobble changes a few times along the stroke */
        int ox, oy;
        wob_seed = (unsigned)(x0 * 73856093 ^ y0 * 19349663 ^ x1 * 83492791 ^ (j + 1) * 2654435761u);
        ox = wob(1); oy = wob(1);
        ink(x + ox, y + oy, c);
        if (i == 0 || i == n) ink(x + ox, y + oy + 1, c);        /* the nib presses at the ends */
    }
}
static void box(int x, int y, int w, int h, int c)
{
    pen(x, y, x + w, y, c); pen(x + w, y, x + w, y + h, c);
    pen(x + w, y + h, x, y + h, c); pen(x, y + h, x, y, c);
}
/* a box seen in three-quarter view: the face, then the depth drawn back and up */
static void box3(int x, int y, int w, int h, int d, int c)
{
    box(x, y, w, h, c);
    pen(x, y, x + d, y - d, c);
    pen(x + w, y, x + w + d, y - d, c);
    pen(x + w, y + h, x + w + d, y + h - d, c);
    pen(x + d, y - d, x + w + d, y - d, c);
    pen(x + w + d, y - d, x + w + d, y + h - d, c);
}
static void hatch(int x, int y, int w, int h, int step, int c)      /* shading, as on a blueprint */
{
    int i;
    for (i = -h; i < w; i += step) {
        int ax = x + i, ay = y, bx = x + i + h, by = y + h;
        if (ax < x) { ay += x - ax; ax = x; }
        if (bx > x + w) { by -= bx - (x + w); bx = x + w; }
        if (bx > ax) pen(ax, ay, bx, by, c);
    }
}
static void arrow(int x0, int y0, int x1, int y1, int c)            /* a callout leader */
{
    float dx = (float)(x1 - x0), dy = (float)(y1 - y0), l = sqrtf(dx * dx + dy * dy);
    pen(x0, y0, x1, y1, c);
    if (l < 1) return;
    dx /= l; dy /= l;
    pen(x1, y1, x1 - (int)(dx * 7 + dy * 4), y1 - (int)(dy * 7 - dx * 4), c);
    pen(x1, y1, x1 - (int)(dx * 7 - dy * 4), y1 - (int)(dy * 7 + dx * 4), c);
}
static void label(int x, int y, const char *s) { gfx_text8(x, y, s, c_ink); }
static void centre(int y, const char *s, int c) { gfx_text((SCR_W - gfx_text_w(s)) / 2, y, s, c); }
static void body(int x, int y, const char *s) { gfx_text(x, y, s, c_ink); }

/* a numbered callout: a ringed figure with a leader out to the part */
static void callout(int n, int x, int y, int tx, int ty)
{
    char b[4];
    int i;
    sprintf(b, "%d", n);
    for (i = 0; i < 10; i++) {
        float a = i * 0.6283f;
        pen((int)(x + cosf(a) * 9), (int)(y + sinf(a) * 9),
            (int)(x + cosf(a + 0.6283f) * 9), (int)(y + sinf(a + 0.6283f) * 9), c_ink);
    }
    gfx_text8(x - 3, y - 3, b, c_ink);
    arrow(x + (tx > x ? 10 : -10), y, tx, ty, c_faint);
}

/* ------------------------------------------------------- the machine ---- */
/* The Dandy PC itself, drawn at whatever size the page wants: the monitor sitting on the
   horizontal case, as it is on the desk. */
static void draw_pc(int x, int y, int k)
{
#define S(v) ((v) * k / 10)
    box(x, y, S(230), S(170), c_ink);                               /* monitor shell */
    box(x + S(16), y + S(14), S(198), S(132), c_ink);               /* the glass */
    pen(x + S(26), y + S(24), x + S(70), y + S(24), c_faint);       /* a little reflection */
    pen(x + S(26), y + S(30), x + S(52), y + S(30), c_faint);
    box(x + S(150), y + S(152), S(40), S(8), c_ink);                /* the two wheels, half hidden */
    box(x + S(196), y + S(152), S(18), S(8), c_ink);                /* the power button */
    box3(x + S(-20), y + S(176), S(270), S(48), S(14), c_ink);      /* the case, three-quarter */
    pen(x + S(-8), y + S(188), x + S(60), y + S(188), c_ink);       /* the floppy slot */
    pen(x + S(-8), y + S(194), x + S(60), y + S(194), c_ink);
    box(x + S(150), y + S(196), S(26), S(12), c_ink);               /* TURBO */
    box(x + S(186), y + S(198), S(8), S(8), c_ink);                 /* its lamp */
    box(x + S(206), y + S(192), S(30), S(18), c_ink);               /* the speed display */
    box3(x + S(-30), y + S(244), S(250), S(40), S(16), c_ink);      /* keyboard */
    { int r, cc;
      for (r = 0; r < 3; r++)
          for (cc = 0; cc < 14; cc++)
              box(x + S(-22) + cc * S(17), y + S(250) + r * S(11), S(12), S(7), c_faint); }
    box3(x + S(232), y + S(250), S(34), S(28), S(10), c_ink);       /* the mouse */
    pen(x + S(249), y + S(250), x + S(249), y + S(262), c_faint);
    pen(x + S(249), y + S(250), x + S(249), y + S(236), c_faint);   /* its tail */
#undef S
}

/* the cat, curled, as she is found in the box */
static void draw_cat(int x, int y, int k)
{
    int i;
#define S(v) ((v) * k / 10)
    for (i = 0; i < 22; i++) {          /* the curl of her back */
        float a = 3.3f + i * 0.17f;
        pen((int)(x + cosf(a) * S(52)), (int)(y + sinf(a) * S(34)),
            (int)(x + cosf(a + 0.17f) * S(52)), (int)(y + sinf(a + 0.17f) * S(34)), c_ink);
    }
    pen(x - S(52), y, x + S(52), y, c_ink);                          /* where she meets the floor */
    for (i = 0; i < 12; i++) {          /* her tail, round the front */
        float a = 0.3f + i * 0.22f;
        pen((int)(x + S(40) - cosf(a) * S(34)), (int)(y - S(4) + sinf(a) * S(12)),
            (int)(x + S(40) - cosf(a + 0.22f) * S(34)), (int)(y - S(4) + sinf(a + 0.22f) * S(12)), c_ink);
    }
    pen(x - S(44), y - S(26), x - S(36), y - S(38), c_ink);          /* ears */
    pen(x - S(36), y - S(38), x - S(30), y - S(26), c_ink);
    pen(x - S(26), y - S(28), x - S(18), y - S(38), c_ink);
    pen(x - S(18), y - S(38), x - S(14), y - S(26), c_ink);
    pen(x - S(40), y - S(20), x - S(34), y - S(20), c_ink);          /* eyes, shut */
    pen(x - S(24), y - S(20), x - S(18), y - S(20), c_ink);
    label(x - S(10), y - S(52), "z");                                /* and a z or two */
    label(x + S(2), y - S(64), "Z");
#undef S
}

/* --------------------------------------------------------- the pages ---- */
static void page_frame(int n)
{
    char foot[64];
    gfx_fill(0, 0, SCR_W, SCR_H, c_paper);
    box(22, 22, SCR_W - 44, SCR_H - 44, c_rule);
    box(27, 27, SCR_W - 54, SCR_H - 54, c_rule);
    sprintf(foot, "DANDY PC OWNER'S MANUAL");
    gfx_text8(40, SCR_H - 46, foot, c_faint);
    sprintf(foot, "- %d -", n + 1);
    gfx_text8(SCR_W / 2 - gfx_text_w(foot) / 2, SCR_H - 46, foot, c_faint);
    gfx_text8(SCR_W - 40 - 8 * 20, SCR_H - 46, n + 1 < PAGES ? "NEXT PAGE ->" : "ESC TO PUT DOWN", c_faint);
}
static void head(const char *s)
{
    centre(50, s, c_ink);
    pen(120, 72, SCR_W - 120, 72, c_rule);
}

static void p_cover(void)
{
    box(60, 86, SCR_W - 120, SCR_H - 190, c_rule);
    centre(120, "DANDY RADIO CORP", c_faint);
    centre(150, "DANDY PC", c_ink);
    centre(150 + 2, "DANDY PC", c_ink);          /* struck twice, as a title page was */
    centre(182, "OWNER'S MANUAL", c_ink);
    pen(250, 206, SCR_W - 250, 206, c_rule);
    draw_pc(318, 226, 7);
    centre(SCR_H - 128, "MODEL 2600 - 1991", c_faint);
    centre(SCR_H - 100, "READ THIS BEFORE SWITCHING ON", c_ink);
}

static void p_inbox(void)
{
    head("WHAT IS IN THE BOX");
    box3(170, 160, 300, 220, 60, c_ink);
    hatch(170, 300, 300, 80, 16, c_faint);
    pen(170, 160, 470, 160, c_faint);
    label(196, 350, "DANDY PC");
    draw_pc(566, 176, 4);
    callout(1, 120, 190, 180, 200);
    callout(2, 120, 250, 180, 260);
    callout(3, 120, 310, 180, 320);
    callout(4, 724, 150, 640, 190);
    callout(5, 724, 300, 660, 286);
    body(80, 410, "1  The monitor, face down in its sleeve.");
    body(80, 432, "2  The system unit, in a paper bag.");
    body(80, 454, "3  Keyboard, mouse and this booklet.");
    body(80, 476, "4  Six diskettes in a card wallet.");
    body(80, 498, "5  One mains lead. There is only one, so");
    body(80, 520, "   it goes where it fits.");
}

static void p_unbox(void)
{
    head("TAKING IT OUT OF THE BOX");
    box3(70, 170, 170, 120, 36, c_ink);           /* shut */
    pen(70, 170, 240, 170, c_faint);
    label(108, 310, "ONE");
    body(60, 332, "Cut the tape. Do not");
    body(60, 352, "cut anything else.");

    box3(300, 170, 170, 120, 36, c_ink);          /* open, lifting out */
    pen(300, 170, 336, 134, c_ink);
    pen(300, 170, 300, 140, c_ink);
    pen(300, 140, 470, 140, c_ink);
    draw_pc(352, 126, 2);
    label(340, 310, "TWO");
    body(292, 332, "Lift with both hands.");
    body(292, 352, "It is heavier than it");
    body(292, 372, "looks.");

    box3(530, 170, 170, 120, 36, c_ink);          /* empty */
    pen(530, 170, 700, 170, c_faint);
    hatch(534, 230, 162, 56, 18, c_faint);
    label(572, 310, "THREE");
    body(522, 332, "Keep the box. See");
    body(522, 352, "the next page.");
}

static void p_cat(void)
{
    head("THE BOX");
    box3(230, 230, 300, 150, 56, c_ink);
    pen(230, 230, 286, 174, c_ink);
    pen(530, 230, 586, 174, c_ink);
    pen(286, 174, 586, 174, c_faint);
    draw_cat(386, 332, 19);
    arrow(646, 214, 574, 212, c_faint);
    label(656, 208, "THE BOX");
    arrow(176, 330, 290, 322, c_faint);
    label(84, 324, "THE CAT");
    body(80, 420, "The box is now the property of the cat. This is");
    body(80, 442, "not a fault and no part of it can be repaired.");
    body(80, 476, "Do not attempt to recover the box. Dandy Radio");
    body(80, 498, "Corp accepts no responsibility for any box left");
    body(80, 520, "within reach of a cat.");
}

static void p_setup(void)
{
    head("SETTING IT UP");
    draw_pc(294, 126, 9);
    callout(1, 168, 150, 288, 150);
    callout(2, 644, 180, 500, 190);
    callout(3, 168, 368, 264, 366);
    callout(4, 644, 352, 540, 358);
    body(80, 440, "1  Monitor on top of the system unit, squarely.");
    body(80, 462, "2  Screen at arm's length, tilted a little back.");
    body(80, 484, "3  Keyboard square to the front edge of the desk.");
    body(80, 506, "4  Mouse to the right, on a clear patch of oak.");
    body(80, 534, "Leave a hand's width of air behind the machine.");
}

static void p_front(void)
{
    head("THE FRONT OF THE SYSTEM UNIT");
    box3(140, 190, 520, 110, 36, c_ink);
    pen(160, 214, 300, 214, c_ink);               /* the floppy slot */
    pen(160, 228, 300, 228, c_ink);
    pen(160, 214, 160, 228, c_ink);
    pen(300, 214, 300, 228, c_ink);
    box(316, 240, 22, 10, c_ink);                 /* drive lamp */
    box(400, 232, 52, 26, c_ink);                 /* TURBO */
    box(472, 238, 16, 14, c_ink);                 /* its lamp */
    box(512, 228, 74, 36, c_ink);                 /* speed display */
    label(528, 242, "33");
    callout(1, 120, 150, 200, 212);
    callout(2, 350, 330, 326, 254);
    callout(3, 420, 330, 424, 262);
    callout(4, 490, 150, 480, 232);
    callout(5, 620, 330, 560, 268);
    body(80, 358, "1  Diskette slot. One disk at a time, label up.");
    body(80, 380, "2  Drive lamp. Do not take the disk out while lit.");
    body(80, 402, "3  TURBO. In for fast, out for slow.");
    body(80, 424, "4  TURBO lamp. Lit means fast.");
    body(80, 446, "5  Speed. It reads 66 with TURBO in and 33 out.");
    body(80, 478, "Some older programs run too quickly at 66. If one");
    body(80, 500, "runs away with itself, press TURBO out and try it");
    body(80, 522, "again at 33.");
}

static void p_monitor(void)
{
    head("THE MONITOR");
    box(220, 120, 360, 270, c_ink);
    box(246, 142, 308, 212, c_ink);
    hatch(250, 146, 300, 204, 22, c_faint);
    box(400, 364, 44, 12, c_ink);                 /* brightness wheel */
    box(456, 364, 44, 12, c_ink);                 /* contrast wheel */
    box(530, 362, 26, 16, c_ink);                 /* power */
    pen(404, 370, 440, 370, c_faint);
    pen(460, 370, 496, 370, c_faint);
    callout(1, 160, 250, 214, 250);
    callout(2, 390, 430, 414, 382);
    callout(3, 470, 430, 474, 382);
    callout(4, 620, 400, 552, 374);
    body(80, 462, "1  The screen. Wipe it with a dry cloth only.");
    body(80, 484, "2  Brightness wheel, under the front edge.");
    body(80, 506, "3  Contrast wheel, beside it.");
    body(80, 528, "4  Power. The lamp glows when the set is on.");
}

static void p_disks(void)
{
    static const char *const nm[6] = {"CHRISTMAS POEMS", "CHRISTMAS STORIES", "DANDY PAINT",
                                      "SING WITH DR. SBAITSO", "LETTER TO SANTA", "ZAK McSANTA"};
    static const char *const wh[6] = {"Five poems, read aloud to you.",
                                      "Three stories, read aloud to you.",
                                      "Draw with the mouse. Eight colours.",
                                      "The computer sings carols to you.",
                                      "Write to Santa, then print it out.",
                                      "An adventure. Point, then click."};
    int i;
    head("YOUR SIX DISKETTES");
    for (i = 0; i < 6; i++) {
        int y = 98 + i * 68;
        box(80, y, 48, 48, c_ink);                /* the diskette */
        box(94, y, 20, 18, c_faint);              /* its shutter */
        box(90, y + 26, 30, 18, c_faint);         /* its label */
        pen(94, y + 32, 116, y + 32, c_faint);
        pen(94, y + 38, 110, y + 38, c_faint);
        gfx_text(148, y + 4, nm[i], c_ink);
        gfx_text8(148, y + 26, wh[i], c_faint);
    }
    body(80, SCR_H - 86, "Put a disk in, then press its number on the menu.");
}

static void p_letter(void)
{
    head("PRINTING YOUR LETTER");
    box(120, 110, 220, 280, c_ink);               /* the paper */
    pen(140, 150, 320, 150, c_faint);
    pen(140, 170, 300, 170, c_faint);
    pen(140, 190, 320, 190, c_faint);
    pen(140, 210, 260, 210, c_faint);
    { int i; for (i = 0; i < 12; i++) box(128 + i * 18, 118, 10, 10, c_faint); }   /* the border */
    box3(420, 220, 240, 90, 40, c_ink);           /* the printer */
    pen(440, 220, 640, 220, c_ink);
    pen(448, 196, 632, 196, c_faint);
    arrow(360, 250, 430, 250, c_faint);
    callout(1, 100, 90, 130, 120);
    callout(2, 700, 200, 650, 214);
    body(80, 420, "1  Your letter, with a border and a picture of");
    body(80, 442, "   the cat on it.");
    body(80, 464, "2  The printer, if one is connected.");
    body(80, 496, "Press F2 to print. Press F3 to send it instead,");
    body(80, 518, "and watch it go to the North Pole.");
    body(80, 546, "A colour ribbon prints it in colour: set Printer in");
    body(80, 568, "XMAS /SETUP. A black ribbon needs nothing set.");
}

static void p_care(void)
{
    head("CARE AND WHAT TO DO");
    draw_pc(440, 110, 8);
    body(80, 130, "NOTHING HAPPENS WHEN I SWITCH IT ON");
    body(80, 154, "Check the monitor is on as well. The two have");
    body(80, 176, "separate switches, which has confused better");
    body(80, 198, "people than you.");
    body(80, 240, "THE SCREEN IS DARK BUT THE LAMP IS LIT");
    body(80, 264, "Turn the brightness wheel up. It is under the");
    body(80, 286, "front edge of the monitor, on the left.");
    body(80, 328, "EVERYTHING IS TOO FAST");
    body(80, 352, "Press TURBO out. See page 6.");
    body(80, 394, "THERE IS A CAT IN THE BOX");
    body(80, 418, "See page 4. There is nothing to be done.");
    pen(80, 460, SCR_W - 80, 460, c_rule);
    body(80, 476, "DANDY RADIO CORP, 1991");
    body(80, 498, "Made under licence. No part of this machine is");
    body(80, 520, "user serviceable, and the same goes for the cat.");
}

/* ------------------------------------------------------------- shell ---- */
void manual_open(void) { open_ = 1; page = 0; dirty_all(); }
void manual_close(void) { open_ = 0; dirty_all(); }
int manual_is_open(void) { return open_; }

void manual_init(void)
{
    c_paper = pal_nearest(238, 230, 206);
    c_ink   = pal_nearest(28, 26, 30);
    c_faint = pal_nearest(96, 92, 86);
    c_rule  = pal_nearest(150, 140, 120);
    c_red   = pal_nearest(150, 40, 40);
    (void)c_red;
}

static void turn(int d)
{
    page += d;
    if (page < 0) page = 0;
    if (page >= PAGES) { manual_close(); return; }
    dirty_all();
}

void manual_key(int k)
{
    if (k == 27 || k == K_Escape) { manual_close(); return; }
    if (k == K_Left || k == K_PageUp || k == K_Up) turn(-1);
    else turn(1);
}

void manual_click(int x, int y)
{
    (void)y;
    turn(x < SCR_W / 2 ? -1 : 1);
}

void manual_draw(void)
{
    if (!open_) return;
    page_frame(page);
    switch (page) {
    case 0: p_cover(); break;
    case 1: p_inbox(); break;
    case 2: p_unbox(); break;
    case 3: p_cat(); break;
    case 4: p_setup(); break;
    case 5: p_front(); break;
    case 6: p_monitor(); break;
    case 7: p_disks(); break;
    case 8: p_letter(); break;
    default: p_care(); break;
    }
}
