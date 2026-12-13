/* ZAK McSANTA AND THE ALIENS - a point-and-click adventure on the Dandy PC.
 *
 * Four things to do, in order, and every one of them is a single click on the
 * obvious thing: find the key under the rug, open the sleigh, find the cog in the
 * snow, put the cog in the toy machine.  Nothing can be lost, nothing can be done
 * in the wrong order, and nobody can die - it is meant for a three-year-old with a
 * mouse.  The elves have two noses, which is their own business.
 *
 * Every scene is drawn from rectangles, so the whole game costs no artwork at all. */
#include <string.h>
#include <stdio.h>
#include "xmas.h"

#define SW 480                          /* the Dandy PC's screen, inside R_SCR */
#define SH 304
#define SCENE_H 208                     /* the picture; below it the sentence and the bag */
#define GROUND 176                      /* where feet stand */

enum { R_HOME, R_YARD, R_SHOP, R_END };
enum { H_NONE, H_RUG, H_TV, H_TREE, H_DOOR, H_SLEIGH, H_SNOWMAN, H_HOUSE, H_ELF, H_SNOW, H_MACHINE };

typedef struct { short x, y, w, h; unsigned char id; const char *name; } Spot;

static const Spot home_spots[] = {
    {150, 150, 120,  30, H_RUG,  "the rug"},
    { 36,  96,  74,  58, H_TV,   "the television"},
    {300,  60, 110, 116, H_TREE, "the tree"},
    {420,  70,  54, 108, H_DOOR, "the front door"},
    {0, 0, 0, 0, 0, 0}
};
static const Spot yard_spots[] = {
    {230,  96, 180,  82, H_SLEIGH,  "the sleigh"},
    { 60, 106,  70,  72, H_SNOWMAN, "the snowman"},
    {  6,  60,  46, 118, H_HOUSE,   "your front door"},
    {0, 0, 0, 0, 0, 0}
};
static const Spot shop_spots[] = {
    {196,  92,  52,  86, H_ELF,     "an elf"},
    {286,  70, 150, 108, H_MACHINE, "the toy machine"},
    { 24, 130, 120,  48, H_SNOW,    "a pile of snow"},
    {0, 0, 0, 0, 0, 0}
};

static int room, has_key, has_cog, fixed, started;
static float zx, zt, walk, endt, toyt;
static char msg[64];
static float msg_t;
static int bag_sel = -1;
static int c_night, c_wall, c_floor, c_snow, c_sky, c_wood, c_red, c_green, c_gold,
           c_skin, c_white, c_black, c_grey, c_blue, c_dark;

static void say(const char *s) { strncpy(msg, s, sizeof msg - 1); msg[sizeof msg - 1] = 0; msg_t = 4.0f; }

void zak_start(void)
{
    room = R_HOME; has_key = has_cog = fixed = 0; bag_sel = -1;
    zx = zt = 240; walk = 0; endt = 0; toyt = 0;
    say("ZAK McSANTA AND THE ALIENS.  Click the rug.");
    if (started) return;
    started = 1;
    c_night = pal_nearest(16, 18, 44);   c_wall  = pal_nearest(92, 58, 44);
    c_floor = pal_nearest(132, 88, 52);  c_snow  = pal_nearest(236, 240, 248);
    c_sky   = pal_nearest(24, 30, 72);   c_wood  = pal_nearest(150, 100, 56);
    c_red   = pal_nearest(196, 36, 36);  c_green = pal_nearest(40, 128, 56);
    c_gold  = pal_nearest(238, 196, 72); c_skin  = pal_nearest(236, 190, 150);
    c_white = pal_nearest(248, 248, 248); c_black = pal_nearest(8, 8, 12);
    c_grey  = pal_nearest(140, 140, 150); c_blue = pal_nearest(60, 110, 210);
    c_dark  = pal_nearest(52, 34, 26);
}

/* ---- little drawings ---- */
static int OX, OY;                       /* where the screen sits */
#define F(x, y, w, h, c) gfx_fill(OX + (x), OY + (y), (w), (h), (c))

static void draw_santa(int x, int y, int step)      /* y is the ground under his boots */
{
    int lean = step ? 1 : 0;
    F(x - 9, y - 40, 18, 22, c_red);                 /* coat */
    F(x - 10, y - 24, 20, 4, c_black);               /* belt */
    F(x - 3, y - 24, 6, 4, c_gold);                  /* buckle */
    F(x - 7, y - 52, 14, 12, c_skin);                /* face */
    F(x - 8, y - 44, 16, 6, c_white);                /* beard */
    F(x - 8, y - 56, 16, 5, c_red);                  /* hat */
    F(x - 9, y - 52, 18, 3, c_white);
    F(x + 4, y - 60, 5, 5, c_white);                 /* bobble */
    F(x - 13 + lean, y - 38, 5, 16, c_red);          /* arms */
    F(x + 8 - lean, y - 38, 5, 16, c_red);
    F(x - 8 + lean, y - 18, 7, 18, c_black);         /* legs and boots */
    F(x + 1 - lean, y - 18, 7, 18, c_black);
}

static void draw_elf(int x, int y)
{
    F(x - 8, y - 34, 16, 20, c_green);               /* tunic */
    F(x - 7, y - 48, 14, 14, c_skin);                /* head */
    F(x - 5, y - 42, 4, 7, c_skin);                  /* two noses - they are aliens, after all */
    F(x + 1, y - 42, 4, 7, c_skin);
    F(x - 6, y - 45, 3, 3, c_black);                 /* eyes */
    F(x + 3, y - 45, 3, 3, c_black);
    F(x - 8, y - 54, 16, 7, c_red);                  /* pointy hat */
    F(x - 2, y - 60, 7, 7, c_red);
    F(x + 3, y - 62, 4, 4, c_gold);
    F(x - 12, y - 32, 5, 14, c_green);
    F(x + 7, y - 32, 5, 14, c_green);
    F(x - 7, y - 14, 6, 14, c_dark);
    F(x + 1, y - 14, 6, 14, c_dark);
}

static void draw_tree(int x, int y, int w, int h)
{
    int i, lay = 4;
    F(x + w / 2 - 5, y + h - 14, 10, 14, c_dark);
    for (i = 0; i < lay; i++) {
        int lh = h / lay, ly = y + i * lh, lw = w * (i + 2) / (lay + 2);
        F(x + w / 2 - lw / 2, ly, lw, lh - 2, c_green);
    }
    F(x + w / 2 - 4, y - 7, 9, 9, c_gold);
    for (i = 0; i < 7; i++)
        F(x + 8 + (i * 37) % (w - 16), y + 10 + (i * 29) % (h - 24), 4, 4, (i & 1) ? c_red : c_gold);
}

static void scene_home(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_wall);
    F(0, GROUND, SW, SCENE_H - GROUND, c_floor);
    for (i = 0; i < SW; i += 40) F(i, 0, 3, GROUND, c_dark);      /* panelling */
    F(150, 150, 120, 26, c_red);                                   /* rug */
    F(158, 155, 104, 16, pal_nearest(222, 90, 90));
    if (!has_key) F(252, 160, 8, 5, c_gold);                       /* a glint of key */
    F(36, 96, 74, 58, c_dark);                                     /* television */
    F(42, 102, 62, 42, c_blue);
    draw_elf(73, 142);
    F(36, 154, 74, 8, c_grey);
    draw_tree(300, 60, 110, 116);
    F(420, 70, 54, 108, c_wood);                                   /* front door */
    F(424, 74, 46, 100, pal_nearest(120, 76, 40));
    F(462, 122, 6, 6, c_gold);
}

static void scene_yard(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_sky);
    for (i = 0; i < 40; i++) F((i * 73) % SW, (i * 51) % GROUND, 2, 2, c_white);   /* stars */
    F(0, GROUND - 14, SW, SCENE_H - GROUND + 14, c_snow);
    F(0, 40, 60, GROUND - 40, c_wall);                             /* the corner of the house */
    F(6, 60, 46, 118, c_wood);
    F(10, 64, 38, 110, pal_nearest(120, 76, 40));
    F(44, 116, 6, 6, c_gold);
    F(60, 136, 70, 42, c_snow);                                    /* snowman */
    F(72, 118, 46, 34, c_snow);
    F(80, 106, 30, 26, c_snow);
    F(86, 114, 4, 4, c_black); F(100, 114, 4, 4, c_black);
    F(92, 120, 10, 4, pal_nearest(230, 130, 40));
    F(76, 100, 38, 6, c_black); F(84, 86, 22, 16, c_black);
    F(230, 130, 180, 46, c_red);                                   /* sleigh */
    F(230, 118, 40, 14, c_red);
    F(236, 176, 160, 6, c_gold);
    F(226, 160, 14, 22, c_gold);
    F(252, 100, 140, 32, pal_nearest(150, 24, 24));
    if (!has_key) F(300, 146, 10, 8, c_black);                      /* the keyhole */
    else F(300, 146, 10, 8, c_gold);
}

static void scene_shop(void)
{
    int i;
    F(0, 0, SW, SCENE_H, pal_nearest(60, 44, 90));
    F(0, GROUND, SW, SCENE_H - GROUND, c_wood);
    F(24, 40, 120, 56, c_sky);                                     /* window on the snow */
    F(28, 44, 112, 48, c_night);
    for (i = 0; i < 16; i++) F(32 + (i * 31) % 104, 48 + (i * 17) % 40, 3, 3, c_white);
    F(24, 130, 120, 48, c_snow);                                   /* snow blown in at the door */
    if (!has_cog) { F(96, 142, 14, 14, c_grey); F(100, 146, 6, 6, pal_nearest(60, 44, 90)); }
    F(286, 70, 150, 108, c_grey);                                  /* toy machine */
    F(294, 78, 134, 64, c_dark);
    F(300, 84, 50, 50, fixed ? c_green : c_black);
    F(360, 90, 60, 14, fixed ? c_gold : c_dark);
    F(360, 112, 60, 14, fixed ? c_gold : c_dark);
    F(294, 150, 134, 20, c_dark);
    F(306, 154, 16, 12, fixed ? c_red : c_black);
    F(330, 154, 16, 12, fixed ? c_gold : c_black);
    F(354, 154, 16, 12, fixed ? c_green : c_black);
    F(160, 40, 160, 10, c_dark);                                   /* a shelf of toys */
    for (i = 0; i < 6; i++) F(168 + i * 25, 26, 14, 14, i % 3 == 0 ? c_red : i % 3 == 1 ? c_gold : c_green);
    draw_elf(222, GROUND);
}

static void draw_toys(void)                        /* the machine spraying presents */
{
    int i;
    for (i = 0; i < 14; i++) {
        float a = (float)i * 0.7f, k = toyt * 70 - i * 9;
        int x, y;
        if (k < 0) continue;
        x = 300 + (int)(k * (0.6f + 0.1f * (i % 5)));
        y = 150 - (int)(k * 0.8f) + (int)(k * k * 0.012f);
        if (x > SW - 10 || y > GROUND) continue;
        F(x, y, 10, 10, i % 3 == 0 ? c_red : i % 3 == 1 ? c_gold : c_blue);
        F(x + 4, y, 2, 10, c_white);
        (void)a;
    }
}

static void scene_end(void)
{
    int i;
    F(0, 0, SW, SCENE_H, c_night);
    for (i = 0; i < 60; i++) F((i * 97) % SW, (i * 61) % SCENE_H, 2, 2, c_white);
    gfx_text(OX + 92, OY + 54, "MERRY CHRISTMAS", c_gold);
    gfx_text(OX + 150, OY + 80, "ZAK McSANTA", c_red);
    draw_santa(170, 170, ((int)(endt * 4) & 1));
    draw_elf(250, 170);
    draw_elf(300, 170);
    gfx_text8(OX + 128, OY + 188, "Click to play again", c_white);
}

/* ---- the game ---- */
static const Spot *spots(void)
{
    return room == R_HOME ? home_spots : room == R_YARD ? yard_spots : room == R_SHOP ? shop_spots : NULL;
}

void zak_update(double dt)
{
    float d = zt - zx;
    if (msg_t > 0) msg_t -= (float)dt;
    if (d > 2 || d < -2) { zx += (d > 0 ? 1.f : -1.f) * (float)dt * 90; walk += (float)dt * 8; }
    if (room == R_END) endt += (float)dt;
    if (fixed && toyt < 6) toyt += (float)dt;
    if (fixed && toyt > 4 && room != R_END) { room = R_END; endt = 0; }     /* the curtain comes down by itself */
}

void zak_draw(int x, int y)
{
    const Spot *s;
    OX = x; OY = y;
    switch (room) {
    case R_HOME: scene_home(); break;
    case R_YARD: scene_yard(); break;
    case R_SHOP: scene_shop(); break;
    default:     scene_end(); break;
    }
    if (room != R_END) {
        if (fixed) draw_toys();
        draw_santa((int)zx, GROUND, ((int)walk & 1) && (zt - zx > 2 || zx - zt > 2));
    }
    /* the sentence */
    F(0, SCENE_H, SW, 22, c_black);
    if (msg_t > 0) gfx_text(OX + 8, OY + SCENE_H + 3, msg, c_white);
    /* the bag */
    F(0, SCENE_H + 22, SW, SH - SCENE_H - 22, pal_nearest(40, 40, 48));
    gfx_text8(OX + 6, OY + SCENE_H + 34, "BAG", c_white);
    if (has_key) {
        F(44, SCENE_H + 28, 40, 34, bag_sel == 0 ? c_white : c_black);
        F(52, SCENE_H + 36, 10, 18, c_gold); F(62, SCENE_H + 38, 14, 5, c_gold);
    }
    if (has_cog && !fixed) {
        F(92, SCENE_H + 28, 40, 34, bag_sel == 1 ? c_white : c_black);
        F(104, SCENE_H + 36, 18, 18, c_grey); F(109, SCENE_H + 41, 8, 8, c_black);
    }
    gfx_text8(OX + 300, OY + SCENE_H + 34, "Esc  back to the disks", c_grey);
    s = spots();
    (void)s;
}

static void go(int r, const char *line) { room = r; zx = zt = r == R_YARD ? 180.f : 120.f; say(line); }

static void act(int id)
{
    switch (id) {
    case H_RUG:
        if (!has_key) { has_key = 1; say("A key! It must be for the sleigh."); }
        else say("Just a rug now.");
        break;
    case H_TV: say("The news says the elves have landed."); break;
    case H_TREE: say("A fine tree. The star is on properly."); break;
    case H_DOOR: go(R_YARD, "Snow! And there is the sleigh."); break;
    case H_HOUSE: go(R_HOME, "Home again."); break;
    case H_SNOWMAN: say("Hello, snowman. Merry Christmas."); break;
    case H_SLEIGH:
        if (has_key) go(R_SHOP, "Whoosh! The North Pole workshop.");
        else say("It is locked. The key is hiding somewhere.");
        break;
    case H_ELF:
        if (fixed) say("The elf says: thank you, Zak McSanta!");
        else say("The elf says: my toy machine has lost its cog!");
        break;
    case H_SNOW:
        if (!has_cog) { has_cog = 1; say("A shiny cog, in the snow by the door."); }
        else say("Only snow left.");
        break;
    case H_MACHINE:
        if (fixed) say("Toys for everybody!");
        else if (has_cog) { fixed = 1; toyt = 0; say("The cog fits! The machine makes toys again."); }
        else say("A cog is missing. Have a look in the snow.");
        break;
    default: break;
    }
}

/* x, y are already relative to the screen's top left corner */
void zak_click(int x, int y)
{
    const Spot *s;
    if (room == R_END) { zak_start(); return; }
    if (fixed && toyt > 1.5f) { room = R_END; endt = 0; return; }
    if (y >= SCENE_H + 22) {                        /* the bag: pick a thing up and put it down again */
        if (has_key && x >= 44 && x < 84) bag_sel = bag_sel == 0 ? -1 : 0;
        else if (has_cog && !fixed && x >= 92 && x < 132) bag_sel = bag_sel == 1 ? -1 : 1;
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
