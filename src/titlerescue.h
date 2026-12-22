/* [R] on the intro: the rescue.  A rocket knocks Santa out of the sky; he and four elves come down
 * under parachutes and stand on the rooftops.  The Needle's saucer lifts off and is flown with the
 * arrow keys or W A S D (it drifts, as in Asteroids).  Space sends a beam the whole way across the
 * screen the way it last headed; a click sends one to just that spot, as in Missile Command, and the
 * mortar (Z, Ctrl: lobbed up; right click: to the spot) bursts wide.  Ice rocks cross the
 * sky and break in two, a rank of invaders marches down dropping snowballs, and the town scrolls on
 * when the saucer nears the right edge, as in Chopper Command.  Hover over somebody to beam them up.
 * Everything is drawn here from the title's own colours: no pictures, no samples. */
#define NSURV 5
#define NFOE 24
#define NLEVEL 4
static struct {
    int game;                   /* 0 no, 1 waiting for Santa to be shot down, 2 flying, 3 going home */
    int out, saved, shield, score, won, wave, need, level, face;
    float out_t, x, y, vx, vy, hurt, shot_t, end_t, try_t, wave_t, inv_dir, bomb_t, lvl_t, mort_t, start_t, kick_t, kick;
    int fx, fy;                 /* the way Space fires: the last way it flew, diagonals too */
    struct { int st, wx; float dx, y; } s[NSURV];       /* 1 falling, 2 on a roof, 3 in the beam, 4 aboard */
    struct { int kind; float x, y, vx, vy; } e[NFOE];   /* 1 rock, 2 half a rock, 3 invader, 4 snowball */
    struct { float x, y, vx, vy, life, tx, ty, sx, sy; int m; } b[4];   /* mortar shells: m 1 lobbed, 2 sent to (tx,ty), 3 going off */
    struct { float x0, y0, x1, y1, life; } z[4];        /* beams, for the few frames they show */
    struct { float x, y, vx, vy, life; } sp[48];        /* sparks */
    struct { float x, y, life, r; } fl[6];              /* flashes: at the muzzle, on a hit, a shell's burst */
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

static void __attribute__((noinline, optimize("Os"))) draw_saucer(int x, int y)
{
    int r, c;
    if (ndl_cut) {                              /* the Needle's own top, the very rows that are missing from it */
        for (r = 0; r < ndl_cut; r++) for (c = 0; c < NDW; c++) {
            unsigned char v = ndl[r * NDW + c];
            if (v) gpx(x - ndl_px + c, y - ndl_cut / 2 + r, v);
        }
    } else vfill(x - 12, x + 13, y - 2, y + 2, P_SNOW + 9);
}

/* ---- the guns: beams, flashes, sparks and a kick of the picture ---- */
static void resc_flash(float x, float y, float r) { int i; for (i = 0; i < 6; i++) if (resc.fl[i].life <= 0) { resc.fl[i].x = x; resc.fl[i].y = y; resc.fl[i].r = r; resc.fl[i].life = r > 12 ? .3f : .16f; return; } }
static void __attribute__((noinline, optimize("Os"))) resc_sparks(float x, float y, int n, float v)
{
    int i;
    for (i = 0; i < 48 && n; i++) if (resc.sp[i].life <= 0) {
        float a = (light_rand() % 628) * .01f, s = v * (.3f + (light_rand() % 70) * .01f);
        resc.sp[i].x = x; resc.sp[i].y = y; resc.sp[i].vx = cosf(a) * s; resc.sp[i].vy = sinf(a) * s - v * .2f;
        resc.sp[i].life = .25f + (light_rand() % 40) * .01f; n--;
    }
}
static void resc_shake(float t, float amt, float len) { if (amt >= resc.kick || t > resc.kick_t) { resc.kick = amt; resc.kick_t = t + len; } }
/* something is hit: by a beam, or inside a shell's burst */
static void __attribute__((noinline, optimize("Os"))) foe_hit(int i)
{
    int kind = resc.e[i].kind;
    float x = resc.e[i].x, y = resc.e[i].y;
    resc.e[i].kind = 0; resc.score += kind == 3 ? 20 : 10;
    resc_flash(x, y, kind == 1 ? 11 : 9); resc_sparks(x, y, kind == 4 ? 5 : 12, kind == 3 ? 110 : 80);
    if (kind == 1) { foe_add(2, x, y, resc.e[i].vx + 18, -20); foe_add(2, x, y, resc.e[i].vx - 18, 20); }
}
/* A beam from the saucer: to (tx,ty) exactly, or on in that direction to the edge of the screen.
   Whatever it crosses goes, so it can never miss what the sight is on. */
static void __attribute__((noinline, optimize("Os"))) resc_beam(float t, float tx, float ty, int to_edge)
{
    float dx = tx - resc.x, dy = ty - resc.y, l = sqrtf(dx * dx + dy * dy), x0, y0, len, k;
    int i, n = 0, hit[NFOE];
    if (l < 1) { dx = (float)resc.face; dy = 0; l = 1; }
    dx /= l; dy /= l;
    x0 = resc.x + dx * 13; y0 = resc.y + dy * 5;             /* from the rim of the saucer */
    if (to_edge) {
        len = 9999;
        if (dx > .01f) { k = (TW + 4 - x0) / dx; if (k < len) len = k; }
        if (dx < -.01f) { k = (-4 - x0) / dx; if (k < len) len = k; }
        if (dy > .01f) { k = (TH + 4 - y0) / dy; if (k < len) len = k; }
        if (dy < -.01f) { k = (-4 - y0) / dy; if (k < len) len = k; }
    } else { len = (tx - x0) * dx + (ty - y0) * dy; if (len < 0) { x0 = tx; y0 = ty; len = 0; } }
    for (i = 0; i < 4; i++) if (resc.z[i].life <= 0 || i == 3) break;
    resc.z[i].x0 = x0; resc.z[i].y0 = y0; resc.z[i].x1 = x0 + dx * len; resc.z[i].y1 = y0 + dy * len; resc.z[i].life = .14f;
    for (i = 0; i < NFOE; i++) if (resc.e[i].kind) {
        int R = resc.e[i].kind == 1 ? 8 : resc.e[i].kind == 4 ? 2 : 5;
        float px = resc.e[i].x - x0, py = resc.e[i].y - y0, a = px * dx + py * dy;
        if (a > len + R + 2 || a < -R - 2) continue;
        if (fabsf(px * dy - py * dx) < R + 2) hit[n++] = i;
    }
    for (i = 0; i < n; i++) foe_hit(hit[i]);                  /* afterwards, so a rock's two halves are not hit too */
    resc_flash(x0, y0, 4); resc_sparks(x0 + dx * 4, y0 + dy * 4, 3, 50);
    if (!to_edge) { resc_flash(x0 + dx * len, y0 + dy * len, 5); resc_sparks(x0 + dx * len, y0 + dy * len, 4, 60); }
    resc_shake(t, n ? 2 : 1, n ? .12f : .06f);
    audio_sfx(SFX_SHOOT); if (n) audio_sfx(SFX_BOOM);
}
static void __attribute__((noinline, optimize("Os"))) resc_line(float x0, float y0, float x1, float y1, int c, int w, int dash)
{
    float dx = x1 - x0, dy = y1 - y0, m = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy), s;
    int i, k, flat = fabsf(dx) >= fabsf(dy);
    if (m < 1) m = 1;
    for (i = 0; i <= (int)m; i++) {
        int x, y;
        if (dash && ((i + dash) & 3)) continue;
        s = i / m; x = (int)(x0 + dx * s); y = (int)(y0 + dy * s);
        for (k = -w; k <= w; k++) gpx(x + (flat ? 0 : k), y + (flat ? k : 0), c);
    }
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
    game_want = resc.game ? (resc.game == 2 && resc.x > TW - 80 ? 55 : resc.game == 2 && resc.x < 80 && fly_z > 0 ? -55 : 0) : NO_GAME;     /* either side scrolls */
    if (resc.out && !resc.game && t - resc.out_t > 45) resc.out = 0;            /* nobody came: they find their own way */
    if (resc.game == 1) {
        if (!resc.out) {                        /* send the rocket that starts it all */
            if (santa_at[0] > 90 && santa_at[0] < TW - 30 && t > resc.try_t) {
                aim_x = santa_at[0] - 25; aim_y = santa_at[1]; aim_fire = aim_hold = 1; resc.try_t = t + 1.2f;
            }
        } else if (t - resc.out_t > 2.5f) {     /* and up goes the saucer */
            memset(resc.e, 0, sizeof resc.e); memset(resc.b, 0, sizeof resc.b);
            resc.game = 2; resc.shield = 3; resc.score = resc.wave = 0; resc.vx = 0; resc.vy = -40; resc.fx = resc.face = 1; resc.fy = 0;
            memset(resc.z, 0, sizeof resc.z); memset(resc.sp, 0, sizeof resc.sp); memset(resc.fl, 0, sizeof resc.fl);
            resc.level = 1; resc.start_t = t; resc.lvl_t = -9; resc_tune = 1;
            resc.hurt = t + 2; resc.wave_t = t + 3;
            if (hx > 10 && hx < TW - 10) { resc.x = hx; resc.y = hy; } else { resc.x = TW / 2; resc.y = -8; resc.vy = 40; }
            audio_sfx(SFX_WHOOSH);
        }
    }
    ndl_gone = resc.game >= 2; resc_sight = resc.game == 2;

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
        int ax = (key_state[SC_RIGHT] || key_state[SC_D]) - (key_state[SC_LEFT] || key_state[SC_A]);
        int ay = (key_state[SC_DOWN] || key_state[SC_S]) - (key_state[SC_UP] || key_state[SC_W]);
        float drag = 1 - dt * 1.6f;
        if (ax) resc.face = ax;
        if (ax || ay) { resc.fx = ax; resc.fy = ay; }     /* Space fires the way it last flew */
        resc.vx = (resc.vx + ax * 300 * dt) * drag; resc.vy = (resc.vy + ay * 300 * dt) * drag;
        resc.x += resc.vx * dt; resc.y += resc.vy * dt;
        if (resc.x < 14) { resc.x = 14; resc.vx = 0; }
        if (resc.x > TW - 14) { resc.x = TW - 14; resc.vx = 0; }
        if (resc.y < 12 && resc.vy < 0) { resc.y = 12; resc.vy = 0; }
        i = roof_y(resc_wx((int)resc.x, off)) - 9; if (i > CITY_Y - 12) i = CITY_Y - 12;
        if (resc.y > i) { resc.y = i; if (resc.vy > 0) resc.vy = 0; }           /* it will not go into a roof */
        if ((mouse.pressed & 1) || ((mouse.buttons & 1) && t > resc.shot_t + .12f)) {     /* a click: a beam to just that spot */
            resc_beam(t, (float)(mouse.x / 2), (float)(mouse.y / 2), 0); resc.shot_t = t + .1f;
        } else if (key_state[SC_SPACE] && t > resc.shot_t) {
            resc_beam(t, resc.x + resc.fx * 100, resc.y + resc.fy * 100, 1); resc.shot_t = t + .2f;
        }
        if (((mouse.pressed & 2) || key_state[SC_Z] || key_state[SC_CTRL]) && t > resc.mort_t) for (i = 0; i < 4; i++) if (resc.b[i].life <= 0) {
            resc.b[i].x = resc.b[i].sx = resc.x; resc.b[i].y = resc.b[i].sy = resc.y - 9; resc.b[i].life = 3;
            if (mouse.pressed & 2) {            /* right click: straight to the spot, and it goes off there */
                float dx, dy, l;
                resc.b[i].tx = (float)(mouse.x / 2); resc.b[i].ty = (float)(mouse.y / 2);
                dx = resc.b[i].tx - resc.x; dy = resc.b[i].ty - resc.b[i].y; l = sqrtf(dx * dx + dy * dy) + .1f;
                resc.b[i].vx = dx / l * 330; resc.b[i].vy = dy / l * 330; resc.b[i].m = 2;
            } else { resc.b[i].vx = resc.face * 40 + resc.vx * .6f; resc.b[i].vy = -185; resc.b[i].m = 1; }
            resc.mort_t = t + .4f; resc_flash(resc.x, resc.y - 9, 5); audio_sfx(SFX_WHOOSH); break;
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
        if (t - resc.end_t > (resc.won ? 8 : 4.5f)) { resc.game = 0; resc.out = 0; ndl_gone = 0; game_want = NO_GAME; return; }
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
            for (j = 0; j < 4; j++) if (resc.b[j].life > 0 && fabsf(resc.b[j].x - *x) < R + 2 && fabsf(resc.b[j].y - *y) < R + 2) resc.b[j].m = 3;      /* a shell that meets one goes off, and takes its neighbours too */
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
        float bx = resc.b[i].x, by = resc.b[i].y;
        if (resc.b[i].m == 2 && (bx - resc.b[i].tx) * resc.b[i].vx + (by - resc.b[i].ty) * resc.b[i].vy >= 0) { resc.b[i].x = bx = resc.b[i].tx; resc.b[i].y = by = resc.b[i].ty; resc.b[i].m = 3; }
        if (resc.b[i].m == 3 || (resc.b[i].m == 1 && resc.b[i].vy > 20)) {      /* there, over the top, or it met one: a burst, and all within it */
            int was = burst_new, n = 0, hit[NFOE]; float ox = burst_x, oy = burst_y;
            firework_burst(bx, by, 4); firework_burst(bx, by, 1); burst_new = was; burst_x = ox; burst_y = oy;
            for (j = 0; j < NFOE; j++) if (resc.e[j].kind && fabsf(resc.e[j].x - bx) < 36 && fabsf(resc.e[j].y - by) < 30) hit[n++] = j;
            for (j = 0; j < n; j++) foe_hit(hit[j]);
            resc_flash(bx, by, 30); resc_sparks(bx, by, 20, 150); resc_shake(t, 3, .3f);
            resc.b[i].life = 0; audio_sfx(SFX_BOOM); audio_sfx_at(SFX_CRACKLE, audio_rate() / 5); continue;
        }
        if (resc.b[i].m == 1) resc.b[i].vy += 230 * dt;
        resc.b[i].life -= dt; resc.b[i].x += resc.b[i].vx * dt; resc.b[i].y += resc.b[i].vy * dt;
        x = (int)resc.b[i].x; y = (int)resc.b[i].y;
        if (resc.b[i].m == 2) {                 /* its trail, as in Missile Command, and a mark where it is going */
            resc_line(resc.b[i].sx, resc.b[i].sy, (float)x, (float)y, P_STAR + 7, 0, 1);
            gpx((int)resc.b[i].tx - 2, (int)resc.b[i].ty - 2, P_SNTA + 6); gpx((int)resc.b[i].tx + 2, (int)resc.b[i].ty + 2, P_SNTA + 6);
            gpx((int)resc.b[i].tx + 2, (int)resc.b[i].ty - 2, P_SNTA + 6); gpx((int)resc.b[i].tx - 2, (int)resc.b[i].ty + 2, P_SNTA + 6);
        }
        vfill(x - 1, x + 2, y - 1, y + 2, P_STAR + 23);
        gpx(x - (resc.b[i].vx > 0) * 2 + (resc.b[i].vx < 0) * 2, y - (resc.b[i].vy > 0) * 2 + (resc.b[i].vy < 0) * 2, P_STAR + 12);
    }
    for (i = 0; i < 4; i++) if (resc.z[i].life > 0) {          /* the beams: a white core in gold, thinning as it goes */
        float f = resc.z[i].life / .14f;
        if (f > .55f) resc_line(resc.z[i].x0, resc.z[i].y0, resc.z[i].x1, resc.z[i].y1, P_STAR + 10, 2, (int)(t * 40) | 1);
        resc_line(resc.z[i].x0, resc.z[i].y0, resc.z[i].x1, resc.z[i].y1, P_STAR + (f > .3f ? 16 : 8), f > .3f, 0);
        if (f > .3f) resc_line(resc.z[i].x0, resc.z[i].y0, resc.z[i].x1, resc.z[i].y1, P_STAR + 23, 0, 0);
        resc.z[i].life -= dt;
    }
    for (i = 0; i < 6; i++) if (resc.fl[i].life > 0) {         /* flashes: a white ball that opens into a ring */
        float f = resc.fl[i].life / (resc.fl[i].r > 12 ? .3f : .16f), r = resc.fl[i].r * (1.5f - f * .8f);
        int x = (int)resc.fl[i].x, y = (int)resc.fl[i].y, a;
        if (f > .5f) for (a = -(int)(r * .8f); a <= (int)(r * .8f); a++) { int w = (int)sqrtf(r * r * .64f - a * a); vfill(x - w, x + w + 1, y + a, y + a + 1, P_STAR + 23); }
        for (a = 0; a < 24; a++) gpx(x + (int)(cosf(a * .2618f) * r), y + (int)(sinf(a * .2618f) * r), f > .5f ? P_STAR + 20 : P_STAR + 9);
        resc.fl[i].life -= dt;
    }
    for (i = 0; i < 48; i++) if (resc.sp[i].life > 0) {
        float f = resc.sp[i].life;
        resc.sp[i].x += resc.sp[i].vx * dt; resc.sp[i].y += resc.sp[i].vy * dt; resc.sp[i].vy += 140 * dt; resc.sp[i].life -= dt;
        gpx((int)resc.sp[i].x, (int)resc.sp[i].y, P_STAR + (f > .4f ? 23 : f > .2f ? 17 : 9));
        if (f > .3f) gpx((int)(resc.sp[i].x - resc.sp[i].vx * .02f), (int)(resc.sp[i].y - resc.sp[i].vy * .02f), P_STAR + 12);
    }
    if (t > resc.hurt || ((int)(t * 12) & 1)) draw_saucer((int)resc.x, (int)resc.y);
    if (t < resc.kick_t) {                      /* the kick: the picture so far jumps a pixel or three, the words and sight stay put */
        int a = (int)(resc.kick * (resc.kick_t - t) * 12 + .99f), d;
        if (a > (int)resc.kick) a = (int)resc.kick;
        d = ((int)(t * 50) & 1 ? a : -a) * TW + ((int)(t * 37) & 1 ? a / 2 : 0);
        if (d > 0) memmove(fb + d, fb, TW * TH - d); else if (d < 0) memmove(fb, fb - d, TW * TH + d);
    }
}

static void __attribute__((noinline, optimize("Os"))) rescue_text(float t)
{
    char line[52];
    if (resc.game == 1) small_text(12, TH - 18, "TO THE RESCUE!", P_SNOW + 11);
    else if (resc.game == 2) {
        static const char *const how[4] = {"ARROWS OR WASD FLY - HOVER OVER ROOFS TO BEAM UP", "CLICK: A BEAM TO JUST THAT SPOT", "SPACE: A BEAM THE WAY YOU ARE FLYING",
                                           "RIGHT CLICK: MORTAR THERE   Z: MORTAR UP"};
        int k;
        sprintf(line, "LEVEL %d  SAVED %d/%d  SHIELD %d  SCORE %d  [R] QUIT", resc.level, resc.saved, NSURV, resc.shield, resc.score);
        small_text(12, TH - 18, line, P_SNOW + 11);
        if (t - resc.start_t < 10) for (k = 0; k < 4; k++) small_text(TW / 2 - (int)strlen(how[k]) * 4, 84 + k * 13, how[k], P_SNOW + 11);
        else if (t - resc.lvl_t < 3.5f && ((int)(t * 6) & 1)) {
            sprintf(line, "ALL SAVED!  LEVEL %d: MORE ELVES AHEAD", resc.level);
            small_text(TW / 2 - (int)strlen(line) * 4, 100, line, P_SNTA + 6);
        }
    } else if (resc.game == 3 && t - resc.end_t > 0) {
        sprintf(line, resc.won ? "SANTA AND ALL THE ELVES ARE SAVED!  SCORE %d" : "OH NO!  [R] TO TRY AGAIN", resc.score);
        if (!resc.won || ((int)(t * 6) & 1)) small_text(TW / 2 - (int)strlen(line) * 4, 120, line, resc.won ? P_STAR + 20 : P_SNTA + 6);
    } else if (resc.out && !resc.game) small_text(TW / 2 - 76, TH - 18, "[R] TO THE RESCUE", P_SNOW + 11);
}
