/* Compares the small NES of KATMAI.EXE (../nes.c) with agnes, the emulator the game was tested in.
 *   compare cpu ROM [N]                 every instruction, N random set-ups each (default 3000)
 *   compare play ROM INPUT FRAMES [-skip N] [-shots DIR f,f,f...] [-wav OURS.RAW AGNES.RAW]
 *                                       both play the same recorded game; memory and picture are
 *                                       compared after every frame.  -skip N: ours draws only one
 *                                       frame in N+1 (the memory must not care).
 * INPUT is what `wings2 run --input` takes: button@from-to,...
 * Build: see ../README.txt (it includes agnes.c itself, to look inside it). */
#include "agnes.c"
#include "../nes.h"
#include <stdio.h>

void nes_test_set(unsigned pc, unsigned a, unsigned x, unsigned y, unsigned sp, unsigned flags);
int nes_test_step(unsigned *pc, unsigned *a, unsigned *x, unsigned *y, unsigned *sp, unsigned *flags);
void nes_test_state(int *line, int *d, unsigned *v, unsigned *counter, unsigned *pipe);

static uint8_t *rom;
static long rom_size;
static uint32_t seed = 12345;
static unsigned rnd(void) { seed = seed * 1664525u + 1013904223u; return seed >> 8; }

static uint8_t *slurp(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    if (!f) { fprintf(stderr, "cannot read %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); *size = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(*size + 1);
    fread(b, 1, *size, f);
    b[*size] = 0;
    fclose(f);
    return b;
}

static int cpu_test(int rounds)
{
    agnes_t *ag = agnes_make();
    int op, n, bad = 0, tried = 0;
    agnes_load_ines_data(ag, rom, rom_size);
    nes_pk_space = malloc(rom_size);
    if (nes_load(rom, rom_size)) return 2;
    for (op = 0; op < 256; op++) {
        instruction_t *ins = instruction_get((uint8_t)op);
        for (n = 0; n < rounds; n++) {
            unsigned pc = 0x200 + rnd() % 0x5f0, a = rnd() & 255, x = rnd() & 255, y = rnd() & 255, sp = rnd() & 255, fl = rnd() & 0xcf;
            unsigned b1 = rnd() & 255, b2 = rnd() % 0x1f, p, q, mpc, ma, mx, my, msp, mfl;
            int i, ca, cm;
            for (i = 0; i < 0x800; i++) ag->ram[i] = (uint8_t)rnd();
            ag->ram[pc] = (uint8_t)op; ag->ram[pc + 1] = (uint8_t)b1; ag->ram[pc + 2] = (uint8_t)b2;
            p = rnd() & 255; q = rnd() % 0x1f;                          /* where a pointer points: inside the memory */
            if (ins->mode == ADDR_MODE_INDIRECT_X) { ag->ram[(b1 + x) & 255] = (uint8_t)p; ag->ram[(b1 + x + 1) & 255] = (uint8_t)q; }
            if (ins->mode == ADDR_MODE_INDIRECT_Y) { ag->ram[b1] = (uint8_t)p; ag->ram[(b1 + 1) & 255] = (uint8_t)q; }
            ag->ram[pc] = (uint8_t)op; ag->ram[pc + 1] = (uint8_t)b1; ag->ram[pc + 2] = (uint8_t)b2;
            memcpy(nes_ram, ag->ram, 0x800);
            ag->cpu.pc = (uint16_t)pc; ag->cpu.acc = (uint8_t)a; ag->cpu.x = (uint8_t)x; ag->cpu.y = (uint8_t)y; ag->cpu.sp = (uint8_t)sp;
            cpu_restore_flags(&ag->cpu, (uint8_t)fl);
            ag->cpu.interrupt = INTERRPUT_NONE; ag->cpu.stall = 0;
            nes_test_set(pc, a, x, y, sp, fl);
            ca = cpu_tick(&ag->cpu);
            cm = nes_test_step(&mpc, &ma, &mx, &my, &msp, &mfl);
            tried++;
            if (ca != cm || (ca && (mpc != ag->cpu.pc || ma != ag->cpu.acc || mx != ag->cpu.x || my != ag->cpu.y || msp != ag->cpu.sp ||
                                   mfl != cpu_get_flags(&ag->cpu) || memcmp(nes_ram, ag->ram, 0x800)))) {
                if (bad++ < 12)
                    printf("op %02X %s: pc %04X a %02X x %02X y %02X sp %02X p %02X bytes %02X %02X\n  agnes cyc %d pc %04X a %02X x %02X y %02X sp %02X p %02X\n  ours  cyc %d pc %04X a %02X x %02X y %02X sp %02X p %02X%s\n",
                           op, ins->name ? ins->name : "?", pc, a, x, y, sp, fl, b1, b2, ca, ag->cpu.pc, ag->cpu.acc, ag->cpu.x, ag->cpu.y, ag->cpu.sp, cpu_get_flags(&ag->cpu),
                           cm, mpc, ma, mx, my, msp, mfl, memcmp(nes_ram, ag->ram, 0x800) ? "  (memory differs)" : "");
            }
            if (!ca) break;
        }
    }
    printf("cpu: %d instructions run in both, %d differ\n", tried, bad);
    return bad != 0;
}

typedef struct { int button, from, to; } hold_t;
static hold_t holds[4096];
static int nholds;

static void parse_input(char *s)
{
    static const char *names[] = { "left", "right", "up", "down", "a", "b", "start", "select" };
    static const int bits[] = { NES_LEFT, NES_RIGHT, NES_UP, NES_DOWN, NES_A, NES_B, NES_START, NES_SELECT };
    char *tok = strtok(s, ", \r\n");
    for (; tok; tok = strtok(0, ", \r\n")) {
        char *at = strchr(tok, '@'), *dash;
        int second = 0, i;
        if (!at) continue;
        *at = 0;
        if (!strncmp(tok, "2:", 2)) { second = 1; tok += 2; }
        for (i = 0; i < 8; i++) if (!strcmp(tok, names[i])) break;
        if (i == 8) { fprintf(stderr, "unknown button %s\n", tok); exit(2); }
        dash = strchr(at + 1, '-');
        holds[nholds].button = bits[i] << (second ? 8 : 0);
        holds[nholds].from = atoi(at + 1);
        holds[nholds].to = dash ? atoi(dash + 1) : holds[nholds].from + 1;
        nholds++;
    }
}

static unsigned pads(int f)
{
    unsigned b = 0;
    int i;
    for (i = 0; i < nholds; i++) if (f >= holds[i].from && f < holds[i].to) b |= holds[i].button;
    return b;
}

static void bmp(const char *path, int ours, const agnes_t *ag)
{
    FILE *f = fopen(path, "wb");
    uint8_t h[54] = { 'B', 'M' };
    int x, y, size = 54 + 256 * 240 * 3;
    if (!f) return;
    h[2] = size; h[3] = size >> 8; h[4] = size >> 16; h[10] = 54; h[14] = 40; h[18] = 0; h[19] = 1; h[22] = 240; h[26] = 1; h[28] = 24;
    fwrite(h, 1, 54, f);
    for (y = 239; y >= 0; y--)
        for (x = 0; x < 256; x++) {
            int c = ours ? NES_ROW(y)[x] : ag->ppu.screen_buffer[y * 256 + x] & 0x3f;
            fputc(nes_rgb[c][2], f); fputc(nes_rgb[c][1], f); fputc(nes_rgb[c][0], f);
        }
    fclose(f);
}

static unsigned long crc32(unsigned long c, const unsigned char *p, long n)
{
    int k;
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8; k++) c = (c >> 1) ^ (0xedb88320UL & (0 - (c & 1)));
    }
    return ~c & 0xffffffffUL;
}

static FILE *wav_ours, *wav_agnes;      /* -wav: the sound of both, raw: ours 22050 Hz unsigned 8 bit, agnes 44100 Hz signed 16 bit */

static int play(int frames, int skip, const char *dir, char *shots)
{
    agnes_t *ag = agnes_make();
    int f, ram_bad = -1, pic_frames = 0, state_bad = -1, drawn = 0, shot[64], nshot = 0, i;
    long pic_pixels = 0;
    unsigned long ours_instr = 0, agnes_instr = 0, worst = 0;
    for (; shots; shots = strchr(shots, ',') ? strchr(shots, ',') + 1 : 0) if (nshot < 64) shot[nshot++] = atoi(shots);
    agnes_set_sample_rate(ag, 44100);
    if (!agnes_load_ines_data(ag, rom, rom_size)) { fprintf(stderr, "agnes cannot load the ROM\n"); return 2; }
    nes_pk_space = malloc(rom_size);
    if (nes_load(rom, rom_size)) return 2;
    for (f = 0; f < frames; f++) {
        unsigned p = pads(f), v, counter, pipe[4];
        int line, d, x, y, draw = skip ? f % (skip + 1) == 0 : 1, diff = 0;
        unsigned long before = nes_instr;
        agnes_input_t in[2];
        float buf[4096];
        memset(in, 0, sizeof in);
        for (i = 0; i < 2; i++) {
            unsigned b = (p >> (8 * i)) & 255;
            in[i].a = b & NES_A; in[i].b = (b & NES_B) != 0; in[i].select = (b & NES_SELECT) != 0; in[i].start = (b & NES_START) != 0;
            in[i].up = (b & NES_UP) != 0; in[i].down = (b & NES_DOWN) != 0; in[i].left = (b & NES_LEFT) != 0; in[i].right = (b & NES_RIGHT) != 0;
            nes_pad[i] = (uint8_t)b;
        }
        agnes_set_input(ag, &in[0], &in[1]);
        {   /* agnes_next_frame, counting instructions */
            bool nf = false;
            while (!nf) {
                if (!ag->cpu.stall) agnes_instr++;
                if (!agnes_tick(ag, &nf)) { printf("agnes: the game crashed at frame %d\n", f + 1); return 1; }
            }
        }
        {
            size_t k, got;
            while ((got = agnes_read_audio(ag, buf, 4096)) > 0)
                for (k = 0; wav_agnes && k < got; k++) { short v = (short)(buf[k] * 30000); fwrite(&v, 2, 1, wav_agnes); }
        }
        if (!nes_frame(draw)) { printf("ours: the game crashed at frame %d\n", f + 1); return 1; }
        ours_instr += nes_instr - before;
        if (wav_ours) {
            static uint8_t snd[400];
            int k = f & 1 ? 368 : 367;      /* 22050 / 60 */
            nes_audio(snd, k);
            fwrite(snd, 1, k, wav_ours);
        }
        if (nes_instr - before > worst) worst = nes_instr - before;
        if (ram_bad < 0 && (memcmp(ag->ram, nes_ram, 0x800) || memcmp(ag->mapper.m4.prg_ram, nes_sram, 0x2000))) {
            ram_bad = f + 1;
            for (i = 0; i < 0x800; i++) if (ag->ram[i] != nes_ram[i]) { printf("frame %d: memory $%04X is %02X in agnes, %02X in ours\n", f + 1, i, ag->ram[i], nes_ram[i]); break; }
            for (i = 0; i < 0x2000; i++) if (ag->mapper.m4.prg_ram[i] != nes_sram[i]) { printf("frame %d: memory $%04X is %02X in agnes, %02X in ours\n", f + 1, 0x6000 + i, ag->mapper.m4.prg_ram[i], nes_sram[i]); break; }
        }
        nes_test_state(&line, &d, &v, &counter, pipe);
        if (state_bad < 0 && (line != ag->ppu.scanline || d != ag->ppu.dot || v != ag->ppu.regs.v || counter != ag->mapper.m4.counter ||
                              pipe[0] != ag->ppu.bg_lo_shift || pipe[1] != ag->ppu.bg_hi_shift || pipe[2] != ag->ppu.at_shift || pipe[3] != (ag->ppu.at_latch & 3u))) {
            state_bad = f + 1;
            printf("frame %d: picture chip at line %d dot %d v %04X counter %d in agnes, line %d dot %d v %04X counter %d in ours\n", f + 1,
                   ag->ppu.scanline, ag->ppu.dot, ag->ppu.regs.v, ag->mapper.m4.counter, line, d, v, counter);
        }
        if (draw) {
            drawn++;
            for (y = 0; y < 240; y++)
                for (x = 0; x < 256; x++)
                    if ((ag->ppu.screen_buffer[y * 256 + x] & 0x3f) != NES_ROW(y)[x]) {
                        if (!diff && pic_frames < 5) printf("frame %d: pixel %d,%d is %02X in agnes, %02X in ours\n", f + 1, x, y, ag->ppu.screen_buffer[y * 256 + x] & 0x3f, NES_ROW(y)[x]);
                        diff++;
                    }
            if (diff) { pic_frames++; pic_pixels += diff; }
        }
        for (i = 0; i < nshot; i++)
            if (shot[i] == f + 1 && dir) {
                char path[600];
                sprintf(path, "%s/f%05d-agnes.bmp", dir, f + 1); bmp(path, 0, ag);
                sprintf(path, "%s/f%05d-ours.bmp", dir, f + 1); bmp(path, 1, ag);
            }
    }
    printf("play: %d frames. memory: %s", frames, ram_bad < 0 ? "the same after every frame" : "DIFFERS");
    if (ram_bad >= 0) printf(" from frame %d", ram_bad);
    printf(". picture chip state: %s. pictures: %d of %d drawn frames differ (%ld pixels).\n", state_bad < 0 ? "the same" : "DIFFERS", pic_frames, drawn, pic_pixels);
    printf("instructions a frame: agnes %lu, ours %lu on average, %lu at most\n", agnes_instr / frames, ours_instr / frames, worst);
    {
        unsigned long c = 0;
        int y;
        for (y = 0; y < 240; y++) c = crc32(c, NES_ROW(y), 256);
        printf("at the end, as KATMAI.EXE prints them: memory %08lX picture %08lX\n", crc32(crc32(0, nes_ram, 0x800), nes_sram, 0x2000), c);
    }
    return ram_bad >= 0 || state_bad >= 0 || pic_frames;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "cpu")) {
        rom = slurp(argv[2], &rom_size);
        return cpu_test(argc > 3 ? atoi(argv[3]) : 3000);
    }
    if (argc >= 5 && !strcmp(argv[1], "play")) {
        long n;
        int skip = 0, i;
        const char *dir = 0;
        char *shots = 0;
        rom = slurp(argv[2], &rom_size);
        parse_input((char *)slurp(argv[3], &n));
        for (i = 5; i < argc; i++) {
            if (!strcmp(argv[i], "-skip") && i + 1 < argc) skip = atoi(argv[++i]);
            else if (!strcmp(argv[i], "-shots") && i + 2 < argc) { dir = argv[i + 1]; shots = argv[i + 2]; i += 2; }
            else if (!strcmp(argv[i], "-wav") && i + 2 < argc) { wav_ours = fopen(argv[i + 1], "wb"); wav_agnes = fopen(argv[i + 2], "wb"); nes_audio_rate(22050); i += 2; }
        }
        return play(atoi(argv[4]), skip, dir, shots);
    }
    fprintf(stderr, "usage: compare cpu ROM [N] | compare play ROM INPUT FRAMES [-skip N] [-shots DIR f,f,...]\n");
    return 2;
}
