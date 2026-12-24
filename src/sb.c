/* Sound Blaster 16 (and SB Pro/2.0 8-bit fallback) auto-init DMA output.
 * The IRQ handler only acknowledges and counts blocks; mixing happens in
 * sb_update() from the main loop so no FPU work runs at interrupt time. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <sys/nearptr.h>
#include <sys/farptr.h>
#include <math.h>
#include "xmas.h"

#define RATE 22050
/* The DMA buffer is a ring of small blocks.  Normally the mixer stays only a few
 * blocks ahead of the card (low latency); before something that stalls the main
 * loop (speech synthesis) sb_prefill() mixes the whole ring ahead, about half a
 * second, so the sound carries on instead of stuttering. */
#define FRAMES 512                  /* frames per block (~23 ms) */
#define MAXBLOCKS 24
#define LEAD 4                      /* blocks kept mixed ahead on a machine that keeps up */
#define LEAD_MAX 12                 /* ... and at most this many where it does not (~280 ms) */
#define STEADY 900                  /* passes without a gap before we go back to low latency */
static int nblocks = MAXBLOCKS;

static int sb_base = 0x220, sb_irq = 7, sb_dma8 = 1, sb_dma16 = 5;
static int bits16 = 0, stereo = 1, ok = 0, dspver = 0;
static volatile unsigned long irq_count = 0;
static volatile int ack_port = 0x22E, irq_num = 7;
static unsigned long mixed = 0;
static int dos_sel = 0;
static unsigned long dma_phys = 0;
static unsigned char *dma_buf = NULL;
static int half_bytes;
static _go32_dpmi_seginfo old_isr, new_isr;
static int isr_vec = 0, isr_installed = 0;
static short mixbuf[FRAMES * 2];
static double irq_t0 = 0;
static unsigned long irq_n0 = 0, irq_b0 = 0;
static int irq_rate10 = -1, irq_brate10 = -1, rate_seen = 0, rate_fixed = 0;

static void dsp_write(int v)
{
    int guard = 0;
    while ((inportb(sb_base + 0xC) & 0x80) && ++guard < 100000) ;
    outportb(sb_base + 0xC, v);
}

static int dsp_read(void)
{
    int guard = 0;
    while (!(inportb(sb_base + 0xE) & 0x80) && ++guard < 100000) ;
    return inportb(sb_base + 0xA);
}

static int dsp_reset(void)
{
    int i;
    outportb(sb_base + 6, 1);
    for (i = 0; i < 100; i++) inportb(sb_base + 6);
    outportb(sb_base + 6, 0);
    for (i = 0; i < 1000; i++)
        if ((inportb(sb_base + 0xE) & 0x80) && inportb(sb_base + 0xA) == 0xAA) return 1;
    return 0;
}

static volatile int mix_port = 0x224, mix_data = 0x225, is_sb16 = 0;
static volatile unsigned long irq_spurious = 0, irq_other = 0;
static void sb_isr(void)
{
    /* IRQ 7 is also where the interrupt controller reports a spurious interrupt, and the card
       usually sits on 7.  Counting one of those as a finished block makes the handler blank a
       block the card has not played yet, which is heard as a chop and a buzz; a browser running
       DOSBox throws enough of them to ruin the music.  So: ask the controller whether the line
       is really in service, then ask an SB16 which of its transfers finished. */
    if (irq_num == 7) {
        outportb(0x20, 0x0B);
        if (!(inportb(0x20) & 0x80)) { irq_spurious++; return; }      /* spurious: no EOI either */
    }
    if (is_sb16) {
        int st;
        outportb(mix_port, 0x82);
        st = inportb(mix_data);
        if (!(st & (bits16 ? 0x02 : 0x01))) {                         /* not our transfer */
            irq_other++;
            if (irq_num >= 8) outportb(0xA0, 0x20);
            outportb(0x20, 0x20);
            return;
        }
    }
    inportb(ack_port);
    {   /* The block that has just been played goes back to silence.  If the program stalls (loading,
           speech synthesis) and the ring comes round before the mixer has refilled it, the card
           then plays nothing instead of a loop of old sound. */
        unsigned long *b = (unsigned long *)((unsigned char *)(dma_phys + __djgpp_conventional_base) + (irq_count % nblocks) * half_bytes);
        unsigned long v = bits16 ? 0 : 0x80808080UL;
        int n = half_bytes >> 2;
        while (n--) *b++ = v;
    }
    irq_count++;
    if (irq_num >= 8) outportb(0xA0, 0x20);
    outportb(0x20, 0x20);
}
static void sb_isr_end(void) {}

static void parse_blaster(void)
{
    const char *e = getenv("BLASTER");
    if (!e) return;
    while (*e) {
        while (*e == ' ') e++;
        switch (*e) {
        case 'A': case 'a': sb_base = (int)strtol(e + 1, NULL, 16); break;
        case 'I': case 'i': sb_irq = atoi(e + 1); break;
        case 'D': case 'd': sb_dma8 = atoi(e + 1); break;
        case 'H': case 'h': sb_dma16 = atoi(e + 1); break;
        }
        while (*e && *e != ' ') e++;
    }
}

static void program_dma(void)
{
    unsigned long len = (unsigned long)half_bytes * nblocks;
    if (bits16) {
        int ch = sb_dma16 & 3;
        static const int page16[4] = {0x8F, 0x8B, 0x89, 0x8A};
        unsigned long words = len / 2;
        outportb(0xD4, 4 | ch);
        outportb(0xD8, 0);
        outportb(0xD6, 0x58 | ch);                 /* single, auto-init, read */
        outportb(0xC0 + ch * 4, (dma_phys >> 1) & 0xFF);
        outportb(0xC0 + ch * 4, (dma_phys >> 9) & 0xFF);
        outportb(page16[ch], (dma_phys >> 16) & 0xFF);
        outportb(0xC2 + ch * 4, (words - 1) & 0xFF);
        outportb(0xC2 + ch * 4, ((words - 1) >> 8) & 0xFF);
        outportb(0xD4, ch);
    } else {
        int ch = sb_dma8 & 3;
        static const int page8[4] = {0x87, 0x83, 0x81, 0x82};
        outportb(0x0A, 4 | ch);
        outportb(0x0C, 0);
        outportb(0x0B, 0x58 | ch);
        outportb(ch * 2, dma_phys & 0xFF);
        outportb(ch * 2, (dma_phys >> 8) & 0xFF);
        outportb(page8[ch], (dma_phys >> 16) & 0xFF);
        outportb(ch * 2 + 1, (len - 1) & 0xFF);
        outportb(ch * 2 + 1, ((len - 1) >> 8) & 0xFF);
        outportb(0x0A, ch);
    }
}

static void fill_half(int half)
{
    int i;
    unsigned char *dst = dma_buf + half * half_bytes;      /* one block of the ring */
    note_block(now_seconds()+(mixed>irq_count?(mixed-irq_count-.5)*FRAMES/audio_rate():0),audio_rate());
    { double a_ = perf_on ? now_seconds() : 0; audio_mix(mixbuf, FRAMES); if (perf_on) perf_upd[7] += now_seconds() - a_; }
    if (bits16) {
        if (stereo) memcpy(dst, mixbuf, FRAMES * 4);
        else for (i = 0; i < FRAMES; i++) ((short *)dst)[i] = (short)((mixbuf[i * 2] + mixbuf[i * 2 + 1]) / 2);
    } else if (stereo) {
        for (i = 0; i < FRAMES * 2; i++) dst[i] = (unsigned char)((mixbuf[i] >> 8) + 128);
    } else {
        for (i = 0; i < FRAMES; i++) dst[i] = (unsigned char)(((mixbuf[i * 2] + mixbuf[i * 2 + 1]) >> 9) + 128);
    }
}

int sb_present(void) { return ok; }

/* FM (OPL) level in the card's mixer.  SB16: 2 dB steps on registers 34h/35h; SB Pro: 26h. */
static int fm_saved[2] = {-1, -1}, fm_last = -1, pro_saved = -1, pic_saved[2];
static int mixer_read(int reg) { outportb(sb_base + 4, reg); return inportb(sb_base + 5); }
static void mixer_write(int reg, int val) { outportb(sb_base + 4, reg); outportb(sb_base + 5, val); }
void sb_fm_volume(float l, float r)
{
    int a, b;
    if (!ok || dspver < 0x300) return;
    if (dspver >= 0x400) {
        a = l < 0.003f ? 0 : (int)(31.5f + 10 * log10f(l));      /* 20 log10 / 2 dB per step */
        b = r < 0.003f ? 0 : (int)(31.5f + 10 * log10f(r));
        a = a < 0 ? 0 : a > 31 ? 31 : a;
        b = b < 0 ? 0 : b > 31 ? 31 : b;
        if (((a << 8) | b) == fm_last) return;
        if (fm_saved[0] < 0) { fm_saved[0] = mixer_read(0x34); fm_saved[1] = mixer_read(0x35); }
        mixer_write(0x34, a << 3); mixer_write(0x35, b << 3);
    } else {
        a = (int)(15.5f * sqrtf(l > 1 ? 1 : l)); b = (int)(15.5f * sqrtf(r > 1 ? 1 : r));
        a = a > 15 ? 15 : a;
        b = b > 15 ? 15 : b;
        if (((a << 8) | b) == fm_last) return;
        if (fm_saved[0] < 0) fm_saved[0] = mixer_read(0x26);
        mixer_write(0x26, (a << 4) | b);
    }
    fm_last = (a << 8) | b;
}
static void fm_volume_restore(void)
{
    if (fm_saved[0] >= 0) {
        if (dspver >= 0x400) { mixer_write(0x34, fm_saved[0]); mixer_write(0x35, fm_saved[1]); }
        else mixer_write(0x26, fm_saved[0]);
    }
    fm_saved[0] = fm_saved[1] = fm_last = -1;
}

int sb_init(void)
{
    int seg, need, i, rate = RATE;
    parse_blaster();
    audio_init(RATE);
    if (!cfg.sound) return 0;
    sb_base = cfg.port; sb_irq = cfg.irq; sb_dma8 = cfg.dma; sb_dma16 = cfg.hdma ? cfg.hdma : -1;
    ok = 0; mixed = 0; irq_count = 0;
    irq_t0 = 0; irq_rate10 = irq_brate10 = -1; rate_seen = 0; rate_fixed = 0;
    if (!plat_nearptr()) return 0;          /* the DMA ring is reached through a near pointer */
    if (!dsp_reset()) return 0;
    dsp_write(0xE1);
    dspver = dsp_read() << 8; dspver |= dsp_read();
    bits16 = dspver >= 0x400 && sb_dma16 >= 5 && sb_dma16 <= 7;
    stereo = dspver >= 0x300;
    if (dspver < 0x200) return 0;
    if (!bits16 && stereo) rate = RATE;           /* SB Pro stereo: time constant set below */

    half_bytes = FRAMES * (stereo ? 2 : 1) * (bits16 ? 2 : 1);
    /* DOS memory for the DMA ring; must not cross a 64K (8-bit) / 128K (16-bit) page */
    for (nblocks = MAXBLOCKS; ; nblocks /= 2) {       /* a shorter ring if conventional memory is tight */
        need = half_bytes * nblocks;
        seg = __dpmi_allocate_dos_memory((need * 2 + 15) / 16, &dos_sel);
        if (seg >= 0) break;
        if (nblocks <= LEAD + 2) return 0;
    }
    dma_phys = (unsigned long)seg * 16;
    {
        unsigned long pagesz = bits16 ? 0x20000 : 0x10000;
        if ((dma_phys / pagesz) != ((dma_phys + need - 1) / pagesz)) dma_phys = (dma_phys + need) & ~(pagesz - 1);
        if (dma_phys & 1) dma_phys++;
    }
    dma_buf = (unsigned char *)(dma_phys + __djgpp_conventional_base);
    /* The whole ring starts as silence.  The card begins playing at once, but the main loop (which
       keeps the ring fed) only starts after the rest of the program has loaded; without this the
       card would play whatever was lying in this memory: a burst of static at every launch. */
    memset(dma_buf, bits16 ? 0 : 0x80, need);

    for (i = 0; i < LEAD; i++) fill_half(i);

    /* interrupt */
    irq_num = sb_irq;
    ack_port = sb_base + (bits16 ? 0xF : 0xE);
    mix_port = sb_base + 4; mix_data = sb_base + 5; is_sb16 = dspver >= 0x400;
    irq_spurious = irq_other = 0;
    isr_vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    _go32_dpmi_lock_code(sb_isr, (char *)sb_isr_end - (char *)sb_isr);
    _go32_dpmi_lock_data((void *)&irq_count, sizeof irq_count);
    _go32_dpmi_lock_data((void *)&ack_port, sizeof ack_port);
    _go32_dpmi_lock_data((void *)&irq_num, sizeof irq_num);
    _go32_dpmi_lock_data((void *)&mix_port, sizeof mix_port);
    _go32_dpmi_lock_data((void *)&mix_data, sizeof mix_data);
    _go32_dpmi_lock_data((void *)&is_sb16, sizeof is_sb16);
    _go32_dpmi_lock_data((void *)&irq_spurious, sizeof irq_spurious);
    _go32_dpmi_lock_data((void *)&irq_other, sizeof irq_other);
    _go32_dpmi_get_protected_mode_interrupt_vector(isr_vec, &old_isr);
    new_isr.pm_offset = (unsigned long)sb_isr;
    new_isr.pm_selector = _go32_my_cs();
    if (_go32_dpmi_allocate_iret_wrapper(&new_isr)) return 0;
    _go32_dpmi_set_protected_mode_interrupt_vector(isr_vec, &new_isr);
    isr_installed = 1;
    pic_saved[0] = inportb(0x21); pic_saved[1] = inportb(0xA1);
    if (sb_irq < 8) outportb(0x21, inportb(0x21) & ~(1 << sb_irq));
    else { outportb(0xA1, inportb(0xA1) & ~(1 << (sb_irq - 8))); outportb(0x21, inportb(0x21) & ~4); }

    program_dma();
    if (bits16) {
        int samples = FRAMES * (stereo ? 2 : 1);
        dsp_write(0x41); dsp_write(rate >> 8); dsp_write(rate & 0xFF);
        dsp_write(0xB6);                         /* 16-bit, DAC, auto-init, FIFO */
        dsp_write(stereo ? 0x30 : 0x10);         /* signed, stereo/mono */
        dsp_write((samples - 1) & 0xFF); dsp_write(((samples - 1) >> 8) & 0xFF);
    } else if (dspver >= 0x400) {
        /* SB16 with no high DMA channel: its own 8-bit command (the SB Pro's stereo switch does not exist on it) */
        dsp_write(0xD1);
        dsp_write(0x41); dsp_write(rate >> 8); dsp_write(rate & 0xFF);
        dsp_write(0xC6);                         /* 8-bit, DAC, auto-init, FIFO */
        dsp_write(stereo ? 0x20 : 0x00);         /* unsigned, stereo/mono */
        dsp_write((half_bytes - 1) & 0xFF); dsp_write(((half_bytes - 1) >> 8) & 0xFF);
    } else {
        int tc;
        int bytes = half_bytes;
        dsp_write(0xD1);                         /* speaker on */
        if (stereo) {
            /* SB Pro: stereo via mixer, time constant for 2x rate */
            outportb(sb_base + 4, 0x0E); pro_saved = inportb(sb_base + 5); outportb(sb_base + 5, pro_saved | 2);
            tc = 256 - 1000000 / (rate * 2);
        } else tc = 256 - 1000000 / rate;
        dsp_write(0x40); dsp_write(tc);
        audio_init(1000000 / (256 - tc) / (stereo ? 2 : 1));       /* the rate the card really plays at */
        dsp_write(0x48); dsp_write((bytes - 1) & 0xFF); dsp_write(((bytes - 1) >> 8) & 0xFF);
        dsp_write(dspver >= 0x201 ? 0x90 : 0x1C); /* high-speed or normal auto-init 8-bit */
    }
    mixed = LEAD;
    irq_count = 0;
    ok = 1;
    fm_init();
    return 1;
}

/* What the card turned out to be, for the menu: a browser or an odd machine may give us
   something other than the SB16 we asked for, and 8-bit output sounds coarse. */
/* How fast the card is really finishing blocks.  It should be one every FRAMES samples -
   about 43 a second at 22050 - and if a host's emulation reads the DSP block length some
   other way it will come out at half or twice that, which is exactly what chopped-up,
   wrong-speed music sounds like. */
/* The BIOS tick at 0040:006C counts at 18.2065 Hz off the same timer chip, but through the
   ordinary interrupt the clock has always used.  Measuring the card against both it and
   uclock() says which of the two is lying when they disagree. */
static unsigned long bios_ticks(void) { return _farpeekl(_dos_ds, 0x46CUL); }
static void irq_rate_tick(void)
{
    double now = now_seconds(), d;
    unsigned long b = bios_ticks();
    if (irq_t0 <= 0) { irq_t0 = now; irq_n0 = irq_count; irq_b0 = b; return; }
    d = now - irq_t0;
    if (d < 2.0) return;
    irq_rate10 = (int)((irq_count - irq_n0) * 10.0 / d + 0.5);
    if (b > irq_b0) irq_brate10 = (int)((irq_count - irq_n0) * 10.0 * 18.2065 / (double)(b - irq_b0) + 0.5);
    irq_t0 = now; irq_n0 = irq_count; irq_b0 = b;

    /* Match the mixer to the rate the card is really draining at.  We ask for 22050 and on
       real hardware, and under DOSBox-X, that is what we get.  A browser running DOSBox
       drains about a sixth faster, and a mixer that keeps making 22050 samples a second for
       it is always behind: the music comes out rough and a couple of semitones sharp.  Two
       agreeing measurements apart, so a single hiccup cannot move it. */
    if (!rate_fixed && irq_rate10 > 0) {
        int meas = irq_rate10 * FRAMES / 10;
        if (rate_seen > 0 && meas > rate_seen - 400 && meas < rate_seen + 400 &&
            (meas > audio_rate() + audio_rate() / 32 || meas < audio_rate() - audio_rate() / 32)) {
            if (meas > 8000 && meas < 48000) { audio_init(meas); rate_fixed = 1; }
        }
        rate_seen = meas;
    }
}
int sb_irq_rate_x10(void) { return irq_rate10; }
const char *sb_describe(void)
{
    static char b[64];
    int r;
    if (!ok) return "not found";
    r = sb_irq_rate_x10();
    sprintf(b, "%d.%02d %s%s %d  want%d", dspver >> 8, dspver & 0xFF,
            bits16 ? "16b" : "8b", stereo ? "/st" : "/mo", audio_rate(), audio_rate() / FRAMES);
    if (r >= 0) sprintf(b + strlen(b), " clk%d.%d", r / 10, r % 10);
    if (irq_brate10 >= 0) sprintf(b + strlen(b), " tick%d.%d", irq_brate10 / 10, irq_brate10 % 10);
    if (irq_spurious || irq_other) sprintf(b + strlen(b), " sp%lu/o%lu", irq_spurious, irq_other);
    return b;
}

static unsigned long sb_lead = LEAD;
/* How far ahead the mixer keeps the ring filled.  Four blocks is under a tenth of a second, which
   is what a Pentium wants: sound effects follow the mouse closely.  A host that cannot keep up -
   a browser running DOSBox in a tab, most of all - stalls the main loop for longer than that, the
   card runs out of filled blocks and plays the silence the interrupt leaves behind, and the music
   comes out chopped and clicking.  So the cushion grows a block at a time whenever that happens,
   and shrinks again once the machine has gone a long while without a gap. */
static unsigned long want_lead = LEAD;
static unsigned long steady = 0;
void sb_update(void)
{
    unsigned long done;
    if (!ok) return;
    audio_prepare(600);
    irq_rate_tick();
    done = irq_count;                            /* blocks the card has finished */
    if (mixed <= done) {                         /* a gap: the card caught up with the mixer */
        mixed = done + 1;
        if (want_lead < LEAD_MAX && want_lead < (unsigned long)nblocks - 2) want_lead++;
        steady = 0;
    } else if (++steady > STEADY) {
        if (want_lead > LEAD) want_lead--;
        steady = 0;
    }
    if (sb_lead < want_lead) sb_lead = want_lead;
    while (mixed < done + sb_lead && mixed - done < (unsigned long)nblocks - 1) {
        fill_half((int)(mixed % nblocks));
        mixed++;
    }
    sb_lead = want_lead;
}

/* call before blocking the main loop for a while: fills the whole ring ahead */
void sb_prefill(void)
{
    if (!ok) return;
    sb_lead = nblocks - 1;
    sb_update();
}

void sb_shutdown(void)
{
    fm_shutdown();
    if (!ok) return;
    fm_volume_restore();
    ok = 0;
    if (bits16) { dsp_write(0xD9); dsp_write(0xD5); }
    else { dsp_write(0xDA); dsp_write(0xD0); dsp_write(0xD3); }
    dsp_reset();
    if (pro_saved >= 0) { outportb(sb_base + 4, 0x0E); outportb(sb_base + 5, pro_saved); pro_saved = -1; }   /* SB Pro stereo switch */
    if (bits16) outportb(0xD4, 4 | (sb_dma16 & 3));
    else outportb(0x0A, 4 | (sb_dma8 & 3));
    if (isr_installed) {
        /* the interrupt line goes back to how it was found (it may belong to something else) */
        if (sb_irq < 8) outportb(0x21, (inportb(0x21) & ~(1 << sb_irq)) | (pic_saved[0] & (1 << sb_irq)));
        else outportb(0xA1, (inportb(0xA1) & ~(1 << (sb_irq - 8))) | (pic_saved[1] & (1 << (sb_irq - 8))));
        _go32_dpmi_set_protected_mode_interrupt_vector(isr_vec, &old_isr);
        _go32_dpmi_free_iret_wrapper(&new_isr);
        isr_installed = 0;
    }
    if (dos_sel) { __dpmi_free_dos_memory(dos_sel); dos_sel = 0; }
}
