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

static int vmode_set = 0;
static unsigned char *lfb = NULL;
static int pitch = SCR_W;
static int use_lfb = 0;
static unsigned win_gran = 64, win_seg = 0xA000, cur_bank = 0xFFFF;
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

int vid_init(void)
{
    __dpmi_regs r;
    VbeInfo vi;
    ModeInfo mi;
    __dpmi_meminfo mem;

    back = calloc(SCR_W * SCR_H, 1);
    if (!back) fatal("out of memory (back buffer)");

    memset(&vi, 0, sizeof vi);
    memcpy(vi.sig, "VBE2", 4);
    dosmemput(&vi, sizeof vi, __tb);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F00; r.x.es = __tb >> 4; r.x.di = __tb & 15;
    if (!vbe_call(&r)) fatal("VESA BIOS not found - an SVGA card with VBE is required");
    dosmemget(__tb, sizeof vi, &vi);

    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F01; r.x.cx = 0x103; r.x.es = __tb >> 4; r.x.di = __tb & 15;
    if (!vbe_call(&r)) fatal("VESA mode 103h (800x600x256) not available");
    dosmemget(__tb, sizeof mi, &mi);
    if (!(mi.attr & 1)) fatal("VESA mode 103h not supported by this card/monitor");

    pitch = mi.pitch ? mi.pitch : SCR_W;
    win_gran = mi.gran ? mi.gran : 64;
    win_seg = mi.sega ? mi.sega : 0xA000;

    if (!__djgpp_nearptr_enable()) fatal("cannot enable near pointers");
    nearptr_on = 1;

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
        if (!use_lfb) fatal("cannot set VESA mode 103h");
        use_lfb = 0;
        memset(&r, 0, sizeof r);
        r.x.ax = 0x4F02; r.x.bx = 0x103;
        if (!vbe_call(&r)) fatal("cannot set VESA mode 103h");
    }
    vmode_set = 1;
    return 1;
}

int vid_using_lfb(void) { return use_lfb; }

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
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    if (use_lfb) {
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
                unsigned bank = off / gran, boff = off % gran;
                int n = left;
                if (boff + n > 65536u) n = 65536 - boff;
                if (boff + n > gran) n = gran - boff;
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
    outportb(0x3C8, 0);
    for (i = 0; i < 768; i++) outportb(0x3C9, rgb8[i] >> 2);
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
        else key_state[sc] = 1;
    }
}
static void kb_isr_end(void) {}

void kb_init(void)
{
    _go32_dpmi_lock_code(kb_isr, (char *)kb_isr_end - (char *)kb_isr);
    _go32_dpmi_lock_data((void *)key_state, sizeof key_state);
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
}

/* ---------------------------------------------------------- time ---- */
double now_seconds(void)
{
    return (double)uclock() / UCLOCKS_PER_SEC;
}
