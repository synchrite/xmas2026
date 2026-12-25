/* The team, and Katmai.  A firework bursting near Santa's team spooks the reindeer into a gallop; one
 * that bursts on a reindeer sends it off on its own, and the sleigh sags and wobbles more for each one
 * missing.  The lost ones turn up about the town: by the Kingdome, peeping over the market, on a roof,
 * on a far tower, fishing off the pier, aboard the ferry, riding a Christmas boat, waving from the moon.
 * The cat that leads one crossing in five never minds the bangs.  When the last reindeer is gone the
 * sleigh comes down in pieces, and [K] lets Katmai the cat save Christmas: fly about the town, bring
 * Santa, his hat (on the Needle's point) and five pieces of the sleigh to the pier, then pull the
 * sleigh about and drop cookies of cheer on each reindeer until it agrees to fly again.
 * All drawn here from the title's colours; no pictures, no samples. */
#define NDEER 6
#define NSPOT 8
#define NITEM 7                 /* five pieces of the sleigh, Santa, his hat */
static struct {
    int st[NDEER + 1];          /* by vox group: 0 in harness, 1 flying off, 2 hiding, 3 won back, on his way */
    int spot[NDEER + 1], fq[NDEER + 1];
    float unseen[NDEER + 1];    /* how long a hiding one has been out of sight */
    float at[NDEER + 1], spook, crash_t, crashed_t, cx, c0x, c0y;      /* c0: where the sleigh was when the last one left */
    int crash, boom, kick, dest, done;   /* dest: 1 into Mt Rainier's flank, 2 down on Alaskan Way; done: the sleigh has come to rest */
    int mir;                    /* the mountain lay behind him: he turned round for it */
    float hit_t;                /* when the last one was scared off: one burst, one reindeer */
    float tx, ty, wrx, sp_t, sp_x, sp_y;     /* wrx: the wreck on the mountain; sp: Santa's parachute, from the wreck to the masted boat */      /* kick: [K] sent the whole team off at once (1), then starts the game when they are down (2) */            /* crash: 1 falling (into Mt Rainier), 2 down in pieces */
} team;
static int ask_box[4];          /* the call for Katmai, when it is showing: a click on it is K (skipped() in title.c) */
static int team_force;          /* a hit on Santa himself: the nearest reindeer goes, however far */
static struct {
    int st, key, carried, docked, won, face;    /* st: 1 gathering, 2 hunting the reindeer, 3 all done */
    float x, y, vx, vy, t0, said_t, end_t, drop_t, hurt;
    const char *said;
    struct { int st, wx, ord; float y; } it[NITEM];     /* 0 lying, 1 carried, 2 at the pier; ord: its place in the string behind her */
    struct { float x, y, vy, life; } ck[3];
    float tx[48], ty[48]; int th;               /* where she has been: the carried things follow */
} kat;

static float kat_now;
static int deer_gone(void) { int g, n = 0; for (g = 1; g <= NDEER; g++) n += team.st[g] == 1 || team.st[g] == 2; return n; }

static int pier_sx(float off) { int px = 96 - (int)off % LOOPW; return px < -80 ? px + LOOPW : px; }

static void __attribute__((noinline, optimize("Os"))) draw_deer(int x, int y, int how, float t)
{   /* facing left, feet at y.  how: 0 standing, 1 waving a hoof, 2 only head and antlers over a ledge, 3 fishing */
    int c = P_SNTA + 4, d = P_SNTA + 5, w = (int)(t * 4) & 1;
    if (how != 2) {
        vfill(x - 3, x + 4, y - 5, y - 2, c);                       /* body */
        gpx(x - 3, y - 1, d); gpx(x - 3, y - 2, d); gpx(x + 3, y - 1, d); gpx(x + 3, y - 2, d);
        if (how == 1) { gpx(x - 4, y - 6 - w, d); gpx(x - 5, y - 7 - w, d); } else { gpx(x - 2, y - 1, d); gpx(x + 2, y - 1, d); }
        gpx(x + 4, y - 5, P_SNOW + 9);                              /* a white scut */
        vfill(x - 4, x - 2, y - 8, y - 5, c);                       /* neck */
    }
    vfill(x - 6, x - 3, y - 10 + (how == 2) * 5, y - 8 + (how == 2) * 5, c);      /* head */
    gpx(x - 7, y - 9 + (how == 2) * 5, P_SNTA + 3);
    { int h = how == 2 ? 5 : 0; gpx(x - 4, y - 11 + h, d); gpx(x - 4, y - 12 + h, d); gpx(x - 5, y - 13 + h, d); gpx(x - 3, y - 13 + h, d); gpx(x - 2, y - 12 + h, d); }
    if (how == 3) {                                 /* rod and line: a long rod, bent, a bobber, and every few seconds a bite */
        float ph = fmodf(t, 6.5f);
        int k, up = ph > 4.6f, tx = x - 20, ty = y - 13 - up * 5, by = SEA_Y + 7 + (int)(sinf(t * 3) * 1.2f) - (ph > 4.1f && !up) * 2;
        gpx(x - 5, y - 6, d); gpx(x - 6, y - 7, d);                              /* hooves on the rod */
        for (k = 0; k <= 14; k++) gpx(x - 6 - k, y - 7 - k * (6 + up * 5) / 14 - (k > 9) * (k - 9) / 3, k < 4 ? P_SNTA + 6 : C_KERB);
        if (!up) {
            for (k = ty; k < by; k++) gpx(tx + (k - ty) / 9, k, P_SNOW + 9);
            vfill(tx + (by - ty) / 9 - 1, tx + (by - ty) / 9 + 2, by - 1, by + 1, P_SNTA); gpx(tx + (by - ty) / 9, by + 1, P_SNOW + 11);
            if (ph > 4.1f) { gpx(tx + (by - ty) / 9 - 3, by + 2, P_SNOW + 11); gpx(tx + (by - ty) / 9 + 3, by + 2, P_SNOW + 11); }   /* a nibble */
        } else {                                    /* got one: up it comes, flapping, silver */
            int fy = ty + 9, fl = (int)(t * 16) & 1;
            for (k = ty; k < fy; k++) gpx(tx, k, P_SNOW + 9);
            vfill(tx - 1, tx + 2, fy, fy + 5, P_SNOW + 10); gpx(tx - 1 - fl, fy + 5, P_SNOW + 8); gpx(tx + 2 + fl, fy + 5, P_SNOW + 8); gpx(tx, fy + 1, 0);
            if (ph > 6.2f) for (k = 0; k < 4; k++) gpx(tx - 3 + k * 2, fy - 2 - (k & 1), P_STAR + 22);
        }
    }
}

/* the one water-skiing behind the cabin boat: facing it, arms out on the tow bar, skis, spray */
static void __attribute__((noinline, optimize("Os"))) draw_skier(int x, int y, int bx, int by, float t)
{
    int c = P_SNTA + 4, d = P_SNTA + 5, k, lean = (int)(sinf(t * 2.3f) * 1.5f);
    vfill(x - 6, x + 7, y, y + 1, P_SNTA);                                       /* skis, red, tips up */
    gpx(x + 7, y - 1, P_SNTA); gpx(x - 6, y - 1, P_SNTA + 6);
    gpx(x - 2, y - 1, d); gpx(x + 2, y - 1, d); gpx(x - 2, y - 2, d); gpx(x + 2, y - 2, d);      /* legs, braced */
    vfill(x - 3 + lean, x + 4 + lean, y - 6, y - 2, c);                          /* body, leaning back */
    gpx(x - 4 + lean, y - 5, P_SNOW + 9);                                        /* scut */
    vfill(x + 3 + lean, x + 5 + lean, y - 9, y - 6, c);                          /* neck */
    vfill(x + 4 + lean, x + 7 + lean, y - 11, y - 9, c); gpx(x + 8 + lean, y - 10, P_SNTA + 3);
    gpx(x + 5 + lean, y - 12, d); gpx(x + 5 + lean, y - 13, d); gpx(x + 4 + lean, y - 14, d); gpx(x + 6 + lean, y - 14, d); gpx(x + 7 + lean, y - 13, d);
    for (k = 0; k < 3; k++) gpx(x + 5 + lean + k, y - 5, d);                    /* forelegs out to the bar */
    vfill(x + 7 + lean, x + 8 + lean, y - 7, y - 3, C_KERB);                     /* the bar */
    for (k = 0; k < 24; k++) { int lx = x + 8 + lean + (bx - x - 8 - lean) * k / 24, ly = y - 5 + (by - y + 5) * k / 24; if (k & 1) gpx(lx, ly, P_SNOW + 9); }
    for (k = 0; k < 6; k++) gpx(x - 8 - k * 2 - ((int)(t * 12) + k) % 3, y + 1 - (k & 1) - (k == 2), P_SNOW + 11);   /* spray off the skis */
    for (k = 0; k < 8; k++) gpx(x - 6 - k * 3, y + 2 + (k & 1), P_SEA + 4);   /* the wake */
}

static int moon_up(float off) { int x = moon_x(off); return kat_now - moon_gone > MOON_AWAY + 3 && x > 10 && x < TW - 10; }
/* where a hiding reindeer is now; 0 if not on the screen */
static int __attribute__((noinline, optimize("Os"))) deer_at(int g, float off, int *x, int *y, int *how)
{
    int s = team.spot[g], a, r, k;
    *how = 0; *x = -999;
    switch (s) {
    /* (these two were looked for in the first six rounds of the town only: after 2 1/2 minutes they were nowhere) */
    case 0: if (lm[1]) { *x = resc_sx((lm[1]->x + 10) % LOOPW, off); *y = CITY_Y; } break;                     /* by the Kingdome */
    case 1: if (lm[8]) { a = (lm[8]->x + lm[8]->w * 2 / 3) % LOOPW; *x = resc_sx(a, off); *y = roof_y(a) + 1; *how = 2; } break;   /* peeping over the market */
    case 2: *x = resc_sx(team.fq[g], off); *y = roof_y(team.fq[g]); *how = 1; break;                 /* on a roof, waving */
    case 3: a = (team.fq[g] - (int)(off * 0.30f) % FARW + FARW) % FARW; if (a < TW) {                /* on a far tower */
                for (r = 0; r < FARH && !farb[r * FARW + team.fq[g]]; r++);
                *x = a; *y = CITY_Y - 4 - pan_y + PAN(82) - FARH + r; if (*y > roof_y(resc_wx(a, off)) - 2) { for (r = TH, k = -6; k <= 6; k += 3) if (roof_y(resc_wx(a + k, off)) < r) r = roof_y(resc_wx(a + k, off)); *y = r + 1; *how = 2; } } break;   /* a nearer building in the way: he peeps over its roof */
    case 4: a = pier_sx(off); *x = a + 40; *y = SEA_Y; *how = 3; break;                                /* fishing off the pier */
    case 5: if (ferry_at[0] > -900) { *x = ferry_at[0] + 14; *y = ferry_at[1] + 1; *how = 1; } break; /* on the ferry's car deck */
    case 6: if (boat_at[0] > -900 && race_on != 2) { *x = boat_at[0]; *y = boat_at[1] - 3; } break;   /* riding a Christmas boat */
    case 8: if (boat_bx[1] > -900 && race_on != 2) { *x = boat_bx[1] - 20; *y = boat_by[1] + 2; *how = 4; } break;      /* water-skiing behind the cabin boat */
    default: if (moon_up(off)) { *x = moon_x(off) + 1; *y = 54 + PAN(40) - 11; *how = 1; } break;       /* waving from the top of the moon */
    }
    return *x > -10 && *x < TW + 10 && *y > 0 && *y < TH;
}

static const char *const deer_where[NSPOT + 1] = {"DOME", "MARKET", "ROOF", "TOWER", "PIER", "FERRY", "BOAT", "MOON", "SKIER"};
/* which way to fly for him: 0 he is in the picture, else -1 or 1 */
static int __attribute__((noinline, optimize("Os"))) deer_dir(int g, float off)
{
    int x, y, how, a;
    deer_at(g, off, &x, &y, &how);
    if (team.spot[g] == 3) {                    /* the far towers go by at a third of the pace, and round in FARW */
        a = (team.fq[g] - (int)(off * 0.30f) % FARW + FARW) % FARW;
        return a < TW - 4 ? 0 : a - TW > FARW - a && (FARW - a + 8) / .3f < off - camera.lost ? -1 : 1;
    }
    if (team.spot[g] == 7) return 0;
    if (team.spot[g] == 8) return x < 4 ? (off - camera.lost > 60 ? -1 : 1) : x > TW - 4;
    return edge_dir(x, off);
}
/* he cannot be found where he was: he waits on a roof in view instead */
static void __attribute__((noinline, optimize("Os"))) deer_to_roof(int g, float off)
{
    int c = resc_wx(40 + (int)(light_rand() % (TW - 80)), off), n;
    for (n = 0; n < 60; n++, c = (c + 1) % LOOPW) if (roof_y(c) < CITY_Y - 20 && abs(roof_y(c + 2) - roof_y(c)) < 2) break;
    team.spot[g] = 2; team.fq[g] = c; team.unseen[g] = 0;
}

/* a burst at (x, y) near the team, whose sleigh is at (sx, sy) */
static int __attribute__((noinline, optimize("Os"))) team_burst(float bx, float by, float sx, float sy, float t)
{
    int g, best = 0;
    float bd = 1e9f;
    for (g = 1; g <= NDEER; g++) if (!team.st[g] || (team_force == 2 && team.st[g] == 3)) {      /* ([K] takes one on his way home too, or the crash would never come) */
        int i = g - 1, lead = g == 6, mx = 24 + (i / 2) * 22 + (i & 1 ? 11 : 0) + (lead ? 8 : 0) + 9;
        float dx = bx - (sx - mx), dy = by - (sy - 6 + (i & 1 ? 2 : -2)), d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = g; }
    }
    if (best && team_force < 2 && t - team.hit_t < .35f) return 0;     /* the same burst again */
    /* much easier (owner, 23 Dec): any burst within 46 px of a reindeer, anywhere along the team from the sleigh to the
       lead (so the last one, far out in front, goes as easily as the first), or on the sleigh, sends the nearest one off */
    if (best && (bd < 46 * 46 || team_force || (bx > sx - 150 && bx < sx + 30 && fabsf(by - sy + 6) < 46))) {                 /* that one has had enough */
        team.hit_t = t;
        /* each has his own place, always the same (owner, 21 Dec): Kingdome, market, a far tower, fishing off the pier,
           water-skiing behind a Christmas boat, and the lead (the red nose) on the moon */
        static const unsigned char place[NDEER + 1] = {0, 0, 1, 3, 4, 8, 7};
        int s = place[best], n;
        team.st[best] = 1; team.at[best] = t; team.spot[best] = s; team.spook = t + 3; team.unseen[best] = 0;
        team.fq[best] = s == 3 ? 0 : (int)(light_rand() % LOOPW);
        if (s == 3) { int q, r, top = FARH; for (q = (int)(light_rand() % FARW), n = 0; n < FARW; n++, q = (q + 1) % FARW) { for (r = 0; r < FARH && !farb[r * FARW + q]; r++); if (r < top - 6) { top = r; team.fq[best] = q; } } }
        if (s == 2) { int c = team.fq[best]; for (n = 0; n < 60; n++, c = (c + 1) % LOOPW) if (roof_y(c) < CITY_Y - 20 && abs(roof_y(c + 2) - roof_y(c)) < 2) break; team.fq[best] = c; }
        if (deer_gone() == NDEER) { team.crash = 1; team.crash_t = t; team.c0x = sx; team.c0y = sy; team.boom = team.dest = team.done = 0; }
        return 1;
    }
    if (fabsf(bx - sx + 60) < 95 && fabsf(by - sy) < 45) team.spook = t + 2.5f;      /* close enough to make them jump */
    return 0;
}

/* the sleigh has come down: Santa and five pieces of it on the roofs about, the hat on the Needle */
static void __attribute__((noinline, optimize("Os"))) team_scatter(float x, float off)
{
    int j, n;
    memset(kat.it, 0, sizeof kat.it);
    for (j = 0; j < NITEM - 1; j++) {
        int sx = (int)x + (j - 3) * 70 + (int)(light_rand() % 30), c;
        c = resc_wx(sx, off);
        for (n = 0; n < 50; n++, c = (c + 1) % LOOPW) if (abs(roof_y(c - 2) - roof_y(c)) < 2 && abs(roof_y(c + 2) - roof_y(c)) < 2) break;
        kat.it[j].wx = c; kat.it[j].y = (float)roof_y(c);
    }
    kat.it[NITEM - 1].wx = -1;                  /* the hat: on the Needle's point, wherever that is */
    kat.it[5].st = 3; kat.it[5].wx = -2;        /* Santa: still under his parachute, bound for the masted Christmas boat */
    if (!team.boom) { team.sp_t = kat_now; team.sp_x = x; team.sp_y = 60; }       /* (the camera was elsewhere when it hit) */
    team.crash = 2; team.crashed_t = 0;
}
/* she puts down whatever she has: it is back where it lay, to be fetched again */
static void kat_drop(void) { int i; for (i = 0; i < NITEM; i++) if (kat.it[i].st == 1) kat.it[i].st = 0; kat.carried = 0; }

/* where a lying thing is on the screen; 1 if Santa is still under his parachute */
static int __attribute__((noinline, optimize("Os"))) item_at(int i, float off, float t, int *nx, int *ny)
{
    if (i == NITEM - 1) { needle_top(off, nx, ny); *ny -= ndl_cut / 2 + 3; return 0; }
    if (kat.it[i].wx == -2) {                   /* Santa: drifting down to the masted boat, then riding in it */
        int boat = boat_at[0] > -900;
        float bx = boat ? (float)boat_at[0] : team.sp_x - 120, by = boat ? (float)boat_at[1] - 3 : (float)SEA_Y + 20;
        if (kat.it[i].st == 3) {
            float q = (t - team.sp_t) / 7, e = ease(q);
            *nx = (int)(team.sp_x + (bx - team.sp_x) * e);
            *ny = (int)(team.sp_y + (by - team.sp_y) * e * e - sinf(3.1416f * (q < .4f ? q / .4f : 1)) * 12);
            if (q >= 1) { kat.it[i].st = 0; audio_sfx(SFX_JINGLE); }
            return 1;
        }
        *nx = boat ? (int)bx : -999; *ny = (int)by + 1; return 0;
    }
    *nx = resc_sx(kat.it[i].wx, off); *ny = roof_y(kat.it[i].wx); return 0;
}

static void __attribute__((noinline, optimize("Os"))) draw_item(int k, int x, int y, float t)
{
    switch (k) {
    case 0: vfill(x - 6, x + 5, y - 1, y, P_SNTA + 6); gpx(x + 5, y - 2, P_SNTA + 6); gpx(x + 6, y - 3, P_SNTA + 6); break;    /* a runner */
    case 1: vfill(x - 5, x + 5, y - 5, y, P_SNTA + 1); vfill(x - 5, x + 5, y - 6, y - 5, P_SNTA + 6); break;                  /* a side */
    case 2: vfill(x - 2, x + 2, y - 8, y, P_SNTA + 1); vfill(x - 4, x - 1, y - 10, y - 8, P_SNTA + 1); gpx(x - 4, y - 11, P_SNTA + 6); break;   /* the curl of the back */
    case 3: vfill(x - 4, x + 4, y - 3, y, P_SNTA + 1); vfill(x - 4, x + 4, y - 4, y - 3, P_SNTA + 2); break;                  /* the seat */
    case 4: vfill(x - 3, x + 4, y - 5, y, P_SNTA + 4); gpx(x, y - 6, P_SNTA + 5); gpx(x - 1, y - 6, P_SNTA + 6); break;        /* the sack */
    case 5: draw_survivor(x, y, 0, 0, t); break;                                                                                /* Santa */
    default: vfill(x - 2, x + 3, y - 2, y, P_SNTA); gpx(x - 1, y - 3, P_SNTA); gpx(x - 2, y - 4, P_SNTA); gpx(x - 3, y - 4, P_SNOW + 11); vfill(x - 2, x + 3, y - 1, y, P_SNOW + 11); break;
    }
}

static int kq_x, kq_y, kq_f;
static void kq(int dx, int dy, int c) { int x = kq_x + dx * kq_f * 2 - (kq_f < 0), y = kq_y + dy * 2; vfill(x, x + 2, y, y + 2, c); }
static void __attribute__((noinline, optimize("Os"))) draw_katmai(int x, int y, int f, float t)
{   /* a striped grey cat with a red scarf, flying; f: 1 right, -1 left.  Twice her first size and lighter: at
       nine dark pixels she was lost among the stars (owner, 22 Dec: "cat seems to disappear when you press k") */
    int k, w = (int)(t * 10) & 1;
    kq_x = x; kq_y = y; kq_f = f;
    for (k = 1; k < 6; k++) if (((int)(t * 12) + k) & 1) gpx(x - f * (12 + k * 3), y + (int)(sinf(t * 7 + k) * 2.5f), P_STAR + 23 - k * 3);    /* a little sparkle behind her */
    for (k = -4; k <= 4; k++) { kq(k, -1, k % 3 ? P_SNOW + 9 : P_SNOW + 4); kq(k, 0, k % 3 ? P_SNOW + 9 : P_SNOW + 4); kq(k, 1, P_SNOW + 7); }
    for (k = 4; k < 8; k++) { kq(k, -3, P_SNOW + 9); kq(k, -2, P_SNOW + 9); kq(k, -1, P_SNOW + 9); }       /* head */
    kq(5, -4, P_SNOW + 4); kq(7, -4, P_SNOW + 4); kq(7, -2, P_STAR + 20); kq(5, -2, P_STAR + 20);         /* ears, eyes */
    for (k = 0; k < 4; k++) kq(-(5 + k / 2), -1 - k, P_SNOW + 4);                                         /* tail up */
    kq(-3, 2 + w, P_SNOW + 4); kq(3, 2 + !w, P_SNOW + 4);                                                  /* paws paddling */
    kq(3, -2, P_SNTA); kq(3, -1, P_SNTA); kq(3, 0, P_SNTA);                                                /* the scarf, and its end flying */
    for (k = 1; k < 5; k++) kq(3 - k, -2 + (int)(sinf(t * 9 + k) * 1.2f), P_SNTA + (k & 1));
}

static void deer_cheer(int g, float t)
{   /* a hiding one is won back: by a cookie beside him, or Katmai herself */
    static char msg[24];
    team.st[g] = 3; team.at[g] = t; kat.won++;
    sprintf(msg, "REINDEER %d/%d!", kat.won, NDEER); kat.said = msg; kat.said_t = t; audio_sfx(SFX_POWER);
}

static int kat_auto, kat_space;          /* the screen saver flies her (titlepilot.h) */
static void kat_autopilot(float t, float off, int *ax, int *ay, int *sp);
static void __attribute__((noinline, optimize("Os"))) katmai_step(float t, float dt, float off)
{
    int i, g, x, y, how, dock = pier_sx(off) + 37, left = 0, nl = 0, nr = 0;
    kat_now = t;
    if (dt > .08f) dt = .08f;
    /* ---- the ones hiding about the town, whether or not anyone is looking for them ---- */
    for (g = 1; g <= NDEER; g++) {
        if (team.st[g] == 1 && t - team.at[g] > 3) team.st[g] = 2;
        if (team.st[g] == 3 && t - team.at[g] > 4) team.st[g] = 0;
        if (team.st[g] == 2 && deer_at(g, off, &x, &y, &how)) { if (how == 4) draw_skier(x, y, boat_bx[1], boat_by[1] - 1, t); else draw_deer(x, y, how, t + g); team.unseen[g] = 0;
            if (kat.st == 2) {                  /* she is looking for him: a gold arrow bobs over his head */
                int k, ay = y - (how == 2 ? 13 : 19) - ((int)(t * 5 + g) & 3), ax = how == 4 ? x + 4 : x - 3;
                for (k = 0; k < 6; k++) { vfill(ax - k, ax + k + 1, ay - k, ay - k + 1, ((int)(t * 5) & 1) ? P_STAR + 23 : P_STAR + 18); gpx(ax - k - 1, ay - k, 0); gpx(ax + k + 1, ay - k, 0); }
            } }
        else if (team.st[g] == 2) {
            if (team.spot[g] == 7) { if ((team.unseen[g] += dt) > 2) deer_to_roof(g, off); }             /* his moon is gone, or has set */
            else if (kat.st == 2 && (team.unseen[g] += dt) > 40) deer_to_roof(g, off);                    /* long looked for: he comes to her */
        }
        if (kat.st == 2 && team.st[g] == 2 && show_text && !saver) { int d = deer_dir(g, off); if (d) edge_sign(d, d < 0 ? nl++ : nr++, deer_where[team.spot[g]], t); }
    }
    if (team.crash == 1 && (team.done || t - team.crash_t > 7)) { team_scatter(team.cx, off); kat_spoilt = 0; if (team.kick) { team.kick = 0; kat.key = 1; } }
    if (team.crash == 2 && !kat.st && (team.crashed_t += dt) > 150) memset(&team, 0, sizeof team);     /* nobody came: they sort it out themselves */
    if (kat.key) {
        kat.key = 0;
        if (kat.st) { if (kat.st == 3) memset(&team, 0, sizeof team); kat_drop(); kat_spoilt = 1; kat.st = 0; game_want = NO_GAME; }
        else if (team.crash == 2 && !resc.game && !race_on && !camera.phase && !pan_y) {
            memset(kat.ck, 0, sizeof kat.ck);
            kat.st = 1; kat.x = TW / 2; kat.y = 46; kat.vx = kat.vy = 0; kat.face = 1; kat.t0 = t; kat.docked = 0; kat.th = 0;
            kat_drop(); camera_free(off); kat_began = t;
            /* taken up again after leaving it: what is at the pier stays there, and those won back stay won */
            for (kat.won = 0, g = 1; g <= NDEER; g++) { kat.won += team.st[g] != 1 && team.st[g] != 2; team.unseen[g] = 0; }
            for (i = 0; i < 48; i++) { kat.tx[i] = kat.x; kat.ty[i] = kat.y; }
            aim_on = 0; opts = 0; resc_tune = 1; audio_sfx(SFX_JINGLE);
        }
        else if (!team.crash && !team.kick && !resc.game && !race_on && !camera.phase && !pan_y) { team.kick = 1; resc.need = 1; }   /* [K] at once: every reindeer bolts, the sleigh goes down (owner, 21 Dec) */
        else if (team.crash == 1 && !resc.game && !race_on) team.kick = 2;     /* coming down already: she starts once it is down */
    }
    if (team.crash != 2 && !kat.st) return;
    /* ---- the things to fetch ---- */
    if (kat.st == 1) for (i = 0; i < NITEM; i++) {
        int nx, ny;
        if (kat.it[i].st == 2) continue;
        left++;
        if (kat.it[i].st == 1) { int k = (kat.th - 6 - 6 * kat.it[i].ord + 96) % 48; nx = (int)kat.tx[k]; ny = (int)kat.ty[k] + 6; }
        else if (item_at(i, off, t, &nx, &ny)) { if (nx > -10 && nx < TW + 10) draw_survivor(nx, ny, 0, 1, t); continue; }
        if (kat.it[i].st == 0 && show_text && !saver && nx > -900) { int d = edge_dir(nx, off); if (d) edge_sign(d, d < 0 ? nl++ : nr++, i == 5 ? "SANTA" : i == 6 ? "HAT" : "SLEIGH", t); }
        if (kat.it[i].st == 0 && fabsf(kat.x - nx) < 15 && ny - kat.y > -10 && ny - kat.y < 20) {      /* picked up */
            kat.it[i].st = 1; kat.it[i].ord = kat.carried++; audio_sfx(SFX_COIN);
        }
        if (nx > -10 && nx < TW + 10) draw_item(i < 5 ? i : i, nx, ny, t);
    } else if (team.crash == 2 && !kat.st) for (i = 0; i < NITEM; i++) {     /* lying about until someone comes */
        int nx, ny;
        if (item_at(i, off, t, &nx, &ny)) { if (nx > -10 && nx < TW + 10) draw_survivor(nx, ny, 0, 1, t); continue; }
        if (resc.sleigh && resc.game && i != 5) continue;       /* the saucer's elves have the pieces (and the Needle its hat) */
        if (nx > -10 && nx < TW + 10) draw_item(i, nx, ny, t);
    }
    if (!kat.st) return;
    game_want = kat.st < 3 && kat.x > TW - 90 ? 60 : kat.st < 3 && kat.x < 90 && fly_z > 0 ? -60 : 0;      /* flying at either side scrolls that way */
    if (kat.st < 3) {
        int ax = (KEYD(SC_RIGHT) || KEYD(SC_D)) - (KEYD(SC_LEFT) || KEYD(SC_A));
        int ay = (KEYD(SC_DOWN) || KEYD(SC_S)) - (KEYD(SC_UP) || KEYD(SC_W));
        float drag = 1 - dt * 2.2f;
        if (kat_auto) kat_autopilot(t, off, &ax, &ay, &kat_space); else kat_space = 0;
        if (ax) kat.face = ax;
        kat.vx = (kat.vx + ax * 320 * dt) * drag; kat.vy = (kat.vy + ay * 320 * dt) * drag;
        kat.x += kat.vx * dt; kat.y += kat.vy * dt;
        if (kat.x < 10) { kat.x = 10; kat.vx = 0; }
        if (kat.x > TW - 10) { kat.x = TW - 10; kat.vx = 0; }
        if (kat.y < 10) { kat.y = 10; kat.vy = 0; }
        if (kat.y > SEA_Y + 20) { kat.y = SEA_Y + 20; kat.vy = 0; }
        {   /* where she has been, thirty-five times a second whatever the frame rate: what she tows follows that */
            static float owed;
            for (owed += dt; owed >= 1 / 35.f; owed -= 1 / 35.f) { kat.th = (kat.th + 1) % 48; kat.tx[kat.th] = kat.x - kat.face * (kat.st == 2 ? 14 : 0); kat.ty[kat.th] = kat.y; }
        }
    }
    if (kat.st == 1) {
        if (kat.carried && fabsf(kat.x - dock) < 40 && kat.y > SEA_Y - 40) {      /* at the pier: put it all down */
            for (i = 0; i < NITEM; i++) if (kat.it[i].st == 1) { kat.it[i].st = 2; kat.docked++; }
            kat.carried = 0; audio_sfx(SFX_POWER); kat.said = "ON THE PIER!"; kat.said_t = t;
        }
        if (kat.carried && show_text && !saver) { int d = edge_dir(dock, off); if (d) edge_sign(d, d < 0 ? nl++ : nr++, "PIER", t); }
        if (!left) { kat.st = 2; resc_tune = 1; kat.said = "THE SLEIGH IS BACK TOGETHER!"; kat.said_t = t; kat.t0 = t; audio_sfx(SFX_JINGLE); }
        for (i = 0; i < 4; i++) vfill(dock - 30 + i * 18, dock - 22 + i * 18, SEA_Y - 2, SEA_Y, ((int)(t * 3) + i) & 1 ? P_STAR + 20 : P_SNTA);   /* the place to bring them */
        for (i = 0, x = 0; i < NITEM; i++) if (kat.it[i].st == 2) { draw_item(i, dock - 30 + x * 10, SEA_Y - 1, t); x++; }
    } else if (kat.st == 2) {
        if ((KEYD(SC_SPACE) || kat_space) && t > kat.drop_t) for (i = 0; i < 3; i++) if (kat.ck[i].life <= 0) {
            kat.ck[i].x = kat.x; kat.ck[i].y = kat.y + 4; kat.ck[i].vy = 20 + kat.vy * .5f; kat.ck[i].life = 2; kat.drop_t = t + .4f; audio_sfx(SFX_WHOOSH); break;
        }
        for (i = 0; i < 3; i++) if (kat.ck[i].life > 0) {
            int cx, cy, boom;
            kat.ck[i].vy += 200 * dt; kat.ck[i].y += kat.ck[i].vy * dt; kat.ck[i].x += kat.vx * .3f * dt; kat.ck[i].life -= dt;
            cx = (int)kat.ck[i].x; cy = (int)kat.ck[i].y;
            {   /* a reindeer under it: it comes down beside him, whatever roof is in the way; else it lands on the roofs */
                int near = 0, below = 0, k;
                for (g = 1; g <= NDEER; g++) if (team.st[g] == 2 && deer_at(g, off, &x, &y, &how) && abs(x - cx) < 36) { below |= cy < y - 6; near |= abs(y - 6 - cy) < 12; }
                boom = kat.ck[i].life <= 0 || near || (!below && (cy >= roof_y(resc_wx(cx, off)) - 1 || cy >= SEA_Y + 34));
                for (k = 0; k < 3; k++) if (cx >= boat_bx[k] - 2 && cx <= boat_bx[k] + boat_bw[k] + 2 && cy >= boat_by[k] - 7 && cy <= boat_by[k] + 3) {
                    boom = 1; if (christmas_t - boat_joy[k] > 3) {        /* a boat: its lights dance, bells, and a toot toot */
                        int r = audio_rate();
                        boat_joy[k] = christmas_t; audio_sfx(SFX_JINGLE); audio_sfx_at(SFX_JINGLE, r / 4); audio_sfx_at(SFX_JINGLE, r / 2); audio_sfx_at(SFX_TOOT, r * 3 / 4);
                    }
                }
            }
            if (boom) {                         /* a cookie of cheer: sweet crumbs and sparks, and every reindeer near it cheered up */
                int was = burst_new; float bx = burst_x, by = burst_y;
                firework_burst(kat.ck[i].x, kat.ck[i].y, 3); burst_new = was; burst_x = bx; burst_y = by;
                kat.ck[i].life = 0; audio_sfx(SFX_TING);
                for (g = 1; g <= NDEER; g++) if (team.st[g] == 2 && deer_at(g, off, &x, &y, &how) && abs(x - cx) < 40 && abs(y - 6 - cy) < 34) deer_cheer(g, t);
                continue;
            }
            vfill(cx - 1, cx + 2, cy - 1, cy + 2, P_SNTA + 4); gpx(cx, cy, P_SNTA + 6);
        }
        for (g = 1; g <= NDEER; g++) if (team.st[g] == 2 && deer_at(g, off, &x, &y, &how) && fabsf(kat.x - x) < 19 && fabsf(kat.y - (y - 6)) < 19) deer_cheer(g, t);   /* or she flies right up and nuzzles him */
        for (g = 1; g <= NDEER; g++) if (team.st[g] == 3 && t - team.at[g] < 4) {      /* off he goes to find the others */
            float q = t - team.at[g]; draw_deer((int)(kat.x + 30 - q * 60 + g * 7), (int)(kat.y - 20 - q * 30), 0, t + g);
        }
        for (g = 1, x = 0; g <= NDEER; g++) x += team.st[g] == 1 || team.st[g] == 2;
        if (!x) { kat.won = NDEER; kat.st = 3; kat.end_t = t; fireworks_add(8); audio_sfx(SFX_JINGLE); best_offer(BEST_KATMAI, (t - kat_began) * 10, kat_spoilt ? 2 : kat_auto, t); }
    } else if (t - kat.end_t > 8) { kat.st = 0; memset(&team, 0, sizeof team); game_want = NO_GAME; return; }
    else { kat.x += 60 * dt; kat.y -= 25 * dt; }        /* away with the sleigh, to put the team back together */
    if (kat.st >= 2) {                          /* the sleigh behind her, Santa in it */
        int sx = (int)kat.tx[(kat.th + 40) % 48], sy = (int)kat.ty[(kat.th + 40) % 48] + 2;
        for (i = 0; i < 10; i++) gpx(sx + (kat.x - sx) * i / 10, sy - 2 + (kat.y - sy) * i / 10, P_SNTA + 5);
        vfill(sx - 7, sx + 7, sy - 3, sy + 1, P_SNTA + 1); vfill(sx - 7, sx + 7, sy - 4, sy - 3, P_SNTA + 6); vfill(sx - 9, sx + 9, sy + 2, sy + 3, P_SNTA + 6);
        draw_survivor(sx, sy - 3, 0, 0, t);
    }
    draw_katmai((int)kat.x, (int)kat.y, kat.face, t);
    if (kat.st == 1 && t - kat.t0 < 5 && ((int)(t * 4) & 1)) {       /* here she is */
        int ly = kat.y > 30 ? (int)kat.y - 22 : (int)kat.y + 16;
        small_text((int)kat.x - 24, ly, "KATMAI", P_STAR + 20);
    }
}

static void __attribute__((noinline, optimize("Os"))) katmai_text(float t)
{
    char line[60];
    int i, n = 0, s = 0, h = 0;
    if (!kat.st) return;        /* the call to play is katmai_ask() */
    for (i = 0; i < 5; i++) n += kat.it[i].st == 2;
    s = kat.it[5].st == 2; h = kat.it[6].st == 2;
    if (kat.st == 1) sprintf(line, "PIECES %d/5  SANTA %s  HAT %s   [K] QUIT", n, s ? "OK" : "-", h ? "OK" : "-");
    else sprintf(line, "REINDEER %d/%d   SPACE: COOKIE   [K] QUIT", kat.won, NDEER);
    small_text(TW / 2 - (int)strlen(line) * 4, 6, line, P_SNOW + 11);        /* at the top: at the foot it lay over the skier and Santa's boat */
    if (kat.st == 2) {          /* where the ones still out are, by name */
        strcpy(line, "LOOK:");
        for (i = 1; i <= NDEER; i++) if (team.st[i] == 2) { strcat(line, " "); strcat(line, deer_where[team.spot[i]]); }
        if (line[5]) small_text(TW / 2 - (int)strlen(line) * 4, 18, line, P_STAR + 20);
    }
    if (t - kat.t0 < 9) {
        static const char *const a[3] = {"ARROWS OR WASD FLY KATMAI ABOUT", "FETCH SANTA, HIS HAT AND 5 SLEIGH PIECES", "BRING THEM TO THE FLASHING PIER"};
        static const char *const b[3] = {"FIND THE REINDEER: GOLD ARROWS MARK THEM", "FLY UP TO ONE, OR SPACE DROPS A COOKIE", "CHEERED UP, THEY FLY AGAIN!"};
        const char *const *w = kat.st == 1 ? a : b;
        for (i = 0; i < 3; i++) small_text(TW / 2 - (int)strlen(w[i]) * 4, 70 + i * 13, w[i], P_SNOW + 11);
    }
    if (kat.st == 3) { if ((int)(t * 6) & 1) small_text(TW / 2 - 100, 110, "CHRISTMAS IS SAVED!", P_STAR + 20); }
    else if (kat.said && t - kat.said_t < 2.5f && ((int)(t * 6) & 1)) small_text(TW / 2 - (int)strlen(kat.said) * 4, 120, kat.said, P_SNTA + 6);
}

/* The sleigh is down: ask, plainly, for Katmai (owner, 23 Dec).  A panel for the first 15 s, then one line at the
 * top so the picture is clear again; a click or tap on either is the K key (ask_box, read in skipped()). */
static void __attribute__((noinline, optimize("Os"))) katmai_ask(float t)
{
    int big = team.crashed_t < 15, x0 = big ? 44 : 48, x1 = big ? 356 : 352, y0 = big ? 78 : 6, y1 = big ? 138 : 20, on = (int)(t * 3) & 1, k;
    if (team.crashed_t < 1.5f) return;          /* let the pieces land first */
    vfill(x0, x1, y0, y1, P_CITY + 1);
    for (k = x0; k < x1; k++) { gpx(k, y0, on ? P_STAR + 20 : P_SNTA + 6); gpx(k, y1 - 1, on ? P_STAR + 20 : P_SNTA + 6); }
    for (k = y0; k < y1; k++) { gpx(x0, k, on ? P_STAR + 20 : P_SNTA + 6); gpx(x1 - 1, k, on ? P_STAR + 20 : P_SNTA + 6); }
    ask_box[0] = x0; ask_box[1] = y0; ask_box[2] = x1; ask_box[3] = y1;
    if (!big) { small_text(TW / 2 - 144, y0 + 3, "[K] OR CLICK: KATMAI SAVES CHRISTMAS", on ? P_STAR + 20 : P_SNOW + 11); return; }
    small_text(TW / 2 - 120, y0 + 6, "OH NO! SANTA'S SLEIGH IS DOWN!", P_SNTA + 6);
    small_text(TW / 2 - 92, y0 + 20, "PRESS [K] OR CLICK HERE", on ? P_STAR + 20 : P_SNOW + 11);
    small_text(TW / 2 - 124, y0 + 33, "KATMAI THE CAT SAVES CHRISTMAS!", P_SNOW + 11);
    small_text(TW / 2 - 120, y0 + 47, "(OR [R]: REBUILD IT BY SAUCER)", P_SNOW + 7);
    draw_katmai(x0 + 20, y0 + 28 + (int)(sinf(t * 3) * 3), 1, t);
    draw_katmai(x1 - 20, y0 + 28 - (int)(sinf(t * 3) * 3), -1, t);
}
