/* [D] and [B] on the intro: a car race along Alaskan Way and a boat race across the bay, three heats
 * each against three others.  Right goes, Left slows, Up and Down change lane; left alone it still
 * cruises, so a small child gets to the flag.  Presents give a burst of speed; traffic costs a moment.
 * The boat race plays like Excitebike: four lanes, a choice of boat first, Space for turbo (watch the
 * engine's temperature, or it stalls), and ramps to jump: Up and Down tip the nose in the air, and a
 * level landing gives a boost where a bad one makes a splash.  The first heat is clear water with ramps
 * and presents; buoys and moored boats come in later.  The camera keeps up with the racer (game_want),
 * so the town goes by at its speed.  All drawn here from the title's colours: no pictures, no samples. */
#define RC_N 3
#define RC_OBS 10
#define RC_HEATS 3
#define NBOAT 4
static struct {
    int st, heat, lane, wins, place, held, sel, menu_held;    /* st: 0 choosing a boat, 1 counting down, 2 racing, 3 over the line */
    float t0, pos, v, y, off0, bump, boost, end_t, spawn, len, z, vz, tilt, temp, stall;
    struct { float pos, v, y, bump, z, vz; int lane; } r[RC_N];
    struct { float pos; int lane, kind; } o[RC_OBS];    /* 1 in the way, 2 a present, 3 a ramp */
} race;
static int race_key, race_go;
static const char *const boat_name[NBOAT] = {"CANDY CANE", "HOLLY", "JINGLE", "SNOWFLAKE"};
static const unsigned char boat_col[NBOAT] = {P_SNTA, P_STAR + 11, P_TREE + 24, P_SNOW + 10};
static const unsigned char boat_top[NBOAT] = {118, 110, 126, 104}, boat_acc[NBOAT] = {24, 32, 20, 36}, boat_hot[NBOAT] = {10, 8, 13, 6};

static int race_ly(int lane) { return race_on == 1 ? CITY_Y + 1 + lane * 4 : SEA_Y + 16 + lane * 7; }
#define RC_LANES (race_on == 1 ? 2 : 4)
static int race_menu(void) { return race_on == 2 && race.st == 0; }
/* the tune for now: the car race's own round, or the boat race's chooser, then a Mario Kart tune a heat */
static int race_music(void) { return race_on == 1 ? 1 : race.st == 0 ? 5 : 6 + race.heat; }

static void race_spawn(int i, float cam)
{
    int r = (int)(light_rand() % 12);
    race.spawn += 70 + (int)(light_rand() % 90) - race.heat * 6;
    if (race.spawn < cam + TW - 90) race.spawn = cam + TW - 90;
    race.o[i].pos = race.spawn; race.o[i].lane = (int)(light_rand() % RC_LANES);
    if (race.spawn > race.len - 120) race.o[i].kind = 0;
    else if (race_on == 1) race.o[i].kind = r % 4 ? 1 : 2;
    else race.o[i].kind = r < 3 ? 3 : r < 3 + race.heat * 3 ? 1 : r < 8 ? 2 : race.heat ? 1 : 0;     /* ramps always; buoys and moored boats from heat two */
}
static void __attribute__((noinline, optimize("Os"))) race_heat(float t)
{
    int i;
    race.st = 1; race.t0 = t; race.pos = race.v = race.bump = race.boost = race.z = race.vz = race.tilt = race.temp = race.stall = 0; race.lane = 1;
    race.y = race_ly(1); race.len = 4200 + race.heat * 700; race.spawn = 150;
    for (i = 0; i < RC_N; i++) { race.r[i].pos = 20 + i * 20; race.r[i].v = race.r[i].bump = race.r[i].z = race.r[i].vz = 0; race.r[i].lane = (i + 2) % RC_LANES; race.r[i].y = race_ly(race.r[i].lane); }
    for (i = 0; i < RC_OBS; i++) race_spawn(i, 0);
    if (race_on == 2) resc_tune = 1;            /* this heat's own tune */
}

/* Four boats, shaped by what they are good at, each drawn a column at a time so the bow can tip in the air:
     0 CANDY CANE  an all-round runabout, red and white striped down its hull, a pennant aft
     1 HOLLY       short, wide and steady (the most grip of the quick ones): deep hull, a round cabin, holly on it
     2 JINGLE      the fastest: long, low and pointed, a raked windscreen, a gold flash, no cabin to slow it
     3 SNOWFLAKE   a sturdy little tug, slow but the coolest engine: high bow, tall wheelhouse, a snowflake, a stack */
static void __attribute__((noinline, optimize("Os"))) race_boat(int x, int y, int body, float t, float v, float tilt, int st)
{
    static const unsigned char len[4] = {18, 15, 21, 16}, deep[4] = {2, 3, 1, 3}, cab0[4] = {5, 4, 8, 5}, cab1[4] = {11, 11, 11, 12}, cabh[4] = {3, 3, 1, 5};
    int L = len[st & 3], c, k, b = tilt == 0 ? (int)(sinf(t * 5 + x * .1f) * .8f) : 0;
    for (c = 0; c < L; c++) {
        int yy = y + b + (int)(-(c - L / 2) * tilt * .6f), X = x + c, bow = L - 1 - c, d = deep[st & 3];
        int top = st == 3 && bow < 4 ? yy - (4 - bow) / 2 : yy;          /* the tug's bow rises */
        if (bow < 3) d = d > bow ? bow : d;                              /* the hull comes to a point */
        if (st == 2 && bow < 6) d = 0;
        for (k = top; k <= yy + d; k++) gpx(X, k, st == 0 && ((c >> 1) & 1) && k > top ? P_SNOW + 11 : body);
        if (c > 0 && bow > 1) gpx(X, yy + d + 1, P_CITY + 1);            /* the waterline */
        if (c >= cab0[st & 3] && c < cab1[st & 3]) for (k = 1; k <= cabh[st & 3]; k++) {
            int win = st == 2 ? P_WIN + 6 : (c - cab0[st & 3]) % 3 && k == cabh[st & 3] - 1 ? P_WIN + 5 : P_SNOW + 9;
            if (st == 1 && k == cabh[1] && (c == cab0[1] || c == cab1[1] - 1)) continue;        /* a rounded roof */
            gpx(X, yy - k, win);
        }
        if (st == 2 && c >= 2 && c < 15) gpx(X, yy, P_STAR + 22);         /* the gold flash */
    }
    switch (st & 3) {
    case 0: for (k = 1; k <= 4; k++) gpx(x + 1, y + b - k, C_KERB); gpx(x + 2, y + b - 4, P_SNTA); gpx(x + 3, y + b - 4, P_SNTA); gpx(x + 2, y + b - 3, P_SNOW + 11); break;
    case 1: gpx(x + 6, y + b - 2, P_TREE + 24); gpx(x + 7, y + b - 2, P_TREE + 26); gpx(x + 8, y + b - 1, P_SNTA); break;     /* holly leaves and a berry */
    case 2: gpx(x + 1, y + b - 1, P_CITY + 4); if (v > 60) gpx(x - 1, y + b - 1, P_STAR + 12); break;                        /* an exhaust, glowing at speed */
    default:
        gpx(x + 8, y + b - 3, P_SNOW + 11); gpx(x + 7, y + b - 3, P_SNOW + 7); gpx(x + 9, y + b - 3, P_SNOW + 7); gpx(x + 8, y + b - 2, P_SNOW + 7); gpx(x + 8, y + b - 4, P_SNOW + 7);
        for (k = 6; k <= 8; k++) gpx(x + 3, y + b - k, P_SNTA); gpx(x + 3, y + b - 9, C_KERB);                              /* its stack */
    }
    if (v > 20 && tilt == 0) for (k = 0; k < 5; k++) { int a = x - 3 - k * 4 - ((int)(t * 20) & 3); vfill(a, a + 3, y + 2 + (k & 1), y + 3 + (k & 1), P_SEA + (k < 2 ? 4 : 3)); }
}
static void race_one(int x, int y, int body, float t, float v, int me, float z, float tilt, int st)
{
    if (x < -30 || x > TW + 10) return;
    if (race_on == 1) { car(x, y, 1, body); if (me) vfill(x + 5, x + 7, y - 2, y - 1, P_STAR + 20); }
    else {
        if (z > 0) vfill(x + 2, x + 15, y + 2, y + 3, P_SEA + 0);          /* its shadow on the water */
        race_boat(x, y - (int)z, body, t, v, z > 0 ? tilt : 0, st);
        if (z <= 0 && z > -1) {}
    }
    if (me) { int k, a = x + 6, b = y - (int)z - (race_on == 1 ? 6 : 8) - ((int)(t * 4) & 1); for (k = 0; k < 3; k++) vfill(a - 2 + k, a + 3 - k, b + k, b + k + 1, P_STAR + 22); }    /* this one is you */
}

static void __attribute__((noinline, optimize("Os"))) race_step(float t, float dt, float off)
{
    static const unsigned char paint[RC_N] = {P_TREE + 24, P_BAUBLE + 2 * 6 + 3, P_STAR + 16};
    int i, j, x, y, up, dn, sp = key_state[SC_SPACE];
    float cam, q;
    if (dt > .08f) dt = .08f;
    if (race_key) {
        int k = race_key; race_key = 0;
        if (race_on) { race_on = 0; game_want = -1; }
        else if (!camera.phase && !camera.plan && !pan_y && !resc.game) {
            race_on = k; memset(&race, 0, sizeof race); race.menu_held = 1;
            if (k == 1) race_heat(t); else race.st = 0;
            aim_on = 0; opts = 0; resc_tune = 1;
        }
    }
    if (!race_on) return;
    if (race.st == 0) {                         /* choosing a boat */
        int ax = key_state[SC_RIGHT] - key_state[SC_LEFT];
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
    if (race.st >= 2) {
        int b = race_on == 2 ? race.sel : 0;
        float top = race_on == 2 ? boat_top[b] : 118, want;
        int ax = key_state[SC_RIGHT] - key_state[SC_LEFT], turbo = race_on == 2 && sp && t > race.stall && race.st == 2;
        if (turbo) { top *= 1.35f; race.temp += dt * .045f * boat_hot[b]; if (race.temp >= 1) { race.stall = t + 2.5f; race.temp = .7f; audio_sfx(SFX_BUMP); } }
        else if ((race.temp -= dt * .28f) < 0) race.temp = 0;
        if (t < race.boost) top *= 1.45f;
        if (t < race.bump || t < race.stall) top = 40;
        want = race.st == 3 ? 50 : ax > 0 || turbo ? top : ax < 0 ? 25 : top * .55f;
        race.v += (want - race.v) * (1 - expf(-dt * (race_on == 2 ? boat_acc[b] * .1f : 2.4f)));
        race.pos += race.v * dt;
        up = key_state[SC_UP]; dn = key_state[SC_DOWN];
        if (race.z > 0) {                       /* in the air: tip the nose, and come down */
            race.tilt += ((up ? 1.6f : dn ? -1.6f : 0) + .4f) * dt;
            race.vz -= 260 * dt; race.z += race.vz * dt;
            if (race.z <= 0) {
                race.z = 0;
                if (fabsf(race.tilt) < .55f) { race.boost = t + 1.2f; audio_sfx(SFX_COIN); }
                else { race.bump = t + 1; race.v = 15; audio_sfx(SFX_BUMP); }
                race.tilt = 0;
            }
        } else {
            if (up && !(race.held & 1) && race.lane > 0) race.lane--;
            if (dn && !(race.held & 2) && race.lane < RC_LANES - 1) race.lane++;
        }
        race.held = (up != 0) | (dn != 0) << 1;
        q = race.v + (race.pos - cam) * 1.2f; game_want = q < 0 ? 0 : q;
        for (i = 0; i < RC_N; i++) {
            want = t < race.r[i].bump ? 40 : 84 + race.heat * 9 + i * 7 + 10 * sinf(t * .5f + i * 2);
            race.r[i].v += (want - race.r[i].v) * (1 - expf(-dt * 2));
            race.r[i].pos += race.r[i].v * dt;
            if (race.r[i].z > 0 || race.r[i].vz > 0) { race.r[i].vz -= 260 * dt; race.r[i].z += race.r[i].vz * dt; if (race.r[i].z < 0) race.r[i].z = race.r[i].vz = 0; }
            for (j = 0; j < RC_OBS; j++) if (race.o[j].lane == race.r[i].lane && race.r[i].z <= 0) {
                float d = race.o[j].pos - race.r[i].pos;
                if (race.o[j].kind == 3 && d > -4 && d < 4) race.r[i].vz = race.r[i].v * .8f;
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
        }
        if (race.st == 3 && t - race.end_t > 6) {
            if (++race.heat < RC_HEATS) race_heat(t);
            else { race_on = 0; game_want = -1; return; }
        }
    }
    race.y += (race_ly(race.lane) - race.y) * (1 - expf(-dt * 12));

    /* ---- the line, what is in the way, and the four of them ---- */
    y = race_on == 1 ? CITY_Y + 2 : SEA_Y + 11;
    for (j = 0; j < 2; j++) {
        x = 110 + (int)((j ? race.len : -4) - cam);
        if (x > -8 && x < TW) for (i = y; i < (race_on == 1 ? CITY_Y + 9 : TH); i++) { vfill(x, x + 2, i, i + 1, (i & 1) ? P_SNOW + 11 : 0); vfill(x + 2, x + 4, i, i + 1, (i & 1) ? 0 : P_SNOW + 11); }
    }
    for (i = 0; i < RC_OBS; i++) {
        int kind = race.o[i].kind;
        if (kind == 1 && race_on == 1 && race.st >= 2) race.o[i].pos += 30 * dt;          /* traffic, going the same way but slowly */
        x = 110 + (int)(race.o[i].pos - cam); y = race_ly(race.o[i].lane);
        if (x < -40) { race_spawn(i, cam); continue; }
        if (!kind || x > TW + 10) continue;
        if (race.st == 2 && race.o[i].lane == race.lane && race.z <= 0 && fabsf(race.o[i].pos - race.pos) < 12) {
            if (kind == 2) { race.o[i].kind = 0; race.boost = t + 2.5f; audio_sfx(SFX_COIN); continue; }
            if (kind == 3) { if (race.v > 30 && fabsf(race.o[i].pos + 6 - race.pos) < 5) { race.vz = race.v * .9f + 20; race.z = .1f; race.tilt = 0; audio_sfx(SFX_WHOOSH); } }
            else if (t > race.bump + .7f) { race.bump = t + 1; race.v = 15; audio_sfx(SFX_BUMP); }
        }
        if (kind == 2) {                        /* a present, ribbon and all */
            vfill(x + 3, x + 10, y - 2, y + 3, P_SNTA); vfill(x + 6, x + 7, y - 3, y + 3, P_STAR + 20); vfill(x + 3, x + 10, y, y + 1, P_STAR + 20);
        } else if (kind == 3) {                 /* a ramp: timber, rising to the right, a lamp on its lip */
            for (j = 0; j < 14; j++) { int h = j * 7 / 13; vfill(x + j, x + j + 1, y + 2 - h, y + 3, C_WALL); gpx(x + j, y + 2 - h, C_KERB); }
            gpx(x + 13, y - 6, (int)(t * 4) & 1 ? P_STAR + 22 : P_STAR + 10);
        } else if (race_on == 1) car(x, y, 1, P_CITY + 4 + (i & 3));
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
    if (t > race.bump || ((int)(t * 12) & 1)) race_one(110 + (int)(race.pos - cam), (int)(race.y + .5f), race_on == 2 ? boat_col[race.sel] : P_SNTA, t, race.v, 1, race.z, race.tilt, race.sel);
    if (t < race.boost || (race_on == 2 && sp && t > race.stall && race.z <= 0)) for (i = 0; i < 4; i++) { x = 104 + (int)(race.pos - cam) - i * 5 - ((int)(t * 30) & 3); vfill(x, x + 3, (int)race.y + 1, (int)race.y + 2, P_STAR + 12 + i * 3); }
}

static void __attribute__((noinline, optimize("Os"))) race_text(float t)
{
    static const char *const nth[4] = {"1ST", "2ND", "3RD", "4TH"};
    static const char *const how[2][4] = {{"RIGHT: GO FAST   LEFT: SLOW DOWN", "UP AND DOWN: CHANGE LANE", "PRESENTS MAKE YOU ZOOM!", ""},
                                          {"RIGHT: GO   SPACE: TURBO (MIND THE HEAT)", "UP AND DOWN: CHANGE LANE", "RAMPS: UP/DOWN TIP THE NOSE IN THE AIR", "LAND LEVEL FOR A BOOST!"}};
    char line[56];
    int i, k = 1;
    if (race.st == 0) {
        static const char *const word[3] = {"SPEED", "GRIP", "TURBO"};
        int b = race.sel, v[3]; v[0] = boat_top[b] - 96; v[1] = boat_acc[b] - 14; v[2] = 16 - boat_hot[b];
        small_text(TW / 2 - 64, 70, "CHOOSE YOUR BOAT", P_STAR + 20);
        small_text(TW / 2 - (int)strlen(boat_name[b]) * 4, 196, boat_name[b], P_SNOW + 11);
        for (i = 0; i < 3; i++) { small_text(120, 214 + i * 11, word[i], P_SNOW + 9); vfill(170, 170 + v[i] * 4, 216 + i * 11, 221 + i * 11, boat_col[b]); }
        small_text(TW / 2 - 116, 110, "LEFT/RIGHT, THEN SPACE", P_SNOW + 11);
        return;
    }
    for (i = 0; i < RC_N; i++) { int x = 100 + (int)(race.r[i].pos * 200 / race.len); if (race.r[i].pos > race.pos) k++; if (x < 300) vfill(x, x + 2, 22, 24, P_SNOW + 6); }
    vfill(100, 302, 25, 26, P_SNOW + 5); vfill(300, 302, 19, 25, P_SNOW + 11);
    i = 100 + (int)(race.pos * 200 / race.len); if (i > 300) i = 300; vfill(i, i + 3, 21, 25, race_on == 2 ? boat_col[race.sel] : P_SNTA);
    if (race_on == 2) {                         /* the engine's temperature, as in Excitebike */
        small_text(8, 32, "HEAT", P_SNOW + 9);
        vfill(44, 104, 34, 39, P_CITY + 1); vfill(44, 44 + (int)(race.temp * 60), 34, 39, race.temp > .75f ? P_SNTA : P_STAR + 16);
        if (t < race.stall && ((int)(t * 6) & 1)) small_text(112, 32, "TOO HOT!", P_SNTA + 6);
    }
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
