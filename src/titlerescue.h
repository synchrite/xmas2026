/* [R] on the intro: the rescue.  Nobody shoots the sleigh (owner, 21 Dec): with the team still flying,
 * five elves bail out of it as it crosses the town; with the sleigh down (the last reindeer scared off),
 * the elves who jumped from it come down with its pieces.  Either way they parachute onto the rooftops.
 * The Needle's saucer lifts off and is flown with the arrow keys or W A S D (it drifts, as in Asteroids);
 * E takes it behind the front towers or brings it out in front of them, down to the shore and the bay.
 * With the sleigh down, the elves and the pieces are carried to the flashing pier, where the elves
 * build it again; the last lot done, it rises with Santa and the team comes home to pull it.  Space sends a beam the whole way across the
 * screen the way it last headed; a click sends one to just that spot, as in Missile Command, and the
 * mortar (Z, Ctrl: lobbed up; right click: to the spot) bursts wide.  Ice rocks cross the
 * sky and break in two, a rank of invaders marches down dropping snowballs, and the town scrolls on
 * when the saucer nears the right edge, as in Chopper Command.  Hover over somebody to beam them up.
 * Everything is drawn here from the title's own colours: no pictures, no samples. */
#define NSURV 5
#define NFOE 24
#define NLEVEL 4
static struct {
    int game;                   /* 0 no, 1 waiting for the elves to jump, 2 flying, 3 going home */
    int out, saved, shield, score, won, wave, need, level, face;
    int sleigh, layer, crew, built;     /* sleigh: it is down, to be built again at the pier; layer 0 behind the towers, 1 in front; crew/built: at the pier */
    const char *said; float said_t;
    float out_t, x, y, vx, vy, hurt, shot_t, end_t, try_t, wave_t, inv_dir, bomb_t, lvl_t, mort_t, start_t, kick_t, kick;
    int fx, fy;                 /* the way Space fires: the last way it flew, diagonals too */
    struct { int st, wx, pc; float dx, y; } s[NSURV];   /* 1 falling, 2 on a roof, 3 in the beam, 4 aboard, 5 at the pier; pc: a piece of the sleigh, or -1 an elf */
    struct { int kind; float x, y, vx, vy; } e[NFOE];   /* 1 rock, 2 half a rock, 3 invader, 4 snowball */
    struct { float x, y, vx, vy, life, tx, ty, sx, sy; int m; } b[4];   /* mortar shells: m 1 lobbed, 2 sent to (tx,ty), 3 going off */
    struct { float x0, y0, x1, y1, life; } z[4];        /* beams, for the few frames they show */
    struct { float x, y, vx, vy, life; } sp[48];        /* sparks */
    struct { float x, y, life, r; } fl[6];              /* flashes: at the muzzle, on a hit, a shell's burst */
} resc;
static int ic_hover;            /* titleicons.h: the icon under the mouse, whose click is its key and not a shot */
static int resc_key, resc_layer_key, resc_tune;        /* resc_tune: 1 asks the title for the game's music, 2 it is on */
static double santa_ph;         /* puts Santa's crossing where the rescue needs it */
/* the team and its sleigh live in titlekatmai.h, which comes later: title.c answers these */
static int team_down(void);                     /* 0 flying, 1 coming down, 2 down in pieces */
static void team_keep(void);                    /* the wreck waits for the rescue */
static void team_mend(float t);                 /* rebuilt: the team comes home to pull it */
static void draw_item(int k, int x, int y, float t);
static void draw_deer(int x, int y, int how, float t);
static int resc_dock(float off) { int px = 96 - (int)off % LOOPW; return (px < -80 ? px + LOOPW : px) + 37; }   /* the first pier, as Katmai's */

static void gpx(int x, int y, int c) { if ((unsigned)x < TW && (unsigned)y < TH) fb[y * TW + x] = (unsigned char)c; }

/* where this column of the waterfront is on the screen, and the other way */
static int resc_sx(int wx, float off)
{
    int x = ((wx - (int)(off - camera.lost)) % LOOPW + LOOPW) % LOOPW, k;
    if (camera.cut >= 0) for (k = ((int)(off - camera.lost) - (int)(GAP_W + camera.back)) / LOOPW - 2; ; k++)      /* with the empty lot in it */
        if ((x = front_x(wx + k * LOOPW, off)) >= -60) return x;
    return x > LOOPW - 60 ? x - LOOPW : x;
}
static int resc_wx(int sx, float off) { return ((int)front_world((float)(sx + (int)(off - camera.lost))) % LOOPW + LOOPW) % LOOPW; }

/* Which way to fly for something at x (as resc_sx gives it): 0 it is on the screen, else -1 or 1, the nearer way there is */
static int edge_dir(int x, float off)
{
    if (x >= 4 && x < TW - 4) return 0;
    if (x < 4 || x > LOOPW - 60 - 60) { int far = x < 4 ? 24 - x : LOOPW + 24 - x; if (far < off - camera.lost) return -1; }
    return 1;
}
static void __attribute__((noinline, optimize("Os"))) edge_sign(int dir, int row, const char *w, float t)
{   /* a gold arrow at that edge of the picture, and what lies that way */
    int i, y = 124 + row * 11, x = dir < 0 ? 3 + ((int)(t * 4) & 1) : TW - 4 - ((int)(t * 4) & 1);
    for (i = 0; i < 4; i++) vfill(x - dir * i, x - dir * i + 1, y + 3 - i, y + 4 + i, P_STAR + 20);
    small_text(dir < 0 ? 10 : TW - 10 - (int)strlen(w) * 8, y, w, P_STAR + 20);
}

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

/* out they come, from the sleigh at this spot or from the sky */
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
        resc.s[j].st = 1; resc.s[j].wx = c % LOOPW; resc.s[j].pc = resc.sleigh && j == NSURV - 1 ? (resc.level - 1) % 4 : -1;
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

static void draw_chute(int x, int y);
static void __attribute__((noinline, optimize("Os"))) draw_survivor(int x, int y, int j, int chute, float t)
{
    int coat = j ? P_TREE + 22 : P_SNTA, hat = P_SNTA;
    int wave = chute ? 0 : (int)(t * 4 + j) & 1;
    if (chute) draw_chute(x, y);
    gpx(x, y - 8, hat); vfill(x - 1, x + 2, y - 7, y - 6, P_SNOW + 11);
    vfill(x - 1, x + 2, y - 6, y - 4, P_SNTA + 3);
    vfill(x - 1, x + 2, y - 4, y - 1, coat);
    if (!j) vfill(x - 1, x + 2, y - 3, y - 2, P_SNOW + 11);
    gpx(x - 2, y - 4 - (chute || wave), coat); gpx(x + 2, y - 4 - (chute || !wave), coat);
    gpx(x - 1, y - 1, P_CITY); gpx(x + 1, y - 1, P_CITY);
}
static void __attribute__((noinline, optimize("Os"))) draw_chute(int x, int y)
{
    int k;
    {
        for (k = -6; k <= 6; k++) { int h = (36 - k * k) / 9; vfill(x + k, x + k + 1, y - 16 - h, y - 15, (k + 6) / 3 & 1 ? P_SNTA : P_SNOW + 11); }
        for (k = 0; k < 8; k++) { gpx(x - 6 + k * 6 / 8, y - 15 + k, P_SNOW + 5); gpx(x + 6 - k * 6 / 8, y - 15 + k, P_SNOW + 5); }
    }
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

/* The computer flying the saucer (the screen saver's turn, and the test): to the nearest one on a roof,
   with the sleigh's things to the pier, out in front for that, behind the towers now and then; it shoots
   whatever comes near.  It only says which way to push, as the keys do. */
static int resc_auto;
static void __attribute__((noinline, optimize("Os"))) resc_autopilot(float t, float off, int *ax, int *ay)
{
    static float flip_t, fire_t;
    int j, n4 = 0, nroof = 0, best = -1;
    float tx = resc.x, ty = 70, bd = 1e9f, wx, wy;
    for (j = 0; j < NSURV; j++) {
        int st = resc.s[j].st, x = resc_sx(resc.s[j].wx, off) + (int)resc.s[j].dx;
        n4 += st == 4; nroof += st >= 1 && st <= 3;
        if ((st == 2 || st == 3) && fabsf(x - resc.x) < bd) { bd = fabsf(x - resc.x); best = j; tx = (float)x; ty = resc.s[j].y - 26; }
    }
    if (resc.sleigh && n4 && (!nroof || n4 >= 3)) {          /* off to the pier, the nearer way, out in front of the towers */
        int d = resc_dock(off);
        if (d > TW + 20 && d - LOOPW > -400 && fly_z > LOOPW) d -= LOOPW;
        tx = d < 0 ? -60 : d > TW ? TW + 60 : (float)d; ty = SEA_Y - 14;
        if (!resc.layer && t > flip_t) { resc_layer_key = 1; flip_t = t + 1; }
    } else if (best >= 0 && resc.s[best].st == 3) tx = resc.x;   /* hold still in the beam */
    else if (t > flip_t + 9 && resc.y < CITY_Y - 50) { resc_layer_key = 1; flip_t = t; }   /* behind the towers and out again, now and then */
    if (resc.layer == 0 && ty > CITY_Y - 30) ty = CITY_Y - 30;
    for (j = 0; j < NFOE; j++) if (resc.e[j].kind) {        /* something about to hit it: out of the way first */
        float dx = resc.e[j].x - resc.x, dy = resc.e[j].y - resc.y;
        if (fabsf(dx) < 34 && fabsf(dy) < 26) { tx = resc.x - (dx > 0 ? 60 : -60); ty = resc.y + (dy > 0 ? -50 : 50); break; }
    }
    wx = (tx - resc.x) * 2.2f; wy = (ty - resc.y) * 2.2f;
    if (wx > 140) wx = 140; if (wx < -140) wx = -140; if (wy > 110) wy = 110; if (wy < -110) wy = -110;
    *ax = wx - resc.vx > 12 ? 1 : wx - resc.vx < -12 ? -1 : 0;
    *ay = wy - resc.vy > 12 ? 1 : wy - resc.vy < -12 ? -1 : 0;
    if (t > fire_t) {                           /* the nearest thing in the sky, if near enough */
        float fd = 170 * 170; int f = -1;
        for (j = 0; j < NFOE; j++) if (resc.e[j].kind) {
            float dx = resc.e[j].x - resc.x, dy = resc.e[j].y - resc.y;
            if (dx * dx + dy * dy < fd) { fd = dx * dx + dy * dy; f = j; }
        }
        if (f >= 0) { resc_beam(t, resc.e[f].x, resc.e[f].y, 0); fire_t = t + .35f; }
    }
}

static void __attribute__((noinline, optimize("Os"))) rescue_step(float t, float dt, float off)
{
    int i, j, hx, hy, left = 0, signs = 0;
    if (dt > .08f) dt = .08f;
    needle_top(off, &hx, &hy);
    if (resc_key) {
        resc_key = 0;
        if (resc.game == 1) { resc.game = resc.out = resc.need = 0; game_want = NO_GAME; }      /* quit before the saucer is up: nothing to fly home */
        else if (resc.game == 2) { resc.game = 3; resc.won = -1; resc.end_t = t - 2; }           /* quit: home, no words */
        else if (resc.game == 3 && resc.won > 0) ;                                              /* let them have their moment (and the sleigh its team) */
        else if (!camera.phase && !pan_y) {
            camera_free(off); resc.game = 1; resc.try_t = t; resc.out = 0; resc.level = 1; resc.crew = resc.built = 0; resc.said = 0;
            resc.sleigh = team_down() != 0; resc.need = !resc.sleigh; aim_on = 0; opts = 0;
        }
    }
    if (resc_layer_key) {                       /* E: behind the front towers, or out in front of them */
        resc_layer_key = 0;
        if (resc.game == 2) { resc.layer ^= 1; resc_sparks(resc.x, resc.y, 6, 40); audio_sfx(SFX_WHOOSH); }
    }
    game_want = resc.game ? (resc.game == 2 && resc.x > TW - 80 ? 55 : resc.game == 2 && resc.x < 80 && fly_z > 0 ? -55 : 0) : NO_GAME;     /* either side scrolls */
    if (resc.out && !resc.game && t - resc.out_t > 45) resc.out = 0;            /* nobody came: they find their own way */
    if (resc.sleigh && resc.game && team_down() == 2) team_keep();
    if (resc.game == 1) {
        if (!resc.out && team_down() && !resc.sleigh) { resc.sleigh = 1; resc.need = 0; }   /* the team was scared off meanwhile: the wreck's rescue, then */
        if (!resc.out) {                        /* out they jump: from the sleigh as it crosses the town, or from the sky over the wreck */
            if (resc.sleigh ? team_down() == 2 : santa_at[0] > 90 && santa_at[0] < TW - 30) {
                if (resc.sleigh) rescue_drop(TW / 2, -14, t, off); else rescue_drop((float)santa_at[0] + 6, (float)santa_at[1] + 4, t, off);
                audio_sfx(SFX_JINGLE);
            } else if (t - resc.try_t > 22 && team_down() != 1) rescue_drop(TW / 2, -14, t, off);    /* he never came by: they come down anyway */
        } else if (t - resc.out_t > 2.5f) {     /* and up goes the saucer */
            memset(resc.e, 0, sizeof resc.e); memset(resc.b, 0, sizeof resc.b);
            resc.game = 2; resc.shield = 3; resc.score = resc.wave = 0; resc.vx = 0; resc.vy = -40; resc.fx = resc.face = 1; resc.fy = 0;
            memset(resc.z, 0, sizeof resc.z); memset(resc.sp, 0, sizeof resc.sp); memset(resc.fl, 0, sizeof resc.fl);
            resc.level = 1; resc.start_t = t; resc.lvl_t = -9; resc_tune = 1; resc.layer = 1;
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
        if (st < 4 + resc.sleigh) left++;       /* with the sleigh to build, everyone has to reach the pier */
        if (st < 4 && x > -8 && x < TW + 8) {
            if (resc.s[j].pc < 0) draw_survivor(x, (int)resc.s[j].y, j + 1, st == 1, t);
            else { if (st == 1) draw_chute(x, (int)resc.s[j].y); draw_item(resc.s[j].pc, x, (int)resc.s[j].y, t); }
        }
        if (st < 4 && resc.game == 2 && show_text && !saver) {                  /* out of the picture: which way */
            int d = edge_dir(x, off);
            if (d && !(signs & (d < 0 ? 1 : 2))) { signs |= d < 0 ? 1 : 2; edge_sign(d, 0, resc.s[j].pc < 0 ? "ELF" : "SLEIGH", t); }
        }
    }
    if (resc.game < 2) return;

    if (resc.game == 2) {
        int ax = (KEYD(SC_RIGHT) || KEYD(SC_D)) - (KEYD(SC_LEFT) || KEYD(SC_A));
        int ay = (KEYD(SC_DOWN) || KEYD(SC_S)) - (KEYD(SC_UP) || KEYD(SC_W));
        float drag = 1 - dt * 1.6f;
        if (resc_auto) resc_autopilot(t, off, &ax, &ay);
        if (ax) resc.face = ax;
        if (ax || ay) { resc.fx = ax; resc.fy = ay; }     /* Space fires the way it last flew */
        resc.vx = (resc.vx + ax * 300 * dt) * drag; resc.vy = (resc.vy + ay * 300 * dt) * drag;
        resc.x += resc.vx * dt; resc.y += resc.vy * dt;
        if (resc.x < 14) { resc.x = 14; resc.vx = 0; }
        if (resc.x > TW - 14) { resc.x = TW - 14; resc.vx = 0; }
        if (resc.y < 12 && resc.vy < 0) { resc.y = 12; resc.vy = 0; }
        i = resc.layer ? TH - 8 : CITY_Y - 6;  /* in front: down to the shore and over the bay; behind: as low as the street behind the towers */
        if (resc.y > i) { resc.y = i; if (resc.vy > 0) resc.vy = 0; }
        if (resc.sleigh) {                      /* at the pier: everyone aboard gets off, and the elves build */
            int dock = resc_dock(off), n = 0;
            for (j = 0; j < NSURV; j++) n += resc.s[j].st == 4;
            if (n && resc.layer && fabsf(resc.x - dock) < 40 && resc.y > SEA_Y - 40) {
                for (j = 0; j < NSURV; j++) if (resc.s[j].st == 4) {
                    resc.s[j].st = 5;
                    if (resc.s[j].pc < 0) resc.crew++; else resc.built |= 1 << resc.s[j].pc;
                }
                resc.score += 25 * n; resc.said = "ON THE PIER!  THE ELVES GET BUILDING"; resc.said_t = t; audio_sfx(SFX_POWER);
            } else if (n && !resc.layer && fabsf(resc.x - dock) < 60 && t - resc.said_t > 4) { resc.said = "[E] COME OUT IN FRONT TO REACH THE PIER"; resc.said_t = t; }
        }
        if (ic_hover < 0 && ((mouse.pressed & 1) || ((mouse.buttons & 1) && t > resc.shot_t + .12f))) {     /* a click: a beam to just that spot */
            resc_beam(t, (float)(mouse.x / 2), (float)(mouse.y / 2), 0); resc.shot_t = t + .1f;
        } else if (KEYD(SC_SPACE) && t > resc.shot_t) {
            resc_beam(t, resc.x + resc.fx * 100, resc.y + resc.fy * 100, 1); resc.shot_t = t + .2f;
        }
        if ((((mouse.pressed & 2) && ic_hover < 0) || KEYD(SC_Z) || KEYD(SC_CTRL)) && t > resc.mort_t) for (i = 0; i < 4; i++) if (resc.b[i].life <= 0) {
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
        else if (!left) { resc.game = 3; resc.won = 1; resc.end_t = t; fireworks_add(8); audio_sfx(SFX_POWER); best_offer(BEST_RESCUE, (t - resc.start_t) * 10, resc_auto, t); }
        else if (resc.shield <= 0) { resc.game = 3; resc.won = 0; resc.end_t = t; audio_sfx(SFX_DIE); }
        if (resc.wave_t && t > resc.wave_t) { resc.wave_t = 0; resc_wave(); }
    } else {                                    /* home again, or away over the top if the Needle is out of sight */
        float q = 1 - expf(-dt * 2.5f);
        if (hx < 10 || hx > TW - 10) { hx = (int)resc.x; hy = -30; }
        resc.x += (hx - resc.x) * q; resc.y += (hy - resc.y) * q;
        if (t - resc.end_t > (resc.won > 0 ? 8 : 4.5f)) {
            if (resc.won > 0 && resc.sleigh && team_down() == 2) team_mend(t);     /* built again: the team comes home to it */
            resc.game = 0; resc.out = 0; ndl_gone = 0; game_want = NO_GAME; return;
        }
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
}

static void __attribute__((noinline, optimize("Os"))) draw_rig(int x, int y, int st, float t)
{   /* the sleigh at the pier as far as it is built (st: bits of the pieces), or whole (st 15) */
    if (st & 1) draw_item(0, x, y, t);
    if (st & 2) draw_item(1, x, y - 2, t);
    if (st & 4) draw_item(2, x + 6, y - 2, t);
    if (st & 8) draw_item(3, x - 1, y - 7, t);
}
/* Before the front towers are drawn: the saucer when it is behind them */
static void rescue_back(float t)
{
    if (resc.game >= 2 && !resc.layer && (t > resc.hurt || ((int)(t * 12) & 1))) draw_saucer((int)resc.x, (int)resc.y);
}
/* After the waterfront: the pier where the sleigh is built, the guns' light, the saucer in front, the kick */
static void __attribute__((noinline, optimize("Os"))) rescue_fore(float t, float dt, float off)
{
    int i, j, n = 0;
    if (resc.game < 2) return;
    if (dt > .08f) dt = .08f;
    if (resc.sleigh) {
        int dock = resc_dock(off), sy = SEA_Y - 1;
        float q = resc.game == 3 && resc.won > 0 ? t - resc.end_t : 0;
        for (j = 0; j < NSURV; j++) n += resc.s[j].st == 4;
        if (n && resc.game == 2) for (i = 0; i < 4; i++) vfill(dock - 30 + i * 18, dock - 22 + i * 18, SEA_Y - 2, SEA_Y, ((int)(t * 3) + i) & 1 ? P_STAR + 20 : P_SNTA);
        if (q > 2) {                            /* done: up it goes with Santa aboard, and the team flies in to pull it */
            float u = q - 2;
            int x = dock - (int)(u * u * 7), y = sy - (int)(u * u * 9), g;
            draw_rig(x, y, 15, t); draw_survivor(x, y - 4, 0, 0, t);
            for (g = 0; g < 6; g++) {
                int tx = x - 16 - (g / 2) * 12, ty = y - 3 - (g & 1) * 4, k = u < 2.5f ? (int)((2.5f - u) * (2.5f - u) * 30) : 0;
                draw_deer(tx - k, ty - k, 0, t + g);
                if (!k) gpx(tx + 3, ty - 4, P_SNTA + 5);
            }
        } else if (dock > -40 && dock < TW + 40) {
            draw_rig(dock, sy, resc.built | (q > 0 ? 15 : 0), t);
            for (i = 0; i < resc.crew && i < 8; i++)          /* the crew at work: hammering, then waving it off */
                draw_survivor(dock - 12 - (i & 3) * 5 + (i > 3) * 30, sy - ((int)(t * 6 + i) & 1) * (q == 0), i + 1, 0, t);
        } else if (resc.game == 2 && n) {      /* which way the pier is */
            int x = dock < 0 ? 4 : TW - 5, d = dock < 0 ? -1 : 1;
            for (i = 0; i < 4; i++) vfill(x - d * i, x - d * i + 1, SEA_Y - 12 - i, SEA_Y - 11 + i, P_STAR + 20);
            small_text(dock < 0 ? 10 : TW - 42, SEA_Y - 16, "PIER", P_STAR + 20);
        }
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
    if (resc.layer && (t > resc.hurt || ((int)(t * 12) & 1))) draw_saucer((int)resc.x, (int)resc.y);
    if (resc.sleigh) for (j = 0, n = 0; j < NSURV; j++) if (resc.s[j].st == 4) {      /* what it carries, slung under it */
        int x = (int)resc.x - 8 + n * 5, y = (int)resc.y + 12 + (n & 1);
        if (!resc.layer) break;
        if (resc.s[j].pc < 0) draw_survivor(x, y, j + 1, 0, t); else draw_item(resc.s[j].pc, x, y, t);
        n++;
    }
    if (t < resc.kick_t) {                      /* the kick: the picture so far jumps a pixel or three, the words and sight stay put */
        int a = (int)(resc.kick * (resc.kick_t - t) * 12 + .99f), d;
        if (a > (int)resc.kick) a = (int)resc.kick;
        d = ((int)(t * 50) & 1 ? a : -a) * TW + ((int)(t * 37) & 1 ? a / 2 : 0);
        if (d > 0) memmove(fb + d, fb, TW * TH - d); else if (d < 0) memmove(fb, fb - d, TW * TH + d);
    }
}

static void __attribute__((noinline, optimize("Os"))) rescue_text(float t)
{
    char line[72];
    if (resc.game == 1) small_text(12, TH - 18, resc.sleigh ? "TO THE RESCUE!  THE ELVES ARE JUMPING" : "TO THE RESCUE!  WATCH THE SLEIGH", P_SNOW + 11);
    else if (resc.game == 2) {
        static const char *const how[5] = {"ARROWS OR WASD FLY - HOVER OVER ROOFS TO BEAM UP", "E: BEHIND THE TOWERS, OR OUT IN FRONT",
                                           "CLICK: A BEAM THERE   SPACE: THE WAY YOU FLY", "RIGHT CLICK: MORTAR THERE   Z: MORTAR UP",
                                           "BRING ELVES AND SLEIGH PIECES TO THE PIER"};
        int k, n = 0;
        if (resc.sleigh) { for (k = 0; k < 4; k++) n += resc.built >> k & 1; sprintf(line, "LV%d ELVES %d SLEIGH %d/4 SHIELD %d", resc.level, resc.crew, n, resc.shield); }
        else sprintf(line, "LV%d SAVED %d/%d SHIELD %d SCORE %d", resc.level, resc.saved, NSURV, resc.shield, resc.score);
        small_text(12, TH - 18, line, P_SNOW + 11);         /* short: the icons are at the right */
        small_text(12, TH - 30, resc.layer ? "[R] QUIT  [E] BEHIND THE TOWERS" : "[R] QUIT  [E] OUT IN FRONT", P_SNOW + 8);
        if (t - resc.start_t < 10) for (k = 0; k < 4 + resc.sleigh; k++) small_text(TW / 2 - (int)strlen(how[k]) * 4, 78 + k * 13, how[k], k == 4 ? P_STAR + 20 : P_SNOW + 11);
        else if (t - resc.lvl_t < 3.5f && ((int)(t * 6) & 1)) {
            sprintf(line, "ALL SAVED!  LEVEL %d: MORE ELVES AHEAD", resc.level);
            small_text(TW / 2 - (int)strlen(line) * 4, 100, line, P_SNTA + 6);
        } else if (resc.said && t - resc.said_t < 2.5f) small_text(TW / 2 - (int)strlen(resc.said) * 4, 100, resc.said, P_SNTA + 6);
    } else if (resc.game == 3 && t - resc.end_t > 0 && resc.won >= 0) {
        if (!resc.won) strcpy(line, "OH NO!  [R] TO TRY AGAIN");
        else if (resc.sleigh) strcpy(line, "THE SLEIGH IS BUILT!  SANTA IS OFF AGAIN!");
        else sprintf(line, "ALL THE ELVES ARE SAVED!  SCORE %d", resc.score);
        if (!resc.won || ((int)(t * 6) & 1)) small_text(TW / 2 - (int)strlen(line) * 4, 120, line, resc.won ? P_STAR + 20 : P_SNTA + 6);
    } else if (resc.out && !resc.game) small_text(TW / 2 - 76, TH - 18, "[R] TO THE RESCUE", P_SNOW + 11);
}
