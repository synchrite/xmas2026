/* A small NES with an MMC3 cartridge, written for KATMAI.EXE: fast enough for a Pentium.
 *
 * It behaves like agnes (https://github.com/kgabis/agnes, MIT licence, (c) 2022 Krzysztof Gabis,
 * with the changes Wings Editor made to it), the emulator the game was written and tested in:
 * the same cycles for every instruction, the same moments for the picture interrupt and the
 * cartridge's line counter, the same pixels.  agnes steps its picture chip dot by dot; this one
 * catches the picture up a line at a time, and falls back to single dots (a port of agnes's own
 * steps) only where the program writes to the picture registers in the middle of a line.
 * tools/katmai/README.txt says how the two were compared.
 *
 * Not like the console: what agnes does not do, this does not do either (no dummy reads and
 * writes, one interrupt remembered at a time, sprite overflow without the hardware's bug).
 * Sound is made a block at a time from what the registers hold, not cycle by cycle; the sound
 * chip raises no interrupts.
 */
#include "nes.h"
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

u8 nes_ram[0x800];
u8 nes_sram[0x2000];
u8 nes_fb[NES_H * NES_PITCH];
u8 nes_pad[2];
int nes_frame_drawn;
unsigned long nes_instr;

const u8 nes_rgb[64][3] = {
    {0x7c, 0x7c, 0x7c}, {0x00, 0x00, 0xfc}, {0x00, 0x00, 0xbc}, {0x44, 0x28, 0xbc}, {0x94, 0x00, 0x84}, {0xa8, 0x00, 0x20}, {0xa8, 0x10, 0x00}, {0x88, 0x14, 0x00},
    {0x50, 0x30, 0x00}, {0x00, 0x78, 0x00}, {0x00, 0x68, 0x00}, {0x00, 0x58, 0x00}, {0x00, 0x40, 0x58}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
    {0xbc, 0xbc, 0xbc}, {0x00, 0x78, 0xf8}, {0x00, 0x58, 0xf8}, {0x68, 0x44, 0xfc}, {0xd8, 0x00, 0xcc}, {0xe4, 0x00, 0x58}, {0xf8, 0x38, 0x00}, {0xe4, 0x5c, 0x10},
    {0xac, 0x7c, 0x00}, {0x00, 0xb8, 0x00}, {0x00, 0xa8, 0x00}, {0x00, 0xa8, 0x44}, {0x00, 0x88, 0x88}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
    {0xf8, 0xf8, 0xf8}, {0x3c, 0xbc, 0xfc}, {0x68, 0x88, 0xfc}, {0x98, 0x78, 0xf8}, {0xf8, 0x78, 0xf8}, {0xf8, 0x58, 0x98}, {0xf8, 0x78, 0x58}, {0xfc, 0xa0, 0x44},
    {0xf8, 0xb8, 0x00}, {0xb8, 0xf8, 0x18}, {0x58, 0xd8, 0x54}, {0x58, 0xf8, 0x98}, {0x00, 0xe8, 0xd8}, {0x78, 0x78, 0x78}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
    {0xfc, 0xfc, 0xfc}, {0xa4, 0xe4, 0xfc}, {0xb8, 0xb8, 0xf8}, {0xd8, 0xb8, 0xf8}, {0xf8, 0xb8, 0xf8}, {0xf8, 0xa4, 0xc0}, {0xf0, 0xd0, 0xb0}, {0xfc, 0xe0, 0xa8},
    {0xf8, 0xd8, 0x78}, {0xd8, 0xf8, 0x78}, {0xb8, 0xf8, 0xb8}, {0xb8, 0xf8, 0xd8}, {0x00, 0xfc, 0xfc}, {0xf8, 0xd8, 0xf8}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
};

/* ------------------------------------------------------------------ the cartridge */
static const u8 *prg, *chr;
static u32 prg_size, chr_size;
static int prg_banks16, use_chr_ram;
static u8 chr_ram[0x2000];
enum { MIR_H, MIR_V, MIR_FOUR };
static int mirroring;
static u8 m_regs[8];
static unsigned m_reg_ix, m_prg_mode, m_chr_mode, m_irq_en, m_counter, m_reload;

/* memory as the processor sees it, in pages of 2K; a pointer is moved back by its page's address,
   so page[address >> 11][address] is the byte.  0: a register (io_read, io_write). */
static const u8 *rdp[64];
static u8 *wrp[64];
static const u8 *chrp[8];             /* the picture chip's 8K of tiles, in pages of 1K, moved back the same way */
static u16 *pk_all;                   /* every row of every tile as eight 2-bit pixels, the left one on top */
static const u16 *pkp[8];             /* ... of the 1K pages in use: [tile in the page * 8 + row] */
static const u16 *tilep[2][256];      /* ... of each tile of the two halves of the tile memory */
static u16 spread[256];               /* the bits of a byte, a gap after each */
static u16 pk_ram[0x1000];
u16 *nes_pk_space;                    /* room for pk_all: as many bytes as the cartridge has of tiles (the caller's) */
static u8 nt_ram[0x2000];             /* four screens of 1K; and 4K on, for every tile place, its palette row (0-3) */
#define NT_ROW 0x1000
static u8 *ntp[4];                    /* the four screens the chip sees */

#define BIAS(p, a) ((const u8 *)((uintptr_t)(p) - (uintptr_t)(a)))

static void map_page(int page, const u8 *r, u8 *w)
{
    rdp[page] = r ? BIAS(r, (u32)page << 11) : 0;      /* the second 32 are the first again, for a program */
    rdp[page + 32] = r ? BIAS(r, ((u32)page + 32) << 11) : 0; /* counter that has run past $FFFF */
    wrp[page] = w ? (u8 *)BIAS(w, (u32)page << 11) : 0;
    wrp[page + 32] = w ? (u8 *)BIAS(w, ((u32)page + 32) << 11) : 0;
}

/* where 8K of program at this offset is (agnes: a bank past the end of the program lands in the tiles) */
static const u8 *prg_at(u32 off)
{
    if (off + 0x2000 <= prg_size) return prg + off;
    if (chr_size) return chr + (off - prg_size) % chr_size;
    return prg + off % prg_size;
}

/* one of the four 8K windows of program */
static void map_prg(int slot, u32 off)
{
    const u8 *b = prg_at(off);
    int k;
    for (k = 0; k < 4; k++) map_page(16 + slot * 4 + k, b + k * 0x800, 0);
}

static void set_chr(void)
{
    u32 c[8];
    int i;
    if (!m_chr_mode) {
        c[0] = (m_regs[0] & 0xfe) * 1024u; c[1] = c[0] + 1024; c[2] = (m_regs[1] & 0xfe) * 1024u; c[3] = c[2] + 1024;
        c[4] = m_regs[2] * 1024u; c[5] = m_regs[3] * 1024u; c[6] = m_regs[4] * 1024u; c[7] = m_regs[5] * 1024u;
    } else {
        c[0] = m_regs[2] * 1024u; c[1] = m_regs[3] * 1024u; c[2] = m_regs[4] * 1024u; c[3] = m_regs[5] * 1024u;
        c[4] = (m_regs[0] & 0xfe) * 1024u; c[5] = c[4] + 1024; c[6] = (m_regs[1] & 0xfe) * 1024u; c[7] = c[6] + 1024;
    }
    for (i = 0; i < 8; i++) {
        u32 o = use_chr_ram ? c[i] & 0x1fff : c[i] % chr_size;
        chrp[i] = BIAS(use_chr_ram ? chr_ram + o : chr + o, (u32)i << 10);
        pkp[i] = pk_all + (o >> 1);
    }
    for (i = 0; i < 256; i++) {
        tilep[0][i] = pkp[i >> 6] + ((i & 63) << 3);
        tilep[1][i] = pkp[4 + (i >> 6)] + ((i & 63) << 3);
    }
}

static void set_prg(void)
{
    map_prg(1, m_regs[7] * 0x2000u);
    map_prg(3, (prg_banks16 - 1) * 0x4000u + 0x2000);
    map_prg(m_prg_mode ? 2 : 0, m_regs[6] * 0x2000u);
    map_prg(m_prg_mode ? 0 : 2, (prg_banks16 - 1) * 0x4000u);
}

static void set_mirroring(void)
{
    static const u8 how[3][4] = { { 0, 0, 1, 1 }, { 0, 1, 0, 1 }, { 0, 1, 2, 3 } };
    int i;
    for (i = 0; i < 4; i++) ntp[i] = nt_ram + how[mirroring][i] * 0x400;
}

/* ------------------------------------------------------------------ time
   Everything is counted in dots of the picture chip, three to a processor cycle. */
static u32 ticks;                     /* where the processor is */
static u32 ppu_ticks;                 /* how far the picture has been worked out */
static u32 stop_tick;                 /* the processor runs to here, then the picture catches up */
static u32 cyc_adj;                   /* ticks / 3 - cyc_adj: the cycles agnes counts (none for a sprite copy's wait) */

enum { INT_NONE, INT_NMI, INT_IRQ };
static unsigned c_pc, c_a, c_x, c_y, c_sp, c_fc, c_nz, c_fv, c_fi, c_fd;
static int c_int, cpu_dead, new_frame, drawing;

static void ppu_sync(void);
static u8 ppu_rd(unsigned addr);
static void ppu_wr(unsigned addr, unsigned val);

/* ------------------------------------------------------------------ the picture chip */
static u8 pal[32];
static const u8 palmap[32] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 17, 18, 19, 4, 21, 22, 23, 8, 25, 26, 27, 12, 29, 30, 31 };
static int sl, dot, odd;
static unsigned pv, pt, px, pw;
static int m_left_bg, m_left_sp, m_bg, m_sp;
static unsigned c_inc = 1, c_sptab, c_bgtab;
static int c_816, c_nmi;
static int s_vbl, s_ovf, s_hit;
static u8 ppudata_buf, last_reg, oam[256], oam_addr;
static u8 spr[8][4];                  /* the sprites of the line being drawn: y, tile, attributes, x */
static int spr_ix[8], spr_n;
static unsigned f_nt, f_at, f_at_latch, f_at_shift, f_lo, f_hi, f_lo_shift, f_hi_shift; /* agnes's fetch pipeline */
/* ... or, while whole fetches follow one another (q_on), the same two tiles the short way: their rows
   of pixels, their palette rows (the second one as fetched, not cut to two bits) and the second's number */
static unsigned q_on, q_pk0, q_pk1, q_a0, q_a1, q_t1;

/* the sprites of each line, worked out when the sprite memory has changed */
static u8 bk_n[240], bk_ovf[240], bk_ix[240][8];
static int bk_dirty = 1, bk_h;

/* four pixels at a time: [palette row][four 2-bit pixels] -> four colour numbers */
u32 nes_pal4[4][256];                 /* (these three have names the assembler file can see) */
#define pal4 nes_pal4
static int pal_dirty = 1;
u16 nes_linepk[36];                   /* the tiles of the line being drawn, for the sprites to look behind them */
#define linepk nes_linepk
u8 nes_linebuf[36 * 8];               /* ... and their pixels */
#define linebuf nes_linebuf
static u8 scratch[NES_PITCH];

static void pal_build(void)
{
    int a, b, k;
    for (a = 0; a < 4; a++)
        for (b = 0; b < 256; b++) {
            u8 c[4];
            for (k = 0; k < 4; k++) {
                int p = (b >> (6 - 2 * k)) & 3;
                c[k] = (p ? pal[a * 4 + p] : pal[0]) & 0x3f;
            }
            memcpy(&pal4[a][b], c, 4);
        }
    pal_dirty = 0;
}

static void inc_hori(void)
{
    if ((pv & 0x1f) == 31) pv = (pv & ~0x1fu) ^ 0x400;
    else pv++;
}

static void inc_vert(void)
{
    unsigned fy = pv >> 12;
    if (fy < 7) pv = (pv & ~0x7000u) | ((fy + 1) << 12);
    else {
        unsigned cy = (pv >> 5) & 0x1f;
        pv &= ~0x7000u;
        if (cy == 29) pv = (pv & ~0x3e0u) ^ 0x800;
        else if (cy == 31) pv &= ~0x3e0u;
        else pv = (pv & ~0x3e0u) | ((cy + 1) << 5);
    }
}

static void bk_build(int h)
{
    int i, l;
    memset(bk_n, 0, sizeof bk_n);
    memset(bk_ovf, 0, sizeof bk_ovf);
    for (i = 0; i < 64; i++) {
        int y0 = oam[i * 4];
        if (y0 > 0xef) continue;
        for (l = y0; l < y0 + h && l < 240; l++) {
            if (bk_n[l] < 8) bk_ix[l][bk_n[l]++] = (u8)i;
            else bk_ovf[l] = 1;
        }
    }
    bk_dirty = 0;
    bk_h = h;
}

static void eval_sprites(int y)
{
    int h = c_816 ? 16 : 8, k, n;
    if (bk_dirty || bk_h != h) bk_build(h);
    n = bk_n[y];
    for (k = 0; k < n; k++) {
        int i = bk_ix[y][k];
        memcpy(spr[k], oam + i * 4, 4);
        spr_ix[k] = i;
    }
    spr_n = n;
    if (bk_ovf[y]) s_ovf = 1;
}

/* the two bytes of a sprite's row, as agnes reads them (whatever the numbers come to) */
static int sprite_row(int k, int y, unsigned *lo, unsigned *hi)
{
    int h = c_816 ? 16 : 8, sy = y - spr[k][0] - 1;
    unsigned table = c_sptab, off;
    u8 tile = spr[k][1];
    if (spr[k][2] & 0x80) sy = h - 1 - sy;
    if (c_816) {
        table = tile & 1 ? 0x1000 : 0;
        tile &= 0xfe;
        if (sy >= 8) { tile++; sy -= 8; }
    }
    off = (u16)(table + (tile << 4) + sy);
    *lo = ppu_rd(off);
    *hi = ppu_rd((u16)(off + 8));
    return *lo || *hi;
}

/* The sprites of line y over its finished background, from x0 up to x1.  linepk[0] is the tile
   that pixel x0 - px falls in. */
static void sprites_run(int y, u8 *row, int x0, int x1)
{
    static u8 taken[256];
    int k, sx, many = spr_n > 1;
    if (many) memset(taken + x0, 0, (size_t)(x1 - x0));
    for (k = 0; k < spr_n; k++) {
        unsigned lo, hi, at = spr[k][2];
        const u8 *col = pal + 0x10 + ((at & 3) << 2);
        int xs = spr[k][3];
        if (xs >= x1 || xs + 8 <= x0) continue;
        if (!sprite_row(k, y, &lo, &hi)) continue;
        for (sx = 0; sx < 8; sx++) {
            int x = xs + sx, bit = at & 0x40 ? sx : 7 - sx, p, q;
            if (x >= x1) break;
            if (x < x0 || (x < 8 && !m_left_sp)) continue;
            p = ((lo >> bit) & 1) | (((hi >> bit) & 1) << 1);
            if (!p) continue;
            if (many) {
                if (taken[x]) continue;
                taken[x] = 1;
            }
            q = x - x0 + (int)px;
            if (m_bg && (x >= 8 || m_left_bg) && ((linepk[q >> 3] >> (14 - ((q & 7) << 1))) & 3)) {
                if (spr_ix[k] == 0 && x != 255) s_hit = 1;
                if (at & 0x20) continue;
            }
            row[x] = col[p] & 0x3f;
        }
    }
}

/* the tile the chip fetches when its address register is V: number, palette row, row of pixels */
#define TILE_AT(V, T, A, PK)                                                                               \
    do {                                                                                                   \
        const u8 *nt_ = ntp[((V) >> 10) & 3] + ((V) & 0x3ff);                                              \
        T = nt_[0];                                                                                        \
        A = nt_[NT_ROW];                                                                                   \
        PK = tilep[c_bgtab >> 12][T][((V) >> 12) & 7];                                                     \
    } while (0)
/* eight pixels: P the row of pixels, PT the four colours of its palette row, four pixels at a time */
#define PUT8(D, P, PT) do { memcpy(D, &(PT)[(P) >> 8], 4); memcpy((D) + 4, &(PT)[(P) & 0xff], 4); } while (0)

/* k tiles to the right, as the chip counts (k up to 32) */
static inline unsigned v_right(unsigned v, unsigned k)
{
    unsigned cx = (v & 31) + k;
    if (cx > 31) { cx -= 32; v ^= 0x400; }
    return (v & ~31u) | cx;
}

#define PACK(LO, HI) (spread[LO] | (spread[HI] << 1))
#define UNPACK_LO(PK) ((((PK) & 0x4000) >> 7) | (((PK) & 0x1000) >> 6) | (((PK) & 0x400) >> 5) | (((PK) & 0x100) >> 4) | (((PK) & 0x40) >> 3) | (((PK) & 0x10) >> 2) | (((PK) & 4) >> 1) | ((PK) & 1))

/* from agnes's registers to the short form: only when the eight palette entries in f_at_shift agree */
static int pipe_pack(void)
{
    if (q_on) return 1;
    if (f_at_shift != (f_at_shift & 3) * 0x5555u) return 0;
    q_pk0 = PACK(f_lo_shift >> 8, f_hi_shift >> 8);
    q_pk1 = PACK(f_lo_shift & 0xff, f_hi_shift & 0xff);
    q_a0 = f_at_shift & 3;
    q_a1 = f_at_latch & 3;            /* what is left of the fetched byte does not matter: the next fetch replaces it */
    q_t1 = f_nt;
    q_on = 2;                         /* 2: f_nt, f_at, f_lo, f_hi are still agnes's own */
    return 1;
}

static void pipe_unpack(void)
{
    if (!q_on) return;
    f_lo_shift = (UNPACK_LO(q_pk0) << 8) | UNPACK_LO(q_pk1);
    f_hi_shift = (UNPACK_LO(q_pk0 >> 1) << 8) | UNPACK_LO(q_pk1 >> 1);
    f_at_shift = (q_a0 & 3) * 0x5555u;
    f_at_latch = q_a1 & 3;
    if (q_on == 1) { f_nt = q_t1; f_at = q_a1 & 3; f_lo = f_lo_shift & 0xff; f_hi = f_hi_shift & 0xff; } /* of f_at only two bits are ever used */
    q_on = 0;
}

/* Tiles first to last - 1 of the line being put together: their numbers are at nt[first] on, their
   pixels go to linebuf, eight each, and their rows of pixels to linepk.  tp: the tiles' rows, fy: the row. */
#if defined(NES_ASM) && defined(__i386__)
void nes_tiles(const u8 *nt, const u16 *const *tp, unsigned fy, int first, int last) __asm__("_nes_tiles");   /* tiles.S */
#else
static void nes_tiles(const u8 *nt, const u16 *const *tp, unsigned fy, int first, int last)
{
    int i;
    for (i = first; i < last; i++) {
        unsigned pk = tp[nt[i]][fy];
        const u32 *pt = pal4[nt[i + NT_ROW]];
        linepk[i] = (u16)pk;
        PUT8(linebuf + i * 8, pk, pt);
    }
}
#endif

/* The background of m whole fetches, dots a to a + 8m - 1 (a is 1 more than a multiple of 8),
   when nothing is written in between.  The chip then holds two tiles already, S0 and S1, and fetches
   F1 to Fm; pixels come out of S0, S1, F1 .. F(m-1), eight each, the first one px pixels in.  With
   draw, those m + 1 tiles go to linebuf; without, only what the dots leave behind in the chip is worked out. */
static void bg_run(int a, int m, int draw)
{
    unsigned v = pv, t;
    if (draw) {
        int i = 2, end = m + 1;       /* tiles 0 and 1 are S0 and S1 */
        const u32 *pt;
        if (pal_dirty) pal_build();
        pt = pal4[q_a0 & 3];
        PUT8(linebuf, q_pk0, pt);
        pt = pal4[q_a1 & 3];
        PUT8(linebuf + 8, q_pk1, pt);
        linepk[0] = (u16)q_pk0;
        linepk[1] = (u16)q_pk1;
        while (i < end) {             /* up to the edge of this screen of tiles, then the one beside it */
            int cx = (int)(v & 31), run = 32 - cx;
            const u8 *nt = ntp[(v >> 10) & 3] + (v & 0x3e0) + cx - i;
            if (run > end - i) run = end - i;
            nes_tiles(nt, tilep[c_bgtab >> 12], (v >> 12) & 7, i, i + run);
            i += run;
            q_pk0 = linepk[i - 1];
            q_a0 = nt[i - 1 + NT_ROW];
            v = v_right(v, (unsigned)run);
        }
        if (m == 1) { q_pk0 = q_pk1; q_a0 = q_a1; }
    } else if (m > 1) {               /* straight to the last fetch but one */
        v = v_right(v, (unsigned)m - 2);
        TILE_AT(v, t, q_a0, q_pk0);
        v = v_right(v, 1);
    } else {
        q_pk0 = q_pk1;
        q_a0 = q_a1;
    }
    TILE_AT(v, q_t1, q_a1, q_pk1);    /* Fm: fetched, shown by nobody yet */
    q_on = 1;
    (void)t;
    if (a + 8 * m - 1 == 256) {
        pv = v;
        inc_vert();
    } else pv = v_right(v, 1);
}

/* The same stretch of a line that is shown: background, edge, sprites. */
static void line_run(int a, int m, u8 *row)
{
    int x0 = a - 1, n = m * 8;
    if (!row) { bg_run(a, m, 0); return; }
    if (!m_bg) {
        bg_run(a, m, 0);
        memset(row + x0, pal[0] & 0x3f, (size_t)n);
    } else {
        bg_run(a, m, 1);
        memcpy(row + x0, linebuf + px, (size_t)n);
    }
    if (x0 == 0 && m_bg && !m_left_bg) memset(row, pal[0] & 0x3f, 8);
    if (m_sp && spr_n) sprites_run(sl, row, x0, x0 + n);
    if (x0 == 0 && !m_left_bg && !m_left_sp) memset(row, 63, 8);
}

/* One pixel, as agnes makes it. */
static void emit_pixel(int d)
{
    int x = d - 1, k;
    unsigned bg = 0, sp = 0, addr = 0x3f00;
    int behind = 0, six = -1;
    u8 *row = NES_ROW(sl);
    if (x < 8 && !m_left_bg && !m_left_sp) {
        if (drawing) row[x] = 63;
        return;
    }
    if (m_bg && (m_left_bg || d >= 9)) {
        unsigned hi = (f_hi_shift >> (15 - px)) & 1, lo = (f_lo_shift >> (15 - px)) & 1;
        if (lo || hi) bg = 0x3f00 | (((f_at_shift >> (14 - (px << 1))) & 3) << 2) | (hi << 1) | lo;
    }
    if (m_sp && (m_left_sp || x >= 8))
        for (k = 0; k < spr_n; k++) {
            int sx = x - spr[k][3], bit;
            unsigned lo, hi;
            if (sx < 0 || sx >= 8) continue;
            if (!sprite_row(k, sl, &lo, &hi)) continue;
            bit = spr[k][2] & 0x40 ? sx : 7 - sx;
            lo = (lo >> bit) & 1;
            hi = (hi >> bit) & 1;
            if (lo || hi) {
                six = spr_ix[k];
                behind = (spr[k][2] & 0x20) != 0;
                sp = 0x3f10 | ((spr[k][2] & 3) << 2) | (hi << 1) | lo;
                break;
            }
        }
    if (bg && sp) {
        if (six == 0 && x != 255) s_hit = 1;
        addr = behind ? bg : sp;
    } else if (bg) addr = bg;
    else if (sp) addr = sp;
    if (drawing) {
        row[x] = ppu_rd(addr) & 0x3f;
        nes_frame_drawn = 1;
    }
}

/* Dots a to b of this line (inside 1-256 or 321-336), one at a time. */
static void slow_dots(int a, int b)
{
    int d;
    pipe_unpack();
    for (d = a; d <= b; d++) {
        if (sl < 240 && d <= 256) emit_pixel(d);
        f_lo_shift = (f_lo_shift << 1) & 0xffff;
        f_hi_shift = (f_hi_shift << 1) & 0xffff;
        f_at_shift = ((f_at_shift << 2) | (f_at_latch & 3)) & 0xffff;
        switch (d & 7) {
        case 1: f_nt = ppu_rd(0x2000 | (pv & 0x0fff)); break;
        case 3:
            f_at = ppu_rd(0x23c0 | (pv & 0x0c00) | ((pv >> 4) & 0x38) | ((pv >> 2) & 0x07));
            if (pv & 0x40) f_at >>= 4;
            if (pv & 0x02) f_at >>= 2;
            break;
        case 5: f_lo = ppu_rd(c_bgtab + (f_nt << 4) + ((pv >> 12) & 7)); break;
        case 7: f_hi = ppu_rd(c_bgtab + (f_nt << 4) + ((pv >> 12) & 7) + 8); break;
        case 0:
            f_lo_shift = (f_lo_shift & 0xff00) | f_lo;
            f_hi_shift = (f_hi_shift & 0xff00) | f_hi;
            f_at_latch = f_at & 3;
            if (d == 256) inc_vert();
            else inc_hori();
            break;
        }
    }
}

static void mmc3_clock(void)
{
    if (m_counter == 0) m_counter = m_reload;
    else if (--m_counter == 0 && m_irq_en && !c_fi) c_int = INT_IRQ;
}

/* Dots a to b of the line's fetching (inside 1-256 or 321-336): whole fetches at once where that
   can be done, single dots at the ragged ends. */
static void fetch_dots(int a, int b)
{
    while (a <= b) {
        if ((a & 7) == 1 && b - a >= 7 && pipe_pack()) {
            int m = (b - a + 1) >> 3;
            u8 *row = 0;
            if (sl < 240 && a <= 256) {
                if (drawing) { row = NES_ROW(sl); nes_frame_drawn = 1; }
                else if (m_bg && m_sp && !s_hit && spr_n && spr_ix[0] == 0) row = scratch + 8; /* sprite 0 may meet the background */
            }
            line_run(a, m, row);
            a += m * 8;
        } else {
            int e = a + 7 - ((a - 1) & 7);        /* to the end of this fetch */
            if (e > b) e = b;
            slow_dots(a, e);
            a = e + 1;
        }
    }
}

/* Dots d0 to d1 of line sl; nothing the program can change changes in between. */
static void ppu_dots(int d0, int d1)
{
    if ((m_bg | m_sp) && (sl < 240 || sl == 261)) {
        if (d0 <= 256) fetch_dots(d0 < 1 ? 1 : d0, d1 > 256 ? 256 : d1);
        if (d0 <= 257 && d1 >= 257) {
            pv = (pv & 0xfbe0) | (pt & 0x041f);
            if (sl < 240) eval_sprites(sl);
            else spr_n = 0;
        }
        if (sl == 261 && d0 <= 304 && d1 >= 280) pv = (pv & 0x841f) | (pt & 0x7be0);
        if (d1 >= 321 && d0 <= 336) fetch_dots(d0 < 321 ? 321 : d0, d1 > 336 ? 336 : d1);
        if (m_bg && m_sp) {
            int cd = c_bgtab ? 324 : 270;
            if (d0 <= cd && d1 >= cd) mmc3_clock();
        }
    }
    if (d0 <= 1 && d1 >= 1) {
        if (sl == 261) s_ovf = s_hit = s_vbl = 0;
        else if (sl == 241) {
            s_vbl = 1;
            new_frame = 1;
            if (c_nmi) c_int = INT_NMI;
        }
    }
}

#ifdef NES_PROF
unsigned long (*nes_prof_clock)(void);
unsigned long nes_prof[4];            /* clock ticks in the picture chip, in the processor (with what it calls), calls */
static void ppu_sync_(void);
static void ppu_sync(void)
{
    unsigned long t = nes_prof_clock();
    ppu_sync_();
    nes_prof[0] += nes_prof_clock() - t;
    nes_prof[2]++;
}
#define ppu_sync ppu_sync_
#endif
static void ppu_sync(void)
{
    u32 n = ticks - ppu_ticks;
    ppu_ticks = ticks;
    while (n) {
        int last = (sl == 261 && (m_bg | m_sp) && odd) ? 339 : 340;
        /* whole lines of picture, one after the other */
        while (n >= 341 && dot == 0 && sl < 240 && (m_bg | m_sp) && pipe_pack()) {
            u8 *row = 0;
            int next_plain;
            if (drawing) { row = NES_ROW(sl); nes_frame_drawn = 1; }
            else if (m_bg && m_sp && !s_hit && spr_n && spr_ix[0] == 0) row = scratch + 8; /* sprite 0 may meet the background */
            if (row) line_run(1, 32, row);
            else { pv = v_right(pv, 31); inc_vert(); }    /* the two tiles in the chip are wrong now: see below */
            pv = (pv & 0xfbe0) | (pt & 0x041f);
            eval_sprites(sl);
            n -= 341;
            sl++;
            /* the first two tiles of the next line: not worked out if that line too goes by here undrawn */
            next_plain = !drawing && n >= 341 && sl < 240 && !(m_bg && m_sp && !s_hit && spr_n && spr_ix[0] == 0);
            if (row || !next_plain) bg_run(321, 2, 0);
            else pv = v_right(pv, 2);
            if (m_bg && m_sp) mmc3_clock();
        }
        if (!n) break;
        if (dot < last) {
            u32 k = (u32)(last - dot);
            if (k > n) k = n;
            if (sl < 240 || sl == 241 || sl == 261) ppu_dots(dot + 1, dot + (int)k);
            dot += (int)k;
            n -= k;
        } else {
            dot = 0;
            n--;
            if (sl == 261) { sl = 0; odd ^= 1; }
            else sl++;
        }
    }
}

/* How many dots from where the picture is to the next thing the processor must stop for: the start
   of the vertical blank, the line counter running out, or a place where this is worked out again.
   Never too many. */
#ifdef NES_PROF
#undef ppu_sync
#endif
static u32 next_stop(void)
{
    u32 d;
    if (sl < 241 || (sl == 241 && dot < 1)) {
        d = (u32)((241 - sl) * 341 + 1 - dot);
        if (m_irq_en && m_bg && m_sp && sl < 240) {
            int cd = c_bgtab ? 324 : 270;
            int k = m_counter ? (int)m_counter : (m_reload ? (int)m_reload + 1 : 0); /* clocks until it runs out */
            if (k) {
                int line = sl + k - (dot < cd ? 1 : 0);
                if (line < 240) d = (u32)((line - sl) * 341 + cd - dot);
            }
        }
        return d;
    }
    if (sl < 261) return (u32)((261 - sl) * 341 - dot);
    if (m_irq_en && m_bg && m_sp) {   /* the line before the picture clocks the counter too */
        int cd = c_bgtab ? 324 : 270;
        if (dot < cd) return (u32)(cd - dot);
    }
    return dot < 339 ? (u32)(339 - dot) : 1;
}

static u8 ppu_rd(unsigned addr)
{
    addr &= 0x3fff;
    if (addr >= 0x3f00) return pal[palmap[addr & 0x1f]];
    if (addr < 0x2000) return chrp[addr >> 10][addr];
    return ntp[(addr >> 10) & 3][addr & 0x3ff];
}

static void ppu_wr(unsigned addr, unsigned val)
{
    addr &= 0x3fff;
    if (addr >= 0x3f00) {
        pal[palmap[addr & 0x1f]] = (u8)val;
        pal_dirty = 1;
    } else if (addr < 0x2000) {
        if (use_chr_ram) {
            u8 *b = (u8 *)chrp[addr >> 10] + addr;
            u32 o = (u32)(b - chr_ram) & ~8u;       /* the row's first byte; its second is 8 on */
            *b = (u8)val;
            pk_all[((o >> 4) << 3) + (o & 7)] = (u16)PACK(chr_ram[o], chr_ram[o + 8]);
        }
    } else {
        u8 *nt = ntp[(addr >> 10) & 3];
        unsigned o = addr & 0x3ff;
        nt[o] = (u8)val;
        if (o >= 0x3c0) {             /* a palette byte: the rows of its sixteen tile places */
            u8 *r = nt + NT_ROW + (((o >> 3) & 7) << 7) + ((o & 7) << 2);
            int i;
            for (i = 0; i < 4; i++, r += 32) {
                unsigned q = val >> ((i & 2) << 1);
                r[0] = r[1] = (u8)(q & 3);
                r[2] = r[3] = (u8)((q >> 2) & 3);
            }
        }
    }
}

/* ------------------------------------------------------------------ sound: the registers */
static const u8 LENGTH_TABLE[32] = { 10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30 };
static const u16 NOISE_PERIOD[16] = { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 };
static const u16 DMC_RATE[16] = { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 };
typedef struct {
    u8 enabled, halt, constant, env_start, sweep_enabled, sweep_negate, sweep_reload;
    u8 duty, volume, env_divider, env_decay, sweep_period, sweep_shift, sweep_divider, length;
    u16 period;
    u32 phase;
} pulse_t;
static pulse_t pulse[2];
static struct { u8 enabled, control, reload_flag, linear_reload, linear, length; u16 period; u32 phase; } tri;
static struct { u8 enabled, halt, constant, env_start, mode, volume, env_divider, env_decay, length; u16 period, shift; u32 acc; } noise;
static struct { u8 enabled, loop, silence, buffer_full, level, shift, bits, buffer; u16 period, sample_addr, sample_len, addr, remaining; u32 acc; } dmc;
static u8 five_step;
static u32 frame_acc, cps = 81u << 16; /* processor cycles in a sample, 16.16 */
static int32_t dc;

static void env_clock(u8 *start, u8 *divider, u8 *decay, u8 period, u8 loop)
{
    if (*start) { *start = 0; *decay = 15; *divider = period; }
    else if (*divider == 0) {
        *divider = period;
        if (*decay > 0) (*decay)--;
        else if (loop) *decay = 15;
    } else (*divider)--;
}

static unsigned sweep_target(const pulse_t *p, int ch)
{
    unsigned change = p->period >> p->sweep_shift;
    if (p->sweep_negate) {
        int t = (int)p->period - (int)change - (ch == 0 ? 1 : 0);
        return (unsigned)(t < 0 ? 0 : t);
    }
    return p->period + change;
}

static int pulse_muted(const pulse_t *p, int ch) { return p->period < 8 || (!p->sweep_negate && sweep_target(p, ch) > 0x7ff); }

static void quarter_frame(void)
{
    int i;
    for (i = 0; i < 2; i++) env_clock(&pulse[i].env_start, &pulse[i].env_divider, &pulse[i].env_decay, pulse[i].volume, pulse[i].halt);
    env_clock(&noise.env_start, &noise.env_divider, &noise.env_decay, noise.volume, noise.halt);
    if (tri.reload_flag) tri.linear = tri.linear_reload;
    else if (tri.linear > 0) tri.linear--;
    if (!tri.control) tri.reload_flag = 0;
}

static void half_frame(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        pulse_t *p = &pulse[i];
        if (!p->halt && p->length > 0) p->length--;
        if (p->sweep_divider == 0 && p->sweep_enabled && p->sweep_shift > 0 && !pulse_muted(p, i)) p->period = (u16)sweep_target(p, i);
        if (p->sweep_divider == 0 || p->sweep_reload) { p->sweep_divider = p->sweep_period; p->sweep_reload = 0; }
        else p->sweep_divider--;
    }
    if (!tri.control && tri.length > 0) tri.length--;
    if (!noise.halt && noise.length > 0) noise.length--;
}

static void apu_write(unsigned addr, unsigned val)
{
    if (addr <= 0x4007) {
        pulse_t *p = &pulse[(addr >> 2) & 1];
        switch (addr & 3) {
        case 0: p->duty = val >> 6; p->halt = (val & 0x20) != 0; p->constant = (val & 0x10) != 0; p->volume = val & 0x0f; break;
        case 1: p->sweep_enabled = (val & 0x80) != 0; p->sweep_period = (val >> 4) & 7; p->sweep_negate = (val & 0x08) != 0; p->sweep_shift = val & 7; p->sweep_reload = 1; break;
        case 2: p->period = (p->period & 0x700) | val; break;
        case 3:
            p->period = (u16)((p->period & 0xff) | ((val & 7) << 8));
            if (p->enabled) p->length = LENGTH_TABLE[val >> 3];
            p->phase = 0;
            p->env_start = 1;
            break;
        }
        return;
    }
    switch (addr) {
    case 0x4008: tri.control = (val & 0x80) != 0; tri.linear_reload = val & 0x7f; break;
    case 0x400a: tri.period = (tri.period & 0x700) | val; break;
    case 0x400b:
        tri.period = (u16)((tri.period & 0xff) | ((val & 7) << 8));
        if (tri.enabled) tri.length = LENGTH_TABLE[val >> 3];
        tri.reload_flag = 1;
        break;
    case 0x400c: noise.halt = (val & 0x20) != 0; noise.constant = (val & 0x10) != 0; noise.volume = val & 0x0f; break;
    case 0x400e: noise.mode = (val & 0x80) != 0; noise.period = NOISE_PERIOD[val & 0x0f]; break;
    case 0x400f:
        if (noise.enabled) noise.length = LENGTH_TABLE[val >> 3];
        noise.env_start = 1;
        break;
    case 0x4010: dmc.loop = (val & 0x40) != 0; dmc.period = DMC_RATE[val & 0x0f]; break;
    case 0x4011: dmc.level = val & 0x7f; break;
    case 0x4012: dmc.sample_addr = (u16)(0xc000 + val * 64); break;
    case 0x4013: dmc.sample_len = (u16)(val * 16 + 1); break;
    case 0x4015:
        pulse[0].enabled = (val & 1) != 0; pulse[1].enabled = (val & 2) != 0;
        tri.enabled = (val & 4) != 0; noise.enabled = (val & 8) != 0; dmc.enabled = (val & 16) != 0;
        if (!pulse[0].enabled) pulse[0].length = 0;
        if (!pulse[1].enabled) pulse[1].length = 0;
        if (!tri.enabled) tri.length = 0;
        if (!noise.enabled) noise.length = 0;
        if (!dmc.enabled) dmc.remaining = 0;
        else if (dmc.remaining == 0) { dmc.addr = dmc.sample_addr; dmc.remaining = dmc.sample_len; }
        break;
    case 0x4017:
        five_step = (val & 0x80) != 0;
        frame_acc = 0;
        if (five_step) { quarter_frame(); half_frame(); }
        break;
    }
}

static unsigned apu_status(void)
{
    return (pulse[0].length ? 1u : 0) | (pulse[1].length ? 2u : 0) | (tri.length ? 4u : 0) | (noise.length ? 8u : 0) | (dmc.remaining ? 16u : 0);
}

/* ------------------------------------------------------------------ registers, as the processor reaches them */
static u8 pad_shift[2];
static int pad_latch;

static unsigned io_read(unsigned addr)
{
    addr &= 0xffff;
    if (addr < 0x2000) return nes_ram[addr & 0x7ff];
    if (addr < 0x4000) {
        unsigned res = 0;
        switch (addr & 7) {
        case 2:
            ppu_sync();
            res = (last_reg & 0x1f) | (s_ovf << 5) | (s_hit << 6) | (s_vbl << 7);
            s_vbl = 0;
            pw = 0;
            break;
        case 4: res = oam[oam_addr]; break;
        case 7:
            ppu_sync();
            if (pv < 0x3f00) { res = ppudata_buf; ppudata_buf = ppu_rd(pv); }
            else { res = ppu_rd(pv); ppudata_buf = ppu_rd(pv - 0x1000); }
            pv = (pv + c_inc) & 0xffff;
            break;
        }
        return res;
    }
    if (addr == 0x4015) return apu_status();
    if (addr == 0x4016 || addr == 0x4017) {
        int c = addr & 1;
        unsigned res;
        if (pad_latch) pad_shift[c] = nes_pad[c];
        res = pad_shift[c] & 1;
        pad_shift[c] >>= 1;
        return res;
    }
    if (addr >= 0x6000) return rdp[addr >> 11][addr];
    return 0;
}

#define RD(ad) rd8(ad)
static inline unsigned rd8(unsigned ad)
{
    const u8 *p = rdp[ad >> 11];
    return p ? p[ad] : io_read(ad);
}

static void mapper_write(unsigned addr, unsigned val)
{
    switch (addr & 0xe001) {
    case 0x8000:
        m_reg_ix = val & 7;
        if ((val >> 7) != m_chr_mode) { ppu_sync(); m_chr_mode = val >> 7; set_chr(); }
        if (((val >> 6) & 1) != m_prg_mode) { m_prg_mode = (val >> 6) & 1; set_prg(); }
        break;
    case 0x8001:
        if (m_regs[m_reg_ix] == val) break;
        if (m_reg_ix < 6) {           /* tiles change: the picture so far is drawn with the old ones */
            ppu_sync();
            m_regs[m_reg_ix] = (u8)val;
            set_chr();
        } else {
            m_regs[m_reg_ix] = (u8)val;
            if (m_reg_ix == 7) map_prg(1, val * 0x2000u);
            else map_prg(m_prg_mode ? 2 : 0, val * 0x2000u);
        }
        break;
    case 0xa000:
        if (mirroring != MIR_FOUR && mirroring != ((val & 1) ? MIR_H : MIR_V)) {
            ppu_sync();
            mirroring = (val & 1) ? MIR_H : MIR_V;
            set_mirroring();
        }
        break;
    case 0xa001: break;
    case 0xc000: ppu_sync(); m_reload = val; stop_tick = ticks; break;
    case 0xc001: ppu_sync(); m_counter = 0; stop_tick = ticks; break;
    case 0xe000: ppu_sync(); m_irq_en = 0; break;
    case 0xe001: ppu_sync(); m_irq_en = 1; stop_tick = ticks; break;
    }
}

static void io_write(unsigned addr, unsigned val)
{
    int i;
    addr &= 0xffff;
    val &= 0xff;
    if (addr < 0x2000) { nes_ram[addr & 0x7ff] = (u8)val; return; }
    if (addr < 0x4000 || addr == 0x4014) {
        ppu_sync();
        last_reg = (u8)val;
        switch (addr == 0x4014 ? 8 : addr & 7) {
        case 0:
            c_inc = val & 4 ? 32 : 1;
            c_sptab = val & 8 ? 0x1000 : 0;
            c_bgtab = val & 0x10 ? 0x1000 : 0;
            c_816 = (val >> 5) & 1;
            c_nmi = (val >> 7) & 1;
            pt = (pt & 0xf3ff) | ((val & 3) << 10);
            stop_tick = ticks;
            break;
        case 1:
            m_left_bg = (val >> 1) & 1; m_left_sp = (val >> 2) & 1; m_bg = (val >> 3) & 1; m_sp = (val >> 4) & 1;
            stop_tick = ticks;
            break;
        case 3: oam_addr = (u8)val; break;
        case 4: oam[oam_addr++] = (u8)val; bk_dirty = 1; break;
        case 5:
            if (pw) { pt = (pt & 0x8fff) | ((val & 7) << 12); pt = (pt & 0xfc1f) | ((val >> 3) << 5); pw = 0; }
            else { pt = (pt & 0xffe0) | (val >> 3); px = val & 7; pw = 1; }
            break;
        case 6:
            if (pw) { pt = (pt & 0xff00) | val; pv = pt; pw = 0; }
            else { pt = ((pt & 0xc0ff) | ((val & 0x3f) << 8)) & 0xbfff; pw = 1; }
            break;
        case 7: ppu_wr(pv, val); pv = (pv + c_inc) & 0xffff; break;
        case 8:
            for (i = 0; i < 256; i++) oam[oam_addr++] = (u8)rd8((val << 8) | i);
            bk_dirty = 1;
            {   /* the processor stands still for 513 cycles, 514 from an odd one */
                u32 wait = ((ticks / 3 - cyc_adj) & 1) ? 514 : 513;
                ticks += wait * 3;
                cyc_adj += wait;
            }
            break;
        }
        return;
    }
    if (addr == 0x4016) {
        pad_latch = val & 1;
        if (pad_latch) { pad_shift[0] = nes_pad[0]; pad_shift[1] = nes_pad[1]; }
        return;
    }
    if (addr < 0x4018) { apu_write(addr, val); return; }
    if (addr >= 0x8000) mapper_write(addr, val);
}


/* ------------------------------------------------------------------ the processor */
#define fi c_fi
#define fd c_fd
#define FLAGS() (fc | ((nz & 0xff) ? 0 : 2) | (fi << 2) | (fd << 3) | (fv ? 0x40 : 0) | ((nz & 0x180) ? 0x80 : 0))
#define SETFLAGS(t) do { fc = (t) & 1; fi = ((t) >> 2) & 1; fd = ((t) >> 3) & 1; fv = (t) & 0x40; nz = (((t) & 0x80) << 1) | (((t) & 2) ? 0 : 1); } while (0)
#define PUSH(v) do { nes_ram[0x100 + sp] = (u8)(v); sp = (sp - 1) & 0xff; } while (0)
#define POP() (sp = (sp + 1) & 0xff, (unsigned)nes_ram[0x100 + sp])

/* A program waiting for the picture interrupt reads one byte of memory and branches back, over and
   over.  Once a round has changed nothing, the rounds up to the next stop are only counted.
   Gives the dots to add; `branch` is what the branch itself takes. */
static u32 idle_rounds(unsigned to, unsigned len, unsigned a, unsigned x, unsigned y, unsigned nz, u32 branch)
{
    unsigned op = rd8(to), ad, v, r;
    u32 after = ticks + branch, round;
    if (len == 2) { ad = rd8(to + 1); round = branch + 9; op ^= 0x08; }      /* A5 A6 A4 -> AD AE AC */
    else { ad = rd8(to + 1) | rd8(to + 2) << 8; round = branch + 12; }
    if (ad >= 0x2000) return 0;
    if (op != 0xad && op != 0xae && op != 0xac) return 0;
    r = op == 0xad ? a : op == 0xae ? x : y;
    v = nes_ram[ad & 0x7ff];
    if (r != v || nz != v) return 0;
    if (stop_tick <= after + round) return 0;
    return (stop_tick - after - 1) / round * round;
}
#define IDLE(to, br) do { unsigned d_ = pc - (to); if (d_ == 2 || d_ == 3) ticks += idle_rounds(to, d_, a, x, y, nz, br); } while (0)

/* The program is read through `code`, a pointer moved back so that code[pc] is the byte at pc.
   It holds for one stretch of memory that lies in one piece here: 2K of the console's memory, the
   cartridge's memory, or one 8K window of program.  Leaving the stretch, or an instruction that
   would hang over its end, or a write to a register (which may bring another bank in) makes it be
   looked up again. */
static void cpu_run(void)
{
    unsigned pc = c_pc, a = c_a, x = c_x, y = c_y, sp = c_sp, fc = c_fc, nz = c_nz, fv = c_fv;
    unsigned ad, v, t, cyc, lo = 0, len = 0;
    const u8 *code = 0;
    u8 odd3[4];
    int entered = 0;
#define OP1 code[pc + 1]
#define OP2 code[pc + 2]
#undef RD
#undef WR
#define RD(ad) rd8(ad)
#define WR(ad, v) do { unsigned ad_ = (ad); u8 *p_ = wrp[ad_ >> 11]; if (p_) p_[ad_] = (u8)(v); else { io_write(ad_, v); len = 0; } } while (0)
    if (c_int) {
        PUSH(pc >> 8);
        PUSH(pc & 0xff);
        PUSH(FLAGS() | 0x20);
        pc = c_int == INT_NMI ? 0xfffa : 0xfffe;
        pc = rd8(pc) | rd8(pc + 1) << 8;
        fi = 1;
        c_int = INT_NONE;
        entered = 1;                  /* agnes runs the first instruction in the same step: nothing in between, */
        stop_tick = 0;                /* its 7 cycles counted afterwards */
    }
    do {
        if (pc - lo >= len) {
            unsigned page;
            pc &= 0xffff;
            page = pc >> 11;
            if (page < 4) { lo = page << 11; len = 0x7fe; }
            else if (page >= 12) { lo = pc & 0xe000; len = 0x1ffe; }
            else { lo = 0; len = 0; }
            if (pc - lo < len) code = rdp[page];
            else {                    /* in the registers, or over the end of a stretch: byte by byte */
                odd3[0] = (u8)rd8(pc); odd3[1] = (u8)rd8((pc + 1) & 0xffff); odd3[2] = (u8)rd8((pc + 2) & 0xffff);
                code = BIAS(odd3, pc);
                len = 0;
            }
        }
#ifdef NES_COUNT
        nes_instr++;
#endif
        switch (code[pc]) {
#include "cpu_ops.h"
        default: cpu_dead = 1; goto out;
        }
    } while (ticks < stop_tick);
out:
    if (entered) ticks += 21;
    c_pc = pc & 0xffff; c_a = a; c_x = x; c_y = y; c_sp = sp; c_fc = fc; c_nz = nz; c_fv = fv;
    (void)cyc; (void)v; (void)ad; (void)t;
}
#undef fi
#undef fd

/* ------------------------------------------------------------------ the whole machine */
const char *nes_load(const u8 *file, long size)
{
    long off = 16;
    int i, mapper;
    if (size < 16 || memcmp(file, "NES\x1a", 4)) return "not an iNES file";
    if (file[6] & 4) off += 512;
    mapper = (file[6] >> 4) | (file[7] & 0xf0);
    if ((file[7] & 0x0c) != 0x08 && (file[12] || file[13] || file[14] || file[15])) mapper &= 0x0f;
    if (mapper != 4) return "only cartridges of type 4 (MMC3) are played";
    prg_banks16 = file[4];
    prg_size = (u32)file[4] * 0x4000;
    chr_size = (u32)file[5] * 0x2000;
    if (!prg_size || off + (long)prg_size + (long)chr_size > size) return "the file is shorter than its header says";
    prg = file + off;
    chr = prg + prg_size;
    use_chr_ram = chr_size == 0;
    mirroring = file[6] & 8 ? MIR_FOUR : file[6] & 1 ? MIR_V : MIR_H;

    memset(nes_ram, 0xff, sizeof nes_ram);
    memset(nes_sram, 0, sizeof nes_sram);
    memset(chr_ram, 0, sizeof chr_ram);
    memset(nt_ram, 0, sizeof nt_ram);
    memset(pal, 0, sizeof pal);
    memset(oam, 0, sizeof oam);
    for (i = 0; i < 256; i++) {
        int b;
        spread[i] = 0;
        for (b = 0; b < 8; b++) spread[i] |= (u16)(((i >> b) & 1) << (2 * b));
    }
    if (use_chr_ram) {
        pk_all = pk_ram;
        memset(pk_ram, 0, sizeof pk_ram);
    } else {
        u32 o;
        if (!nes_pk_space) return "no room for the tiles";
        pk_all = nes_pk_space;
        for (o = 0; o < chr_size; o += 16)
            for (i = 0; i < 8; i++) pk_all[(o >> 1) + i] = (u16)PACK(chr[o + i], chr[o + i + 8]);
    }
    for (i = 0; i < 4; i++) map_page(i, nes_ram, nes_ram);
    for (i = 4; i < 12; i++) map_page(i, 0, 0);
    for (i = 0; i < 4; i++) map_page(12 + i, nes_sram + i * 0x800, nes_sram + i * 0x800);
    {
        static const u8 start[8] = { 0, 2, 4, 5, 6, 7, 0, 1 };
        memcpy(m_regs, start, 8);
    }
    m_reg_ix = m_prg_mode = m_chr_mode = m_irq_en = m_counter = m_reload = 0;
    set_chr();
    set_prg();
    set_mirroring();

    ticks = ppu_ticks = stop_tick = cyc_adj = 0;
    sl = dot = odd = 0;
    pv = pt = px = pw = 0;
    m_left_bg = m_left_sp = m_bg = m_sp = 0;
    c_inc = 1; c_sptab = c_bgtab = 0; c_816 = c_nmi = 0;
    s_vbl = s_ovf = s_hit = 0;
    ppudata_buf = last_reg = oam_addr = 0;
    spr_n = 0;
    f_nt = f_at = f_at_latch = f_at_shift = f_lo = f_hi = f_lo_shift = f_hi_shift = 0;
    q_on = 0;
    bk_dirty = pal_dirty = 1;
    pad_latch = 0; pad_shift[0] = pad_shift[1] = 0;

    memset(pulse, 0, sizeof pulse);
    memset(&tri, 0, sizeof tri);
    memset(&noise, 0, sizeof noise);
    memset(&dmc, 0, sizeof dmc);
    noise.shift = 1; noise.period = NOISE_PERIOD[0];
    dmc.period = DMC_RATE[0]; dmc.bits = 8; dmc.silence = 1;
    five_step = 0; frame_acc = 0; dc = 0;

    c_a = c_x = c_y = 0;
    c_sp = 0xfd;
    c_fc = 0; c_nz = 1; c_fv = 0; c_fi = 1; c_fd = 0;
    c_int = INT_NONE; cpu_dead = 0; new_frame = 0;
    c_pc = rd8(0xfffc) | rd8(0xfffd) << 8;
    return 0;
}

int nes_frame(int draw)
{
    if (cpu_dead) return 0;
    cyc_adj -= ticks / 3;             /* the clocks start again from 0 (they are equal here) */
    ticks = ppu_ticks = 0;
    drawing = draw;
    nes_frame_drawn = 0;
    new_frame = 0;
    while (!new_frame) {
        stop_tick = ppu_ticks + next_stop();
#ifdef NES_PROF
        { unsigned long t = nes_prof_clock(); cpu_run(); nes_prof[1] += nes_prof_clock() - t; nes_prof[3]++; }
#else
        cpu_run();
#endif
        if (cpu_dead) return 0;
        ppu_sync();
    }
    return 1;
}

/* ------------------------------------------------------------------ sound: the samples
   Each voice is stepped by the time of one sample; the pulse waves are looked at four times in a
   sample to take the edge off the highest notes. */
void nes_audio_rate(int hz)
{
    if (hz < 4000) hz = 4000;
    cps = (u32)(1789773.0 * 65536.0 / hz + 0.5);
}

static void dmc_step(void)
{
    if (!dmc.buffer_full && dmc.remaining > 0) {
        dmc.buffer = (u8)rd8(dmc.addr);
        dmc.buffer_full = 1;
        dmc.addr = (u16)(dmc.addr == 0xffff ? 0x8000 : dmc.addr + 1);
        if (--dmc.remaining == 0 && dmc.loop) { dmc.addr = dmc.sample_addr; dmc.remaining = dmc.sample_len; }
    }
    if (!dmc.silence) {
        if (dmc.shift & 1) { if (dmc.level <= 125) dmc.level += 2; }
        else if (dmc.level >= 2) dmc.level -= 2;
        dmc.shift >>= 1;
    }
    if (--dmc.bits == 0) {
        dmc.bits = 8;
        if (dmc.buffer_full) { dmc.silence = 0; dmc.shift = dmc.buffer; dmc.buffer_full = 0; }
        else dmc.silence = 1;
    }
}

void nes_audio(u8 *out, int n)
{
    /* where in its eight steps a pulse wave goes high, and for how long, in turns of 2^32 */
    static const u32 HIGH_AT[4] = { 0x20000000u, 0x20000000u, 0x20000000u, 0x60000000u };
    static const u32 HIGH_FOR[4] = { 0x20000000u, 0x40000000u, 0x80000000u, 0xc0000000u };
    static const u8 TRI[32] = { 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    static u8 step;
    while (n > 0) {
        /* everything that stays the same until the envelopes are next looked at, a quarter of the chip's frame on */
        u32 ph0 = pulse[0].phase, ph1 = pulse[1].phase, pht = tri.phase, inc0, inc1, tinc, at0, at1, for0, for1;
        u32 left = ((7457u << 16) - frame_acc + cps - 1) / cps, npd = (u32)noise.period << 16, dpd = (u32)dmc.period << 16;
        int32_t v0, v1, nv, mix;
        int m = n, i, dmc_busy = dmc.remaining || dmc.buffer_full || !dmc.silence;
        pulse_t *p = &pulse[0];
        if (left < 1) left = 1;
        if ((u32)m > left) m = (int)left;
        /* the usual straight-line mix: pulses .00752, triangle .00851, noise .00494, samples .00335 of full scale;
           here times 46600, so that the sum shifted down by 7 fits a byte with room to spare; a pulse is looked at
           twice in a sample (the edge off the highest notes), so its volume counts half each time */
        v0 = (p->length == 0 || pulse_muted(p, 0)) ? 0 : (p->constant ? p->volume : p->env_decay) * 175;
        inc0 = (u32)((((uint64_t)cps << 16) / (16u * (p->period + 1u))) >> 1);
        at0 = HIGH_AT[p->duty]; for0 = HIGH_FOR[p->duty];
        p = &pulse[1];
        v1 = (p->length == 0 || pulse_muted(p, 1)) ? 0 : (p->constant ? p->volume : p->env_decay) * 175;
        inc1 = (u32)((((uint64_t)cps << 16) / (16u * (p->period + 1u))) >> 1);
        at1 = HIGH_AT[p->duty]; for1 = HIGH_FOR[p->duty];
        tinc = (tri.length > 0 && tri.linear > 0 && tri.period >= 2) ? (u32)(((uint64_t)cps << 16) / (32u * (tri.period + 1u))) : 0;
        nv = noise.length > 0 ? (noise.constant ? noise.volume : noise.env_decay) * 230 : 0;
        for (i = 0; i < m; i++) {
            mix = TRI[pht >> 27] * 397 + dmc.level * 156;
            pht += tinc;
            if (v0) {
                ph0 += inc0; if (ph0 - at0 < for0) mix += v0;
                ph0 += inc0; if (ph0 - at0 < for0) mix += v0;
            }
            if (v1) {
                ph1 += inc1; if (ph1 - at1 < for1) mix += v1;
                ph1 += inc1; if (ph1 - at1 < for1) mix += v1;
            }
            if (nv) {
                int k = 4;            /* hiss far above what a sample can carry: four steps of it are as good as forty */
                noise.acc += cps;
                while (noise.acc >= npd && k--) {
                    unsigned fb = (noise.shift & 1) ^ ((noise.shift >> (noise.mode ? 6 : 1)) & 1);
                    noise.acc -= npd;
                    noise.shift = (u16)((noise.shift >> 1) | (fb << 14));
                }
                if (noise.acc >= npd) noise.acc %= npd;
                if (!(noise.shift & 1)) mix += nv;
            }
            if (dmc_busy) {
                dmc.acc += cps;
                while (dmc.acc >= dpd) { dmc.acc -= dpd; dmc_step(); }
            }
            dc += mix - (dc >> 8);    /* what stays the same is taken away */
            mix = ((mix - (dc >> 8)) >> 7) + 128;
            *out++ = (u8)(mix < 0 ? 0 : mix > 255 ? 255 : mix);
        }
        pulse[0].phase = ph0; pulse[1].phase = ph1; tri.phase = pht;
        n -= m;
        frame_acc += (u32)m * cps;
        if (frame_acc >= (7457u << 16)) {
            frame_acc -= 7457u << 16;
            step = (step + 1) & 3;
            quarter_frame();
            if (!(step & 1)) half_frame();
        }
    }
}

#ifdef NES_TEST
/* for the comparison with agnes (test/compare.c) */
void nes_test_set(unsigned pc, unsigned a, unsigned x, unsigned y, unsigned sp, unsigned flags)
{
    unsigned fc, nz, fv, fi, fd;
    SETFLAGS(flags);
    c_pc = pc; c_a = a; c_x = x; c_y = y; c_sp = sp; c_fc = fc; c_nz = nz; c_fv = fv; c_fi = fi; c_fd = fd;
    ticks = ppu_ticks = 0;
    c_int = INT_NONE;
    cpu_dead = 0;
}
int nes_test_step(unsigned *pc, unsigned *a, unsigned *x, unsigned *y, unsigned *sp, unsigned *flags)
{
    u32 t0 = ticks;
    unsigned fc, nz, fv, fi, fd;
    stop_tick = ticks + 1;
    cpu_run();
    fc = c_fc; nz = c_nz; fv = c_fv; fi = c_fi; fd = c_fd;
    *pc = c_pc; *a = c_a; *x = c_x; *y = c_y; *sp = c_sp; *flags = FLAGS();
    ppu_sync();
    return cpu_dead ? 0 : (int)((ticks - t0) / 3);
}
void nes_test_state(int *line, int *d, unsigned *v, unsigned *counter, unsigned *pipe)
{
    *line = sl; *d = dot; *v = pv; *counter = m_counter;
    pipe_unpack();
    pipe[0] = f_lo_shift; pipe[1] = f_hi_shift; pipe[2] = f_at_shift; pipe[3] = f_at_latch;
    pipe_pack();
}
#endif
