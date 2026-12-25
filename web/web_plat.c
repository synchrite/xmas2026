/* XMAS 2026 for the web: the platform layer.
 *
 * This file takes the place of src/platform.c (VESA, DAC, mouse, keyboard, timer, ROM font),
 * src/sb.c (the Sound Blaster) and the port I/O the FM tune player does (src/fm.c through
 * tools/xm/dos/midiplay.c).  Everything else in src/ is compiled as it is.
 *
 * The program runs in a Web Worker, as one long call to main(), exactly as it runs under DOS:
 * its loops spin, it polls the keyboard and mouse, it mixes sound into a ring when it gets round
 * to it.  The worker's memory is a SharedArrayBuffer, so the page reads the screen and palette
 * straight out of it, writes the keyboard and mouse straight into it, and the audio worklet
 * plays the sound ring out of it.  Nothing is copied through messages.
 *
 * The FM chip is Nuked OPL3 (web/third_party), fed the same register writes midiplay.c sends a
 * real card, each stamped with the moment it was made so the notes keep their timing in the
 * mixed stream.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/xmas.h"
#include "third_party/nuked-opl3/opl3.h"

#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))
IMPORT("js_now") double js_now(void);                    /* performance.now(), ms */
IMPORT("js_sleep") void js_sleep(double ms);              /* Atomics.wait: the worker gives the CPU back */
IMPORT("js_event") void js_event(int kind, int a, int b); /* 1 goodbye, 2 restart, 3 status text at a */
IMPORT("js_date") int js_date(void);                       /* the local date, month * 100 + day */
int web_date(void) { return js_date(); }

unsigned char *back;
Mouse mouse;
unsigned char rom_font[256 * 16];
unsigned char rom_font8[256 * 8];
volatile unsigned char key_state[128];
volatile unsigned char key_hit[128];    /* the page sets it with key_state on every key-down: a tap between two frames still counts */

/* ---------------------------------------------------------------- shared with the page ---- */
#define RING_FRAMES 16384               /* the sound ring, stereo 16-bit: 0.74 s at 22050 Hz */
typedef struct {
    /* screen: what the "card" shows.  w x h indices, through pal (8-bit RGB, already cut to the
       DAC's 6 bits).  serial goes up whenever either changes. */
    unsigned char *screen;
    volatile int w, h, serial, mode;    /* mode: 0 800x600, 1 400x300 doubled, 2 VGA 320x200, 3 EGA 640x350 */
    unsigned char *pal;
    /* input, written by the page */
    volatile int mx, my, buttons, presses[2], releases[2];
    volatile int kq_head, kq_tail;      /* the page adds at head, we take at tail */
    int *kq;                            /* 64 getkey() codes */
    volatile unsigned char *keys;       /* key_state, by scan code */
    /* sound */
    short *ring;
    volatile unsigned int ring_w, ring_r;     /* frames written (us) / played (the worklet) */
    int ring_frames, rate;
    volatile int wake;                  /* the page bumps it to cut a sleep short */
    volatile int quit;                  /* the page asks the program to end (not used yet) */
    volatile int ui;                    /* what is on screen, so the page can show the right touch controls:
                                           0x100 the intro (| 2 rescue, 4 race, 8 Katmai, 16 aiming, 32 boat chooser,
                                           64 sleigh down, 128 screen saver); 0x200 the room (| 1 menu, 2 Dandy PC,
                                           4 game console, 8 stereo, 16 tapes, 32 manual) */
    volatile int fm_writes;             /* register writes the FM chip has had (a diagnostic) */
    volatile int busy;                  /* per mille of the last second spent working rather than waiting */
    volatile unsigned char *hits;       /* key_hit, by scan code */
    volatile int beat;                  /* the program's heartbeat: bumped by every pass that paces, polls or mixes, picture or no picture */
} WebShared;

static unsigned char screen_buf[SCR_W * SCR_H];
static unsigned char screen_pal[768];
static int kq_buf[64];
static short ring_buf[RING_FRAMES * 2];
static WebShared shared;

WebShared *web_shared(void)
{
    shared.screen = screen_buf; shared.pal = screen_pal; shared.kq = kq_buf;
    shared.keys = key_state; shared.hits = key_hit; shared.ring = ring_buf; shared.ring_frames = RING_FRAMES;
    if (!shared.w) { shared.w = SCR_W; shared.h = SCR_H; }
    return &shared;
}

/* ---------------------------------------------------------------- time ---- */
static double clock_base = 0;
void now_reset(void) { clock_base = js_now(); }
double now_seconds(void) { return (js_now() - clock_base) / 1000.0; }
unsigned long web_bios_ticks(void) { return (unsigned long)(js_now() / 1000.0 * 18.2065); }
void web_restart(void) { js_event(2, 0, 0); exit(0); }

/* A DOS program runs flat out; here that would burn a phone's battery for frames nobody sees.
   The two places the program meets the screen once a frame pace it to the display's 60 Hz. */
static double next_frame = 0, slept = 0, busy_t0 = 0;
static void pace(void)
{
    shared.beat++;
    double t = js_now(), t1;
    if (t - busy_t0 >= 1000) { shared.busy = (int)(1000 - slept * 1000 / (t - busy_t0)); slept = 0; busy_t0 = t; }
    if (next_frame - t > 40) next_frame = t;          /* the clock jumped (tab hidden) */
    if (t < next_frame) js_sleep(next_frame - t);
    t1 = js_now(); slept += t1 - t; t = t1;
    next_frame = (t - next_frame < 50 ? next_frame : t) + 1000.0 / 60;
}

/* ---------------------------------------------------------------- video ---- */
static int cur_mode = MODE_SVGA;
static unsigned char cur_pal[768];
static int half_on = 0;
static double last_vsync = -1e9;

static unsigned char map16[256][2], mix16[256];
static const unsigned char ega_rgb[16][3] = {{0,0,0},{0,0,170},{0,170,0},{0,170,170},{170,0,0},{170,0,170},{170,85,0},{170,170,170},
    {85,85,85},{85,85,255},{85,255,85},{85,255,255},{255,85,85},{255,85,255},{255,255,85},{255,255,255}};
static const unsigned char bayer4[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
static int map_dirty = 1;
static void build_maps(void)
{
    int i, k;
    for (i = 0; i < 256; i++) {
        int r = cur_pal[i * 3], g = cur_pal[i * 3 + 1], b = cur_pal[i * 3 + 2];
        int best = 0, second = 0, bd = 1 << 30, sd = 1 << 30;
        for (k = 0; k < 16; k++) {
            int dr = r - ega_rgb[k][0], dg = g - ega_rgb[k][1], db = b - ega_rgb[k][2];
            int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
            if (d < bd) { sd = bd; second = best; bd = d; best = k; }
            else if (d < sd) { sd = d; second = k; }
        }
        map16[i][0] = (unsigned char)best; map16[i][1] = (unsigned char)second;
        mix16[i] = (unsigned char)(bd + sd ? 16 * bd / (bd + sd) : 0);
    }
    map_dirty = 0;
}
static int dith16(int c, int x, int y) { return bayer4[y & 3][x & 3] < mix16[c] ? map16[c][1] : map16[c][0]; }

static void set_mode_shared(void)
{
    web_shared();
    if (half_on) { shared.w = 400; shared.h = 300; shared.mode = 1; }
    else if (cur_mode == MODE_VGA) { shared.w = 320; shared.h = 200; shared.mode = 2; }
    else if (cur_mode == MODE_EGA) { shared.w = 640; shared.h = 350; shared.mode = 3; }
    else { shared.w = SCR_W; shared.h = SCR_H; shared.mode = 0; }
    shared.serial++;
}
static void push_pal(void)
{
    int i;
    if (cur_mode == MODE_EGA && !half_on) {
        for (i = 0; i < 16; i++) memcpy(screen_pal + i * 3, ega_rgb[i], 3);
    } else {
        for (i = 0; i < 768; i++) { int v = cur_pal[i] >> 2; screen_pal[i] = (unsigned char)(v << 2 | v >> 4); }
    }
    shared.serial++;
}

int plat_nearptr(void) { return 1; }
int vid_init(int mode)
{
    if (!back) { back = calloc(SCR_W * SCR_H, 1); if (!back) fatal("out of memory (back buffer)"); }
    cur_mode = mode < 0 || mode >= MODE_COUNT ? MODE_SVGA : mode;
    map_dirty = 1;
    memset(screen_buf, 0, sizeof screen_buf);
    set_mode_shared();
    push_pal();
    return 1;
}
int vid_mode(void) { return cur_mode; }
int vid_using_lfb(void) { return 1; }
unsigned char *vid_direct(int *p) { (void)p; return NULL; }
unsigned char *vid_half(int *p)
{
    if (cur_mode != MODE_SVGA) return NULL;
    half_on = 1; *p = 400;
    memset(screen_buf, 0, 400 * 300);
    set_mode_shared(); push_pal();
    return screen_buf;
}
void vid_half_end(void)
{
    if (!half_on) return;
    half_on = 0;
    memset(screen_buf, 0, sizeof screen_buf);
    set_mode_shared(); push_pal();
}
static int zoom = 0;
void vid_zoom(int on) { zoom = on; }
void vid_leave(void) {}
void vid_shutdown(void) {}

static void present_converted(const Rect *rc)
{
    int W = shared.w, H = shared.h, x0, y0, x1, y1, x, y, sx = 0, sy = 0, sw = SCR_W, sh = SCR_H;
    if (map_dirty) build_maps();
    if (zoom && cur_mode == MODE_VGA) { sx = 184; sy = 150; sw = 320; sh = 300; }
    x0 = (rc->x - sx) * W / sw; y0 = (rc->y - sy) * H / sh;
    x1 = ((rc->x + rc->w - sx) * W + sw - 1) / sw; y1 = ((rc->y + rc->h - sy) * H + sh - 1) / sh;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    if (cur_mode == MODE_VGA) {
        for (y = y0; y < y1; y++) {
            const unsigned char *src = back + (sy + y * sh / H) * SCR_W + sx;
            if (sw == 320 && (y & 1)) {
                for (x = x0; x < x1; x++) screen_buf[y * 320 + x] = src[x] != PAL_BLACK && src[x] != PAL_DGRAY ? src[x] : src[x + SCR_W];
                continue;
            }
            for (x = x0; x < x1; x++) screen_buf[y * 320 + x] = src[x * sw / W];
        }
    } else {
        for (y = y0; y < y1; y++) {
            const unsigned char *src = back + (y * SCR_H / H) * SCR_W;
            for (x = x0; x < x1; x++) screen_buf[y * 640 + x] = (unsigned char)dith16(src[x * SCR_W / W], x, y);
        }
    }
}

void vid_present(const Rect *rc)
{
    int x = rc->x, y = rc->y, w = rc->w, h = rc->h, row;
    if (half_on) return;
    if (cur_mode != MODE_SVGA) { present_converted(rc); shared.serial++; return; }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    if (x == 0 && w == SCR_W) memcpy(screen_buf + y * SCR_W, back + y * SCR_W, (size_t)w * h);
    else for (row = 0; row < h; row++) memcpy(screen_buf + (y + row) * SCR_W + x, back + (y + row) * SCR_W + x, w);
    shared.serial++;
}

void vid_setpal(const unsigned char *rgb8)
{
    /* the title has no vsync of its own: it sets its palette once a frame, so pace there */
    if (js_now() - last_vsync > 200) pace();
    memcpy(cur_pal, rgb8, 768);
    if (cur_mode == MODE_EGA) {
        static double last_map = 0;
        double t = now_seconds();
        if (t - last_map > 0.6) { last_map = t; build_maps(); dirty_all(); }
    }
    push_pal();
}

void web_set_ui(int v) { shared.ui = v; }
void vid_vsync(void)
{
    last_vsync = js_now();
    shared.ui = 0x200 | (menu_is_open() ? 1 : 0) | (pc_is_open() ? 2 : 0) | (games_is_open() ? 4 : 0)
              | (deck_is_open() ? 8 : 0) | (rack_is_open() ? 16 : 0) | (manual_is_open() ? 32 : 0);
    pace();
}

int vid_screenshot(const char *path)
{
    FILE *f = fopen(path, "wb");
    unsigned char hdr[54];
    int y, i, size = SCR_W * SCR_H, off = 54 + 1024;
    if (!f) return 0;
    memset(hdr, 0, sizeof hdr);
    hdr[0] = 'B'; hdr[1] = 'M';
    *(int *)(hdr + 2) = off + size; *(int *)(hdr + 10) = off; *(int *)(hdr + 14) = 40;
    *(int *)(hdr + 18) = SCR_W; *(int *)(hdr + 22) = SCR_H; *(short *)(hdr + 26) = 1; *(short *)(hdr + 28) = 8;
    *(int *)(hdr + 34) = size; *(int *)(hdr + 46) = 256;
    fwrite(hdr, 1, 54, f);
    for (i = 0; i < 256; i++) { unsigned char q[4] = {cur_pal[i * 3 + 2], cur_pal[i * 3 + 1], cur_pal[i * 3], 0}; fwrite(q, 1, 4, f); }
    for (y = SCR_H - 1; y >= 0; y--) fwrite(back + y * SCR_W, 1, SCR_W, f);
    fclose(f);
    return 1;
}

/* the VGA BIOS fonts, taken from DOSBox-X's BIOS by web/tools/fontdump.c */
void gfx_load_font(void)
{
    FILE *f = fopen("FONTS.BIN", "rb");
    if (!f) return;
    if (fread(rom_font, 1, sizeof rom_font, f) != sizeof rom_font) memset(rom_font, 0, sizeof rom_font);
    if (fread(rom_font8, 1, sizeof rom_font8, f) != sizeof rom_font8) memset(rom_font8, 0, sizeof rom_font8);
    fclose(f);
}

/* ---------------------------------------------------------------- keyboard ---- */
void kb_init(void) {}
void kb_shutdown(void) {}
static int pending_scan = -1;
int kbhit(void) { shared.beat++; return pending_scan >= 0 || shared.kq_head != shared.kq_tail; }
int getkey(void)
{
    int k;
    while (shared.kq_head == shared.kq_tail) { js_sleep(10); sb_update(); }
    k = kq_buf[shared.kq_tail & 63];
    shared.kq_tail++;
    return k;
}
int getxkey(void) { return getkey(); }
int getch(void)
{
    int k;
    if (pending_scan >= 0) { k = pending_scan; pending_scan = -1; return k; }
    k = getkey();
    if (k >= 0x100) { pending_scan = k & 0xFF; return 0; }
    return k;
}

/* ---------------------------------------------------------------- mouse ---- */
static int seen_press[2], seen_release[2];
int mouse_init(void) { mouse.x = SCR_W / 2; mouse.y = SCR_H / 2; return 1; }
int mouse_present(void) { return 1; }
void mouse_ranges(void) {}
void mouse_poll(void)
{
    shared.beat++;
    int old = mouse.buttons, b;
    mouse.x = shared.mx; mouse.y = shared.my; mouse.buttons = shared.buttons & 3;
    if (mouse.x < 0) mouse.x = 0;
    if (mouse.x >= SCR_W) mouse.x = SCR_W - 1;
    if (mouse.y < 0) mouse.y = 0;
    if (mouse.y >= SCR_H) mouse.y = SCR_H - 1;
    mouse.pressed = mouse.buttons & ~old;
    mouse.released = old & ~mouse.buttons;
    for (b = 0; b < 2; b++) {      /* a tap shorter than a frame is still a press and a release */
        int p = shared.presses[b], r = shared.releases[b];
        if (p != seen_press[b]) { mouse.pressed |= 1 << b; seen_press[b] = p; }
        if (r != seen_release[b]) { mouse.released |= 1 << b; seen_release[b] = r; }
    }
}

/* ---------------------------------------------------------------- FM chip ---- */
static opl3_chip opl;
static int opl_ready = 0, opl_addr = 0, opl_t1 = 0;
static float fm_gl = 1, fm_gr = 1;
#define FMQ 4096
static struct { unsigned at; unsigned short reg; unsigned char val; } fmq[FMQ];
static int fmq_head = 0, fmq_tail = 0;
static unsigned opl_pos = 0;           /* the next sample the chip renders, in ring frames */
static unsigned long mixed = 0;        /* blocks mixed (sb.c's count) */
static unsigned long sb_lead;

#define RATE 22050
#define FRAMES 512

static void opl_write(int reg, int val)
{
    /* the note sounds a fixed time after it was played: as long as the sound now being
       mixed takes to come out, so it lands with the picture as it did on the card */
    unsigned lead = (unsigned)(sb_lead * FRAMES) + 256;
    unsigned at = shared.ring_r + lead;
    if (!opl_ready) { OPL3_Reset(&opl, RATE); opl_ready = 1; opl_pos = shared.ring_r; }
    if ((fmq_head + 1) % FMQ == fmq_tail) {             /* full: play the oldest now */
        OPL3_WriteReg(&opl, fmq[fmq_tail].reg, fmq[fmq_tail].val);
        fmq_tail = (fmq_tail + 1) % FMQ;
    }
    if (fmq_head != fmq_tail) {
        unsigned prev = fmq[(fmq_head + FMQ - 1) % FMQ].at;
        if ((int)(at - prev) < 0) at = prev;
    }
    shared.fm_writes++;
    fmq[fmq_head].at = at; fmq[fmq_head].reg = (unsigned short)reg; fmq[fmq_head].val = (unsigned char)val;
    fmq_head = (fmq_head + 1) % FMQ;
}

/* the chip's part of one block of the ring, starting at ring frame start */
static void opl_render(short *out, int frames, unsigned start)
{
    int i;
    if (!opl_ready) return;
    if ((int)(start - opl_pos) > 0) opl_pos = start;
    for (i = 0; i < frames; i++) {
        int16_t s[2];
        unsigned k = start + i;
        int l, r;
        while (fmq_head != fmq_tail && (int)(fmq[fmq_tail].at - k) <= 0) {
            OPL3_WriteReg(&opl, fmq[fmq_tail].reg, fmq[fmq_tail].val);
            fmq_tail = (fmq_tail + 1) % FMQ;
        }
        OPL3_GenerateResampled(&opl, s);
        l = out[i * 2] + (int)(s[0] * fm_gl);
        r = out[i * 2 + 1] + (int)(s[1] * fm_gr);
        out[i * 2] = (short)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        out[i * 2 + 1] = (short)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
    opl_pos = start + frames;
}

void outportb(unsigned short port, unsigned char v)
{
    switch (port) {
    case 0x388: opl_addr = v; break;
    case 0x38A: opl_addr = 0x100 | v; break;
    case 0x389: case 0x38B:
        if ((opl_addr & 0xFF) == 0x04 && !(opl_addr & 0x100)) {    /* timer control: only for detection */
            if (v & 0x80) opl_t1 = 0; else if (v & 1) opl_t1 = 1;
        }
        opl_write(opl_addr, v);
        break;
    default: break;
    }
}
unsigned char inportb(unsigned short port)
{
    if (port == 0x388) return opl_t1 ? 0xC0 : 0x00;     /* an OPL3: timer 1 flag when it was started */
    if (port == 0x3DA) return (unsigned char)(((int)(js_now() * 60 / 1000) & 1) ? 8 : 0);
    return 0xFF;
}
unsigned short inportw(unsigned short port) { (void)port; return 0xFFFF; }
void outportw(unsigned short port, unsigned short v) { (void)port; (void)v; }

/* ---------------------------------------------------------------- the sound card ---- */
#define LEAD 5
#define LEAD_MAX 14
#define NBLOCKS (RING_FRAMES / FRAMES)
#define STEADY 900
static int ok = 0;
static short mixbuf[FRAMES * 2];
static unsigned long want_lead = LEAD, steady = 0;

int sb_present(void) { return ok; }
void sb_fm_volume(float l, float r)
{
    /* as the SB16 mixer's FM level does it: 2 dB steps, 31 = full */
    int a = l < 0.003f ? 0 : (int)(31.5f + 10 * log10f(l)), b = r < 0.003f ? 0 : (int)(31.5f + 10 * log10f(r));
    a = a < 0 ? 0 : a > 31 ? 31 : a;
    b = b < 0 ? 0 : b > 31 ? 31 : b;
    fm_gl = a ? powf(10.0f, (a - 31) * 2 / 20.0f) : 0;
    fm_gr = b ? powf(10.0f, (b - 31) * 2 / 20.0f) : 0;
}
int sb_irq_rate_x10(void) { return -1; }
const char *sb_describe(void) { return ok ? "Web Audio 16b/st 22050" : "not found"; }

static void fill_block(void)
{
    unsigned start = (unsigned)(mixed * FRAMES);
    unsigned played = shared.ring_r;
    note_block(now_seconds() + ((int)(start - played) > 0 ? (start - played - FRAMES / 2.0) / RATE : 0), RATE);
    audio_mix(mixbuf, FRAMES);
    opl_render(mixbuf, FRAMES, start);
    memcpy(ring_buf + (start % RING_FRAMES) * 2, mixbuf, sizeof mixbuf);
    mixed++;
    shared.ring_w = (unsigned)(mixed * FRAMES);
}

int sb_init(void)
{
    audio_init(RATE);
    web_shared();
    shared.rate = RATE;
    if (!cfg.sound) return 0;
    ok = 1;
    sb_lead = want_lead = LEAD;
    mixed = (shared.ring_r + FRAMES - 1) / FRAMES;
    shared.ring_w = (unsigned)(mixed * FRAMES);
    fm_init();
    return 1;
}

void sb_update(void)
{
    unsigned long done;
    shared.beat++;
    audio_prepare(600);                          /* a slice of the sound effects, as on DOS */
    if (!ok) return;
    done = shared.ring_r / FRAMES;               /* blocks the worklet has played */
    if (mixed <= done) {                         /* it caught up with us: a gap */
        mixed = done + 1;
        shared.ring_w = (unsigned)(mixed * FRAMES);
        if (want_lead < LEAD_MAX) want_lead++;
        steady = 0;
    } else if (++steady > STEADY) {
        if (want_lead > LEAD) want_lead--;
        steady = 0;
    }
    if (sb_lead < want_lead) sb_lead = want_lead;
    while (mixed < done + sb_lead && mixed - done < (unsigned long)NBLOCKS - 2) fill_block();
    sb_lead = want_lead;
}

void sb_prefill(void)
{
    if (!ok) return;
    sb_lead = NBLOCKS / 2;
    sb_update();
}

void sb_shutdown(void) { fm_shutdown(); ok = 0; }

/* ---------------------------------------------------------------- the goodbye page ---- */
void end_screen(void) { js_event(1, 0, 0); }
