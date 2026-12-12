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
#include "xmas.h"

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

/* /demo: scripted clicks through the hotspots (attract mode and test aid) */
static const struct { double t; const char *hot; } demo[] = {
    {4, "h_tv"}, {7, "h_tv"}, {10, "h_tv"}, {13, "h_tv"}, {16, "h_tv"}, {19, "h_star1"},
    {20, "h_orn_red"}, {21, "h_fire"}, {16, "@SANTA"}, {19, "h_window"}, {27, "h_cat"}, {26, "h_rack"},
    {29, "tape5"}, {35, "nk_volume"}, {36, "nk_volume"}, {38, "nk_bass"}, {41, "k_stop"},
    {43, "tape_esc"}, {45, "h_tree"}, {48, "h_gift1"}, {49, "h_gift0"}, {50, "h_card2"},
    {52, "h_nes"}, {54, "h_pad"}, {56, "@ENT"}, {60, "@R+"}, {61, "@Z"}, {62.5, "@Z"}, {64, "@Z"}, {65.5, "@Z"},
    {67, "@R-"}, {67.5, "@ESC"}, {68, "@DN"}, {68.5, "@ENT"}, {69, "@L+"}, {69.6, "@L-"}, {70, "@Z"},
    {74, "@ESC"}, {74.5, "@DN"}, {75, "@ENT"}, {77, "@U+"}, {78, "@U-"}, {78.5, "@L+"},
    {81, "@L-"}, {81.5, "@ESC"}, {82, "@DN"}, {82.5, "@ENT"}, {83, "@U+"}, {83.5, "@Z"}, {84, "@Z"}, {84.5, "@Z"},
    {86, "@U-"}, {88, "@ESC"}, {88.5, "@ESC"},
    {90, "h_orn_plad"}, {90.5, "h_orn_slvr"}, {91, "h_orn_red2"}, {91.5, "h_orn_appl2"}, {92, "h_orn_house"}, {92.5, "h_star1"},
    {94, "h_card0"}, {94.5, "h_card1"}, {95, "h_card2"}, {95.5, "h_card3"}, {96, "h_card4"}, {96.5, "h_card5"},
    {97, "h_frame"}, {0, NULL}
};
static int demo_on = 0, demo_i = 0, demo_release = 0;
static double demo_release_t = 0;

static void demo_step(double t)
{
    Rect r;
    if (demo_release && t >= demo_release_t) { key_state[demo_release] = 0; demo_release = 0; }
    if (!demo_on || !demo[demo_i].hot || t < demo[demo_i].t) return;
    if (demo[demo_i].hot[0] == '@') {
        const char *h = demo[demo_i].hot + 1;
        static const struct { const char *n; int sc; } km[] = {{"R", SC_RIGHT}, {"L", SC_LEFT}, {"U", SC_UP}, {"D", SC_DOWN}, {"Z", SC_Z}, {NULL, 0}};
        int k;
        if (!strcmp(h, "SANTA")) window_santa();
        else if (!strcmp(h, "ENT")) games_key(13);
        else if (!strcmp(h, "ESC")) games_key(27);
        else if (!strcmp(h, "DN")) { key_state[SC_DOWN] = 1; demo_release = SC_DOWN; demo_release_t = t + 0.1; }
        else if (!strcmp(h, "Z")) { key_state[SC_Z] = 1; demo_release = SC_Z; demo_release_t = t + 0.25; }
        else for (k = 0; km[k].n; k++)
            if (h[0] == km[k].n[0]) key_state[km[k].sc] = h[1] == '+';
    } else if (!strcmp(demo[demo_i].hot, "tape_esc")) {
        if (deck_is_open()) deck_close();
    } else {
        r = dat_hot(demo[demo_i].hot);
        mouse.x = r.x + r.w * 3 / 4; mouse.y = r.y + r.h / 2;
        mouse.pressed = 1; mouse.buttons = 1;
    }
    demo_i++;
}

/* /script FILE: timed input script (test aid).  One step per line: "seconds command [arg]".
   click HOTSPOT | xy X,Y | key NAME | hold NAME | rel NAME | shot FILE | quit */
static struct { float t; char cmd; char arg[19]; } scr[320];
static int scr_n = 0, scr_i = 0, scr_key = 0, scr_shot = -1, scr_quit = 0, scr_mx = 400, scr_my = 300;

static int key_named(const char *a, int scan)
{
    static const struct { const char *n; int k, sc; } km[] = {
        {"esc", K_Escape, 1}, {"enter", K_Return, 0x1C}, {"space", ' ', 0x39}, {"bksp", K_BackSpace, 0x0E},
        {"up", K_Up, SC_UP}, {"down", K_Down, SC_DOWN}, {"left", K_Left, SC_LEFT}, {"right", K_Right, SC_RIGHT},
        {"pgup", K_PageUp, 0}, {"pgdn", K_PageDown, 0}, {"f1", K_F1, 0}, {"f2", K_F2, 0}, {"f10", K_F10, 0},
        {"z", 'z', SC_Z}, {NULL, 0, 0}};
    int i;
    for (i = 0; km[i].n; i++) if (!strcmp(a, km[i].n)) return scan ? km[i].sc : km[i].k;
    return scan ? 0 : (unsigned char)a[0];
}

static void script_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[80];
    if (!f) return;
    while (scr_n < 320 && fgets(line, sizeof line, f)) {
        char *q = line, *e;
        int tenths;
        if (line[0] < '0' || line[0] > '9') continue;
        tenths = (int)strtol(q, &q, 10) * 10;
        if (*q == '.') { tenths += q[1] - '0'; q += 2; }
        while (*q == ' ') q++;
        scr[scr_n].t = tenths / 10.0f;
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
static int pcdemo = 0;
static int cur_x = -100, cur_y = -100, kb_click = 0;

static Rect cursor_rect(const Asset *c, int x, int y)
{
    Rect r; r.x = x - c->px; r.y = y - c->py; r.w = c->w; r.h = c->h;
    return r;
}

static void compose(const Rect *r)
{
    Rect cr = cursor_rect(cursor, cur_x, cur_y);
    if (!games_covers(r) && !pc_covers(r)) {      /* skip everything hidden behind a full overlay */
        room_draw(r);
        deck_draw(r);
        crt_draw(r);
        rack_draw(r);
    }
    games_draw(r);
    pc_draw(r);
    menu_draw(r);
    if (rect_overlap(r, &cr)) {
        gfx_clip(r);
        gfx_blit(cursor, cr.x, cr.y);
    }
}

static FILE *perf_log;
static double perf_compose, perf_palette, perf_sync, perf_present;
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
    vid_vsync();
    if (perf_log) { b = now_seconds(); perf_sync = b - a; a = b; }
    vid_setpal(pal);
    for (i = 0; i < ndirty; i++) vid_present(&dirty[i]);
    if (perf_log) perf_present = now_seconds() - a;
    ndirty = 0;
}

static char exe_dir[256];
static int ctmouse_loaded = 0, kb_cursor = 0;

static void exe_file(char *out, const char *name)
{
    strcpy(out, exe_dir); strcat(out, name);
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
    double t0, t, last, quit_at = -1;
    int running = 1, i, force_setup = 0, have_cfg;
    __djgpp_set_ctrl_c(0);                 /* Ctrl+C must not drop to DOS with the screen and sound card still set up */
    const char *dat = "XMAS.DAT";
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "/demo") || !strcmp(argv[i], "-demo")) demo_on = 1;
        if (!stricmp(argv[i], "/setup") || !stricmp(argv[i], "-setup")) force_setup = 1;
        if (!stricmp(argv[i], "/script") && i + 1 < argc) { script_load(argv[i + 1]); demo_on = scr_n > 0 ? 2 : 0; }
    }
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
    printf("XMAS 2026 - loading...\n");
    dat_load(dat);
    { char p2[300]; exe_file(p2, "PC.DAT"); dat_load_extra(p2); }      /* optional: the painted Dandy PC */
    for (i = 1; i < argc; i++) if (!stricmp(argv[i], "/pcdemo")) pcdemo = 1;
    for (i = 1; i < argc; i++) if (!stricmp(argv[i], "/musbench")) {
        /* how much faster than real time each tape's music renders (needs to stay well above 1) */
        static float bl[1024], br[1024];
        FILE *f = fopen("MUSBENCH.LOG", "w");
        int tp, k;
        for (tp = 0; tp < NUM_TAPES - 1; tp++) {
            double t1;
            music_render(bl, br, 1, 22050);
            music_load_side(tp, 0); music_seek(40); music_play(1);
            t1 = now_seconds();
            for (k = 0; k < 20 * 22050 / 1024; k++) music_render(bl, br, 1024, 22050);
            fprintf(f, "tape %d: 20 s of music in %.2f s\n", tp, now_seconds() - t1);
        }
        fclose(f);
        return 0;
    }
    {   /* live voice for the XMAS TALK tape (SBTALKER + our capture driver), loaded in text mode */
        char p[300];
        exe_file(p, "XMASTALK.TXT");
        music_talk_script(p);
        if (talker_init(exe_dir)) printf("SBTALKER voice ready.\n");
    }
    if (!sb_init() && cfg.sound) printf("Sound Blaster not found at %Xh - running silent.\n", cfg.port);

    vid_init(cfg.gfx);
    gfx_load_font();
    {
        static unsigned char black[768];
        vid_setpal(black);
    }
    setup_mouse();
    menu_init();

    cur_arrow = dat_get("c_arrow");
    cur_hand = dat_get("c_hand");
    cur_tap = dat_find("c_tap"); cur_grab = dat_find("c_grab"); cur_fist = dat_find("c_fist");
    cursor = cur_arrow;
    room_init();
    deck_init();
    rack_init();
    games_init();
    kb_init();

    for (i = 1; i < argc; i++) if (!stricmp(argv[i], "/perf")) {
        perf_log = fopen("PERF.CSV", "w");
        if (perf_log) fprintf(perf_log, "time,dt,update_ms,audio_ms,compose_ms,palette_ms,sync_ms,present_ms,rects,pixels,lfb\n");
    }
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
            actl.volume *= 0.9f;
            if (room_brightness <= 0) { room_brightness = 0; running = 0; }
        }

        while (scr_key || kbhit()) {
            int k = scr_key ? scr_key : getkey();
            scr_key = 0;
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
                pc_open();
            } else if ((k == 'd' || k == 'D') && !rack_is_open()) {
                if (deck_is_open()) deck_close(); else deck_open();
            } else if ((k == 't' || k == 'T') && !deck_is_open()) {
                if (rack_is_open()) rack_close(); else rack_open();
            }
        }

        mouse_poll();
        if (kb_cursor && !games_is_open() && !pc_is_open()) {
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
            { static int kb_down = 0;       /* a keyboard click is a press followed by a release */
              if (kb_click) { mouse.pressed = 1; mouse.buttons = 1; kb_down = 1; kb_click = 0; }
              else if (kb_down) { mouse.released = 1; kb_down = 0; } }
        }
        if (demo_on == 1) demo_step(t);
        script_step(t);
        if (scr_n) { mouse.x = scr_mx; mouse.y = scr_my; }
        if (scr_quit && quit_at < 0) quit_at = t;
        if (pcdemo) {      /* /pcdemo: walk through the Dandy PC by itself (for testing) */
            static const struct { float at; int k; } pk[] = {{12, '1'}, {15.5f, K_Return}, {17, K_PageDown}, {18.5f, K_Escape}, {19, K_Escape},
                {20, '3'}, {24, K_Escape}, {25, '5'}, {28.5f, 'H'}, {28.7f, 'i'}, {28.9f, '!'}, {30, K_F2}, {33, K_Escape}, {34, K_Escape}, {35, '4'}, {38.5f, K_Return}, {0, 0}};
            static int pi = -1;
            if (pi < 0) { pc_open(); pi = 0; }
            while (pk[pi].k && t >= pk[pi].at) pc_key(pk[pi++].k);
        }
        if (quit_at < 0) {
            if (menu_is_open()) { menu_hover(mouse.x, mouse.y); menu_mouse(); }
            else if (pc_is_open()) pc_mouse();
            else if (games_is_open()) games_mouse();
            else if (rack_is_open()) rack_mouse();
            else if ((mouse.pressed & 1) && crt_hit(mouse.x, mouse.y)) pc_open();      /* the talking monitor leads to the big PC */
            else if (deck_is_open()) deck_mouse();
            else if (mouse.pressed & 1) room_click(mouse.x, mouse.y);
            if (mouse.pressed) room_activity();
        }

        if (perf_log) update_start = now_seconds();
        room_update(t, dt);
        deck_update(t, dt);
        rack_update(t, dt);
        games_update(dt);
        pc_update(t, dt);
        crt_update();
        if (perf_log) { audio_start = now_seconds(); update_ms = audio_start - update_start; }
        sb_update();
        if (perf_log) audio_ms = now_seconds() - audio_start;

        switch (menu_take_action()) {
        case MENU_GFX:
            vid_leave(); vid_init(cfg.gfx); mouse_ranges(); dirty_all();
            menu_status(cfg.gfx == MODE_SVGA ? "SVGA 800x600" : "Graphics mode changed");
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
            if (vid_screenshot(p)) { if (was) menu_open(); menu_status(strrchr(p, '\\') ? strrchr(p, '\\') + 1 : p); }
            else { if (was) menu_open(); menu_status("Could not save the screenshot"); }
            break; }
        case MENU_RESET:
            kb_shutdown(); sb_shutdown(); vid_shutdown(); talker_shutdown();
            execv(argv[0], argv);
            return 1;
        case MENU_QUIT: menu_close(); quit_at = t; break;
        }

        hov = menu_is_open() ? menu_hover(mouse.x, mouse.y) || 1
            : pc_is_open() ? pc_hover(mouse.x, mouse.y)
            : games_is_open() ? games_hover(mouse.x, mouse.y)
            : (!rack_is_open() && crt_hit(mouse.x, mouse.y)) ? 1
            : rack_is_open() ? rack_hover(mouse.x, mouse.y)
            : deck_is_open() ? deck_hover(mouse.x, mouse.y)
            : room_hover(mouse.x, mouse.y);
        want = hov ? cur_hand : cur_arrow;
        {   /* the window is grasped; anything else you can use gets a little double tap when clicked */
            int over_win = !menu_is_open() && !pc_is_open() && !games_is_open() && !deck_is_open() && !rack_is_open() && room_over_window(mouse.x, mouse.y);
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
        sb_update();
        music_talk_service();
        if (perf_log) {
            audio_ms += now_seconds() - audio_start;
            fprintf(perf_log, "%.3f,%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%lu,%lu,%d\n", t, raw_dt, update_ms*1000, audio_ms*1000, perf_compose*1000, perf_palette*1000, perf_sync*1000, perf_present*1000, perf_rects, perf_pixels, vid_using_lfb());
            if (demo_on == 1 && t >= 105) running = 0;
        }
    }
    if (perf_log) fclose(perf_log);
    for (i = 0; i < 3; i++) sb_update();
    kb_shutdown();
    sb_shutdown();
    vid_shutdown();
    talker_shutdown();
    if (ctmouse_loaded) { char p[300]; exe_file(p, "CTMOUSE.EXE"); spawnl(P_WAIT, p, p, "/U", NULL); }
    printf("\n   * * *  MERRY CHRISTMAS 2026  * * *\n\n"
           "   Greetings from the Dandy Radio Corp living room.\n"
           "   Keep the fire lit and the tapes rolling.\n\n");
    return 0;
}
