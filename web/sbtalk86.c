/* SBTALKER for the web: the real program, run on a small 8086/80186 interpreter.
 *
 * Creative's SBTALKER (First Byte's SmoothTalker) is a 16-bit DOS TSR with no source.  Under DOS,
 * src/talker.c loads it with our XMASCAP.DRV output driver, asks it to speak through its INT 2Fh
 * interface, and collects the samples the driver writes into a buffer named by vector 6Eh.  This
 * file does the same on an emulated PC: one megabyte of real-mode memory, an 80186 CPU, and just
 * enough DOS and BIOS for SBTALKER to load itself, read its driver and go resident.  Then
 * sbt_say() makes the same far call talker.c makes and returns the same bytes.
 *
 * Nothing here is SBTALKER-specific beyond what talker.c already knows (the interface is
 * documented in src/talker.c); the CPU is a general real-mode interpreter.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

static u8 *M;                          /* 1 MB + 64 KB for wrap-around */
#define MEMSZ 0x110000
static u16 R[8];                       /* AX CX DX BX SP BP SI DI */
static u16 S[4];                       /* ES CS SS DS */
static u16 ip, fl;
enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS };
#define CF 0x001
#define PF 0x004
#define AF 0x010
#define ZF 0x040
#define SF 0x080
#define TF 0x100
#define IFL 0x200
#define DF 0x400
#define OF 0x800

static int halted, fault;
static unsigned long long icount;
static char faultmsg[96];

static inline u32 lin(u16 seg, u16 off) { return ((u32)seg << 4) + off; }
static inline u8 rb(u32 a) { return M[a & 0xFFFFF]; }
static inline u16 rw(u32 a) { return (u16)(M[a & 0xFFFFF] | M[(a + 1) & 0xFFFFF] << 8); }
static inline void wb(u32 a, u8 v) { a &= 0xFFFFF; if (a < 0xF0000) M[a] = v; }
static inline void ww(u32 a, u16 v) { wb(a, (u8)v); wb(a + 1, (u8)(v >> 8)); }

static inline u8 r8(int r) { return r < 4 ? (u8)R[r] : (u8)(R[r - 4] >> 8); }
static inline void s8(int r, u8 v) { if (r < 4) R[r] = (R[r] & 0xFF00) | v; else R[r - 4] = (R[r - 4] & 0x00FF) | (u16)(v << 8); }

static inline u8 fetch8(void) { u8 v = rb(lin(S[CS], ip)); ip++; return v; }
static inline u16 fetch16(void) { u16 v = rw(lin(S[CS], ip)); ip += 2; return v; }
static inline void push(u16 v) { R[SP] -= 2; ww(lin(S[SS], R[SP]), v); }
static inline u16 pop(void) { u16 v = rw(lin(S[SS], R[SP])); R[SP] += 2; return v; }

/* ---- flags ---- */
static const u8 parity[256] = {
#define P2(n) n, n ^ 1, n ^ 1, n
#define P4(n) P2(n), P2(n ^ 1), P2(n ^ 1), P2(n)
#define P6(n) P4(n), P4(n ^ 1), P4(n ^ 1), P4(n)
    P6(1), P6(0), P6(0), P6(1)
};
static inline void szp8(u8 v) { fl &= ~(ZF | SF | PF); if (!v) fl |= ZF; if (v & 0x80) fl |= SF; if (parity[v]) fl |= PF; }
static inline void szp16(u16 v) { fl &= ~(ZF | SF | PF); if (!v) fl |= ZF; if (v & 0x8000) fl |= SF; if (parity[v & 0xFF]) fl |= PF; }

static u32 alu(int op, u32 a, u32 b, int w)
{
    u32 m = w ? 0xFFFF : 0xFF, sb = w ? 0x8000 : 0x80, r = 0, c = fl & CF;
    switch (op) {
    case 0: case 2:                                   /* ADD ADC */
        r = a + b + (op == 2 ? c : 0);
        fl &= ~(CF | OF | AF);
        if (r > m) fl |= CF;
        if (((a ^ r) & (b ^ r)) & sb) fl |= OF;
        if ((a ^ b ^ r) & 0x10) fl |= AF;
        break;
    case 3: case 5: case 7:                           /* SBB SUB CMP */
        r = a - b - (op == 3 ? c : 0);
        fl &= ~(CF | OF | AF);
        if ((u32)b + (op == 3 ? c : 0) > a) fl |= CF;
        if (((a ^ b) & (a ^ r)) & sb) fl |= OF;
        if ((a ^ b ^ r) & 0x10) fl |= AF;
        break;
    case 1: r = a | b; fl &= ~(CF | OF | AF); break;
    case 4: r = a & b; fl &= ~(CF | OF | AF); break;
    case 6: r = a ^ b; fl &= ~(CF | OF | AF); break;
    }
    r &= m;
    if (w) szp16((u16)r); else szp8((u8)r);
    return r;
}

/* ---- ModR/M ---- */
static int seg_ovr = -1;
static int mod_, reg_, rm_;
static u32 ea_;                        /* linear address when mod != 3 */
static void modrm(void)
{
    u8 b = fetch8();
    u16 off = 0;
    int seg = DS;
    mod_ = b >> 6; reg_ = (b >> 3) & 7; rm_ = b & 7;
    if (mod_ == 3) return;
    switch (rm_) {
    case 0: off = R[BX] + R[SI]; break;
    case 1: off = R[BX] + R[DI]; break;
    case 2: off = R[BP] + R[SI]; seg = SS; break;
    case 3: off = R[BP] + R[DI]; seg = SS; break;
    case 4: off = R[SI]; break;
    case 5: off = R[DI]; break;
    case 6: if (mod_ == 0) off = fetch16(); else { off = R[BP]; seg = SS; } break;
    case 7: off = R[BX]; break;
    }
    if (mod_ == 1) off += (u16)(signed char)fetch8();
    else if (mod_ == 2) off += fetch16();
    if (seg_ovr >= 0) seg = seg_ovr;
    ea_ = lin(S[seg], off);
}
static u16 eaoff_last;                 /* for LEA */
static inline u8 get_rm8(void) { return mod_ == 3 ? r8(rm_) : rb(ea_); }
static inline u16 get_rm16(void) { return mod_ == 3 ? R[rm_] : rw(ea_); }
static inline void set_rm8(u8 v) { if (mod_ == 3) s8(rm_, v); else wb(ea_, v); }
static inline void set_rm16(u16 v) { if (mod_ == 3) R[rm_] = v; else ww(ea_, v); }

/* ---- shifts and rotates ---- */
static u32 shift(int op, u32 v, int n, int w)
{
    u32 m = w ? 0xFFFF : 0xFF, sb = w ? 0x8000 : 0x80;
    int bits = w ? 16 : 8, i;
    n &= 31;
    if (!n) return v;
    for (i = 0; i < n; i++) {
        u32 c;
        switch (op) {
        case 0: c = (v & sb) != 0; v = ((v << 1) | c) & m; fl = (fl & ~CF) | c; break;                 /* ROL */
        case 1: c = v & 1; v = (v >> 1) | (c ? sb : 0); fl = (fl & ~CF) | c; break;                     /* ROR */
        case 2: c = (v & sb) != 0; v = ((v << 1) | (fl & CF)) & m; fl = (fl & ~CF) | c; break;         /* RCL */
        case 3: c = v & 1; v = (v >> 1) | ((fl & CF) ? sb : 0); fl = (fl & ~CF) | c; break;            /* RCR */
        case 4: case 6: c = (v & sb) != 0; v = (v << 1) & m; fl = (fl & ~CF) | c; break;               /* SHL */
        case 5: c = v & 1; v >>= 1; fl = (fl & ~CF) | c; break;                                          /* SHR */
        case 7: c = v & 1; v = (v >> 1) | (v & sb); fl = (fl & ~CF) | c; break;                          /* SAR */
        }
    }
    (void)bits;
    if (op >= 4) { if (w) szp16((u16)v); else szp8((u8)v); }
    /* OF as the 8086 leaves it for the last step */
    fl &= ~OF;
    switch (op) {
    case 0: case 2: case 4: case 6: if ((((v & sb) != 0) ^ (fl & CF)) != 0) fl |= OF; break;
    case 1: case 3: if (((v ^ (v << 1)) & sb) != 0) fl |= OF; break;
    case 5: if (n == 1 && (((v << 1) ^ v) & sb) == 0 && (v & (sb >> 1))) fl |= OF; break;
    }
    return v;
}

/* ---- the operating system: DOS and BIOS services done here ---- */
#define TRAP_SEG 0xF000                /* IVT entries point at F000:n*2, where F1 n lies */
static int (*sbt_open)(const char *name, u8 **data, u32 *len);
static struct { u8 *data; u32 len, pos; int used; } files[8];
static u16 mem_top = 0x9000;           /* the capture buffer lives above: 9000:0000 */
static u16 next_free;                  /* a bump allocator for INT 21h 48h */
static u16 psp;
static int resident, exited;
static unsigned long ticks;
int trace_unknown = 0;
static void set_cf(int on) { u32 a = lin(S[SS], R[SP] + 4); u16 v = rw(a); v = on ? (v | CF) : (v & ~CF); ww(a, v); }
static void set_zf(int on) { u32 a = lin(S[SS], R[SP] + 4); u16 v = rw(a); v = on ? (v | ZF) : (v & ~ZF); ww(a, v); }

static void dos(void)
{
    u8 ah = (u8)(R[AX] >> 8);
    if (trace_unknown) {
        printf("[sbt] dos %02X ax=%04X bx=%04X cx=%04X dx=%04X ds=%04X es=%04X\n", ah, R[AX], R[BX], R[CX], R[DX], S[DS], S[ES]);
        if (ah == 9) { int i; printf("      \""); for (i = 0; i < 200 && rb(lin(S[DS], R[DX] + i)) != '$'; i++) putchar(rb(lin(S[DS], R[DX] + i))); printf("\"\n"); }
    }
    switch (ah) {
    case 0x02: case 0x06: case 0x09: set_cf(0); break;                       /* print: nobody looks */
    case 0x0B: R[AX] &= 0xFF00; break;                                      /* no key */
    case 0x19: R[AX] = (R[AX] & 0xFF00) | 2; break;                          /* drive C */
    case 0x1A: break;                                                       /* DTA */
    case 0x25: ww((R[AX] & 0xFF) * 4, R[DX]); ww((R[AX] & 0xFF) * 4 + 2, S[DS]); break;
    case 0x2A: R[CX] = 2026; R[DX] = 0x0C18; break;
    case 0x2C: R[CX] = 0x1200; R[DX] = 0; break;
    case 0x30: R[AX] = 0x1606; R[BX] = 0; R[CX] = 0; break;                 /* DOS 6.22 */
    case 0x33: R[DX] &= 0xFF00; break;
    case 0x35: { int n = R[AX] & 0xFF; R[BX] = rw(n * 4); S[ES] = rw(n * 4 + 2); break; }
    case 0x3D: case 0x3C: {                                                 /* open / create */
        char name[80]; int i, h;
        for (i = 0; i < 79 && rb(lin(S[DS], R[DX] + i)); i++) name[i] = (char)rb(lin(S[DS], R[DX] + i));
        name[i] = 0;
        for (h = 0; h < 8 && files[h].used; h++) ;
        if (h == 8 || ah == 0x3C || !sbt_open || !sbt_open(name, &files[h].data, &files[h].len)) { R[AX] = 2; set_cf(1); break; }
        files[h].used = 1; files[h].pos = 0; R[AX] = (u16)(h + 5); set_cf(0);
        if (trace_unknown) printf("[sbt] opened %s: %u bytes, first %02X %02X\n", name, files[h].len, files[h].data[0], files[h].data[1]);
        break;
    }
    case 0x3E: { int h = R[BX] - 5; if (h >= 0 && h < 8 && files[h].used) { free(files[h].data); files[h].used = 0; } set_cf(0); break; }
    case 0x3F: {
        int h = R[BX] - 5; u32 n, i;
        if (h < 0 || h >= 8 || !files[h].used) { R[AX] = 6; set_cf(1); break; }
        n = R[CX]; if (files[h].pos + n > files[h].len) n = files[h].len - files[h].pos;
        for (i = 0; i < n; i++) wb(lin(S[DS], R[DX] + i), files[h].data[files[h].pos + i]);
        files[h].pos += n; R[AX] = (u16)n; set_cf(0); break;
    }
    case 0x40: R[AX] = R[CX]; set_cf(0); break;                              /* write: accepted, dropped */
    case 0x42: {
        int h = R[BX] - 5; long p;
        if (h < 0 || h >= 8 || !files[h].used) { R[AX] = 6; set_cf(1); break; }
        p = (long)((u32)R[CX] << 16 | R[DX]);
        if ((R[AX] & 0xFF) == 1) p += files[h].pos; else if ((R[AX] & 0xFF) == 2) p += files[h].len;
        if (p < 0) p = 0;
        files[h].pos = (u32)p; R[DX] = (u16)(p >> 16); R[AX] = (u16)p; set_cf(0); break;
    }
    case 0x44: R[DX] = (R[BX] <= 2) ? 0x80D3 : 0x0002; set_cf(0); break;     /* ioctl: devices for 0-2, a file else */
    case 0x48: {                                                            /* allocate BX paragraphs */
        if ((u32)next_free + R[BX] > mem_top) { R[AX] = 8; R[BX] = (u16)(mem_top - next_free); set_cf(1); break; }
        R[AX] = next_free; next_free += R[BX]; set_cf(0); break;
    }
    case 0x49: set_cf(0); break;
    case 0x4A: {                                                            /* resize the block at ES */
        if (S[ES] == psp) {         /* a bump allocator never gives memory back, so only growing matters */
            if ((u32)psp + R[BX] > mem_top) { R[BX] = (u16)(mem_top - psp); R[AX] = 8; set_cf(1); break; }
            if ((u16)(psp + R[BX]) > next_free) next_free = (u16)(psp + R[BX]);
        }
        set_cf(0); break;
    }
    case 0x4B: {                                                            /* load overlay (AL=3): the speech driver */
        char name[80]; int i; u8 *d; u32 n, hdr, img, k;
        u16 seg = rw(lin(S[ES], R[BX])), fac = rw(lin(S[ES], R[BX] + 2));
        if ((R[AX] & 0xFF) != 3) { R[AX] = 1; set_cf(1); break; }
        for (i = 0; i < 79 && rb(lin(S[DS], R[DX] + i)); i++) name[i] = (char)rb(lin(S[DS], R[DX] + i));
        name[i] = 0;
        if (!sbt_open || !sbt_open(name, &d, &n)) { R[AX] = 2; set_cf(1); break; }
        if (n > 28 && d[0] == 'M' && d[1] == 'Z') {
            hdr = (u32)(d[8] | d[9] << 8) * 16; img = (u32)(d[4] | d[5] << 8) * 512;
            if (d[2] | d[3] << 8) img -= 512 - (d[2] | d[3] << 8);
            if (img > n) img = n;
            for (k = hdr; k < img; k++) wb(lin(seg, (u16)(k - hdr)), d[k]);
            for (k = 0; k < (u32)(d[6] | d[7] << 8); k++) {
                u32 r = (u32)(d[24] | d[25] << 8) + k * 4;
                u32 a = lin((u16)(seg + (d[r + 2] | d[r + 3] << 8)), (u16)(d[r] | d[r + 1] << 8));
                ww(a, (u16)(rw(a) + fac));
            }
        } else for (k = 0; k < n; k++) wb(lin(seg, (u16)k), d[k]);
        free(d); set_cf(0); break;
    }
    case 0x31: resident = 1; next_free = (u16)(psp + R[DX]); halted = 1; break;
    case 0x4C: case 0x00: exited = 1; halted = 1; break;
    case 0x62: case 0x51: R[BX] = psp; break;
    case 0x4E: case 0x4F: R[AX] = 18; set_cf(1); break;
    case 0x58: R[AX] = 0; set_cf(0); break;
    default: set_cf(1); R[AX] = 1; break;
    }
}

static void service(int n)
{
    switch (n) {
    case 0x21: dos(); break;
    case 0x2F: break;                         /* nothing else resident: AX left as it came */
    case 0x10: break;
    case 0x11: R[AX] = 0x0026; break;
    case 0x12: R[AX] = 640; break;
    case 0x15: set_cf(1); R[AX] = (R[AX] & 0xFF) | 0x8600; break;
    case 0x16: R[AX] = 0; set_zf(1); break;
    case 0x1A: if ((R[AX] >> 8) == 0) { R[CX] = (u16)(ticks >> 16); R[DX] = (u16)ticks; R[AX] &= 0xFF00; } break;
    case 0x08: ticks++; ww(0x46C, (u16)ticks); ww(0x46E, (u16)(ticks >> 16)); break;
    case 0x1C: case 0x28: case 0x33: case 0x67: break;
    default: if (trace_unknown) printf("[sbt] int %02Xh ax=%04X\n", n, R[AX]); break;
    }
}

static u8 port_in(u16 p)
{
    switch (p) {
    case 0x61: return 0x20;
    case 0x40: case 0x41: case 0x42: return (u8)(icount >> 4);
    case 0x3DA: return (u8)((icount >> 10) & 8 ? 9 : 0);
    case 0x22E: case 0x22A: return 0xFF;
    default: return 0xFF;
    }
}
static void port_out(u16 p, u8 v) { (void)p; (void)v; }

static void interrupt(int n)
{
    push(fl); push(S[CS]); push(ip);
    fl &= ~(IFL | TF);
    ip = rw(n * 4); S[CS] = rw(n * 4 + 2);
}

/* ---- one instruction ---- */
static void step(void)
{
    u8 op;
    int rep = 0;
    seg_ovr = -1;
again:
    op = fetch8();
    switch (op) {
    case 0x26: seg_ovr = ES; goto again;
    case 0x2E: seg_ovr = CS; goto again;
    case 0x36: seg_ovr = SS; goto again;
    case 0x3E: seg_ovr = DS; goto again;
    case 0xF0: goto again;
    case 0xF2: rep = 2; goto again;
    case 0xF3: rep = 1; goto again;

    case 0x00: case 0x08: case 0x10: case 0x18: case 0x20: case 0x28: case 0x30: case 0x38:
        modrm(); { u8 r = (u8)alu(op >> 3, get_rm8(), r8(reg_), 0); if ((op >> 3) != 7) set_rm8(r); } break;
    case 0x01: case 0x09: case 0x11: case 0x19: case 0x21: case 0x29: case 0x31: case 0x39:
        modrm(); { u16 r = (u16)alu(op >> 3, get_rm16(), R[reg_], 1); if ((op >> 3) != 7) set_rm16(r); } break;
    case 0x02: case 0x0A: case 0x12: case 0x1A: case 0x22: case 0x2A: case 0x32: case 0x3A:
        modrm(); { u8 r = (u8)alu(op >> 3, r8(reg_), get_rm8(), 0); if ((op >> 3) != 7) s8(reg_, r); } break;
    case 0x03: case 0x0B: case 0x13: case 0x1B: case 0x23: case 0x2B: case 0x33: case 0x3B:
        modrm(); { u16 r = (u16)alu(op >> 3, R[reg_], get_rm16(), 1); if ((op >> 3) != 7) R[reg_] = r; } break;
    case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x34: case 0x3C:
        { u8 r = (u8)alu(op >> 3, (u8)R[AX], fetch8(), 0); if ((op >> 3) != 7) s8(0, r); } break;
    case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x35: case 0x3D:
        { u16 r = (u16)alu(op >> 3, R[AX], fetch16(), 1); if ((op >> 3) != 7) R[AX] = r; } break;

    case 0x06: push(S[ES]); break;  case 0x07: S[ES] = pop(); break;
    case 0x0E: push(S[CS]); break;
    case 0x16: push(S[SS]); break;  case 0x17: S[SS] = pop(); break;
    case 0x1E: push(S[DS]); break;  case 0x1F: S[DS] = pop(); break;

    case 0x27: { u8 a = (u8)R[AX]; int c = fl & CF;
        if ((a & 0xF) > 9 || (fl & AF)) { a += 6; fl |= AF; } else fl &= ~AF;
        if ((u8)R[AX] > 0x99 || c) { a += 0x60; fl |= CF; } else fl &= ~CF;
        s8(0, a); szp8(a); break; }
    case 0x2F: { u8 a = (u8)R[AX], o = a; int c = fl & CF;
        if ((a & 0xF) > 9 || (fl & AF)) { a -= 6; fl |= AF; } else fl &= ~AF;
        if (o > 0x99 || c) { a -= 0x60; fl |= CF; } else fl &= ~CF;
        s8(0, a); szp8(a); break; }
    case 0x37: if ((R[AX] & 0xF) > 9 || (fl & AF)) { R[AX] += 0x106; fl |= AF | CF; } else fl &= ~(AF | CF); R[AX] &= 0xFF0F; break;
    case 0x3F: if ((R[AX] & 0xF) > 9 || (fl & AF)) { R[AX] -= 6; R[AX] = (u16)((R[AX] & 0x00FF) | ((R[AX] - 0x100) & 0xFF00)); fl |= AF | CF; } else fl &= ~(AF | CF); R[AX] &= 0xFF0F; break;

    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        { u16 c = fl & CF; R[op & 7] = (u16)alu(0, R[op & 7], 1, 1); fl = (fl & ~CF) | c; } break;
    case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F:
        { u16 c = fl & CF; R[op & 7] = (u16)alu(5, R[op & 7], 1, 1); fl = (fl & ~CF) | c; } break;
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x55: case 0x56: case 0x57: push(R[op & 7]); break;
    case 0x54: { u16 v = R[SP] - 2; push(v); } break;      /* the 186 pushes SP as it is after */
    case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F: R[op & 7] = pop(); break;

    case 0x60: { u16 sp = R[SP]; push(R[AX]); push(R[CX]); push(R[DX]); push(R[BX]); push(sp); push(R[BP]); push(R[SI]); push(R[DI]); } break;
    case 0x61: R[DI] = pop(); R[SI] = pop(); R[BP] = pop(); pop(); R[BX] = pop(); R[DX] = pop(); R[CX] = pop(); R[AX] = pop(); break;
    case 0x62: modrm(); break;                                         /* BOUND: never out of bounds here */
    case 0x68: push(fetch16()); break;
    case 0x6A: push((u16)(signed char)fetch8()); break;
    case 0x69: case 0x6B: {
        int a, b; long r;
        modrm(); a = (short)get_rm16(); b = op == 0x69 ? (short)fetch16() : (signed char)fetch8();
        r = (long)a * b; R[reg_] = (u16)r;
        if (r != (short)r) fl |= CF | OF; else fl &= ~(CF | OF);
        break; }
    case 0x6C: case 0x6D: case 0x6E: case 0x6F: goto string_op;

    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
    case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F: {
        signed char d = (signed char)fetch8(); int c;
        switch ((op >> 1) & 7) {
        case 0: c = fl & OF; break;
        case 1: c = fl & CF; break;
        case 2: c = fl & ZF; break;
        case 3: c = fl & (CF | ZF); break;
        case 4: c = fl & SF; break;
        case 5: c = fl & PF; break;
        case 6: c = !(fl & SF) != !(fl & OF); break;
        default: c = (fl & ZF) || (!(fl & SF) != !(fl & OF)); break;
        }
        if (op & 1) c = !c;
        if (c) ip += d;
        break; }

    case 0x80: case 0x82: modrm(); { int o = reg_; u8 r = (u8)alu(o, get_rm8(), fetch8(), 0); if (o != 7) set_rm8(r); } break;
    case 0x81: modrm(); { int o = reg_; u16 r = (u16)alu(o, get_rm16(), fetch16(), 1); if (o != 7) set_rm16(r); } break;
    case 0x83: modrm(); { int o = reg_; u16 r = (u16)alu(o, get_rm16(), (u16)(signed char)fetch8(), 1); if (o != 7) set_rm16(r); } break;
    case 0x84: modrm(); alu(4, get_rm8(), r8(reg_), 0); break;
    case 0x85: modrm(); alu(4, get_rm16(), R[reg_], 1); break;
    case 0x86: modrm(); { u8 t = get_rm8(); set_rm8(r8(reg_)); s8(reg_, t); } break;
    case 0x87: modrm(); { u16 t = get_rm16(); set_rm16(R[reg_]); R[reg_] = t; } break;
    case 0x88: modrm(); set_rm8(r8(reg_)); break;
    case 0x89: modrm(); set_rm16(R[reg_]); break;
    case 0x8A: modrm(); s8(reg_, get_rm8()); break;
    case 0x8B: modrm(); R[reg_] = get_rm16(); break;
    case 0x8C: modrm(); set_rm16(S[reg_ & 3]); break;
    case 0x8D: {                                                   /* LEA: the offset, not the address */
        u8 b = rb(lin(S[CS], ip)); int md = b >> 6, rm = b & 7; u16 off = 0;
        ip++; reg_ = (b >> 3) & 7;
        switch (rm) { case 0: off = R[BX] + R[SI]; break; case 1: off = R[BX] + R[DI]; break; case 2: off = R[BP] + R[SI]; break;
            case 3: off = R[BP] + R[DI]; break; case 4: off = R[SI]; break; case 5: off = R[DI]; break;
            case 6: off = md == 0 ? fetch16() : R[BP]; break; case 7: off = R[BX]; break; }
        if (md == 1) off += (u16)(signed char)fetch8(); else if (md == 2) off += fetch16();
        if (md == 3) off = R[rm];
        R[reg_] = off; break; }
    case 0x8E: modrm(); S[reg_ & 3] = get_rm16(); break;
    case 0x8F: modrm(); set_rm16(pop()); break;
    case 0x90: break;
    case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: { u16 t = R[AX]; R[AX] = R[op & 7]; R[op & 7] = t; } break;
    case 0x98: R[AX] = (u16)(signed char)(u8)R[AX]; break;
    case 0x99: R[DX] = (R[AX] & 0x8000) ? 0xFFFF : 0; break;
    case 0x9A: { u16 o = fetch16(), sg = fetch16(); push(S[CS]); push(ip); S[CS] = sg; ip = o; } break;
    case 0x9B: break;
    case 0x9C: push((u16)(fl | 0xF002)); break;
    case 0x9D: fl = pop() & 0x0FD5; break;
    case 0x9E: fl = (fl & 0xFF00) | (R[AX] >> 8 & 0xD5); break;
    case 0x9F: s8(4, (u8)(fl | 2)); break;
    case 0xA0: s8(0, rb(lin(S[seg_ovr >= 0 ? seg_ovr : DS], fetch16()))); break;
    case 0xA1: R[AX] = rw(lin(S[seg_ovr >= 0 ? seg_ovr : DS], fetch16())); break;
    case 0xA2: wb(lin(S[seg_ovr >= 0 ? seg_ovr : DS], fetch16()), (u8)R[AX]); break;
    case 0xA3: ww(lin(S[seg_ovr >= 0 ? seg_ovr : DS], fetch16()), R[AX]); break;
    case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
    string_op: {
        int w = op & 1, d = (fl & DF) ? -(1 + w) : (1 + w), src = seg_ovr >= 0 ? seg_ovr : DS;
        if (rep && !R[CX]) break;
        for (;;) {
            switch (op) {
            case 0xA4: wb(lin(S[ES], R[DI]), rb(lin(S[src], R[SI]))); R[SI] += d; R[DI] += d; break;
            case 0xA5: ww(lin(S[ES], R[DI]), rw(lin(S[src], R[SI]))); R[SI] += d; R[DI] += d; break;
            case 0xA6: alu(7, rb(lin(S[src], R[SI])), rb(lin(S[ES], R[DI])), 0); R[SI] += d; R[DI] += d; break;
            case 0xA7: alu(7, rw(lin(S[src], R[SI])), rw(lin(S[ES], R[DI])), 1); R[SI] += d; R[DI] += d; break;
            case 0xAA: wb(lin(S[ES], R[DI]), (u8)R[AX]); R[DI] += d; break;
            case 0xAB: ww(lin(S[ES], R[DI]), R[AX]); R[DI] += d; break;
            case 0xAC: s8(0, rb(lin(S[src], R[SI]))); R[SI] += d; break;
            case 0xAD: R[AX] = rw(lin(S[src], R[SI])); R[SI] += d; break;
            case 0xAE: alu(7, (u8)R[AX], rb(lin(S[ES], R[DI])), 0); R[DI] += d; break;
            case 0xAF: alu(7, R[AX], rw(lin(S[ES], R[DI])), 1); R[DI] += d; break;
            case 0x6C: wb(lin(S[ES], R[DI]), port_in(R[DX])); R[DI] += d; break;
            case 0x6D: ww(lin(S[ES], R[DI]), port_in(R[DX])); R[DI] += d; break;
            case 0x6E: port_out(R[DX], rb(lin(S[src], R[SI]))); R[SI] += d; break;
            case 0x6F: port_out(R[DX], (u8)rw(lin(S[src], R[SI]))); R[SI] += d; break;
            }
            if (!rep) break;
            if (--R[CX] == 0) break;
            if (op == 0xA6 || op == 0xA7 || op == 0xAE || op == 0xAF) {
                if (rep == 1 && !(fl & ZF)) break;
                if (rep == 2 && (fl & ZF)) break;
            }
            icount++;
        }
        break; }
    case 0xA8: alu(4, (u8)R[AX], fetch8(), 0); break;
    case 0xA9: alu(4, R[AX], fetch16(), 1); break;
    case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7: s8(op & 7, fetch8()); break;
    case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF: R[op & 7] = fetch16(); break;
    case 0xC0: modrm(); { int o = reg_; u8 v = get_rm8(); int n = fetch8(); set_rm8((u8)shift(o, v, n, 0)); } break;
    case 0xC1: modrm(); { int o = reg_; u16 v = get_rm16(); int n = fetch8(); set_rm16((u16)shift(o, v, n, 1)); } break;
    case 0xC2: { u16 n = fetch16(); ip = pop(); R[SP] += n; } break;
    case 0xC3: ip = pop(); break;
    case 0xC4: modrm(); R[reg_] = rw(ea_); S[ES] = rw(ea_ + 2); break;
    case 0xC5: modrm(); R[reg_] = rw(ea_); S[DS] = rw(ea_ + 2); break;
    case 0xC6: modrm(); set_rm8(fetch8()); break;
    case 0xC7: modrm(); set_rm16(fetch16()); break;
    case 0xC8: { u16 n = fetch16(); u8 lv = fetch8() & 31; u16 fp; push(R[BP]); fp = R[SP];
        if (lv) { int i; for (i = 1; i < lv; i++) { R[BP] -= 2; push(rw(lin(S[SS], R[BP]))); } push(fp); }
        R[BP] = fp; R[SP] -= n; } break;
    case 0xC9: R[SP] = R[BP]; R[BP] = pop(); break;
    case 0xCA: { u16 n = fetch16(); ip = pop(); S[CS] = pop(); R[SP] += n; } break;
    case 0xCB: ip = pop(); S[CS] = pop(); break;
    case 0xCC: interrupt(3); break;
    case 0xCD: interrupt(fetch8()); break;
    case 0xCE: if (fl & OF) interrupt(4); break;
    case 0xCF: ip = pop(); S[CS] = pop(); fl = pop() & 0x0FD5; break;
    case 0xD0: modrm(); set_rm8((u8)shift(reg_, get_rm8(), 1, 0)); break;
    case 0xD1: modrm(); set_rm16((u16)shift(reg_, get_rm16(), 1, 1)); break;
    case 0xD2: modrm(); set_rm8((u8)shift(reg_, get_rm8(), (u8)R[CX], 0)); break;
    case 0xD3: modrm(); set_rm16((u16)shift(reg_, get_rm16(), (u8)R[CX], 1)); break;
    case 0xD4: { u8 b = fetch8(), a = (u8)R[AX]; if (!b) { interrupt(0); break; } R[AX] = (u16)((a / b) << 8 | (a % b)); szp8((u8)R[AX]); } break;
    case 0xD5: { u8 b = fetch8(); u8 a = (u8)((R[AX] & 0xFF) + (R[AX] >> 8) * b); R[AX] = a; szp8(a); } break;
    case 0xD6: s8(0, (fl & CF) ? 0xFF : 0); break;
    case 0xD7: s8(0, rb(lin(S[seg_ovr >= 0 ? seg_ovr : DS], (u16)(R[BX] + (u8)R[AX])))); break;
    case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF: modrm(); break;   /* no FPU */
    case 0xE0: { signed char d = (signed char)fetch8(); if (--R[CX] && !(fl & ZF)) ip += d; } break;
    case 0xE1: { signed char d = (signed char)fetch8(); if (--R[CX] && (fl & ZF)) ip += d; } break;
    case 0xE2: { signed char d = (signed char)fetch8(); if (--R[CX]) ip += d; } break;
    case 0xE3: { signed char d = (signed char)fetch8(); if (!R[CX]) ip += d; } break;
    case 0xE4: s8(0, port_in(fetch8())); break;
    case 0xE5: { u8 p = fetch8(); R[AX] = (u16)(port_in(p) | port_in(p + 1) << 8); } break;
    case 0xE6: port_out(fetch8(), (u8)R[AX]); break;
    case 0xE7: { u8 p = fetch8(); port_out(p, (u8)R[AX]); port_out(p + 1, (u8)(R[AX] >> 8)); } break;
    case 0xE8: { u16 d = fetch16(); push(ip); ip += d; } break;
    case 0xE9: { u16 d = fetch16(); ip += d; } break;
    case 0xEA: { u16 o = fetch16(), sg = fetch16(); ip = o; S[CS] = sg; } break;
    case 0xEB: { signed char d = (signed char)fetch8(); ip += d; } break;
    case 0xEC: s8(0, port_in(R[DX])); break;
    case 0xED: R[AX] = (u16)(port_in(R[DX]) | port_in(R[DX] + 1) << 8); break;
    case 0xEE: port_out(R[DX], (u8)R[AX]); break;
    case 0xEF: port_out(R[DX], (u8)R[AX]); port_out(R[DX] + 1, (u8)(R[AX] >> 8)); break;
    case 0xF1: {                                                      /* our trap: a BIOS or DOS service */
        int n = fetch8();
        service(n);
        ip = pop(); S[CS] = pop(); { u16 f = pop(); fl = (f & 0x0FD5); }
        break; }
    case 0xF4: halted = 1; break;
    case 0xF5: fl ^= CF; break;
    case 0xF6: modrm(); {
        u8 v = get_rm8();
        switch (reg_) {
        case 0: case 1: alu(4, v, fetch8(), 0); break;
        case 2: set_rm8((u8)~v); break;
        case 3: { u8 r = (u8)alu(5, 0, v, 0); set_rm8(r); if (v) fl |= CF; else fl &= ~CF; } break;
        case 4: R[AX] = (u16)((u8)R[AX] * v); if (R[AX] >> 8) fl |= CF | OF; else fl &= ~(CF | OF); break;
        case 5: { short r = (short)((signed char)(u8)R[AX] * (signed char)v); R[AX] = (u16)r; if (r != (signed char)r) fl |= CF | OF; else fl &= ~(CF | OF); } break;
        case 6: { u16 a = R[AX]; if (!v || a / v > 0xFF) { interrupt(0); break; } R[AX] = (u16)((a % v) << 8 | (a / v)); } break;
        case 7: { short a = (short)R[AX]; int q; if (!v) { interrupt(0); break; } q = a / (signed char)v; if (q > 127 || q < -128) { interrupt(0); break; } R[AX] = (u16)(((a % (signed char)v) & 0xFF) << 8 | (q & 0xFF)); } break;
        }
        break; }
    case 0xF7: modrm(); {
        u16 v = get_rm16();
        switch (reg_) {
        case 0: case 1: alu(4, v, fetch16(), 1); break;
        case 2: set_rm16((u16)~v); break;
        case 3: { u16 r = (u16)alu(5, 0, v, 1); set_rm16(r); if (v) fl |= CF; else fl &= ~CF; } break;
        case 4: { u32 r = (u32)R[AX] * v; R[AX] = (u16)r; R[DX] = (u16)(r >> 16); if (R[DX]) fl |= CF | OF; else fl &= ~(CF | OF); } break;
        case 5: { int r = (short)R[AX] * (short)v; R[AX] = (u16)r; R[DX] = (u16)(r >> 16); if (r != (short)r) fl |= CF | OF; else fl &= ~(CF | OF); } break;
        case 6: { u32 a = (u32)R[DX] << 16 | R[AX]; if (!v || a / v > 0xFFFF) { interrupt(0); break; } R[AX] = (u16)(a / v); R[DX] = (u16)(a % v); } break;
        case 7: { int a = (int)((u32)R[DX] << 16 | R[AX]), q; if (!v) { interrupt(0); break; } q = a / (short)v; if (q > 32767 || q < -32768) { interrupt(0); break; } R[AX] = (u16)q; R[DX] = (u16)(a % (short)v); } break;
        }
        break; }
    case 0xF8: fl &= ~CF; break;  case 0xF9: fl |= CF; break;
    case 0xFA: fl &= ~IFL; break; case 0xFB: fl |= IFL; break;
    case 0xFC: fl &= ~DF; break;  case 0xFD: fl |= DF; break;
    case 0xFE: modrm(); { u8 v = get_rm8(); u16 c = fl & CF;
        if (reg_ == 0) set_rm8((u8)alu(0, v, 1, 0)); else if (reg_ == 1) set_rm8((u8)alu(5, v, 1, 0));
        else { fault = 1; sprintf(faultmsg, "FE /%d", reg_); }
        fl = (fl & ~CF) | c; } break;
    case 0xFF: modrm(); {
        switch (reg_) {
        case 0: { u16 c = fl & CF; set_rm16((u16)alu(0, get_rm16(), 1, 1)); fl = (fl & ~CF) | c; } break;
        case 1: { u16 c = fl & CF; set_rm16((u16)alu(5, get_rm16(), 1, 1)); fl = (fl & ~CF) | c; } break;
        case 2: { u16 t = get_rm16(); push(ip); ip = t; } break;
        case 3: { u16 o = rw(ea_), sg = rw(ea_ + 2); push(S[CS]); push(ip); S[CS] = sg; ip = o; } break;
        case 4: ip = get_rm16(); break;
        case 5: { u16 o = rw(ea_), sg = rw(ea_ + 2); S[CS] = sg; ip = o; } break;
        case 6: push(get_rm16()); break;
        default: fault = 1; sprintf(faultmsg, "FF /7"); break;
        }
        break; }
    default:
        fault = 1;
        sprintf(faultmsg, "opcode %02X at %04X:%04X", op, S[CS], (u16)(ip - 1));
        break;
    }
}

/* run until the program halts, returns to the sentinel or gives up */
#define SENT_SEG 0xF000
#define SENT_OFF 0x0FF0
static int run(unsigned long long budget)
{
    unsigned long long end = icount + budget, next_tick = icount + 200000;
    halted = fault = 0;
    while (!halted && !fault) {
        if (S[CS] == SENT_SEG && ip == SENT_OFF) return 1;
        step();
        icount++;
        if (icount >= next_tick) {                 /* the 18.2 Hz timer, for anything that waits on it */
            next_tick = icount + 200000;
            if (fl & IFL) interrupt(8);
        }
        if (icount >= end) { fault = 1; sprintf(faultmsg, "ran too long at %04X:%04X", S[CS], ip); }
    }
    return !fault;
}

/* ---- the public part ---- */
static u16 blk_seg, blk_off, fn_seg, fn_off;
static int ready = 0;
#define BUF_SEG 0x9000

const char *sbt_error(void) { return faultmsg; }
unsigned long long sbt_instructions(void) { return icount; }

int sbt_init(const u8 *exe, u32 len, int (*open_file)(const char *, u8 **, u32 *))
{
    u32 hdr, image, i, load;
    u16 load_seg;
    int n;
    if (!M) M = calloc(MEMSZ, 1);
    if (!M || len < 32 || exe[0] != 'M' || exe[1] != 'Z') return 0;
    sbt_open = open_file;
    memset(M, 0, MEMSZ);
    /* the vector table: every interrupt to a trap of ours, which does the service and returns */
    for (n = 0; n < 256; n++) {
        ww(n * 4, (u16)(n * 2)); ww(n * 4 + 2, TRAP_SEG);
        M[lin(TRAP_SEG, n * 2)] = 0xF1; M[lin(TRAP_SEG, n * 2) + 1] = (u8)n;
    }
    M[lin(SENT_SEG, SENT_OFF)] = 0xF4;
    ww(0x413, 576);                                    /* conventional memory in KB, up to the capture buffer */
    /* the program: PSP at 0100, environment just below */
    psp = 0x0210;
    {   const char env[] = "COMSPEC=C:\\COMMAND.COM\0PATH=C:\\\0\0\1\0C:\\SBTALKER.EXE\0";
        memcpy(M + lin(0x0200, 0), env, sizeof env); }
    memset(M + lin(psp, 0), 0, 256);
    M[lin(psp, 0)] = 0xCD; M[lin(psp, 1)] = 0x20;
    ww(lin(psp, 2), BUF_SEG);
    ww(lin(psp, 0x2C), 0x0200);
    {   const char tail[] = " /dXMASCAP\r"; M[lin(psp, 0x80)] = (u8)(sizeof tail - 2); memcpy(M + lin(psp, 0x81), tail, sizeof tail - 1); }
    hdr = (u32)(exe[8] | exe[9] << 8) * 16;
    image = (u32)(exe[4] | exe[5] << 8) * 512;
    if (exe[2] | exe[3] << 8) image -= 512 - (exe[2] | exe[3] << 8);
    if (image > len) image = len;
    image -= hdr;
    load_seg = (u16)(psp + 0x10);
    load = lin(load_seg, 0);
    memcpy(M + load, exe + hdr, image);
    for (i = 0; i < (u32)(exe[6] | exe[7] << 8); i++) {
        u32 r = (u32)(exe[24] | exe[25] << 8) + i * 4;
        u16 off = (u16)(exe[r] | exe[r + 1] << 8), seg = (u16)(exe[r + 2] | exe[r + 3] << 8);
        u32 a = lin((u16)(load_seg + seg), off);
        ww(a, (u16)(rw(a) + load_seg));
    }
    S[SS] = (u16)(load_seg + (exe[14] | exe[15] << 8)); R[SP] = (u16)(exe[16] | exe[17] << 8);
    S[CS] = (u16)(load_seg + (exe[22] | exe[23] << 8)); ip = (u16)(exe[20] | exe[21] << 8);
    S[DS] = S[ES] = psp;
    R[AX] = R[BX] = R[CX] = R[DX] = R[SI] = R[DI] = R[BP] = 0;
    fl = 0x0202;
    next_free = (u16)(load_seg + (image + 15) / 16 + (exe[10] | exe[11] << 8));
    resident = exited = 0;
    /* the capture buffer, published in vector 6Eh as talker.c does */
    ww(lin(BUF_SEG, 0), 0);
    ww(0x6E * 4, 0); ww(0x6E * 4 + 2, BUF_SEG);
    run(400000000ULL);
    if (!resident) { if (!faultmsg[0]) sprintf(faultmsg, exited ? "SBTALKER exited without staying resident" : "SBTALKER did not finish loading"); return 0; }
    /* INT 2Fh AX=FBFBh: the TSR answers with its block */
    R[AX] = 0xFBFB;
    S[SS] = 0x0080; R[SP] = 0x0FFE;            /* a stack of our own, below the program */
    push(fl); push(SENT_SEG); push(SENT_OFF);
    ip = rw(0x2F * 4); S[CS] = rw(0x2F * 4 + 2);
    if (!run(10000000ULL) || R[AX] != 0) { if (!fault) sprintf(faultmsg, "INT 2Fh FBFBh not answered (AX=%04X)", R[AX]); return 0; }
    blk_seg = S[ES]; blk_off = R[BX];
    fn_off = rw(lin(blk_seg, blk_off + 4)); fn_seg = rw(lin(blk_seg, blk_off + 6));
    ready = fn_seg != 0;
    if (!ready) sprintf(faultmsg, "no speak entry in the block");
    return ready;
}

/* speak text; the 8-bit samples XMASCAP.DRV captured go to out (count returned), as talker.c's */
int sbt_say(const char *text, u8 *out, int cap)
{
    int n = (int)strlen(text), count;
    if (!ready) return -1;
    if (n > 250) n = 250;
    M[lin(blk_seg, blk_off + 0x20)] = (u8)n;
    memcpy(M + lin(blk_seg, blk_off + 0x21), text, n);
    ww(lin(BUF_SEG, 0), 0);
    R[AX] = (R[AX] & 0xFF00) | 7;
    S[DS] = S[ES] = blk_seg;
    S[SS] = 0x0080; R[SP] = 0x0FFE;
    fl = 0x0202;
    push(SENT_SEG); push(SENT_OFF);            /* a far call: retf comes back to the sentinel */
    S[CS] = fn_seg; ip = fn_off;
    if (!run(2000000000ULL)) return -1;
    count = rw(lin(BUF_SEG, 0));
    if (count > cap) count = cap;
    memcpy(out, M + lin(BUF_SEG, 2), count);
    return count;
}
