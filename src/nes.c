/* A small NES emulator of our own, for the Dandy Entertainment System on the TV.
 *
 *   processor  6502, all official instructions (the unofficial ones are skipped as no-ops)
 *   picture    one scanline at a time: scrolling, sprites, sprite-0 hit, 8 sprites per line
 *   sound      two pulse voices, triangle and noise (no sample channel), made at mixing time
 *   cartridges mappers 0 (NROM), 1 (MMC1), 2 (UxROM), 3 (CNROM) and 7 (AxROM); battery saves in NAME.SAV
 *
 * It plays .NES files found beside the program.  No game is part of this project: the files
 * are the owner's own cartridge dumps.  A file NAME.IPS beside NAME.NES is applied as a patch
 * when the cartridge loads, which is how the holiday mods are kept (the patch holds only our
 * changes, never the game). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __DJGPP__
#include <dir.h>
#include "xmas.h"
#endif

#define MAXCART 8
static char cart_file[MAXCART][16], cart_name[MAXCART][12];
static int ncart;

/* ---------------------------------------------------------------- cartridge ---- */
static unsigned char *rom, *prg, *chr, chr_ram[0x2000], wram[0x2000];
static int prg_n16, chr_n8, mapper, loaded;

/* A Christmas skin for a cartridge.  The map turns one NES colour into another wherever
   the game writes it - the forest's greens become snow - and the fixed entries pin a few
   palette slots outright, which is how the hero gets his red suit.  Both are our own work;
   the cartridge itself is untouched and stays out of the repository. */
static unsigned char skin_map[64], skin_fix[32];
static int skin_on;
void nes_skin(const unsigned char *d, long n)
{
    int i;
    skin_on = 0;
    for (i = 0; i < 64; i++) skin_map[i] = (unsigned char)i;
    memset(skin_fix, 0xFF, sizeof skin_fix);
    if (!d || n < 96) return;
    for (i = 0; i < 64; i++) skin_map[i] = d[i] & 0x3F;
    for (i = 0; i < 32; i++) skin_fix[i] = d[64 + i];
    skin_on = 1;
}
static unsigned char *prg_map[4], *chr_map[8], *nt_map[4];
static unsigned char nt[2][0x400];

static void set_prg16(int slot, int bank)        /* slot 0 = $8000, 1 = $C000 */
{
    bank %= prg_n16;
    prg_map[slot * 2] = prg + bank * 0x4000; prg_map[slot * 2 + 1] = prg + bank * 0x4000 + 0x2000;
}
static void set_chr8(int bank)
{
    int i;
    unsigned char *b = chr_n8 ? chr + (bank % chr_n8) * 0x2000 : chr_ram;
    for (i = 0; i < 8; i++) chr_map[i] = b + i * 0x400;
}
static void set_mirror(int m)                    /* 0 horizontal, 1 vertical, 2 single A, 3 single B */
{
    nt_map[0] = nt[m == 3]; nt_map[1] = nt[m == 1 || m == 3]; nt_map[2] = nt[m == 0 || m == 3]; nt_map[3] = nt[m != 2];
}
static void set_chr4(int slot, int bank)
{
    int i, n = chr_n8 ? chr_n8 * 2 : 2;
    unsigned char *b = (chr_n8 ? chr : chr_ram) + (bank % n) * 0x1000;
    for (i = 0; i < 4; i++) chr_map[slot * 4 + i] = b + i * 0x400;
}
static int m1_shift = 0x10, m1_reg[4] = {0x0C, 0, 0, 0};
static void m1_apply(void)
{
    static const unsigned char mir[4] = {2, 3, 1, 0};
    int pm = (m1_reg[0] >> 2) & 3, pb = m1_reg[3] & 15;
    set_mirror(mir[m1_reg[0] & 3]);
    if (m1_reg[0] & 0x10) { set_chr4(0, m1_reg[1]); set_chr4(1, m1_reg[2]); }
    else { set_chr4(0, m1_reg[1] & ~1); set_chr4(1, m1_reg[1] | 1); }
    if (pm < 2) { set_prg16(0, pb & ~1); set_prg16(1, pb | 1); }
    else if (pm == 2) { set_prg16(0, 0); set_prg16(1, pb); }
    else { set_prg16(0, pb); set_prg16(1, prg_n16 - 1); }
}
static void mapper_wr(unsigned a, int v)
{
    if (mapper == 1) {
        if (v & 0x80) { m1_shift = 0x10; m1_reg[0] |= 0x0C; m1_apply(); }
        else {
            int done = m1_shift & 1;
            m1_shift = (m1_shift >> 1) | ((v & 1) << 4);
            if (done) { m1_reg[(a >> 13) & 3] = m1_shift; m1_shift = 0x10; m1_apply(); }
        }
        return;
    }
    if (mapper == 2) set_prg16(0, v);
    else if (mapper == 3) set_chr8(v & 3);
    else if (mapper == 7) { set_prg16(0, (v & 7) * 2); set_prg16(1, (v & 7) * 2 + 1); set_mirror(v & 0x10 ? 3 : 2); }
}

/* ---------------------------------------------------------------- sound ---- */
typedef struct { int duty, halt, cvol, vol, start, div, decay, period, len, sw_en, sw_per, sw_neg, sw_sh, sw_div, sw_rel; float ph; } Voice;
static Voice pu[2], nz;
static struct { int ctrl, relv, rel, lin, period, len, val; float ph; } tri;
static int apu_en, nz_mode, nz_per, trig[4];
static unsigned lfsr = 1;
static float nz_acc, hp_x, hp_y;
static const unsigned char len_tab[32] = {10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30};
static const unsigned short nz_tab[16] = {4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068};

static void apu_wr(unsigned a, int v)
{
    Voice *p = a < 0x4004 ? &pu[0] : a < 0x4008 ? &pu[1] : &nz;
    switch (a) {
    case 0x4000: case 0x4004: case 0x400C: p->duty = v >> 6; p->halt = (v >> 5) & 1; p->cvol = (v >> 4) & 1; p->vol = v & 15; break;
    case 0x4001: case 0x4005: p->sw_en = v >> 7; p->sw_per = (v >> 4) & 7; p->sw_neg = (v >> 3) & 1; p->sw_sh = v & 7; p->sw_rel = 1; break;
    case 0x4002: case 0x4006: p->period = (p->period & 0x700) | v; break;
    case 0x4003: case 0x4007:
        p->period = (p->period & 0xFF) | ((v & 7) << 8);
        if (apu_en & (a == 0x4003 ? 1 : 2)) p->len = len_tab[v >> 3];
        p->start = 1; p->ph = 0; trig[a == 0x4003 ? 0 : 1] = 1; break;
    case 0x4008: tri.ctrl = v >> 7; tri.relv = v & 0x7F; break;
    case 0x400A: tri.period = (tri.period & 0x700) | v; break;
    case 0x400B: tri.period = (tri.period & 0xFF) | ((v & 7) << 8); if (apu_en & 4) tri.len = len_tab[v >> 3]; tri.rel = 1; trig[2] = 1; break;
    case 0x400E: nz_mode = v >> 7; nz_per = v & 15; break;
    case 0x400F: if (apu_en & 8) nz.len = len_tab[v >> 3]; nz.start = 1; trig[3] = 1; break;
    case 0x4015:
        apu_en = v;
        if (!(v & 1)) pu[0].len = 0;
        if (!(v & 2)) pu[1].len = 0;
        if (!(v & 4)) tri.len = 0;
        if (!(v & 8)) nz.len = 0;
        break;
    }
}
static int apu_status(void) { return (pu[0].len > 0) | ((pu[1].len > 0) << 1) | ((tri.len > 0) << 2) | ((nz.len > 0) << 3); }
static void env_clock(Voice *p)
{
    if (p->start) { p->start = 0; p->decay = 15; p->div = p->vol; }
    else if (p->div == 0) { p->div = p->vol; if (p->decay > 0) p->decay--; else if (p->halt) p->decay = 15; }
    else p->div--;
}
static int sweep_target(const Voice *p, int ch)
{
    int d = p->period >> p->sw_sh;
    return p->sw_neg ? p->period - d - (ch == 0) : p->period + d;
}
static void apu_quarter(int half)
{
    int i;
    env_clock(&pu[0]); env_clock(&pu[1]); env_clock(&nz);
    if (tri.rel) tri.lin = tri.relv; else if (tri.lin > 0) tri.lin--;
    if (!tri.ctrl) tri.rel = 0;
    if (!half) return;
    for (i = 0; i < 2; i++) {
        Voice *p = &pu[i];
        int tg = sweep_target(p, i);
        if (p->sw_div == 0 && p->sw_en && p->sw_sh && p->period >= 8 && tg <= 0x7FF && tg >= 0) p->period = tg;
        if (p->sw_div == 0 || p->sw_rel) { p->sw_div = p->sw_per; p->sw_rel = 0; } else p->sw_div--;
        if (!p->halt && p->len > 0) p->len--;
    }
    if (!tri.ctrl && tri.len > 0) tri.len--;
    if (!nz.halt && nz.len > 0) nz.len--;
}
/* the four voices as they stand now, for playing them as notes on a music device (nesfm.c) */
typedef struct { int on, vol, duty, trig; float hz; } NesVoice;
void nes_voices(NesVoice *v)
{
    int k;
    for (k = 0; k < 2; k++) {
        int tg = sweep_target(&pu[k], k);
        v[k].on = loaded && pu[k].len > 0 && pu[k].period >= 8 && tg <= 0x7FF;
        v[k].vol = pu[k].cvol ? pu[k].vol : pu[k].decay; v[k].duty = pu[k].duty;
        v[k].hz = 111860.8f / (pu[k].period + 1);
    }
    v[2].on = loaded && tri.len > 0 && tri.lin > 0 && tri.period >= 2; v[2].vol = 15; v[2].duty = 0; v[2].hz = 55930.4f / (tri.period + 1);
    v[3].on = loaded && nz.len > 0; v[3].vol = nz.cvol ? nz.vol : nz.decay; v[3].duty = nz_mode; v[3].hz = (float)nz_per;
    for (k = 0; k < 4; k++) { v[k].trig = trig[k]; trig[k] = 0; }
}
void nes_audio(float *L, float *R, int frames, int rate)
{
    static const float duty[4] = {0.125f, 0.25f, 0.5f, 0.75f};
    float inc[2], vol[2], tinc, ninc;
    int i, k, nvol, ton;
    if (!loaded) return;
    for (k = 0; k < 2; k++) {
        int tg = sweep_target(&pu[k], k);
        int on = pu[k].len > 0 && pu[k].period >= 8 && tg <= 0x7FF;
        vol[k] = on ? (float)(pu[k].cvol ? pu[k].vol : pu[k].decay) : 0;
        inc[k] = 111860.8f / (pu[k].period + 1) / rate;
    }
    ton = tri.len > 0 && tri.lin > 0 && tri.period >= 2;
    tinc = 55930.4f / (tri.period + 1) / rate;
    nvol = nz.len > 0 ? (nz.cvol ? nz.vol : nz.decay) : 0;
    ninc = 1789773.0f / nz_tab[nz_per] / rate;
    for (i = 0; i < frames; i++) {
        float o = 0, x;
        for (k = 0; k < 2; k++) {
            pu[k].ph += inc[k]; if (pu[k].ph >= 1) pu[k].ph -= (int)pu[k].ph;
            if (pu[k].ph < duty[pu[k].duty]) o += 0.00752f * vol[k];
        }
        if (ton) {
            int s;
            tri.ph += tinc; if (tri.ph >= 1) tri.ph -= (int)tri.ph;
            s = (int)(tri.ph * 32); tri.val = s < 16 ? 15 - s : s - 16;
        }
        o += 0.00851f * tri.val;
        nz_acc += ninc;
        while (nz_acc >= 1) {
            unsigned fb = (lfsr ^ (lfsr >> (nz_mode ? 6 : 1))) & 1;
            lfsr = (lfsr >> 1) | (fb << 14); nz_acc -= 1;
        }
        if (!(lfsr & 1)) o += 0.00494f * nvol;
        x = o; hp_y = 0.996f * (hp_y + x - hp_x); hp_x = x;      /* take out the standing level */
        o = hp_y * 1.5f;
        L[i] += o; R[i] += o;
    }
}

/* ---------------------------------------------------------------- picture ---- */
static unsigned char p_ctrl, p_mask, p_stat, p_oamaddr, p_buf, p_fx, p_w, oam[256], pal[32];
static unsigned p_v, p_t;
static int nmi_pending;
static unsigned char frame[240][256];            /* NES colour number per pixel (0..63), settled as each line is drawn */

static unsigned char ppu_mem_rd(unsigned a)
{
    if (a < 0x2000) return chr_map[a >> 10][a & 0x3FF];
    if (a < 0x3F00) return nt_map[(a >> 10) & 3][a & 0x3FF];
    a &= 0x1F; if ((a & 0x13) == 0x10) a &= ~0x10u;
    return pal[a];
}
static void ppu_mem_wr(unsigned a, int v)
{
    if (a < 0x2000) { if (!chr_n8) chr_ram[a] = (unsigned char)v; }
    else if (a < 0x3F00) nt_map[(a >> 10) & 3][a & 0x3FF] = (unsigned char)v;
    else {
        a &= 0x1F; if ((a & 0x13) == 0x10) a &= ~0x10u;
        v &= 0x3F;
        if (skin_on) { v = skin_map[v]; if (skin_fix[a] != 0xFF) v = skin_fix[a]; }
        pal[a] = v;
    }
}
static int ppu_rd(int r)
{
    int v = 0;
    switch (r) {
    case 2: v = (p_stat & 0xE0) | (p_buf & 0x1F); p_stat &= ~0x80; p_w = 0; break;
    case 4: v = oam[p_oamaddr]; break;
    case 7: {
        unsigned a = p_v & 0x3FFF;
        if (a >= 0x3F00) { v = ppu_mem_rd(a); p_buf = ppu_mem_rd(a - 0x1000); }
        else { v = p_buf; p_buf = ppu_mem_rd(a); }
        p_v = (p_v + (p_ctrl & 4 ? 32 : 1)) & 0x7FFF; break; }
    }
    return v;
}
static void ppu_wr(int r, int v)
{
    switch (r) {
    case 0:
        if (!(p_ctrl & 0x80) && (v & 0x80) && (p_stat & 0x80)) nmi_pending = 1;
        p_ctrl = (unsigned char)v; p_t = (p_t & 0x73FF) | ((v & 3) << 10); break;
    case 1: p_mask = (unsigned char)v; break;
    case 3: p_oamaddr = (unsigned char)v; break;
    case 4: oam[p_oamaddr++] = (unsigned char)v; break;
    case 5:
        if (!p_w) { p_t = (p_t & 0x7FE0) | (v >> 3); p_fx = v & 7; }
        else p_t = (p_t & 0x0C1F) | ((v & 7) << 12) | ((v & 0xF8) << 2);
        p_w ^= 1; break;
    case 6:
        if (!p_w) p_t = (p_t & 0x00FF) | ((v & 0x3F) << 8);
        else { p_t = (p_t & 0x7F00) | v; p_v = p_t; }
        p_w ^= 1; break;
    case 7: ppu_mem_wr(p_v & 0x3FFF, v); p_v = (p_v + (p_ctrl & 4 ? 32 : 1)) & 0x7FFF; break;
    }
}
static void ppu_line(int line)
{
    unsigned char *out = frame[line], spr[256];
    int x, i, n = 0, hit[8];
    if (p_mask & 8) {                           /* background */
        unsigned vv = p_v;
        int fy = (vv >> 12) & 7, col, base = (p_ctrl & 0x10) << 8;
        for (col = 0; col < 33; col++) {
            int tile = nt_map[(vv >> 10) & 3][vv & 0x3FF];
            int at = nt_map[(vv >> 10) & 3][0x3C0 | ((vv >> 4) & 0x38) | ((vv >> 2) & 7)];
            unsigned pa = base + tile * 16 + fy;
            int lo = chr_map[pa >> 10][pa & 0x3FF], hi = chr_map[(pa + 8) >> 10][(pa + 8) & 0x3FF], b;
            at = ((at >> (((vv >> 4) & 4) | (vv & 2))) & 3) << 2;
            x = col * 8 - p_fx;
            for (b = 7; b >= 0; b--, x++) {
                int c = ((lo >> b) & 1) | (((hi >> b) & 1) << 1);
                if (x >= 0 && x < 256) out[x] = (unsigned char)(c ? at | c : 0);
            }
            if ((vv & 31) == 31) vv = (vv & ~31u) ^ 0x400; else vv++;
        }
        if (!(p_mask & 2)) memset(out, 0, 8);
    } else memset(out, 0, 256);
    if (p_mask & 0x10) {                        /* sprites: the first eight on the line, lowest number in front */
        int h = p_ctrl & 0x20 ? 16 : 8;
        for (i = 0; i < 64; i++) {
            int r = line - (oam[i * 4] + 1);
            if (r < 0 || r >= h) continue;
            if (n == 8) { p_stat |= 0x20; break; }
            hit[n++] = i;
        }
        if (n) memset(spr, 0, 256);
        for (i = n - 1; i >= 0; i--) {
            const unsigned char *o = oam + hit[i] * 4;
            int r = line - (o[0] + 1), tile = o[1], at = o[2], tb, lo, hi, px;
            unsigned pa;
            if (at & 0x80) r = h - 1 - r;
            if (h == 16) { tb = (tile & 1) << 12; tile &= 0xFE; if (r >= 8) { tile++; r -= 8; } }
            else tb = (p_ctrl & 8) << 9;
            pa = tb + tile * 16 + r;
            lo = chr_map[pa >> 10][pa & 0x3FF]; hi = chr_map[(pa + 8) >> 10][(pa + 8) & 0x3FF];
            for (px = 0; px < 8; px++) {
                int b = at & 0x40 ? px : 7 - px, c = ((lo >> b) & 1) | (((hi >> b) & 1) << 1);
                x = o[3] + px;
                if (!c || x > 255 || (x < 8 && !(p_mask & 4))) continue;
                if (hit[i] == 0 && out[x] && x != 255) p_stat |= 0x40;
                spr[x] = (unsigned char)(0x10 | ((at & 3) << 2) | c | ((at & 0x20) << 2));
            }
        }
        if (n) for (x = 0; x < 256; x++) if (spr[x] && !((spr[x] & 0x80) && out[x])) out[x] = spr[x] & 0x1F;
    }
    /* Settle the colours now, while this line's palette is the one in force.  A game may
       change the palette part-way down the screen - Wizards & Warriors gives its status bar
       a palette of its own - so a frame kept as palette indices and coloured in at the end
       comes out in whichever palette happened to be last.  frame[] holds colour numbers. */
    {
        int grey = p_mask & 1 ? 0x30 : 0x3F;
        for (x = 0; x < 256; x++) out[x] = (unsigned char)(pal[(out[x] & 3) ? out[x] : 0] & grey);
    }
    if (p_mask & 0x18) {                        /* down one line, and back to the left edge */
        if ((p_v & 0x7000) != 0x7000) p_v += 0x1000;
        else {
            int y = (p_v & 0x3E0) >> 5;
            p_v &= ~0x7000u;
            if (y == 29) { y = 0; p_v ^= 0x800; } else if (y == 31) y = 0; else y++;
            p_v = (p_v & ~0x3E0u) | (y << 5);
        }
        p_v = (p_v & ~0x41Fu) | (p_t & 0x41F);
    }
}

/* ---------------------------------------------------------------- processor ---- */
static unsigned char ram[0x800], A, X, Y, S, P;
static unsigned PC;
static long cyc;
static int pad_now, pad_shift, pad_strobe;

static void wr(unsigned a, int v);
static int rd(unsigned a)
{
    a &= 0xFFFF;
    if (a >= 0x8000) return prg_map[(a >> 13) & 3][a & 0x1FFF];
    if (a < 0x2000) return ram[a & 0x7FF];
    if (a < 0x4000) return ppu_rd(a & 7);
    if (a == 0x4015) return apu_status();
    if (a == 0x4016) { int v = pad_strobe ? pad_now & 1 : pad_shift & 1; pad_shift = (pad_shift >> 1) | 0x80; return v | 0x40; }
    if (a >= 0x6000) return wram[a - 0x6000];
    return 0x40;
}
static void wr(unsigned a, int v)
{
    a &= 0xFFFF; v &= 0xFF;
    if (a < 0x2000) ram[a & 0x7FF] = (unsigned char)v;
    else if (a < 0x4000) ppu_wr(a & 7, v);
    else if (a == 0x4014) { int i; for (i = 0; i < 256; i++) oam[(p_oamaddr + i) & 255] = (unsigned char)rd((v << 8) | i); cyc += 513; }
    else if (a == 0x4016) { if (v & 1) pad_strobe = 1; else { if (pad_strobe) pad_shift = pad_now; pad_strobe = 0; } }
    else if (a < 0x4018) apu_wr(a, v);
    else if (a >= 0x8000) mapper_wr(a, v);
    else if (a >= 0x6000) wram[a - 0x6000] = (unsigned char)v;
}
#define NZ(v) (P = (unsigned char)((P & 0x7D) | ((v) & 0x80) | (((v) & 0xFF) ? 0 : 2)))
static void push(int v) { ram[0x100 | S] = (unsigned char)v; S--; }
static int pull(void) { S++; return ram[0x100 | S]; }
static unsigned abs_(void) { unsigned a = rd(PC) | (rd(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; return a; }
static unsigned zp_(int idx) { unsigned a = (rd(PC) + idx) & 0xFF; PC = (PC + 1) & 0xFFFF; return a; }
static unsigned ea(int b)        /* the eight addressing modes of the main instruction group */
{
    unsigned z;
    switch (b) {
    case 0: z = zp_(X); return rd(z) | (rd((z + 1) & 0xFF) << 8);
    case 1: return zp_(0);
    case 2: z = PC; PC = (PC + 1) & 0xFFFF; return z;
    case 3: return abs_();
    case 4: z = zp_(0); return ((rd(z) | (rd((z + 1) & 0xFF) << 8)) + Y) & 0xFFFF;
    case 5: return zp_(X);
    case 6: return (abs_() + Y) & 0xFFFF;
    default: return (abs_() + X) & 0xFFFF;
    }
}
static void adc(int v)
{
    int t = A + v + (P & 1);
    P = (unsigned char)((P & 0xBE) | (t > 0xFF) | ((~(A ^ v) & (A ^ t) & 0x80) >> 1));
    A = (unsigned char)t; NZ(A);
}
static void cmp(int r, int v) { P = (unsigned char)((P & 0xFE) | (r >= v)); NZ(r - v); }
static void interrupt(unsigned vec, int brk)
{
    push(PC >> 8); push(PC & 0xFF); push((P & 0xEF) | 0x20 | (brk ? 0x10 : 0));
    P |= 4; PC = rd(vec) | (rd(vec + 1) << 8); cyc += 7;
}
static const unsigned char cyct[256] = {
    7,6,2,8,3,3,5,5,3,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7, 6,6,2,8,3,3,5,5,4,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,3,2,2,2,3,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7, 6,6,2,8,3,3,5,5,4,2,2,2,5,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,6,2,6,4,4,4,4,2,5,2,5,5,5,5,5, 2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,5,2,5,4,4,4,4,2,4,2,4,4,4,4,4,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7, 2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7};

static void cpu_step(void)
{
    static const unsigned char bflag[4] = {0x80, 0x40, 1, 2};
    int op, v, g, b;
    unsigned a;
    if (nmi_pending) { nmi_pending = 0; interrupt(0xFFFA, 0); }
    op = rd(PC); PC = (PC + 1) & 0xFFFF; cyc += cyct[op];
    g = op >> 5; b = (op >> 2) & 7;
    switch (op & 3) {
    case 1:                                     /* ORA AND EOR ADC STA LDA CMP SBC */
        a = ea(b);
        switch (g) {
        case 0: A |= rd(a); NZ(A); break;
        case 1: A &= rd(a); NZ(A); break;
        case 2: A ^= rd(a); NZ(A); break;
        case 3: adc(rd(a)); break;
        case 4: if (b != 2) wr(a, A); break;
        case 5: A = (unsigned char)rd(a); NZ(A); break;
        case 6: cmp(A, rd(a)); break;
        default: adc(rd(a) ^ 0xFF); break;
        }
        break;
    case 2:                                     /* ASL ROL LSR ROR STX LDX DEC INC, and friends */
        if (b == 2 && g >= 4) { if (g == 4) { A = X; NZ(A); } else if (g == 5) { X = A; NZ(X); } else if (g == 6) { X--; NZ(X); } break; }
        if (b == 6) { if (g == 4) S = X; else if (g == 5) { X = S; NZ(X); } break; }
        if (b == 4) break;
        if (b == 0) { if (op == 0xA2) { X = (unsigned char)rd(PC); NZ(X); } if (g >= 4) PC = (PC + 1) & 0xFFFF; break; }
        if (b == 2) {                           /* on the accumulator */
            v = A;
            if (g == 0) { P = (unsigned char)((P & 0xFE) | (v >> 7)); v <<= 1; }
            else if (g == 1) { int c = P & 1; P = (unsigned char)((P & 0xFE) | (v >> 7)); v = (v << 1) | c; }
            else if (g == 2) { P = (unsigned char)((P & 0xFE) | (v & 1)); v >>= 1; }
            else { int c = P & 1; P = (unsigned char)((P & 0xFE) | (v & 1)); v = (v >> 1) | (c << 7); }
            A = (unsigned char)v; NZ(A); break;
        }
        a = b == 1 ? zp_(0) : b == 3 ? abs_() : b == 5 ? zp_(g == 4 || g == 5 ? Y : X) : (abs_() + (g == 5 ? Y : X)) & 0xFFFF;
        if (g == 4) { if (b != 7) wr(a, X); break; }
        if (g == 5) { X = (unsigned char)rd(a); NZ(X); break; }
        v = rd(a);
        if (g == 0) { P = (unsigned char)((P & 0xFE) | (v >> 7)); v <<= 1; }
        else if (g == 1) { int c = P & 1; P = (unsigned char)((P & 0xFE) | (v >> 7)); v = (v << 1) | c; }
        else if (g == 2) { P = (unsigned char)((P & 0xFE) | (v & 1)); v >>= 1; }
        else if (g == 3) { int c = P & 1; P = (unsigned char)((P & 0xFE) | (v & 1)); v = (v >> 1) | (c << 7); }
        else if (g == 6) v--;
        else v++;
        v &= 0xFF; wr(a, v); NZ(v); break;
    case 3: ea(b); break;                       /* unofficial: skipped */
    default:
        if ((op & 0x1F) == 0x10) {              /* the eight branches */
            v = (signed char)rd(PC); PC = (PC + 1) & 0xFFFF;
            if (((P & bflag[op >> 6]) != 0) == ((op >> 5) & 1)) { PC = (PC + v) & 0xFFFF; cyc++; }
            break;
        }
        switch (op) {
        case 0x00: PC = (PC + 1) & 0xFFFF; interrupt(0xFFFE, 1); cyc -= 7; break;
        case 0x08: push(P | 0x30); break;
        case 0x18: P &= ~1; break;
        case 0x20: a = abs_(); PC = (PC - 1) & 0xFFFF; push(PC >> 8); push(PC & 0xFF); PC = a; break;
        case 0x24: case 0x2C: v = rd(op == 0x24 ? zp_(0) : abs_()); P = (unsigned char)((P & 0x3D) | (v & 0xC0) | ((A & v) ? 0 : 2)); break;
        case 0x28: P = (unsigned char)((pull() & 0xEF) | 0x20); break;
        case 0x38: P |= 1; break;
        case 0x40: P = (unsigned char)((pull() & 0xEF) | 0x20); PC = pull(); PC |= pull() << 8; break;
        case 0x48: push(A); break;
        case 0x4C: PC = abs_(); break;
        case 0x58: P &= ~4; break;
        case 0x60: PC = pull(); PC |= pull() << 8; PC = (PC + 1) & 0xFFFF; break;
        case 0x68: A = (unsigned char)pull(); NZ(A); break;
        case 0x6C: a = abs_(); PC = rd(a) | (rd((a & 0xFF00) | ((a + 1) & 0xFF)) << 8); break;
        case 0x78: P |= 4; break;
        case 0x84: wr(zp_(0), Y); break;
        case 0x88: Y--; NZ(Y); break;
        case 0x8C: wr(abs_(), Y); break;
        case 0x94: wr(zp_(X), Y); break;
        case 0x98: A = Y; NZ(A); break;
        case 0xA0: Y = (unsigned char)rd(ea(2)); NZ(Y); break;
        case 0xA4: Y = (unsigned char)rd(zp_(0)); NZ(Y); break;
        case 0xA8: Y = A; NZ(Y); break;
        case 0xAC: Y = (unsigned char)rd(abs_()); NZ(Y); break;
        case 0xB4: Y = (unsigned char)rd(zp_(X)); NZ(Y); break;
        case 0xB8: P &= ~0x40; break;
        case 0xBC: Y = (unsigned char)rd((abs_() + X) & 0xFFFF); NZ(Y); break;
        case 0xC0: cmp(Y, rd(ea(2))); break;
        case 0xC4: cmp(Y, rd(zp_(0))); break;
        case 0xC8: Y++; NZ(Y); break;
        case 0xCC: cmp(Y, rd(abs_())); break;
        case 0xD8: P &= ~8; break;
        case 0xE0: cmp(X, rd(ea(2))); break;
        case 0xE4: cmp(X, rd(zp_(0))); break;
        case 0xE8: X++; NZ(X); break;
        case 0xEC: cmp(X, rd(abs_())); break;
        case 0xF8: P |= 8; break;
        default:                                /* unofficial no-ops: step over their operands */
            if (b == 3 || b == 7) PC = (PC + 2) & 0xFFFF; else if (b == 0 || b == 1 || b == 5) PC = (PC + 1) & 0xFFFF;
            break;
        }
    }
}

/* ---------------------------------------------------------------- machine ---- */
void nes_reset(void)
{
    if (!loaded) return;
    memset(ram, 0, sizeof ram); memset(nt, 0, sizeof nt); memset(pal, 0x0F, sizeof pal); memset(oam, 0xF0, sizeof oam);
    memset(pu, 0, sizeof pu); memset(&nz, 0, sizeof nz); memset(&tri, 0, sizeof tri); apu_en = 0; lfsr = 1;
    p_ctrl = p_mask = p_stat = p_oamaddr = p_buf = p_fx = p_w = 0; p_v = p_t = 0; nmi_pending = 0; cyc = 0;
    set_prg16(0, 0); set_prg16(1, prg_n16 - 1); set_chr8(0);
    if (mapper == 7) { set_prg16(1, 1); set_mirror(2); }
    if (mapper == 1) { m1_shift = 0x10; m1_reg[0] = 0x0C; m1_reg[1] = m1_reg[2] = m1_reg[3] = 0; m1_apply(); }
    A = X = Y = 0; S = 0xFD; P = 0x24; PC = rd(0xFFFC) | (rd(0xFFFD) << 8);
}
/* one video frame.  pad bits: A B Select Start Up Down Left Right */
void nes_run(int pad)
{
    long budget = 0;
    int line;
    if (!loaded) return;
    pad_now = pad; cyc = 0;
    for (line = 0; line < 262; line++) {
        if (line < 240) ppu_line(line);
        else if (line == 241) { p_stat |= 0x80; if (p_ctrl & 0x80) nmi_pending = 1; }
        else if (line == 261) { p_stat &= 0x1F; if (p_mask & 0x18) p_v = p_t; }
        budget += 341;
        while (cyc * 3 < budget) cpu_step();
        if (line == 65 || line == 196) apu_quarter(0);
        else if (line == 131 || line == 261) apu_quarter(1);
    }
}

static const unsigned char nes_rgb[64 * 3] = {
    84,84,84, 0,30,116, 8,16,144, 48,0,136, 68,0,100, 92,0,48, 84,4,0, 60,24,0, 32,42,0, 8,58,0, 0,64,0, 0,60,0, 0,50,60, 0,0,0, 0,0,0, 0,0,0,
    152,150,152, 8,76,196, 48,50,236, 92,30,228, 136,20,176, 160,20,100, 152,34,32, 120,60,0, 84,90,0, 40,114,0, 8,124,0, 0,118,40, 0,102,120, 0,0,0, 0,0,0, 0,0,0,
    236,238,236, 76,154,236, 120,124,236, 176,98,236, 228,84,236, 236,88,180, 236,106,100, 212,136,32, 160,170,0, 116,196,0, 76,208,32, 56,204,108, 56,180,204, 60,60,60, 0,0,0, 0,0,0,
    236,238,236, 168,204,236, 188,188,236, 212,178,236, 236,174,236, 236,174,212, 236,180,176, 228,196,144, 204,210,120, 180,222,120, 168,226,144, 152,226,180, 160,214,228, 160,162,160, 0,0,0, 0,0,0};
static unsigned char slot_rgb[48];
/* Copy the middle 224 lines of the picture into the game screen.  The console can show 25 colours
   at once and the TV has sixteen palette entries, so each frame the colours in use are given an
   entry each, and any beyond sixteen share the nearest one already given out. */
void nes_blit(unsigned char *fb, int base)
{
    /* The television has sixteen palette entries and a frame may hold more colours than that,
       so the sixteen go to the colours that cover the most of the picture; the rest are drawn
       in the nearest of those sixteen. */
    long use[64];
    unsigned char map[64];
    int i, k, n = 0, x, y;
    if (!loaded) return;
    memset(use, 0, sizeof use);
    for (y = 0; y < 224; y++) {
        const unsigned char *s = frame[y + 8];
        for (x = 0; x < 256; x++) use[s[x]]++;
    }
    while (n < 16) {                            /* take the widest-spread colour still unplaced */
        long best = 0; int bi = -1;
        for (i = 0; i < 64; i++) if (use[i] > best) { best = use[i]; bi = i; }
        if (bi < 0) break;
        memcpy(slot_rgb + n * 3, nes_rgb + bi * 3, 3);
        map[bi] = (unsigned char)(base + n);
        use[bi] = -1; n++;
    }
    for (i = 0; i < 64; i++) {                  /* every colour that missed out: nearest slot */
        long best = 1L << 30; int bk = 0;
        if (use[i] < 0) continue;               /* this one has a slot of its own */
        for (k = 0; k < n; k++) {
            long dr = slot_rgb[k * 3] - nes_rgb[i * 3], dg = slot_rgb[k * 3 + 1] - nes_rgb[i * 3 + 1],
                 db = slot_rgb[k * 3 + 2] - nes_rgb[i * 3 + 2];
            long d = dr * dr + dg * dg + db * db;
            if (d < best) { best = d; bk = k; }
        }
        map[i] = (unsigned char)(base + bk);
    }
    while (n < 16) { memcpy(slot_rgb + n * 3, slot_rgb, 3); n++; }
    for (y = 0; y < 224; y++) {
        const unsigned char *s = frame[y + 8];
        unsigned char *d = fb + y * 256;
        for (x = 0; x < 256; x++) d[x] = map[s[x]];
    }
}
void nes_palette(unsigned char *pal48) { memcpy(pal48, slot_rgb, 48); }

/* ---------------------------------------------------------------- loading ---- */
static char sav_path[80];
static unsigned char *slurp(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    unsigned char *b;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(*len + 16);
    if (b && fread(b, 1, *len, f) != (size_t)*len) { free(b); b = NULL; }
    fclose(f);
    return b;
}
static void ips_apply(unsigned char *buf, long len, const unsigned char *p, long plen)
{
    long i = 5;
    if (plen < 8 || memcmp(p, "PATCH", 5)) return;
    while (i + 3 <= plen && memcmp(p + i, "EOF", 3)) {
        long off = ((long)p[i] << 16) | (p[i + 1] << 8) | p[i + 2], n;
        if (i + 5 > plen) return;
        n = (p[i + 3] << 8) | p[i + 4]; i += 5;
        if (n) { if (i + n > plen) return; if (off + n <= len) memcpy(buf + off, p + i, n); i += n; }
        else { if (i + 3 > plen) return; n = (p[i] << 8) | p[i + 1]; if (off + n <= len) memset(buf + off, p[i + 2], n); i += 3; }
    }
}
void nes_unload(void);
int nes_load_file(const char *path)             /* 0 = running */
{
    long len, plen;
    unsigned char *patch;
    char ips[80];
    int f6, f7, off;
    nes_unload();
    rom = slurp(path, &len);
    if (!rom || len < 16 + 0x4000 || memcmp(rom, "NES\x1a", 4)) { free(rom); rom = NULL; return 1; }
    strncpy(ips, path, 75); ips[75] = 0;
    { char *dot = strrchr(ips, '.'); if (dot) strcpy(dot, ".IPS"); else strcat(ips, ".IPS"); }
    if ((patch = slurp(ips, &plen)) != NULL) { ips_apply(rom, len, patch, plen); free(patch); }
    prg_n16 = rom[4]; chr_n8 = rom[5]; f6 = rom[6]; f7 = rom[7];
    mapper = (f6 >> 4) | (f7 & 0xF0);
    off = 16 + (f6 & 4 ? 512 : 0);
    if (!prg_n16 || off + prg_n16 * 0x4000L + chr_n8 * 0x2000L > len) { free(rom); rom = NULL; return 1; }
    if (mapper > 3 && mapper != 7) { free(rom); rom = NULL; return 2; }
    prg = rom + off; chr = prg + prg_n16 * 0x4000L;
    memset(chr_ram, 0, sizeof chr_ram); memset(wram, 0, sizeof wram);
    sav_path[0] = 0;
    if (f6 & 2) {                               /* the cartridge has a battery: its save lives in NAME.SAV */
        FILE *sf;
        strcpy(sav_path, ips); strcpy(strrchr(sav_path, '.'), ".SAV");
        if ((sf = fopen(sav_path, "rb")) != NULL) { fread(wram, 1, sizeof wram, sf); fclose(sf); }
    }
    set_mirror(f6 & 1);
    loaded = 1;
    nes_reset();
    return 0;
}
/* Every file beside the program is offered to the console if it begins with the four bytes
   a cartridge begins with, whatever it is called.  Name it what you like and the menu will
   list it; the rest of the directory costs four bytes a file to rule out. */
static int looks_like_cart(const char *path)
{
    unsigned char h[4];
    size_t n;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    n = fread(h, 1, 4, f);
    fclose(f);
    return n == 4 && h[0] == 'N' && h[1] == 'E' && h[2] == 'S' && h[3] == 0x1A;
}
int nes_scan(void)                               /* how many cartridges are beside the program */
{
    ncart = 0;
#ifdef __DJGPP__
    {
        struct ffblk ff;
        int done = findfirst("*.*", &ff, 0);
        while (!done && ncart < MAXCART) {
            char *dot;
            if (!(ff.ff_attrib & FA_DIREC) && looks_like_cart(ff.ff_name)) {
                strncpy(cart_file[ncart], ff.ff_name, 15); cart_file[ncart][15] = 0;
                strncpy(cart_name[ncart], ff.ff_name, 11); cart_name[ncart][11] = 0;
                if ((dot = strchr(cart_name[ncart], '.')) != NULL) *dot = 0;
                ncart++;
            }
            done = findnext(&ff);
        }
    }
#endif
    return ncart;
}
const char *nes_title(int i) { return i >= 0 && i < ncart ? cart_name[i] : ""; }
int nes_load(int i)
{
    int r;
    if (i < 0 || i >= ncart) return 1;
    r = nes_load_file(cart_file[i]);
#ifdef __DJGPP__
    if (!r) {                                   /* a skin for this cartridge, if we drew one */
        char nm[20]; const Asset *a;
        int k;
        strcpy(nm, "skin_");
        for (k = 0; k < 11 && cart_name[i][k]; k++) {
            char c = cart_name[i][k];
            nm[5 + k] = (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        }
        nm[5 + k] = 0;
        a = dat_find(nm);
        nes_skin(a && a->pix ? a->pix : NULL, a && a->pix ? (long)a->w * a->h : 0);
    }
#endif
    return r;
}
void nes_unload(void)
{
    if (loaded && sav_path[0]) { FILE *sf = fopen(sav_path, "wb"); if (sf) { fwrite(wram, 1, sizeof wram, sf); fclose(sf); } }
    loaded = 0; sav_path[0] = 0; free(rom); rom = NULL;
}
#ifndef __DJGPP__     /* for the test harness on the build machine */
const unsigned char *nes_frame_rgb(int x, int y) { return nes_rgb + frame[y][x] * 3; }
#endif
