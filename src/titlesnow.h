/* Snow over the opening scene, [N] (24 December 2026).  It comes by itself on Christmas Day, so also at the midnight that
   brings it in (titleday.h); once [N] has been pressed the date has no more say.  160 flakes at three depths, all in whole
   numbers: the far ones, small and slow, come down behind the sea wall, the middle ones into the bay, the near ones past the
   glass, in front of the tree.  The wind is one for all of them and gusts; the town scrolling by carries them along by depth.
   While it lasts the roofs of the front row turn white, in patches first; a second pixel after a minute; it melts afterwards. */
#define NFLAKE 160
static struct { int x, y; short v; unsigned char on; } flake[NFLAKE];     /* 16 bits below the point; v in pixels a second */
static int snow_on, snow_hand;        /* it is snowing; somebody pressed [N] */
static float snow_deep;               /* seconds of snow lying on the roofs, up to 90 */
static short snow_rh[LOOPW];          /* how high each column of the waterfront stands, looked up a few at a time */
static int snow_rn;

static int snow_rand(int n) { static unsigned s = 2026; s = s * 1103515245u + 12345u; return (int)((s >> 12) % (unsigned)n); }

static void __attribute__((noinline, optimize("Os"))) snow_caps(float off)
{   /* on the front row, straight after it is drawn, so that whatever flies or drives in front hides it */
    int x, n, sc = (int)(off - camera.lost), cut = (int)camera.cut, gap = (int)(GAP_W + camera.back), one, two;
    if (snow_deep <= 0) return;
    for (n = 0; n < 16 && snow_rn < LOOPW; n++, snow_rn++) snow_rh[snow_rn] = (short)(CITY_Y - roof_y(snow_rn));
    one = (int)(snow_deep * 2.2f); two = (int)((snow_deep - 60) * 2.4f);
    for (x = 0; x < TW; x++) {
        int w = x + sc, c, h, l, r, k;
        if (cut >= 0) { if (w >= cut + gap) w -= gap; else if (w >= cut) continue; }      /* nothing stands in the empty lot */
        if (w < 0) continue;
        c = w % LOOPW;
        if (c >= snow_rn || (h = snow_rh[c]) < 20) continue;
        l = snow_rh[c ? c - 1 : LOOPW - 1]; r = snow_rh[c < LOOPW - 1 ? c + 1 : 0];
        if (h - l > 3 && h - r > 3) continue;                   /* no snow lies on a mast */
        k = ((c / 3) * 29 + c * 5) & 63;                        /* some places turn white before others */
        if (one <= k) continue;
        gpx(x, CITY_Y - h, P_SNOW + (two > k ? 7 : 9));
        if (two > k && h - l < 3 && h - r < 3) {
            int y = CITY_Y - h - 1, u = (unsigned)y < TH ? fb[y * TW + x] : 0;
            if (u < P_BAUBLE || u > P_BAUBLE + 5) gpx(x, y, P_SNOW + 10);       /* the red beacon stays clear of it */
        }
    }
}

static void __attribute__((noinline, optimize("Os"))) snow_step(float t, float dt, float off, int near_)
{   /* first call of a frame: everything moves, the two far depths are drawn; the second, after the tree: the near ones */
    static const unsigned char upto[4] = {0, 70, 126, NFLAKE};
    static const short wf[3] = {50, 80, 130}, sf[3] = {45, 80, 135}, pf[3] = {10, 20, 30};      /* hundredths: the wind, the scrolling, the opening pan */
    static signed char sway[64];
    static float off0; static int pan0, was;
    int i, d, k, tick = (int)(t * 14) & 1023;
    if (!near_) {
        float wind = 5 + 9 * sinf(t * .11f), g = sinf(t * .37f) * sinf(t * .083f), go = off - off0;
        int dp = pan_y - pan0;
        off0 = off; pan0 = pan_y;
        if (g > .2f) wind += (g - .2f) * 45;                    /* a gust */
        if (dt > .1f) dt = .1f;
        if (fabsf(go) > 30) go = 0;                             /* the view was put somewhere else */
        if (!sway[16]) for (i = 0; i < 64; i++) sway[i] = (signed char)(sinf(i * 6.2832f / 64) * 5);
        if (!snow_hand) snow_on = day_is == 1225;
        snow_deep += snow_on ? dt : -dt * .7f;
        if (snow_deep < 0) snow_deep = 0;
        if (snow_deep > 90) snow_deep = 90;
        k = (int)(dt * 65536);
        for (d = 0; d < 3; d++) {
            int dx = (int)((wind * dt * wf[d] - go * sf[d]) * 655.36f), dy = dp * pf[d] * 655;
            int foot = d == 0 ? CITY_Y - 2 : d == 1 ? SEA_Y + 22 : TH;
            if (foot > TH) foot = TH;
            for (i = upto[d]; i < upto[d + 1]; i++) {
                if (!flake[i].on) {
                    if (!snow_on || was) continue;              /* they start above the picture, spread so that they never come in rows */
                    flake[i].on = 1; flake[i].v = (short)(d == 0 ? 15 + snow_rand(8) : d == 1 ? 26 + snow_rand(11) : 44 + snow_rand(20));
                    flake[i].x = snow_rand(TW + 8) << 16; flake[i].y = -(snow_rand(foot) << 16);
                }
                flake[i].x += dx; flake[i].y += flake[i].v * k + dy;
                if (flake[i].x < 0) flake[i].x += (TW + 8) << 16;
                else if (flake[i].x >= (TW + 8) << 16) flake[i].x -= (TW + 8) << 16;
                if (flake[i].y >= foot << 16) { flake[i].y = -(snow_rand(6) << 16); flake[i].x = snow_rand(TW + 8) << 16; if (!snow_on) flake[i].on = 0; }
                else if (!snow_on && flake[i].y < 0) flake[i].on = 0;
            }
        }
        was = snow_on;
        if (!snow_on) for (i = 0; i < NFLAKE; i++) if (flake[i].on) break;
        if (!snow_on && i == NFLAKE) return;
    }
    for (i = near_ ? upto[2] : 0; i < (near_ ? NFLAKE : upto[2]); i++) {
        int x, y;
        if (!flake[i].on) continue;
        x = (flake[i].x >> 16) - 4 + (sway[(i * 13 + tick * (i < upto[1] ? 1 : 2)) & 63] * (i < upto[1] ? 1 : i < upto[2] ? 2 : 3) >> 2);
        y = flake[i].y >> 16;
        if ((unsigned)x >= TW - 1 || (unsigned)y >= TH - 1) continue;
        if (i < upto[1]) fb[y * TW + x] = (unsigned char)(P_SNOW + 4 + (i & 1));
        else if (i < upto[2] || resc.game) fb[y * TW + x] = (unsigned char)(P_SNOW + 8);       /* in the rescue none as big as the invaders' snowballs */
        else {
            unsigned char *p = fb + y * TW + x;
            p[0] = p[1] = p[TW] = P_SNOW + 11; p[TW + 1] = P_SNOW + 8;
        }
    }
}
