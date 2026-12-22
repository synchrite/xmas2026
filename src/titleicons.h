/* A small grid of icons in the bottom right corner (owner, 21 December 2026): what the scene's keys
 * do, and which are on.  A red cross over the tree, the aurora, the fireworks or the XMAS text when
 * that is switched off; a gold frame round the game that is running.  Click (or tap) one for the
 * same as its key.  Shown for a few seconds after the mouse moves (and at the start), so the boats and the bay
 * behind them are clear the rest of the time.
 * Drawn here, cell by cell; no pictures. */
#define IC_W 18
#define IC_H 13
#define IC_N 12
#define IC_X (TW - 6 * IC_W - 3)
#define IC_Y (TH - 2 * IC_H - 3)
static const char ic_key[IC_N] = {'T', 'C', 'A', 'X', 'M', 'S', 'G', 'R', 'D', 'B', 'K', 'O'};
static float ic_seen = 6;               /* when the mouse last moved: they show for a while after, and at the start */
static int ic_hover = -1;

static int ic_at(int x, int y)          /* which cell is under (x, y), or -1 */
{
    if (x < IC_X || y < IC_Y || x >= IC_X + 6 * IC_W || y >= IC_Y + 2 * IC_H) return -1;
    return (y - IC_Y) / IC_H * 6 + (x - IC_X) / IC_W;
}

static void __attribute__((noinline, optimize("Os"))) ic_glyph(int x, int y, const char *s, int c)
{   /* X M A S in a 3x5 hand of their own */
    static const unsigned short g[4] = {0x5AAD /* X */, 0x5FED /* M */, 0x2BED /* A */, 0x79CF /* S */};
    int b;
    for (; *s; s++, x += 4) {
        int w = *s == 'X' ? 0 : *s == 'M' ? 1 : *s == 'A' ? 2 : 3;
        for (b = 0; b < 15; b++) if (g[w] >> (14 - b) & 1) gpx(x + b % 3, y + b / 3, c);
    }
}

static void __attribute__((noinline, optimize("Os"))) ic_draw(int i, int x, int y, float t)
{   /* the picture in cell i, its top left at (x, y): 18 x 13, drawn inside 16 x 11 */
    int k, cx = x + IC_W / 2, cy = y + IC_H / 2;
    switch (ic_key[i]) {
    case 'T': ic_glyph(x + 2, y + 4, "XMAS", P_STAR + 20); break;
    case 'C': for (k = 0; k < 7; k++) vfill(cx - k / 1 + 0 - (k > 3), cx + k / 1 + 1 + (k > 3), y + 2 + k, y + 3 + k, P_TREE + 12 + (k & 1) * 6);
              vfill(cx, cx + 1, y + 9, y + 11, P_SNTA + 4); gpx(cx, y + 1, P_STAR + 22); gpx(cx - 2, y + 6, P_BAUBLE + 4); gpx(cx + 2, y + 8, P_BAUBLE + 16); break;
    case 'A': for (k = 0; k < 12; k++) { int h = 4 + (int)(2.5f * sinf(k * .9f + t * 1.5f)); vfill(x + 3 + k, x + 4 + k, y + 2 + (6 - h) / 2, y + 2 + (6 - h) / 2 + h, k & 1 ? P_TREE + 20 : P_PLASMA + 22); } break;
    case 'X': for (k = 0; k < 8; k++) { float a = k * .785f; int j; for (j = 1; j < 5; j++) gpx(cx + (int)(cosf(a) * j), cy + (int)(sinf(a) * j), j < 3 ? P_STAR + 22 : k & 1 ? P_SNTA : P_BAUBLE + 14); } break;
    case 'M': vfill(x + 2, x + 16, y + 2, y + 11, P_SNOW + 3); vfill(x + 4, x + 14, y + 3, y + 6, P_SNOW + 10);     /* a cassette */
              vfill(x + 5, x + 13, y + 7, y + 10, P_CITY + 1);
              for (k = 0; k < 2; k++) { int rx = x + 6 + k * 5; vfill(rx, rx + 2, y + 8, y + 9, P_SNOW + 11); }
              vfill(x + 4, x + 14, y + 4, y + 5, P_SNTA); break;
    case 'S': vfill(x + 3, x + 15, y + 1, y + 10, P_SNOW + 6); vfill(x + 4, x + 14, y + 2, y + 9, P_PLASMA + 4);      /* a little screen, a star going by */
              gpx(x + 5 + ((int)(t * 6) % 9), y + 4, P_STAR + 22); gpx(x + 11, y + 7, P_STAR + 12); vfill(cx - 2, cx + 2, y + 10, y + 12, P_SNOW + 6); break;
    case 'G': for (k = 0; k < 16; k++) gpx(cx + (int)(cosf(k * .3927f) * 4.4f), cy + (int)(sinf(k * .3927f) * 4.4f), P_SNTA + 2);
              vfill(cx - 6, cx - 2, cy, cy + 1, P_SNOW + 11); vfill(cx + 2, cx + 6, cy, cy + 1, P_SNOW + 11);
              vfill(cx, cx + 1, cy - 6, cy - 2, P_SNOW + 11); vfill(cx, cx + 1, cy + 2, cy + 6, P_SNOW + 11); break;
    case 'R': vfill(cx - 3, cx + 3, cy - 3, cy - 1, P_SNOW + 9); vfill(cx - 7, cx + 7, cy - 1, cy + 1, P_SNOW + 6);     /* the Needle's saucer */
              for (k = -6; k <= 6; k += 3) gpx(cx + k, cy, (int)(t * 4 + k) & 1 ? P_STAR + 22 : P_BAUBLE + 4);
              for (k = 0; k < 4; k++) gpx(cx - 1 + (k & 1) * 2, cy + 2 + k, P_STAR + 8); break;
    case 'D': vfill(x + 2, x + 16, cy, cy + 3, P_SNTA); vfill(x + 5, x + 12, cy - 3, cy, P_SNTA);                       /* a car */
              vfill(x + 6, x + 11, cy - 2, cy, P_SNOW + 9); gpx(x + 15, cy + 1, P_STAR + 22);
              vfill(x + 4, x + 6, cy + 3, cy + 5, P_SNOW); vfill(x + 12, x + 14, cy + 3, cy + 5, P_SNOW); break;
    case 'B': vfill(x + 2, x + 16, cy + 1, cy + 3, P_STAR + 14); vfill(x + 4, x + 14, cy + 3, cy + 4, P_STAR + 14);    /* a boat on the water */
              vfill(x + 6, x + 11, cy - 3, cy + 1, P_SNOW + 11); vfill(x + 7, x + 10, cy - 2, cy - 1, P_SEA + 3);
              for (k = 0; k < 16; k += 2) gpx(x + 1 + k + ((int)(t * 4) & 1), cy + 5, P_SEA + 4); break;
    case 'K': vfill(cx - 4, cx + 5, cy - 2, cy + 4, P_SNOW + 5);                                                        /* Katmai's face */
              for (k = 0; k < 3; k++) { vfill(cx - 4 + k, cx - 3 + k, cy - 5 + k, cy - 2, P_SNOW + 5); vfill(cx + 4 - k, cx + 5 - k, cy - 5 + k, cy - 2, P_SNOW + 5); }
              gpx(cx - 2, cy, P_STAR + 20); gpx(cx + 2, cy, P_STAR + 20); gpx(cx, cy + 2, P_SNTA + 3);
              vfill(cx - 4, cx + 5, cy + 4, cy + 5, P_SNTA); break;
    default: small_text(cx - 4, cy - 4, "?", P_SNOW + 11); break;                                                       /* O: every key */
    }
}

static void __attribute__((noinline, optimize("Os"))) icons_draw(float t)
{
    int i;
    vfill(IC_X - 3, TW, IC_Y - 3, TH, 0);         /* a dark plate under them, over the ticker's end */
    for (i = 0; i < IC_N; i++) {
        int x = IC_X + i % 6 * IC_W, y = IC_Y + i / 6 * IC_H, k = ic_key[i], on = 0, off = 0;
        switch (k) {
        case 'T': off = !show_text; break;
        case 'C': off = !show_tree; break;
        case 'A': off = !show_aurora; break;
        case 'X': off = !show_fire; break;
        case 'S': on = saver != 0; break;
        case 'G': on = aim_on; break;
        case 'R': on = resc.game != 0; break;
        case 'D': on = race_on == 1; break;
        case 'B': on = race_on == 2; break;
        case 'K': on = kat.st != 0 || team.crash != 0; break;
        case 'O': on = opts; break;
        }
        vfill(x, x + IC_W - 1, y, y + IC_H - 1, i == ic_hover ? P_CITY + 4 : P_CITY + 1);
        ic_draw(i, x, y, t);
        if (off) for (k = 0; k < 11; k++) { gpx(x + 3 + k, y + 1 + k, P_SNTA); gpx(x + 4 + k, y + 1 + k, P_SNTA); gpx(x + 13 - k, y + 1 + k, P_SNTA); gpx(x + 14 - k, y + 1 + k, P_SNTA); }
        if (on) { vfill(x, x + IC_W - 1, y, y + 1, P_STAR + 20); vfill(x, x + IC_W - 1, y + IC_H - 2, y + IC_H - 1, P_STAR + 20);
                  vfill(x, x + 1, y, y + IC_H - 1, P_STAR + 20); vfill(x + IC_W - 2, x + IC_W - 1, y, y + IC_H - 1, P_STAR + 20); }
    }
}
