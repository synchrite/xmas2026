/* [D] and [B] on the intro: a car race along Alaskan Way and a boat race across the bay, three heats
 * each against three others.  Right goes, Left slows, Up and Down change lane; left alone it still
 * cruises, so a small child gets to the flag.  Presents give a burst of speed; traffic costs a moment.
 * The boat race plays like Excitebike and Wave Race: a choice of boat first, four lanes, Space for turbo
 * from a tank (turbo cans fill it; empty, it simply does nothing), coins that raise your top speed, long
 * bright ramps with fiery rings and coin arcs after them, momentum kept in the air, Up and Down to tip the
 * nose, Z for a barrel roll (land level and upright for a boost).  The first heat is clear water; buoys and
 * moored boats come in later.  The ferry stays away until the end of the last heat, when every lane has
 * a ramp and they all jump it, with an orca and a shoal of fish leaping underneath.
 * The camera keeps up with the racer (game_want).  All drawn here from the title's colours: no pictures. */
#define RC_N 3
#define RC_OBS 12
#define RC_HEATS 3
#define NBOAT 4
static struct {
    float total;                /* the three heats so far, from GO to the line, for the best score */
    int st, heat, lane, wins, place, held, sel, menu_held, coins, rolls, zheld, finale;   /* st: 0 choosing a boat, 1 counting down, 2 racing, 3 over the line */
    int via, via_k;             /* the car race's shortcut: 1 in the tunnel, 2 on the viaduct's upper deck, 3 down its ramp; via_k: which stretch */
    float t0, pos, v, y, off0, bump, boost, end_t, spawn, len, z, vz, tilt, fuel, roll, said_t, splash_t, splash_x, air_t, prev;
    const char *said;
    struct { float pos, v, y, bump, z, vz; int lane; } r[RC_N];
    struct { float pos; int lane, kind, extra, got; } o[RC_OBS];    /* 1 in the way, 2 a present, 3 a ramp (extra 1 ring, 2 coin arc, 3 the finale), 4 turbo can, 5 a coin */
} race;
static int race_key, race_go;
static const char *const boat_name[NBOAT] = {"CANDY CANE", "HOLLY", "JINGLE", "SNOWFLAKE"};
static const unsigned char boat_col[NBOAT] = {P_SNTA, P_STAR + 11, P_TREE + 24, P_SNOW + 10};
static const unsigned char boat_top[NBOAT] = {118, 110, 126, 104}, boat_acc[NBOAT] = {24, 32, 20, 36}, boat_hot[NBOAT] = {10, 8, 13, 6};
static float bsq = 1;           /* a barrel roll squashes the boat through its own height, and over */

static int race_ly(int lane) { return race_on == 1 ? CITY_Y + 1 + lane * 4 : SEA_Y + 16 + lane * 7; }
#define RC_LANES (race_on == 1 ? 2 : 4)
#define FERRY_AT (race.len - 330)
static int race_menu(void) { return race_on == 2 && race.st == 0; }
/* the tune for now: the car race's own round, or the boat race's chooser, then a Mario Kart tune a heat */
static int race_music(void) { return race_on == 1 ? (race.via == 1 || race.via == 2 ? 6 : 1) : race.st == 0 ? 5 : 6 + race.heat; }   /* the shortcut: Koopa Beach */
/* The shortcut (owner, 21 Dec): in every third stretch of the waterfront a tunnel mouth on the inside lane, VIA_T before the
   viaduct (titletraffic.h); it comes out on the upper deck, which is faster and has no traffic, and a ramp brings you down at
   its far end.  Race distance and the waterfront both move with the camera, so a race position is a fixed column of it. */
#define VIA_T 54
#define VIA_LEN (VIA_N * 18)
static float race_world(float pos) { return front_world(pos + 110 + race.off0 - camera.lost); }
/* W A S D as well as the arrows, but for D in the car race, which is its own way out */
#define RK_R (KEYD(SC_RIGHT) || (race_on == 2 && KEYD(SC_D)))
#define RK_L (KEYD(SC_LEFT) || KEYD(SC_A))
static int via_here(int k) { return k >= 0 && k % 3 == 1; }
static void __attribute__((noinline, optimize("Os"))) race_tunnels(float t, float off)
{   /* the mouth on Alaskan Way, the covered ramp up, its portal on the deck, and the ramp down at the far end */
    int k = (int)floorf((off - camera.lost - VIA0) / LOOPW) - 1, n, c;
    for (n = 0; n < 3; n++, k++) if (via_here(k)) {
        int x = front_x(k * LOOPW + VIA0 - VIA_T, off), xd = front_x(k * LOOPW + VIA0, off), xe = front_x(k * LOOPW + VIA0 + VIA_LEN, off), y = CITY_Y;
        if (xe + 44 < 0 || x - 6 > TW) continue;
        for (c = x + 14; c < xd - 6; c++) {     /* the covered ramp, climbing to the deck */
            int top = y - 11 - (c - x - 14) * 16 / (xd - x - 20);
            vfill(c, c + 1, top, top + 1, C_KERB); vfill(c, c + 1, top + 1, top + 10, C_WALLD);
            if ((c & 7) == 3) vfill(c, c + 1, top + 4, top + 6, P_WIN + 5);       /* its lamps inside, through slits */
        }
        vfill(x - 4, x + 16, y - 10, y + 4, C_WALL); vfill(x - 5, x + 17, y - 11, y - 10, C_KERB);
        vfill(x + 1, x + 13, y - 5, y + 4, 0); vfill(x + 2, x + 12, y - 6, y - 5, 0); vfill(x + 4, x + 10, y - 7, y - 6, 0);   /* the arch */
        vfill(x + 2, x + 12, y - 10, y - 8, P_TREE + 24);                                                                     /* a green sign */
        gpx(x - 2, y - 9, (int)(t * 3) & 1 ? P_STAR + 22 : P_STAR + 10); gpx(x + 14, y - 9, (int)(t * 3) & 1 ? P_STAR + 10 : P_STAR + 22);
        vfill(xd - 9, xd + 1, y - 27, y - 12, C_WALL); vfill(xd - 10, xd + 2, y - 28, y - 27, C_KERB); vfill(xd - 6, xd + 1, y - 20, y - 12, 0);
        for (c = 0; c < 40; c++) { int yy = y - 12 + c * 13 / 40; vfill(xe + c, xe + c + 1, yy - 1, yy, C_KERB); vfill(xe + c, xe + c + 1, yy, yy + 2, C_WALLD); }
        if (!race.via && race.lane && x > 110 && x < TW && ((int)(t * 4) & 1)) for (c = 0; c < 4; c++) vfill(x + 7 - c, x + 8 + c, y - 18 + c, y - 17 + c, P_STAR + 20);   /* this way! */
    }
}

static void race_spawn(int i, float cam)
{
    int r = (int)(light_rand() % 16);
    race.spawn += 70 + (int)(light_rand() % 90) - race.heat * 6;
    if (race.spawn < cam + TW - 90) race.spawn = cam + TW - 90;
    race.o[i].pos = race.spawn; race.o[i].lane = (int)(light_rand() % RC_LANES); race.o[i].extra = race.o[i].got = 0;
    if (race_on == 2 && race.heat == RC_HEATS - 1 && race.spawn > FERRY_AT - 260) race.o[i].kind = 0;     /* clear water up to the big one */
    else if (race.spawn > race.len - 120) race.o[i].kind = 0;
    else if (race_on == 1) race.o[i].kind = r % 4 ? 1 : 2;
    else {
        race.o[i].kind = r < 4 ? 3 : r < 6 ? 5 : r < 8 ? 4 : r < 9 ? 2 : r < 9 + race.heat * 3 ? 1 : 5;    /* ramps, coins, turbo cans; buoys and moored boats from heat two */
        if (race.o[i].kind == 3 && race_on == 2 && race.heat == RC_HEATS - 1 && race.spawn > FERRY_AT - 1100) race.o[i].kind = 5;     /* nobody sails over the big ramps from a small one */
        if (race.o[i].kind == 3) { race.o[i].extra = 1 + (int)(light_rand() % 2); race.spawn += 90; }        /* room for the flight */
    }
}
static void __attribute__((noinline, optimize("Os"))) race_heat(float t)
{
    int i;
    race.st = 1; race.t0 = t; race.pos = race.v = race.bump = race.boost = race.z = race.vz = race.tilt = race.roll = 0; race.lane = 1;
    race.fuel = 1; race.rolls = race.finale = 0; race.splash_t = race.air_t = -9;
    if (race.via) resc_tune = 1; race.via = 0;
    race.y = race_ly(1); race.len = 4200 + race.heat * 700; race.spawn = 150;
#ifdef BEST_TEST
    race.len = 900;             /* three short heats: it is the end that is being tried */
#endif
    for (i = 0; i < RC_N; i++) { race.r[i].pos = 20 + i * 20; race.r[i].v = race.r[i].bump = race.r[i].z = race.r[i].vz = 0; race.r[i].lane = (i + 2) % RC_LANES; race.r[i].y = race_ly(race.r[i].lane); }
    for (i = 0; i < RC_OBS; i++) race_spawn(i, 0);
    if (race_on == 2) resc_tune = 1;            /* this heat's own tune */
}

/* Four boats, shaped by what they are good at, each drawn a column at a time so the bow can tip in the air:
     0 CANDY CANE  an all-round runabout, red and white striped down its hull, a pennant aft
     1 HOLLY       short, wide and steady (the most grip of the quick ones): deep hull, a round cabin, holly on it
     2 JINGLE      the fastest: long, low and pointed, a raked windscreen, a gold flash, no cabin to slow it
     3 SNOWFLAKE   a sturdy little tug, slow but the biggest turbo tank: high bow, tall wheelhouse, a snowflake, a stack */
#define BP(X, o, c) gpx(X, yy + (int)((o) * bsq + ((o) * bsq < 0 ? -.5f : .5f)), c)
static void __attribute__((noinline, optimize("Os"))) race_boat(int x, int y, int body, float t, float v, float tilt, int st)
{
    static const unsigned char len[4] = {18, 15, 21, 16}, deep[4] = {2, 3, 1, 3}, cab0[4] = {5, 4, 8, 5}, cab1[4] = {11, 11, 11, 12}, cabh[4] = {3, 3, 1, 5};
    int L = len[st & 3], c, k, b = tilt == 0 && bsq == 1 ? (int)(sinf(t * 5 + x * .1f) * .8f) : 0;
    for (c = 0; c < L; c++) {
        int yy = y + b + (int)(-(c - L / 2) * tilt * .6f), X = x + c, bow = L - 1 - c, d = deep[st & 3];
        int top = st == 3 && bow < 4 ? -(4 - bow) / 2 : 0;                 /* the tug's bow rises */
        if (bow < 3) d = d > bow ? bow : d;                                 /* the hull comes to a point */
        if (st == 2 && bow < 6) d = 0;
        for (k = top; k <= d; k++) BP(X, k, st == 0 && ((c >> 1) & 1) && k > top ? P_SNOW + 11 : body);
        if (c > 0 && bow > 1 && bsq == 1) BP(X, d + 1, P_CITY + 1);        /* the waterline */
        if (c >= cab0[st & 3] && c < cab1[st & 3]) for (k = 1; k <= cabh[st & 3]; k++) {
            int win = st == 2 ? P_WIN + 6 : (c - cab0[st & 3]) % 3 && k == cabh[st & 3] - 1 ? P_WIN + 5 : P_SNOW + 9;
            if (st == 1 && k == cabh[1] && (c == cab0[1] || c == cab1[1] - 1)) continue;        /* a rounded roof */
            BP(X, -k, win);
        }
        if (st == 2 && c >= 2 && c < 15) BP(X, 0, P_STAR + 22);            /* the gold flash */
        if (c == 1 && st == 0) for (k = 1; k <= 4; k++) BP(X, -k, C_KERB);
        if (st == 0 && (c == 2 || c == 3)) { BP(X, -4, P_SNTA); if (c == 2) BP(X, -3, P_SNOW + 11); }
        if (st == 1 && (c == 6 || c == 7)) BP(X, -2, P_TREE + 24 + (c == 7) * 2);
        if (st == 1 && c == 8) BP(X, -1, P_SNTA);                          /* holly and a berry */
        if (st == 2 && c == 1) BP(X, -1, P_CITY + 4);
        if (st == 3 && c >= 7 && c <= 9) BP(X, -3, c == 8 ? P_SNOW + 11 : P_SNOW + 7);
        if (st == 3 && c == 8) { BP(X, -2, P_SNOW + 7); BP(X, -4, P_SNOW + 7); }
        if (st == 3 && c == 3) { for (k = 6; k <= 8; k++) BP(X, -k, P_SNTA); BP(X, -9, C_KERB); }      /* its stack */
    }
    if (st == 2 && v > 60) gpx(x - 1, y + b - 1, P_STAR + 12);              /* the exhaust glows at speed */
    if (v > 20 && tilt == 0 && bsq == 1) for (k = 0; k < 5; k++) { int a = x - 3 - k * 4 - ((int)(t * 20) & 3); vfill(a, a + 3, y + 2 + (k & 1), y + 3 + (k & 1), P_SEA + (k < 2 ? 4 : 3)); }
}
static void race_one(int x, int y, int body, float t, float v, int me, float z, float tilt, int st)
{
    if (x < -30 || x > TW + 10) return;
    if (race_on == 1) { car(x, y, 1, body); if (me) vfill(x + 5, x + 7, y - 2, y - 1, P_STAR + 20); }
    else {
        if (z > 0) vfill(x + 2, x + 15, y + 2, y + 3, P_SEA + 0);          /* its shadow on the water */
        bsq = me && z > 0 ? cosf(race.roll) : 1;
        race_boat(x, y - (int)z, body, t, v, z > 0 ? tilt : 0, st);
        bsq = 1;
    }
    if (me) { int k, a = x + 6, b = y - (int)z - (race_on == 1 ? 6 : 10) - ((int)(t * 4) & 1); for (k = 0; k < 3; k++) vfill(a - 2 + k, a + 3 - k, b + k, b + k + 1, P_STAR + 22); }    /* this one is you */
}

static void coin(int x, int y, float t)
{
    int w = (int)(fabsf(sinf(t * 5 + x * .05f)) * 3);         /* it turns */
    vfill(x - w, x + w + 1, y - 3, y + 4, P_STAR + 16); vfill(x - w, x + w + 1, y - 3, y - 2, P_STAR + 22); gpx(x, y, P_STAR + 10);
}
static void ring(int x, int y, float t)
{   /* a hoop of fire, standing on its edge across the lane */
    int k;
    for (k = 0; k < 28; k++) {
        float a = k * .2244f; int px = x + (int)(cosf(a) * 4), py = y + (int)(sinf(a) * 11);
        int c = (k + (int)(t * 16)) % 3 == 0 ? P_STAR + 22 : (k + (int)(t * 9)) & 1 ? P_SNTA : P_STAR + 14;
        gpx(px, py, c); if ((k + (int)(t * 12)) % 5 == 0) gpx(px - 1, py - 2, P_STAR + 20);       /* flicker and sparks */
    }
}
static void leap(int x, int y, float q, int orca)
{   /* something leaping out of the bay and back: q from 0 to 1 along its arc */
    int h = (int)(sinf(q * 3.1416f) * (orca ? 22 : 12)), k, dir = q < .5f ? -1 : 1, X = x + (int)(q * (orca ? 40 : 18));
    if (q <= 0 || q >= 1) return;
    if (orca) {
        for (k = -7; k <= 7; k++) { int yy = y - h + (k * dir) / 4; gpx(X + k, yy, 0); gpx(X + k, yy - 1, 0); if (k > -4 && k < 4) gpx(X + k, yy + 1, P_SNOW + 11); }
        gpx(X - 1, y - h - 3, 0); gpx(X - 1, y - h - 4, 0); gpx(X, y - h - 5, 0);          /* the dorsal fin */
        gpx(X + 5, y - h - 2, P_SNOW + 11);                                                /* the white patch by its eye */
    } else { vfill(X - 2, X + 2, y - h, y - h + 1, P_SNOW + 8); gpx(X - 3, y - h + dir, P_SNOW + 5); }
    for (k = 0; k < 3; k++) gpx(x + k * 6 + (int)(q * 30), y + 1, P_SEA + 4);            /* where it broke the water */
}

/* The computer at the wheel (the screen saver's turn, and the test): flat out, into the tunnel when one is coming,
   round the traffic and buoys, towards presents, ramps and cans; in the air it keeps the nose level and rolls when
   there is time.  It answers with the keys it would press. */
static int race_auto;
static void __attribute__((noinline, optimize("Os"))) race_pilot(float t, int *ax, int *up, int *dn, int *sp, int *zk)
{
    int i, want = race.lane, n = RC_LANES, best = -99;
    float w;
    *ax = 1; *sp = race_on == 2; *up = *dn = *zk = 0;
    if (race.st == 0) { if (t - race.t0 > (saver ? 0 : 2.5f) && race.t0 > 0) race_go = 1; else if (!race.t0) race.t0 = t; return; }
    if (race.z > 0) {
        if (race.tilt > .15f) *dn = 1; else if (race.tilt < -.15f) *up = 1;
        *zk = !race.roll && race.vz > 95 && !race.zheld;
        return;
    }
    for (i = 0; i < n; i++) {                   /* each lane: what is coming in it */
        int j, v = i == race.lane ? 1 : 0;
        for (j = 0; j < RC_OBS; j++) if (race.o[j].kind && race.o[j].lane == i) {
            float d = race.o[j].pos - race.pos;
            if (d < -4 || d > 140) continue;
            if (race.o[j].kind == 1) v -= d < 70 ? 20 : 4; else v += race.o[j].kind == 3 ? 6 : 3;
        }
        if (race_on == 1) {                     /* a tunnel mouth ahead: the inside lane */
            int k; w = race_world(race.pos); k = (int)floorf((w - VIA0 + VIA_T) / LOOPW) + 1;
            for (j = k - 1; j <= k; j++) if (via_here(j)) { float d = j * LOOPW + VIA0 - VIA_T - w; if (d > 0 && d < 300 && i == 0) v += 12; }
        }
        v -= abs(i - race.lane);
        if (v > best) { best = v; want = i; }
    }
    *up = want < race.lane && !(race.held & 1); *dn = want > race.lane && !(race.held & 2);
}

static void __attribute__((noinline, optimize("Os"))) race_step(float t, float dt, float off)
{
    static const unsigned char paint[RC_N] = {P_TREE + 24, P_BAUBLE + 2 * 6 + 3, P_STAR + 16};
    int i, j, x, y, up, dn, sp = KEYD(SC_SPACE);
    float cam, q;
    if (dt > .08f) dt = .08f;
    if (race_key) {
        int k = race_key; race_key = 0;
        if (race_on) { race_on = 0; game_want = NO_GAME; }
        else if (!camera.phase && !pan_y && !resc.game) {
            camera_free(off); race_on = k; memset(&race, 0, sizeof race); race.menu_held = 1;
            if (k == 1) race_heat(t); else race.st = 0;
            aim_on = 0; opts = 0; resc_tune = 1;
        }
    }
    if (!race_on) return;
    if (race.st == 0) {                         /* choosing a boat */
        int ax = RK_R - RK_L;
        if (race_auto) { int a, u, d, z; race_pilot(t, &a, &u, &d, &sp, &z); ax = 0; sp = 0; }
        game_want = 0; race.off0 = off;
        if (ax && !(race.menu_held & 2)) { race.sel = (race.sel + ax + NBOAT) % NBOAT; audio_sfx(SFX_TING); }
        if (((sp && !(race.menu_held & 1)) || race_go)) { race_go = 0; audio_sfx(SFX_POWER); race_heat(t); }
        race.menu_held = (sp != 0) | (ax != 0) << 1;
        vfill(36, TW - 36, 58, 252, P_CITY + 0); vfill(36, TW - 36, 58, 59, P_STAR + 16); vfill(36, TW - 36, 251, 252, P_STAR + 16);     /* a dark board to choose on */
        vfill(36, 37, 58, 252, P_STAR + 16); vfill(TW - 37, TW - 36, 58, 252, P_STAR + 16);
        for (i = 0; i < NBOAT; i++) {
            x = 70 + i * 80; y = 168 + (i == race.sel ? (int)(sinf(t * 6) * 2) : 0);
            if (i == race.sel) { vfill(x - 14, x + 34, y + 8, y + 9, P_STAR + 20); for (j = 0; j < 4; j++) vfill(x + 6 - j, x + 9 + j, y - 16 + j, y - 15 + j, P_STAR + 22); }
            race_boat(x, y, boat_col[i], t, 0, 0, i);
        }
        return;
    }
    if (race.st == 1) {
        race.off0 = off; game_want = 0;
        j = (int)(t - race.t0); i = (int)(t - dt - race.t0);
        if (j != i) audio_sfx(j < 3 ? SFX_TING : SFX_POWER);
        if (j >= 3) race.st = 2;
    }
    cam = off - race.off0;
    if (race_on == 2 && race.heat == RC_HEATS - 1 && !race.finale && race.st >= 1) {      /* the last heat: a ramp in every lane before the ferry */
        for (j = 0, i = 0; i < RC_OBS; i++) j += !race.o[i].kind || race.o[i].pos > FERRY_AT - 300;
        race.finale = j >= 4;                   /* once four of what lay on the water are behind them: those become the ramps */
        if (race.finale) for (j = 0, i = 0; i < RC_OBS && j < 4; i++) if (!race.o[i].kind || race.o[i].pos > FERRY_AT - 300) {
            race.o[i].pos = FERRY_AT - 40; race.o[i].lane = j++; race.o[i].kind = 3; race.o[i].extra = 3; race.o[i].got = 0;
        }
    }
    race.prev = race.pos;
    if (race.st >= 2) {
        int b = race_on == 2 ? race.sel : 0, zk = KEYD(SC_Z) || KEYD(SC_X);
        float top = race_on == 2 ? boat_top[b] + race.coins * 2 : 118, want;
        int ax = RK_R - RK_L, turbo;
        if (race_auto) race_pilot(t, &ax, &up, &dn, &sp, &zk);
        else { up = KEYD(SC_UP) || KEYD(SC_W); dn = KEYD(SC_DOWN) || KEYD(SC_S); }
        turbo = race_on == 2 && sp && race.fuel > 0 && race.z <= 0 && race.st == 2;
        if (turbo) top *= 1.2f + (16 - boat_hot[b]) * .02f;     /* never runs dry (owner, 21 Dec); the TURBO rating is its strength */
        if (t < race.boost) top *= 1.45f;
        if (t < race.bump) top = 40;
        want = race.st == 3 ? 50 : ax > 0 || turbo ? top : ax < 0 ? 25 : top * .55f;
        if (race.via == 2) top *= 1.5f;         /* the deck: clear and quick */
        if (race.via == 2 && ax >= 0) want = top;
        if (race.z > 0) race.v -= race.v * .03f * dt;                     /* in the air it keeps what it had, near enough */
        else race.v += (want - race.v) * (1 - expf(-dt * (race_on == 2 ? boat_acc[b] * .1f : 2.4f)));
        race.pos += race.v * dt;
        if (race.z > 0) {                       /* in the air: tip the nose, roll, and come down */
            race.tilt += ((up ? 1.6f : dn ? -1.6f : 0) + .4f) * dt;
            if (zk && !race.zheld && !race.roll) race.roll = .001f;
            if (race.roll) { race.roll += dt * 11.4f; if (race.roll >= 6.2832f) { race.roll = 0; race.rolls++; audio_sfx(SFX_TING); } }
            race.vz -= 260 * dt; race.z += race.vz * dt;
            if (race.z <= 0) {
                race.z = 0; race.splash_t = t; race.splash_x = race.pos;
                if (race.roll > .7f && race.roll < 5.6f) { race.bump = t + 1; race.v *= .4f; race.said = "SPLASH!"; race.said_t = t; audio_sfx(SFX_BUMP); }
                else if (fabsf(race.tilt) < .55f) {
                    race.boost = t + 1.2f + race.rolls * .8f; race.coins += race.rolls; audio_sfx(SFX_COIN);
                    if (race.rolls) { static char m[20]; sprintf(m, race.rolls > 1 ? "TRICK x%d!" : "TRICK!", race.rolls); race.said = m; race.said_t = t; }
                } else { race.bump = t + 1; race.v *= .5f; audio_sfx(SFX_BUMP); }
                race.tilt = race.roll = 0; race.rolls = 0;
            }
        } else if (!race.via) {
            if (up && !(race.held & 1) && race.lane > 0) race.lane--;
            if (dn && !(race.held & 2) && race.lane < RC_LANES - 1) race.lane++;
        }
        race.held = (up != 0) | (dn != 0) << 1; race.zheld = zk;
        if (race_on == 1) {                     /* the shortcut: in at the mouth, up to the deck, along, and down */
            float w = race_world(race.pos), wp = race_world(race.prev);
            int k = (int)floorf((w - VIA0 + VIA_T) / LOOPW), base = race.via_k * LOOPW + VIA0;
            if (!race.via && race.st == 2 && race.lane == 0 && via_here(k) && wp < k * LOOPW + VIA0 - VIA_T + 6 && w >= k * LOOPW + VIA0 - VIA_T + 6) {
                race.via = 1; race.via_k = k; resc_tune = 1; race.said = "SHORTCUT!"; race.said_t = t; audio_sfx(SFX_WHOOSH);
            } else if (race.via == 1 && w >= base) { race.via = 2; race.y = CITY_Y - 16; audio_sfx(SFX_POWER); race.said = "ON THE VIADUCT!"; race.said_t = t; }
            else if (race.via == 2 && w >= base + VIA_LEN) race.via = 3;
            else if (race.via == 3 && w >= base + VIA_LEN + 40) { race.via = 0; race.lane = 0; resc_tune = 1; }
        }
        q = race.v + (race.pos - cam) * 1.2f; game_want = q < 0 ? 0 : q;
        for (i = 0; i < RC_N; i++) {
            want = t < race.r[i].bump ? 40 : 84 + race.heat * 9 + i * 7 + 10 * sinf(t * .5f + i * 2);
            if (race.r[i].z <= 0) race.r[i].v += (want - race.r[i].v) * (1 - expf(-dt * 2));
            race.r[i].pos += race.r[i].v * dt;
            if (race.r[i].z > 0 || race.r[i].vz > 0) { race.r[i].vz -= 260 * dt; race.r[i].z += race.r[i].vz * dt; if (race.r[i].z < 0) race.r[i].z = race.r[i].vz = 0; }
            for (j = 0; j < RC_OBS; j++) if (race.o[j].lane == race.r[i].lane && race.r[i].z <= 0) {
                float d = race.o[j].pos - race.r[i].pos;
                if (race.o[j].kind == 3 && d > -26 && d < -20) race.r[i].vz = race.o[j].extra == 3 ? 165 : race.r[i].v * .8f + 20;
                if (race.o[j].kind != 1 || t < race.r[i].bump + .5f) continue;
                if (d > 12 && d < 36 && (j + i + race.heat) % 4) race.r[i].lane = (race.r[i].lane + 1 + (int)(light_rand() & 1)) % RC_LANES;   /* mostly they steer round */
                else if (d > 0 && d <= 12) race.r[i].bump = t + 1.1f;
            }
        }
        if (race.st == 2 && race.pos >= race.len) {
            race.st = 3; race.end_t = t; race.place = 1;
            for (i = 0; i < RC_N; i++) if (race.r[i].pos > race.pos) race.place++;
            if (race.place == 1) { race.wins++; fireworks_add(3); }
            audio_sfx(race.place == 1 ? SFX_POWER : SFX_JINGLE);
            race.total += t - race.t0 - 3;
            if (race.heat == RC_HEATS - 1) best_offer(race_on - 1, race.total * 10, race_auto, t);
        }
        if (race.st == 3 && t - race.end_t > 6) {
            if (++race.heat < RC_HEATS) { race_heat(t); race.off0 = off; cam = 0; }     /* the new course is measured from here: by the old mark all of it was behind, and it was cleared away */
            else { race_on = 0; game_want = NO_GAME; return; }
        }
    }
    if (race.via == 3) race.y = CITY_Y - 16 + (race_world(race.pos) - race.via_k * LOOPW - VIA0 - VIA_LEN) * 17 / 40;     /* down the ramp */
    else if (race.via != 2) race.y += (race_ly(race.lane) - race.y) * (1 - expf(-dt * 12));
    if (race_on == 1) race_tunnels(t, off);

    /* ---- the line, the ferry at the very end, what is on the water, and the four of them ---- */
    y = race_on == 1 ? CITY_Y + 2 : SEA_Y + 11;
    for (j = 0; j < 2; j++) {
        x = 110 + (int)((j ? race.len : -4) - cam);
        if (x > -8 && x < TW) for (i = y; i < (race_on == 1 ? CITY_Y + 9 : TH); i++) { vfill(x, x + 2, i, i + 1, (i & 1) ? P_SNOW + 11 : 0); vfill(x + 2, x + 4, i, i + 1, (i & 1) ? 0 : P_SNOW + 11); }
    }
    if (race.finale) {
        x = 110 + (int)(FERRY_AT - cam);
        if (x > -140 && x < TW) draw_ferry(x, SEA_Y + 9);
        q = (race.pos - FERRY_AT + 60) / 200;                                /* while they are over it, the bay comes up to see */
        if (q > 0 && q < 1.3f) {
            leap(x + 20, SEA_Y + 40, q * 1.1f, 1);
            for (j = 0; j < 5; j++) leap(x - 10 + j * 27, SEA_Y + 34 + (j & 1) * 6, q * 1.6f - j * .12f, 0);
        }
    }
    for (i = 0; i < RC_OBS; i++) {
        int kind = race.o[i].kind, ex = race.o[i].extra;
        if (kind == 1 && race_on == 1 && race.st >= 2) race.o[i].pos += 30 * dt;          /* traffic, going the same way but slowly */
        x = 110 + (int)(race.o[i].pos - cam); y = race_ly(race.o[i].lane);
        if (x < -150) { if (ex != 3) race_spawn(i, cam); else race.o[i].kind = 0; continue; }
        if (!kind || x > TW + 10) continue;
        if (race.st == 2 && race.o[i].lane == race.lane && !race.via) {
            float d = race.pos - race.o[i].pos;
            if (kind == 3) {
                if ((race.z <= 0 || ex == 3) && race.v > 30 && race.prev < race.o[i].pos + 22 && race.pos >= race.o[i].pos + 22) {      /* off the end of a ramp */
                    race.vz = ex == 3 ? 165 : race.v * .9f + 25; race.z = .1f; race.tilt = race.roll = 0; race.rolls = 0; race.air_t = t; audio_sfx(SFX_WHOOSH);
                    if (ex == 3) { race.said = "OVER THE FERRY!"; race.said_t = t; }
                }
                if (ex == 1 && !race.o[i].got && race.prev < race.o[i].pos + 100 && race.pos >= race.o[i].pos + 100 && fabsf(race.z - 32) < 12) {   /* through the hoop */
                    int was = burst_new; float bx = burst_x, by = burst_y;
                    race.o[i].got = 1; race.coins += 2; race.boost = t + 1.5f; race.said = "THROUGH THE RING!"; race.said_t = t; audio_sfx(SFX_POWER);
                    firework_burst((float)(110 + (int)(race.pos - cam) + 8), (float)(race.y - race.z), 1); burst_new = was; burst_x = bx; burst_y = by;
                }
                if (ex == 2) for (j = 0; j < 3; j++) if (!(race.o[i].got >> j & 1) && race.pos + 16 > race.o[i].pos + 60 + j * 30 && race.prev < race.o[i].pos + 60 + j * 30 && fabsf(race.z - (j == 1 ? 34 : 24)) < 10) {
                    race.o[i].got |= 1 << j; race.coins++; audio_sfx(SFX_COIN);
                }
            } else if (race.z <= 6 && d > -12 && race.prev - race.o[i].pos < 12) {      /* anywhere along this frame's way */
                if (kind == 2) { race.o[i].kind = 0; race.boost = t + 2.5f; audio_sfx(SFX_COIN); continue; }
                if (kind == 4) { race.o[i].kind = 0; race.boost = t + 1.5f; race.said = "TURBO!"; race.said_t = t; audio_sfx(SFX_POWER); continue; }
                if (kind == 5) { race.o[i].kind = 0; race.coins++; audio_sfx(SFX_COIN); continue; }
                if (t > race.bump + .7f) { race.bump = t + 1; race.v = 15; audio_sfx(SFX_BUMP); }
            }
        }
        if (kind == 2) {                        /* a present, ribbon and all */
            vfill(x + 3, x + 10, y - 2, y + 3, P_SNTA); vfill(x + 6, x + 7, y - 3, y + 3, P_STAR + 20); vfill(x + 3, x + 10, y, y + 1, P_STAR + 20);
        } else if (kind == 3) {                 /* a long ramp in red and yellow stripes, lamps along its lip */
            for (j = 0; j < 24; j++) { int h = j * 9 / 23; vfill(x + j, x + j + 1, y + 2 - h, y + 3, (j / 3) & 1 ? P_STAR + 20 : P_SNTA); gpx(x + j, y + 2 - h, P_SNOW + 11); }
            gpx(x + 23, y - 9, (int)(t * 4) & 1 ? P_STAR + 22 : P_STAR + 10); gpx(x, y + 3, (int)(t * 4) & 1 ? P_STAR + 10 : P_STAR + 22);
            if (ex == 1 && !race.o[i].got) ring(x + 100 + 8, y - 32, t);
            if (ex == 2) for (j = 0; j < 3; j++) if (!(race.o[i].got >> j & 1)) coin(x + 60 + j * 30 + 8, y - (j == 1 ? 34 : 24), t);
        } else if (kind == 4) {                 /* a turbo can: a green bottle with a gold flame on it */
            vfill(x + 4, x + 9, y - 6, y + 2, P_TREE + 24); vfill(x + 5, x + 8, y - 8, y - 6, P_SNOW + 9); vfill(x + 5, x + 8, y - 3, y, (int)(t * 8) & 1 ? P_STAR + 22 : P_STAR + 12);
        } else if (kind == 5) coin(x + 6, y - 2, t);
        else if (race_on == 1) car(x, y, 1, P_CITY + 4 + (i & 3));
        else if (i & 1) {                       /* a buoy, its lamp winking */
            vfill(x + 4, x + 9, y, y + 2, P_SNTA + 1); vfill(x + 5, x + 8, y - 3, y, P_SNTA); vfill(x + 6, x + 7, y - 6, y - 3, C_KERB);
            if ((int)(t * 3 + i) & 1) vfill(x + 5, x + 8, y - 7, y - 5, P_BAUBLE + 5);
        } else race_boat(x, y, P_CITY + 3, t, 0, 0, 3);    /* a tug moored in the way */
    }
    for (i = 0; i < RC_N; i++) {
        int col = race_on == 2 ? boat_col[(race.sel + 1 + i) % NBOAT] : paint[i], sty = (race.sel + 1 + i) % NBOAT;
        race.r[i].y += (race_ly(race.r[i].lane) - race.r[i].y) * (1 - expf(-dt * 8));
        if (t > race.r[i].bump || ((int)(t * 12) & 1)) race_one(110 + (int)(race.r[i].pos - cam), (int)race.r[i].y, col, t, race.r[i].v, 0, race.r[i].z, -.15f, sty);
    }
    x = 110 + (int)(race.pos - cam);
    if (race.z > 0) for (i = 0; i < 6; i++) gpx(x - 2 - i * 3 - (int)(t * 40) % 3, (int)(race.y - race.z) - 1 + (i & 1), P_STAR + 12 + i * 2);     /* a sparkle trail in the air */
    if (t - race.splash_t < .45f) {             /* landing: spray, flung up and falling */
        float s = t - race.splash_t; int sx = 110 + (int)(race.splash_x - cam);
        for (i = 0; i < 10; i++) gpx(sx + i * 2 - 2 + (int)(s * (i - 5) * 30), (int)race.y + 2 - (int)((90 - 260 * s) * s * (1 + (i & 3) * .3f)), P_SNOW + 9 + (i & 1) * 2);
    }
    if (race_on == 2 && race.z > 0 && t - race.air_t > .2f && ((int)race.air_t & 1)) leap(x - 20, (int)race.y + 6, (t - race.air_t - .2f) * 1.4f, 0);    /* a fish jumps alongside, now and then */
    if ((t > race.bump || ((int)(t * 12) & 1)) && race.via != 1) race_one(x, (int)(race.y + .5f), race_on == 2 ? boat_col[race.sel] : P_SNTA, t, race.v, 1, race.z, race.tilt, race.sel);
    if (t < race.boost || (race_on == 2 && sp && race.fuel > 0 && race.z <= 0)) for (i = 0; i < 4; i++) { int a = x - 6 - i * 5 - ((int)(t * 30) & 3); vfill(a, a + 3, (int)race.y + 1, (int)race.y + 2, P_STAR + 12 + i * 3); }
}

static void __attribute__((noinline, optimize("Os"))) race_text(float t)
{
    static const char *const nth[4] = {"1ST", "2ND", "3RD", "4TH"};
    static const char *const how[2][4] = {{"RIGHT: GO FAST   LEFT: SLOW DOWN", "UP AND DOWN: CHANGE LANE", "PRESENTS MAKE YOU ZOOM!", ""},
                                          {"RIGHT: GO   SPACE: TURBO", "UP AND DOWN: CHANGE LANE", "IN THE AIR: Z DOES A ROLL", "COINS, CANS AND FIRE RINGS!"}};
    char line[56];
    int i, k = 1;
    if (race.st == 0) {
        static const char *const word[3] = {"SPEED", "GRIP", "TURBO"};
        int b = race.sel, v[3]; v[0] = boat_top[b] - 96; v[1] = boat_acc[b] - 14; v[2] = 16 - boat_hot[b];
        small_text(TW / 2 - 64, 70, "CHOOSE YOUR BOAT", P_STAR + 20);
        small_text(TW / 2 - (int)strlen(boat_name[b]) * 4, 196, boat_name[b], P_SNOW + 11);
        for (i = 0; i < 3; i++) { small_text(120, 214 + i * 11, word[i], P_SNOW + 9); vfill(170, 170 + v[i] * 4, 216 + i * 11, 221 + i * 11, boat_col[b]); }
        small_text(TW / 2 - 88, 110, "LEFT/RIGHT, THEN SPACE", P_SNOW + 11);
        return;
    }
    for (i = 0; i < RC_N; i++) { int x = 100 + (int)(race.r[i].pos * 200 / race.len); if (race.r[i].pos > race.pos) k++; if (x < 300) vfill(x, x + 2, 22, 24, P_SNOW + 6); }
    vfill(100, 302, 25, 26, P_SNOW + 5); vfill(300, 302, 19, 25, P_SNOW + 11);
    i = 100 + (int)(race.pos * 200 / race.len); if (i > 300) i = 300; vfill(i, i + 3, 21, 25, race_on == 2 ? boat_col[race.sel] : P_SNTA);
    if (race_on == 2) {                         /* the coins */
        sprintf(line, "COINS %d", race.coins); small_text(TW - 8 - (int)strlen(line) * 8, 32, line, P_STAR + 20);
    }
    if (race.said && t - race.said_t < 1.6f) small_text(TW / 2 - (int)strlen(race.said) * 4, race.st == 3 ? 150 : 140, race.said, P_STAR + 22);
    sprintf(line, "%s RACE %d OF %d   %s   [%c] QUIT", race_on == 1 ? "CAR" : "BOAT", race.heat + 1, RC_HEATS, nth[race.st == 3 ? race.place - 1 : k - 1], race_on == 1 ? 'D' : 'B');
    small_text(TW / 2 - (int)strlen(line) * 4, 8, line, P_SNOW + 11);
    if (race.st == 1) {
        static const char *const cnt[3] = {"3", "2", "1"};
        k = (int)(t - race.t0); if (k > 2) k = 2;
        for (i = 0; i < 4; i++) small_text(TW / 2 - (int)strlen(how[race_on - 1][i]) * 4, 60 + i * 13, how[race_on - 1][i], P_SNOW + 11);
        small_text(TW / 2 - 4, 120, cnt[k], P_STAR + 20);
    } else if (race.st == 2 && t - race.t0 < 4.2f) small_text(TW / 2 - 12, 120, "GO!", P_STAR + 22);
    else if (race.st == 3 && ((int)(t * 6) & 1)) {
        if (race.heat == RC_HEATS - 1 && t - race.end_t > 3) sprintf(line, "YOU WON %d OF %d RACES!", race.wins, RC_HEATS);
        else sprintf(line, race.place == 1 ? "YOU WIN!" : "YOU CAME %s!", nth[race.place - 1]);
        small_text(TW / 2 - (int)strlen(line) * 4, 120, line, race.place == 1 ? P_STAR + 20 : P_SNTA + 6);
    }
}
