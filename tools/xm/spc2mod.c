/* spc2mod: an SNES music dump (.spc) to a module (.mod) the tape deck's player can play.
 *
 *   zig cc -O2 tools/xm/spc2mod.c -o build/spc2mod.exe
 *   build/spc2mod song.spc song.mod [--from S] [--secs N] [--period N] [--row MS] [--volstep N] [-v]
 *
 * An .spc file is a snapshot of the SNES sound unit: its 64 KB of memory (the game's sound
 * driver, the song data and the samples) and its registers, taken while a song starts.  The
 * song data is in a different format for every driver, so this does not read it.  It runs the
 * snapshot instead: a SPC700 processor core executes the driver, and every write to the sound
 * chip (key on, key off, pitch, volume, envelope, sample number) is followed.  What the chip
 * was told to play is then written out as tracker rows:
 *
 *   --dump FILE also writes the key-ons (time, voice, sample, playing rate, volumes) and every
 *   voice's level per row as text.
 *
 *   samples   decoded from the chip's BRR format, resampled so that the notes each one plays
 *             sit where a module's pitch steps are fine (--period, default 300), 8 bit
 *   notes     one per key on, as a raw period (the deck's player and OpenMPT take any period)
 *   volume    the chip's envelope (ADSR or GAIN) times the voice volume, sampled once a row and
 *             written as volume commands: a module has no envelopes
 *   pitch     glides and bends over a third of a semitone become tone-portamento rows
 *   time      the largest grid the key-on times all sit on is found and cut into rows of
 *             35 ms or less; failing that, 20 ms rows (--row sets it by hand)
 *   stereo    a module's channels are hard left or right: voices go to the side they lean to
 *
 * Not carried over: echo, pitch modulation, vibrato finer than a third of a semitone.  Noise
 * voices play a noise sample.  A .smc file is a whole game cartridge, not a song: it has to be
 * played in an emulator and the song saved as .spc (or a ready-made .spc set used).
 *
 * The music in an .spc belongs to the game's publisher.  Converted modules are for the owner's
 * own floppy (gift/), like the other modules: never the repository's web pages. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef unsigned char u8;
typedef unsigned short u16;

/* ------------------------------------------------------------------ the sound unit ---- */
static u8 ram[65536], dsp[128], inport[4];
static u16 pc;
static u8 A, X, Y, SP, PSW, dspaddr;
static int halted;
static int tm_en[3], tm_cnt[3], tm_out[3], tm_target[3], t01, t2, dspc;
enum { FC = 1, FZ = 2, FI = 4, FH = 8, FB = 16, FP = 32, FV = 64, FN = 128 };

typedef struct { int on, mode, env; double pos; int slen, lstart; } Voice;
static Voice vo[8];
static unsigned long scount;            /* chip samples made (32000 a second) */
static u8 endx;
typedef struct { u16 env, pitch; signed char vl, vr; u8 srcn, fl; } Snap;      /* a voice every 2 ms */
static Snap *snaps;
static long nsnap, capsnap;
typedef struct { unsigned long s; int v; } Kon;
static Kon *kons;
static long nkon, capkon;

static void brr_scan(int src, int *len, int *lstart)
{
    int dir = dsp[0x5D] << 8, start = ram[(dir + src * 4) & 0xFFFF] | (ram[(dir + src * 4 + 1) & 0xFFFF] << 8);
    int loop = ram[(dir + src * 4 + 2) & 0xFFFF] | (ram[(dir + src * 4 + 3) & 0xFFFF] << 8);
    int p = start, n = 0, blocks = 0;
    *lstart = -1;
    for (;;) {
        u8 h = ram[p & 0xFFFF];
        n += 16; blocks++;
        if (h & 1) { if ((h & 2) && loop >= start && loop < start + blocks * 9) *lstart = (loop - start) / 9 * 16; break; }
        p += 9;
        if (blocks > 7281) break;
    }
    *len = n;
}

static u8 dsp_read(u8 r)
{
    r &= 0x7F;
    if (r == 0x7C) return endx;
    if ((r & 15) == 8) return (u8)(vo[r >> 4].env >> 4);
    if ((r & 15) == 9) return 0;
    return dsp[r];
}
static void dsp_write(u8 r, u8 v)
{
    int i;
    if (r == 0x7C) { endx = 0; return; }
    dsp[r] = v;
    if (r == 0x4C)
        for (i = 0; i < 8; i++) if ((v >> i) & 1) {
            Voice *q = &vo[i];
            q->on = 1; q->mode = 1; q->env = 0; q->pos = 0;
            brr_scan(dsp[i * 16 + 4], &q->slen, &q->lstart);
            endx &= ~(1 << i);
            if (nkon == capkon) { capkon = capkon ? capkon * 2 : 4096; kons = realloc(kons, capkon * sizeof *kons); }
            kons[nkon].s = scount; kons[nkon].v = i; nkon++;
        }
}
static void dsp_sample(void)
{
    static const int rate_p[32] = {0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
                                   64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};
    int v;
#define TICK(r) ((r) && scount % rate_p[r] == 0)
    for (v = 0; v < 8; v++) {
        Voice *q = &vo[v];
        int a1 = dsp[v * 16 + 5], a2 = dsp[v * 16 + 6], g = dsp[v * 16 + 7], e = q->env, r, pitch;
        if (!q->on) continue;
        if ((dsp[0x5C] >> v) & 1) q->mode = 0;
        if (dsp[0x6C] & 0x80) { q->on = 0; q->env = 0; continue; }
        if (q->mode == 0) { e -= 8; if (e <= 0) { e = 0; q->on = 0; } }
        else if (a1 & 0x80) {
            if (q->mode == 1) {
                r = (a1 & 15) * 2 + 1;
                if (r == 31) e += 1024; else if (TICK(r)) e += 32;
                if (e >= 0x7E0) { if (e > 0x7FF) e = 0x7FF; q->mode = 2; }
            } else if (q->mode == 2) {
                r = ((a1 >> 4) & 7) * 2 + 16;
                if (TICK(r) && e > 0) e -= ((e - 1) >> 8) + 1;
                if ((e >> 8) == (a2 >> 5)) q->mode = 3;
            } else { r = a2 & 31; if (TICK(r) && e > 0) e -= ((e - 1) >> 8) + 1; }
        } else if (!(g & 0x80)) e = (g & 0x7F) << 4;
        else {
            r = g & 31;
            if (TICK(r)) switch ((g >> 5) & 3) {
                case 0: e -= 32; break;
                case 1: if (e > 0) e -= ((e - 1) >> 8) + 1; break;
                case 2: e += 32; break;
                case 3: e += e < 0x600 ? 32 : 8; break;
            }
        }
        if (e < 0) e = 0;
        if (e > 0x7FF) e = 0x7FF;
        q->env = e;
        pitch = (dsp[v * 16 + 2] | (dsp[v * 16 + 3] << 8)) & 0x3FFF;
        q->pos += pitch / 4096.0;
        if (!((dsp[0x3D] >> v) & 1) && q->slen > 0 && q->pos >= q->slen) {
            endx |= 1 << v;
            if (q->lstart >= 0 && q->slen > q->lstart) { double L = q->slen - q->lstart; while (q->pos >= q->slen) q->pos -= L; }
            else { q->on = 0; q->env = 0; }
        }
    }
#undef TICK
    scount++;
    if (scount % 64 == 0) {
        if (nsnap == capsnap) { capsnap = capsnap ? capsnap * 2 : 8192; snaps = realloc(snaps, capsnap * 8 * sizeof *snaps); }
        for (v = 0; v < 8; v++) {
            Snap *s = &snaps[nsnap * 8 + v];
            s->env = (u16)(vo[v].on ? vo[v].env : 0);
            s->pitch = (u16)((dsp[v * 16 + 2] | (dsp[v * 16 + 3] << 8)) & 0x3FFF);
            s->vl = (signed char)dsp[v * 16]; s->vr = (signed char)dsp[v * 16 + 1];
            s->srcn = dsp[v * 16 + 4];
            s->fl = (u8)((vo[v].on ? 1 : 0) | (((dsp[0x3D] >> v) & 1) << 1));
        }
        nsnap++;
    }
}

static void tick(int n)
{
    int i;
    t01 += n;
    while (t01 >= 128) {
        t01 -= 128;
        for (i = 0; i < 2; i++) if (tm_en[i] && ++tm_cnt[i] >= (tm_target[i] ? tm_target[i] : 256)) { tm_cnt[i] = 0; tm_out[i] = (tm_out[i] + 1) & 15; }
    }
    t2 += n;
    while (t2 >= 16) { t2 -= 16; if (tm_en[2] && ++tm_cnt[2] >= (tm_target[2] ? tm_target[2] : 256)) { tm_cnt[2] = 0; tm_out[2] = (tm_out[2] + 1) & 15; } }
    dspc += n;
    while (dspc >= 32) { dspc -= 32; dsp_sample(); }
}

static u8 rd(u16 a)
{
    if ((a & 0xFFF0) == 0x00F0) {
        switch (a) {
        case 0xF2: return dspaddr;
        case 0xF3: return dsp_read(dspaddr);
        case 0xF4: case 0xF5: case 0xF6: case 0xF7: return inport[a - 0xF4];
        case 0xFD: case 0xFE: case 0xFF: { u8 v = (u8)tm_out[a - 0xFD]; tm_out[a - 0xFD] = 0; return v; }
        case 0xF0: case 0xF1: case 0xFA: case 0xFB: case 0xFC: return 0;
        }
    }
    return ram[a];
}
static void wr(u16 a, u8 v)
{
    int i;
    if ((a & 0xFFF0) == 0x00F0) {
        switch (a) {
        case 0xF1:
            for (i = 0; i < 3; i++) { int en = (v >> i) & 1; if (en && !tm_en[i]) { tm_cnt[i] = 0; tm_out[i] = 0; } tm_en[i] = en; }
            if (v & 0x10) inport[0] = inport[1] = 0;
            if (v & 0x20) inport[2] = inport[3] = 0;
            return;
        case 0xF2: dspaddr = v; return;
        case 0xF3: if (!(dspaddr & 0x80)) dsp_write(dspaddr, v); return;
        case 0xF4: case 0xF5: case 0xF6: case 0xF7: return;
        case 0xFA: case 0xFB: case 0xFC: tm_target[a - 0xFA] = v; return;
        case 0xFD: case 0xFE: case 0xFF: return;
        }
    }
    ram[a] = v;
}

/* ------------------------------------------------------------------ the processor ---- */
static u16 dpb(void) { return (PSW & FP) ? 0x100 : 0; }
static u8 fetch(void) { return rd(pc++); }
static u16 fetch16(void) { u8 l = fetch(); return (u16)(l | (fetch() << 8)); }
static u16 rd16(u16 a) { u8 l = rd(a); return (u16)(l | (rd((u16)(a + 1)) << 8)); }
static u16 rd16dp(u8 d) { u8 l = rd(dpb() | d); return (u16)(l | (rd(dpb() | (u8)(d + 1)) << 8)); }
static void push(u8 v) { wr(0x100 | SP, v); SP--; }
static u8 pop(void) { SP++; return rd(0x100 | SP); }
static void nz(u8 v) { PSW = (u8)((PSW & ~(FN | FZ)) | (v & 0x80) | (v ? 0 : FZ)); }
static void nz16(u16 v) { PSW = (u8)((PSW & ~(FN | FZ)) | ((v >> 8) & 0x80) | (v ? 0 : FZ)); }
static u8 adc(u8 a, u8 b)
{
    int r = a + b + (PSW & FC);
    PSW &= ~(FN | FV | FH | FZ | FC);
    if (r > 0xFF) PSW |= FC;
    if (~(a ^ b) & (a ^ r) & 0x80) PSW |= FV;
    if ((a ^ b ^ r) & 0x10) PSW |= FH;
    nz((u8)r);
    return (u8)r;
}
static void cmp(u8 a, u8 b) { int r = a - b; PSW &= ~FC; if (r >= 0) PSW |= FC; nz((u8)r); }
static u8 alu(int op, u8 a, u8 b)
{
    switch (op) {
    case 0: a |= b; nz(a); return a;
    case 1: a &= b; nz(a); return a;
    case 2: a ^= b; nz(a); return a;
    case 3: cmp(a, b); return a;
    case 4: return adc(a, b);
    default: return adc(a, (u8)~b);
    }
}
static u8 shift(int kind, u8 v)
{
    int c = PSW & FC;
    switch (kind) {
    case 0: PSW = (u8)((PSW & ~FC) | (v >> 7)); v = (u8)(v << 1); break;                    /* ASL */
    case 1: PSW = (u8)((PSW & ~FC) | (v >> 7)); v = (u8)((v << 1) | c); break;              /* ROL */
    case 2: PSW = (u8)((PSW & ~FC) | (v & 1)); v >>= 1; break;                              /* LSR */
    case 3: PSW = (u8)((PSW & ~FC) | (v & 1)); v = (u8)((v >> 1) | (c << 7)); break;        /* ROR */
    case 4: v--; break;                                                                     /* DEC */
    default: v++; break;                                                                    /* INC */
    }
    nz(v);
    return v;
}
static void branch(int cond) { signed char r = (signed char)fetch(); if (cond) { pc = (u16)(pc + r); tick(2); } }

static const u8 cycles[256] = {
    2,8,4,7,3,4,3,6,2,6,5,4,5,4,6,8, 4,8,4,7,4,5,5,6,5,5,6,5,2,2,4,6,
    2,8,4,7,3,4,3,6,2,6,5,4,5,4,7,4, 4,8,4,7,4,5,5,6,5,5,6,5,2,2,3,8,
    2,8,4,7,3,4,3,6,2,6,4,4,5,4,6,6, 4,8,4,7,4,5,5,6,5,5,4,5,2,2,4,3,
    2,8,4,7,3,4,3,6,2,6,4,4,5,4,7,5, 4,8,4,7,4,5,5,6,5,5,5,5,2,2,3,6,
    2,8,4,7,3,4,3,6,2,6,5,4,5,2,4,5, 4,8,4,7,4,5,5,6,5,5,5,5,2,2,12,5,
    3,8,4,7,3,4,3,6,2,6,4,4,5,2,4,4, 4,8,4,7,4,5,5,6,5,5,5,5,2,2,3,4,
    3,8,4,7,4,5,4,7,2,5,6,4,5,2,4,9, 4,8,4,7,5,6,6,7,4,5,5,5,2,2,8,3,
    2,8,4,7,3,4,3,6,2,4,5,3,4,3,4,1, 4,8,4,7,4,5,5,6,3,4,5,4,2,2,6,1};

static void step(void)
{
    u8 op = fetch(), lo = op & 0x1F, t, t2b;
    u16 a, w;
    int bit, r;
    tick(cycles[op]);
    if ((op & 15) == 1) { push((u8)(pc >> 8)); push((u8)pc); pc = rd16((u16)(0xFFDE - 2 * (op >> 4))); return; }      /* TCALL */
    if ((op & 15) == 2) { a = dpb() | fetch(); t = rd(a); bit = op >> 5; wr(a, (u8)((op & 0x10) ? t & ~(1 << bit) : t | (1 << bit))); return; }
    if ((op & 15) == 3) { t = rd(dpb() | fetch()); bit = (t >> (op >> 5)) & 1; branch((op & 0x10) ? !bit : bit); return; }
    if (op < 0xC0 && ((lo >= 0x04 && lo <= 0x09) || (lo >= 0x14 && lo <= 0x19))) {       /* OR AND EOR CMP ADC SBC */
        int o = op >> 5;
        switch (lo) {
        case 0x04: A = alu(o, A, rd(dpb() | fetch())); return;
        case 0x05: A = alu(o, A, rd(fetch16())); return;
        case 0x06: A = alu(o, A, rd(dpb() | X)); return;
        case 0x07: A = alu(o, A, rd(rd16dp((u8)(fetch() + X)))); return;
        case 0x08: A = alu(o, A, fetch()); return;
        case 0x09: t = rd(dpb() | fetch()); a = dpb() | fetch(); t2b = alu(o, rd(a), t); if (o != 3) wr(a, t2b); return;
        case 0x14: A = alu(o, A, rd(dpb() | (u8)(fetch() + X))); return;
        case 0x15: A = alu(o, A, rd((u16)(fetch16() + X))); return;
        case 0x16: A = alu(o, A, rd((u16)(fetch16() + Y))); return;
        case 0x17: A = alu(o, A, rd((u16)(rd16dp(fetch()) + Y))); return;
        case 0x18: t = fetch(); a = dpb() | fetch(); t2b = alu(o, rd(a), t); if (o != 3) wr(a, t2b); return;
        default:   t = rd(dpb() | Y); a = dpb() | X; t2b = alu(o, rd(a), t); if (o != 3) wr(a, t2b); return;
        }
    }
    if ((op & 15) == 0x0B && op < 0xC0) { a = dpb() | (u8)(fetch() + ((op & 0x10) ? X : 0)); wr(a, shift(op >> 5, rd(a))); return; }
    if ((op & 15) == 0x0C && op < 0xC0) {
        if (op & 0x10) A = shift(op >> 5, A);
        else { a = fetch16(); wr(a, shift(op >> 5, rd(a))); }
        return;
    }
    switch (op) {
    case 0x00: return;
    case 0x10: branch(!(PSW & FN)); return;
    case 0x30: branch(PSW & FN); return;
    case 0x50: branch(!(PSW & FV)); return;
    case 0x70: branch(PSW & FV); return;
    case 0x90: branch(!(PSW & FC)); return;
    case 0xB0: branch(PSW & FC); return;
    case 0xD0: branch(!(PSW & FZ)); return;
    case 0xF0: branch(PSW & FZ); return;
    case 0x2F: branch(1); return;
    case 0x20: PSW &= ~FP; return;
    case 0x40: PSW |= FP; return;
    case 0x60: PSW &= ~FC; return;
    case 0x80: PSW |= FC; return;
    case 0xA0: PSW |= FI; return;
    case 0xC0: PSW &= ~FI; return;
    case 0xE0: PSW &= ~(FV | FH); return;
    case 0xED: PSW ^= FC; return;
    /* MOV to memory */
    case 0xC4: wr(dpb() | fetch(), A); return;
    case 0xC5: wr(fetch16(), A); return;
    case 0xC6: wr(dpb() | X, A); return;
    case 0xC7: wr(rd16dp((u8)(fetch() + X)), A); return;
    case 0xD4: wr(dpb() | (u8)(fetch() + X), A); return;
    case 0xD5: wr((u16)(fetch16() + X), A); return;
    case 0xD6: wr((u16)(fetch16() + Y), A); return;
    case 0xD7: wr((u16)(rd16dp(fetch()) + Y), A); return;
    case 0xC9: wr(fetch16(), X); return;
    case 0xD8: wr(dpb() | fetch(), X); return;
    case 0xD9: wr(dpb() | (u8)(fetch() + Y), X); return;
    case 0xCB: wr(dpb() | fetch(), Y); return;
    case 0xDB: wr(dpb() | (u8)(fetch() + X), Y); return;
    case 0xCC: wr(fetch16(), Y); return;
    case 0x8F: t = fetch(); wr(dpb() | fetch(), t); return;
    case 0xFA: t = rd(dpb() | fetch()); wr(dpb() | fetch(), t); return;
    case 0xAF: wr(dpb() | X, A); X++; return;
    /* MOV to a register */
    case 0xE4: A = rd(dpb() | fetch()); nz(A); return;
    case 0xE5: A = rd(fetch16()); nz(A); return;
    case 0xE6: A = rd(dpb() | X); nz(A); return;
    case 0xE7: A = rd(rd16dp((u8)(fetch() + X))); nz(A); return;
    case 0xE8: A = fetch(); nz(A); return;
    case 0xF4: A = rd(dpb() | (u8)(fetch() + X)); nz(A); return;
    case 0xF5: A = rd((u16)(fetch16() + X)); nz(A); return;
    case 0xF6: A = rd((u16)(fetch16() + Y)); nz(A); return;
    case 0xF7: A = rd((u16)(rd16dp(fetch()) + Y)); nz(A); return;
    case 0xBF: A = rd(dpb() | X); X++; nz(A); return;
    case 0xE9: X = rd(fetch16()); nz(X); return;
    case 0xF8: X = rd(dpb() | fetch()); nz(X); return;
    case 0xF9: X = rd(dpb() | (u8)(fetch() + Y)); nz(X); return;
    case 0xCD: X = fetch(); nz(X); return;
    case 0xEB: Y = rd(dpb() | fetch()); nz(Y); return;
    case 0xFB: Y = rd(dpb() | (u8)(fetch() + X)); nz(Y); return;
    case 0xEC: Y = rd(fetch16()); nz(Y); return;
    case 0x8D: Y = fetch(); nz(Y); return;
    case 0x5D: X = A; nz(X); return;
    case 0x7D: A = X; nz(A); return;
    case 0x9D: X = SP; nz(X); return;
    case 0xBD: SP = X; return;
    case 0xDD: A = Y; nz(A); return;
    case 0xFD: Y = A; nz(Y); return;
    /* compare X and Y */
    case 0xC8: cmp(X, fetch()); return;
    case 0x1E: cmp(X, rd(fetch16())); return;
    case 0x3E: cmp(X, rd(dpb() | fetch())); return;
    case 0xAD: cmp(Y, fetch()); return;
    case 0x5E: cmp(Y, rd(fetch16())); return;
    case 0x7E: cmp(Y, rd(dpb() | fetch())); return;
    case 0x1D: X--; nz(X); return;
    case 0x3D: X++; nz(X); return;
    case 0xDC: Y--; nz(Y); return;
    case 0xFC: Y++; nz(Y); return;
    /* stack and calls */
    case 0x0D: push(PSW); return;
    case 0x2D: push(A); return;
    case 0x4D: push(X); return;
    case 0x6D: push(Y); return;
    case 0x8E: PSW = pop(); return;
    case 0xAE: A = pop(); return;
    case 0xCE: X = pop(); return;
    case 0xEE: Y = pop(); return;
    case 0x3F: a = fetch16(); push((u8)(pc >> 8)); push((u8)pc); pc = a; return;
    case 0x4F: t = fetch(); push((u8)(pc >> 8)); push((u8)pc); pc = (u16)(0xFF00 | t); return;
    case 0x6F: t = pop(); pc = (u16)(t | (pop() << 8)); return;
    case 0x7F: PSW = pop(); t = pop(); pc = (u16)(t | (pop() << 8)); return;
    case 0x5F: pc = fetch16(); return;
    case 0x1F: pc = rd16((u16)(fetch16() + X)); return;
    case 0x0F: push((u8)(pc >> 8)); push((u8)pc); push(PSW); PSW = (u8)((PSW | FB) & ~FI); pc = rd16(0xFFDE); return;
    /* 16-bit */
    case 0xBA: t = fetch(); w = rd16dp(t); A = (u8)w; Y = (u8)(w >> 8); nz16(w); return;
    case 0xDA: t = fetch(); wr(dpb() | t, A); wr(dpb() | (u8)(t + 1), Y); return;
    case 0x3A: case 0x1A: t = fetch(); w = (u16)(rd16dp(t) + (op == 0x3A ? 1 : -1)); wr(dpb() | t, (u8)w); wr(dpb() | (u8)(t + 1), (u8)(w >> 8)); nz16(w); return;
    case 0x7A: { unsigned ya = (unsigned)((Y << 8) | A); w = rd16dp(fetch()); r = (int)(ya + w);
        PSW &= ~(FC | FV | FH); if (r > 0xFFFF) PSW |= FC; if (~(ya ^ w) & (ya ^ r) & 0x8000) PSW |= FV; if ((ya ^ w ^ r) & 0x1000) PSW |= FH;
        A = (u8)r; Y = (u8)(r >> 8); nz16((u16)r); return; }
    case 0x9A: { unsigned ya = (unsigned)((Y << 8) | A); w = rd16dp(fetch()); r = (int)ya - (int)w;
        PSW &= ~(FC | FV | FH); if (r >= 0) PSW |= FC; if ((ya ^ w) & (ya ^ r) & 0x8000) PSW |= FV; if (!((ya ^ w ^ r) & 0x1000)) PSW |= FH;
        A = (u8)r; Y = (u8)(r >> 8); nz16((u16)r); return; }
    case 0x5A: { unsigned ya = (unsigned)((Y << 8) | A); w = rd16dp(fetch()); r = (int)ya - (int)w; PSW &= ~FC; if (r >= 0) PSW |= FC; nz16((u16)r); return; }
    case 0xCF: w = (u16)(Y * A); A = (u8)w; Y = (u8)(w >> 8); nz(Y); return;
    case 0x9E: { unsigned ya = (unsigned)((Y << 8) | A);
        PSW &= ~(FV | FH); if ((Y & 15) >= (X & 15)) PSW |= FH; if (Y >= X) PSW |= FV;
        if (Y < (X << 1)) { A = (u8)(ya / X); Y = (u8)(ya % X); }
        else { A = (u8)(255 - (ya - ((unsigned)X << 9)) / (256 - X)); Y = (u8)(X + (ya - ((unsigned)X << 9)) % (256 - X)); }
        nz(A); return; }
    case 0x9F: A = (u8)((A >> 4) | (A << 4)); nz(A); return;
    case 0xDF: if ((PSW & FC) || A > 0x99) { A += 0x60; PSW |= FC; } if ((PSW & FH) || (A & 15) > 9) A += 6; nz(A); return;
    case 0xBE: if (!(PSW & FC) || A > 0x99) { A -= 0x60; PSW &= ~FC; } if (!(PSW & FH) || (A & 15) > 9) A -= 6; nz(A); return;
    /* compare-and-branch, loops */
    case 0x2E: t = rd(dpb() | fetch()); branch(A != t); return;
    case 0xDE: t = rd(dpb() | (u8)(fetch() + X)); branch(A != t); return;
    case 0x6E: a = dpb() | fetch(); t = (u8)(rd(a) - 1); wr(a, t); branch(t != 0); return;
    case 0xFE: Y--; branch(Y != 0); return;
    /* bits */
    case 0x0E: a = fetch16(); t = rd(a); nz((u8)(A - t)); wr(a, t | A); return;
    case 0x4E: a = fetch16(); t = rd(a); nz((u8)(A - t)); wr(a, (u8)(t & ~A)); return;
    case 0x0A: case 0x2A: case 0x4A: case 0x6A: case 0x8A: case 0xAA: case 0xCA: case 0xEA:
        w = fetch16(); a = w & 0x1FFF; bit = w >> 13; t = rd(a); r = (t >> bit) & 1;
        switch (op) {
        case 0x0A: if (r) PSW |= FC; break;
        case 0x2A: if (!r) PSW |= FC; break;
        case 0x4A: if (!r) PSW &= ~FC; break;
        case 0x6A: if (r) PSW &= ~FC; break;
        case 0x8A: if (r) PSW ^= FC; break;
        case 0xAA: PSW = (u8)((PSW & ~FC) | r); break;
        case 0xCA: wr(a, (u8)((t & ~(1 << bit)) | ((PSW & FC) << bit))); break;
        default:   wr(a, (u8)(t ^ (1 << bit))); break;
        }
        return;
    case 0xEF: case 0xFF: halted = 1; pc--; return;
    }
    fprintf(stderr, "spc2mod: opcode %02X at %04X is not handled\n", op, (unsigned)(pc - 1));
    halted = 1;
}

/* ------------------------------------------------------------------ samples ---- */
static int brr_decode(int src, short **out, int *lstart)
{
    int dir = dsp[0x5D] << 8, start = ram[(dir + src * 4) & 0xFFFF] | (ram[(dir + src * 4 + 1) & 0xFFFF] << 8);
    int loop = ram[(dir + src * 4 + 2) & 0xFFFF] | (ram[(dir + src * 4 + 3) & 0xFFFF] << 8);
    int p = start, n = 0, blocks = 0, p1 = 0, p2 = 0, i, cap = 4096;
    short *o = malloc(cap * sizeof *o);
    *lstart = -1;
    for (;;) {
        u8 h = ram[p & 0xFFFF];
        int range = h >> 4, filt = (h >> 2) & 3;
        if (n + 16 > cap) { cap *= 2; o = realloc(o, cap * sizeof *o); }
        for (i = 0; i < 16; i++) {
            int nib = (ram[(p + 1 + i / 2) & 0xFFFF] >> ((i & 1) ? 0 : 4)) & 15, s;
            if (nib >= 8) nib -= 16;
            s = range <= 12 ? (nib << range) >> 1 : (nib < 0 ? -2048 : 0);
            if (filt == 1) s += p1 - (p1 >> 4);
            else if (filt == 2) s += 2 * p1 - ((3 * p1) >> 5) - p2 + (p2 >> 4);
            else if (filt == 3) s += 2 * p1 - ((13 * p1) >> 6) - p2 + ((3 * p2) >> 4);
            if (s > 32767) s = 32767;
            if (s < -32768) s = -32768;
            o[n++] = (short)s; p2 = p1; p1 = s;
        }
        blocks++;
        if (h & 1) { if ((h & 2) && loop >= start && loop < start + blocks * 9) *lstart = (loop - start) / 9 * 16; break; }
        p += 9;
        if (blocks > 7281) break;
    }
    *out = o;
    return n;
}

typedef struct {
    int used, mod_no;            /* notes that use it; its number in the module (0 = dropped) */
    signed char *data; int len, lstart, llen;      /* the module's copy */
    double ratio, peak;          /* source samples per module sample; its loudest value, 0..1 */
    double *rates; int nrates;
} Ins;
static Ins ins[257];             /* 256 = the noise sample */

static int cmp_d(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

static void make_sample(Ins *q, int src, double target_rate)
{
    short *pcm; int ls, n = brr_decode(src, &pcm, &ls), i, k, peak = 1, newlen, nls = 0, nll = 0;
    double med, r;
    qsort(q->rates, q->nrates, sizeof(double), cmp_d);
    med = q->rates[q->nrates / 2];
    r = med / target_rate;
    if (r < 0.125) r = 0.125;
    if (r < 1 && n / r > 16384) r = n / 16384.0 < 1 ? n / 16384.0 : 1;
    if (n / r > 130000) r = n / 130000.0;
    if (ls >= 0) {
        int ll = n - ls;
        /* a short loop is one cycle of a wave: keep at least 8 samples of it.  More would mean a
           faster sample rate, and a module's pitch steps get coarse as the rate goes up. */
        if (ll / r < 8) r = ll / 8.0 < 0.125 ? 0.125 : ll / 8.0;
        nll = (int)(ll / r + 0.5); nll += nll & 1; if (nll < 2) nll = 2;
        r = (double)ll / nll;
        nls = (int)(ls / r + 0.5); nls += nls & 1;
        newlen = nls + nll;
    } else { newlen = (int)ceil(n / r); newlen += newlen & 1; if (newlen < 2) newlen = 2; }
    for (i = 0; i < n; i++) if (abs(pcm[i]) > peak) peak = abs(pcm[i]);
    q->data = malloc(newlen);
    for (k = 0; k < newlen; k++) {
        double x0 = ls >= 0 ? (k - nls) * r + ls : k * r, acc = 0;
        int taps = r > 1 ? (int)ceil(r) * 2 : 1, j;      /* shrinking: average what each new sample covers */
        for (j = 0; j < taps; j++) {
            double x = r > 1 ? x0 + (j + 0.5) * r / taps : x0, f, a, b;
            long ix;
            if (x < 0) x = 0;
            ix = (long)floor(x); f = x - ix;
#define SRC(i_) ((i_) < n ? pcm[i_] : (ls >= 0 ? pcm[ls + ((i_) - ls) % (n - ls)] : 0))
            a = SRC(ix); b = SRC(ix + 1);
#undef SRC
            acc += a + (b - a) * f;
        }
        acc = acc / taps * 127.0 / peak;
        q->data[k] = (signed char)(acc > 127 ? 127 : acc < -127 ? -127 : floor(acc + 0.5));
    }
    q->len = newlen; q->lstart = nls; q->llen = ls >= 0 ? nll : 0;
    q->ratio = r; q->peak = peak / 32768.0;
    free(pcm);
}

/* ------------------------------------------------------------------ the row grid ---- */
static double fit_grid(const double *t, long n, double d0, double *off_out, double *frac)
{
    const double PI2 = 6.283185307179586;
    double d = d0, off, tol = d0 * 0.15, sx = 0, sy = 0, span;
    long i, m = n < 30 ? n : 30, in = 0;
    if (tol > 0.006) tol = 0.006;
    if (tol < 0.0025) tol = 0.0025;
    for (i = 0; i < m; i++) { double a = PI2 * fmod(t[i], d) / d; sx += cos(a); sy += sin(a); }
    off = atan2(sy, sx) / PI2 * d;
    span = t[m - 1] - t[0];
    if (span < 4 * d) span = 4 * d;
    for (;;) {
        int it;
        for (it = 0; it < 4; it++) {
            double c = 0, sk = 0, skk = 0, st = 0, skt = 0, den;
            for (i = 0; i < n && t[i] <= t[0] + span; i++) {
                double k = floor((t[i] - off) / d + 0.5), e = t[i] - (off + k * d);
                if (fabs(e) > tol) continue;
                c++; sk += k; skk += k * k; st += t[i]; skt += k * t[i];
            }
            den = c * skk - sk * sk;
            if (c < 4 || den == 0) break;
            d = (c * skt - sk * st) / den; off = (st - d * sk) / c;
            if (d <= 0) { *frac = 0; return d0; }
        }
        if (t[0] + span >= t[n - 1]) break;
        span *= 1.6;
    }
    for (i = 0; i < n; i++) { double k = floor((t[i] - off) / d + 0.5); if (fabs(t[i] - (off + k * d)) <= tol) in++; }
    *frac = (double)in / n; *off_out = off;
    return d;
}

int main(int argc, char **argv)
{
    static u8 file[0x10200];
    const char *inp = NULL, *outp = NULL;
    double secs = 0, max_secs = 150, target_period = 300, row_ms = 0, d = 0.02, off = 0, amax = 1e-9;
    int volstep = 1;
    double from = 0;
    const char *dump = NULL;
    unsigned long base = 0;
    int verbose = 0, i, v, speed = 2, bpm = 250, nch, used_v = 0, nrows, npat, nins = 0, noise_used = 0, chan_of[8], vused[8] = {0};
    long n, k, k0;
    FILE *f;
    unsigned long long limit, cyc = 0;
    double *kt, vpan_n[8] = {0}, vpan_d[8] = {0};
    u8 *cells;
    float *amp;
    int *order_ix, lastvol[8], lastpitch[8], nuniq = 0, *uniq;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--secs") && i + 1 < argc) max_secs = secs = atof(argv[++i]);
        else if (!strcmp(argv[i], "--period") && i + 1 < argc) target_period = atof(argv[++i]);
        else if (!strcmp(argv[i], "--row") && i + 1 < argc) row_ms = atof(argv[++i]);
        else if (!strcmp(argv[i], "--volstep") && i + 1 < argc) volstep = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--from") && i + 1 < argc) from = atof(argv[++i]);
        else if (!strcmp(argv[i], "--dump") && i + 1 < argc) dump = argv[++i];
        else if (!strcmp(argv[i], "-v")) verbose = 1;
        else if (!inp) inp = argv[i];
        else if (!outp) outp = argv[i];
    }
    if (!inp || !outp) { fprintf(stderr, "usage: spc2mod in.spc out.mod [--from S] [--secs N] [--period N] [--row MS] [--volstep N] [-v]\n"); return 2; }
    f = fopen(inp, "rb");
    if (!f) { fprintf(stderr, "spc2mod: cannot open %s\n", inp); return 1; }
    n = (long)fread(file, 1, sizeof file, f);
    fclose(f);
    if (n < 0x10180 || memcmp(file, "SNES-SPC700 Sound File Data", 27)) {
        fprintf(stderr, "spc2mod: %s is not an .spc music dump%s\n", inp,
                n > 0x8000 && memcmp(file, "SNES", 4) ? " (a .smc/.sfc file is a whole cartridge: save the song as .spc from an emulator)" : "");
        return 1;
    }
    pc = (u16)(file[0x25] | (file[0x26] << 8)); A = file[0x27]; X = file[0x28]; Y = file[0x29]; PSW = file[0x2A]; SP = file[0x2B];
    memcpy(ram, file + 0x100, 65536);
    memcpy(dsp, file + 0x10100, 128);
    for (i = 0; i < 4; i++) inport[i] = ram[0xF4 + i];
    for (i = 0; i < 3; i++) { tm_en[i] = (ram[0xF1] >> i) & 1; tm_target[i] = ram[0xFA + i]; tm_out[i] = ram[0xFD + i] & 15; }
    dspaddr = ram[0xF2];
    if (!secs) {                                  /* the length the dump's tag gives, if it has one */
        int tag = 0, ok = 1;
        for (i = 0; i < 3; i++) { u8 c = file[0xA9 + i]; if (c >= '0' && c <= '9') tag = tag * 10 + c - '0'; else if (c) ok = 0; }
        secs = ok && tag > 0 ? tag + 2 : 90;
        if (secs > max_secs) secs = max_secs;
    }
    if (from > 0) {                               /* start the module part-way into the song */
        while (!halted && ((unsigned long long)scount * 32 < (unsigned long long)(from * 1024000.0) || scount % 64)) step();
        base = scount; nkon = 0; nsnap = 0;
        for (v = 0; v < 8; v++) if (vo[v].on) {   /* notes already sounding start with it */
            if (nkon == capkon) { capkon = capkon ? capkon * 2 : 4096; kons = realloc(kons, capkon * sizeof *kons); }
            kons[nkon].s = scount; kons[nkon].v = v; nkon++;
        }
    }
    limit = (unsigned long long)((from + secs) * 1024000.0);
    while (!halted && (unsigned long long)scount * 32 < limit) step();
    cyc = (unsigned long long)scount * 32;
    if (verbose) fprintf(stderr, "ran %.1f s%s, %ld key-ons\n", cyc / 1024000.0, halted ? " (the program stopped)" : "", nkon);
    if (nkon < 1 || nsnap < 8) { fprintf(stderr, "spc2mod: %s played no notes in %.0f s\n", inp, secs); return 1; }

    /* the row grid */
    kt = malloc(nkon * sizeof *kt);
    for (k = 0; k < nkon; k++) kt[k] = (kons[k].s - base) / 32000.0;
    if (row_ms > 0) d = row_ms / 1000.0;
    else if (nkon >= 8) {
        double d0, best = 0, boff = 0;
        for (d0 = 0.25; d0 >= 0.0197; d0 *= 0.99) {
            double fr, o, dd = fit_grid(kt, nkon, d0, &o, &fr);
            if (fr >= 0.97 && fabs(dd - d0) / d0 < 0.02) { best = dd; boff = o; break; }
        }
        /* the grid the notes sit on, cut into rows of 35 ms or less: the envelope is only
           written once a row, and a decay needs more steps than the notes do */
        if (best > 0) { d = best / ceil(best / 0.035); off = boff; }
        if (verbose) fprintf(stderr, best > 0 ? "key-ons sit on a grid of %.2f ms; rows of %.2f ms\n" : "no common grid: 20 ms rows\n", best * 1000, d * 1000);
    }
    {   double be = 1e9; int s;
        for (s = 2; s <= 31; s++) {
            double b = 2.5 * s / d, e;
            if (b < 32 || b > 255) continue;
            e = fabs(floor(b + 0.5) - b) / b;
            if (e < be - 1e-9) { be = e; speed = s; bpm = (int)floor(b + 0.5); }
        }
    }
    k0 = (long)floor((0 - off) / d + 0.5);
    nrows = (int)(floor((secs - off) / d + 0.5) - k0) + 2;
    if (nrows > 128 * 64) { nrows = 128 * 64; fprintf(stderr, "spc2mod: cut to %.0f s (a module holds 8192 rows)\n", nrows * d); }
#define ROW_OF(sec) ((long)(floor(((sec) - off) / d + 0.5) - k0) + 1)
#define SNAP_AT(sec, vv) (&snaps[((long)((sec) * 500.0) < 0 ? 0 : (long)((sec) * 500.0) >= nsnap ? nsnap - 1 : (long)((sec) * 500.0)) * 8 + (vv)])

    /* which samples, and how fast each is played */
    for (k = 0; k < nkon; k++) {
        const Snap *s = SNAP_AT(kt[k] + 0.006, kons[k].v);
        Ins *q = &ins[(s->fl & 2) ? 256 : s->srcn];
        if (!s->pitch && !(s->fl & 2)) continue;
        if (q->nrates % 64 == 0) q->rates = realloc(q->rates, (q->nrates + 64) * sizeof(double));
        q->rates[q->nrates++] = s->pitch / 4096.0 * 32000.0;
        q->used++; vused[kons[k].v] = 1;
        if (s->fl & 2) noise_used = 1;
    }
    for (;;) {                                    /* the 31 (or 30 and the noise) most used */
        int best = -1;
        for (i = 0; i < 256; i++) if (ins[i].used && !ins[i].mod_no && (best < 0 || ins[i].used > ins[best].used)) best = i;
        if (best < 0 || nins >= 31 - noise_used) break;
        ins[best].mod_no = ++nins;
        make_sample(&ins[best], best, 3546894.6 / target_period);
    }
    if (verbose) {
        long per_v[8] = {0};
        for (k = 0; k < nkon; k++) per_v[kons[k].v]++;
        fprintf(stderr, "key-ons per voice:");
        for (v = 0; v < 8; v++) fprintf(stderr, " %ld", per_v[v]);
        fprintf(stderr, "\nsamples (number: notes, length, loop):");
        for (i = 0; i <= 256; i++) if (ins[i].used) fprintf(stderr, " %02X: %d, %d, %d%s;", i, ins[i].used, ins[i].len, ins[i].llen, ins[i].mod_no ? "" : " DROPPED");
        fprintf(stderr, "\n");
    }
    if (noise_used) {
        Ins *q = &ins[256]; unsigned r = 12345;
        q->mod_no = ++nins; q->len = q->llen = 4096; q->lstart = 0; q->ratio = 1; q->peak = 0.5; q->data = malloc(4096);
        for (i = 0; i < 4096; i++) { r = r * 1103515245u + 12345u; q->data[i] = (signed char)((r >> 16) % 255 - 127); }
    }

    /* the loudness of every voice at the end of every row */
    amp = calloc((size_t)nrows * 8, sizeof *amp);
    for (v = 0; v < 8; v++) if (vused[v]) used_v++;
    for (i = 1; i < nrows; i++)
        for (v = 0; v < 8; v++) {
            const Snap *s = SNAP_AT(off + (i - 1 + k0 + 0.5) * d, v);
            const Ins *q = &ins[(s->fl & 2) ? 256 : s->srcn];
            double a = 0, l = abs(s->vl), r = abs(s->vr);
            if ((s->fl & 1) && q->mod_no) a = s->env / 2047.0 * sqrt((l * l + r * r) / 2) / 127.0 * q->peak;
            amp[(size_t)i * 8 + v] = (float)a;
            if (a > amax) amax = a;
            if (s->fl & 1) { vpan_n[v] += (r - l) * s->env; vpan_d[v] += (r + l) * s->env; }
        }

    if (dump) {                                   /* what was heard, for tools that re-arrange it (tools/xm/title_snes.py) */
        FILE *df = fopen(dump, "w");
        if (!df) { fprintf(stderr, "spc2mod: cannot write %s\n", dump); return 1; }
        for (k = 0; k < nkon; k++) {
            const Snap *s = SNAP_AT(kt[k] + 0.006, kons[k].v);
            const Ins *q = &ins[(s->fl & 2) ? 256 : s->srcn];
            fprintf(df, "N %.4f %d %d %.4f %d %d\n", kt[k], kons[k].v, q->mod_no, s->pitch / 4096.0 * 32000.0 / (q->ratio > 0 ? q->ratio : 1), s->vl, s->vr);
        }
        for (i = 1; i < nrows; i++) {
            fprintf(df, "A %.4f", off + (i - 1 + k0 + 0.5) * d);
            for (v = 0; v < 8; v++) fprintf(df, " %.6f", amp[(size_t)i * 8 + v]);
            fprintf(df, "\n");
        }
        fclose(df);
    }

    /* voices to channels: a module's channels are left, right, right, left, ... */
    nch = used_v <= 4 ? 4 : used_v <= 6 ? 6 : 8;
    {   int order[8], cnt = 0, li = 0, ri = 0, lc[4], rc[4], nl = 0, nr = 0, j;
        for (i = 0; i < nch; i++) { if ((i & 3) == 0 || (i & 3) == 3) lc[nl++] = i; else rc[nr++] = i; }
        for (v = 0; v < 8; v++) { chan_of[v] = -1; if (vused[v]) order[cnt++] = v; }
        for (i = 0; i < cnt; i++) for (j = i + 1; j < cnt; j++) {
            double a = vpan_d[order[i]] ? vpan_n[order[i]] / vpan_d[order[i]] : 0, b = vpan_d[order[j]] ? vpan_n[order[j]] / vpan_d[order[j]] : 0;
            if (b < a) { int t = order[i]; order[i] = order[j]; order[j] = t; }
        }
        for (i = 0; i < cnt; i++) chan_of[order[i]] = (i < (cnt + 1) / 2 && li < nl) || ri >= nr ? lc[li++] : rc[ri++];
    }

    /* rows */
    npat = (nrows + 63) / 64;
    cells = calloc((size_t)npat * 64 * nch, 4);
#define CELL(rw, c) (cells + ((size_t)(rw) * nch + (c)) * 4)
#define PUT(p, sn, per, fx, arg) ((p)[0] = (u8)(((sn) & 0xF0) | ((per) >> 8)), (p)[1] = (u8)(per), (p)[2] = (u8)((((sn) & 15) << 4) | (fx)), (p)[3] = (u8)(arg))
    PUT(CELL(0, 0), 0, 0, 15, speed);
    PUT(CELL(0, 1), 0, 0, 15, bpm);
    for (v = 0; v < 8; v++) {
        long kk = 0;
        int c = chan_of[v];
        if (c < 0) continue;
        lastvol[v] = 0; lastpitch[v] = 0;
        for (i = 1; i < nrows; i++) {
            long konk = -1;
            u8 *p = CELL(i, c);
            int vol;
            const Snap *s;
            for (; kk < nkon && ROW_OF(kt[kk]) <= i; kk++) if (kons[kk].v == v && ROW_OF(kt[kk]) == i) konk = kk;
            vol = (int)(amp[(size_t)i * 8 + v] / amax * 64 + 0.5);
            if (konk >= 0) {
                const Ins *q;
                double a2 = 0, l, r, rate; int per;
                s = SNAP_AT(kt[konk] + 0.006, v);
                q = &ins[(s->fl & 2) ? 256 : s->srcn];
                if (!q->mod_no || (!s->pitch && !(s->fl & 2))) continue;
                l = abs(s->vl); r = abs(s->vr);
                if (s->fl & 1) a2 = s->env / 2047.0 * sqrt((l * l + r * r) / 2) / 127.0 * q->peak;
                if ((int)(a2 / amax * 64 + 0.5) > vol) vol = (int)(a2 / amax * 64 + 0.5);
                if (vol > 64) vol = 64;
                if (s->fl & 2) {
                    static const int nf[32] = {1, 16, 21, 25, 31, 42, 50, 63, 83, 100, 125, 167, 200, 250, 333, 400, 500, 667, 800,
                                               1000, 1300, 1600, 2000, 2700, 3200, 4000, 5300, 6400, 8000, 10700, 16000, 32000};
                    rate = nf[dsp[0x6C] & 31];
                } else rate = s->pitch / 4096.0 * 32000.0 / q->ratio;
                per = (int)(3546894.6 / rate + 0.5);
                if (per < 28) per = 28;
                if (per > 4095) per = 4095;
                PUT(p, q->mod_no, per, 12, vol);
                lastvol[v] = vol; lastpitch[v] = s->pitch;
                continue;
            }
            s = SNAP_AT(off + (i - 1 + k0 + 0.5) * d, v);
            if ((s->fl & 1) && !(s->fl & 2) && s->pitch && lastpitch[v] && ins[s->srcn].mod_no &&
                fabs(1200 * log2((double)s->pitch / lastpitch[v])) > 35) {
                int per = (int)(3546894.6 / (s->pitch / 4096.0 * 32000.0 / ins[s->srcn].ratio) + 0.5);
                if (per < 28) per = 28;
                if (per > 4095) per = 4095;
                PUT(p, 0, per, 3, 255);
                lastpitch[v] = s->pitch;
            } else if (vol != lastvol[v] && (abs(vol - lastvol[v]) >= volstep || vol == 0)) { PUT(p, 0, 0, 12, vol); lastvol[v] = vol; }
        }
    }

    /* patterns that repeat are stored once */
    order_ix = malloc(npat * sizeof *order_ix); uniq = malloc(npat * sizeof *uniq);
    for (i = 0; i < npat; i++) {
        int j;
        for (j = 0; j < nuniq; j++) if (!memcmp(cells + (size_t)uniq[j] * 64 * nch * 4, cells + (size_t)i * 64 * nch * 4, (size_t)64 * nch * 4)) break;
        if (j == nuniq) uniq[nuniq++] = i;
        order_ix[i] = j;
    }

    f = fopen(outp, "wb");
    if (!f) { fprintf(stderr, "spc2mod: cannot write %s\n", outp); return 1; }
    {   u8 hd[1084]; long total = 1084;
        memset(hd, 0, sizeof hd);
        for (i = 0; i < 20 && file[0x2E + i] >= 32 && file[0x2E + i] < 127; i++) hd[i] = file[0x2E + i];
        for (i = 0; i <= 256; i++) if (ins[i].mod_no) {
            u8 *h = hd + 20 + (ins[i].mod_no - 1) * 30;
            if (ins[i].mod_no == 1) memcpy(h, "from an .spc: spc2mod", 21);
            else sprintf((char *)h, i == 256 ? "noise" : "snes sample %02X", i);
            h[22] = (u8)((ins[i].len / 2) >> 8); h[23] = (u8)(ins[i].len / 2); h[25] = 64;
            h[26] = (u8)((ins[i].lstart / 2) >> 8); h[27] = (u8)(ins[i].lstart / 2);
            h[28] = (u8)(((ins[i].llen ? ins[i].llen : 2) / 2) >> 8); h[29] = (u8)((ins[i].llen ? ins[i].llen : 2) / 2);
        }
        hd[950] = (u8)npat; hd[951] = 127;
        for (i = 0; i < npat; i++) hd[952 + i] = (u8)order_ix[i];
        memcpy(hd + 1080, nch == 4 ? "M.K." : nch == 6 ? "6CHN" : "8CHN", 4);
        fwrite(hd, 1, sizeof hd, f);
        for (i = 0; i < nuniq; i++) { fwrite(cells + (size_t)uniq[i] * 64 * nch * 4, 1, (size_t)64 * nch * 4, f); total += 64L * nch * 4; }
        for (v = 1; v <= nins; v++) for (i = 0; i <= 256; i++) if (ins[i].mod_no == v) { fwrite(ins[i].data, 1, ins[i].len, f); total += ins[i].len; }
        fclose(f);
        printf("%s: %.1f s, %ld notes, %d voices on %d channels, %d samples, rows of %.2f ms (speed %d, tempo %d), %d patterns (%d different), %ld bytes\n",
               outp, nrows * d, nkon, used_v, nch, nins, d * 1000, speed, bpm, npat, nuniq, total);
    }
    return 0;
}
