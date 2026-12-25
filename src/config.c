/* Settings: XMAS.CFG next to the EXE, and the first-boot text-mode setup screen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pc.h>
#include <keys.h>
#include <go32.h>
#include <dpmi.h>
#include <sys/movedata.h>
#include "xmas.h"

Config cfg;
static char cfg_path[256] = "XMAS.CFG";

const char *gfx_names[MODE_COUNT] = {"EGA 640x350 16c", "VGA 320x200 256c", "SVGA 800x600 256c"};
static const char *gfx_keys[MODE_COUNT] = {"ega", "vga", "svga"};
const int sb_ports[4] = {0x220, 0x240, 0x260, 0x280};
const int sb_irqs[5] = {2, 3, 5, 7, 10};
const int sb_dmas[3] = {0, 1, 3};
const int sb_hdmas[4] = {0, 5, 6, 7};
static const char *music_keys[MUSIC_COUNT] = {"fm", "synth", "gm", "mt32", "xg"};

static void defaults(void)
{
    const char *e = getenv("BLASTER");
    cfg.gfx = MODE_SVGA; cfg.sound = e ? 1 : 0; cfg.port = 0x220; cfg.irq = 7; cfg.dma = 1; cfg.hdma = 5; cfg.mouse = 0; cfg.lasttune = -1; cfg.colorprn = 0;   /* -1: no tune has played yet, let the clock pick */
    cfg.music = MUSIC_FM;
    memset(cfg.best, 0, sizeof cfg.best);
    while (e && *e) {
        while (*e == ' ') e++;
        switch (*e) {
        case 'A': case 'a': cfg.port = (int)strtol(e + 1, NULL, 16); break;
        case 'I': case 'i': cfg.irq = atoi(e + 1); break;
        case 'D': case 'd': cfg.dma = atoi(e + 1); break;
        case 'H': case 'h': cfg.hdma = atoi(e + 1); break;
        }
        while (*e && *e != ' ') e++;
    }
}

void cfg_set_path(const char *exe_path)
{
    char *s;
    strncpy(cfg_path, exe_path, sizeof cfg_path - 16);
    cfg_path[sizeof cfg_path - 16] = 0;
    s = strrchr(cfg_path, '\\');
    if (!s) s = strrchr(cfg_path, '/');
    if (s) strcpy(s + 1, "XMAS.CFG"); else strcpy(cfg_path, "XMAS.CFG");
}

static int idx_of(const int *list, int n, int v);

int cfg_load(void)
{
    FILE *f = fopen(cfg_path, "r");
    char line[96];
    defaults();
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char key[32]; char val[48];
        {   /* key=value, without dragging in scanf */
            char *eq = strchr(line, '='), *k0 = line, *v0, *e0;
            if (!eq) continue;
            while (*k0 == ' ' || *k0 == '\t') k0++;
            *eq = 0; v0 = eq + 1;
            e0 = v0; while (*e0 && *e0 != ' ' && *e0 != '\r' && *e0 != '\n' && *e0 != '\t') e0++;
            *e0 = 0;
            if (!*k0 || !*v0) continue;
            strncpy(key, k0, sizeof key - 1); key[sizeof key - 1] = 0;
            strncpy(val, v0, sizeof val - 1); val[sizeof val - 1] = 0;
        }
        if (!strcmp(key, "graphics")) {
            int m;
            cfg.gfx = MODE_SVGA;
            for (m = 0; m < MODE_COUNT; m++) if (!stricmp(val, gfx_keys[m])) cfg.gfx = m;
        }
        else if (!strcmp(key, "sound")) cfg.sound = atoi(val);
        else if (!strcmp(key, "port")) cfg.port = (int)strtol(val, NULL, 16);
        else if (!strcmp(key, "irq")) cfg.irq = atoi(val);
        else if (!strcmp(key, "dma")) cfg.dma = atoi(val);
        else if (!strcmp(key, "hdma")) cfg.hdma = atoi(val);
        else if (!strcmp(key, "lasttune")) cfg.lasttune = atoi(val);
        else if (!strcmp(key, "mouse")) cfg.mouse = atoi(val);
        else if (!strcmp(key, "best")) {        /* the opening scene's best scores: five whole numbers, or the line counts for nothing */
            const char *p = val;
            int i, v[5];
            for (i = 0; i < 5; i++) {
                if (*p < '0' || *p > '9') break;
                for (v[i] = 0; *p >= '0' && *p <= '9' && v[i] < 100000; p++) v[i] = v[i] * 10 + *p - '0';
                if (v[i] > 99999 || *p != (i < 4 ? ',' : 0)) break;
                if (i < 4) p++;
            }
            if (i == 5) memcpy(cfg.best, v, sizeof v);
        }
        else if (!strcmp(key, "printer")) cfg.colorprn = atoi(val);
        else if (!strcmp(key, "mpu")) cfg.mpu = (int)strtol(val, NULL, 16);
        else if (!strcmp(key, "music")) {
            int m;
            cfg.music = MUSIC_FM;
            for (m = 0; m < MUSIC_COUNT; m++) if (!stricmp(val, music_keys[m])) cfg.music = m;
        }
    }
    fclose(f);
    if (cfg.gfx < 0 || cfg.gfx >= MODE_COUNT) cfg.gfx = MODE_SVGA;
    cfg.port = sb_ports[idx_of(sb_ports, 4, cfg.port)];     /* a hand-edited value outside the lists falls back to the first */
    cfg.irq = sb_irqs[idx_of(sb_irqs, 5, cfg.irq)];
    cfg.dma = sb_dmas[idx_of(sb_dmas, 3, cfg.dma)];
    cfg.hdma = sb_hdmas[idx_of(sb_hdmas, 4, cfg.hdma)];
    return 1;
}

int cfg_save(void)
{
    FILE *f = fopen(cfg_path, "w");
    if (!f) return 0;
    fprintf(f, "; XMAS 2026 settings - edit here or run XMAS /SETUP\n");
    fprintf(f, "graphics=%s\n; svga, vga or ega\n", gfx_keys[cfg.gfx]);
    fprintf(f, "sound=%d\nport=%X\nirq=%d\ndma=%d\nhdma=%d\n", cfg.sound, cfg.port, cfg.irq, cfg.dma, cfg.hdma);
    fprintf(f, "mouse=%d\n; 0 mouse driver, 1 arrow-key cursor\n", cfg.mouse);
    fprintf(f, "printer=%d\n; 0 black ribbon, 1 colour ribbon (ESC/P: an Epson JX, LQ and the like)\n", cfg.colorprn);
    /* Which title tune played last, so the next start takes the other one.  The title screen
       is drawn once per launch, so nothing in memory can alternate across starts. */
    fprintf(f, "lasttune=%d\n", cfg.lasttune);
    fprintf(f, "music=%s\nmpu=%X\n; MIDI tunes on: fm (AdLib / Sound Blaster), synth (built in), or on the MPU-401\n"
               "; port mpu: gm (SC-55, General MIDI), mt32, xg (Yamaha XG)\n", music_keys[cfg.music], cfg.mpu ? cfg.mpu : 0x330);
    /* the whole file has to stay inside one 512-byte cluster: that is all the floppy keeps free for it */
    if (cfg.best[0] | cfg.best[1] | cfg.best[2] | cfg.best[3] | cfg.best[4])
        fprintf(f, "best=%d,%d,%d,%d,%d\n", cfg.best[0], cfg.best[1], cfg.best[2], cfg.best[3], cfg.best[4]);
    return fclose(f) == 0;
}

static int idx_of(const int *list, int n, int v) { int i; for (i = 0; i < n; i++) if (list[i] == v) return i; return 0; }

void cfg_cycle(int item, int dir)
{
    int i;
    switch (item) {
    case CFG_GFX: cfg.gfx = (cfg.gfx + dir + MODE_COUNT) % MODE_COUNT; break;
    case CFG_SOUND: cfg.sound = !cfg.sound; break;
    case CFG_PORT: i = idx_of(sb_ports, 4, cfg.port); cfg.port = sb_ports[(i + dir + 4) % 4]; break;
    case CFG_IRQ: i = idx_of(sb_irqs, 5, cfg.irq); cfg.irq = sb_irqs[(i + dir + 5) % 5]; break;
    case CFG_DMA: i = idx_of(sb_dmas, 3, cfg.dma); cfg.dma = sb_dmas[(i + dir + 3) % 3]; break;
    case CFG_HDMA: i = idx_of(sb_hdmas, 4, cfg.hdma); cfg.hdma = sb_hdmas[(i + dir + 4) % 4]; break;
    case CFG_MOUSE: cfg.mouse = !cfg.mouse; break;
    case CFG_PRINTER: cfg.colorprn = !cfg.colorprn; break;
    case CFG_MUSIC: cfg.music = (cfg.music + dir + MUSIC_COUNT) % MUSIC_COUNT; break;
    }
}

const char *cfg_value(int item)
{
    static char b[40];
    switch (item) {
    case CFG_GFX: return gfx_names[cfg.gfx];
    case CFG_SOUND: return cfg.sound ? "Sound Blaster" : "Off";
    case CFG_PORT: sprintf(b, "%Xh", cfg.port); return b;
    case CFG_IRQ: sprintf(b, "%d", cfg.irq); return b;
    case CFG_DMA: sprintf(b, "%d", cfg.dma); return b;
    case CFG_HDMA: if (!cfg.hdma) return "none (8-bit)"; sprintf(b, "%d", cfg.hdma); return b;
    case CFG_MOUSE: return cfg.mouse ? "Arrow-key cursor" : "Mouse driver";
    case CFG_PRINTER: return cfg.colorprn ? "Colour ribbon" : "Black ribbon";
    case CFG_MUSIC: {
        static const char *n[MUSIC_COUNT] = {"FM chip (AdLib/SB)", "Built-in synth", "SC-55 / General MIDI", "Roland MT-32", "Yamaha XG"};
        return n[cfg.music];
    }
    }
    return "";
}

const char *cfg_label(int item)
{
    static const char *l[] = {"Graphics mode", "Sound", "SB port", "SB IRQ", "SB DMA (8-bit)", "SB high DMA", "Tape music", "Mouse", "Printer"};
    return item >= 0 && item < CFG_ITEMS ? l[item] : "";
}

/* ---------------------------------------------------- text-mode setup ---- */
static unsigned short scr[80 * 25];

static void tput(int x, int y, const char *s, int attr)
{
    for (; *s && x < 80; s++, x++) scr[y * 80 + x] = (unsigned short)((unsigned char)*s | (attr << 8));
}
static void tfill(int x, int y, int w, int h, int ch, int attr)
{
    int i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) scr[j * 80 + i] = (unsigned short)(ch | (attr << 8));
}

int cfg_setup_screen(void)
{
    __dpmi_regs r;
    int sel = 0, n = CFG_ITEMS + 2, i;
    memset(&r, 0, sizeof r); r.x.ax = 0x0003; __dpmi_int(0x10, &r);
    memset(&r, 0, sizeof r); r.h.ah = 0x01; r.x.cx = 0x2000; __dpmi_int(0x10, &r);
    for (;;) {
        char line[80];
        tfill(0, 0, 80, 25, 176, 0x19);
        tfill(0, 0, 80, 1, ' ', 0x70);
        tput(2, 0, "XMAS 2026 SETUP", 0x70);
        tput(54, 0, "Dandy Radio Corp  1977", 0x70);
        tfill(13, 2, 54, n + 7, ' ', 0x1F);
        tput(15, 3, "Choose your hardware.  Settings are saved to XMAS.CFG", 0x1E);
        for (i = 0; i < n; i++) {
            int y = 5 + i + (i >= CFG_ITEMS ? 1 + (i - CFG_ITEMS) : 0), a = i == sel ? 0x4F : 0x1F;    /* nine settings, a gap, two actions */
            if (i < CFG_ITEMS) {
                sprintf(line, " %-16s  < %-20s > ", cfg_label(i), cfg_value(i));
            } else sprintf(line, i == CFG_ITEMS ? " %-44s " : " %-44s ", i == CFG_ITEMS ? "Save and start the demo" : "Quit to DOS");
            tput(16, y, line, a);
        }
        tfill(0, 24, 80, 1, ' ', 0x70);
        tput(2, 24, "Up/Down select   Left/Right change   Enter accept   Esc quit", 0x70);
        dosmemput(scr, sizeof scr, 0xB8000);
        {
            int k = getkey();
            if (k == K_Up) sel = (sel + n - 1) % n;
            else if (k == K_Down) sel = (sel + 1) % n;
            else if ((k == K_Left || k == K_Right) && sel < CFG_ITEMS) cfg_cycle(sel, k == K_Left ? -1 : 1);
            else if (k == K_Escape) { sel = n - 1; goto leave; }
            else if (k == K_Return) {
                if (sel < CFG_ITEMS) cfg_cycle(sel, 1);
                else {
leave:
                    memset(&r, 0, sizeof r); r.x.ax = 0x0003; __dpmi_int(0x10, &r);      /* clear the screen, cursor back */
                    if (sel == CFG_ITEMS) {
                        if (!cfg_save())        /* a write-protected or full floppy: say so, or
                                                   the setup screen comes back every launch and
                                                   nobody knows why */
                            printf("Could not write %s.\n"
                                   "The disk may be write-protected or full; these settings last"
                                   " until you quit.\n\n"
                                   "Press any key to go on.\n", cfg_path), getkey();
                        return 1;
                    }
                    return 0;
                }
            }
        }
    }
}
