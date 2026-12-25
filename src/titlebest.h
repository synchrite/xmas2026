/* Best scores of the opening scene's games (24 December 2026): the fastest car race, boat race, rescue and Katmai in
   tenths of a second, the most hits in one go of the aiming game.  They live in XMAS.CFG as best=car,boat,rescue,katmai,aim
   (0: none yet).  The computer's own games and the ones that were quit never count.  The file is written once the
   closing line has gone, or when the scene is left, so a floppy never stops the picture in the middle of the cheer.
   -DBEST_TEST lets the pilots' times count and logs every offer to BEST.LOG. */
enum { BEST_CAR, BEST_BOAT, BEST_RESCUE, BEST_KATMAI, BEST_AIM };
static int best_new = -1, best_game = -1, best_dirty, kat_spoilt;    /* kat_spoilt: this wreck's hunt was left once already */
static float best_new_t = -99, best_show_t = -99, kat_began;

static void best_str(char *b, int i, int v)
{
    if (i == BEST_AIM) sprintf(b, v == 1 ? "%d HIT" : "%d HITS", v);
    else sprintf(b, "%d:%02d.%d", v / 600, v / 10 % 60, v % 10);
}

/* a game has come to its end; by: 0 the player, 1 the computer, 2 not a whole game */
static void __attribute__((noinline, optimize("Os"))) best_offer(int i, float value, int by, float t)
{
    int v = (int)(value + .5f), old = cfg.best[i], ok;
#ifdef BEST_TEST
    if (by == 1) by = 0;
#endif
    ok = !by && !saver && v > 0 && v <= 99999 && (!old || (i == BEST_AIM ? v > old : v < old));
#ifdef BEST_TEST
    { FILE *f = fopen("BEST.LOG", "a"); if (f) { fprintf(f, "%.1f s: game %d offers %d, best was %d, by %d, saver %d: %s\n", t, i, v, old, by, saver, ok ? "accepted" : "refused"); fclose(f); } }
#endif
    if (!ok) return;
    cfg.best[i] = v; best_new = i; best_new_t = t; best_dirty = 1;
    audio_sfx(i == BEST_KATMAI ? SFX_POWER : SFX_JINGLE);      /* not the one the game itself has just played */
}

static void best_flush(void) { if (best_dirty) { best_dirty = 0; cfg_save(); } }

static void best_step(int game, float t)        /* the game on now, -1 for none */
{
    if (game != best_game) { best_game = game; if (game >= 0) best_show_t = t; }
    if (best_dirty && t - best_new_t > 5.5f) best_flush();
}

static void __attribute__((noinline, optimize("Os"))) best_text(float t)
{
    char s[20], line[32];
    if (best_new >= 0 && t - best_new_t < 5) {          /* under the game's own closing line, flashing with it */
        best_str(s, best_new, cfg.best[best_new]); sprintf(line, "NEW BEST  %s", s);
#ifndef BEST_TEST
        if ((int)(t * 6) & 1)                           /* steady in the test build, for its pictures */
#endif
        small_text(TW / 2 - (int)strlen(line) * 4, 134, line, P_STAR + 20);
    } else if (best_game >= 0 && t - best_show_t < 6 && cfg.best[best_game]) {
        best_str(s, best_game, cfg.best[best_game]); sprintf(line, "BEST  %s", s);
        small_text(TW - 8 - (int)strlen(line) * 8, 44, line, P_STAR + 16);
    }
}
