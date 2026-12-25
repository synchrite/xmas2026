/* XMAS 2026 - interactive Merry Christmas demo for Pentium-era DOS.
 * VESA 800x600x256, Sound Blaster 16, mouse. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <go32.h>
#include <sys/farptr.h>
#include <pc.h>
#include <crt0.h>
#include <keys.h>
#include <process.h>
#include <unistd.h>
#include <sys/exceptn.h>
#include <signal.h>
#include <setjmp.h>
#include <dpmi.h>
#include <go32.h>
#include "xmas.h"
#include <conio.h>

/* leave out parts of the C runtime the program never uses (saves floppy space):
   no wildcard expansion of the command line, no DJGPP.ENV file */
char **__crt0_glob_function(char *arg) { (void)arg; return 0; }
void __crt0_load_environment_file(char *progname) { (void)progname; }
/* no C++ exception frames to register */
void __register_frame_info(const void *a, void *b) { (void)a; (void)b; }
void *__deregister_frame_info(const void *a) { (void)a; return 0; }

int _crt0_startup_flags = _CRT0_FLAG_LOCK_MEMORY;

extern Rect dirty[];
extern int ndirty;

static int demo_on = 0;      /* 2 while a /script runs (skips first-run setup) */

/* /script FILE: timed input script (test aid).  One step per line: "seconds command [arg]".
   click HOTSPOT | xy X,Y | key NAME | hold NAME | rel NAME | shot FILE | quit */
static struct { float t; char cmd; char arg[19]; } scr[320];
static int scr_n = 0, scr_i = 0, scr_key = 0, scr_shot = -1, scr_quit = 0, scr_mx = 400, scr_my = 300;

static int key_named(const char *a, int scan)
{
    static const struct { const char *n; int k, sc; } km[] = {
        {"esc", K_Escape, 1}, {"enter", K_Return, 0x1C}, {"space", ' ', 0x39}, {"bksp", K_BackSpace, 0x0E},
        {"up", K_Up, SC_UP}, {"down", K_Down, SC_DOWN}, {"left", K_Left, SC_LEFT}, {"right", K_Right, SC_RIGHT},
        {"pgup", K_PageUp, 0}, {"pgdn", K_PageDown, 0}, {"f1", K_F1, 0}, {"f2", K_F2, 0}, {"f3", K_F3, 0}, {"f10", K_F10, 0},
        {"z", 'z', SC_Z}, {NULL, 0, 0}};
    int i;
    for (i = 0; km[i].n; i++) if (!strcmp(a, km[i].n)) return scan ? km[i].sc : km[i].k;
    if (scan && a[0] >= '1' && a[0] <= '9' && !a[1]) return a[0] - '1' + 2;      /* number row */
    return scan ? 0 : (unsigned char)a[0];
}

static void script_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[80];
    if (!f) return;
    while (scr_n < 320 && fgets(line, sizeof line, f)) {
        char *q = line, *e;
        if (line[0] < '0' || line[0] > '9') continue;
        scr[scr_n].t = (float)strtod(q, &q);         /* seconds, any number of decimals */
        while (*q == ' ') q++;
        scr[scr_n].cmd = *q;
        while (*q && *q != ' ' && *q != '\n') q++;
        while (*q == ' ') q++;
        e = q + strlen(q);
        while (e > q && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0;
        strncpy(scr[scr_n].arg, q, sizeof scr[0].arg - 1);
        scr_n++;
    }
    fclose(f);
}

static void script_step(double t)
{
    while (scr_i < scr_n && t >= scr[scr_i].t && !scr_key && scr_shot < 0) {
        const char *a = scr[scr_i].arg;
        switch (scr[scr_i].cmd) {
        case 'c': { Rect r = dat_hot(a); scr_mx = r.x + r.w / 2; scr_my = r.y + r.h / 2; mouse.pressed = 1; mouse.buttons = 1; } break;
        case 'x': scr_mx = atoi(a); scr_my = atoi(strchr(a, ',') ? strchr(a, ',') + 1 : "0"); mouse.pressed = 1; mouse.buttons = 1; break;
        case 'm': scr_mx = atoi(a); scr_my = atoi(strchr(a, ',') ? strchr(a, ',') + 1 : "0"); break;
        case 'k': scr_key = key_named(a, 0); break;
        case 'h': key_state[key_named(a, 1)] = 1; break;
        case 'r': key_state[key_named(a, 1)] = 0; break;
        case 's': scr_shot = scr_i; break;
        case 'q': scr_quit = 1; break;
        }
        scr_i++;
    }
}

static const Asset *cur_arrow, *cur_hand, *cur_tap, *cur_grab, *cur_fist;
static double tap_t0 = -9;
static const Asset *cursor;
static int cur_x = -100, cur_y = -100, kb_click = 0;

static Rect cursor_rect(const Asset *c, int x, int y)
{
    Rect r; r.x = x - c->px; r.y = y - c->py; r.w = c->w; r.h = c->h;
    return r;
}

static void compose(const Rect *r)
{
    Rect cr = cursor_rect(cursor, cur_x, cur_y);
    Rect o;
    if (perf_on) perf_mark = now_seconds();
    if (manual_is_open()) {                   /* the booklet is held over everything else */
        gfx_clip(r);
        manual_draw();
        if (rect_overlap(r, &cr)) gfx_blit(cursor, cr.x, cr.y);
        return;
    }
    if (!games_covers(r) && !pc_covers(r)) {      /* skip everything hidden behind a full overlay */
        if ((games_opaque(&o) || pc_opaque(&o) || deck_opaque(&o)) && rect_overlap(r, &o)) {
            /* a close-up hides part of this rectangle: draw the room only in the strips around it */
            Rect s;
            int rx1 = r->x + r->w, ry1 = r->y + r->h, ox1 = o.x + o.w, oy1 = o.y + o.h;
            int ty = r->y > o.y ? r->y : o.y, by = ry1 < oy1 ? ry1 : oy1;
            if (r->y < o.y) { s.x = r->x; s.y = r->y; s.w = r->w; s.h = o.y - r->y; room_draw(&s); }
            if (ry1 > oy1) { s.x = r->x; s.y = oy1; s.w = r->w; s.h = ry1 - oy1; room_draw(&s); }
            if (r->x < o.x) { s.x = r->x; s.y = ty; s.w = o.x - r->x; s.h = by - ty; room_draw(&s); }
            if (rx1 > ox1) { s.x = ox1; s.y = ty; s.w = rx1 - ox1; s.h = by - ty; room_draw(&s); }
        } else room_draw(r);
        deck_draw(r);
        PERF(6);
        crt_draw(r);
        rack_draw(r);
        PERF(7);
    }
    games_draw(r);
    PERF(8);
    pc_draw(r);
    PERF(9);
    menu_draw(r);
    if (rect_overlap(r, &cr)) {
        gfx_clip(r);
        gfx_blit(cursor, cr.x, cr.y);
    }
}

static FILE *perf_log;
static double perf_compose, perf_palette, perf_sync, perf_present;
int perf_on = 0;
double perf_stage[12], perf_mark;
double perf_upd[8];              /* /perf: room, deck, rack, games, pc, tv set, the cat's frames, the mixer */
#define UPD(i, call) do { if (perf_log) { double a_ = now_seconds(); call; perf_upd[i] += now_seconds() - a_; } else { call; } } while (0)
static unsigned long perf_pixels, perf_rects;

static void frame(double t)
{
    static unsigned char pal[768];
    int i;
    double a = perf_log ? now_seconds() : 0, b;
    perf_pixels = perf_rects = 0;
    for (i = 0; i < ndirty; i++) { compose(&dirty[i]); perf_pixels += dirty[i].w * dirty[i].h; }
    perf_rects = ndirty;
    if (perf_log) { b = now_seconds(); perf_compose = b - a; a = b; }
    room_palette(pal, t);
    if (perf_log) { b = now_seconds(); perf_palette = b - a; a = b; }
    {   /* Wait for the monitor only while the room is keeping 25 frames a second.  Slower than that the wait is a
           tenth of the machine spent doing nothing, and a torn frame is the lesser fault. */
        static double shown;
        double n = now_seconds();
#ifdef __wasm__
        vid_vsync();                    /* the web version keeps its time, and tells the page what is up, in there */
#else
        if (n - shown < 0.040) vid_vsync();
#endif
        shown = n;
    }
    if (perf_log) { b = now_seconds(); perf_sync = b - a; a = b; }
    vid_setpal(pal);
    for (i = 0; i < ndirty; i++) vid_present(&dirty[i]);
    if (perf_log) perf_present = now_seconds() - a;
    ndirty = 0;
}

/* Compile with -DBOOT_TEST for a BOOT.LOG of how long each part of the start-up took; empty otherwise. */
#ifdef BOOT_TEST
void boot_mark(const char *what) { static double was; double n = now_seconds(); FILE *f = fopen("BOOT.LOG", "a"); if (f) { fprintf(f, "%6.2f  +%5.2f  %s\n", n, n - was, what); fclose(f); } was = now_seconds(); }
#define BOOT(w) boot_mark(w)
#else
#define BOOT(w)
#endif
static char exe_dir[256];
static int ctmouse_loaded = 0, kb_cursor = 0;

static void exe_file(char *out, const char *name)
{
    strcpy(out, exe_dir); strcat(out, name);
}

/* A write-protected or missing disk must not put DOS's Abort/Retry/Fail prompt over the picture:
   a three-byte real-mode handler answers "fail", and the file call simply returns an error. */
static void quiet_critical_errors(void)
{
    static const unsigned char stub[3] = {0xB0, 0x03, 0xCF};       /* mov al,3 ; iret */
    int sel, seg = __dpmi_allocate_dos_memory(1, &sel);
    __dpmi_raddr v;
    if (seg < 0) return;
    dosmemput(stub, 3, seg * 16);
    v.segment = (unsigned short)seg; v.offset16 = 0;
    __dpmi_set_real_mode_interrupt_vector(0x24, &v);
}

/* use the mouse driver; if none is loaded, load the bundled CuteMouse (CTMOUSE.EXE) */
static void setup_mouse(void)
{
    if (!mouse_init()) {
        char p[300];
        exe_file(p, "CTMOUSE.EXE");
        if (access(p, R_OK) == 0) {
            spawnl(P_WAIT, p, p, "/Q", NULL);
            if (mouse_init()) ctmouse_loaded = 1;
        }
    }
    kb_cursor = cfg.mouse || !mouse_present();
}

static void next_shot_name(char *out)
{
    int n;
    for (n = 1; n < 10000; n++) {
        char nm[16];
        sprintf(nm, "XMAS%04d.BMP", n);
        exe_file(out, nm);
        if (access(out, F_OK) != 0) return;
    }
}

int main(int argc, char **argv)
{
    int no_voice = 0, want_title = 1, title_shots = 0;
    double t0, t, last, quit_at = -1;
    int running = 1, i, force_setup = 0, have_cfg;
    __djgpp_set_ctrl_c(0);                 /* Ctrl+C must not drop to DOS with the screen and sound card still set up */
    const char *dat = "XMAS.DAT";
    for (i = 1; i < argc; i++) {
        if (!stricmp(argv[i], "/setup") || !stricmp(argv[i], "-setup")) force_setup = 1;
        if (!stricmp(argv[i], "/novoice")) no_voice = 1;
        if (!stricmp(argv[i], "/notitle")) want_title = 0;
        if (!stricmp(argv[i], "/s")) title_saver_only = 1;
        if (!stricmp(argv[i], "/title")) want_title = 2;
        if (!stricmp(argv[i], "/nohalf")) title_half = 0;
        if (!stricmp(argv[i], "/titleloopshots")) {want_title=2;title_shots=2;}
        if (!stricmp(argv[i], "/titleshots")) { want_title = 2; title_shots = 1; }
        if (!stricmp(argv[i], "/script") && i + 1 < argc) { script_load(argv[i + 1]); demo_on = scr_n > 0 ? 2 : 0; }
    }
    if (demo_on && want_title == 1) want_title = 0;      /* scripted runs skip it unless asked */
    {
        char *s;
        strncpy(exe_dir, argv[0], sizeof exe_dir - 16);
        exe_dir[sizeof exe_dir - 16] = 0;
        s = strrchr(exe_dir, '\\');
        if (!s) s = strrchr(exe_dir, '/');
        if (s) s[1] = 0; else exe_dir[0] = 0;
    }
    cfg_set_path(argv[0]);
    have_cfg = cfg_load();
    if ((!have_cfg && !demo_on) || force_setup) {
        if (!cfg_setup_screen()) { printf("\nSetup cancelled.\n"); return 0; }
    }

    /* look for the data file next to the executable */
    {
        static char path[256];
        char *s;
        strncpy(path, argv[0], sizeof path - 16);
        path[sizeof path - 16] = 0;
        s = strrchr(path, '\\');
        if (!s) s = strrchr(path, '/');
        if (s) {
            FILE *f;
            strcpy(s + 1, "XMAS.DAT");
            if ((f = fopen(path, "rb")) != NULL) { fclose(f); dat = path; }
        }
    }
    srand((unsigned)(now_seconds() * 1000) ^ (unsigned)_farpeekl(_dos_ds, 0x46C));      /* BIOS tick count, not the C library clock */
    printf("XMAS 2026  build %s - loading...\n", XMAS_BUILD);
    BOOT("start"); dat_load(dat); BOOT("XMAS.DAT");
    { char p2[300]; exe_file(p2, "PC.DAT"); dat_load_extra(p2); }      /* optional: the painted Dandy PC */
    BOOT("PC.DAT");
    { char p2[300]; exe_file(p2, "GIFT.DAT"); dat_load_extra(p2); }    /* optional, private: the gift floppy's tracker tunes */
    quiet_critical_errors();            /* an empty drive is an answer, not "Abort, Retry, Fail" */
    /* Optional media is loaded by the Dandy PC importer, never prompted at boot. */
    BOOT("GIFT.DAT");
    music_tape_used(0);                 /* measure every module now, behind "loading", not in the first frame of the room */
    {   /* live voice for the XMAS TALK tape (SBTALKER + our capture driver), loaded in text mode */
        char p[300];
        exe_file(p, "XMASTALK.TXT");
        music_talk_script(p);
        if (!no_voice && talker_init(exe_dir)) printf("SBTALKER voice ready.\n");
    }
    BOOT("songs measured, talker");
    if (!sb_init() && cfg.sound) printf("Sound Blaster not found at %Xh - running silent.\n", cfg.port);

    BOOT("sound card"); vid_init(cfg.gfx);
    cfg.gfx = vid_mode();           /* VGA if the card has no SVGA mode */
    gfx_load_font();
    {
        static unsigned char black[768];
        vid_setpal(black);
    }
    setup_mouse();
    menu_init();

    BOOT("video, mouse"); manual_init();
    cur_arrow = dat_get("c_arrow");
    cur_hand = dat_get("c_hand");
    cur_tap = dat_find("c_tap"); cur_grab = dat_find("c_grab"); cur_fist = dat_find("c_fist");
    cursor = cur_arrow;
    BOOT("manual"); room_init(); BOOT("room");
    deck_init();
    rack_init();
    games_init();
    kb_init(); BOOT("deck, rack, games");

    for (i = 1; i < argc; i++) if (!stricmp(argv[i], "/perf")) {
        perf_log = fopen("PERF.CSV", "w"); perf_on = perf_log != NULL;
        if (perf_log) fprintf(perf_log, "time,dt,update_ms,audio_ms,compose_ms,palette_ms,sync_ms,present_ms,rects,pixels,lfb\n");
    }
    /* The title screen: a procedural intro over Carol of the Bells, skipped by any key.  It
       is left out of scripted runs unless /title asks for it, so the test scripts still start
       their clocks on the room; /titleshots has it photograph itself as it goes. */
    if (title_saver_only) {             /* the screen saver: with whatever modules lie in its own folder, and then out */
        import_begin(exe_dir[0] ? exe_dir : ".");
        while (import_busy()) import_step();
        title_run(title_shots);
        kb_shutdown(); sb_shutdown(); vid_shutdown(); talker_shutdown();
        if (ctmouse_loaded) { char p[300]; exe_file(p, "CTMOUSE.EXE"); spawnl(P_WAIT, p, p, "/U", NULL); }
        return 0;
    }
    if (want_title) title_run(title_shots);

    dirty_all();
    now_reset(); t0 = 0; last = 0;
    while (running) {
        double dt, raw_dt, update_start = 0, update_ms = 0, audio_ms = 0, audio_start = 0;
        int hov;
        const Asset *want;
        t = now_seconds() - t0;
        raw_dt = dt = t - last;
        if (dt > 0.1) dt = 0.1;
        if (dt < 0) dt = 0;
        last = t;

        /* fade in / out via the DAC */
        if (quit_at < 0) { room_brightness = (float)(t / 1.5); if (room_brightness > 1) room_brightness = 1; }
        else {
            room_brightness = (float)(1 - (t - quit_at) / 0.8);
            if (room_brightness <= 0) { room_brightness = 0; running = 0; }
        }

        while (scr_key || kbhit()) {
            int k = scr_key ? scr_key : getkey();
            scr_key = 0;
            if (manual_is_open()) { manual_key(k); continue; }
            if (menu_is_open()) { menu_key(k == K_F10 || k == K_F1 ? K_Escape : k); continue; }
            if (games_is_open()) { games_key(k == K_Escape ? 27 : (k == K_Return || k == 13) ? 13 : k); continue; }
            if (k == K_F10 || k == K_F1) { menu_open(); continue; }
            if (pc_is_open()) { pc_key(k); continue; }
            if (k == K_Escape) {
                if (rack_is_open()) rack_close();
                else if (deck_is_open()) deck_close();
                else menu_open();
            } else if (kb_cursor && (k == K_Return || k == ' ')) {
                kb_click = 1;
            } else if ((k == 'c' || k == 'C') && !rack_is_open() && !deck_is_open()) {
                room_unwrap_pc(); pc_open();
            } else if ((k == 'd' || k == 'D') && !rack_is_open()) {
                if (deck_is_open()) deck_close(); else deck_open();
            } else if ((k == 't' || k == 'T') && !deck_is_open()) {
                if (rack_is_open()) rack_close(); else rack_open();
            }
        }

        mouse_poll();
        if (kb_cursor && !games_is_open() && (!pc_is_open() || pc_wants_pointer())) {
            /* arrow keys move the pointer, Enter/Space click */
            static float kx = SCR_W / 2, ky = SCR_H / 2, sp = 0;
            int dx = key_state[SC_RIGHT] - key_state[SC_LEFT], dy = key_state[SC_DOWN] - key_state[SC_UP];
            if (menu_is_open()) dx = dy = 0;
            if (dx || dy) { sp += (float)dt * 900; if (sp > 700) sp = 700; } else sp = 120;
            kx += dx * sp * (float)dt; ky += dy * sp * (float)dt;
            if (kx < 0) kx = 0;
            if (ky < 0) ky = 0;
            if (kx > SCR_W - 1) kx = SCR_W - 1;
            if (ky > SCR_H - 1) ky = SCR_H - 1;
            if (!mouse_present() || cfg.mouse) { mouse.x = (int)kx; mouse.y = (int)ky; mouse.buttons = 0; mouse.pressed = 0; }
            { static int sp0 = 0; int sp1 = pc_wants_pointer() && key_state[0x39];
              if (sp1) { mouse.buttons = 1; if (!sp0) mouse.pressed = 1; }      /* Space clicks, and held it paints */
              sp0 = sp1; }
            { static int kb_down = 0;       /* a keyboard click is a press followed by a release */
              if (kb_click) { mouse.pressed = 1; mouse.buttons = 1; kb_down = 1; kb_click = 0; }
              else if (kb_down) { mouse.released = 1; kb_down = 0; } }
        }
        script_step(t);
        if (scr_n) { mouse.x = scr_mx; mouse.y = scr_my; }
        if (scr_quit && quit_at < 0) quit_at = t;
        if (quit_at < 0) {
            if (manual_is_open()) { if (mouse.pressed & 1) manual_click(mouse.x, mouse.y); }
            else if (menu_is_open()) { menu_hover(mouse.x, mouse.y); menu_mouse(); }
            else if (pc_is_open()) pc_mouse();
            else if (games_is_open()) games_mouse();
            else if (rack_is_open()) rack_mouse();
            else if ((mouse.pressed & 1) && crt_hit(mouse.x, mouse.y)) { room_unwrap_pc(); pc_open(); }      /* the talking monitor leads to the big PC */
            else if (deck_is_open()) deck_mouse();
            else if (mouse.pressed & 1) room_click(mouse.x, mouse.y);
            if (mouse.pressed) room_activity();
        }

        if (perf_log) update_start = now_seconds();
        UPD(0, room_update(t, dt));
        UPD(1, deck_update(t, dt));
        UPD(2, rack_update(t, dt));
        UPD(3, games_update(dt));
        UPD(4, pc_update(t, dt));
        UPD(5, crt_update());
        if (perf_log) { audio_start = now_seconds(); update_ms = audio_start - update_start; }
        sb_update();
        if (perf_log) audio_ms = now_seconds() - audio_start;

        switch (menu_take_action()) {
        case MENU_GFX:
            vid_leave(); vid_init(cfg.gfx); mouse_ranges(); dirty_all();
            if (vid_mode() != cfg.gfx) { cfg.gfx = vid_mode(); cfg_save(); menu_status("This card has no SVGA 800x600: using VGA"); }
            else menu_status(cfg.gfx == MODE_SVGA ? "SVGA 800x600" : "Graphics mode changed");
            break;
        case MENU_SOUND:
            sb_shutdown();
            menu_status(sb_init() ? "Sound Blaster ready" : (cfg.sound ? "No Sound Blaster at those settings" : "Sound off"));
            break;
        case MENU_MOUSE: kb_cursor = cfg.mouse || !mouse_present(); menu_status(kb_cursor ? "Arrow keys move the pointer" : "Mouse driver"); break;
        case MENU_SHOT: {
            char p[300];
            int was = menu_is_open();
            menu_close(); for (i = 0; i < ndirty; i++) compose(&dirty[i]); ndirty = 0;
            next_shot_name(p);
            if (vid_screenshot(p)) { if (was) menu_open(); { char *q = p + strlen(p); while (q > p && q[-1] != '\\' && q[-1] != '/' && q[-1] != ':') q--; menu_status(q); } }
            else { if (was) menu_open(); menu_status("Could not save the screenshot"); }
            break; }
        case MENU_RESET:
            kb_shutdown(); sb_shutdown(); vid_shutdown(); talker_shutdown();
            if (ctmouse_loaded) { char p[300]; exe_file(p, "CTMOUSE.EXE"); spawnl(P_WAIT, p, p, "/U", NULL); }   /* the new copy loads its own */
            execv(argv[0], argv);
            return 1;
        case MENU_QUIT: menu_close(); quit_at = t; break;
        }

        hov = manual_is_open() ? 1 : menu_is_open() ? menu_hover(mouse.x, mouse.y) || 1
            : pc_is_open() ? pc_hover(mouse.x, mouse.y)
            : games_is_open() ? games_hover(mouse.x, mouse.y)
            : (!rack_is_open() && crt_hit(mouse.x, mouse.y)) ? 1
            : rack_is_open() ? rack_hover(mouse.x, mouse.y)
            : deck_is_open() ? deck_hover(mouse.x, mouse.y)
            : room_hover(mouse.x, mouse.y);
        want = hov ? cur_hand : cur_arrow;
        {   /* the window is grasped; anything else you can use gets a little double tap when clicked */
            int over_win = !manual_is_open() && !menu_is_open() && !pc_is_open() && !games_is_open() && !deck_is_open() && !rack_is_open() && room_over_window(mouse.x, mouse.y);
            double e;
            if (over_win && cur_grab) want = cur_grab;
            if ((mouse.pressed & 1) && (hov || over_win)) tap_t0 = t;
            e = t - tap_t0;
            if (e < 0.32) {
                if (over_win) { if (cur_fist) want = cur_fist; }
                else if (hov && cur_tap && !(((int)(e / 0.08)) & 1)) want = cur_tap;
            }
        }
        if (mouse.x != cur_x || mouse.y != cur_y || want != cursor) {
            Rect a = cursor_rect(cursor, cur_x, cur_y);
            Rect b;
            cursor = want; cur_x = mouse.x; cur_y = mouse.y;
            b = cursor_rect(cursor, cur_x, cur_y);
            dirty_addr(&a); dirty_addr(&b);
        }
        frame(t);
        if (scr_shot >= 0) { vid_screenshot(scr[scr_shot].arg); scr_shot = -1; }
        if (perf_log) audio_start = now_seconds();
        if (quit_at >= 0) actl.volume *= room_brightness > 0 ? room_brightness : 0;      /* the sound goes down with the picture */
        sb_update();
        music_talk_service();
        if (games_music_on()) fm_service(0, 0, 1); else music_fm_service();      /* FM tune waits with the tape */
        if (perf_log) {
            audio_ms += now_seconds() - audio_start;
            fprintf(perf_log, "%.3f,%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%lu,%lu,%d", t, raw_dt, update_ms*1000, audio_ms*1000, perf_compose*1000, perf_palette*1000, perf_sync*1000, perf_present*1000, perf_rects, perf_pixels, vid_using_lfb());
            for (i = 0; i < 12; i++) { fprintf(perf_log, ",%.3f", perf_stage[i] * 1000); perf_stage[i] = 0; }
            for (i = 0; i < 8; i++) { fprintf(perf_log, ",%.3f", perf_upd[i] * 1000); perf_upd[i] = 0; }
            fprintf(perf_log, "\n");
        }
    }
    if (perf_log) fclose(perf_log);
    for (i = 0; i < 3; i++) sb_update();
    kb_shutdown();
    sb_shutdown();
    vid_shutdown();
    talker_shutdown();
    if (ctmouse_loaded) { char p[300]; exe_file(p, "CTMOUSE.EXE"); spawnl(P_WAIT, p, p, "/U", NULL); }
    end_screen();           /* the shareware-style goodbye page; the DOS prompt appears under it */
    return 0;
}
