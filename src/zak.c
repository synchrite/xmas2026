/* ZAK McSANTA AND THE ALIENS - a point-and-click adventure on the Dandy PC.
 *
 * It opens on a title card: a huge pair of novelty glasses with a nose and a
 * moustache, which raises its eyebrows at you, two Santa-suited aliens either side,
 * and a heavy bassline borrowed from the games' little synthesiser.
 *
 * Then four rooms, in the order you meet them: the bedroom, the living room, the
 * street and the pawn shop.  There are three things to do and every one of them is a
 * single click on the obvious thing: take the glasses off the bedside table, find the
 * key under the rug, show the glasses to the elf behind the counter, and the cog he
 * gives you goes in the toy machine.  Nothing can be lost, nothing can be done in the
 * wrong order, and nobody can die - it is meant for a three-year-old with a mouse.
 * The elves have two noses, which is their own business.
 *
 * Every scene is drawn from rectangles, so the whole game costs no artwork at all. */
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "xmas.h"

#define SW 480                          /* the Dandy PC's screen, inside R_SCR */
#define SH 304
#define SCENE_H 208                     /* the picture; below it the sentence and the bag */
#define GROUND 178                      /* where feet stand */

enum { R_TITLE, R_BED, R_LIVING, R_STREET, R_SHOP, R_END };
enum { H_NONE, H_GLASSES, H_BED, H_WINDOW, H_POSTER, H_LAMP,
       H_DOOR_OUT, H_RUG, H_TV, H_TREE, H_FIRE, H_FRONT,
       H_SLEIGH, H_POST, H_SHOPDOOR, H_HOME, H_ELF, H_MACHINE, H_SHELF, H_STREETDOOR };

typedef struct { short x, y, w, h; unsigned char id; } Spot;

static const Spot bed_spots[] = {
    { 44, 108,  54,  70, H_GLASSES},            /* the bedside table and what is on it */
    {110, 104, 150,  72, H_BED},
    {296,  32, 118,  86, H_WINDOW},
    {150,  26,  78,  54, H_POSTER},
    { 50,  44,  42,  58, H_LAMP},
    {430,  58,  48, 120, H_DOOR_OUT},
    {0, 0, 0, 0, 0}
};
static const Spot living_spots[] = {
    {202, 152, 120,  26, H_RUG},
    { 20,  96,  86,  72, H_TV},
    {320,  48, 116, 130, H_TREE},
    {122,  68,  84, 110, H_FIRE},
    {440,  56,  40, 122, H_FRONT},
    {0, 0, 0, 0, 0}
};
static const Spot street_spots[] = {
    {238, 100, 176,  84, H_SLEIGH},
    {134,  10,  48, 168, H_POST},
    { 44,  40,  84, 138, H_SHOPDOOR},
    {  0,  48,  42, 130, H_HOME},
    {0, 0, 0, 0, 0}
};
static const Spot shop_spots[] = {
    {186,  84, 114,  94, H_ELF},
    {300,  62, 158, 116, H_MACHINE},
    { 24,  22, 150,  54, H_SHELF},
    {  0,  52,  40, 126, H_STREETDOOR},
    {0, 0, 0, 0, 0}
};

static int room, has_glass, has_key, has_cog, fixed, started;
static float zx, zt, walk, endt, toyt, tt, brow;
static char msg[64];
static float msg_t;
static int bag_sel = -1;
static int c_night, c_sky, c_wall, c_wall2, c_floor, c_floor2, c_snow, c_snow2,
           c_wood, c_wood2, c_red, c_red2, c_green, c_green2, c_gold, c_skin, c_skin2,
           c_white, c_black, c_grey, c_grey2, c_blue, c_blue2, c_dark, c_purple, c_flame;

/* The title music: a heavy walking bassline under a few stabs, a drum on every beat. */
static const char T_BASS[] =
    "A2 A2 .. A2 .. A2 A2 .. G2 G2 .. G2 .. G2 G2 .. "
    "F2 F2 .. F2 .. F2 F2 .. E2 E2 .. E2 E2 .. E2 ..";
static const char T_LEAD[] =
    ".. .. A4 .. .. .. .. .. .. .. C5 .. .. .. .. .. "
    ".. .. A4 .. .. .. .. .. .. .. B4 .. E5 .. .. ..";
static const char T_DRUM[] = "khskkhsk";

static void say(const char *s) { strncpy(msg, s, sizeof msg - 1); msg[sizeof msg - 1] = 0; msg_t = 4.5f; }

void zak_start(void)
{
    room = R_TITLE; has_glass = has_key = has_cog = fixed = 0; bag_sel = -1;
    zx = zt = 200; walk = 0; endt = 0; toyt = 0; tt = 0; brow = 0; msg_t = 0;
    if (!started) {
        started = 1;
        c_night = pal_nearest(12, 14, 36);    c_sky    = pal_nearest(30, 36, 84);
        c_wall  = pal_nearest(96, 62, 46);    c_wall2  = pal_nearest(122, 82, 60);
        c_floor = pal_nearest(134, 90, 54);   c_floor2 = pal_nearest(104, 66, 38);
        c_snow  = pal_nearest(240, 244, 252); c_snow2  = pal_nearest(196, 208, 232);
        c_wood  = pal_nearest(150, 100, 56);  c_wood2  = pal_nearest(108, 70, 36);
        c_red   = pal_nearest(198, 38, 38);   c_red2   = pal_nearest(136, 20, 20);
        c_green = pal_nearest(44, 132, 60);   c_green2 = pal_nearest(26, 92, 40);
        c_gold  = pal_nearest(240, 198, 74);  c_skin   = pal_nearest(238, 192, 152);
        c_skin2 = pal_nearest(190, 142, 104); c_white  = pal_nearest(248, 248, 248);
        c_black = pal_nearest(8, 8, 12);      c_grey   = pal_nearest(142, 142, 152);
        c_grey2 = pal_nearest(88, 88, 100);   c_blue   = pal_nearest(62, 112, 212);
        c_blue2 = pal_nearest(34, 62, 140);   c_dark   = pal_nearest(50, 32, 24);
        c_purple = pal_nearest(74, 52, 106);  c_flame  = pal_nearest(248, 160, 48);
    }
    gmus_play(T_LEAD, NULL, T_BASS, T_DRUM, 230, 1);
}

void zak_stop(void) { gmus_stop(); }

/* ---- little drawings ---- */
static int OX, OY;                       /* where the screen sits */
#define F(x, y, w, h, c) gfx_fill(OX + (x), OY + (y), (w), (h), (c))

/* a filled box with a darker lip along the bottom and right: everything looks solid */
static void box(int x, int y, int w, int h, int fill, int lip)
{
    F(x, y, w, h, fill);
    F(x, y + h - 2, w, 2, lip);
    F(x + w - 2, y, 2, h, lip);
}

static void draw_santa(int x, int y, int step)      /* y is the ground under his boots */
{
    int lean = step ? 1 : 0;
    F(x - 8 + lean, y - 18, 7, 18, c_black);         /* legs and boots */
    F(x + 1 - lean, y - 18, 7, 18, c_black);
    F(x - 9 + lean, y - 4, 9, 4, c_dark);
    F(x - 10, y - 42, 20, 24, c_red);                /* coat */
    F(x - 10, y - 42, 20, 3, c_red2);
    F(x + 6, y - 40, 4, 22, c_red2);                 /* its shaded side */
    F(x - 11, y - 25, 22, 5, c_black);               /* belt */
    F(x - 3, y - 25, 7, 5, c_gold);                  /* buckle */
    F(x - 14 + lean, y - 40, 5, 16, c_red);          /* arms */
    F(x + 9 - lean, y - 40, 5, 16, c_red);
    F(x - 14 + lean, y - 26, 5, 5, c_white);         /* mittens */
    F(x + 9 - lean, y - 26, 5, 5, c_white);
    F(x - 7, y - 55, 14, 13, c_skin);                /* face */
    F(x - 7, y - 55, 14, 3, c_skin2);
    F(x - 5, y - 50, 3, 3, c_black);                 /* eyes */
    F(x + 2, y - 50, 3, 3, c_black);
    F(x - 2, y - 47, 4, 3, c_skin2);                 /* nose */
    F(x - 9, y - 46, 18, 7, c_white);                /* beard */
    F(x - 7, y - 40, 14, 3, c_white);
    F(x - 9, y - 60, 18, 6, c_red);                  /* hat */
    F(x - 10, y - 55, 20, 3, c_white);
    F(x + 2, y - 65, 7, 6, c_red);
    F(x + 5, y - 68, 6, 6, c_white);                 /* bobble */
}

/* an alien elf: two noses, and on the title card a Santa suit over the lot */
static void draw_elf(int x, int y, int santa)
{
    int body = santa ? c_red : c_green, body2 = santa ? c_red2 : c_green2;
    F(x - 7, y - 14, 6, 14, c_dark);                 /* boots */
    F(x + 1, y - 14, 6, 14, c_dark);
    F(x - 9, y - 36, 18, 22, body);                  /* tunic */
    F(x + 5, y - 34, 4, 20, body2);
    F(x - 10, y - 22, 20, 4, c_black);
    F(x - 13, y - 34, 5, 14, body);                  /* arms */
    F(x + 8, y - 34, 5, 14, body);
    F(x - 8, y - 51, 16, 15, c_skin);                /* head */
    F(x - 8, y - 51, 16, 3, c_skin2);
    F(x - 6, y - 47, 4, 4, c_black);                 /* eyes */
    F(x + 2, y - 47, 4, 4, c_black);
    F(x - 6, y - 44, 4, 8, c_skin2);                 /* two noses - they are aliens, after all */
    F(x + 2, y - 44, 4, 8, c_skin2);
    F(x - 9, y - 57, 18, 7, body);                   /* hat */
    F(x - 10, y - 51, 20, 3, c_white);
    F(x + 2, y - 63, 7, 7, body);
    F(x + 5, y - 66, 5, 5, santa ? c_white : c_gold);
}

/* The novelty glasses: lenses, a big nose and a moustache.  s is the size of one unit,
   lift raises the eyebrows.  The same drawing serves the title card, the poster and the
   bag, so it is the one shape the whole game is built around. */
static void draw_glasses(int x, int y, int s, int lift)
{
    int lw = 7 * s, lh = 5 * s, ly = y - lh / 2;         /* one lens */
    int l0 = x - 2 * s - lw, r0 = x + 2 * s, i;
    for (i = 0; i < 2; i++) {
        int x0 = i ? r0 : l0;
        F(x0 + s, ly + s, lw - 2 * s, lh - 2 * s, c_blue2);          /* glass */
        F(x0 + s, ly + s, lw - 4 * s, s, c_white);                   /* a glint on it */
        F(x0, ly, lw, s, c_black);                                   /* rim */
        F(x0, ly + lh - s, lw, s, c_black);
        F(x0, ly, s, lh, c_black);
        F(x0 + lw - s, ly, s, lh, c_black);
        F(x0, ly - s * 3 - lift * s, lw, s * 2, c_black);            /* eyebrow */
    }
    F(x - 2 * s, y - s, 4 * s, s * 2, c_black);                      /* bridge */
    F(l0 - s, ly, s, s * 3, c_black);                                /* arms */
    F(r0 + lw, ly, s, s * 3, c_black);
    F(x - 2 * s, y, 4 * s, lh, c_skin);                              /* the nose */
    F(x - s, y + lh - s, 2 * s, s * 2, c_skin);
    F(x + s, y, s, lh, c_skin2);
    F(x - 2 * s, y + lh, s, s, c_skin2);                             /* nostrils */
    F(x + s, y + lh, s, s, c_skin2);
    F(x - 4 * s, y + lh + s, 8 * s, s * 2, c_black);                 /* moustache */
    F(x - 6 * s, y + lh + s * 2, 3 * s, s * 2, c_black);             /* its droopy ends */
    F(x + 3 * s, y + lh + s * 2, 3 * s, s * 2, c_black);
    F(x - 7 * s, y + lh + s * 3, 2 * s, s, c_black);
    F(x + 5 * s, y + lh + s * 3, 2 * s, s, c_black);
}

static void draw_tree(int x, int y, int w, int h)
{
    int i, lay = 5;
    F(x + w / 2 - 6, y + h - 16, 12, 16, c_dark);
    for (i = 0; i < lay; i++) {
        int lh = h / lay, ly = y + i * lh, lw = w * (i + 2) / (lay + 2);
        F(x + w / 2 - lw / 2, ly, lw, lh - 2, c_green);
        F(x + w / 2 - lw / 2, ly + lh - 5, lw, 3, c_green2);
    }
    F(x + w / 2 - 5, y - 9, 11, 11, c_gold);
    F(x + w / 2 - 2, y - 12, 5, 17, c_gold);
    for (i = 0; i < 10; i++)
        F(x + 10 + (i * 37) % (w - 20), y + 14 + (i * 29) % (h - 30), 5, 5,
          i % 3 == 0 ? c_red : i % 3 == 1 ? c_gold : c_blue);
}

static void snowy_window(int x, int y, int w, int h)
{
    int i;
    box(x, y, w, h, c_wood2, c_dark);
    F(x + 5, y + 5, w - 10, h - 10, c_night);
    for (i = 0; i < 26; i++)
        F(x + 8 + (i * 41) % (w - 18), y + 8 + (i * 23) % (h - 22), 3, 3, c_white);
    F(x + w / 2 - 2, y + 5, 4, h - 10, c_wood2);                 /* glazing bars */
    F(x + 5, y + h / 2 - 2, w - 10, 4, c_wood2);
    F(x + 5, y + h - 14, w - 10, 9, c_snow);                     /* snow on the sill */
}

static void draw_door(int x, int y, int w, int h)
{
    box(x, y, w, h, c_wood, c_wood2);
    F(x + 4, y + 4, w - 8, h - 8, c_wood2);
    F(x + 7, y + 9, w / 2 - 6, h / 2 - 16, c_wood);
    F(x + 7, y + h / 2 + 4, w / 2 - 6, h / 2 - 16, c_wood);
    F(x + w - 13, y + h / 2 - 3, 7, 7, c_gold);
}

/* ---- the scenes ---- */
static void scene_bed(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_wall);
    for (i = 0; i < SW; i += 48) F(i, 0, 24, GROUND, c_wall2);       /* striped paper */
    F(0, GROUND, SW, SCENE_H - GROUND, c_floor);
    F(0, GROUND, SW, 4, c_floor2);
    snowy_window(296, 32, 118, 86);
    box(146, 22, 86, 62, c_wood2, c_dark);                            /* a poster of the glasses */
    F(152, 28, 74, 50, c_snow2);
    draw_glasses(189, 50, 2, 0);
    box(110, 112, 150, 64, c_blue, c_blue2);                          /* the bed */
    F(114, 116, 44, 56, c_white);
    F(110, 104, 14, 72, c_wood2);
    F(250, 110, 12, 66, c_wood2);
    F(120, 120, 34, 20, c_snow);                                      /* pillow */
    box(44, 136, 54, 42, c_wood, c_wood2);                            /* bedside table */
    F(50, 142, 42, 8, c_wood2);
    if (!has_glass) draw_glasses(71, 122, 2, 0);
    F(52, 46, 38, 22, c_gold);                                        /* a lamp on the wall */
    F(56, 68, 30, 4, pal_nearest(252, 232, 160));
    F(67, 72, 8, 10, c_grey2);
    draw_door(430, 58, 48, 120);
}

static void scene_living(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_wall);
    for (i = 0; i < SW; i += 40) F(i, 0, 3, GROUND, c_dark);          /* panelling */
    F(0, 126, SW, 5, c_wood2);                                        /* dado rail */
    F(0, GROUND, SW, SCENE_H - GROUND, c_floor);
    F(0, GROUND, SW, 4, c_floor2);
    box(128, 74, 72, 104, c_grey2, c_dark);                           /* fireplace */
    F(136, 96, 56, 68, c_black);
    for (i = 0; i < 7; i++) {
        int fh = 10 + ((int)(tt * 9) + i * 5) % 22;
        F(142 + i * 7, 164 - fh, 6, fh, i & 1 ? c_flame : c_gold);
    }
    F(136, 160, 56, 6, c_dark);
    F(122, 66, 84, 9, c_wood);                                        /* mantel */
    F(140, 75, 14, 18, c_red); F(172, 75, 14, 18, c_green);           /* stockings */
    box(202, 152, 120, 26, c_red, c_red2);                            /* the rug */
    F(210, 157, 104, 16, pal_nearest(222, 96, 96));
    if (!has_key) F(300, 162, 10, 6, c_gold);                         /* a glint of key */
    box(20, 96, 86, 62, c_dark, c_black);                             /* television */
    F(28, 104, 70, 46, c_blue2);
    for (i = 0; i < 5; i++) F(32, 108 + i * 9, 62, 4, ((int)(tt * 6) + i) & 1 ? c_blue : c_grey2);
    F(20, 158, 86, 10, c_grey2);
    draw_tree(320, 48, 116, 130);
    draw_door(440, 56, 40, 122);
}

static void scene_street(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_sky);
    for (i = 0; i < 44; i++) F((i * 73) % SW, (i * 51) % 120, 2, 2, c_white);
    F(0, GROUND - 18, SW, SCENE_H - GROUND + 18, c_snow);             /* snowy street */
    F(0, GROUND - 18, SW, 4, c_snow2);
    F(0, 48, 42, 130, c_wall);                                        /* your house, at the edge */
    draw_door(2, 60, 38, 118);
    box(44, 40, 84, 138, c_purple, c_dark);                           /* the pawn shop */
    F(50, 46, 72, 18, c_dark);
    gfx_text8(OX + 54, OY + 50, "PAWN", c_gold);
    for (i = 0; i < 3; i++) F(58 + i * 20, 68, 12, 12, c_gold);       /* three gold balls */
    draw_door(60, 96, 52, 82);
    box(150, 150, 22, 28, c_grey2, c_dark);                           /* lamp post */
    F(156, 20, 10, 134, c_grey2);
    F(146, 10, 30, 14, c_gold);
    F(140, 24, 42, 6, c_grey2);
    for (i = 0; i < 5; i++) F(134 + i * 14, 34 + (i & 1) * 6, 8, 4, c_gold);
    box(248, 126, 164, 44, c_red, c_red2);                            /* the sleigh */
    F(248, 126, 164, 4, pal_nearest(228, 96, 96));
    F(360, 96, 52, 32, c_red);                                        /* the seat back */
    F(360, 96, 52, 4, pal_nearest(228, 96, 96));
    F(404, 96, 8, 32, c_red2);
    F(254, 136, 96, 10, c_gold);                                      /* the gold line along it */
    for (i = 0; i < 3; i++) F(262 + i * 32, 148, 26, 20, c_wood2);    /* parcels aboard */
    for (i = 0; i < 3; i++) F(262 + i * 32, 155, 26, 5, c_gold);
    F(244, 176, 176, 6, c_gold);                                      /* the runner */
    F(252, 170, 8, 8, c_gold);
    F(396, 170, 8, 8, c_gold);
    F(232, 162, 16, 20, c_gold);                                      /* and its curl at the front */
    F(224, 154, 24, 10, c_gold);
    F(224, 146, 10, 12, c_gold);
    F(430, 140, 46, 38, c_snow2);                                     /* a snowdrift */
    F(440, 128, 28, 20, c_snow);
}

static void scene_shop(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_purple);
    for (i = 0; i < SW; i += 60) F(i, 0, 2, GROUND, pal_nearest(54, 38, 80));
    F(0, GROUND, SW, SCENE_H - GROUND, c_wood);
    F(0, GROUND, SW, 4, c_wood2);
    draw_door(0, 52, 40, 126);
    box(24, 22, 150, 52, c_wood2, c_dark);                            /* a shelf of junk */
    for (i = 0; i < 6; i++) {
        int bh = 16 + (i * 7) % 14;
        F(32 + i * 24, 70 - bh, 16, bh, i % 3 == 0 ? c_red : i % 3 == 1 ? c_gold : c_green);
        F(32 + i * 24, 70 - bh, 16, 3, c_white);
    }
    F(24, 70, 150, 6, c_dark);
    box(300, 62, 158, 116, c_grey, c_grey2);                          /* the toy machine */
    F(308, 70, 142, 66, c_dark);
    F(316, 76, 52, 54, fixed ? c_green : c_black);
    F(380, 82, 62, 16, fixed ? c_gold : c_grey2);
    F(380, 106, 62, 16, fixed ? c_gold : c_grey2);
    F(308, 144, 142, 22, c_dark);
    F(320, 148, 18, 14, fixed ? c_red : c_black);
    F(348, 148, 18, 14, fixed ? c_gold : c_black);
    F(376, 148, 18, 14, fixed ? c_green : c_black);
    if (!fixed) { F(404, 148, 18, 14, c_black); F(409, 152, 8, 6, c_grey2); }   /* the empty socket */
    draw_elf(228, 148, 0);
    box(186, 148, 160, 30, c_wood, c_wood2);                          /* the counter, in front of him */
    F(186, 148, 160, 5, c_wood2);
    F(352, 28, 110, 24, c_dark);
    gfx_text8(OX + 358, OY + 34, "NO REFUNDS", c_gold);
}

static void draw_toys(void)                        /* the machine spraying presents */
{
    int i;
    for (i = 0; i < 16; i++) {
        float k = toyt * 70 - i * 8;
        int x, y;
        if (k < 0) continue;
        x = 316 - (int)(k * (0.7f + 0.1f * (i % 5)));
        y = 150 - (int)(k * 0.8f) + (int)(k * k * 0.012f);
        if (x < 6 || y > GROUND) continue;
        F(x, y, 12, 12, i % 3 == 0 ? c_red : i % 3 == 1 ? c_gold : c_blue);
        F(x + 5, y, 2, 12, c_white);
        F(x, y + 5, 12, 2, c_white);
    }
}

static void scene_title(void)
{
    int i, lift = brow > 0 ? 2 : 0;
    F(0, 0, SW, SH, c_night);
    for (i = 0; i < 70; i++) {
        int sx = (i * 97) % SW, sy = (i * 61) % SH;
        F(sx, sy, 2, 2, ((int)(tt * 3) + i) % 7 ? c_white : c_grey2);
    }
    for (i = 0; i < 3; i++) {                                         /* a stage light, in soft steps */
        static const short lw_[3] = {348, 288, 228}, lh_[3] = {168, 148, 128};
        int c = i == 0 ? pal_nearest(26, 30, 66) : i == 1 ? pal_nearest(42, 46, 94) : pal_nearest(62, 60, 120);
        F(SW / 2 - lw_[i] / 2, 140 - lh_[i] / 2 + 12, lw_[i], lh_[i] - 24, c);
        F(SW / 2 - lw_[i] / 2 + 14, 140 - lh_[i] / 2, lw_[i] - 28, lh_[i], c);
    }
    draw_glasses(SW / 2, 132, 9, lift);
    draw_elf(54, 234 + (int)(tt * 3) % 2 * 2, 1);
    draw_elf(426, 234 + (int)(tt * 3 + 1) % 2 * 2, 1);
    if (tt > 0.3f) gfx_text(OX + 148, OY + 14, "ZAK McSANTA", c_gold);
    if (tt > 1.2f) gfx_text8(OX + 184, OY + 38, "AND THE ALIENS", c_red);
    if (tt > 2.5f && ((int)(tt * 2) & 1))
        gfx_text8(OX + 158, OY + 254, "CLICK TO BEGIN", c_white);
}

static void scene_end(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_night);
    for (i = 0; i < 60; i++) F((i * 97) % SW, (i * 61) % SCENE_H, 2, 2, c_white);
    for (i = 0; i < 9; i++) {                                 /* the sleigh crossing the sky */
        int x = (int)(endt * 60) % (SW + 160) - 80 + i * 6;
        if (x > 0 && x < SW - 6) F(x, 40 - i, 5, 4, c_gold);
    }
    gfx_text(OX + 92, OY + 62, "MERRY CHRISTMAS", c_gold);
    gfx_text(OX + 148, OY + 90, "ZAK McSANTA", c_red);
    draw_santa(170, 176, ((int)(endt * 4) & 1));
    draw_elf(250, 176, 0);
    draw_elf(306, 176, 0);
    gfx_text8(OX + 128, OY + 190, "Click to play again", c_white);
}

/* ---- the game ---- */
static const Spot *spots(void)
{
    return room == R_BED ? bed_spots : room == R_LIVING ? living_spots :
           room == R_STREET ? street_spots : room == R_SHOP ? shop_spots : NULL;
}

void zak_update(double dt)
{
    float d = zt - zx;
    tt += (float)dt;
    if (room == R_TITLE) {
        brow -= (float)dt;
        if (brow < -2.0f) brow = 0.55f;                /* the eyebrows go up every couple of seconds */
        return;
    }
    if (msg_t > 0) msg_t -= (float)dt;
    if (d > 2 || d < -2) {                          /* never past the place he is going to, however long the frame */
        float s = (float)dt * 100;
        if (s >= fabsf(d)) zx = zt; else zx += d > 0 ? s : -s;
        walk += (float)dt * 8;
    }
    if (room == R_END) endt += (float)dt;
    if (fixed && toyt < 6) toyt += (float)dt;
    if (fixed && toyt > 4 && room != R_END) { room = R_END; endt = 0; }     /* the curtain comes down by itself */
}

static void bag_slot(int n, int kind, int sel)
{
    int x = 44 + n * 50, y = SCENE_H + 26;
    F(x, y, 44, 36, sel ? c_white : c_black);
    F(x + 2, y + 2, 40, 32, c_snow2);
    if (kind == 0) draw_glasses(x + 22, y + 14, 2, 0);
    else if (kind == 1) { F(x + 10, y + 10, 10, 20, c_gold); F(x + 20, y + 12, 16, 6, c_gold); F(x + 28, y + 20, 8, 5, c_gold); }
    else { F(x + 14, y + 10, 18, 18, c_grey); F(x + 19, y + 15, 8, 8, c_black);
           F(x + 10, y + 16, 4, 6, c_grey); F(x + 32, y + 16, 4, 6, c_grey); }
}

void zak_draw(int x, int y)
{
    int n = 0;
    OX = x; OY = y;
    if (room == R_TITLE) { scene_title(); return; }
    switch (room) {
    case R_BED:    scene_bed(); break;
    case R_LIVING: scene_living(); break;
    case R_STREET: scene_street(); break;
    case R_SHOP:   scene_shop(); break;
    default:       scene_end(); break;
    }
    if (room != R_END) {
        if (fixed && room == R_SHOP) draw_toys();
        draw_santa((int)zx, GROUND, ((int)walk & 1) && (zt - zx > 2 || zx - zt > 2));
    }
    /* the sentence */
    F(0, SCENE_H, SW, 22, c_black);
    if (msg_t > 0) gfx_text(OX + 8, OY + SCENE_H + 3, msg, c_white);
    /* the bag */
    F(0, SCENE_H + 22, SW, SH - SCENE_H - 22, pal_nearest(40, 40, 48));
    gfx_text8(OX + 6, OY + SCENE_H + 36, "BAG", c_white);
    if (has_glass) bag_slot(n++, 0, bag_sel == 0);
    if (has_key) bag_slot(n++, 1, bag_sel == 1);
    if (has_cog && !fixed) bag_slot(n, 2, bag_sel == 2);
    gfx_text8(OX + 300, OY + SCENE_H + 36, "Esc  back to the disks", c_grey);
}

static void go(int r, int where, const char *line) { room = r; zx = zt = (float)where; say(line); }

static void act(int id)
{
    switch (id) {
    case H_GLASSES:
        if (!has_glass) { has_glass = 1; say("My funny glasses! Nose and all."); }
        else say("The table is empty now.");
        break;
    case H_BED: say("Made, for once. Santa is tidy."); break;
    case H_WINDOW: say("Snow, all the way down the street."); break;
    case H_POSTER: say("My poster of the funny glasses."); break;
    case H_LAMP: say("A lamp. It lights the room nicely."); break;
    case H_DOOR_OUT: go(R_LIVING, 380, "The living room. The fire is lit."); break;
    case H_FRONT: go(R_STREET, 60, "Snow! And the sleigh is loaded."); break;
    case H_RUG:
        if (!has_key) { has_key = 1; say("A key, under the rug! Whose lock?"); }
        else say("Just a rug now.");
        break;
    case H_TV: say("The news says the elves have landed."); break;
    case H_TREE: say("A fine tree. The star is on properly."); break;
    case H_FIRE: say("Warm. Mind the stockings."); break;
    case H_HOME: go(R_LIVING, 420, "Home again, and the fire still going."); break;
    case H_SLEIGH: say("Loaded and ready, once the toys are made."); break;
    case H_POST: say("The lamp hums, the way they do."); break;
    case H_SHOPDOOR:
        if (has_key) go(R_SHOP, 70, "The key fits! Inside the pawn shop.");
        else say("Shut, and locked. A key would help.");
        break;
    case H_STREETDOOR: go(R_STREET, 120, "Back out in the snow."); break;
    case H_ELF:
        if (fixed) say("The elf says: thank you, Zak McSanta!");
        else if (has_cog) say("The elf points at his machine. Go on, then.");
        else if (has_glass) { has_cog = 1; say("He laughs at the glasses and hands you a cog!"); }
        else say("The elf is gloomy. Something to cheer him up?");
        break;
    case H_SHELF: say("Junk, all of it. Lovely junk."); break;
    case H_MACHINE:
        if (fixed) say("Toys for everybody!");
        else if (has_cog) { fixed = 1; toyt = 0; say("The cog fits! The machine makes toys again."); }
        else say("A cog is missing. Ask the elf.");
        break;
    default: break;
    }
}

/* x, y are already relative to the screen's top left corner */
int zak_title(void) { return room == R_TITLE; }
void zak_click(int x, int y)
{
    const Spot *s;
    if (room == R_TITLE) {
        room = R_BED; gmus_stop();
        say("ZAK McSANTA. Take the glasses off the table.");
        return;
    }
    if (room == R_END) { zak_start(); return; }
    if (fixed && toyt > 1.5f && room == R_SHOP) { room = R_END; endt = 0; return; }
    if (y >= SCENE_H + 22) {                        /* the bag: pick a thing up and put it down again */
        int n = 0, want = x >= 44 ? (x - 44) / 50 : -1;
        if (want >= 0) {
            if (has_glass && n++ == want) { bag_sel = bag_sel == 0 ? -1 : 0; return; }
            if (has_key && n++ == want) { bag_sel = bag_sel == 1 ? -1 : 1; return; }
            if (has_cog && !fixed && n == want) bag_sel = bag_sel == 2 ? -1 : 2;
        }
        return;
    }
    if (y >= SCENE_H) return;
    for (s = spots(); s && s->w; s++)
        if (x >= s->x && x < s->x + s->w && y >= s->y && y < s->y + s->h) {
            if (s->x + s->w / 2 > 40 && s->x + s->w / 2 < SW - 40) zt = (float)(s->x + s->w / 2);
            bag_sel = -1;
            act(s->id);
            return;
        }
    zt = (float)(x < 30 ? 30 : x > SW - 30 ? SW - 30 : x);
    if (msg_t <= 0) say("Click a thing to see what it does.");
}
