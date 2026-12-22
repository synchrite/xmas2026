/* The screen saver plays the games itself, by turns (owner, 21 Dec): the car race, aiming fireworks, Katmai
 * saving Christmas, the boat race and the saucer rescue, each for a while with a quiet look at the town
 * between.  The racers and the saucer have their own pilots (race_pilot, resc_autopilot); Katmai's and the
 * rocket aimer's are here.  The music is the saver's own round throughout: the games' tunes are not asked for.
 * Any key or the mouse still ends the saver, and with it whatever game was being played. */

/* Katmai: to the nearest thing lying about, to the pier with what she carries, then over each hiding reindeer
   with a cookie.  When nothing is in sight she flies right, and the town comes round (it repeats). */
static void __attribute__((noinline, optimize("Os"))) kat_autopilot(float t, float off, int *ax, int *ay, int *sp)
{
    int i, g, x, y, how, nx, ny, carried = 0, lying = 0;
    float tx = TW + 40, ty = 70, bd = 1e9f, wx, wy;
    *sp = 0;
    if (kat.st == 1) {
        for (i = 0; i < NITEM; i++) {
            carried += kat.it[i].st == 1;
            if (kat.it[i].st) continue;
            lying++;
            if (!item_at(i, off, t, &nx, &ny) && nx > 8 && nx < TW - 8) {
                float d = fabsf(nx - kat.x) + fabsf(ny - kat.y) * .5f;
                if (d < bd) { bd = d; tx = (float)nx; ty = (float)ny - 6; }
            }
        }
        if (carried && (!lying || carried >= 3 || bd > 1e8f)) {         /* to the pier with them */
            int d = pier_sx(off) + 37;
            tx = d > 10 && d < TW - 10 ? (float)d : TW + 40; ty = SEA_Y - 28;
        }
    } else if (kat.st == 2) {
        for (g = 1; g <= NDEER; g++) if (team.st[g] == 2 && deer_at(g, off, &x, &y, &how) && x > 8 && x < TW - 8 && fabsf(x - kat.x) < bd) {
            bd = fabsf(x - kat.x); tx = (float)x; ty = (float)y - 40;
        }
        if (ty < 14) ty = 14;
        *sp = bd < 1e8f && fabsf(kat.x - tx) < 9 && kat.y < ty + 14;
    }
    wx = (tx - kat.x) * 2.5f; wy = (ty - kat.y) * 2.5f;
    if (wx > 150) wx = 150; if (wx < -150) wx = -150; if (wy > 120) wy = 120; if (wy < -120) wy = -120;
    *ax = wx - kat.vx > 14 ? 1 : wx - kat.vx < -14 ? -1 : 0;
    *ay = wy - kat.vy > 14 ? 1 : wy - kat.vy < -14 ? -1 : 0;
}

/* Rockets by themselves: at a reindeer of the team (leading it, as it flies), the airliner or the moon */
static void __attribute__((noinline, optimize("Os"))) aim_pilot(float t)
{
    static float next;
    int k = (int)(light_rand() % 6);
    if (t < next || aim_fire) return;
    next = t + 1.2f + (light_rand() % 10) * .1f;
    if (k < 4 && santa_at[0] > 60 && santa_at[0] < TW - 20 && !team.crash) {
        int g, i;
        for (g = 1; g <= NDEER && team.st[g]; g++);
        if (g > NDEER) g = NDEER;
        i = g - 1;
        aim_x = santa_at[0] - (24 + (i / 2) * 22 + (i & 1 ? 11 : 0) + (g == 6 ? 8 : 0) + 9) - 25;
        aim_y = santa_at[1] - 6 + (i & 1 ? 2 : -2);
    } else if (k == 4 && plane_at[0] > 30 && plane_at[0] < TW) { aim_x = plane_at[0] - 10; aim_y = plane_at[1]; }
    else if (k == 5 && moon_at[0] > 0 && moon_at[0] < TW) { aim_x = moon_at[0]; aim_y = moon_at[1]; }      /* now and then: five and it is gone */
    else return;
    aim_fire = aim_hold = 1;
}

static int sv_turn = -1, sv_game, sv_started;   /* sv_turn: 0 a quiet look, else the game being played (1-5) */
static float sv_t, sv_try;
static void sv_stop(void)
{
    if (race_on) { race_on = 0; game_want = NO_GAME; }
    if (resc.game == 1 || resc.game == 2) resc_key = 1;
    if (kat.st) kat.key = 1;
    team.kick = 0;                              /* nor a Katmai game waiting for the crash */
    aim_on = 0; race_auto = resc_auto = kat_auto = 0;
}
static void __attribute__((noinline, optimize("Os"))) saver_play(float t)
{
    static const float len[6] = {14, 80, 40, 220, 90, 120};      /* quiet; car race, fireworks, Katmai, boat race, rescue */
    int on;
    if (!saver) { if (sv_turn > 0) sv_stop(); sv_turn = -1; return; }
    if (sv_turn < 0) { sv_stop(); sv_turn = 0; sv_t = t; }
    on = sv_turn == 1 || sv_turn == 4 ? race_on != 0 : sv_turn == 3 ? kat.st != 0 || team.kick : sv_turn == 5 ? resc.game != 0 : sv_turn == 2;
    if (on) sv_started = 1;
    if ((sv_turn && sv_started && !on) || t - sv_t > len[sv_turn]) {     /* its turn is over: a quiet look, then the next */
        if (sv_turn) sv_stop();
        sv_turn = sv_turn ? 0 : (sv_game = sv_game % 5 + 1);
        sv_t = t; sv_started = 0; sv_try = 0;
        return;
    }
    if (!sv_turn || sv_started || t < sv_try || camera.phase || camera.plan || pan_y) { if (sv_turn == 2) aim_pilot(t); return; }
    sv_try = t + 1.5f;                          /* (again, if the camera was busy) */
    switch (sv_turn) {
    case 1: race_auto = 1; race_key = 1; break;
    case 2: aim_on = 1; break;
    case 3: kat_auto = 1; if (team.crash == 0 || team.crash == 2) kat.key = 1; break;
    case 4: race_auto = 1; race_key = 2; break;
    default: resc_auto = 1; resc_key = 1; break;
    }
}
