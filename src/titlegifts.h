/* Presents that fall off the back of the sleigh now and then (owner, 21 December 2026).  Click one
 * on its way down for a bonus: it bursts open into a firework and two more go up from the Needle.
 * Otherwise a seagull may swoop in and carry it off, or it splashes into the bay and sinks.
 * They belong to the waterfront (world x), so they scroll with it.  Drawn here; no pictures. */
#define NGIFT 4
static struct { int st, c, gull, dir; float wx, y, vy, t0, gx, gy; } gift[NGIFT];  /* st 1 falling, 2 carried off, 3 in the bay */
static float gift_next = 20, gift_said = -9;
static int gift_click, gift_got;

static void __attribute__((noinline, optimize("Os"))) draw_gift(int x, int y, int c)
{
    static const unsigned char box[5] = {P_SNTA, P_TREE + 20, P_BAUBLE + 14, P_STAR + 8, P_SNOW + 11},
                               rib[5] = {P_STAR + 20, P_STAR + 22, P_SNOW + 11, P_SNTA, P_SNTA};
    vfill(x - 3, x + 3, y - 4, y + 1, box[c]);
    vfill(x, x + 1, y - 4, y + 1, rib[c]); vfill(x - 3, x + 3, y - 2, y - 1, rib[c]);
    gpx(x - 1, y - 5, rib[c]); gpx(x + 1, y - 5, rib[c]);
}

static void __attribute__((noinline, optimize("Os"))) draw_gull(int x, int y, int f, float t)
{   /* white, grey-backed, wings beating; f: which way it flies */
    int w = sinf(t * 13) > 0 ? -1 : 1, k;
    for (k = 1; k <= 3; k++) { gpx(x - k, y - (k > 1) * w, P_SNOW + 11); gpx(x + k, y - (k > 1) * w, P_SNOW + 11); }
    gpx(x, y, P_SNOW + 8); gpx(x + f, y, P_SNOW + 11); gpx(x + 2 * f, y, P_STAR + 12);
}

static void __attribute__((noinline, optimize("Os"))) gifts_step(float t, float dt, float off)
{
    int i, k;
    if (dt > .08f) dt = .08f;
    if (santa_at[0] > 30 && santa_at[0] < TW - 30 && t > gift_next && !team.crash && !pan_y && !camera.phase && !resc.game && !race_on && !kat.st) {
        gift_next = t + (day_is == 1224 || day_is == 1225 ? 7 + light_rand() % 9 : 16 + light_rand() % 20);     /* the busy night: twice as many */
        for (i = 0; i < NGIFT && gift[i].st; i++);
        if (i < NGIFT) {
            gift[i].st = 1; gift[i].wx = santa_at[0] + 9 + off; gift[i].y = (float)santa_at[1] - 3; gift[i].vy = 0; gift[i].t0 = t;
            gift[i].c = light_rand() % 5; gift[i].gull = light_rand() % 5 < 2;
            gift[i].dir = santa_at[0] < TW / 2 ? 1 : -1; gift[i].gx = gift[i].dir > 0 ? TW + 10 : -10; gift[i].gy = gift[i].y + 40;
        }
    }
    for (i = 0; i < NGIFT; i++) {
        float x = gift[i].wx - off, y = gift[i].y, q = t - gift[i].t0;
        if (!gift[i].st) continue;
        if (gift[i].st == 1) {
            if ((gift[i].vy += 55 * dt) > 34) gift[i].vy = 34;
            gift[i].y += gift[i].vy * dt;
            gift[i].wx += sinf(q * 2.6f) * 5 * dt;                 /* it rocks as it falls */
            if (gift_click && fabsf(aim_x - x) < 14 && fabsf(aim_y - y + 2) < 14) {     /* caught! */
                int was = burst_new; float bx = burst_x, by = burst_y;
                firework_burst(x, y - 2, gift[i].c); burst_new = was; burst_x = bx; burst_y = by;
                if (show_fire) fireworks_add(2);
                audio_sfx(SFX_JINGLE); gift_got++; gift_said = t; gift[i].st = 0; continue;
            }
            if (gift[i].gull && q > .9f) {          /* the seagull goes for it */
                float dx = x - gift[i].gx, dy = y + 3 - gift[i].gy, l = sqrtf(dx * dx + dy * dy) + .01f;
                gift[i].gx += dx / l * 95 * dt; gift[i].gy += dy / l * 95 * dt;
                if (l < 4) { gift[i].st = 2; gift[i].dir = dx > 0 ? 1 : -1; gift[i].wx = gift[i].gx + off; gift[i].y = gift[i].gy; audio_sfx(SFX_WHOOSH); }
            }
            if (gift[i].y > SEA_Y + 3) { gift[i].st = 3; gift[i].t0 = t; gift[i].y = (float)SEA_Y + 3; }
        } else if (gift[i].st == 2) {               /* off with it */
            gift[i].gx += gift[i].dir * 70 * dt; gift[i].gy -= 22 * dt;
            x = gift[i].gx; y = gift[i].gy;
            if (x < -20 || x > TW + 20) { gift[i].st = 0; continue; }
            draw_gift((int)x, (int)y + 7, gift[i].c); draw_gull((int)x, (int)y, gift[i].dir, t);
            continue;
        } else if (q > 2.2f) { gift[i].st = 0; continue; }
        if (x < -30 || x > TW + 30) { gift[i].st = 0; continue; }
        if (gift[i].st == 3) {                      /* bobs, and goes under, rings spreading */
            int r = (int)(q * 9);
            for (k = -r; k <= r; k += 2) gpx((int)x + k, SEA_Y + 4 + (abs(k) > r - 2 ? 0 : 1) * 9, P_SEA + 4);
            if (q < .35f) for (k = 0; k < 6; k++) gpx((int)x + (k - 3) * 2, SEA_Y + 1 - (int)((.35f - q) * 20 * (k & 1 ? 1 : .6f)), P_SNOW + 11);
            if (q < 1.4f) draw_gift((int)x, SEA_Y + 4 + (int)(q * 4), gift[i].c);
        } else {
            draw_gift((int)x, (int)y, gift[i].c);
            if (gift[i].gull && q > .9f) draw_gull((int)gift[i].gx, (int)gift[i].gy, gift[i].gx < x ? 1 : -1, t);
        }
    }
    gift_click = 0;
    if (t - gift_said < 2 && show_text) {
        char line[32];
        sprintf(line, "A PRESENT FROM SANTA!  %d", gift_got);
        small_text(TW / 2 - (int)strlen(line) * 4, 96, line, P_STAR + 22);
    }
}
