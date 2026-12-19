/* [R] on the intro: the rescue.  A rocket knocks Santa out of the sky; he and four elves come down
 * under parachutes and stand on the rooftops.  The Needle's saucer lifts off and is flown with the
 * arrow keys (it drifts, as in Asteroids); Space fires the way it last headed.  Ice rocks cross the
 * sky and break in two, a rank of invaders marches down dropping snowballs, and the town scrolls on
 * when the saucer nears the right edge, as in Chopper Command.  Hover over somebody to beam them up.
 * Everything is drawn here from the title's own colours: no pictures, no samples. */
#define NSURV 5
#define NFOE 24
#define NLEVEL 4
static struct {
    int game;                   /* 0 no, 1 waiting for Santa to be shot down, 2 flying, 3 going home */
    int out, saved, shield, score, won, wave, need, level, face;
    float out_t, x, y, vx, vy, hurt, shot_t, end_t, try_t, wave_t, inv_dir, bomb_t, lvl_t, mort_t, start_t;
    int fx, fy;                 /* the way it fires */
    struct { int st, wx; float dx, y; } s[NSURV];       /* 1 falling, 2 on a roof, 3 in the beam, 4 aboard */
    struct { int kind; float x, y, vx, vy; } e[NFOE];   /* 1 rock, 2 half a rock, 3 invader, 4 snowball */
    struct { float x, y, vx, vy, life; int m; } b[4];   /* m: a mortar shell, lobbed up and bursting among them */
} resc;
static int resc_key, resc_tune;        /* resc_tune: 1 asks the title for the game's music, 2 it is on */
static double santa_ph;         /* puts Santa's crossing where the rescue needs it */

static void gpx(int x, int y, int c) { if ((unsigned)x < TW && (unsigned)y < TH) fb[y * TW + x] = (unsigned char)c; }

/* where this column of the waterfront is on the screen, and the other way */
static int resc_sx(int wx, float off)
{
    int x = ((wx - (int)(off - camera.lost)) % LOOPW + LOOPW) % LOOPW;
    return x > LOOPW - 60 ? x - LOOPW : x;
}
static int resc_wx(int sx, float off) { return ((sx + (int)(off - camera.lost)) % LOOPW + LOOPW) % LOOPW; }

/* the top of whatever stands in that column: a house of the town, or a landmark in front of it */
static int __attribute__((noinline, optimize("Os"))) roof_y(int c)
{
    int i, y, top = CITY_Y;
    c = (c % LOOPW + LOOPW) % LOOPW;
    for (y = 0; y < TOWNH; y++) if (town[y * LOOPW + c]) { top = CITY_Y - TOWNH + y; break; }
    for (i = 1; i < NLM; i++) if (lm[i]) {
        int d = (c - lm[i]->x + 2 * LOOPW) % LOOPW;
        if (d >= lm[i]->w) continue;
        for (y = 0; y < lm[i]->h; y++) if (lm[i]->pix[y * lm[i]->w + d]) { if (CITY_Y - lm[i]->py + y < top) top = CITY_Y - lm[i]->py + y; break; }
    }
    return top;
}

/* Santa has been hit at this spot: out they come */
static void __attribute__((noinline, optimize("Os"))) rescue_drop(float x, float y, float t, float off)
{
    int j, n;
    if (resc.out) return;
    resc.out = 1; resc.out_t = t; resc.saved = 0;
    for (j = 0; j < NSURV; j++) {
        int sx = (int)x + (j - 2) * 52 + (int)(light_rand() % 20), c;
        if (sx < 24) sx = 24 + j * 9;
        if (sx > TW - 40) sx = TW - 40 - j * 9;
        c = resc_wx(sx, off);
        for (n = 0; n < 40; n++, c++) {         /* a roof, and a level bit of it */
            int r = roof_y(c);
            if (r < CITY_Y - 14 && abs(roof_y(c - 2) - r) < 2 && abs(roof_y(c + 2) - r) < 2) break;
        }
        resc.s[j].st = 1; resc.s[j].wx = c % LOOPW;
        resc.s[j].dx = x - resc_sx(c % LOOPW, off) + (j - 2) * 5; resc.s[j].y = y + (j & 1) * 6;
    }
}

static void foe_add(int kind, float x, float y, float vx, float vy)
{
    int i;
    for (i = 0; i < NFOE; i++) if (!resc.e[i].kind) { resc.e[i].kind = kind; resc.e[i].x = x; resc.e[i].y = y; resc.e[i].vx = vx; resc.e[i].vy = vy; return; }
}
static void __attribute__((noinline, optimize("Os"))) resc_wave(void)
{
    int i, n = resc.level + resc.wave, inv = 3 + resc.level;       /* every level, more of both */
    if (n > 6) n = 6;
    for (i = 0; i < n; i++) foe_add(1, i & 1 ? -10 : TW + 10, 30 + light_rand() % 90, (i & 1 ? 1 : -1) * (14 + (int)(light_rand() % 16)), (int)(light_rand() % 17) - 8);
    for (i = 0; i < inv; i++) foe_add(3, 60 + i * 26, 22, 0, 0);
    resc.inv_dir = 1; resc.wave++;
}
static void needle_top(float off, int *x, int *y)
{
    *x = needle_x(off) + ndl_px; *y = CITY_Y - 3 - ndl_h - pan_y + PAN(95) + ndl_cut / 2 + 2;
}

static void __attribute__((noinline, optimize("Os"))) draw_survivor(int x, int y, int j, int chute, float t)
{
    int coat = j ? P_TREE + 22 : P_SNTA, hat = j ? P_SNTA : P_SNTA, k;
    int wave = chute ? 0 : (int)(t * 4 + j) & 1;
    if (chute) {
        for (k = -6; k <= 6; k++) { int h = (36 - k * k) / 9; vfill(x + k, x + k + 1, y - 16 - h, y - 15, (k + 6) / 3 & 1 ? P_SNTA : P_SNOW + 11); }
        for (k = 0; k < 8; k++) { gpx(x - 6 + k * 6 / 8, y - 15 + k, P_SNOW + 5); gpx(x + 6 - k * 6 / 8, y - 15 + k, P_SNOW + 5); }
    }
    gpx(x, y - 8, hat); vfill(x - 1, x + 2, y - 7, y - 6, P_SNOW + 11);
    vfill(x - 1, x + 2, y - 6, y - 4, P_SNTA + 3);
    vfill(x - 1, x + 2, y - 4, y - 1, coat);
    if (!j) vfill(x - 1, x + 2, y - 3, y - 2, P_SNOW + 11);
    gpx(x - 2, y - 4 - (chute || wave), coat); gpx(x + 2, y - 4 - (chute || !wave), coat);
    gpx(x - 1, y - 1, P_CITY); gpx(x + 1, y - 1, P_CITY);
}

static void __attribute__((noinline, optimize("Os"))) draw_saucer(int x, int y, float t, int fx, int fy)
{
    int k;
    vfill(x - 4, x + 5, y - 5, y - 3, P_SNOW + 9); vfill(x - 2, x + 3, y - 6, y - 5, P_SNOW + 11);      /* the dome */
    vfill(x - 8, x + 9, y - 3, y - 1, P_SNOW + 7);
    vfill(x - 12, x + 13, y - 1, y + 1, P_SNOW + 10);
    vfill(x - 9, x + 10, y + 1, y + 2, P_SNOW + 5); vfill(x - 5, x + 6, y + 2, y + 3, P_SNOW + 3);
    for (k = 0; k < 6; k++) {                   /* the lamps run round the rim */
        int a = ((int)(t * 400) + k * 171) & 1023;
        if (sintab[(a + 256) & 1023] > -300) gpx(x + (sintab[a] * 11 >> 10), y, P_BAUBLE + (k % NHUE) * 6 + 5);
    }
    if (fx) {                                   /* the gun: a gold barrel on the side it is flying towards */
        vfill(x + (fx > 0 ? 13 : -18), x + (fx > 0 ? 19 : -12), y - 1, y + 1, P_STAR + 14);
        gpx(x + fx * 19, y - 1, P_STAR + 23); gpx(x + fx * 19, y, P_STAR + 23);
        vfill(x - 1, x + 2, y - 9, y - 6, P_STAR + 14);          /* and the mortar tube on top */
    }
    (void)fy;
}

static void __attribute__((noinline, optimize("Os"))) draw_foe(int kind, int x, int y, float t)
{
    static const unsigned char inv[2][7] = {{0x44, 0x38, 0x7C, 0x54, 0x7C, 0x28, 0x44}, {0x44, 0xBA, 0xFE, 0x54, 0x7C, 0x44, 0x28}};
    int r, k;
    if (kind == 3) {
        for (r = 0; r < 7; r++) for (k = 0; k < 8; k++) if (inv[(int)(t * 2) & 1][r] & (0x80 >> k)) gpx(x - 4 + k, y - 3 + r, r == 3 ? P_BAUBLE + 5 : P_TREE + 26);
    } else if (kind == 4) { vfill(x - 1, x + 2, y - 1, y + 2, P_SNOW + 11); gpx(x, y - 2, P_SNOW + 7); }
    else {
        int R = kind == 1 ? 8 : 4;
        for (r = -R; r <= R; r++) {             /* a lump of ice, lit from the moon's side */
            int w = (int)sqrtf((float)(R * R - r * r)) - ((r * 5 + R) & 3 ? 0 : 1);
            vfill(x - w, x + w + 1, y + r, y + r + 1, P_SNOW + 4 + (r < 0 ? 3 : 0));
            gpx(x - w, y + r, P_SNOW + 10); if (r == -R / 2) vfill(x - w / 2, x, y + r, y + r + 1, P_SNOW + 11);
        }
    }
}

static void __attribute__((noinline, optimize("Os"))) rescue_step(float t, float dt, float off)
{
    int i, j, hx, hy, left = 0;
    if (dt > .08f) dt = .08f;
    needle_top(off, &hx, &hy);
    if (resc_key) {
        resc_key = 0;
        if (resc.game) { if (resc.game < 3) { resc.game = 3; resc.won = 0; resc.end_t = t - 2; } }
        else if (!camera.phase && !camera.plan && !pan_y) {
            resc.game = 1; resc.try_t = 0; resc.need = !resc.out; show_fire = 1; aim_on = 0; opts = 0;
        }
    }
    game_want = resc.game ? (resc.game == 2 && resc.x > TW - 80 ? 55 : 0) : -1;
    if (resc.out && !resc.game && t - resc.out_t > 45) resc.out = 0;            /* nobody came: they find their own way */
    if (resc.game == 1) {
        if (!resc.out) {                        /* send the rocket that starts it all */
            if (santa_at[0] > 90 && santa_at[0] < TW - 30 && t > resc.try_t) {
                aim_x = santa_at[0] - 25; aim_y = santa_at[1]; aim_fire = aim_hold = 1; resc.try_t = t + 1.2f;
            }
        } else if (t - resc.out_t > 2.5f) {     /* and up goes the saucer */
            memset(resc.e, 0, sizeof resc.e); memset(resc.b, 0, sizeof resc.b);
            resc.game = 2; resc.shield = 3; resc.score = resc.wave = 0; resc.vx = 0; resc.vy = -40; resc.fx = resc.face = 1; resc.fy = 0;
            resc.level = 1; resc.start_t = t; resc.lvl_t = -9; resc_tune = 1;
            resc.hurt = t + 2; resc.wave_t = t + 3;
            if (hx > 10 && hx < TW - 10) { resc.x = hx; resc.y = hy; } else { resc.x = TW / 2; resc.y = -8; resc.vy = 40; }
            audio_sfx(SFX_WHOOSH);
        }
    }
    ndl_gone = resc.game >= 2;

    /* ---- those on the roofs ---- */
    if (resc.out) for (j = 0; j < NSURV; j++) {
        int sx = resc_sx(resc.s[j].wx, off), roof = roof_y(resc.s[j].wx), st = resc.s[j].st, x = sx + (int)resc.s[j].dx;
        if (st == 1) {
            resc.s[j].dx *= 1 - dt * 1.1f; resc.s[j].y += 26 * dt;
            if (resc.s[j].y >= roof) { resc.s[j].y = roof; resc.s[j].dx = 0; resc.s[j].st = 2; }
        } else if (st == 2) {
            resc.s[j].y = roof;
            if (resc.game == 2 && fabsf(resc.x - x) < 9 && roof - resc.y > 6 && roof - resc.y < 52) resc.s[j].st = 3;
        } else if (st == 3) {
            if (resc.game != 2 || fabsf(resc.x - x) > 13) { resc.s[j].st = 1; continue; }      /* let go of: down again */
            for (i = (int)resc.y + 4; i < resc.s[j].y - 8; i++) { int k; for (k = -4; k <= 4; k++) if ((k + i + (int)(t * 30)) & 1) gpx((int)resc.x + k, i, P_STAR + 8 + (abs(k) < 2) * 10); }
            resc.s[j].y -= 34 * dt; resc.s[j].wx = resc_wx((int)resc.x, off); resc.s[j].dx = 0;
            if (resc.s[j].y < resc.y + 10) { resc.s[j].st = 4; resc.saved++; resc.score += 50; audio_sfx(SFX_COIN); }
        }
        if (st < 4) { left++; if (x > -8 && x < TW + 8) draw_survivor(x, (int)resc.s[j].y, j ? j : resc.level > 1 ? 5 : 0, st == 1, t); }
    }
    if (resc.game < 2) return;

    if (resc.game == 2) {
        int ax = key_state[SC_RIGHT] - key_state[SC_LEFT], ay = key_state[SC_DOWN] - key_state[SC_UP];
        float drag = 1 - dt * 1.6f;
        if (ax) resc.fx = resc.face = ax;       /* the gun points the way it last flew, left or right */
        resc.vx = (resc.vx + ax * 300 * dt) * drag; resc.vy = (resc.vy + ay * 300 * dt) * drag;
        resc.x += resc.vx * dt; resc.y += resc.vy * dt;
        if (resc.x < 14) { resc.x = 14; resc.vx = 0; }
        if (resc.x > TW - 14) { resc.x = TW - 14; resc.vx = 0; }
        if (resc.y < 12 && resc.vy < 0) { resc.y = 12; resc.vy = 0; }
        i = roof_y(resc_wx((int)resc.x, off)) - 9; if (i > CITY_Y - 12) i = CITY_Y - 12;
        if (resc.y > i) { resc.y = i; if (resc.vy > 0) resc.vy = 0; }           /* it will not go into a roof */
        if (key_state[SC_SPACE] && t > resc.shot_t) for (i = 0; i < 4; i++) if (resc.b[i].life <= 0) {
            resc.b[i].x = resc.x + resc.face * 19; resc.b[i].y = resc.y; resc.b[i].vx = resc.face * 230 + resc.vx * .5f; resc.b[i].vy = 0;
            resc.b[i].life = .9f; resc.b[i].m = 0; resc.shot_t = t + .22f; audio_sfx(SFX_SHOOT); break;
        }
        if ((key_state[SC_Z] || key_state[SC_CTRL] || (mouse.buttons & 2)) && t > resc.mort_t) for (i = 0; i < 4; i++) if (resc.b[i].life <= 0) {
            resc.b[i].x = resc.x; resc.b[i].y = resc.y - 9; resc.b[i].vx = resc.face * 40 + resc.vx * .6f; resc.b[i].vy = -185;
            resc.b[i].life = 3; resc.b[i].m = 1; resc.mort_t = t + .7f; audio_sfx(SFX_WHOOSH); break;
        }
        if (!left && resc.level < NLEVEL) {     /* all aboard: on to the next lot, farther along the shore */
            resc.level++; resc.lvl_t = t; resc.wave = 0; resc.out = 0; resc.score += 100;
            if (resc.shield < 3) resc.shield++;
            for (i = 0; i < NFOE; i++) if (resc.e[i].kind == 4) resc.e[i].kind = 0;
            rescue_drop(TW - 130, -14, t, off); resc.wave_t = t + 3; audio_sfx(SFX_POWER);
        }
        else if (!left) { resc.game = 3; resc.won = 1; resc.end_t = t; fireworks_add(8); audio_sfx(SFX_POWER); }
        else if (resc.shield <= 0) { resc.game = 3; resc.won = 0; resc.end_t = t; audio_sfx(SFX_DIE); }
        if (resc.wave_t && t > resc.wave_t) { resc.wave_t = 0; resc_wave(); }
    } else {                                    /* home again, or away over the top if the Needle is out of sight */
        float q = 1 - expf(-dt * 2.5f);
        if (hx < 10 || hx > TW - 10) { hx = (int)resc.x; hy = -30; }
        resc.x += (hx - resc.x) * q; resc.y += (hy - resc.y) * q;
        if (t - resc.end_t > (resc.won ? 8 : 4.5f)) { resc.game = 0; resc.out = 0; ndl_gone = 0; game_want = -1; return; }
    }

    /* ---- what is in the sky with it ---- */
    {
        int edge = 0, foes = 0;
        for (i = 0; i < NFOE; i++) if (resc.e[i].kind == 3) { if ((resc.inv_dir > 0 && resc.e[i].x > TW - 16) || (resc.inv_dir < 0 && resc.e[i].x < 16)) edge = 1; }
        if (edge) resc.inv_dir = -resc.inv_dir;
        for (i = 0; i < NFOE; i++) if (resc.e[i].kind) {
            int kind = resc.e[i].kind, R = kind == 1 ? 8 : kind == 4 ? 2 : 5;
            float *x = &resc.e[i].x, *y = &resc.e[i].y;
            if (kind == 3) {
                *x += resc.inv_dir * (18 + 6 * resc.level) * dt;
                if (edge) { *y += 7; if (*y > 120) *y = 22; }
                if (resc.game == 2 && t > resc.bomb_t && light_rand() % 5 == 0) { foe_add(4, *x, *y + 5, 0, 48); resc.bomb_t = t + 2.1f - .35f * resc.level; }
            } else {
                *x += resc.e[i].vx * dt; *y += resc.e[i].vy * dt;
                if (kind == 4) { if (*y > CITY_Y - 60) { resc.e[i].kind = 0; continue; } }
                else {
                    if (*x < -12) *x += TW + 24;
                    if (*x > TW + 12) *x -= TW + 24;
                    if ((*y < 14 && resc.e[i].vy < 0) || (*y > 140 && resc.e[i].vy > 0)) resc.e[i].vy = -resc.e[i].vy;
                }
            }
            if (kind != 4) foes++;
            for (j = 0; j < 4; j++) if (resc.b[j].life > 0 && fabsf(resc.b[j].x - *x) < R + 2 && fabsf(resc.b[j].y - *y) < R + 2) {
                if (resc.b[j].m) { resc.b[j].vy = 999; break; }      /* a shell: it goes off below, and takes its neighbours too */
                resc.b[j].life = 0; resc.e[i].kind = 0; resc.score += kind == 3 ? 20 : 10; audio_sfx(SFX_BOOM);
                if (kind == 1) { foe_add(2, *x, *y, resc.e[i].vx + 18, -20); foe_add(2, *x, *y, resc.e[i].vx - 18, 20); }
                break;
            }
            if (!resc.e[i].kind) continue;
            if (resc.game == 2 && t > resc.hurt && fabsf(resc.x - *x) < R + 10 && fabsf(resc.y - *y) < R + 4) {
                resc.e[i].kind = 0; resc.shield--; resc.hurt = t + 2; resc.vx = -resc.vx; resc.vy = 60; audio_sfx(SFX_BUMP); continue;
            }
            draw_foe(kind, (int)*x, (int)*y, t);
        }
        if (!foes && !resc.wave_t && resc.game == 2) resc.wave_t = t + 4;
    }
    for (i = 0; i < 4; i++) if (resc.b[i].life > 0) {
        int x, y;
        if (resc.b[i].m) {
            if (resc.b[i].vy > 20) {            /* over the top, or it has met something: a ring of sparks, and all within it */
                int was = burst_new; float bx = burst_x, by = burst_y;
                firework_burst(resc.b[i].x, resc.b[i].y, 4); burst_new = was; burst_x = bx; burst_y = by;
                for (j = 0; j < NFOE; j++) if (resc.e[j].kind && fabsf(resc.e[j].x - resc.b[i].x) < 24 && fabsf(resc.e[j].y - resc.b[i].y) < 20) { resc.score += resc.e[j].kind == 3 ? 20 : 10; resc.e[j].kind = 0; }
                resc.b[i].life = 0; audio_sfx(SFX_BOOM); continue;
            }
            resc.b[i].vy += 230 * dt;
        }
        resc.b[i].life -= dt; resc.b[i].x += resc.b[i].vx * dt; resc.b[i].y += resc.b[i].vy * dt;
        x = (int)resc.b[i].x; y = (int)resc.b[i].y;
        if (resc.b[i].m) vfill(x - 1, x + 1, y - 1, y + 1, P_STAR + 23);
        gpx(x, y, P_STAR + 23); gpx(x - (resc.b[i].vx > 0) + (resc.b[i].vx < 0), y - (resc.b[i].vy > 0) + (resc.b[i].vy < 0), P_STAR + 12);
    }
    if (t > resc.hurt || ((int)(t * 12) & 1)) draw_saucer((int)resc.x, (int)resc.y, t, resc.game == 2 ? resc.fx : 0, resc.game == 2 ? resc.fy : 0);
}

static void __attribute__((noinline, optimize("Os"))) rescue_text(float t)
{
    char line[52];
    if (resc.game == 1) small_text(12, TH - 18, "TO THE RESCUE!", P_SNOW + 11);
    else if (resc.game == 2) {
        static const char *const how[3] = {"ARROWS FLY - HOVER OVER A ROOF TO BEAM UP", "SPACE: FIRE THE WAY YOU ARE FLYING", "Z OR RIGHT CLICK: MORTAR UP AT THE INVADERS"};
        int k;
        sprintf(line, "LEVEL %d  SAVED %d/%d  SHIELD %d  SCORE %d  [R] QUIT", resc.level, resc.saved, NSURV, resc.shield, resc.score);
        small_text(12, TH - 18, line, P_SNOW + 11);
        if (t - resc.start_t < 10) for (k = 0; k < 3; k++) small_text(TW / 2 - (int)strlen(how[k]) * 4, 84 + k * 13, how[k], P_SNOW + 11);
        else if (t - resc.lvl_t < 3.5f && ((int)(t * 6) & 1)) {
            sprintf(line, "ALL SAVED!  LEVEL %d: MORE ELVES AHEAD", resc.level);
            small_text(TW / 2 - (int)strlen(line) * 4, 100, line, P_SNTA + 6);
        }
    } else if (resc.game == 3 && t - resc.end_t > 0) {
        sprintf(line, resc.won ? "SANTA AND ALL THE ELVES ARE SAVED!  SCORE %d" : "OH NO!  [R] TO TRY AGAIN", resc.score);
        if (!resc.won || ((int)(t * 6) & 1)) small_text(TW / 2 - (int)strlen(line) * 4, 120, line, resc.won ? P_STAR + 20 : P_SNTA + 6);
    } else if (resc.out && !resc.game) small_text(TW / 2 - 76, TH - 18, "[R] TO THE RESCUE", P_SNOW + 11);
}
