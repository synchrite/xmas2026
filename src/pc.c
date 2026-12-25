/* The Dandy PC: an early-90s desktop on an oak desk, in front of the living room.
 * It boots (BIOS screen, DANDY-DOS, the XMAS '26 splash), then runs whichever
 * floppy is picked: poems, stories, a paint program, Dr. Sbaitso's sing-along,
 * and a letter to Santa that prints with a festive border.
 * Everything is drawn in code; the disk contents are the 'pctext' entry of XMAS.DAT
 * (source: assets/source/pc/pc.txt). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dpmi.h>
#include <keys.h>
#include "xmas.h"

#define COLS 60
#define ROWS 19
static const Rect R_BEZ = {134, 8, 532, 366}, R_SCR = {160, 36, 480, 304};
static Rect R_CASE = {118, 372, 564, 94}, R_DESK = {0, 456, 800, 144};
static Rect R_PWR = {640, 426, 30, 22}, R_PRN = {0, 372, 114, 86};
static Rect R_TURBO = {560, 392, 30, 14}, R_TLED = {596, 396, 8, 6}, R_SPEED = {516, 388, 34, 20}, R_HDD = {610, 396, 8, 6};
static Rect R_KBD = {128, 482, 468, 110}, R_MOU = {612, 494, 78, 96}, R_MPWR = {598, 346, 33, 19}, R_MLAMP = {641, 355, 10, 6};
static int mon_on = 1;
enum { ST_BOOT, ST_SPLASH, ST_MENU, ST_LOAD, ST_APP };
enum { APP_POEMS, APP_STORIES, APP_PAINT, APP_SING, APP_LETTER, APP_ZAK, NAPP };
/* painted artwork (PC.DAT, optional): the desk scene, floppies and letterhead pieces */
static const Asset *a_desk, *a_disk[NAPP], *a_slot, *a_led, *a_paper;
static Rect r_disk[NAPP];
static const char *app_name[NAPP] = {"CHRISTMAS POEMS", "CHRISTMAS STORIES", "DANDY PAINT", "SING WITH DR. SBAITSO",
                                    "LETTER TO SANTA", "ZAK McSANTA"};
static const char *app_note[NAPP] = {"five poems for the fireside", "three short stories", "draw with the mouse",
                                     "the computer sings carols", "write it, then print it",
                                     "and the aliens: an adventure"};
static const char *disk_tag[NAPP] = {"POEMS", "STORY", "PAINT", "SING", "SANTA", "ZAK"};

static int open_ = 0, st = ST_BOOT, app = 0, sel = 0, inited = 0, scr_dirty = 1;
static double t0 = 0, now_t = 0, real_t = 0;     /* now_t is the PC's own clock: it runs at half speed with TURBO off */
static int turbo = 1;
static int c_key, c_key2, c_well, c_leg, c_navy, c_night, c_cream, c_cream_d, c_brick, c_pine, c_brown, c_hill, c_skin, c_gold;
static int c_rule, c_beige, c_beige_d, c_beige_l, c_oak, c_oak_d, c_oak_l, c_scr, c_dim, c_paper, c_ink, c_disk[NAPP];

/* ---- text screen ---- */
static unsigned snow_hash(unsigned a) { a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16; return a; }

/* The PC's text screen: a character, a foreground and a background for every cell, like the real
   thing.  Character DFh (upper half block) with two colours gives a 60x38 picture for the mail film. */
static unsigned char tx[ROWS][COLS], tfg[ROWS][COLS], tbg[ROWS][COLS];      /* tbg 0 = the glass */
static int hi_row = -1;
static void cls(void) { memset(tx, 0, sizeof tx); memset(tbg, 0, sizeof tbg); memset(tfg, PAL_GREEN, sizeof tfg); hi_row = -1; scr_dirty = 1; }
static void put(int r, int c, const char *s, int col)
{
    if (r < 0 || r >= ROWS) return;
    for (; *s; s++, c++) if (c >= 0 && c < COLS) { tx[r][c] = (unsigned char)*s; tfg[r][c] = (unsigned char)col; }
    scr_dirty = 1;
}
static void center(int r, const char *s, int col) { int c = (COLS - (int)strlen(s)) / 2; put(r, c < 0 ? 0 : c, s, col); }

/* ---- disk contents ---- */
typedef struct { char kind; const char *title; int first, n, bpm, units; } Item;
#define MAXLINES 520
static char *lines[MAXLINES];
static int nlines = 0, nitems = 0;
static Item items[24];

static void load_text(void)
{
    const Asset *a = dat_find("pctext");
    char *buf, *p, *e;
    if (!a || !a->pix) return;
    buf = malloc(a->w * a->h + 1);
    memcpy(buf, a->pix, a->w * a->h); buf[a->w * a->h] = 0;
    for (p = buf; *p && nlines < MAXLINES; p = e) {
        e = strchr(p, '\n');
        if (e) *e++ = 0; else e = p + strlen(p);
        if (p[0] == '#' && nitems < 24) {
            Item *it = &items[nitems++];
            char *bar = strchr(p, '|');
            it->kind = p[1]; it->title = p + 3; it->first = nlines; it->n = 0; it->bpm = 120; it->units = 1;
            if (bar) { char *u = strchr(bar + 1, '|'); *bar = 0; it->bpm = atoi(bar + 1);
                if (u && atoi(u + 1) > 0) it->units = atoi(u + 1); }
        } else if (nitems) { lines[nlines++] = p; items[nitems - 1].n++; }
    }
}

/* ---- reader (poems, stories) ---- */
static int rd_list[12], rd_n = 0, rd_item = -1, rd_top = 0;
/* Dr. Sbaitso reads the open poem or story aloud: the title, then a line or short sentence at a time,
   shown in white as it is spoken, the page scrolling to keep up.  The tape waits meanwhile. */
static int nar_on = 0, nar_line = -2, nar_n = 0, nar_resume = 0;      /* nar_line: -2 not begun, -1 the title, else the first line being read */
static short *nar_pcm = NULL;
static double nar_until = 0;
static void reader_show(void);
static void nar_stop(void)
{
    if (nar_pcm) { audio_stop_pcm(); free(nar_pcm); nar_pcm = NULL; }
    nar_on = 0; nar_line = -2; nar_n = 0;
    if (nar_resume) { music_play(1); nar_resume = 0; }              /* the tape carries on */
}
static void nar_start(void)
{
    if (!talker_available() || rd_item < 0) return;
    nar_on = 1; nar_line = -2; nar_n = 0; nar_until = 0;
    if (music_playing()) { nar_resume = 1; music_play(0); }
}
static void nar_step(double t)
{
    const Item *it;
    char say[160];
    int len = 0;
    if (!nar_on || rd_item < 0 || t < nar_until) return;
    it = &items[rd_item];
    if (nar_line == -2) {                           /* the title first; brackets would be read as words */
        char *q;
        nar_line = -1; nar_n = 0;
        sprintf(say, "%.150s", it->title);
        for (q = say; *q; q++) if (*q == '(' || *q == ')') *q = ',';
    } else {
        int at = nar_line < 0 ? 0 : nar_line + nar_n, gap = 0;
        const char *l;
        while (at < it->n && !lines[it->first + at][0]) { at++; gap = 1; }      /* blank lines between verses */
        if (at >= it->n) { nar_stop(); reader_show(); return; }
        if (gap && nar_n) { nar_line = at; nar_n = 0; nar_until = t + 0.5; return; }   /* a breath at each break */
        nar_line = at; nar_n = 1;
        l = lines[it->first + at];
        sprintf(say, "%.150s", l);
        /* add the next line when this one stops mid-sentence and the two are short enough to say in one go */
        while (nar_line + nar_n < it->n) {
            const char *nx = lines[it->first + nar_line + nar_n];
            int n = (int)strlen(say);
            char e = n ? say[n - 1] : '.';
            if (!nx[0] || e == '.' || e == '!' || e == '?' || e == ';' || e == ':' || e == ',' || n + 1 + (int)strlen(nx) > 100) break;
            strcat(say, " "); strcat(say, nx); nar_n++;
        }
        if (nar_line < rd_top || nar_line + nar_n > rd_top + ROWS - 5) {            /* keep the line being read on the page */
            int max = it->n - (ROWS - 3);
            rd_top = nar_line - 2;
            if (rd_top > max) rd_top = max;
            if (rd_top < 0) rd_top = 0;
        }
    }
    if (nar_pcm) { audio_stop_pcm(); free(nar_pcm); nar_pcm = NULL; }
    sb_prefill();
    nar_pcm = talker_say(say, 22050, &len);
    if (nar_pcm && len > 0) { audio_play_pcm(nar_pcm, len, 1.0f); nar_until = t + len / 22050.0 + 0.3; }
    else nar_until = t + 0.2;
    reader_show();
}
static void reader_show(void)
{
    int i;
    cls();
    if (rd_item < 0) {
        center(1, app_name[app], PAL_YELLOW);
        for (i = 0; i < rd_n; i++) { char b[COLS + 1]; sprintf(b, " %d. %.54s", i + 1, items[rd_list[i]].title); put(4 + i * 2, 1, b, PAL_GREEN); }
        hi_row = 4 + sel * 2;
        center(ROWS - 1, "Up/Down, Enter = read      Esc = back to the disks", PAL_AMBERDIM);
    } else {
        const Item *it = &items[rd_item];
        char b[COLS + 1];
        sprintf(b, "%.58s", it->title); put(0, 1, b, nar_on && nar_line == -1 ? PAL_WHITE : PAL_YELLOW);
        for (i = 0; i < ROWS - 3 && rd_top + i < it->n; i++) {
            int ln = rd_top + i, reading = nar_on && nar_line >= 0 && ln >= nar_line && ln < nar_line + nar_n;
            put(2 + i, 1, lines[it->first + ln], reading ? PAL_WHITE : PAL_GREEN);
        }
        sprintf(b, "%s  Up/Dn PgUp/PgDn  Esc=list  %d/%d", !talker_available() ? "(no voice driver)" : nar_on ? "S=stop reading" : "S=read aloud", rd_top + 1, it->n);
        center(ROWS - 1, b, PAL_AMBERDIM);
    }
}
static void reader_start(char kind)
{
    int i;
    rd_n = 0; rd_item = -1; sel = 0;
    for (i = 0; i < nitems && rd_n < 12; i++) if (items[i].kind == kind) rd_list[rd_n++] = i;
    reader_show();
}
static void reader_scroll(int d)
{
    const Item *it = &items[rd_item];
    int max = it->n - (ROWS - 3);
    rd_top += d;
    if (rd_top > max) rd_top = max;
    if (rd_top < 0) rd_top = 0;
    reader_show();
}

/* ---- paint ---- */
#define CW 480
#define CH 256
static unsigned char *canvas = NULL;
static int pcol[14], p_ink = 1, p_size = 2, p_lx = -1, p_ly = -1, p_snow = 0;
static void paint_clear(void) { memset(canvas, pcol[0], CW * CH); scr_dirty = 1; }      /* a black screen; white is the first pen, black the eraser */
static void paint_dab(int x, int y)
{
    int r = p_size, dx, dy;
    for (dy = -r; dy <= r; dy++)
        for (dx = -r; dx <= r; dx++) {
            int px = x + dx, py = y + dy;
            if (dx * dx + dy * dy > r * r + 1 || px < 0 || py < 0 || px >= CW || py >= CH) continue;
            if (p_snow && (rand() & 7)) continue;
            canvas[py * CW + px] = (unsigned char)(p_snow ? PAL_WHITE : pcol[p_ink]);
        }
}
static void paint_line(int x0, int y0, int x1, int y1)
{
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0), i;
    for (i = 0; i <= n; i++) paint_dab(x0 + (x1 - x0) * i / (n ? n : 1), y0 + (y1 - y0) * i / (n ? n : 1));
    dirty_add(R_SCR.x + (x0 < x1 ? x0 : x1) - 12, R_SCR.y + (y0 < y1 ? y0 : y1) - 12, abs(x1 - x0) + 24, abs(y1 - y0) + 24);
}

/* ---- sing-along: every syllable is spoken by SBTALKER, then re-pitched to its note ---- */
#define MAXSYL 256
static struct { short *pcm; int n, note, len8, gate8, line, pre, cont; double at; const char *word; } syl[MAXSYL];
static int nsyl = 0, sg_state = 0, sg_i = 0, sg_bpm = 120, sg_song = -1;   /* 0 list, 1 loading, 2 singing, 3 done */
static double sg_t0 = 0, sg_unit = 0.25;
static float sg_hz = 110;            /* the pitch of the tune's middle note, in the singer's octave */
static struct { char text[32]; short *pcm; int n; } sg_cache[8];
static int sg_list[12], sg_n = 0;
static char sg_words[MAXSYL][32];
static int sg_resume = 0;

static void sing_free(void)
{
    int i;
    audio_stop_pcm();                               /* nothing may still be playing from these buffers */
    for (i = 0; i < nsyl; i++) { free(syl[i].pcm); syl[i].pcm = NULL; }
    nsyl = 0;
    for (i = 0; i < 8; i++) { free(sg_cache[i].pcm); memset(&sg_cache[i], 0, sizeof(sg_cache[i])); }
    if (sg_resume) { music_play(1); sg_resume = 0; }   /* the tape carries on */
}
/* a space after each word, but not inside "mer-ry" nor before the ~ of a held note */
#define SG_GAP(i) (syl[i].word[n - 1] != '-' && !(i + 1 < nsyl && syl[i + 1].cont && syl[i + 1].line == syl[i].line))
static void sing_show(void)
{
    int i;
    cls();
    center(1, "SING WITH DR. SBAITSO", PAL_YELLOW);
    if (!talker_available()) {
        center(6, "This disk needs the SBTALKER voice driver,", PAL_GREEN);
        center(7, "which was not found next to XMAS.EXE.", PAL_GREEN);
        center(ROWS - 1, "Esc = back to the disks", PAL_AMBERDIM);
        return;
    }
    if (sg_state == 0) {
        for (i = 0; i < sg_n; i++) { char b[COLS + 1]; sprintf(b, " %d. %.50s", i + 1, items[sg_list[i]].title); put(sg_n > 7 ? 3 + i : 4 + i * 2, 1, b, PAL_GREEN); }
        hi_row = sg_n > 7 ? 3 + sel : 4 + sel * 2;
        center(ROWS - 1, "Up/Down, Enter = sing      Esc = back to the disks", PAL_AMBERDIM);
    } else if (sg_state == 1) {
        char b[COLS + 1];
        int k, w = nsyl ? 40 * sg_i / nsyl : 0;
        center(5, items[sg_song].title, PAL_CYAN);
        center(8, "Dr. Sbaitso is warming up his voice...", PAL_GREEN);
        b[0] = '['; for (k = 0; k < 40; k++) b[1 + k] = k < w ? '#' : '.'; b[41] = ']'; b[42] = 0;
        center(10, b, PAL_AMBER);
    } else {
        int cur = -1, ln, row = 5, k;
        double e = real_t - sg_t0, at = 0;
        for (i = 0; i < nsyl; i++) { if (e >= at) cur = i; at += syl[i].len8 * sg_unit; }
        center(2, items[sg_song].title, PAL_CYAN);
        ln = cur >= 0 ? syl[cur].line : 0;
        for (k = ln - 1; k <= ln + 2; k++, row += 2) {            /* previous, current and coming lines */
            int c = 0, w = 0, n;
            if (k < 0) continue;
            for (i = 0; i < nsyl; i++) if (syl[i].line == k) { n = (int)strlen(syl[i].word); w += n + SG_GAP(i); }
            c = w < COLS ? (COLS - w) / 2 : 0;
            for (i = 0; i < nsyl; i++) if (syl[i].line == k) {      /* "mer-" + "ry" reads as one word */
                n = (int)strlen(syl[i].word);
                put(row, c, syl[i].word, k == ln && i == cur ? PAL_YELLOW : k == ln ? PAL_WHITE : PAL_GREEN);
                c += n + SG_GAP(i);
            }
        }
        center(ROWS - 1, sg_state == 3 ? "Bravo!   Enter = again   Esc = song list" : "Esc = stop", PAL_AMBERDIM);
    }
}
static void sing_begin(int item)
{
    const Item *it = &items[item];
    int ln, lo = 127, hi = 0;
    sing_free();
    sg_song = item; sg_bpm = it->bpm; sg_unit = 30.0 / sg_bpm / it->units; sg_i = 0; sg_state = 1;
    for (ln = 0; ln < it->n; ln++) {
        const char *p = lines[it->first + ln];
        while (*p && nsyl < MAXSYL) {
            static const int pcs[7] = {9, 11, 0, 2, 4, 5, 7};
            int note, k = 0;
            while (*p == ' ') p++;
            if (!*p) break;
            if ((*p < 'A' || *p > 'G') && *p != 'R') { while (*p && *p != ' ') p++; continue; }      /* not a note: skip the token */
            note = -1000;                 /* R:duration:... is a silent rest */
            if (*p == 'R') p++;
            else {
                note = pcs[*p - 'A']; p++;
                if (*p == '#') { note++; p++; }
                note += 12 * (*p++ - '0' + 1);
            }
            if (*p == ':') p++;
            syl[nsyl].len8 = (int)strtol(p, (char **)&p, 10);
            if (*p == ':') p++;
            while (*p && *p != ' ' && *p != ':') { if (k < 31) sg_words[nsyl][k++] = *p; p++; }
            sg_words[nsyl][k] = 0;
            syl[nsyl].gate8 = syl[nsyl].len8;
            if (*p == ':') { p++; syl[nsyl].gate8 = (int)strtol(p, (char **)&p, 10); }
            if (syl[nsyl].len8 <= 0) syl[nsyl].len8 = 1;
            if (syl[nsyl].gate8 < 1 || syl[nsyl].gate8 > syl[nsyl].len8) syl[nsyl].gate8 = syl[nsyl].len8;
            { int q; for (q = 0; sg_words[nsyl][q]; q++) if (sg_words[nsyl][q] == '_') sg_words[nsyl][q] = ' '; }
            syl[nsyl].note = note; syl[nsyl].line = ln; syl[nsyl].word = sg_words[nsyl]; syl[nsyl].pcm = NULL; syl[nsyl].n = 0;
            if (note >= 0 && note < lo) lo = note;
            if (note > hi) hi = note;
            nsyl++;
        }
    }
    for (ln = 0; ln < nsyl; ln++) if (syl[ln].note >= 0) syl[ln].note -= (lo + hi) / 2;      /* semitones from the middle of the tune */
    sg_hz = 440.0f * powf(2.0f, ((lo + hi) / 2 - 69) / 12.0f);   /* the written key, moved by octaves to suit the voice */
    while (sg_hz > 116 * 1.414f) sg_hz /= 2;
    while (sg_hz < 116 / 1.414f) sg_hz *= 2;
    { double at = 0; for (ln = 0; ln < nsyl; ln++) { syl[ln].at = at; syl[ln].pre = 0; at += syl[ln].len8 * sg_unit; } }
    for (ln = 1; ln < nsyl; ln++) {               /* "night-" then "-": one word held over both notes */
        syl[ln].cont = syl[ln].note != -1000 && syl[ln - 1].note != -1000 && sg_words[ln][0] == '-' && (sg_words[ln][1] == 0 || sg_words[ln][1] == '=');
        if (syl[ln].cont) {
            char *e = strchr(sg_words[ln - 1], '='), *h;
            if (!syl[ln - 1].cont) { h = e ? e - 1 : sg_words[ln - 1] + strlen(sg_words[ln - 1]) - 1; if (h > sg_words[ln - 1] && *h == '-') memmove(h, h + 1, strlen(h)); }
            strcpy(sg_words[ln], "~");            /* shown as a held note */
        }
    }
    syl[0].cont = 0;
    if (music_playing()) sg_resume = 1;
    music_play(0);                                                       /* the tape steps aside for the singer */
    sing_show();
}
static void sing_make(int i)      /* speak one syllable and bend it to its note */
{
    char say[32], *eq;
    short *pcm, *out;
    int n = 0, a = 0, b, k, on, maxn, cache;
    float ratio = powf(2.0f, syl[i].note / 12.0f);
    if (syl[i].note == -1000 || syl[i].cont) return;              /* a held note is sung with its word */
    strcpy(say, syl[i].word);
    eq = strchr(say, '=');
    if (eq) { memmove(say, eq + 1, strlen(eq)); eq = strchr(sg_words[i], '='); if (eq) *eq = 0; }   /* shown=spoken */
    sb_prefill();
    for (cache = 0; cache < 8; cache++) if (sg_cache[cache].pcm && !strcmp(sg_cache[cache].text, say)) break;
    if (cache == 8) {
        cache = i % 8; free(sg_cache[cache].pcm); sg_cache[cache].pcm = NULL;
        pcm = talker_say_raw(say, 22050, &n);
        if (!pcm || n < 200) { free(pcm); return; }
        strcpy(sg_cache[cache].text, say); sg_cache[cache].pcm = pcm; sg_cache[cache].n = n;
    }
    pcm = sg_cache[cache].pcm; n = sg_cache[cache].n;
    {
        float hz[8]; int upto[8], ns = 0;                         /* this note and any it is held over */
        do {
            int j = i + ns;
            hz[ns] = sg_hz * powf(2.0f, syl[j].note / 12.0f);
            upto[ns] = (int)((syl[j].at - syl[i].at + (j + 1 < nsyl && syl[j + 1].cont ? syl[j].len8 : syl[j].gate8) * sg_unit) * 22050);
            ns++;
        } while (ns < 8 && i + ns < nsyl && syl[i + ns].cont);
        maxn = upto[ns - 1];
        if (maxn > 22050 * 6) maxn = upto[ns - 1] = 22050 * 6;
        out = talker_sing_pcm(pcm, n, hz, upto, ns, 0.3f, &on);
    }
    if (out) {                                                    /* sung: exact pitch, vowel held */
        int lim = (int)(0.12 * 22050), j = i - 1;
        if (lim > (int)(syl[i].len8 * sg_unit * 22050 / 3)) lim = (int)(syl[i].len8 * sg_unit * 22050 / 3);
        while (j >= 0 && syl[j].note == -1000) j--;
        if (j >= 0 && lim > (int)(syl[j].len8 * sg_unit * 22050 / 3)) lim = (int)(syl[j].len8 * sg_unit * 22050 / 3);
        syl[i].pre = on < lim ? on : lim;                         /* consonants before the beat... */
        while (j >= 0 && !syl[j].pcm) j--;                        /* (the word sounding then may be held from earlier) */
        if (syl[i].pre && j >= 0) {                               /* ...so the last note lets go a little sooner */
            int cut = (int)((syl[i].at - syl[j].at) * 22050) - syl[i].pre;
            if (cut < syl[j].n && cut > 400) {
                syl[j].n = cut;
                for (k = cut - 180; k < cut; k++) if (k >= 0) syl[j].pcm[k] = (short)(syl[j].pcm[k] * (cut - k) / 180.0f);
            }
        }
        on = maxn;
        for (k = 0; k < on; k++) {
            if (k < 80) out[k] = (short)(out[k] * k / 80.0f);
            if (k > on - 180) out[k] = (short)(out[k] * (on - k) / 180.0f);
        }
        syl[i].pcm = out; syl[i].n = on;
        return;
    }
    b = n;
    while (a < n - 1 && abs(pcm[a]) < 500) a++;                  /* trim the silence around the word */
    while (b > a + 1 && abs(pcm[b - 1]) < 500) b--;
    on = (int)((b - a) / ratio);
    if (on > 22050 * 3) on = 22050 * 3;
    out = malloc((on + 1) * sizeof(short));
    if (!out) return;
    for (k = 0; k < on; k++) {
        float sp = a + k * ratio;
        int s0 = (int)sp;
        float fr = sp - s0, v = pcm[s0] * (1 - fr) + pcm[s0 + 1 < n ? s0 + 1 : s0] * fr;
        out[k] = (short)v;
    }
    if (maxn > 0 && abs(maxn - on) > 220) {
        short *fit;
        int target = maxn > on * 4 ? on * 4 : maxn;
        fit = talker_fit_pcm(out, on, target);
        if (fit) { free(out); out = fit; on = target; }
        else if (on > maxn) on = maxn;
    }
    for (k = 0; k < on; k++) {
        if (k < 80) out[k] = (short)(out[k] * k / 80.0f);
        if (k > on - 180) out[k] = (short)(out[k] * (on - k) / 180.0f);
    }
    syl[i].pcm = out; syl[i].n = on;
}

/* ---- letter to Santa ---- */
#define LROWS 12
#define LCOLS 46
static char let[LROWS][LCOLS + 1];
static int l_r = 2, l_c = 0, l_mode = 0, l_printed = 0;      /* mode 0 writing, 1 printed-page preview, 2 the mail film */
static char l_msg[64];
static double l_t0 = 0;
static int l_scene = -1, l_typed = 0;
static int l_kind = 0;           /* 0 a letter to Santa, 1 a Christmas letter to anybody (F4) */
static const char *const l_dear[2] = {"Dear Santa,", "Dear Family,"};
static void letter_show(void)
{
    int i;
    cls();
    center(0, l_kind ? "A CHRISTMAS LETTER" : "LETTER TO SANTA", PAL_YELLOW);
    for (i = 0; i < LROWS; i++) put(2 + i, 6, let[i], PAL_WHITE);
    put(2 + l_r, 4, ">", PAL_AMBER);
    center(ROWS - 3, l_msg, PAL_CYAN);
    put(ROWS - 1, 2, "[F2 PRINT]", PAL_YELLOW);
    if (!l_kind) put(ROWS - 1, 15, "[F3 MAIL TO SANTA]", PAL_YELLOW);
    put(ROWS - 2, 2, l_kind ? "[F4 WRITE TO SANTA INSTEAD]" : "[F4 WRITE A CHRISTMAS LETTER TO ANYONE]", PAL_AMBER);
    put(ROWS - 1, 35, "Esc = back to the disks", PAL_AMBERDIM);
}

/* ---- the mail film: text mode, half-block pixels ---- */
static void mfill(int c) { memset(tx, 0xDF, sizeof tx); memset(tfg, c, sizeof tfg); memset(tbg, c, sizeof tbg); }
static void mpx(int x, int y, int c)
{
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS * 2) return;
    if (y & 1) tbg[y >> 1][x] = (unsigned char)c; else tfg[y >> 1][x] = (unsigned char)c;
}
static void mrect(int x, int y, int w, int h, int c) { int i, j; for (j = 0; j < h; j++) for (i = 0; i < w; i++) mpx(x + i, y + j, c); }
static void mtext(int row, int col, const char *s, int fg) { put(row, col, s, fg); }
static void mtri(int cx, int y0, int rows, int grow, int c)       /* a triangle, apex up, widening by 'grow' a row */
{
    int j;
    for (j = 0; j < rows; j++) mrect(cx - j * grow, y0 + j, j * grow * 2 + 1, 1, c);
}
static void mstars(float e)
{
    int i;
    for (i = 0; i < 24; i++) {
        int tw = (i + (int)(e * 3)) % 7;
        mtext((i * 5) % 9, (i * 37 + 11) % COLS, tw == 0 ? "+" : tw < 3 ? "\xF9" : ".", tw < 2 ? PAL_WHITE : PAL_GRAY);
    }
}
static void menvelope(int x, int y, int w, int h)
{
    int i;
    mrect(x, y, w, h, c_cream);
    for (i = 0; i < w / 2; i++) { mpx(x + i, y + i * h / w, c_cream_d); mpx(x + w - 1 - i, y + i * h / w, c_cream_d); }
}
static void mail_frame(float e)
{
    static const char *addr[4] = {"SANTA CLAUS", "THE WORKSHOP", "1 REINDEER LANE", "NORTH POLE  H0H 0H0"};
    int scene = e < 3.4f ? 0 : e < 8.2f ? 1 : e < 14.6f ? 2 : 3, x, y, i;
    if (scene != l_scene) {
        l_scene = scene; l_typed = 0;
        audio_sfx(scene == 0 ? SFX_RATTLE : scene == 2 ? SFX_WHOOSH : SFX_TING);
    }
    if (scene == 0) {                                   /* the letter slides into its envelope */
        float k = e / 2.2f;
        int py = 2 + 2 * (int)((k > 1 ? 1 : k) * 8);
        mfill(c_navy); mstars(e);
        mrect(14, 20, 32, 14, c_cream_d);
        if (e < 2.4f) {
            mtri(30, 12, 8, 2, c_cream_d);
            mrect(20, py, 20, 16, PAL_WHITE);
            for (i = 0; i < 6 && py / 2 + 1 + i < 12; i++) {
                char b[20];
                sprintf(b, "%.18s", let[i]);
                mtext(py / 2 + 1 + i, 21, b, c_ink);
            }
        }
        mrect(14, 24, 32, 10, c_cream);
        for (i = 0; i < 16; i++) { mpx(14 + i, 33 - i * 6 / 15, c_cream_d); mpx(45 - i, 33 - i * 6 / 15, c_cream_d); }
        if (e >= 2.4f) {
            for (y = 0; y < 8; y++) { mrect(14 + y * 2, 24 + y, 32 - y * 4, 1, c_cream); mpx(14 + y * 2, 24 + y, c_cream_d); mpx(45 - y * 2, 24 + y, c_cream_d); }
            if (e > 2.8f) { mrect(29, 29, 3, 3, PAL_RED); if (!l_typed) { l_typed = 1; audio_sfx(SFX_CLUNK); } }
        }
        mtext(17, 11, e < 2.4f ? "Folding your letter into an envelope..." : "        Sealed with a kiss.            ", PAL_YELLOW);
    } else if (scene == 1) {                            /* the address goes on */
        float f = e - 3.4f;
        int n = (int)(f * 17), done = 0;
        mfill(c_navy);
        mrect(5, 5, 50, 26, c_cream);
        for (x = 5; x < 55; x++) { int c = ((x - 5) / 2) % 3; c = c == 0 ? PAL_RED : c == 1 ? c_cream : PAL_BLUE; mpx(x, 5, c); mpx(x, 30, c); }
        for (y = 5; y < 31; y++) { int c = ((y - 5) / 2) % 3; c = c == 0 ? PAL_RED : c == 1 ? c_cream : PAL_BLUE; mpx(5, y, c); mpx(54, y, c); }
        mrect(44, 8, 8, 8, PAL_WHITE); mrect(45, 9, 6, 6, PAL_RED);           /* the stamp: a little tree */
        mrect(47, 10, 2, 1, PAL_GREEN); mrect(46, 11, 4, 1, PAL_GREEN); mrect(47, 12, 2, 1, PAL_GREEN); mrect(46, 13, 4, 1, PAL_GREEN);
        mtext(4, 8, "from: the living room", c_ink);
        for (i = 0; i < 4; i++) {
            char b[24];
            int len = (int)strlen(addr[i]), k = n - done;
            if (k > 0) { sprintf(b, "%.*s", k > len ? len : k, addr[i]); mtext(8 + i, 18, b, c_ink); }
            done += len;
        }
        if (n < done && n / 2 != l_typed) { l_typed = n / 2; audio_sfx(SFX_KEY); }
        if (f > 3.5f) {
            if (l_typed != -1) { l_typed = -1; audio_sfx(SFX_CLUNK); }
            mtext(4, 33, "~~~~~~~~~", c_ink); mtext(5, 33, "(DEC  24)", PAL_RED); mtext(6, 33, "~~~~~~~~~", c_ink);
        }
        mtext(17, 16, "To: Santa Claus, North Pole", PAL_YELLOW);
    } else if (scene == 2) {                            /* over the hills */
        float f = e - 8.2f, sc = f * 14;
        int ex = 24 + (int)(4 * sinf(f * 0.9f)), ey = 12 + (int)(2.5f * sinf(f * 3)), wing = (int)(f * 8) & 1;
        mfill(c_night); mstars(e);
        for (y = -4; y <= 4; y++) for (x = -4; x <= 4; x++)
            if (x * x + y * y <= 17 && (x + 2) * (x + 2) + y * y > 11) mpx(48 + x, 7 + y, PAL_SNOW2);
        for (x = 0; x < COLS; x++) { int h = 25 + (int)(3 * sinf((x + sc * 0.4f) * 0.18f)); mrect(x, h, 1, 38 - h, c_hill); }
        for (x = 0; x < COLS; x++) { int h = 31 + (int)(2.5f * sinf((x + sc) * 0.3f)); mrect(x, h, 1, 38 - h, PAL_SNOW); }
        for (i = 0; i < 4; i++) {
            int px = ((i * 23 - (int)sc) % 92 + 92) % 92 - 16, h = 31 + (int)(2.5f * sinf((px + sc) * 0.3f));
            mtri(px, h - 7, 3, 1, c_pine); mtri(px, h - 5, 4, 1, c_pine); mrect(px, h - 1, 1, 2, c_brown);
            mpx(px, h - 7, PAL_SNOW);
        }
        if (f > 4.2f) {                                 /* the signpost comes by */
            int px = 66 - (int)((f - 4.2f) * 14);
            mrect(px, 22, 1, 10, c_brown);
            for (i = 0; i < 12; i++) if (px - 6 + i >= 0 && px - 6 + i < COLS) { tx[11][px - 6 + i] = (unsigned char)" NORTH POLE "[i]; tfg[11][px - 6 + i] = PAL_WHITE; tbg[11][px - 6 + i] = (unsigned char)c_brown; }
        }
        for (i = 0; i < 4; i++) mtext(ey / 2 + (i & 1), ex - 3 - i * 2, ((i + (int)(f * 6)) & 1) ? "*" : ".", PAL_YELLOW);
        menvelope(ex, ey, 8, 5);
        mrect(ex - 2, ey - wing * 2, 2, 1, PAL_WHITE); mrect(ex + 8, ey - wing * 2, 2, 1, PAL_WHITE);
        mpx(ex - 1, ey + 1 - wing, PAL_WHITE); mpx(ex + 8, ey + 1 - wing, PAL_WHITE);
        for (i = 0; i < 26; i++) {      /* snow, scattered: a new column each time a flake comes round */
            float fall = f * (7 + snow_hash(i) % 9) + snow_hash(i * 7 + 3) % 38;
            int lap = (int)(fall / 38);
            mpx((int)(snow_hash(i * 131 + lap * 977) % COLS + 600 - (int)(f * 4)) % COLS, (int)fall % 38, PAL_WHITE);
        }
        mtext(18, 10, "Over the snowy hills to the North Pole...", c_ink);
    } else {                                            /* Santa's workshop */
        float f = e - 14.6f;
        mfill(c_night); mstars(e);
        mrect(0, 30, COLS, 8, PAL_SNOW);
        for (x = 0; x < COLS; x++) if ((x * 7) % 11 < 4) mpx(x, 29, PAL_SNOW);
        for (y = 14; y < 30; y++) mrect(8, y, 2, 1, (y / 2) & 1 ? PAL_RED : PAL_WHITE);      /* the Pole itself */
        mrect(7, 12, 4, 2, c_gold);
        mrect(38, 7, 3, 7, c_brick); mrect(37, 6, 5, 1, PAL_SNOW);
        for (i = 0; i < 3; i++) mtext(2 - i, 39 + i + (int)(1.5f * sinf(f * 2 + i)), i ? "\xB0" : "\xB1", PAL_LGRAY);
        mrect(18, 17, 26, 13, c_brick);
        for (y = 0; y < 9; y++) mrect(31 - y * 2 - 1, 8 + y, y * 4 + 3, 1, y == 8 ? c_brown : PAL_SNOW);
        for (i = 0; i < 2; i++) mrect(21 + i * 16, 21, 4, 4, ((int)(f * 5) + i * 3) % 7 ? PAL_YELLOW : PAL_AMBER);
        mrect(29, 22, 5, 8, c_brown); mpx(32, 26, c_gold);
        mtext(9, 23, "SANTA'S WORKSHOP", PAL_YELLOW);
        mtri(51, 14, 4, 1, c_pine); mtri(51, 17, 5, 1, c_pine); mtri(51, 21, 6, 1, c_pine); mrect(51, 27, 1, 3, c_brown); mpx(51, 14, PAL_SNOW);
        mrect(12, 24, 5, 4, PAL_BLUE); mrect(14, 28, 1, 2, c_brown); mrect(12, 23, 5, 1, PAL_SNOW);     /* the mailbox */
        if (f < 2.2f) {
            menvelope(40 - (int)(f / 2.2f * 27), 4 + (int)(f / 2.2f * 17), 6, 4);
            mpx(17, 26, PAL_RED);
            mtext(17, 14, "Arriving at Santa's workshop...", c_ink);
        } else {
            if (!l_typed) { l_typed = 1; audio_sfx(SFX_JINGLE); audio_sfx(SFX_CHIME); }
            mrect(17, 22, 1, 3, PAL_RED);                                    /* flag up */
            if (f > 3.2f) {                                                  /* Santa comes out and waves */
                int w = (int)(f * 4) & 1;
                mrect(30, 20, 3, 1, PAL_RED); mpx(33, 20, PAL_WHITE); mrect(30, 21, 3, 1, PAL_WHITE);
                mrect(30, 22, 3, 1, c_skin); mrect(30, 23, 3, 1, PAL_WHITE);
                mrect(29, 24, 5, 4, PAL_RED); mrect(29, 26, 5, 1, PAL_BLACK); mpx(31, 26, c_gold);
                mrect(29, 28, 2, 2, PAL_BLACK); mrect(32, 28, 2, 2, PAL_BLACK);
                mpx(34, 24 - w, PAL_RED); mpx(35, 23 - w * 2, PAL_WHITE);
                if (f > 4.2f) mrect(26, 24, 3, 2, c_cream);
                mtext(17, 10, "Santa has your letter.  Merry Christmas!", c_ink);
                if (f > 4.6f && ((int)(f * 2) & 1)) mtext(18, 24, "press any key", PAL_BLUE);
            } else mtext(17, 25, "Delivered!", c_ink);
        }
    }
    scr_dirty = 1;
}
static void letter_mail(void)
{
    l_mode = 2; l_t0 = now_t; l_scene = -1;
    mail_frame(0);
}
static void letter_start(void)
{
    if (!let[0][0]) { strcpy(let[0], l_dear[l_kind]); l_r = 2; l_c = 0; }
    l_mode = 0; l_msg[0] = 0;
    letter_show();
}
/* The printed page, drawn wherever it is asked for: the same picture on the screen, on
   paper and in the browser's print window, so what comes out of the printer is the demo's
   own artwork rather than a drawing made of asterisks. */
#define LPAGE_W 440
#define LPAGE_H 570             /* portrait, the shape of a sheet of letter paper (8.5 x 11) */
static void letter_page(int px, int py)
{
        const Asset *hd = dat_find("lt_header"), *c0 = dat_find("lt_c0"), *c2 = dat_find("lt_c2"), *c3 = dat_find("lt_c3");
        const Asset *bh = dat_find("lt_bh"), *bv = dat_find("lt_bv"), *stp = dat_find("lt_stamp"), *seal = dat_find("lt_seal");
        const Asset *cat = dat_find("lt_cat"), *pol = dat_find("lt_polaroid");
        int pw = LPAGE_W, ph = LPAGE_H, i;
        if (!cat) cat = dat_find("cat_0");
        if (!pol) pol = dat_find("w_card1");
        gfx_fill(px, py, pw, ph, c_paper);
        if (bh && bv) {                                           /* holly border, corner ornaments */
            for (i = 48; i + 48 <= pw - 48; i += 48) { gfx_blit(bh, px + i, py + 3); gfx_blit(bh, px + i, py + ph - 15); }
            for (i = 48; i + 48 <= ph - 48; i += 48) { gfx_blit(bv, px + 3, py + i); gfx_blit(bv, px + pw - 15, py + i); }
        } else {
            for (i = 0; i < pw; i += 12) { gfx_fill(px + i + 2, py + 3, 6, 4, PAL_GREEN); gfx_fill(px + i + 8, py + ph - 6, 3, 3, PAL_RED); }
        }
        if (c0) gfx_blit(c0, px, py);
        if (c2) gfx_blit(c2, px, py + ph - c2->h);
        if (c3) gfx_blit(c3, px + pw - c3->w, py + ph - c3->h);
        if (hd) gfx_blit(hd, px + (pw - hd->w) / 2, py + 20);
        gfx_text8(px + (pw - 20 * 8) / 2, py + 72, "MERRY CHRISTMAS 2026", PAL_RED);
        if (stp && !l_kind) gfx_blit(stp, px + pw - stp->w - 22, py + 22);          /* a stamp only on the way to the North Pole */
        for (i = 0; i < LROWS; i++) {                             /* ruled lines, like a sheet of writing paper */
            gfx_fill(px + 40, py + 128 + i * 26, pw - 80, 1, c_rule);
            gfx_text8(px + 44, py + 118 + i * 26, let[i], c_ink);
        }
        if (pol) gfx_blit(pol, px + 64, py + ph - pol->h - 44);
        if (cat) gfx_blit(cat, px + pw / 2 - cat->w / 2, py + ph - cat->h - 40);
        if (seal) gfx_blit(seal, px + pw - seal->w - 64, py + ph - seal->h - 46);
}

/* ---- printing the page as a picture ----------------------------------------------
 * The letter used to go to the printer as a drawing made of asterisks and slashes.  It
 * is a picture on the screen, so now it goes out as one: the page is drawn into the back
 * buffer, read back, and sent as bit images - eight rows of dots to a pass, the way a
 * dot-matrix printer takes them.  The same pixels are saved as LETTER.BMP, which is what
 * the web page prints. */
static unsigned char page_px[LPAGE_H][LPAGE_W];
static int ink_cut = 128;

/* ---- the colour ribbon ----------------------------------------------------------
 * A four-colour ribbon carries black, magenta, cyan and yellow, and the printer makes
 * violet, red and green by striking the same line twice.  ESC/P numbers them 0-6 in
 * that order, so a palette entry only has to say which of the seven it is nearest -
 * or that it is paper, and nothing is struck at all. */
#define PRN_COLS 7
static const unsigned char prn_rgb[PRN_COLS][3] = {
    {  0,   0,   0},      /* 0 black   */
    {224,   0, 120},      /* 1 magenta */
    {  0, 160, 224},      /* 2 cyan    */
    {112,  60, 168},      /* 3 violet  */
    {248, 224,   0},      /* 4 yellow  */
    {224,  48,  48},      /* 5 red     */
    {  0, 160,  80}       /* 6 green   */
};
static signed char ink_col[256];          /* ribbon colour per palette entry, -1 for paper */

static void ribbon_map(void)
{
    int i, c;
    for (i = 0; i < 256; i++) {
        const unsigned char *p = dat_palette + i * 3;
        long best = -1;
        int pick = 0, lum = (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8;
        /* Paper is paper: anything this pale is left unstruck, so the page does not come
           out as a solid block of ink the way a photograph would. */
        if (lum >= 200 && p[0] > 150 && p[1] > 150 && p[2] > 150) { ink_col[i] = -1; continue; }
        for (c = 0; c < PRN_COLS; c++) {
            long dr = (long)p[0] - prn_rgb[c][0], dg = (long)p[1] - prn_rgb[c][1], db = (long)p[2] - prn_rgb[c][2];
            long d = dr * dr * 3 + dg * dg * 6 + db * db;          /* eye-weighted */
            if (best < 0 || d < best) { best = d; pick = c; }
        }
        ink_col[i] = (signed char)pick;
    }
}
static void letter_grab(void)
{
    Rect full;
    int y, x, lo = 255, hi = 0;
    full.x = 0; full.y = 0; full.w = SCR_W; full.h = SCR_H;
    gfx_clip(&full);
    letter_page(0, 0);
    for (y = 0; y < LPAGE_H; y++) memcpy(page_px[y], back + y * SCR_W, LPAGE_W);
    for (y = 0; y < LPAGE_H; y += 3)             /* where the ink is, on this palette */
        for (x = 0; x < LPAGE_W; x += 3) {
            const unsigned char *p = dat_palette + page_px[y][x] * 3;
            int l = (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8;
            if (l < lo) lo = l;
            if (l > hi) hi = l;
        }
    ink_cut = lo + (hi - lo) * 55 / 100;
    ribbon_map();
    dirty_all();
}
static int is_ink(unsigned char c)
{
    const unsigned char *p = dat_palette + c * 3;
    return ((p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8) < ink_cut;
}
static void bmp_put(FILE *f, unsigned long v, int n) { while (n--) { fputc((int)(v & 255), f); v >>= 8; } }
static int letter_bmp(const char *path)
{
    FILE *f = fopen(path, "wb");
    static unsigned long copy = 0;               /* in the header's spare field: the web page sees each Print as new */
    int x, y;
    unsigned long off = 14 + 40 + 1024, sz = off + (unsigned long)LPAGE_W * LPAGE_H;
    if (!f) return 0;
    fputc('B', f); fputc('M', f);
    bmp_put(f, sz, 4); bmp_put(f, ++copy, 4); bmp_put(f, off, 4);
    bmp_put(f, 40, 4); bmp_put(f, LPAGE_W, 4); bmp_put(f, LPAGE_H, 4);
    bmp_put(f, 1, 2); bmp_put(f, 8, 2); bmp_put(f, 0, 4);
    bmp_put(f, (unsigned long)LPAGE_W * LPAGE_H, 4);
    bmp_put(f, 2835, 4); bmp_put(f, 2835, 4); bmp_put(f, 256, 4); bmp_put(f, 256, 4);
    for (x = 0; x < 256; x++) {                  /* the palette, as BMP wants it: B G R 0 */
        const unsigned char *p = dat_palette + x * 3;
        fputc(p[2], f); fputc(p[1], f); fputc(p[0], f); fputc(0, f);
    }
    for (y = LPAGE_H - 1; y >= 0; y--) fwrite(page_px[y], 1, LPAGE_W, f);   /* bottom up */
    return fclose(f) == 0;
}
static int lpt_byte(int c)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0; r.h.al = (unsigned char)c; r.x.dx = 0;
    __dpmi_int(0x17, &r);
    return (r.h.ah & 0x29) == 0;
}
static int letter_graphics(void)                 /* the page, as dots, down the printer */
{
    static const char head[] = "\033@\0333\030";          /* reset, 24/216in line feed */
    int band, col, k, i;
    for (i = 0; head[i]; i++) if (!lpt_byte(head[i])) return 0;
    for (band = 0; band * 8 < LPAGE_H; band++) {
        int n = LPAGE_W * 2;
        if (!lpt_byte(27) || !lpt_byte('*') || !lpt_byte(1) ||
            !lpt_byte(n & 255) || !lpt_byte(n >> 8)) return 0;
        for (col = 0; col < n; col++) {
            int sx = col / 2, b = 0;
            for (k = 0; k < 8; k++) {
                int sy = band * 8 + k;      /* dots are twice as fine across as down: double across only */
                if (sy < LPAGE_H && is_ink(page_px[sy][sx])) b |= 0x80 >> k;
            }
            if (!lpt_byte(b)) return 0;
        }
        if (!lpt_byte(13) || !lpt_byte(10)) return 0;
    }
    /* Eject first, reset second: a reset throws away a page not yet ejected, and DOSBox-X's
       printer then hands out a blank sheet. */
    return lpt_byte(12) && lpt_byte(27) && lpt_byte('@');
}

/* The same page on a colour ribbon.  A dot-matrix printer lays one colour at a time, so
   each band of eight dots is struck once per colour it needs: select the colour, send the
   bit image of just that colour's dots, then carriage return without a line feed so the
   next pass lands on the same line.  The paper only moves once the band is finished. */
static int letter_graphics_color(void)
{
    static const char head[] = "\033@\0333\030";         /* reset, 24/216in line feed */
    int band, col, k, i, c;
    for (i = 0; head[i]; i++) if (!lpt_byte(head[i])) return 0;
    for (band = 0; band * 8 < LPAGE_H * 2; band++) {
        int n = LPAGE_W * 2, last = -1;
        for (c = 0; c < PRN_COLS; c++) {
            int any = 0;
            for (col = 0; col < n && !any; col++) {
                int sx = col / 2;
                for (k = 0; k < 8; k++) {
                    int sy = (band * 8 + k) / 2;
                    if (sy < LPAGE_H && ink_col[page_px[sy][sx]] == c) { any = 1; break; }
                }
            }
            if (!any) continue;                             /* this colour is not on this line */
            if (last >= 0 && !lpt_byte(13)) return 0;        /* back to the left margin, same line */
            last = c;
            if (!lpt_byte(27) || !lpt_byte('r') || !lpt_byte(c)) return 0;
            if (!lpt_byte(27) || !lpt_byte('*') || !lpt_byte(1) ||
                !lpt_byte(n & 255) || !lpt_byte(n >> 8)) return 0;
            for (col = 0; col < n; col++) {
                int sx = col / 2, b = 0;
                for (k = 0; k < 8; k++) {
                    int sy = (band * 8 + k) / 2;
                    if (sy < LPAGE_H && ink_col[page_px[sy][sx]] == c) b |= 0x80 >> k;
                }
                if (!lpt_byte(b)) return 0;
            }
        }
        if (!lpt_byte(13) || !lpt_byte(10)) return 0;        /* the paper moves on one band */
    }
    return lpt_byte(27) && lpt_byte('r') && lpt_byte(0) &&   /* black again for whoever prints next */
           lpt_byte(27) && lpt_byte('@') && lpt_byte(12);    /* reset, eject the page */
}

static int printer_ready(void)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 2; r.x.dx = 0;
    __dpmi_int(0x17, &r);
    return (r.h.ah & 0xB8) == 0x90;       /* selected, not busy, no error, paper in */
}
static void letter_print(void)
{
    static const char *cat[3] = {" /\\_/\\ ", "( o.o )", " > ^ < "};
    static const char *pol[4] = {".------.", "| *  * |", "|  \\/  |", "'------'"};
    char page[26][64], path[16] = "LETTER.TXT";
    int n = 0, i, k, lpt, bmp;
    FILE *f;
    for (k = 0; k < 60; k++) page[0][k] = "*~+~"[k & 3];
    page[0][60] = 0; n = 1;
    sprintf(page[n++], "*%-8s%-42s%8s*", "", "", "");
    for (i = 0; i < 3; i++) sprintf(page[n++], "+ %-8s %-28s %10s +", cat[i], i == 1 ? " MERRY CHRISTMAS 2026 " : "", i < 3 ? pol[i] : "");
    sprintf(page[n++], "* %-8s %-28s %10s *", "", "  from the Dandy PC", pol[3]);
    sprintf(page[n++], "+%-58s+", "");
    for (i = 0; i < LROWS; i++) sprintf(page[n++], "%c     %-46.46s       %c", (i & 1) ? '+' : '*', let[i], (i & 1) ? '+' : '*');
    sprintf(page[n++], "*%-58s*", "");
    sprintf(page[n++], "+%-58s+", "    North Pole Express Mail  -  do not bend  -  purr");
    for (k = 0; k < 60; k++) page[n][k] = "*~+~"[k & 3];
    page[n++][60] = 0;
    f = fopen(path, "w");
    if (f) { for (i = 0; i < n; i++) fprintf(f, "%s\r\n", page[i]); fclose(f); }
    letter_grab();                       /* the page, as pixels, for the printer and the web page */
    bmp = letter_bmp("LETTER.BMP");
    lpt = printer_ready();
    if (lpt && !(cfg.colorprn ? letter_graphics_color() : letter_graphics())) lpt = 2;
    sprintf(l_msg, "%s", lpt == 1 ? (cfg.colorprn ? "Printed in colour on LPT1, and saved as LETTER.BMP"
                                                  : "Printed on LPT1, and saved as LETTER.BMP")
                         : lpt == 2 ? "The printer stopped: saved as LETTER.BMP"
                         : bmp ? "No printer found: saved as LETTER.BMP" : f ? "No printer: saved as LETTER.TXT" : "Could not save the letter");
    l_mode = 1; l_printed = 1;
    audio_sfx(SFX_RATTLE);
    scr_dirty = 1; dirty_addr(&R_PRN);
}

/* ---- state changes ---- */
/* ---- the keyboard on the desk: every key is drawn by the program, so a click or a real
        key press can show it going down ---- */
typedef struct { short x, y, w, h, code; char lab[4]; unsigned char gray; } Key;
static Key keys[112];
static int nkeys = 0, k_shift = 0, k_caps = 0, k_flash = -1, m_btn = 0;
static double k_flash_t = 0;
/* Key positions follow the painted keyboard: three clusters (main block, cursor block, number
   pad), each a slight trapezoid because the desk is seen from above.  All relative to R_KBD. */
static void key_add(int cl, float ux, int row, float uw, const char *lab, int code, int gray, int tall)
{
    static const short ys[7] = {26, 39, 51, 64, 76, 90};                 /* row edges, rows 1-5 */
    static const struct { float l0, r0, l1, r1, units; } C[3] = {       /* left/right at y=14 and y=83 */
        {35, 298, 20, 302, 15}, {309, 360, 313, 367, 3}, {370, 431, 378, 450, 4}};
    Key *k = &keys[nkeys++];
    int y0 = row ? ys[row - 1] : 6, y1 = row ? ys[row + tall] : 22;
    float t = ((y0 + y1) * 0.5f - 14) / 69.0f, L = C[cl].l0 + (C[cl].l1 - C[cl].l0) * t, R = C[cl].r0 + (C[cl].r1 - C[cl].r0) * t;
    float u = (R - L) / C[cl].units;
    k->x = (short)(R_KBD.x + (int)(L + ux * u + 0.5f)); k->w = (short)((int)(L + (ux + uw) * u + 0.5f) - (int)(L + ux * u + 0.5f) - 1);
    k->y = (short)(R_KBD.y + y0); k->h = (short)(y1 - y0 - 1);
    strncpy(k->lab, lab, 3); k->lab[3] = 0;
    k->code = (short)code; k->gray = (unsigned char)gray;
}
static void keys_build(void)
{
    static const char *rows[4] = {"`1234567890-=", "qwertyuiop[]", "asdfghjkl;'", "zxcvbnm,./"};
    static const float rx[4] = {0, 1.5f, 1.75f, 2.25f}, fx[3] = {2, 6.6f, 11.1f};
    static const char *nav[9] = {"PS", "SL", "Pa", "In", "Hm", "PU", "De", "En", "PD"};
    static const short navc[9] = {0, 0, 0, 0, K_Home, K_PageUp, K_Delete, K_End, K_PageDown};
    int i, j;
    char b[4];
    nkeys = 0;
    key_add(0, 0, 0, 1, "Es", K_Escape, 1, 0);
    for (i = 0; i < 12; i++) { sprintf(b, i < 9 ? "F%d" : "%d", i + 1); key_add(0, fx[i / 4] + i % 4, 0, 1, b, i < 10 ? K_F1 + i : K_F11 + i - 10, 1, 0); }
    for (j = 0; j < 4; j++)
        for (i = 0; rows[j][i]; i++) { b[0] = rows[j][i]; b[1] = 0; key_add(0, rx[j] + i, j + 1, 1, b, rows[j][i], 0, 0); }
    key_add(0, 13, 1, 2, "\x1B", K_BackSpace, 1, 0);
    key_add(0, 0, 2, 1.5f, "Tab", K_Tab, 1, 0); key_add(0, 13.5f, 2, 1.5f, "\\", '\\', 0, 0);
    key_add(0, 0, 3, 1.75f, "Cap", -2, 1, 0); key_add(0, 12.75f, 3, 2.25f, "Ent", K_Return, 1, 0);
    key_add(0, 0, 4, 2.25f, "Shf", -1, 1, 0); key_add(0, 12.25f, 4, 2.75f, "Shf", -1, 1, 0);
    key_add(0, 0, 5, 1.45f, "Ct", 0, 1, 0); key_add(0, 1.45f, 5, 1.1f, "", 0, 1, 0); key_add(0, 2.55f, 5, 1.5f, "Al", 0, 1, 0);
    key_add(0, 4.05f, 5, 7.05f, "", ' ', 0, 0);
    key_add(0, 11.1f, 5, 1.4f, "Al", 0, 1, 0); key_add(0, 12.5f, 5, 1.15f, "", 0, 1, 0); key_add(0, 13.65f, 5, 1.35f, "Ct", 0, 1, 0);
    for (i = 0; i < 9; i++) key_add(1, i % 3, i / 3, 1, nav[i], navc[i], 1, 0);
    key_add(1, 1, 4, 1, "\x18", K_Up, 1, 0); key_add(1, 0, 5, 1, "\x1B", K_Left, 1, 0);
    key_add(1, 1, 5, 1, "\x19", K_Down, 1, 0); key_add(1, 2, 5, 1, "\x1A", K_Right, 1, 0);
    key_add(2, 0, 1, 1, "NL", 0, 1, 0); key_add(2, 1, 1, 1, "/", '/', 1, 0); key_add(2, 2, 1, 1, "*", '*', 1, 0); key_add(2, 3, 1, 1, "-", '-', 1, 0);
    for (i = 0; i < 9; i++) { b[0] = (char)('7' - (i / 3) * 3 + i % 3); b[1] = 0; key_add(2, i % 3, 2 + i / 3, 1, b, b[0], 0, 0); }
    key_add(2, 3, 2, 1, "+", '+', 1, 1); key_add(2, 3, 4, 1, "En", K_Return, 1, 1);
    key_add(2, 0, 5, 2, "0", '0', 0, 0); key_add(2, 2, 5, 1, ".", '.', 0, 0);
}
static void key_dirty(int i) { if (i >= 0) { Rect q = {keys[i].x, keys[i].y, keys[i].w, keys[i].h}; dirty_addr(&q); } }
static const char *k_sh = "~!@#$%^&*()_+{}|:\"<>?", *k_un = "`1234567890-=[]\\;',./";
static void key_flash(int code)                 /* show the key for this code going down */
{
    int i, c = code;
    const char *q;
    if (c >= 'A' && c <= 'Z') c += 32;
    else if (c > 32 && c < 127 && (q = strchr(k_sh, c)) != NULL) c = k_un[q - k_sh];
    if (c <= 0) return;
    for (i = 0; i < nkeys; i++) if (keys[i].code == c) { key_dirty(k_flash); k_flash = i; k_flash_t = real_t; key_dirty(i); return; }
}
static int key_at(int x, int y)
{
    int i;
    for (i = 0; i < nkeys; i++) if (x >= keys[i].x && y >= keys[i].y && x < keys[i].x + keys[i].w && y < keys[i].y + keys[i].h) return i;
    return -1;
}
static void key_click(int i)                    /* a key pressed with the mouse */
{
    int c = keys[i].code;
    const char *q;
    audio_sfx(SFX_KEY);
    if (c == -1) { k_shift ^= 1; dirty_addr(&R_KBD); return; }
    if (c == -2) { k_caps ^= 1; dirty_addr(&R_KBD); return; }
    key_dirty(k_flash); k_flash = i; k_flash_t = real_t; key_dirty(i);
    if (!c) return;
    if (c >= 'a' && c <= 'z') { if (k_shift ^ k_caps) c -= 32; }
    else if (k_shift && c > 32 && c < 127 && (q = strchr(k_un, c)) != NULL) c = k_sh[q - k_un];
    if (k_shift) { k_shift = 0; dirty_addr(&R_KBD); }
    i = k_flash; pc_key(c); k_flash = i;        /* pc_key flashes by code; keep the key that was clicked */
}
static void keys_draw(const Rect *clip)
{
    int i;
    if (!rect_overlap(clip, &R_KBD)) return;
    if (!a_desk) gfx_fill(R_KBD.x + 16, R_KBD.y + 3, R_KBD.w - 30, R_KBD.h - 18, c_well);
    for (i = 0; i < nkeys; i++) {
        const Key *k = &keys[i];
        int down = i == k_flash || (k->code == -1 && k_shift) || (k->code == -2 && k_caps), o = down ? 1 : 0;
        if (a_desk) {                                   /* painted keys: darken the top of one that is down */
            if (down) { gfx_fill(k->x + 2, k->y + 2, k->w - 3, k->h - 4, c_key2); gfx_fill(k->x + 2, k->y + k->h - 3, k->w - 3, 1, c_beige_d); }
            continue;
        }
        int face = down ? c_beige_d : k->gray ? c_key2 : c_key;
        gfx_fill(k->x, k->y, k->w, k->h, c_beige_d);
        gfx_fill(k->x + o, k->y + o, k->w - 1, k->h - 2, face);
        if (!down) gfx_fill(k->x, k->y, k->w - 1, 1, c_beige_l);
        if (k->lab[0] && k->w >= (int)strlen(k->lab) * 8 + 1)
            gfx_text8(k->x + o + (k->w - (int)strlen(k->lab) * 8) / 2, k->y + o + (k->h - 9) / 2, k->lab, c_leg);
    }
}
/* seven-segment speed display */
static void speed_draw(void)
{
    static const unsigned char seg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    int d, v = turbo ? 66 : 33;
    for (d = 0; d < 2; d++) {
        int m = seg[d ? v % 10 : v / 10], x = R_SPEED.x + 4 + d * 14, y = R_SPEED.y + 3, w = 10, h = R_SPEED.h - 6, c = PAL_RED;
        if (m & 1) gfx_fill(x + 1, y, w - 2, 2, c);
        if (m & 2) gfx_fill(x + w - 2, y + 1, 2, h / 2 - 1, c);
        if (m & 4) gfx_fill(x + w - 2, y + h / 2, 2, h / 2 - 1, c);
        if (m & 8) gfx_fill(x + 1, y + h - 2, w - 2, 2, c);
        if (m & 16) gfx_fill(x, y + h / 2, 2, h / 2 - 1, c);
        if (m & 32) gfx_fill(x, y + 1, 2, h / 2 - 1, c);
        if (m & 64) gfx_fill(x + 1, y + h / 2 - 1, w - 2, 2, c);
    }
}
static int hdd_lit(void)
{
    float e = (float)(now_t - t0);
    return ((st == ST_BOOT && e > 2.9f && e < 6.4f) || st == ST_LOAD || (st==ST_APP && app==NAPP && import_busy())) && ((int)(e * 11) & 1);
}

static void to_menu(void);
#include "pcimport.h"

#define MENU_TOP 3               /* row of the first disk; the import line is just above it */
static void show_menu(void)
{
    int i;
    char b[COLS + 1];
    cls();
    center(0, "DANDY PC  -  PUT A DISK IN DRIVE A:", PAL_YELLOW);
    put(MENU_TOP - 1,1," I  IMPORT FROM DISK / RAM LIBRARY",PAL_CYAN);
    for (i = 0; i < NAPP; i++) { sprintf(b, " %d  %-24s %s", i + 1, app_name[i], app_note[i]); put(MENU_TOP + i * 2, 1, b, PAL_GREEN); }
    put(MENU_TOP + NAPP * 2, 1, " M  OWNER'S MANUAL          the booklet from the box", PAL_GREEN);
    hi_row = MENU_TOP + sel * 2;
    center(ROWS - 2, "or click a floppy on the desk", PAL_CYAN);
    center(ROWS - 1, "Up/Down, Enter = boot the disk      Esc = switch off", PAL_AMBERDIM);
}
static void to_menu(void) { zak_stop(); st = ST_MENU; sel = app<NAPP?app:0; show_menu(); dirty_addr(&R_CASE); }
static void boot_disk(int which)
{
    zak_stop(); import_cancel();        /* whatever the last disk had going stops with it */
    app = which; st = ST_LOAD; t0 = now_t;
    audio_sfx(SFX_CLUNK);
    cls();
    put(1, 1, "A:\\>", PAL_GREEN);
    scr_dirty = 1; dirty_addr(&R_CASE); dirty_addr(&R_DESK);
}
static void start_app(void)
{
    int i;
    st = ST_APP; sel = 0;
    switch (app) {
    case APP_POEMS: reader_start('P'); break;
    case APP_STORIES: reader_start('S'); break;
    case APP_PAINT: if (!canvas) { canvas = malloc(CW * CH); paint_clear(); } p_lx = -1; cls(); break;
    case APP_SING:
        sg_n = 0; sg_state = 0;
        for (i = 0; i < nitems && sg_n < 12; i++) if (items[i].kind == 'G') sg_list[sg_n++] = i;
        sing_show(); break;
    case APP_LETTER: letter_start(); break;
    case APP_ZAK: zak_start(); cls(); break;
    }
    scr_dirty = 1;
}

void pc_open(void)
{
    int i;
    deck_stop();                    /* the computer and the cassettes do not talk over each other */
    if (!inited) {
        static const int dc[NAPP][3] = {{190, 40, 40}, {40, 110, 60}, {50, 90, 190}, {200, 150, 40}, {150, 60, 150}, {40, 150, 150}};
        static const int pc[14][3] = {{0, 0, 0}, {255, 255, 255}, {200, 30, 30}, {240, 130, 30}, {250, 220, 60}, {40, 150, 60}, {20, 90, 40},
                                      {60, 110, 220}, {30, 40, 120}, {150, 70, 180}, {240, 140, 180}, {120, 75, 35}, {130, 130, 130}, {90, 200, 220}};
        inited = 1;
        c_beige = pal_nearest(206, 196, 170); c_beige_d = pal_nearest(150, 140, 118); c_beige_l = pal_nearest(232, 224, 200);
        c_oak = pal_nearest(176, 120, 62); c_oak_d = pal_nearest(132, 86, 42); c_oak_l = pal_nearest(208, 154, 88);
        c_scr = pal_nearest(8, 20, 12); c_dim = pal_nearest(60, 60, 60); c_paper = pal_nearest(244, 240, 228); c_rule = pal_nearest(176, 196, 224); c_ink = pal_nearest(40, 40, 60);
        c_key = pal_nearest(224, 216, 192); c_key2 = pal_nearest(184, 176, 154); c_well = pal_nearest(92, 86, 74); c_leg = pal_nearest(48, 44, 40);
        c_navy = pal_nearest(14, 20, 64); c_night = pal_nearest(6, 8, 30); c_cream = pal_nearest(240, 228, 196); c_cream_d = pal_nearest(190, 170, 128);
        c_brick = pal_nearest(150, 44, 36); c_pine = pal_nearest(20, 84, 44); c_brown = pal_nearest(104, 64, 30); c_hill = pal_nearest(60, 78, 130);
        c_skin = pal_nearest(240, 184, 150); c_gold = pal_nearest(232, 184, 56);
        for (i = 0; i < NAPP; i++) c_disk[i] = pal_nearest(dc[i][0], dc[i][1], dc[i][2]);
        for (i = 0; i < 14; i++) pcol[i] = pal_nearest(pc[i][0], pc[i][1], pc[i][2]);
        for (i = 0; i < NAPP; i++) { r_disk[i].x = 704 + (i % 2) * 48; r_disk[i].y = 464 + (i / 2) * 45; r_disk[i].w = 46; r_disk[i].h = 42; }
        load_text();
        a_desk = dat_find("pc_desk"); a_slot = dat_find("pc_slot"); a_led = dat_find("pc_led"); a_paper = dat_find("pc_paper");
        for (i = 0; i < NAPP; i++) { char nm[12]; sprintf(nm, "pc_disk%d", i); a_disk[i] = dat_find(nm); }
        if (a_desk) {
            const Asset *pw = dat_find("pc_pwr");
            if (pw) { R_PWR.x = pw->x - 3; R_PWR.y = pw->y - 3; R_PWR.w = pw->w + 6; R_PWR.h = pw->h + 6; }
            if (a_paper) { R_PRN.x = a_paper->x - 8; R_PRN.y = a_paper->y - 44; R_PRN.w = a_paper->w + 16; R_PRN.h = 56; }
            {   /* the rest of the painted layout */
                static const char *nm[9] = {"pc_turbo", "pc_tled", "pc_speed", "pc_hdd", "pc_kbd", "pc_mouse", "pc_case", "pc_mpwr", "pc_mlamp"};
                Rect *rr[9] = {&R_TURBO, &R_TLED, &R_SPEED, &R_HDD, &R_KBD, &R_MOU, &R_CASE, &R_MPWR, &R_MLAMP};
                for (i = 0; i < 9; i++) { const Asset *h = dat_find(nm[i]); if (h) { rr[i]->x = h->x; rr[i]->y = h->y; rr[i]->w = h->w; rr[i]->h = h->h; } }
            }
        }
        keys_build();
    }
    open_ = 1; st = ST_BOOT; t0 = now_t; real_t = now_seconds(); app = 0; k_flash = -1; mon_on = 1;
    cls();
    audio_sfx(SFX_CLUNK);
    dirty_all();
}
void pc_close(void) { if (!open_) return; open_ = 0; import_cancel();nar_stop(); sing_free(); zak_stop(); audio_sfx(SFX_CLICK); dirty_all(); }
int pc_is_open(void) { return open_; }
int pc_wants_pointer(void) { return open_ && st == ST_APP && (app == APP_PAINT || app == APP_ZAK); }   /* these two want a pointer */
int pc_opaque(Rect *o) { if (open_) *o = R_SCR; return open_; }
int pc_covers(const Rect *r) { return open_ && r->x >= R_SCR.x && r->y >= R_SCR.y && r->x + r->w <= R_SCR.x + R_SCR.w && r->y + r->h <= R_SCR.y + R_SCR.h; }

/* ---- update ---- */
void pc_update(double t, double dt)
{
    static const struct { float at; const char *s; int col; } boot[] = {
        {0.3f, "DANDY BIOS v2.6      (C) 1991 Dandy Radio Corp.", PAL_WHITE},
        {0.8f, "80486DX2-66 CPU      Math coprocessor: present", PAL_GREEN},
        {1.3f, "", PAL_GREEN},
        {2.9f, "Fixed disk C: 120 MB      Floppy A: 1.44 MB", PAL_GREEN},
        {3.4f, "Mouse found.  Cat notified.", PAL_GREEN},
        {3.9f, "Sound Blaster at 220h   Dr. Sbaitso: awake", PAL_GREEN},
        {4.6f, "Starting DANDY-DOS...", PAL_WHITE},
    };
    static int last_n = -1, last_k = -1;
    float e;
    if (!open_) return;
    real_t = t;
    now_t += (dt > 0.25 ? 0.25 : dt) * (turbo ? 1.0 : 0.5);
    e = (float)(now_t - t0);
    if (k_flash >= 0 && t - k_flash_t > 0.14) { key_dirty(k_flash); k_flash = -1; }
    if ((mouse.buttons & 3) != m_btn) { m_btn = mouse.buttons & 3; dirty_addr(&R_MOU); }
    { static int hl = 0; int h = hdd_lit(); if (h != hl) { hl = h; dirty_addr(&R_HDD); } }
    switch (st) {
    case ST_BOOT: {
        int n = 0, i, mem = e < 1.3f ? 0 : e > 2.7f ? 4096 : (int)((e - 1.3f) / 1.4f * 4096) / 64 * 64, typed;
        for (i = 0; i < 7; i++) if (e >= boot[i].at) n = i + 1;
        typed = e > 5.4f ? (int)((e - 5.4f) * 9) : -1;
        if (n != last_n || mem != last_k || typed >= 0) {
            char b[COLS + 1];
            if (n != last_n && n) audio_sfx(n == 1 ? SFX_TING : SFX_KEY);
            last_n = n; last_k = mem;
            cls();
            for (i = 0; i < n; i++) {
                if (i == 2) { sprintf(b, "Memory test: %5dK%s", mem, mem >= 4096 ? " OK" : ""); put(1 + i, 1, b, PAL_GREEN); }
                else put(1 + i, 1, boot[i].s, boot[i].col);
            }
            if (typed >= 0) { sprintf(b, "C:\\>%.*s%s", typed > 6 ? 6 : typed, "XMAS26", ((int)(e * 3) & 1) ? "_" : ""); put(10, 1, b, PAL_WHITE); }
        }
        if (e > 6.6f) { st = ST_SPLASH; t0 = now_t; cls(); audio_sfx(SFX_CHIME); last_n = last_k = -1; }
        break; }
    case ST_SPLASH:
        scr_dirty = 1;
        if (e > 3.2f) { sel = 0; app = 0; to_menu(); }
        break;
    case ST_LOAD: {
        char b[COLS + 1];
        int dots = (int)(e * 6);
        sprintf(b, "A:\\>%.*s", (int)(e * 14), disk_tag[app]);
        put(1, 1, b, PAL_GREEN);
        if (e > 0.6f) { sprintf(b, "Loading %s %.*s", app_name[app], dots > 20 ? 20 : dots, "...................."); put(3, 1, b, PAL_WHITE); }
        if (dots != last_k) { last_k = dots; dirty_addr(&R_CASE); if ((dots & 3) == 0) audio_sfx(SFX_BUMP); }
        if (e > 2.0f) { last_k = -1; start_app(); dirty_addr(&R_CASE); }
        break; }
    case ST_APP:
        if(app==APP_IMPORT){static int last=-1;int now=music_playing()?music_track():-1;if(now!=last){last=now;ram_show();}}
        if(app==APP_IMPORT && import_busy() && real_t>=scan_due){import_step();scan_due=real_t+.05;ram_show();}
        if (app == APP_SING && sg_state == 1) {                  /* one syllable per frame keeps the screen alive */
            if (sg_i < nsyl) { sing_make(sg_i++); sing_show(); }
            else { sg_state = 2; sg_t0 = now_seconds() + 0.4; sg_i = 0; sing_show(); }
        } else if (app == APP_SING && sg_state == 2) {
            double at = nsyl ? syl[nsyl - 1].at + syl[nsyl - 1].len8 * sg_unit : 0;
            while (sg_i < nsyl && t - sg_t0 >= syl[sg_i].at - syl[sg_i].pre / 22050.0) {     /* consonants just ahead of the beat */
                if (syl[sg_i].pcm) audio_play_pcm(syl[sg_i].pcm, syl[sg_i].n, 0.9f);
                sg_i++; sing_show();
            }
            if (t - sg_t0 > at + 0.6) { sg_state = 3; sing_show(); }
        } else if (app == APP_POEMS || app == APP_STORIES) {
            nar_step(t);
        } else if (app == APP_LETTER && l_mode == 2) {
            mail_frame((float)(now_t - l_t0));
        } else if (app == APP_ZAK) {
            zak_update(dt);
            scr_dirty = 1;
        } else if (app == APP_PAINT) {
            int x = mouse.x - R_SCR.x, y = mouse.y - R_SCR.y;
            if ((mouse.buttons & 1) && x >= 0 && y >= 0 && x < CW && y < CH) {
                if (p_lx < 0) { p_lx = x; p_ly = y; }
                paint_line(p_lx, p_ly, x, y);
                p_lx = x; p_ly = y;
            } else p_lx = -1;
        }
        break;
    }
    if (scr_dirty) { scr_dirty = 0; dirty_addr(&R_SCR); }
}

/* ---- input ---- */
void pc_key(int k)
{
    if (!open_) return;
    key_flash(k);
    if (st == ST_BOOT || st == ST_SPLASH) { if (k == K_Escape) pc_close(); else { sel = 0; app = 0; to_menu(); } return; }
    if (st == ST_MENU) {
        if (k == K_Escape) pc_close();
        else if (k == K_Up) { sel = (sel + NAPP - 1) % NAPP; show_menu(); }
        else if (k == K_Down) { sel = (sel + 1) % NAPP; show_menu(); }
        else if (k == K_Return || k == ' ') boot_disk(sel);
        else if (k >= '1' && k <= '0' + NAPP) boot_disk(k - '1');
        else if(k=='i'||k=='I')ram_open();
        else if (k == 'm' || k == 'M') manual_open();       /* the booklet that came in the box */
        return;
    }
    if (st != ST_APP) return;
    if(app==APP_IMPORT){ram_key(k);return;}
    switch (app) {
    case APP_POEMS: case APP_STORIES:
        if (rd_item < 0) {
            if (k == K_Escape) to_menu();
            else if (k == K_Up) { sel = (sel + rd_n - 1) % rd_n; reader_show(); }
            else if (k == K_Down) { sel = (sel + 1) % rd_n; reader_show(); }
            else if (k == K_Return || k == ' ') { rd_item = rd_list[sel]; rd_top = 0; nar_start(); reader_show(); }
        } else {
            if (k == K_Escape || k == K_BackSpace) { nar_stop(); rd_item = -1; reader_show(); }
            else if (k == 's' || k == 'S') { if (nar_on) nar_stop(); else nar_start(); reader_show(); }
            else if (k == K_Up) reader_scroll(-1);
            else if (k == K_Down || k == K_Return) reader_scroll(1);
            else if (k == K_PageUp) reader_scroll(-(ROWS - 4));
            else if (k == K_PageDown || k == ' ') reader_scroll(ROWS - 4);
        }
        break;
    case APP_ZAK:
        if (k == K_Escape) to_menu();
        else if (k == K_Return && zak_title()) { zak_click(0, 0); scr_dirty = 1; }
        break;
    case APP_PAINT:
        if (k == K_Escape) to_menu();
        else if (k == 'c' || k == 'C') paint_clear();
        else if (k == '[' && p_size > 0) { p_size--; scr_dirty = 1; }
        else if (k == ']' && p_size < 9) { p_size++; scr_dirty = 1; }
        break;
    case APP_SING:
        if (k == K_Escape) { if (sg_state == 0 || !talker_available()) to_menu(); else { sing_free(); sg_state = 0; sing_show(); } }
        else if (sg_state == 0 && sg_n) {
            if (k == K_Up) { sel = (sel + sg_n - 1) % sg_n; sing_show(); }
            else if (k == K_Down) { sel = (sel + 1) % sg_n; sing_show(); }
            else if ((k == K_Return || k == ' ') && talker_available()) sing_begin(sg_list[sel]);
        } else if (sg_state == 3 && k == K_Return) { sg_state = 2; sg_t0 = now_seconds() + 0.3; sg_i = 0; sing_show(); }
        break;
    case APP_LETTER:
        if (l_mode == 2) { l_mode = 0; strcpy(l_msg, "Your letter is on its way to the North Pole!"); audio_sfx(SFX_CLICK); letter_show(); break; }
        if (l_mode == 1) { l_mode = 0; letter_show(); break; }
        if (k == K_Escape) to_menu();
        else if (k == K_F2) letter_print();
        else if (k == K_F3 && !l_kind) letter_mail();
        else if (k == K_F4) {                   /* Santa, or anybody: the greeting follows if it has not been changed */
            if (!strcmp(let[0], l_dear[l_kind])) strcpy(let[0], l_dear[!l_kind]);
            l_kind = !l_kind; l_msg[0] = 0; letter_show();
        }
        else {
            int n = (int)strlen(let[l_r]);
            if (l_c > n) l_c = n;
            if (k == K_Up && l_r > 0) l_r--;
            else if ((k == K_Down || k == K_Return) && l_r < LROWS - 1) { l_r++; if (k == K_Return) l_c = 0; }
            else if (k == K_Left && l_c > 0) l_c--;
            else if (k == K_Right && l_c < n) l_c++;
            else if (k == K_BackSpace) {
                if (l_c > 0) { memmove(let[l_r] + l_c - 1, let[l_r] + l_c, n - l_c + 1); l_c--; }
                else if (l_r > 0) { l_r--; l_c = (int)strlen(let[l_r]); }
            } else if (k >= 32 && k < 127 && n == LCOLS && l_c == n && l_r < LROWS - 1 && !let[l_r + 1][0]) {
                char *sp = k == ' ' ? NULL : strrchr(let[l_r], ' ');    /* the line is full: the word goes on to the next one */
                l_r++; l_c = 0;
                if (sp) { strcpy(let[l_r], sp + 1); *sp = 0; l_c = (int)strlen(let[l_r]); }
                if (k != ' ' && l_c < LCOLS) { let[l_r][l_c++] = (char)k; let[l_r][l_c] = 0; }
                audio_sfx(SFX_KEY);
            } else if (k >= 32 && k < 127 && n < LCOLS) {
                memmove(let[l_r] + l_c + 1, let[l_r] + l_c, n - l_c + 1);
                let[l_r][l_c++] = (char)k;
                audio_sfx(SFX_KEY);
            }
            if (l_c > (int)strlen(let[l_r])) l_c = (int)strlen(let[l_r]);
            letter_show();
        }
        break;
    }
}

int pc_hover(int x, int y)
{
    int i;
    if (rect_hit(&R_PWR, x, y) || rect_hit(&R_TURBO, x, y) || rect_hit(&R_MPWR, x, y) || key_at(x, y) >= 0) return 1;
    if (rect_hit(&R_MOU, x, y) && y < R_MOU.y + R_MOU.h * 3 / 10) return 1;
    if (st == ST_APP && app == APP_LETTER && l_mode == 0 && rect_hit(&R_SCR, x, y) && (((y - R_SCR.y) / 16 == ROWS - 1 && (x - R_SCR.x) / 8 < (l_kind ? 12 : 33)) || ((y - R_SCR.y) / 16 == ROWS - 2 && (x - R_SCR.x) / 8 < 41))) return 1;
    for (i = 0; i < NAPP; i++) if (rect_hit(&r_disk[i], x, y)) return 1;
    if (st == ST_MENU && rect_hit(&R_SCR, x, y)) { int r = (y - R_SCR.y) / 16; return r==3 || r == 4 + NAPP * 2 || (r >= 4 && r < 4 + NAPP * 2 && !((r - 4) & 1)); }
    if(st==ST_APP && app==APP_IMPORT && rect_hit(&R_SCR,x,y))return 1;
    return st == ST_APP && app == APP_PAINT && rect_hit(&R_SCR, x, y) && y >= R_SCR.y + CH;
}

void pc_mouse(void)
{
    int x = mouse.x, y = mouse.y, i;
    if (!(mouse.pressed & 1)) return;
    if (rect_hit(&R_PWR, x, y)) { pc_close(); return; }
    if (rect_hit(&R_TURBO, x, y)) { turbo ^= 1; audio_sfx(SFX_CLICK); dirty_addr(&R_CASE); return; }
    if (rect_hit(&R_MPWR, x, y)) { mon_on ^= 1; audio_sfx(mon_on ? SFX_TING : SFX_CLICK); dirty_addr(&R_BEZ); return; }
    if ((i = key_at(x, y)) >= 0) { key_click(i); return; }
    if (rect_hit(&R_MOU, x, y) && y < R_MOU.y + R_MOU.h * 3 / 10) {     /* the mouse on the desk: left = Enter, right = Esc */
        audio_sfx(SFX_CLICK);
        pc_key(x < R_MOU.x + R_MOU.w * 41 / 100 ? K_Return : K_Escape);
        return;
    }
    if (st == ST_BOOT || st == ST_SPLASH) return;
    for (i = 0; i < NAPP; i++) if (rect_hit(&r_disk[i], x, y)) { nar_stop(); sing_free(); boot_disk(i); return; }
    if (!rect_hit(&R_SCR, x, y)) return;
    if (st == ST_MENU) {
        int r = (y - R_SCR.y) / 16;
        if(r==MENU_TOP-1){ram_open();return;}
        if (r == MENU_TOP + NAPP * 2) { manual_open(); return; }
        if (r >= MENU_TOP && r < MENU_TOP + NAPP * 2 && !((r - MENU_TOP) & 1)) boot_disk((r - MENU_TOP) / 2);
    } else if(st==ST_APP && app==APP_IMPORT){
        int row=(y-R_SCR.y)/16,col=(x-R_SCR.x)/8;
        if(ram_game>=0){if(row==12||row==14)ram_key(row==12?'1':'2');}
        else if(row==3)ram_key(col<20?'a':col<39?'b':'f');
        else if(row>=7 && row<15 && !import_busy()){
            int item=sel/8*8+row-7;if(item<import_count()){sel=item;ram_key(K_Return);}
        }
    } else if (st == ST_APP && app == APP_ZAK && rect_hit(&R_SCR, x, y)) {
        zak_click(x - R_SCR.x, y - R_SCR.y);
        scr_dirty = 1;
    } else if (st == ST_APP && app == APP_PAINT && y >= R_SCR.y + CH) {        /* the tool bar */
        int bx = x - R_SCR.x - 6;
        if (bx >= 0 && bx < 14 * 22) { p_ink = bx / 22; p_snow = 0; }
        else if (bx >= 316 && bx < 364) p_size = p_size >= 6 ? 1 : p_size + 2;
        else if (bx >= 368 && bx < 416) p_snow = !p_snow;
        else if (bx >= 420) paint_clear();
        scr_dirty = 1;
    } else if (st == ST_APP && (app == APP_POEMS || app == APP_STORIES)) {
        int r = (y - R_SCR.y) / 16;
        if (rd_item < 0) { if (r >= 4 && (r - 4) / 2 < rd_n && !((r - 4) & 1)) { sel = (r - 4) / 2; rd_item = rd_list[sel]; rd_top = 0; nar_start(); reader_show(); } }
        else reader_scroll(r < ROWS / 2 ? -(ROWS - 4) : ROWS - 4);
    } else if (st == ST_APP && app == APP_LETTER && l_mode) pc_key(' ');
    else if (st == ST_APP && app == APP_LETTER && (y - R_SCR.y) / 16 == ROWS - 1) {
        int c = (x - R_SCR.x) / 8;
        if (c >= 2 && c < 12) letter_print(); else if (c >= 15 && c < 33 && !l_kind) letter_mail();
    } else if (st == ST_APP && app == APP_LETTER && (y - R_SCR.y) / 16 == ROWS - 2 && (x - R_SCR.x) / 8 < 41) pc_key(K_F4);
}

/* ---- drawing ---- */
static void round_box(int x, int y, int w, int h, int r, int c)
{
    int j;
    for (j = 0; j < h; j++) {
        int d = j < r ? r - j : j >= h - r ? j - (h - r - 1) : 0;
        int inset = d ? r - (int)sqrtf((float)(r * r - d * d)) : 0;
        gfx_fill(x + inset, y + j, w - 2 * inset, 1, c);
    }
}
static void big_text(int x, int y, const char *s, int size, int c1, int c2)
{
    /* 5x7 block letters for the splash screen */
    static const char *glyph = "DANYPCXMS'26 ";
    static const unsigned char bits[13][7] = {
        {30, 17, 17, 17, 17, 17, 30}, {14, 17, 17, 31, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {17, 17, 10, 4, 4, 4, 4},
        {30, 17, 17, 30, 16, 16, 16}, {14, 17, 16, 16, 16, 17, 14}, {17, 17, 10, 4, 10, 17, 17}, {17, 27, 21, 21, 17, 17, 17},
        {15, 16, 16, 14, 1, 1, 30}, {4, 4, 8, 0, 0, 0, 0}, {14, 17, 1, 2, 4, 8, 31}, {6, 8, 16, 30, 17, 17, 14}, {0, 0, 0, 0, 0, 0, 0}};
    int i, r, c;
    for (i = 0; s[i]; i++) {
        const char *g = strchr(glyph, s[i]);
        if (!g) continue;
        for (r = 0; r < 7; r++)
            for (c = 0; c < 5; c++)
                if (bits[g - glyph][r] & (16 >> c))
                    gfx_fill(x + i * size * 6 + c * size, y + r * size, size - 1, size - 1, ((i + r) & 1) ? c1 : c2);
    }
}

static void draw_screen(void)
{
    int r;
    float e = (float)(now_t - t0);
    if (st == ST_SPLASH) {
        int i;
        for (i = 0; i < 70; i++) {                               /* falling snow behind the logo */
            /* each flake has its own speed and sway, and comes back at a new place every time it wraps */
            float fall = e * (16 + snow_hash(i) % 34) + snow_hash(i * 7 + 3) % R_SCR.h;
            int lap = (int)(fall / R_SCR.h), sy = (int)fall % R_SCR.h, big = snow_hash(i * 13 + lap) & 1;
            int sx = (int)(snow_hash(i * 131 + lap * 977) % (R_SCR.w - 4) + 3 * sinf(e * 1.3f + i));
            gfx_fill(R_SCR.x + sx, R_SCR.y + sy, 1 + big, 1 + big, big ? PAL_SNOW2 : PAL_LGRAY);
        }
        big_text(R_SCR.x + 96, R_SCR.y + 62, "DANDY PC", 6, PAL_GREEN, PAL_GREEN);
        big_text(R_SCR.x + 120, R_SCR.y + 142, "XMAS '26", 5, PAL_RED, PAL_WHITE);
        gfx_text(R_SCR.x + 132, R_SCR.y + 220, "Dandy Radio Corp. wishes you", PAL_AMBER);
        gfx_text(R_SCR.x + 148, R_SCR.y + 240, "a very merry Christmas", PAL_AMBER);
        return;
    }
    if (st == ST_APP && app == APP_ZAK) { zak_draw(R_SCR.x, R_SCR.y); return; }
    if (st == ST_APP && app == APP_PAINT && canvas) {
        int x, y, i;
        for (y = 0; y < CH; y++)
            for (x = 0; x < CW; x++) gfx_pixel(R_SCR.x + x, R_SCR.y + y, canvas[y * CW + x]);
        gfx_fill(R_SCR.x, R_SCR.y + CH, CW, R_SCR.h - CH, c_dim);
        for (i = 0; i < 14; i++) {
            gfx_fill(R_SCR.x + 6 + i * 22, R_SCR.y + CH + 6, 20, 20, pcol[i]);
            if (i == p_ink && !p_snow) gfx_fill(R_SCR.x + 6 + i * 22, R_SCR.y + CH + 28, 20, 3, PAL_WHITE);
        }
        gfx_fill(R_SCR.x + 322, R_SCR.y + CH + 6, 44, 20, PAL_BLACK);
        gfx_fill(R_SCR.x + 344 - p_size, R_SCR.y + CH + 16 - p_size, p_size * 2 + 1, p_size * 2 + 1, PAL_WHITE);
        gfx_fill(R_SCR.x + 374, R_SCR.y + CH + 6, 44, 20, p_snow ? PAL_WHITE : PAL_BLACK);
        gfx_text8(R_SCR.x + 380, R_SCR.y + CH + 12, "SNOW", p_snow ? PAL_BLACK : PAL_WHITE);
        gfx_fill(R_SCR.x + 426, R_SCR.y + CH + 6, 48, 20, PAL_RED);
        gfx_text8(R_SCR.x + 430, R_SCR.y + CH + 12, "CLEAR", PAL_WHITE);
        gfx_text8(R_SCR.x + 6, R_SCR.y + CH + 36, "colours  [ ] brush size  C clear  Esc disks", PAL_LGRAY);
        return;
    }
    if (st == ST_APP && app == APP_LETTER && l_mode == 1) {      /* the printed page */
        int x, y, sx = R_SCR.x + (R_SCR.w - LPAGE_W / 2) / 2, sy = R_SCR.y + 4;      /* the page at half size, the whole of it */
        gfx_fill(R_SCR.x, R_SCR.y, R_SCR.w, R_SCR.h - 12, c_scr);
        for (y = 0; y < LPAGE_H / 2; y++) for (x = 0; x < LPAGE_W / 2; x++) {
            const unsigned char *q = &page_px[y * 2][x * 2];
            gfx_pixel(sx + x, sy + y, q[0] == c_paper ? (q[1] != c_paper ? q[1] : q[LPAGE_W] != c_paper ? q[LPAGE_W] : q[0]) : q[0]);   /* keep thin ink */
        }
        gfx_text8(R_SCR.x + 4, R_SCR.y + R_SCR.h - 9, l_msg, PAL_CYAN);
        return;
    }
    for (r = 0; r < ROWS; r++) {
        int c = 0, y = R_SCR.y + r * 16;
        if (r == hi_row) gfx_fill(R_SCR.x + 4, y, R_SCR.w - 8, 16, pal_nearest(20, 70, 30));
        while (c < COLS) {
            char run[COLS + 1];
            int n = 0, fg = tfg[r][c], x = R_SCR.x + c * 8;
            if (tx[r][c] == 0xDF) {                      /* half blocks: two flat colours */
                gfx_fill(x, y, 8, 8, fg); gfx_fill(x, y + 8, 8, 8, tbg[r][c]);
                c++; continue;
            }
            if (tbg[r][c]) gfx_fill(x, y, 8, 16, tbg[r][c]);
            if (tx[r][c] <= 32) { c++; continue; }
            while (c < COLS && tx[r][c] > 32 && tx[r][c] != 0xDF && tfg[r][c] == fg && (!n || !tbg[r][c])) run[n++] = (char)tx[r][c++];
            run[n] = 0;
            gfx_text(x, y, run, r == hi_row ? PAL_WHITE : fg);
        }
    }
    if (st == ST_APP && app == APP_LETTER && l_mode == 0 && ((int)(real_t * 3) & 1))
        gfx_fill(R_SCR.x + (6 + l_c) * 8, R_SCR.y + (2 + l_r) * 16 + 13, 8, 2, PAL_AMBER);       /* cursor */
}

static void screen_clipped(const Rect *clip)
{
    Rect sc = R_SCR;
    if (!rect_overlap(clip, &R_SCR)) return;
    if (sc.x < clip->x) { sc.w -= clip->x - sc.x; sc.x = clip->x; }
    if (sc.y < clip->y) { sc.h -= clip->y - sc.y; sc.y = clip->y; }
    if (sc.x + sc.w > clip->x + clip->w) sc.w = clip->x + clip->w - sc.x;
    if (sc.y + sc.h > clip->y + clip->h) sc.h = clip->y + clip->h - sc.y;
    if (sc.w > 0 && sc.h > 0 && mon_on) { gfx_clip(&sc); draw_screen(); gfx_clip(clip); }
}

void pc_draw(const Rect *clip)
{
    int i, loading = st == ST_LOAD && ((int)((now_t - t0) * 8) & 1);
    if (!open_) return;
    gfx_clip(clip);
    if (a_desk && clip->x >= R_SCR.x && clip->y >= R_SCR.y && clip->x + clip->w <= R_SCR.x + R_SCR.w && clip->y + clip->h <= R_SCR.y + R_SCR.h) {
        /* only the screen changed: the glass is one flat colour, no need to go through the painting */
        gfx_clip(clip);
        gfx_fill(clip->x, clip->y, clip->w, clip->h, a_desk->pix[(R_SCR.y + 8 - a_desk->y) * a_desk->w + R_SCR.x + 8 - a_desk->x]);
        screen_clipped(clip);
        return;
    }
    if (a_desk) {            /* the painted PC */
        gfx_blit(a_desk, a_desk->x, a_desk->y);
        if (l_printed && a_paper) {                               /* the letter, coming out of the printer */
            gfx_fill(a_paper->x + 6, a_paper->y - 30, a_paper->w - 12, 36, c_paper);
            for (i = 0; i < 5; i++) gfx_fill(a_paper->x + 12, a_paper->y - 25 + i * 6, a_paper->w - 28 - (i * 13) % 20, 1, c_ink);
        }
        for (i = 0; i < NAPP; i++) {
            const Rect *d = &r_disk[i];
            if (st >= ST_LOAD && i == app) continue;              /* that one is in the drive */
            if (a_disk[i]) gfx_blit(a_disk[i], d->x, d->y); else gfx_fill(d->x, d->y, d->w, d->h, c_disk[i]);
            gfx_text8(d->x + (46 - 8 * (int)strlen(disk_tag[i])) / 2, d->y + 25, disk_tag[i], PAL_BLACK);
        }
        if (st >= ST_LOAD && a_slot) gfx_fill(a_slot->x + 6, a_slot->y, a_slot->w - 12, a_slot->h, c_disk[app<NAPP?app:2]);
        if (loading && a_led) gfx_fill(a_led->x, a_led->y, a_led->w, a_led->h, PAL_AMBER);
        if (turbo) gfx_fill(R_TLED.x, R_TLED.y, R_TLED.w, R_TLED.h, PAL_AMBER);
        if (hdd_lit()) gfx_fill(R_HDD.x, R_HDD.y, R_HDD.w, R_HDD.h, PAL_RED);
        speed_draw();
        keys_draw(clip);
        if (m_btn & 1) gfx_fill(R_MOU.x + 14, R_MOU.y + 6, 15, 15, c_key2);
        if (m_btn & 2) gfx_fill(R_MOU.x + 35, R_MOU.y + 5, 14, 15, c_key2);
        if (!mon_on) gfx_fill(R_MLAMP.x, R_MLAMP.y, R_MLAMP.w, R_MLAMP.h, c_pine);
        screen_clipped(clip);
        return;
    }
    /* oak desk */
    if (rect_overlap(clip, &R_DESK)) {
        gfx_fill(0, R_DESK.y, 800, R_DESK.h, c_oak);
        for (i = 0; i < 26; i++) gfx_fill((i * 211) % 700 - 40, R_DESK.y + 10 + (i * 37) % 146, 180 + (i * 53) % 260, 1, (i & 3) ? c_oak_d : c_oak_l);
        gfx_fill(0, R_DESK.y, 800, 3, c_oak_l); gfx_fill(0, R_DESK.y + 3, 800, 2, c_oak_d);
        /* keyboard */
        round_box(R_KBD.x, R_KBD.y + 4, R_KBD.w, R_KBD.h, 6, c_beige_d); round_box(R_KBD.x, R_KBD.y, R_KBD.w, R_KBD.h, 6, c_beige);
        keys_draw(clip);
        /* mouse and its cable */
        round_box(R_MOU.x + 14, R_MOU.y + 4, R_MOU.w - 28, R_MOU.h - 8, 12, c_beige_d); round_box(R_MOU.x + 14, R_MOU.y, R_MOU.w - 28, R_MOU.h - 8, 12, c_beige);
        gfx_fill(R_MOU.x + R_MOU.w / 2 - 1, R_MOU.y + 2, 2, R_MOU.h / 3, c_beige_d); gfx_fill(R_MOU.x + R_MOU.w / 2 - 1, R_DESK.y, 2, R_MOU.y - R_DESK.y, c_beige_d);
        if (m_btn & 1) gfx_fill(R_MOU.x + 18, R_MOU.y + 6, R_MOU.w / 2 - 22, R_MOU.h / 4, c_beige_d);
        if (m_btn & 2) gfx_fill(R_MOU.x + R_MOU.w / 2 + 3, R_MOU.y + 6, R_MOU.w / 2 - 22, R_MOU.h / 4, c_beige_d);
        /* the box of floppies */
        for (i = 0; i < NAPP; i++) {
            const Rect *d = &r_disk[i];
            gfx_fill(d->x + 2, d->y + 3, d->w, d->h, c_oak_d);
            gfx_fill(d->x, d->y, d->w, d->h, st >= ST_LOAD && i == app ? c_dim : c_disk[i]);
            gfx_fill(d->x + 10, d->y, d->w - 20, 12, PAL_LGRAY); gfx_fill(d->x + 26, d->y + 2, 6, 8, PAL_DGRAY);
            gfx_fill(d->x + 5, d->y + 18, d->w - 10, d->h - 22, PAL_WHITE);
            gfx_text8(d->x + 6, d->y + 24, disk_tag[i], PAL_BLACK);
        }
    }
    /* dot-matrix printer, with the letter in it once printed */
    if (rect_overlap(clip, &R_PRN)) {
        if (l_printed) { gfx_fill(R_PRN.x + 22, R_PRN.y - 4, 72, 44, c_paper); for (i = 0; i < 6; i++) gfx_fill(R_PRN.x + 28, R_PRN.y + 2 + i * 6, 60 - (i * 13) % 22, 1, c_ink); }
        round_box(R_PRN.x, R_PRN.y + 30, R_PRN.w, 48, 5, c_beige); gfx_fill(R_PRN.x, R_PRN.y + 70, R_PRN.w, 8, c_beige_d);
        gfx_fill(R_PRN.x + 14, R_PRN.y + 36, R_PRN.w - 28, 5, PAL_DGRAY);
        gfx_fill(R_PRN.x + R_PRN.w - 22, R_PRN.y + 52, 6, 4, PAL_GREEN);
    }
    /* desktop case */
    if (rect_overlap(clip, &R_CASE)) {
        round_box(R_CASE.x, R_CASE.y, R_CASE.w, R_CASE.h, 5, c_beige);
        gfx_fill(R_CASE.x, R_CASE.y + R_CASE.h - 6, R_CASE.w, 6, c_beige_d); gfx_fill(R_CASE.x + 4, R_CASE.y + 2, R_CASE.w - 8, 2, c_beige_l);
        gfx_fill(R_CASE.x + 300, R_CASE.y + 14, 150, 9, PAL_DGRAY);                    /* 3.5" drive A: */
        gfx_fill(R_CASE.x + 300, R_CASE.y + 26, 16, 5, loading ? PAL_AMBER : c_beige_d);
        if (st >= ST_LOAD) gfx_fill(R_CASE.x + 316, R_CASE.y + 15, 118, 7, c_disk[app<NAPP?app:2]);   /* the disk in the slot */
        gfx_fill(R_CASE.x + 300, R_CASE.y + 38, 150, 12, c_beige_d);                   /* 5.25" bay */
        for (i = 0; i < 9; i++) gfx_fill(R_CASE.x + 26 + i * 10, R_CASE.y + 14, 4, 34, c_beige_d);   /* vents */
        gfx_text8(R_CASE.x + 136, R_CASE.y + 18, "DANDY PC", PAL_DGRAY);
        gfx_text8(R_CASE.x + 136, R_CASE.y + 32, "486DX2-66", c_beige_d);
        gfx_fill(R_SPEED.x - 2, R_SPEED.y - 2, R_SPEED.w + 4, R_SPEED.h + 4, c_beige_d); gfx_fill(R_SPEED.x, R_SPEED.y, R_SPEED.w, R_SPEED.h, PAL_BLACK);
        speed_draw();
        gfx_fill(R_TURBO.x, R_TURBO.y, R_TURBO.w, R_TURBO.h, c_beige_d); gfx_fill(R_TURBO.x + 2, R_TURBO.y + 2, R_TURBO.w - 4, R_TURBO.h - 5, c_beige_l);
        gfx_text8(R_TURBO.x - 6, R_TURBO.y + R_TURBO.h + 4, "TURBO", c_beige_d);
        gfx_fill(R_TLED.x, R_TLED.y, R_TLED.w, R_TLED.h, turbo ? PAL_AMBER : c_beige_d);
        gfx_fill(R_HDD.x, R_HDD.y, R_HDD.w, R_HDD.h, hdd_lit() ? PAL_RED : c_beige_d);
        gfx_fill(R_PWR.x, R_PWR.y, R_PWR.w, R_PWR.h, c_beige_d); gfx_fill(R_PWR.x + 2, R_PWR.y + 2, R_PWR.w - 4, R_PWR.h - 6, c_beige_l);
        gfx_fill(R_PWR.x - 14, R_PWR.y + 8, 8, 5, PAL_GREEN);                           /* power lamp */
    }
    /* monitor */
    if (rect_overlap(clip, &R_BEZ)) {
        gfx_fill(R_BEZ.x + 200, R_BEZ.y + R_BEZ.h - 6, 160, 14, c_beige_d);            /* neck */
        round_box(R_BEZ.x, R_BEZ.y, R_BEZ.w, R_BEZ.h, 14, c_beige_d);
        round_box(R_BEZ.x, R_BEZ.y, R_BEZ.w, R_BEZ.h - 6, 14, c_beige);
        round_box(R_BEZ.x + 6, R_BEZ.y + 4, R_BEZ.w - 12, 4, 2, c_beige_l);
        round_box(R_SCR.x - 14, R_SCR.y - 12, R_SCR.w + 28, R_SCR.h + 24, 12, c_beige_d);
        round_box(R_SCR.x - 8, R_SCR.y - 6, R_SCR.w + 16, R_SCR.h + 12, 10, c_scr);
        gfx_text8(R_BEZ.x + 24, R_BEZ.y + R_BEZ.h - 22, "DANDY VGA", PAL_DGRAY);
        gfx_fill(R_MLAMP.x, R_MLAMP.y, R_MLAMP.w, R_MLAMP.h, mon_on ? PAL_GREEN : c_pine);
        gfx_fill(R_MPWR.x, R_MPWR.y, R_MPWR.w, R_MPWR.h, c_beige_d); gfx_fill(R_MPWR.x + 2, R_MPWR.y + 2, R_MPWR.w - 4, R_MPWR.h - 5, c_beige_l);
        screen_clipped(clip);
    }
}
