/* [D] and [B] on the intro: a car race along Alaskan Way and a boat race across the bay, three heats
 * each against three others.  Right goes, Left slows, Up and Down change lane; left alone it still
 * cruises, so a small child gets to the flag.  Presents give a burst of speed; traffic, buoys and ice
 * cost a moment.  The camera keeps up with the racer (game_want), so the town goes by at its speed and
 * nothing is moved by hand.  All drawn here from the title's colours: no pictures, no samples. */
#define RC_N 3
#define RC_OBS 8
#define RC_HEATS 3
static struct {
    int st, heat, lane, wins, place, held;      /* st: 1 counting down, 2 racing, 3 over the line */
    float t0, pos, v, y, off0, bump, boost, end_t, spawn, len;
    struct { float pos, v, y, bump; int lane; } r[RC_N];
    struct { float pos; int lane, kind; } o[RC_OBS];    /* 1 in the way, 2 a present */
} race;
static int race_key;

static int race_ly(int lane) { return race_on == 1 ? CITY_Y + 1 + lane * 4 : SEA_Y + 22 + lane * 8; }
#define RC_LANES (race_on == 1 ? 2 : 3)

static void race_spawn(int i, float cam)
{
    race.spawn += 70 + (int)(light_rand() % 90) - race.heat * 6;
    if (race.spawn < cam + TW - 90) race.spawn = cam + TW - 90;
    race.o[i].pos = race.spawn; race.o[i].lane = (int)(light_rand() % RC_LANES);
    race.o[i].kind = race.spawn > race.len - 120 ? 0 : light_rand() % 4 ? 1 : 2;
}
static void __attribute__((noinline, optimize("Os"))) race_heat(float t)
{
    int i;
    race.st = 1; race.t0 = t; race.pos = race.v = race.bump = race.boost = 0; race.lane = 1;
    race.y = race_ly(1); race.len = 4200 + race.heat * 700; race.spawn = 150;
    for (i = 0; i < RC_N; i++) { race.r[i].pos = 20 + i * 20; race.r[i].v = race.r[i].bump = 0; race.r[i].lane = i % RC_LANES; race.r[i].y = race_ly(race.r[i].lane); }
    for (i = 0; i < RC_OBS; i++) race_spawn(i, 0);
}

static void __attribute__((noinline, optimize("Os"))) race_boat(int x, int y, int body, float t, float v)
{
    int k, b = (int)(sinf(t * 5 + x * .1f) * .8f);
    y += b;
    vfill(x, x + 15, y, y + 2, body); vfill(x + 15, x + 18, y, y + 1, body); vfill(x + 1, x + 14, y + 2, y + 3, P_CITY + 1);
    vfill(x + 5, x + 11, y - 3, y, P_SNOW + 9); vfill(x + 8, x + 11, y - 2, y, P_WIN + 5);
    vfill(x + 1, x + 2, y - 4, y, C_KERB); vfill(x + 2, x + 5, y - 4, y - 2, P_SNTA);
    if (v > 20) for (k = 0; k < 5; k++) { int a = x - 3 - k * 4 - ((int)(t * 20) & 3); vfill(a, a + 3, y + 2 + (k & 1), y + 3 + (k & 1), P_SEA + (k < 2 ? 4 : 3)); }
}
static void race_one(int x, int y, int body, float t, float v, int me)
{
    if (x < -30 || x > TW + 10) return;
    if (race_on == 1) { car(x, y, 1, body); if (me) vfill(x + 5, x + 7, y - 2, y - 1, P_STAR + 20); }
    else race_boat(x, y, body, t, v);
    if (me) { int k, a = x + 6, b = y - (race_on == 1 ? 6 : 8) - ((int)(t * 4) & 1); for (k = 0; k < 3; k++) vfill(a - 2 + k, a + 3 - k, b + k, b + k + 1, P_STAR + 22); }    /* this one is you */
}

static void __attribute__((noinline, optimize("Os"))) race_step(float t, float dt, float off)
{
    static const unsigned char paint[RC_N] = {P_TREE + 24, P_BAUBLE + 2 * 6 + 3, P_STAR + 16};
    int i, j, x, y, up, dn;
    float cam, q;
    if (dt > .08f) dt = .08f;
    if (race_key) {
        int k = race_key; race_key = 0;
        if (race_on) { race_on = 0; game_want = -1; }
        else if (!camera.phase && !camera.plan && !pan_y && !resc.game) {
            race_on = k; memset(&race, 0, sizeof race); race_heat(t);
            aim_on = 0; opts = 0; resc_tune = 1;
        }
    }
    if (!race_on) return;
    if (race.st == 1) {
        race.off0 = off; game_want = 0;
        j = (int)(t - race.t0); i = (int)(t - dt - race.t0);
        if (j != i) audio_sfx(j < 3 ? SFX_TING : SFX_POWER);
        if (j >= 3) race.st = 2;
    }
    cam = off - race.off0;
    if (race.st >= 2) {
        float top = t < race.boost ? 172 : 118, want;
        int ax = key_state[SC_RIGHT] - key_state[SC_LEFT];
        if (t < race.bump) top = 45;
        want = race.st == 3 ? 50 : ax > 0 ? top : ax < 0 ? 25 : top * .55f;
        race.v += (want - race.v) * (1 - expf(-dt * 2.4f));
        race.pos += race.v * dt;
        up = key_state[SC_UP]; dn = key_state[SC_DOWN];
        if (up && !(race.held & 1) && race.lane > 0) race.lane--;
        if (dn && !(race.held & 2) && race.lane < RC_LANES - 1) race.lane++;
        race.held = (up != 0) | (dn != 0) << 1;
        q = race.v + (race.pos - cam) * 1.2f; game_want = q < 0 ? 0 : q;
        for (i = 0; i < RC_N; i++) {
            want = t < race.r[i].bump ? 40 : 84 + race.heat * 9 + i * 7 + 10 * sinf(t * .5f + i * 2);
            race.r[i].v += (want - race.r[i].v) * (1 - expf(-dt * 2));
            race.r[i].pos += race.r[i].v * dt;
            for (j = 0; j < RC_OBS; j++) if (race.o[j].kind == 1 && race.o[j].lane == race.r[i].lane && t > race.r[i].bump + .5f) {
                float d = race.o[j].pos - race.r[i].pos;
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
    y = race_on == 1 ? CITY_Y + 2 : SEA_Y + 15;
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
        if (race.st == 2 && race.o[i].lane == race.lane && fabsf(race.o[i].pos - race.pos) < 12) {
            if (kind == 2) { race.o[i].kind = 0; race.boost = t + 2.5f; audio_sfx(SFX_COIN); continue; }
            if (t > race.bump + .7f) { race.bump = t + 1; race.v = 15; audio_sfx(SFX_BUMP); }
        }
        if (kind == 2) {                        /* a present, ribbon and all */
            vfill(x + 3, x + 10, y - 2, y + 3, P_SNTA); vfill(x + 6, x + 7, y - 3, y + 3, P_STAR + 20); vfill(x + 3, x + 10, y, y + 1, P_STAR + 20);
        } else if (race_on == 1) car(x, y, 1, P_CITY + 4 + (i & 3));
        else if (i & 1) {                       /* a buoy, its lamp winking */
            vfill(x + 4, x + 9, y, y + 2, P_SNTA + 1); vfill(x + 5, x + 8, y - 3, y, P_SNTA); vfill(x + 6, x + 7, y - 6, y - 3, C_KERB);
            if ((int)(t * 3 + i) & 1) vfill(x + 5, x + 8, y - 7, y - 5, P_BAUBLE + 5);
        } else { vfill(x, x + 13, y, y + 2, P_SNOW + 7); vfill(x + 2, x + 10, y - 2, y, P_SNOW + 10); vfill(x + 4, x + 7, y - 3, y - 2, P_SNOW + 11); vfill(x + 1, x + 12, y + 2, y + 3, P_SEA + 3); }
    }
    for (i = 0; i < RC_N; i++) {
        race.r[i].y += (race_ly(race.r[i].lane) - race.r[i].y) * (1 - expf(-dt * 8));
        if (t > race.r[i].bump || ((int)(t * 12) & 1)) race_one(110 + (int)(race.r[i].pos - cam), (int)race.r[i].y, paint[i], t, race.r[i].v, 0);
    }
    if (t > race.bump || ((int)(t * 12) & 1)) race_one(110 + (int)(race.pos - cam), (int)(race.y + .5f), P_SNTA, t, race.v, 1);
    if (t < race.boost) for (i = 0; i < 4; i++) { x = 104 + (int)(race.pos - cam) - i * 5 - ((int)(t * 30) & 3); vfill(x, x + 3, (int)race.y + 1, (int)race.y + 2, P_STAR + 12 + i * 3); }
}

static void __attribute__((noinline, optimize("Os"))) race_text(float t)
{
    static const char *const nth[4] = {"1ST", "2ND", "3RD", "4TH"};
    static const char *const how[3] = {"RIGHT: GO FAST   LEFT: SLOW DOWN", "UP AND DOWN: CHANGE LANE", "PRESENTS MAKE YOU ZOOM!"};
    char line[56];
    int i, k = 1;
    for (i = 0; i < RC_N; i++) { int x = 100 + (int)(race.r[i].pos * 200 / race.len); if (race.r[i].pos > race.pos) k++; if (x < 300) vfill(x, x + 2, 22, 24, P_SNOW + 6); }
    vfill(100, 302, 25, 26, P_SNOW + 5); vfill(300, 302, 19, 25, P_SNOW + 11);
    i = 100 + (int)(race.pos * 200 / race.len); if (i > 300) i = 300; vfill(i, i + 3, 21, 25, P_SNTA);
    sprintf(line, "%s RACE %d OF %d   %s   [%c] QUIT", race_on == 1 ? "CAR" : "BOAT", race.heat + 1, RC_HEATS, nth[race.st == 3 ? race.place - 1 : k - 1], race_on == 1 ? 'D' : 'B');
    small_text(TW / 2 - (int)strlen(line) * 4, 8, line, P_SNOW + 11);
    if (race.st == 1) {
        static const char *const cnt[3] = {"3", "2", "1"};
        k = (int)(t - race.t0); if (k > 2) k = 2;
        for (i = 0; i < 3; i++) small_text(TW / 2 - (int)strlen(how[i]) * 4, 60 + i * 13, how[i], P_SNOW + 11);
        small_text(TW / 2 - 4, 120, cnt[k], P_STAR + 20);
    } else if (race.st == 2 && t - race.t0 < 4.2f) small_text(TW / 2 - 12, 120, "GO!", P_STAR + 22);
    else if (race.st == 3 && ((int)(t * 6) & 1)) {
        if (race.heat == RC_HEATS - 1 && t - race.end_t > 3) sprintf(line, "YOU WON %d OF %d RACES!", race.wins, RC_HEATS);
        else sprintf(line, race.place == 1 ? "YOU WIN!" : "YOU CAME %s!", nth[race.place - 1]);
        small_text(TW / 2 - (int)strlen(line) * 4, 120, line, race.place == 1 ? P_STAR + 20 : P_SNTA + 6);
    }
}
