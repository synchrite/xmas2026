/* The opening scene answers a click or a tap, as everything in the living room does: a wave of light
 * goes out through the tree's bulbs, its star sets their colours running, the moon smiles and winks,
 * Santa laughs and lets a present go, the airliner rolls, the Needle sends up a rocket, the ferry and
 * the Christmas boats sound their horns, camera flashes go off over the Kingdome, a fish leaps out of
 * the bay where it was touched, and a shooting star crosses the open sky.  Not in the aiming game or
 * the others, where a click means something else.  Drawn here; no pictures or samples. */
static struct { int click, nb, wx, wy, fx, fy, dome, sx, sy, ship; float fish, flash, star, ho; } touch;
static float touch_age(float t, float at) { return at > 0 && t >= at ? t - at : 99; }

/* a bulb's own glow and colour, with the wave going over it, or all of them running */
static int touch_bulb(int i, float t)
{
    float q = touch_age(t, touch_tree), dx, dy, d; int lit = 0;
    if (q < 1.7f) {
        dx = (float)(bulbx[i] - touch.wx); dy = (float)(bulby[i] - touch.wy);
        d = q * 150 - sqrtf(dx * dx + dy * dy);
        if (d > 0 && d < 30) { bulbl[i] = 4; lit = 1; }
        else if (d >= 30 && d < 60 && bulbl[i]) bulbl[i]--;
    }
    if (touch_age(t, touch_star) < 3) { bulbh[i] = (unsigned char)((bulbh[i] + (int)((t - touch_star) * 9)) % 5); bulbl[i] = (unsigned char)(3 + ((i + (int)(t * 12)) & 1)); }
    return lit;
}
/* the white glint on a bulb as the wave goes by */
static void touch_glint(int x, int y)
{
    int k;
    if (x < 5 || y < 5 || x > TW - 6 || y > TH - 6) return;
    for (k = 1; k < 5; k++) { int c = P_SNOW + 12 - k * 2; fb[y * TW + x - k] = fb[y * TW + x + k] = fb[(y - k) * TW + x] = fb[(y + k) * TW + x] = (unsigned char)c; }
    fb[y * TW + x] = P_SNOW + 11;
}

static void __attribute__((noinline, optimize("Os"))) touch_hit(float t, float off, int starx, int stary)
{
    int x = aim_x, y = aim_y, i, k, best = 15 * 15, nx, ny;
    if (starx >= 0 && abs(x - starx) < 13 && abs(y - stary) < 13) { touch_star = t; audio_sfx(SFX_JINGLE); return; }
    for (i = 0; i < touch.nb; i++) { int dx = bulbx[i] - x, dy = bulby[i] - y, d = dx * dx + dy * dy; if (d < best) best = d; }
    if (best < 15 * 15) { touch_tree = t; touch.wx = x; touch.wy = y; audio_sfx(SFX_TING); return; }
    if (santa_at[0] > 0 && abs(x - santa_at[0]) < 22 && abs(y - santa_at[1]) < 16) {
        if (touch_age(t, touch.ho) > 5) { touch.ho = t; gift_next = 0; }
        audio_sfx(SFX_JINGLE); return;
    }
    if (plane_at[0] > -20 && abs(x - plane_at[0]) < 16 && abs(y - plane_at[1]) < 12) { touch_plane = t; audio_sfx(SFX_WHOOSH); return; }
    if (touch_age(t, moon_gone) > MOON_AWAY + 3 && abs(x - moon_at[0]) < 14 && abs(y - moon_at[1]) < 14) { touch_moon = t; audio_sfx(SFX_CHIME); return; }
    for (k = 0; k < 3; k++) if (boat_bx[k] > -900 && x >= boat_bx[k] - 3 && x < boat_bx[k] + boat_bw[k] + 3 && y > boat_by[k] - 14 && y < boat_by[k] + 6) {
        boat_joy[k] = t; audio_sfx(SFX_TOOT); audio_sfx(SFX_JINGLE); return;
    }
    if (ferry_at[0] > -900 && x >= ferry_at[0] && x < ferry_at[0] + 132 && y > ferry_at[1] - 16 && y < ferry_at[1] + 15) { touch_ferry = t; audio_sfx(SFX_TOOT); return; }
    if (y >= SEA_Y + 6) { if (touch_age(t, touch.fish) > .9f) { touch.fish = t; touch.fx = x; touch.fy = y < SEA_Y + 14 ? SEA_Y + 14 : y; } return; }
    needle_top(off, &nx, &ny);
    if (abs(x - nx) < 13 && y > ny - 24 && y < CITY_Y) { if (show_fire) fireworks_add(1); else audio_sfx(SFX_TING); return; }
    if (lm[1]) for (k = 0; k < 4; k++) {
        int dx = front_x(lm[1]->x + (first_round(off) + k) * LOOPW, off);
        if (x >= dx && x < dx + lm[1]->w && y >= CITY_Y - lm[1]->h && y < CITY_Y) { touch.flash = t; touch.dome = lm[1]->x + (first_round(off) + k) * LOOPW; audio_sfx(SFX_CHIME); return; }
    }
    if (y < 150 && touch_age(t, touch.star) > .8f) { touch.star = t; touch.sx = x; touch.sy = y; }
}

static void __attribute__((noinline, optimize("Os"))) touch_step(float t, float off, int starx, int stary)
{
    float q; int k, x, y;
    if (touch.click) {
        touch.click = 0;
        if (!camera.phase && !pan_y && gift_said != t && team.crash != 1) touch_hit(t, off, starx, stary);
    }
    touch.nb = 0;                                   /* the tree says how many again when it is next drawn */
    if ((q = touch_age(t, touch.star)) < .8f) for (k = 0; k < 34; k++) {      /* through the very spot, and only where the sky is open */
        float u = q * 190 - 70 - k; x = touch.sx - (int)u; y = touch.sy + (int)(u * .42f);
        if (x > 0 && x < TW && y > 0 && y < 190 && fb[y * TW + x] <= P_PLASMA + 16) fb[y * TW + x] = (unsigned char)(P_SNOW + 11 - k / 4);
    }
    if ((q = touch_age(t, touch.fish)) < 1.1f) {
        x = touch.fx + (int)(q * 16) - 7; y = touch.fy - (int)(q * (.9f - q) * 105);
        if (q < .9f) { vfill(x, x + 4, y - 1, y + 1, P_SNOW + 7); vfill(x + 4, x + 5, y, y + 1, P_SNOW + 9); k = q < .45f ? 1 : -1; vfill(x - 2, x, y - 1 + k, y + k, P_SNOW + 4); }
        if (q < .3f || q > .8f) { float s = q < .3f ? q : q - .8f; for (k = -3; k <= 3; k++) { int px = touch.fx + (q < .3f ? -7 : 7) + (int)(k * (2 + s * 14)), py = touch.fy - (int)(s * (.3f - s) * (260 - 40 * abs(k))); if (px > 0 && px < TW && py < TH - 1) vfill(px, px + 1, py, py + 1, P_SNOW + 9); } }
    }
    if ((q = touch_age(t, touch.flash)) < 2.2f && lm[1]) for (k = 0; k < 5; k++) {
        int n = (int)(t * 9) * 5 + k; x = front_x(touch.dome, off) + 8 + lattice(n, 31) * (lm[1]->w - 16) / 256; y = CITY_Y - 4 - lattice(n, 32) * (lm[1]->h - 8) / 256;
        if (x > 2 && x < TW - 3) { vfill(x - 1, x + 2, y, y + 1, P_SNOW + 11); vfill(x, x + 1, y - 1, y + 2, P_SNOW + 11); }
    }
    if ((q = touch_age(t, touch_ferry)) < 2.5f && ferry_at[0] > -900) for (k = 0; k < 6; k++) {      /* steam from the whistle */
        float a = q - k * .16f; int r = 1 + (int)(a * 2);
        if (a > 0 && a < 1.5f) { x = ferry_at[0] + 66 + (int)(a * a * 9) + (k & 1); y = ferry_at[1] - 15 - (int)(a * 17); if (x > 4 && x < TW - 5) vfill(x - r, x + r, y - r / 2, y + r / 2 + 1, P_SNOW + 7 - (int)(a * 3)); }
    }
    if (touch_age(t, touch.ho) < 2 && santa_at[0] > -900 && show_text) {
        x = santa_at[0] - 40; if (x < 4) x = 4; if (x > TW - 92) x = TW - 92;
        small_text(x, santa_at[1] > 34 ? santa_at[1] - 30 : santa_at[1] + 18, "HO HO HO!", P_SNOW + 11);
    }
}
