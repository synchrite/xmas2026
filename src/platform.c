/* DOS platform layer: VESA 800x600x256, DAC, mouse, timer, ROM font. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <sys/nearptr.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include <time.h>
#include "xmas.h"

unsigned char *back;
Mouse mouse;
unsigned char rom_font[256 * 16];
unsigned char rom_font8[256 * 8];
volatile unsigned char key_state[128];
volatile unsigned char key_hit[128];

static int vmode_set = 0;
static unsigned char *lfb = NULL;
static int pitch = SCR_W;
static int use_lfb = 0;
static unsigned win_gran = 64, win_size = 64, win_seg = 0xA000, cur_bank = 0xFFFF;
static unsigned long lfb_linear = 0;
static int nearptr_on = 0;

#pragma pack(push, 1)
typedef struct {
    char sig[4]; unsigned short ver; unsigned long oem; unsigned long caps;
    unsigned long modes; unsigned short mem; char pad[492];
} VbeInfo;
typedef struct {
    unsigned short attr; unsigned char wina, winb; unsigned short gran, winsize, sega, segb;
    unsigned long winfunc; unsigned short pitch, xres, yres; unsigned char cw, ch, planes, bpp, banks,
    model, banksize, pages, res1; unsigned char rmask, rpos, gmask, gpos, bmask, bpos, xmask, xpos, dcm;
    unsigned long phys; unsigned long res2; unsigned short res3; char pad[206];
} ModeInfo;
#pragma pack(pop)

static int vbe_call(__dpmi_regs *r)
{
    __dpmi_int(0x10, r);
    return (r->x.ax & 0xFFFF) == 0x004F;
}

static int cur_mode = MODE_SVGA;
static unsigned char cur_pal[768];
static unsigned char dac_cache[768];
static int dac_valid;

static int svga_init(void)
{
    __dpmi_regs r;
    VbeInfo vi;
    ModeInfo mi;
    __dpmi_meminfo mem;

    memset(&vi, 0, sizeof vi);
    memcpy(vi.sig, "VBE2", 4);
    dosmemput(&vi, sizeof vi, __tb);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F00; r.x.es = __tb >> 4; r.x.di = __tb & 15;
    if (!vbe_call(&r)) return 0;
    dosmemget(__tb, sizeof vi, &vi);

    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F01; r.x.cx = 0x103; r.x.es = __tb >> 4; r.x.di = __tb & 15;
    if (!vbe_call(&r)) return 0;
    dosmemget(__tb, sizeof mi, &mi);
    if (!(mi.attr & 1)) return 0;

    pitch = mi.pitch ? mi.pitch : SCR_W;
    win_gran = mi.gran ? mi.gran : 64;
    win_size = mi.winsize ? mi.winsize : 64;
    if (win_size > 64) win_size = 64;
    win_seg = mi.sega ? mi.sega : 0xA000;

    use_lfb = 0;
    if (vi.ver >= 0x200 && (mi.attr & 0x80) && mi.phys) {
        mem.address = mi.phys;
        mem.size = (unsigned long)pitch * SCR_H + 4096;
        if (__dpmi_physical_address_mapping(&mem) == 0) {
            lfb_linear = mem.address;
            lfb = (unsigned char *)(lfb_linear + __djgpp_conventional_base);
            use_lfb = 1;
        }
    }
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F02; r.x.bx = 0x103 | (use_lfb ? 0x4000 : 0);
    if (!vbe_call(&r)) {
        if (!use_lfb) return 0;
        use_lfb = 0;
        memset(&r, 0, sizeof r);
        r.x.ax = 0x4F02; r.x.bx = 0x103;
        if (!vbe_call(&r)) return 0;
    }
    vmode_set = 1;
    return 1;
}

/* ---- other output modes: the 800x600 back buffer is converted on present ---- */
static unsigned char map16[256][2], mix16[256];     /* two nearest colours + mix level (0..16) */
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
        /* EGA: best pair along which the colour can be mixed */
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

/* Reaching conventional memory through a near pointer needs the DPMI host's permission, and
   the sound card's DMA ring is reached that way long before the screen is.  Asking for it
   here, early and once, keeps that out of vid_init's way. */
int plat_nearptr(void)
{
    if (!nearptr_on && __djgpp_nearptr_enable()) nearptr_on = 1;
    return nearptr_on;
}
int vid_init(int mode)
{
    __dpmi_regs r;
    if (!back) { back = calloc(SCR_W * SCR_H, 1); if (!back) fatal("out of memory (back buffer)"); }
    if (!plat_nearptr()) fatal("cannot enable near pointers");
    cur_mode = mode;
    map_dirty = 1;
    if (mode == MODE_SVGA) {
        if (svga_init()) return 1;
        cur_mode = mode = MODE_VGA;         /* no VESA 800x600x256 here: every VGA card has mode 13h */
    }
    memset(&r, 0, sizeof r);
    r.x.ax = mode == MODE_VGA ? 0x13 : 0x10;
    __dpmi_int(0x10, &r);
    vmode_set = 1;
    return 1;
}

int vid_mode(void) { return cur_mode; }
int vid_using_lfb(void) { return use_lfb; }
/* the card's own memory, for a full-screen effect that makes its picture as it goes; NULL when the
   mode or the card needs the ordinary route through the back buffer */
unsigned char *vid_direct(int *p) { if (cur_mode != MODE_SVGA || !use_lfb) return NULL; *p = pitch; return lfb; }

/* A 400x300 picture filling the screen, doubled by the card instead of by us: a quarter of the bytes
   over the bus.  Many VBE cards list such a mode and many do not, so it is looked for and never
   counted on; NULL means carry on as before.  Only with a linear framebuffer, and only while the
   screen is 800x600 to begin with.  vid_half_end() puts that back. */
static unsigned long half_linear = 0;
unsigned char *vid_half(int *p)
{
    __dpmi_regs r;
    __dpmi_meminfo mem;
    VbeInfo vi;
    ModeInfo mi;
    unsigned long list;
    int k;
    if (cur_mode != MODE_SVGA || !use_lfb) return NULL;
    memset(&vi, 0, sizeof vi);
    memcpy(vi.sig, "VBE2", 4);
    dosmemput(&vi, sizeof vi, __tb);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F00; r.x.es = __tb >> 4; r.x.di = __tb & 15;
    if (!vbe_call(&r)) return NULL;
    dosmemget(__tb, sizeof vi, &vi);
    list = (vi.modes >> 16) * 16 + (vi.modes & 0xFFFF);
    {   /* the list may be in the very buffer the next call writes to: take a copy */
        unsigned short mode[256];
        dosmemget(list, sizeof mode, mode);
        for (k = 0; k < 256 && mode[k] != 0xFFFF; k++) {
            if (mode[k] < 0x100) continue;
            memset(&r, 0, sizeof r);
            r.x.ax = 0x4F01; r.x.cx = mode[k]; r.x.es = __tb >> 4; r.x.di = __tb & 15;
            if (!vbe_call(&r)) continue;
            dosmemget(__tb, sizeof mi, &mi);
            if ((mi.attr & 0x99) != 0x99 || mi.xres != 400 || mi.yres != 300 || mi.bpp != 8 || mi.planes != 1 || mi.model != 4 || !mi.phys) continue;
            mem.address = mi.phys;
            mem.size = (unsigned long)mi.pitch * 300 + 4096;
            if (__dpmi_physical_address_mapping(&mem) != 0) return NULL;
            half_linear = mem.address;
            memset(&r, 0, sizeof r);
            r.x.ax = 0x4F02; r.x.bx = mode[k] | 0x4000;
            if (!vbe_call(&r)) { __dpmi_free_physical_address_mapping(&mem); half_linear = 0; return NULL; }
            dac_valid = 0;
            *p = mi.pitch;
            return (unsigned char *)(half_linear + __djgpp_conventional_base);
        }
    }
    return NULL;
}
void vid_half_end(void)
{
    __dpmi_regs r;
    if (!half_linear) return;
    {   __dpmi_meminfo mem; mem.address = half_linear; __dpmi_free_physical_address_mapping(&mem); half_linear = 0; }
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F02; r.x.bx = 0x103 | 0x4000;
    __dpmi_int(0x10, &r);
    dac_valid = 0;
}

/* target size per mode */
static void mode_size(int *w, int *h)
{
    switch (cur_mode) {
    case MODE_VGA: *w = 320; *h = 200; break;
    case MODE_EGA: *w = 640; *h = 350; break;
    default: *w = SCR_W; *h = SCR_H;
    }
}

/* In VGA 320x200 the menu would be unreadable at 2.5:1, so while it is open the part of the
   picture holding the menu's text (320x300) is shown instead: 1:1 across, 1.5:1 down. */
static int zoom = 0;
void vid_zoom(int on) { zoom = on; }

static void present_converted(const Rect *rc)
{
    int W, H, x0, y0, x1, y1, x, y, sx = 0, sy = 0, sw = SCR_W, sh = SCR_H;
    unsigned char *mem = (unsigned char *)__djgpp_conventional_base;
    mode_size(&W, &H);
    if (map_dirty) build_maps();
    if (zoom && cur_mode == MODE_VGA) { sx = 184; sy = 150; sw = 320; sh = 300; }      /* 1:1 across, so no letter loses a column */
    x0 = (rc->x - sx) * W / sw; y0 = (rc->y - sy) * H / sh;
    x1 = ((rc->x + rc->w - sx) * W + sw - 1) / sw; y1 = ((rc->y + rc->h - sy) * H + sh - 1) / sh;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    if (cur_mode == MODE_VGA) {
        unsigned char *v = mem + 0xA0000;
        for (y = y0; y < y1; y++) {
            const unsigned char *src = back + (sy + y * sh / H) * SCR_W + sx;
            if (sw == 320 && (y & 1)) {         /* zoomed menu: every third line is skipped; fold it into the line above */
                for (x = x0; x < x1; x++) v[y * 320 + x] = src[x] != PAL_BLACK && src[x] != PAL_DGRAY ? src[x] : src[x + SCR_W];
                continue;
            }
            for (x = x0; x < x1; x++) v[y * 320 + x] = src[x * sw / W];
        }
    } else if (cur_mode == MODE_EGA) {
        unsigned char *v = mem + 0xA0000;
        static unsigned char row[640];
        int bx0 = x0 & ~7, bx1 = (x1 + 7) & ~7, p;
        for (y = y0; y < y1; y++) {
            const unsigned char *src = back + (y * SCR_H / H) * SCR_W;
            for (x = bx0; x < bx1; x++) row[x] = (unsigned char)dith16(src[x * SCR_W / W], x, y);
            for (p = 0; p < 4; p++) {
                outportw(0x3C4, (unsigned short)(((1 << p) << 8) | 2));
                for (x = bx0; x < bx1; x += 8) {
                    int b = 0, k;
                    for (k = 0; k < 8; k++) if (row[x + k] & (1 << p)) b |= 0x80 >> k;
                    v[y * 80 + (x >> 3)] = (unsigned char)b;
                }
            }
        }
        outportw(0x3C4, 0x0F02);
    }
}

void vid_leave(void)
{
    dac_valid = 0;
    /* back to text mode, keep resources (for switching modes) */
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x0003;
    __dpmi_int(0x10, &r);
    if (lfb_linear) {
        __dpmi_meminfo mem; mem.address = lfb_linear;
        __dpmi_free_physical_address_mapping(&mem);
        lfb_linear = 0;
    }
    use_lfb = 0; cur_bank = 0xFFFF;
    vmode_set = 0;
}

void vid_shutdown(void)
{
    __dpmi_regs r;
    if (!vmode_set) return;
    vmode_set = 0;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x0003;
    __dpmi_int(0x10, &r);
    if (lfb_linear) {
        __dpmi_meminfo mem; mem.address = lfb_linear;
        __dpmi_free_physical_address_mapping(&mem);
        lfb_linear = 0;
    }
    if (nearptr_on) { __djgpp_nearptr_disable(); nearptr_on = 0; }
}

static void set_bank(unsigned bank)
{
    __dpmi_regs r;
    if (bank == cur_bank) return;
    cur_bank = bank;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F05; r.x.bx = 0; r.x.dx = bank;
    __dpmi_int(0x10, &r);
}

static inline void copy_dwords(void *dst, const void *src, int n)
{
    int d0, d1, d2;
    __asm__ __volatile__(
        "cld\n\t"
        "movl %%ecx, %%edx\n\t"
        "shrl $2, %%ecx\n\t"
        "rep movsl\n\t"
        "movl %%edx, %%ecx\n\t"
        "andl $3, %%ecx\n\t"
        "rep movsb"
        : "=&c"(d0), "=&D"(d1), "=&S"(d2)
        : "0"(n), "1"(dst), "2"(src)
        : "edx", "memory");
}

void vid_present(const Rect *rc)
{
    int x = rc->x, y = rc->y, w = rc->w, h = rc->h, row;
    if (cur_mode != MODE_SVGA) { present_converted(rc); return; }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    if (use_lfb) {
        if (x == 0 && w == SCR_W && pitch == SCR_W) { copy_dwords(lfb + y * pitch, back + y * SCR_W, w * h); return; }
        for (row = 0; row < h; row++)
            copy_dwords(lfb + (y + row) * pitch + x, back + (y + row) * SCR_W + x, w);
    } else {
        unsigned char *vga = (unsigned char *)(__djgpp_conventional_base + win_seg * 16);
        unsigned gran = win_gran * 1024;
        for (row = 0; row < h; row++) {
            unsigned long off = (unsigned long)(y + row) * pitch + x;
            const unsigned char *src = back + (y + row) * SCR_W + x;
            int left = w;
            while (left > 0) {
                unsigned bank, boff, aperture = win_size * 1024u;
                int n = left;
                /* Granularity is the bank step, not the window size. Reuse a
                   mapped window until the offset actually leaves its aperture. */
                if (cur_bank != 0xFFFF && off >= (unsigned long)cur_bank * gran &&
                    off - (unsigned long)cur_bank * gran < aperture) bank = cur_bank;
                else bank = off / gran;
                boff = off - (unsigned long)bank * gran;
                if (boff + n > aperture) n = aperture - boff;
                set_bank(bank);
                copy_dwords(vga + boff, src, n);
                off += n; src += n; left -= n;
            }
        }
    }
}

void vid_setpal(const unsigned char *rgb8)
{
    int i;
    static double last_map = 0;
    memcpy(cur_pal, rgb8, 768);
    if (cur_mode == MODE_EGA) {
        /* palette lighting can't be done by the DAC here: remap now and then and redraw */
        double t = now_seconds();
        if (t - last_map > 0.6) { last_map = t; build_maps(); dirty_all(); }
        return;
    }
    /* Upload only runs of changed 6-bit DAC entries. */
    for (i = 0; i < 256;) {
        int j, k = i * 3;
        if (dac_valid && dac_cache[k] == (rgb8[k] >> 2) && dac_cache[k+1] == (rgb8[k+1] >> 2) && dac_cache[k+2] == (rgb8[k+2] >> 2)) { i++; continue; }
        outportb(0x3C8, i);
        do {
            for (j = 0; j < 3; j++, k++) { dac_cache[k] = rgb8[k] >> 2; outportb(0x3C9, dac_cache[k]); }
            i++;
        } while (i < 256 && (!dac_valid || dac_cache[k] != (rgb8[k] >> 2) || dac_cache[k+1] != (rgb8[k+1] >> 2) || dac_cache[k+2] != (rgb8[k+2] >> 2)));
    }
    dac_valid = 1;
}

/* save the current screen as an 8-bit BMP; returns 1 on success */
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

void vid_vsync(void)
{
    int guard = 0;
    while ((inportb(0x3DA) & 8) && ++guard < 200000) ;
    guard = 0;
    while (!(inportb(0x3DA) & 8) && ++guard < 200000) ;
}

/* ---------------------------------------------------------- font ---- */
void gfx_load_font(void)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1130; r.h.bh = 6;               /* 8x16 ROM font */
    __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16 + r.x.bp, sizeof rom_font, rom_font);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1130; r.h.bh = 3;               /* 8x8 ROM font, chars 0-127 */
    __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16 + r.x.bp, 128 * 8, rom_font8);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1130; r.h.bh = 4;               /* upper half */
    __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16 + r.x.bp, 128 * 8, rom_font8 + 128 * 8);
}

/* ------------------------------------------------------- keyboard ---- */
static _go32_dpmi_seginfo kb_old, kb_new;
static int kb_installed = 0;

static void kb_isr(void)
{
    unsigned char sc = inportb(0x60);
    if (sc != 0xE0 && sc != 0xE1) {
        if (sc & 0x80) key_state[sc & 0x7F] = 0;
        else { key_state[sc] = 1; key_hit[sc] = 1; }
    }
}
static void kb_isr_end(void) {}

void kb_init(void)
{
    _go32_dpmi_lock_code(kb_isr, (char *)kb_isr_end - (char *)kb_isr);
    _go32_dpmi_lock_data((void *)key_state, sizeof key_state);
    _go32_dpmi_lock_data((void *)key_hit, sizeof key_hit);
    _go32_dpmi_get_protected_mode_interrupt_vector(9, &kb_old);
    kb_new.pm_offset = (unsigned long)kb_isr;
    kb_new.pm_selector = _go32_my_cs();
    if (_go32_dpmi_chain_protected_mode_interrupt_vector(9, &kb_new) == 0) kb_installed = 1;
}

void kb_shutdown(void)
{
    if (!kb_installed) return;
    _go32_dpmi_set_protected_mode_interrupt_vector(9, &kb_old);
    kb_installed = 0;
}

/* ---------------------------------------------------------- mouse ---- */
static int mouse_ok = 0;

int mouse_init(void)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0; __dpmi_int(0x33, &r);
    if ((r.x.ax & 0xFFFF) != 0xFFFF) return 0;
    mouse_ok = 1;
    r.x.ax = 7; r.x.cx = 0; r.x.dx = SCR_W - 1; __dpmi_int(0x33, &r);
    r.x.ax = 8; r.x.cx = 0; r.x.dx = SCR_H - 1; __dpmi_int(0x33, &r);
    r.x.ax = 4; r.x.cx = SCR_W / 2; r.x.dx = SCR_H / 2; __dpmi_int(0x33, &r);
    r.x.ax = 0x0F; r.x.cx = 8; r.x.dx = 8; __dpmi_int(0x33, &r);   /* mickey ratio */
    mouse.x = SCR_W / 2; mouse.y = SCR_H / 2;
    return 1;
}

int mouse_present(void) { return mouse_ok; }

void mouse_ranges(void)
{
    __dpmi_regs r;
    if (!mouse_ok) return;
    memset(&r, 0, sizeof r);
    r.x.ax = 7; r.x.cx = 0; r.x.dx = SCR_W - 1; __dpmi_int(0x33, &r);
    r.x.ax = 8; r.x.cx = 0; r.x.dx = SCR_H - 1; __dpmi_int(0x33, &r);
    r.x.ax = 4; r.x.cx = mouse.x; r.x.dx = mouse.y; __dpmi_int(0x33, &r);
}

void mouse_poll(void)
{
    __dpmi_regs r;
    int old = mouse.buttons;
    if (!mouse_ok) { mouse.pressed = mouse.released = 0; return; }
    memset(&r, 0, sizeof r);
    r.x.ax = 3; __dpmi_int(0x33, &r);
    mouse.x = r.x.cx; mouse.y = r.x.dx; mouse.buttons = r.x.bx & 3;
    if (mouse.x < 0) mouse.x = 0;
    if (mouse.x >= SCR_W) mouse.x = SCR_W - 1;
    if (mouse.y < 0) mouse.y = 0;
    if (mouse.y >= SCR_H) mouse.y = SCR_H - 1;
    mouse.pressed = mouse.buttons & ~old;
    mouse.released = old & ~mouse.buttons;
    {   /* the driver also counts presses and releases, so a click shorter than one frame is not lost */
        int b;
        for (b = 0; b < 2; b++) {
            memset(&r, 0, sizeof r); r.x.ax = 5; r.x.bx = b; __dpmi_int(0x33, &r);
            if (r.x.bx) mouse.pressed |= 1 << b;
            memset(&r, 0, sizeof r); r.x.ax = 6; r.x.bx = b; __dpmi_int(0x33, &r);
            if (r.x.bx) mouse.released |= 1 << b;
        }
    }
}

/* ---------------------------------------------------------- time ---- */
static uclock_t clock_base = 0;
void now_reset(void) { clock_base = uclock(); }      /* the main loop's time starts here */
double now_seconds(void)
{
    return (double)(uclock() - clock_base) / UCLOCKS_PER_SEC;
}
