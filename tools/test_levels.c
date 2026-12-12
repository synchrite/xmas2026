/* Host test: can the Santa platformer's levels be finished?
 * A simple bot (run right, jump at walls, gaps and enemies, with a little randomness) plays
 * each level with unlimited tries.  Build and run:  zig cc -O1 -w -Isrc tools/test_levels.c -o build/test_levels.exe -lm
 * Nothing here ships in the DOS program. */
#include "../src/games.c"

/* what games.c needs from the rest of the program */
volatile unsigned char key_state[128];
unsigned char rom_font8[256 * 8];
unsigned char *back;
Mouse mouse;
AudioCtl actl;
void audio_sfx(int w) { (void)w; }
const Asset *dat_find(const char *n) { (void)n; return 0; }
void dirty_all(void) {}
void dirty_addr(const Rect *r) { (void)r; }
void dirty_add(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
int rect_hit(const Rect *r, int x, int y) { return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }
int rect_overlap(const Rect *a, const Rect *b) { return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h; }
Rect rect_union(const Rect *a, const Rect *b) { return *a; }
void gfx_clip(const Rect *r) { (void)r; }
void gfx_fill(int x, int y, int w, int h, int c) {}
void gfx_text(int x, int y, const char *s, int c) {}
int gfx_text_w(const char *s) { return 0; }
double now_seconds(void) { return 0; }

static int ground_ahead(float px, int dist)       /* is there floor under the point dist pixels ahead, within 5 tiles down */
{
    int k;
    for (k = 0; k < 6; k++) if (solid_at(px + dist, P.y + P.h + 2 + k * 16)) return 1;
    return 0;
}
static int ghost = 0;      /* 1: enemies cannot hurt, to test the level's shape alone */
static int play(int level, int seed, int *best)
{
    int f, hold = 0, stuck = 0, back = 0;
    float lastx;
    srand(seed);
    lives = 3; canes = 0; score = 0; lv_num = level; checkpoint = 0; P.big = 0;
    plat_start_level(); pst = PS_PLAY;
    if (ghost) { int k; for (k = 0; k < NENT; k++) if (ent[k].type == E_SNOWMAN || ent[k].type == E_PENGUIN || ent[k].type == E_FISH || ent[k].type == E_JELLY) ent[k].type = 0; }
    lastx = P.x;
    for (f = 0; f < 60 * 115; f++) {
        int want = 0, i, front = (int)(P.x + P.w + 4 + P.vx * 5 + rand() % 6);
        kr = 1; kl = 0; kb = 1;
        if (solid_at(front, P.y + P.h - 3) || solid_at(front, P.y + 2)) want = 1;                 /* wall */
        if (P.ground && !ground_ahead(P.x + P.w, 6 + rand() % 10)) want = 1;                      /* gap */
        for (i = 0; i < NENT; i++) {
            Ent *e = &ent[i];
            if ((e->type == E_SNOWMAN || e->type == E_PENGUIN) && e->active && e->x > P.x && e->x - P.x < 40 + rand() % 14 && fabsf(e->y - P.y) < 40) want = 1;
            if (e->type == E_ICICLE && e->t < 24 + 30 && e->x > P.x && e->x - P.x < 34) { kr = 0; kb = 0; if (P.vx > 0.5f) kl = 1; }   /* wait for it to drop */
        }
        if (TH.water) {     /* swimming: aim for the middle of the widest opening two tiles ahead */
            int cx = (int)(P.x + P.w + 22) / 16, ty, run = 0, bestrun = 0, bestmid = 6 * 16;
            for (ty = 2; ty <= 12; ty++) {
                if (ty < 12 && cx < LW && !solid(lv[ty][cx])) run++;
                else { if (run > bestrun) { bestrun = run; bestmid = (ty - run) * 16 + run * 8; } run = 0; }
            }
            want = 0; stuck = 0;
            pa_ = (P.y + P.h / 2 > bestmid + 4) && P.vy > -0.6f;
            ka = 0;
            if (ghost) P.inv = 100;
            plat_step();
            if (pst == PS_CLEAR) return f;
            if (pst == PS_DIE) { if ((int)P.x / 16 > *best) *best = (int)P.x / 16; return -1; }
            if ((int)P.x / 16 > *best) *best = (int)P.x / 16;
            continue;
        }
        /* against a wall with no speed: back off for a run-up (a standing jump clears three tiles, a running one four) */
        if (back > 0) { back--; kl = 1; kr = 0; want = 0; }
        else if (stuck > 40 + rand() % 30) { back = 30 + rand() % 40; stuck = 0; }
        pa_ = want && P.ground && !hold;
        if (pa_) hold = 30 + rand() % 12;
        ka = hold > 0; if (hold) hold--;
        if (ghost) P.inv = 100;
        plat_step();
        if (pst == PS_CLEAR) return f;
        if (pst == PS_DIE) { if ((int)P.x / 16 > *best) *best = (int)P.x / 16; return -1; }
        if (fabsf(P.x - lastx) < 0.3f && !back) stuck++; else if (!back) stuck = 0;
        lastx = P.x;
        if ((int)P.x / 16 > *best) *best = (int)P.x / 16;
    }
    return -2;
}
/* "music FILE": write every cartridge tune as raw 22050 Hz mono floats (loops 20 s each, jingles once) */
static void dump_music(const char *path)
{
    static float L[512], R[512];
    FILE *f = fopen(path, "wb");
    int t, k;
    is_open = 1; game = 0; paused = 0;
    for (t = 0; t < (int)(sizeof tunes / sizeof tunes[0]); t++) {
        double peak = 0, sum = 0; long n = 0;
        mus_set(-1); mus_set(t);
        for (k = 0; k < 20 * 22050 / 512 && !mus_done; k++) {
            int i;
            memset(L, 0, sizeof L); memset(R, 0, sizeof R);
            games_music_render(L, R, 512, 22050);
            for (i = 0; i < 512; i++) { if (fabsf(L[i]) > peak) peak = fabsf(L[i]); sum += L[i] * L[i]; n++; }
            fwrite(L, sizeof(float), 512, f);
        }
        memset(L, 0, sizeof L); for (k = 0; k < 20; k++) fwrite(L, sizeof(float), 512, f);      /* half a second between tunes */
        printf("tune %d: %.1f s  peak %.2f  rms %.3f\n", t, n / 22050.0, peak, sqrt(sum / (n ? n : 1)));
    }
    fclose(f);
}
int main(int argc, char **argv)
{
    int lvl, ok = 1;
    if (argc > 2 && !strcmp(argv[1], "music")) { dump_music(argv[2]); return 0; }
    for (ghost = 1; ghost >= 0; ghost--) {
        printf(ghost ? "--- shape only (no enemies; icicles harmless) ---\n" : "--- full rules ---\n");
        for (lvl = 1; lvl <= NLEVELS; lvl++) {
            int seed, won = 0, best = 0, frames = 0, tries = 0, deaths[180] = {0};
            for (seed = 1; seed <= 300 && won < 5; seed++) {
                int b = 0, r = play(lvl, seed * 7919 + lvl, &b);
                tries++;
                if (b > best) best = b;
                if (r >= 0) { won++; frames = r; } else if (b < 180) deaths[b]++;
            }
            printf("level %d %-20s goal %3d  %-11s wins %d in %3d tries  %3d s  furthest tile %3d", lvl, themes[lvl - 1].name, lv_goal, won ? "CLEARED" : "NOT CLEARED", won, tries, frames / 60, best);
            if (won < 5) { int i, m = 0, mi = 0; for (i = 0; i < 180; i++) if (deaths[i] > m) { m = deaths[i]; mi = i; } printf("  stops most at tile %d (%d)", mi, m); }
            printf("\n");
            if (!won && ghost) ok = 0;
        }
    }
    return !ok;
}
