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
static const Rect R_BEZ = {120, 8, 560, 372}, R_SCR = {160, 36, 480, 304}, R_CASE = {130, 384, 540, 62};
static const Rect R_DESK = {0, 440, 800, 160};
static Rect R_PWR = {618, 404, 30, 22}, R_PRN = {8, 376, 116, 78};
/* painted artwork (PC.DAT, optional): the desk scene, floppies and letterhead pieces */
static const Asset *a_desk, *a_disk[5], *a_slot, *a_led, *a_paper;
static Rect r_disk[5];
enum { ST_BOOT, ST_SPLASH, ST_MENU, ST_LOAD, ST_APP };
enum { APP_POEMS, APP_STORIES, APP_PAINT, APP_SING, APP_LETTER, NAPP };
static const char *app_name[NAPP] = {"CHRISTMAS POEMS", "CHRISTMAS STORIES", "DANDY PAINT", "SING WITH DR. SBAITSO", "LETTER TO SANTA"};
static const char *app_note[NAPP] = {"five poems for the fireside", "three short stories", "draw with the mouse",
                                     "the computer sings carols", "write it, then print it"};
static const char *disk_tag[NAPP] = {"POEMS", "STORY", "PAINT", "SING", "SANTA"};

static int open_ = 0, st = ST_BOOT, app = 0, sel = 0, inited = 0, scr_dirty = 1;
static double t0 = 0, now_t = 0;
static int c_beige, c_beige_d, c_beige_l, c_oak, c_oak_d, c_oak_l, c_scr, c_dim, c_paper, c_ink, c_disk[5];

/* ---- text screen ---- */
static char tx[ROWS][COLS + 1];
static unsigned char tcol[ROWS];
static int hi_row = -1;
static void cls(void) { int r; for (r = 0; r < ROWS; r++) { tx[r][0] = 0; tcol[r] = PAL_GREEN; } hi_row = -1; scr_dirty = 1; }
static void put(int r, int c, const char *s, int col)
{
    int n;
    if (r < 0 || r >= ROWS) return;
    n = (int)strlen(tx[r]);
    while (n < c && n < COLS) tx[r][n++] = ' ';
    tx[r][n] = 0;
    strncpy(tx[r] + c, s, COLS - c); tx[r][COLS] = 0;
    tcol[r] = (unsigned char)col; scr_dirty = 1;
}
static void center(int r, const char *s, int col) { int c = (COLS - (int)strlen(s)) / 2; put(r, c < 0 ? 0 : c, s, col); }

/* ---- disk contents ---- */
typedef struct { char kind; const char *title; int first, n, bpm; } Item;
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
            it->kind = p[1]; it->title = p + 3; it->first = nlines; it->n = 0; it->bpm = 120;
            if (bar) { *bar = 0; it->bpm = atoi(bar + 1); }
        } else if (nitems) { lines[nlines++] = p; items[nitems - 1].n++; }
    }
}

/* ---- reader (poems, stories) ---- */
static int rd_list[12], rd_n = 0, rd_item = -1, rd_top = 0;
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
        sprintf(b, "%.58s", it->title); put(0, 1, b, PAL_YELLOW);
        for (i = 0; i < ROWS - 3 && rd_top + i < it->n; i++) put(2 + i, 1, lines[it->first + rd_top + i], PAL_GREEN);
        sprintf(b, "Up/Down/PgUp/PgDn   Esc = list      line %d of %d", rd_top + 1, it->n);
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
static int pcol[14], p_ink = 0, p_size = 2, p_lx = -1, p_ly = -1, p_snow = 0;
static void paint_clear(void) { memset(canvas, PAL_SNOW, CW * CH); scr_dirty = 1; }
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
#define MAXSYL 96
static struct { short *pcm; int n, note, len8, line; const char *word; } syl[MAXSYL];
static int nsyl = 0, sg_state = 0, sg_i = 0, sg_bpm = 120, sg_song = -1;   /* 0 list, 1 loading, 2 singing, 3 done */
static double sg_t0 = 0;
static int sg_list[6], sg_n = 0;
static char sg_words[MAXSYL][20];
static int sg_resume = 0;

static void sing_free(void)
{
    int i;
    audio_stop_pcm();                               /* nothing may still be playing from these buffers */
    for (i = 0; i < nsyl; i++) { free(syl[i].pcm); syl[i].pcm = NULL; }
    nsyl = 0;
    if (sg_resume) { music_play(1); sg_resume = 0; }   /* the tape carries on */
}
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
        for (i = 0; i < sg_n; i++) { char b[COLS + 1]; sprintf(b, " %d. %.50s", i + 1, items[sg_list[i]].title); put(4 + i * 2, 1, b, PAL_GREEN); }
        hi_row = 4 + sel * 2;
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
        double e = now_t - sg_t0, at = 0;
        for (i = 0; i < nsyl; i++) { if (e >= at) cur = i; at += syl[i].len8 * 30.0 / sg_bpm; }
        center(2, items[sg_song].title, PAL_CYAN);
        ln = cur >= 0 ? syl[cur].line : 0;
        for (k = ln - 1; k <= ln + 2; k++, row += 2) {            /* previous, current and coming lines */
            char b[COLS + 2]; int c = 0;
            if (k < 0) continue;
            b[0] = 0;
            for (i = 0; i < nsyl; i++) if (syl[i].line == k && c + (int)strlen(syl[i].word) + 2 < COLS - 2) {
                if (k == ln && i == cur) { strcat(b, ">"); c++; }
                strcat(b, syl[i].word); strcat(b, " "); c += (int)strlen(syl[i].word) + 1;
            }
            if (b[0]) center(row, b, k == ln ? PAL_WHITE : PAL_GREEN);
        }
        center(ROWS - 1, sg_state == 3 ? "Bravo!   Enter = again   Esc = song list" : "Esc = stop", PAL_AMBERDIM);
    }
}
static void sing_begin(int item)
{
    const Item *it = &items[item];
    int ln, lo = 127, hi = 0;
    sing_free();
    sg_song = item; sg_bpm = it->bpm; sg_i = 0; sg_state = 1;
    for (ln = 0; ln < it->n; ln++) {
        const char *p = lines[it->first + ln];
        while (*p && nsyl < MAXSYL) {
            static const int pcs[7] = {9, 11, 0, 2, 4, 5, 7};
            int note, k = 0;
            while (*p == ' ') p++;
            if (!*p) break;
            if (*p < 'A' || *p > 'G') { while (*p && *p != ' ') p++; continue; }      /* not a note: skip the token */
            note = pcs[*p - 'A']; p++;
            if (*p == '#') { note++; p++; }
            note += 12 * (*p++ - '0' + 1);
            if (*p == ':') p++;
            syl[nsyl].len8 = (int)strtol(p, (char **)&p, 10);
            if (*p == ':') p++;
            while (*p && *p != ' ') { if (k < 19) sg_words[nsyl][k++] = *p; p++; }
            sg_words[nsyl][k] = 0;
            syl[nsyl].note = note; syl[nsyl].line = ln; syl[nsyl].word = sg_words[nsyl]; syl[nsyl].pcm = NULL; syl[nsyl].n = 0;
            if (note < lo) lo = note;
            if (note > hi) hi = note;
            nsyl++;
        }
    }
    for (ln = 0; ln < nsyl; ln++) syl[ln].note -= (lo + hi) / 2;      /* semitones from the middle of the tune */
    if (music_playing()) sg_resume = 1;
    music_play(0);                                                       /* the tape steps aside for the singer */
    sing_show();
}
static void sing_make(int i)      /* speak one syllable and bend it to its note */
{
    char say[20], *eq;
    short *pcm, *out;
    int n = 0, a = 0, b, k, on, maxn;
    float ratio = powf(2.0f, syl[i].note / 12.0f);
    strcpy(say, syl[i].word);
    eq = strchr(say, '=');
    if (eq) { memmove(say, eq + 1, strlen(eq)); eq = strchr(sg_words[i], '='); if (eq) *eq = 0; }   /* shown=spoken */
    sb_prefill();
    pcm = talker_say(say, 22050, &n);
    if (!pcm || n < 200) { free(pcm); return; }
    b = n;
    while (a < n - 1 && abs(pcm[a]) < 500) a++;                  /* trim the silence around the word */
    while (b > a + 1 && abs(pcm[b - 1]) < 500) b--;
    on = (int)((b - a) / ratio);
    maxn = (int)(syl[i].len8 * 30.0 / sg_bpm * 22050 * 1.15);
    if (on > maxn) on = maxn;
    out = malloc((on + 1) * sizeof(short));
    for (k = 0; k < on; k++) {
        float sp = a + k * ratio;
        int s0 = (int)sp;
        float fr = sp - s0, v = pcm[s0] * (1 - fr) + pcm[s0 + 1 < n ? s0 + 1 : s0] * fr;
        if (k > on - 300) v *= (on - k) / 300.0f;                 /* short fade so the cut does not click */
        out[k] = (short)v;
    }
    free(pcm);
    syl[i].pcm = out; syl[i].n = on;
}

/* ---- letter to Santa ---- */
#define LROWS 12
#define LCOLS 46
static char let[LROWS][LCOLS + 1];
static int l_r = 2, l_c = 0, l_mode = 0, l_printed = 0;      /* mode 0 writing, 1 printed-page preview */
static char l_msg[48];
static void letter_show(void)
{
    int i;
    char b[COLS + 1];
    cls();
    center(0, "LETTER TO SANTA", PAL_YELLOW);
    for (i = 0; i < LROWS; i++) { sprintf(b, "%-46s", let[i]); put(2 + i, 6, b, PAL_WHITE); }
    put(2 + l_r, 4, ">", PAL_AMBER);
    center(ROWS - 3, l_msg, PAL_CYAN);
    center(ROWS - 1, "Type your letter.   F2 = print it   Esc = back to the disks", PAL_AMBERDIM);
}
static void letter_start(void)
{
    if (!let[0][0]) { strcpy(let[0], "Dear Santa,"); l_r = 2; l_c = 0; }
    l_mode = 0; l_msg[0] = 0;
    letter_show();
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
    int n = 0, i, k, lpt;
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
    lpt = printer_ready();
    if (lpt) {
        __dpmi_regs r;
        for (i = 0; i < n; i++) {
            const char *p = page[i];
            for (;; p++) {
                memset(&r, 0, sizeof r);
                r.h.ah = 0; r.h.al = *p ? *p : '\r'; r.x.dx = 0; __dpmi_int(0x17, &r);
                if (!*p) { memset(&r, 0, sizeof r); r.h.ah = 0; r.h.al = '\n'; r.x.dx = 0; __dpmi_int(0x17, &r); break; }
            }
        }
        memset(&r, 0, sizeof r); r.h.ah = 0; r.h.al = 12; r.x.dx = 0; __dpmi_int(0x17, &r);     /* form feed */
    }
    sprintf(l_msg, "%s", lpt ? "Printed on LPT1 and saved as LETTER.TXT" : f ? "No printer found: saved as LETTER.TXT" : "Could not save the letter");
    l_mode = 1; l_printed = 1;
    audio_sfx(SFX_RATTLE);
    scr_dirty = 1; dirty_addr(&R_PRN);
}

/* ---- state changes ---- */
static void show_menu(void)
{
    int i;
    char b[COLS + 1];
    cls();
    center(1, "DANDY PC  -  PUT A DISK IN DRIVE A:", PAL_YELLOW);
    for (i = 0; i < NAPP; i++) { sprintf(b, " %d  %-24s %s", i + 1, app_name[i], app_note[i]); put(4 + i * 2, 1, b, PAL_GREEN); }
    hi_row = 4 + sel * 2;
    center(ROWS - 3, "or click a floppy on the desk", PAL_CYAN);
    center(ROWS - 1, "Up/Down, Enter = boot the disk      Esc = switch off", PAL_AMBERDIM);
}
static void to_menu(void) { st = ST_MENU; sel = app; show_menu(); dirty_addr(&R_CASE); }
static void boot_disk(int which)
{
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
        for (i = 0; i < nitems && sg_n < 6; i++) if (items[i].kind == 'G') sg_list[sg_n++] = i;
        sing_show(); break;
    case APP_LETTER: letter_start(); break;
    }
    scr_dirty = 1;
}

void pc_open(void)
{
    int i;
    if (!inited) {
        static const int dc[5][3] = {{190, 40, 40}, {40, 110, 60}, {50, 90, 190}, {200, 150, 40}, {150, 60, 150}};
        static const int pc[14][3] = {{0, 0, 0}, {255, 255, 255}, {200, 30, 30}, {240, 130, 30}, {250, 220, 60}, {40, 150, 60}, {20, 90, 40},
                                      {60, 110, 220}, {30, 40, 120}, {150, 70, 180}, {240, 140, 180}, {120, 75, 35}, {130, 130, 130}, {90, 200, 220}};
        inited = 1;
        c_beige = pal_nearest(206, 196, 170); c_beige_d = pal_nearest(150, 140, 118); c_beige_l = pal_nearest(232, 224, 200);
        c_oak = pal_nearest(176, 120, 62); c_oak_d = pal_nearest(132, 86, 42); c_oak_l = pal_nearest(208, 154, 88);
        c_scr = pal_nearest(8, 20, 12); c_dim = pal_nearest(60, 60, 60); c_paper = pal_nearest(244, 240, 228); c_ink = pal_nearest(40, 40, 60);
        for (i = 0; i < 5; i++) c_disk[i] = pal_nearest(dc[i][0], dc[i][1], dc[i][2]);
        for (i = 0; i < 14; i++) pcol[i] = pal_nearest(pc[i][0], pc[i][1], pc[i][2]);
        for (i = 0; i < 5; i++) { r_disk[i].x = 690 + (i % 2) * 52 + (i == 4 ? 26 : 0); r_disk[i].y = 452 + (i / 2) * 46; r_disk[i].w = 46; r_disk[i].h = 42; }
        load_text();
        a_desk = dat_find("pc_desk"); a_slot = dat_find("pc_slot"); a_led = dat_find("pc_led"); a_paper = dat_find("pc_paper");
        for (i = 0; i < 5; i++) { char nm[12]; sprintf(nm, "pc_disk%d", i); a_disk[i] = dat_find(nm); }
        if (a_desk) {
            const Asset *pw = dat_find("pc_pwr");
            if (pw) { R_PWR.x = pw->x - 3; R_PWR.y = pw->y - 3; R_PWR.w = pw->w + 6; R_PWR.h = pw->h + 6; }
            if (a_paper) { R_PRN.x = a_paper->x - 8; R_PRN.y = a_paper->y - 44; R_PRN.w = a_paper->w + 16; R_PRN.h = 56; }
        }
    }
    open_ = 1; st = ST_BOOT; t0 = now_t = now_seconds(); app = 0;
    cls();
    audio_sfx(SFX_CLUNK);
    dirty_all();
}
void pc_close(void) { if (!open_) return; open_ = 0; sing_free(); audio_sfx(SFX_CLICK); dirty_all(); }
int pc_is_open(void) { return open_; }
int pc_covers(const Rect *r) { return open_ && r->x >= R_SCR.x && r->y >= R_SCR.y && r->x + r->w <= R_SCR.x + R_SCR.w && r->y + r->h <= R_SCR.y + R_SCR.h; }

/* ---- update ---- */
void pc_update(double t, double dt)
{
    static const struct { float at; const char *s; int col; } boot[] = {
        {0.3f, "DANDY BIOS v2.6      (C) 1991 Dandy Radio Corp.", PAL_WHITE},
        {0.8f, "80486DX-33 CPU       Math coprocessor: present", PAL_GREEN},
        {1.3f, "", PAL_GREEN},
        {2.9f, "Fixed disk C: 120 MB      Floppy A: 1.44 MB", PAL_GREEN},
        {3.4f, "Mouse found.  Cat notified.", PAL_GREEN},
        {3.9f, "Sound Blaster at 220h   Dr. Sbaitso: awake", PAL_GREEN},
        {4.6f, "Starting DANDY-DOS...", PAL_WHITE},
    };
    static int last_n = -1, last_k = -1;
    float e;
    (void)dt;
    if (!open_) return;
    now_t = t; e = (float)(t - t0);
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
        if (e > 6.6f) { st = ST_SPLASH; t0 = t; cls(); audio_sfx(SFX_CHIME); last_n = last_k = -1; }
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
        if (app == APP_SING && sg_state == 1) {                  /* one syllable per frame keeps the screen alive */
            if (sg_i < nsyl) { sing_make(sg_i++); sing_show(); }
            else { sg_state = 2; sg_t0 = now_seconds() + 0.4; sg_i = 0; sing_show(); }
        } else if (app == APP_SING && sg_state == 2) {
            double at = 0; int i, cur = -1;
            for (i = 0; i < nsyl; i++) { if (t - sg_t0 >= at) cur = i; at += syl[i].len8 * 30.0 / sg_bpm; }
            while (sg_i <= cur) { if (syl[sg_i].pcm) audio_play_pcm(syl[sg_i].pcm, syl[sg_i].n, 0.9f); sg_i++; sing_show(); }
            if (t - sg_t0 > at + 0.6) { sg_state = 3; sing_show(); }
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
    if (st == ST_BOOT || st == ST_SPLASH) { if (k == K_Escape) pc_close(); else { sel = 0; app = 0; to_menu(); } return; }
    if (st == ST_MENU) {
        if (k == K_Escape) pc_close();
        else if (k == K_Up) { sel = (sel + NAPP - 1) % NAPP; show_menu(); }
        else if (k == K_Down) { sel = (sel + 1) % NAPP; show_menu(); }
        else if (k == K_Return || k == ' ') boot_disk(sel);
        else if (k >= '1' && k <= '5') boot_disk(k - '1');
        return;
    }
    if (st != ST_APP) return;
    switch (app) {
    case APP_POEMS: case APP_STORIES:
        if (rd_item < 0) {
            if (k == K_Escape) to_menu();
            else if (k == K_Up) { sel = (sel + rd_n - 1) % rd_n; reader_show(); }
            else if (k == K_Down) { sel = (sel + 1) % rd_n; reader_show(); }
            else if (k == K_Return || k == ' ') { rd_item = rd_list[sel]; rd_top = 0; reader_show(); }
        } else {
            if (k == K_Escape || k == K_BackSpace) { rd_item = -1; reader_show(); }
            else if (k == K_Up) reader_scroll(-1);
            else if (k == K_Down || k == K_Return) reader_scroll(1);
            else if (k == K_PageUp) reader_scroll(-(ROWS - 4));
            else if (k == K_PageDown || k == ' ') reader_scroll(ROWS - 4);
        }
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
        if (l_mode == 1) { l_mode = 0; letter_show(); break; }
        if (k == K_Escape) to_menu();
        else if (k == K_F2) letter_print();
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
    if (rect_hit(&R_PWR, x, y)) return 1;
    for (i = 0; i < 5; i++) if (rect_hit(&r_disk[i], x, y)) return 1;
    if (st == ST_MENU && rect_hit(&R_SCR, x, y)) { int r = (y - R_SCR.y) / 16; return r >= 4 && r < 4 + NAPP * 2 && !((r - 4) & 1); }
    return st == ST_APP && app == APP_PAINT && rect_hit(&R_SCR, x, y) && y >= R_SCR.y + CH;
}

void pc_mouse(void)
{
    int x = mouse.x, y = mouse.y, i;
    if (!(mouse.pressed & 1)) return;
    if (rect_hit(&R_PWR, x, y)) { pc_close(); return; }
    if (st == ST_BOOT || st == ST_SPLASH) return;
    for (i = 0; i < 5; i++) if (rect_hit(&r_disk[i], x, y)) { sing_free(); boot_disk(i); return; }
    if (!rect_hit(&R_SCR, x, y)) return;
    if (st == ST_MENU) {
        int r = (y - R_SCR.y) / 16;
        if (r >= 4 && r < 4 + NAPP * 2 && !((r - 4) & 1)) boot_disk((r - 4) / 2);
    } else if (st == ST_APP && app == APP_PAINT && y >= R_SCR.y + CH) {        /* the tool bar */
        int bx = x - R_SCR.x - 6;
        if (bx >= 0 && bx < 14 * 22) { p_ink = bx / 22; p_snow = 0; }
        else if (bx >= 316 && bx < 364) p_size = p_size >= 6 ? 1 : p_size + 2;
        else if (bx >= 368 && bx < 416) p_snow = !p_snow;
        else if (bx >= 420) paint_clear();
        scr_dirty = 1;
    } else if (st == ST_APP && (app == APP_POEMS || app == APP_STORIES)) {
        int r = (y - R_SCR.y) / 16;
        if (rd_item < 0) { if (r >= 4 && (r - 4) / 2 < rd_n && !((r - 4) & 1)) { sel = (r - 4) / 2; rd_item = rd_list[sel]; rd_top = 0; reader_show(); } }
        else reader_scroll(r < ROWS / 2 ? -(ROWS - 4) : ROWS - 4);
    } else if (st == ST_APP && app == APP_LETTER && l_mode == 1) { l_mode = 0; letter_show(); }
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
        for (i = 0; i < 60; i++) {                               /* falling snow behind the logo */
            int sx = (i * 97) % R_SCR.w, sy = (int)(i * 53 + e * (20 + i % 5 * 9)) % R_SCR.h;
            gfx_fill(R_SCR.x + sx, R_SCR.y + sy, 2, 2, PAL_SNOW2);
        }
        big_text(R_SCR.x + 96, R_SCR.y + 62, "DANDY PC", 6, PAL_GREEN, PAL_GREEN);
        big_text(R_SCR.x + 120, R_SCR.y + 142, "XMAS '26", 5, PAL_RED, PAL_WHITE);
        gfx_text(R_SCR.x + 132, R_SCR.y + 220, "Dandy Radio Corp. wishes you", PAL_AMBER);
        gfx_text(R_SCR.x + 148, R_SCR.y + 240, "a very merry Christmas", PAL_AMBER);
        return;
    }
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
        const Asset *hd = dat_find("lt_header"), *c0 = dat_find("lt_c0"), *c2 = dat_find("lt_c2"), *c3 = dat_find("lt_c3");
        const Asset *bh = dat_find("lt_bh"), *bv = dat_find("lt_bv"), *stp = dat_find("lt_stamp"), *seal = dat_find("lt_seal");
        const Asset *cat = dat_find("lt_cat"), *pol = dat_find("lt_polaroid");
        int px = R_SCR.x + 20, py = R_SCR.y + 6, pw = 440, ph = 292, i;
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
        if (hd) gfx_blit(hd, px + (pw - hd->w) / 2, py + 10);
        gfx_text8(px + (pw - 20 * 8) / 2, py + (hd ? 34 : 24), "MERRY CHRISTMAS 2026", PAL_RED);
        if (stp) gfx_blit(stp, px + pw - stp->w - 10, py + 8);
        for (i = 0; i < LROWS; i++) gfx_text8(px + 36, py + 68 + i * 11, let[i], c_ink);
        if (pol) gfx_blit(pol, px + 58, py + ph - pol->h - 14);
        if (cat) gfx_blit(cat, px + pw / 2 - cat->w / 2, py + ph - cat->h - 12);
        if (seal) gfx_blit(seal, px + pw - seal->w - 60, py + ph - seal->h - 18);
        gfx_text8(R_SCR.x + 4, R_SCR.y + R_SCR.h - 9, l_msg, PAL_CYAN);
        return;
    }
    for (r = 0; r < ROWS; r++) {
        if (r == hi_row) gfx_fill(R_SCR.x + 4, R_SCR.y + r * 16, R_SCR.w - 8, 16, pal_nearest(20, 70, 30));
        if (tx[r][0]) gfx_text(R_SCR.x, R_SCR.y + r * 16, tx[r], r == hi_row ? PAL_WHITE : tcol[r]);
    }
    if (st == ST_APP && app == APP_LETTER && ((int)(now_t * 3) & 1))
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
    if (sc.w > 0 && sc.h > 0) { gfx_clip(&sc); draw_screen(); gfx_clip(clip); }
}

void pc_draw(const Rect *clip)
{
    int i, loading = st == ST_LOAD && ((int)((now_t - t0) * 8) & 1);
    if (!open_) return;
    gfx_clip(clip);
    if (a_desk) {            /* the painted PC */
        gfx_blit(a_desk, a_desk->x, a_desk->y);
        if (l_printed && a_paper) {                               /* the letter, coming out of the printer */
            gfx_fill(a_paper->x + 6, a_paper->y - 30, a_paper->w - 12, 36, c_paper);
            for (i = 0; i < 5; i++) gfx_fill(a_paper->x + 12, a_paper->y - 25 + i * 6, a_paper->w - 28 - (i * 13) % 20, 1, c_ink);
        }
        for (i = 0; i < 5; i++) {
            const Rect *d = &r_disk[i];
            if (st >= ST_LOAD && i == app) continue;              /* that one is in the drive */
            if (a_disk[i]) gfx_blit(a_disk[i], d->x, d->y); else gfx_fill(d->x, d->y, d->w, d->h, c_disk[i]);
            gfx_text8(d->x + (46 - 8 * (int)strlen(disk_tag[i])) / 2, d->y + 25, disk_tag[i], PAL_BLACK);
        }
        if (st >= ST_LOAD && a_slot) gfx_fill(a_slot->x + 6, a_slot->y, a_slot->w - 12, a_slot->h, c_disk[app]);
        if (loading && a_led) gfx_fill(a_led->x, a_led->y, a_led->w, a_led->h, PAL_AMBER);
        screen_clipped(clip);
        return;
    }
    /* oak desk */
    if (rect_overlap(clip, &R_DESK)) {
        gfx_fill(0, R_DESK.y, 800, R_DESK.h, c_oak);
        for (i = 0; i < 26; i++) gfx_fill((i * 211) % 700 - 40, R_DESK.y + 10 + (i * 37) % 146, 180 + (i * 53) % 260, 1, (i & 3) ? c_oak_d : c_oak_l);
        gfx_fill(0, R_DESK.y, 800, 3, c_oak_l); gfx_fill(0, R_DESK.y + 3, 800, 2, c_oak_d);
        /* keyboard */
        round_box(214, 500, 372, 78, 6, c_beige_d); round_box(214, 496, 372, 76, 6, c_beige);
        for (i = 0; i < 5 * 22; i++) gfx_fill(224 + (i % 22) * 16, 504 + (i / 22) * 12, 13, 9, (i == 88 + 6) ? c_beige_d : c_beige_l);
        gfx_fill(224 + 6 * 16, 504 + 48, 9 * 16 - 3, 9, c_beige_l);
        /* mouse and its cable */
        round_box(610, 520, 34, 50, 10, c_beige_d); round_box(610, 516, 34, 50, 10, c_beige);
        gfx_fill(626, 518, 2, 18, c_beige_d); gfx_fill(626, 470, 2, 46, c_beige_d);
        /* the box of floppies */
        for (i = 0; i < 5; i++) {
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
        if (st >= ST_LOAD) gfx_fill(R_CASE.x + 316, R_CASE.y + 15, 118, 7, c_disk[app]);   /* the disk in the slot */
        gfx_fill(R_CASE.x + 300, R_CASE.y + 38, 150, 12, c_beige_d);                   /* 5.25" bay */
        for (i = 0; i < 9; i++) gfx_fill(R_CASE.x + 26 + i * 10, R_CASE.y + 14, 4, 34, c_beige_d);   /* vents */
        gfx_text8(R_CASE.x + 136, R_CASE.y + 18, "DANDY PC", PAL_DGRAY);
        gfx_text8(R_CASE.x + 136, R_CASE.y + 32, "486DX-33", c_beige_d);
        gfx_fill(R_PWR.x, R_PWR.y, R_PWR.w, R_PWR.h, c_beige_d); gfx_fill(R_PWR.x + 2, R_PWR.y + 2, R_PWR.w - 4, R_PWR.h - 6, c_beige_l);
        gfx_fill(R_PWR.x - 16, R_PWR.y + 8, 8, 5, PAL_GREEN);                           /* power lamp */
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
        gfx_fill(R_BEZ.x + R_BEZ.w - 40, R_BEZ.y + R_BEZ.h - 21, 10, 5, PAL_GREEN);
        screen_clipped(clip);
    }
}
