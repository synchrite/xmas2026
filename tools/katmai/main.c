/* KATMAI.EXE: plays KATMAI.NES (or any iNES file of cartridge type 4) under DOS.  DJGPP.
 *
 *   KATMAI [FILE.NES] [/Q] [/13] [/Bn] [/Fn] [/Rfile] [/L]
 *     /Q      no sound
 *     /13     the BIOS's 320x200 picture instead of the 256x240 one (every sixth line is left out)
 *     /Rfile  press the buttons written in the file (button@from-to,... as `wings2 run --input` takes)
 *     /Fn     leave after n frames
 *     /Bn     speed test: n frames as fast as they go, every one drawn; the result goes to KATBENCH.TXT
 *     /Sn     ... only one frame in n+1 drawn
 *     /L      write KATMAI.LOG when leaving (frames, pictures, seconds, sound interrupts)
 *
 * Keys: arrows; X or Alt = A; Z or Ctrl = B; Enter = START; Tab or right Shift = SELECT; Esc leaves.
 * Second player: W A S D; G = A; F = B; T = START; R = SELECT.
 * Standard VGA and a Sound Blaster (BLASTER variable; 8 bit mono) are all it uses.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>
#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <crt0.h>
#include <sys/nearptr.h>
#include "nes.h"

int _crt0_startup_flags = _CRT0_FLAG_NEARPTR | _CRT0_FLAG_NONMOVE_SBRK | _CRT0_FLAG_LOCK_MEMORY;

#define CONV(a) ((unsigned char *)((a) + __djgpp_conventional_base))

/* ------------------------------------------------------------------ picture */
static int mode13, video_on;

static void video_init(void)
{
    __dpmi_regs r;
    int i;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x13;
    __dpmi_int(0x10, &r);
    if (!mode13) {
        /* 256 x 240 with one byte a pixel: the BIOS's 320x200 with the 480-line timing of "mode X"
           and 64 character clocks of picture in a line instead of 80 */
        static const unsigned short crtc[] = { 0x5f00, 0x3f01, 0x4002, 0x8203, 0x4a04, 0x9a05, 0x0d06, 0x3e07, 0x4109, 0xea10, 0xac11,
                                               0xdf12, 0x2013, 0x4014, 0xe715, 0x0616, 0xa317 };
        outportw(0x3c4, 0x0100);
        outportb(0x3c2, 0xe3);
        outportw(0x3c4, 0x0300);
        outportb(0x3d4, 0x11);
        outportb(0x3d5, inportb(0x3d5) & 0x7f);
        for (i = 0; i < (int)(sizeof crtc / sizeof crtc[0]); i++) outportw(0x3d4, crtc[i]);
    }
    outportb(0x3c8, 0);
    for (i = 0; i < 64; i++) {
        outportb(0x3c9, nes_rgb[i][0] >> 2);
        outportb(0x3c9, nes_rgb[i][1] >> 2);
        outportb(0x3c9, nes_rgb[i][2] >> 2);
    }
    inportb(0x3da);                   /* the border: black */
    outportb(0x3c0, 0x31);
    outportb(0x3c0, 63);
    memset(CONV(0xa0000), 63, 0x10000);
    video_on = 1;
}

static void video_done(void)
{
    __dpmi_regs r;
    if (!video_on) return;
    memset(&r, 0, sizeof r);
    r.x.ax = 3;
    __dpmi_int(0x10, &r);
    video_on = 0;
}

static void blit(void)
{
    unsigned char *v = CONV(0xa0000);
    int y;
    if (mode13) for (y = 0; y < 200; y++) memcpy(v + y * 320 + 32, NES_ROW(y * 6 / 5), 256);   /* five lines of every six */
    else for (y = 0; y < 240; y++) memcpy(v + y * 256, NES_ROW(y), 256);
}

/* ------------------------------------------------------------------ keys */
static volatile unsigned char keys[128];
static _go32_dpmi_seginfo kb_old, kb_new;
static int kb_on;

static void kb_isr(void)
{
    unsigned char sc = inportb(0x60);
    if (sc != 0xe0 && sc != 0xe1) keys[sc & 0x7f] = !(sc & 0x80);
    outportb(0x20, 0x20);
}

static void kb_init(void)
{
    _go32_dpmi_get_protected_mode_interrupt_vector(9, &kb_old);
    kb_new.pm_offset = (unsigned long)kb_isr;
    kb_new.pm_selector = _go32_my_cs();
    if (_go32_dpmi_allocate_iret_wrapper(&kb_new)) return;
    _go32_dpmi_set_protected_mode_interrupt_vector(9, &kb_new);
    kb_on = 1;
}

static void kb_done(void)
{
    if (!kb_on) return;
    _go32_dpmi_set_protected_mode_interrupt_vector(9, &kb_old);
    _go32_dpmi_free_iret_wrapper(&kb_new);
    kb_on = 0;
}

/* Player 1: arrows, X or Alt (A), Z or Ctrl (B), Enter, Tab or right Shift.  Player 2: W A S D, G (A), F (B), T (START), R (SELECT),
   the keys Wings Editor gives the second player.  The right-hand Alt and Ctrl send the same codes as the left-hand ones, so with
   two at one keyboard player 1 has the arrows and the two keys beside them. */
static unsigned pad_now(void)
{
    unsigned one = (keys[0x2d] || keys[0x38] ? NES_A : 0) | (keys[0x2c] || keys[0x1d] ? NES_B : 0) | (keys[0x0f] || keys[0x36] ? NES_SELECT : 0) |
                   (keys[0x1c] ? NES_START : 0) | (keys[0x48] ? NES_UP : 0) | (keys[0x50] ? NES_DOWN : 0) | (keys[0x4b] ? NES_LEFT : 0) | (keys[0x4d] ? NES_RIGHT : 0);
    unsigned two = (keys[0x22] ? NES_A : 0) | (keys[0x21] ? NES_B : 0) | (keys[0x13] ? NES_SELECT : 0) |
                   (keys[0x14] ? NES_START : 0) | (keys[0x11] ? NES_UP : 0) | (keys[0x1f] ? NES_DOWN : 0) | (keys[0x1e] ? NES_LEFT : 0) | (keys[0x20] ? NES_RIGHT : 0);
    return one | two << 8;
}

/* ------------------------------------------------------------------ sound: a ring of blocks the card plays round and round */
#define BLOCK 256
#define NBLOCKS 32
#define LEAD 4
#define LEAD_MAX 20
static int sb_base = 0x220, sb_irq = 7, sb_dma = 1, sb_ok, sb_ver, sb_rate = 22050;
static volatile unsigned long sb_done_blocks, sb_spurious;
static unsigned long sb_mixed, sb_lead = LEAD, sb_steady, sb_gaps;
static unsigned long dma_phys;
static int dma_sel, sb_vec, sb_isr_on, pic_was[2];
static _go32_dpmi_seginfo sb_old, sb_new;

static void dsp_write(int v)
{
    int guard = 0;
    while ((inportb(sb_base + 0xc) & 0x80) && ++guard < 100000) { }
    outportb(sb_base + 0xc, v);
}

static int dsp_read(void)
{
    int guard = 0;
    while (!(inportb(sb_base + 0xe) & 0x80) && ++guard < 100000) { }
    return inportb(sb_base + 0xa);
}

static int dsp_reset(void)
{
    int i;
    outportb(sb_base + 6, 1);
    for (i = 0; i < 100; i++) inportb(sb_base + 6);
    outportb(sb_base + 6, 0);
    for (i = 0; i < 2000; i++)
        if ((inportb(sb_base + 0xe) & 0x80) && inportb(sb_base + 0xa) == 0xaa) return 1;
    return 0;
}

static void sb_isr(void)
{
    __asm__("cld");                   /* whatever was interrupted may have been copying downwards */
    if (sb_irq == 7) {                /* line 7 is also where an interrupt that never was is reported */
        outportb(0x20, 0x0b);
        if (!(inportb(0x20) & 0x80)) { sb_spurious++; return; }
    }
    inportb(sb_base + 0xe);
    memset(CONV(dma_phys) + (sb_done_blocks % NBLOCKS) * BLOCK, 0x80, BLOCK); /* played: silence, in case the game stalls */
    sb_done_blocks++;
    if (sb_irq >= 8) outportb(0xa0, 0x20);
    outportb(0x20, 0x20);
}

static void sb_init(void)
{
    const char *e = getenv("BLASTER");
    int seg, len = BLOCK * NBLOCKS;
    static const int page[4] = { 0x87, 0x83, 0x81, 0x82 };
    if (!e) return;
    while (*e) {
        while (*e == ' ') e++;
        switch (*e) {
        case 'A': case 'a': sb_base = (int)strtol(e + 1, 0, 16); break;
        case 'I': case 'i': sb_irq = atoi(e + 1); break;
        case 'D': case 'd': sb_dma = atoi(e + 1); break;
        }
        while (*e && *e != ' ') e++;
    }
    if (sb_dma < 0 || sb_dma > 3 || sb_irq < 2 || sb_irq > 15 || !dsp_reset()) return;
    dsp_write(0xe1);
    sb_ver = dsp_read() << 8;
    sb_ver |= dsp_read();
    if (sb_ver < 0x200) return;       /* the first cards cannot play a ring by themselves */
    seg = __dpmi_allocate_dos_memory((len * 2 + 15) / 16, &dma_sel);
    if (seg < 0) return;
    dma_phys = (unsigned long)seg * 16;
    if ((dma_phys >> 16) != ((dma_phys + len - 1) >> 16)) dma_phys = (dma_phys + len) & ~0xffffUL; /* not across a 64K line */
    memset(CONV(dma_phys), 0x80, len);

    sb_vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    _go32_dpmi_get_protected_mode_interrupt_vector(sb_vec, &sb_old);
    sb_new.pm_offset = (unsigned long)sb_isr;
    sb_new.pm_selector = _go32_my_cs();
    if (_go32_dpmi_allocate_iret_wrapper(&sb_new)) return;
    _go32_dpmi_set_protected_mode_interrupt_vector(sb_vec, &sb_new);
    sb_isr_on = 1;
    pic_was[0] = inportb(0x21);
    pic_was[1] = inportb(0xa1);
    if (sb_irq < 8) outportb(0x21, pic_was[0] & ~(1 << sb_irq));
    else { outportb(0xa1, pic_was[1] & ~(1 << (sb_irq - 8))); outportb(0x21, pic_was[0] & ~4); }

    outportb(0x0a, 4 | sb_dma);       /* the ring, played again and again */
    outportb(0x0c, 0);
    outportb(0x0b, 0x58 | sb_dma);
    outportb(sb_dma * 2, dma_phys & 0xff);
    outportb(sb_dma * 2, (dma_phys >> 8) & 0xff);
    outportb(page[sb_dma], (dma_phys >> 16) & 0xff);
    outportb(sb_dma * 2 + 1, (len - 1) & 0xff);
    outportb(sb_dma * 2 + 1, ((len - 1) >> 8) & 0xff);
    outportb(0x0a, sb_dma);
    dsp_write(0xd1);
    if (sb_ver >= 0x400) {
        dsp_write(0x41); dsp_write(sb_rate >> 8); dsp_write(sb_rate & 0xff);
        dsp_write(0xc6); dsp_write(0x00);
        dsp_write((BLOCK - 1) & 0xff); dsp_write((BLOCK - 1) >> 8);
    } else {
        int tc = 256 - 1000000 / sb_rate;
        sb_rate = 1000000 / (256 - tc);
        dsp_write(0x40); dsp_write(tc);
        dsp_write(0x48); dsp_write((BLOCK - 1) & 0xff); dsp_write((BLOCK - 1) >> 8);
        dsp_write(0x1c);
    }
    nes_audio_rate(sb_rate);
    sb_mixed = LEAD;                  /* the first blocks are the silence already there */
    sb_done_blocks = 0;
    sb_ok = 1;
}

static void sb_update(void)
{
    unsigned long done;
    if (!sb_ok) return;
    done = sb_done_blocks;
    if (sb_mixed <= done) {           /* the card caught up: keep further ahead from now on */
        sb_mixed = done + 1;
        sb_gaps++;
        if (sb_lead < LEAD_MAX) sb_lead++;
        sb_steady = 0;
    } else if (++sb_steady > 3000) {
        if (sb_lead > LEAD) sb_lead--;
        sb_steady = 0;
    }
    while (sb_mixed < done + sb_lead && sb_mixed - done < NBLOCKS - 1) {
        nes_audio(CONV(dma_phys) + (sb_mixed % NBLOCKS) * BLOCK, BLOCK);
        sb_mixed++;
    }
}

static void sb_done(void)
{
    if (sb_ok) {
        sb_ok = 0;
        dsp_write(0xda);
        dsp_write(0xd0);
        dsp_write(0xd3);
        dsp_reset();
        outportb(0x0a, 4 | sb_dma);
    }
    if (sb_isr_on) {
        if (sb_irq < 8) outportb(0x21, (inportb(0x21) & ~(1 << sb_irq)) | (pic_was[0] & (1 << sb_irq)));
        else outportb(0xa1, (inportb(0xa1) & ~(1 << (sb_irq - 8))) | (pic_was[1] & (1 << (sb_irq - 8))));
        _go32_dpmi_set_protected_mode_interrupt_vector(sb_vec, &sb_old);
        _go32_dpmi_free_iret_wrapper(&sb_new);
        sb_isr_on = 0;
    }
    if (dma_sel) { __dpmi_free_dos_memory(dma_sel); dma_sel = 0; }
}

/* ------------------------------------------------------------------ a disk that cannot be written: say no, quietly */
static int crit_sel;
static __dpmi_raddr crit_old;

static void crit_init(void)
{
    static const unsigned char code[3] = { 0xb0, 0x03, 0xcf };   /* mov al,3 (fail the call) / iret */
    __dpmi_raddr a;
    int seg = __dpmi_allocate_dos_memory(1, &crit_sel);
    if (seg < 0) { crit_sel = 0; return; }
    memcpy(CONV(seg * 16), code, 3);
    __dpmi_get_real_mode_interrupt_vector(0x24, &crit_old);
    a.segment = (unsigned short)seg;
    a.offset16 = 0;
    __dpmi_set_real_mode_interrupt_vector(0x24, &a);
}

static void crit_done(void)
{
    if (!crit_sel) return;
    __dpmi_set_real_mode_interrupt_vector(0x24, &crit_old);
    __dpmi_free_dos_memory(crit_sel);
    crit_sel = 0;
}

/* ------------------------------------------------------------------ the cartridge's battery */
static char sav_path[300];
static unsigned char sav_last[0x2000], sav_seen[0x200];
static int sav_dead;

static void sav_write(void)
{
    FILE *f;
    if (sav_dead || !memcmp(sav_last, nes_sram, 0x2000)) return;
    f = fopen(sav_path, "wb");
    if (!f || fwrite(nes_sram, 1, 0x2000, f) != 0x2000) sav_dead = 1; /* a write-protected disk: no more tries */
    if (f && fclose(f)) sav_dead = 1;
    if (!sav_dead) memcpy(sav_last, nes_sram, 0x2000);
}

/* A game made with Wings Engine keeps its saved game in the last 512 bytes and works in the rest:
   the file is written when those have changed and then stood still for a second. */
static void sav_watch(void)
{
    const unsigned char *s = nes_sram + 0x1e00;
    if (memcmp(sav_seen, s, 0x200)) { memcpy(sav_seen, s, 0x200); return; }
    if (memcmp(sav_last + 0x1e00, s, 0x200)) sav_write();
}

/* ------------------------------------------------------------------ recorded buttons */
static struct { int button, from, to; } holds[4096];
static int nholds;

static void replay_load(const char *path)
{
    static const char *names[] = { "left", "right", "up", "down", "a", "b", "start", "select" };
    static const int bits[] = { NES_LEFT, NES_RIGHT, NES_UP, NES_DOWN, NES_A, NES_B, NES_START, NES_SELECT };
    FILE *f = fopen(path, "rb");
    static char buf[65536];
    char *tok;
    size_t n;
    if (!f) return;
    n = fread(buf, 1, sizeof buf - 1, f);
    buf[n] = 0;
    fclose(f);
    for (tok = strtok(buf, ", \r\n"); tok && nholds < 4096; tok = strtok(0, ", \r\n")) {
        char *at = strchr(tok, '@'), *dash;
        int second = 0, i;
        if (!at) continue;
        *at = 0;
        if (!strncmp(tok, "2:", 2)) { second = 1; tok += 2; }
        for (i = 0; i < 8; i++) if (!strcmp(tok, names[i])) break;
        if (i == 8) continue;
        dash = strchr(at + 1, '-');
        holds[nholds].button = bits[i] << (second ? 8 : 0);
        holds[nholds].from = atoi(at + 1);
        holds[nholds].to = dash ? atoi(dash + 1) : holds[nholds].from + 1;
        nholds++;
    }
}

static unsigned replay(long f)
{
    unsigned b = 0;
    int i;
    for (i = 0; i < nholds; i++) if (f >= holds[i].from && f < holds[i].to) b |= holds[i].button;
    return b;
}

static unsigned long crc32(unsigned long c, const unsigned char *p, long n)
{
    int k;
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8; k++) c = (c >> 1) ^ (0xedb88320UL & (0 - (c & 1)));
    }
    return ~c;
}

#ifdef NES_PROF
extern unsigned long (*nes_prof_clock)(void);
extern unsigned long nes_prof[4];
static unsigned long prof_clock(void) { return (unsigned long)uclock(); }
#endif

/* ------------------------------------------------------------------ */
static void all_done(void)
{
    sb_done();
    kb_done();
    video_done();
    crit_done();
    outportb(0x43, 0x36);             /* the clock chip as DOS expects it (uclock changes its mode) */
    outportb(0x40, 0);
    outportb(0x40, 0);
}

static void crashed(int sig)
{
    all_done();
    signal(sig, SIG_DFL);
    raise(sig);
}

int main(int argc, char **argv)
{
    static char rom_path[300], dir[300];
    const char *replay_path = 0, *why;
    unsigned char *rom;
    long rom_size, frames = 0, drawn = 0, limit = 0, bench = 0, every = 1;
    int quiet = 0, log = 0, i, skipped = 0, dead = 0, card = 0;
    uclock_t t0, next, period = (uclock_t)(UCLOCKS_PER_SEC / 60.0988 + 0.5);
    FILE *f;
    char *p;

    strncpy(dir, argv[0], sizeof dir - 1);
    for (p = dir + strlen(dir); p > dir && p[-1] != '/' && p[-1] != '\\' && p[-1] != ':'; p--) { }
    *p = 0;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] == '/' || a[0] == '-') {
            switch (a[1] | 0x20) {
            case 'q': quiet = 1; break;
            case '1': mode13 = 1; break;
            case 'l': log = 1; break;
            case 'b': bench = atol(a + 2); break;
            case 'f': limit = atol(a + 2); break;
            case 's': every = atol(a + 2) + 1; break;
            case 'r': replay_path = a + 2; break;
            }
        } else strncpy(rom_path, a, sizeof rom_path - 1);
    }
    if (!rom_path[0]) sprintf(rom_path, "%sKATMAI.NES", dir);
    f = fopen(rom_path, "rb");
    if (!f) { printf("KATMAI: %s is not there.\n", rom_path); return 1; }
    fseek(f, 0, SEEK_END);
    rom_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    rom = malloc(rom_size > 16 ? rom_size : 16);
    if (!rom || fread(rom, 1, rom_size, f) != (size_t)rom_size) { printf("KATMAI: cannot read %s.\n", rom_path); return 1; }
    fclose(f);
    nes_pk_space = malloc(rom_size + 16);
    why = nes_pk_space ? nes_load(rom, rom_size) : "not enough memory";
    if (why) { printf("KATMAI: %s: %s.\n", rom_path, why); return 1; }

    strcpy(sav_path, rom_path);
    p = strrchr(sav_path, '.');
    if (!p || strchr(p, '/') || strchr(p, '\\')) p = sav_path + strlen(sav_path);
    strcpy(p, ".SAV");
    if (!bench && (f = fopen(sav_path, "rb")) != 0) {
        fread(nes_sram, 1, 0x2000, f);
        fclose(f);
    }
    memcpy(sav_last, nes_sram, 0x2000);
    memcpy(sav_seen, nes_sram + 0x1e00, 0x200);
    if (replay_path) replay_load(replay_path);

    crit_init();
    atexit(all_done);
    signal(SIGSEGV, crashed);
    signal(SIGFPE, crashed);
    signal(SIGILL, crashed);
    signal(SIGABRT, crashed);
    video_init();
    kb_init();
    if (!quiet && !bench) sb_init();
    if (bench && !quiet) nes_audio_rate(22050);

#ifdef NES_PROF
    nes_prof_clock = prof_clock;
#endif
    t0 = next = uclock();
    while (!keys[1] && !(limit && frames >= limit) && !(bench && frames >= bench)) {
        unsigned b = nholds ? replay(frames) : pad_now();
        uclock_t now;
        int draw = 1;
        nes_pad[0] = (unsigned char)b;
        nes_pad[1] = (unsigned char)(b >> 8);
        if (!bench) {
            now = uclock();
            if (now - next > period / 4 && skipped < 5) { draw = 0; skipped++; }  /* behind: this frame is not drawn */
            else skipped = 0;
            if (now - next > period * 20) next = now;                             /* far behind: the game itself slows down */
        }
        if (bench && frames % every) draw = 0;
        if (!nes_frame(draw)) { dead = 1; break; }
        frames++;
        if (draw && nes_frame_drawn) { blit(); drawn++; }
        if (bench) {
            static unsigned char sink[400];
            if (!quiet) nes_audio(sink, 367);                                     /* what the card would have asked for */
            continue;
        }
        sb_update();
        if ((frames & 63) == 0) sav_watch();
        next += period;
        while (uclock() < next) sb_update();
    }
    t0 = uclock() - t0;
    card = sb_ok;
    if (!bench) sav_write();
    all_done();
    if (dead) printf("KATMAI: the game stopped at an instruction that does not exist.\n");
    if (bench || log) {
        f = fopen(bench ? "KATBENCH.TXT" : "KATMAI.LOG", "a");
        if (f) {
            double s = (double)t0 / UCLOCKS_PER_SEC;
            fprintf(f, "%s frames %ld drawn %ld seconds %.2f frames/s %.1f drawn/s %.1f sound %s", bench ? "bench" : "play", frames, drawn, s,
                    s > 0 ? frames / s : 0, s > 0 ? drawn / s : 0, bench ? (quiet ? "off" : "made") : card ? "card" : "none");
            if (!bench) fprintf(f, " dsp %d.%02d rate %d blocks %lu gaps %lu lead %lu stray %lu", sb_ver >> 8, sb_ver & 255, sb_rate, sb_done_blocks, sb_gaps, sb_lead, sb_spurious);
#ifdef NES_PROF
            fprintf(f, " picture %.3f s in %lu calls, processor with picture %.3f s in %lu calls", (double)nes_prof[0] / UCLOCKS_PER_SEC, nes_prof[2],
                    (double)nes_prof[1] / UCLOCKS_PER_SEC, nes_prof[3]);
#endif
            {
                unsigned long c = 0;
                int y;
                for (y = 0; y < 240; y++) c = crc32(c, NES_ROW(y), 256);
                fprintf(f, " memory %08lX picture %08lX\n", crc32(crc32(0, nes_ram, 0x800), nes_sram, 0x2000), c);
            }
            fclose(f);
        }
    }
    return dead;
}
