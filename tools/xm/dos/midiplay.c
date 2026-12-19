/* Standard MIDI File player for DOS sound cards (DJGPP).
 *
 * Plays a format 0 file either as FM on the card's own OPL2/OPL3 chip, with
 * the instrument table in oplbank.h, or as plain MIDI bytes on the MPU-401
 * port for an external or wavetable synth.  It has no timer of its own: the
 * caller reports elapsed time to mid_update(), from its main loop or a timer
 * interrupt.  Nothing here allocates memory.
 *
 * FM rules (they match tools/xm/opl_preview.py, which was checked against the
 * original recording):
 *   - two-operator voices; on OPL3 an instrument's second, detuned voice too
 *   - the instrument set expects notes one octave above the standard mapping
 *   - on OPL2 a two-voice instrument's single voice is played louder to make up (bank 'boost')
 *   - loudness = velocity x channel volume x expression on the General MIDI curve
 *   - pitch bend (+-2 semitones) and the sustain pedal are honoured; other controllers are ignored
 *   - MIDI channel number is priority: channel 1 matters most, 16 least (the tune files are
 *     written that way: melody, bass, doubling, ... drums on 10, pads and extras above).
 *     On the drum channel kick and snare (notes up to 40) rank with channel 3, and the
 *     decorations from note 82 up (sleigh bells) just below the rest of the kit.
 *     When voices run out: reuse the one released longest ago; else take a sounding voice
 *     from the least important channel that is no more important than the new note (oldest
 *     first); if every voice holds something more important, the new note is not played.
 *     An instrument's second voice (OPL3) is a luxury: it only ever takes a free voice and
 *     is the first to be taken away.
 *   - pan (controller 10) on OPL3: below 43 left speaker, above 85 right, else both
 *
 * Per-device set-up.  A tune file may open with one block per device: a sequencer-specific
 * meta event (FF 7F) holding
 *     'X' 'M' device kit rv_mode rv_time rv_level
 *     then 10 bytes per part:  channel out flags program bank volume pan reverb chorus transpose+64
 *     then FF, then pairs  drum-note new-note  (new-note 0 = leave it out)
 * device is the MID_ number (1 AdLib/OPL2, 2 OPL3, 3 General MIDI / SC-55, 4 MT-32).  The block
 * for the open device gives every part its instrument, level, place and effects on that device,
 * the device channel it plays on (out; 7F = not played there) and an octave shift; from then on
 * program, bank, volume, pan and effect messages in the file are ignored.  flags bit 0 on OPL3:
 * the instrument's two voices go one to each speaker.  A file with no block plays as before.
 */
#include <pc.h>
#include "midiplay.h"
#ifdef MID_FULL_GM
#include "oplbank_gm.h"     /* every General MIDI program and drum: plays any General MIDI file */
#else
#include "oplbank.h"        /* only the instruments the project's own tunes use: smallest */
#endif

#define OPL_PORT 0x388
#define MID_MAX_STEP_US 100000UL

/* ---------------------------------------------------------------- OPL */

static int dev = MID_NONE, mpu = 0x330;
static int nvoices;
static const unsigned char op_slot[9] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};

typedef struct {
    unsigned char on, held, ch, note, vel, bf, prio, boost;
    short fi;                                       /* pitch in 1/32 semitones, before pitch bend */
    const unsigned char *patch;
    unsigned long stamp;
} Voice;
static Voice voice[18];
static unsigned long stamp;
static unsigned char ch_prog[16], ch_vol[16], ch_expr[16], ch_sustain[16], ch_pan[16];
static unsigned char ch_out[16], ch_wide[16], drum_to[128];
static signed char ch_tr[16];
static int mapped;                                  /* a set-up block for this device is in force */
#ifdef MID_STATS
unsigned long mid_stats[5];                         /* notes, first voices taken, notes not played, second voices skipped or taken, most voices on */
#define STAT(i) (mid_stats[i]++)
#else
#define STAT(i) ((void)0)
#endif
static signed char ch_bend[16];                     /* 1/32 semitones, +-2 semitones full scale */

/* An OPL2 needs 3.3 us after the address and 23 us after the data, which on a Pentium means
   reading the status port 6 and 35 times.  An OPL3 has no such wait, and nor does an
   emulated chip - and there those 41 port reads are the expensive part: every one is a
   trap out of the emulated CPU, and a busy bar of music writes registers hundreds of times.
   In a browser that was enough to hold up the main loop and starve the sound card, which is
   what made the music there chop and buzz.  So the full wait is kept for an OPL2, which is
   the only thing that needs it, and an OPL3 gets a token read to keep the bus ordered. */
static int opl_wait_a = 6, opl_wait_d = 35;
static void opl_write(int reg, int val)
{
    int port = OPL_PORT + ((reg & 0x100) ? 2 : 0), i;
    outportb(port, reg & 0xFF);
    for (i = 0; i < opl_wait_a; i++) inportb(OPL_PORT);
    outportb(port + 1, val);
    for (i = 0; i < opl_wait_d; i++) inportb(OPL_PORT);
}

int mid_detect_opl(void)
{
    int s1, s2;
    long i;
    opl_write(0x04, 0x60); opl_write(0x04, 0x80);
    s1 = inportb(OPL_PORT);
    opl_write(0x02, 0xFF); opl_write(0x04, 0x21);
    /* Timer 1 overflows after 80 us.  Wait for the flag itself, not for a fixed number of
       port reads: on a fast machine or emulator a short fixed loop is over too soon. */
    for (i = 0, s2 = 0; i < 20000L; i++) {
        s2 = inportb(OPL_PORT);
        if ((s2 & 0xE0) == 0xC0) break;
    }
    opl_write(0x04, 0x60); opl_write(0x04, 0x80);
    if ((s1 & 0xE0) != 0x00 || (s2 & 0xE0) != 0xC0) return MID_NONE;
    if ((s2 & 0x06) == 0) { opl_wait_a = 1; opl_wait_d = 2; return MID_OPL3; }
    opl_wait_a = 6; opl_wait_d = 35;
    return MID_OPL2;
}

static void opl_reset(void)
{
    int i, set;
    if (dev == MID_OPL3) { opl_write(0x105, 0x01); opl_write(0x104, 0x00); }
    opl_write(0x01, 0x20);                          /* waveform select on */
    opl_write(0x08, 0x00);
    opl_write(0xBD, 0x00);                          /* melodic mode */
    for (set = 0; set <= (dev == MID_OPL3 ? 0x100 : 0); set += 0x100)
        for (i = 0; i < 9; i++) {
            opl_write(set + 0xB0 + i, 0);
            opl_write(set + 0x40 + op_slot[i], 0x3F);
            opl_write(set + 0x40 + op_slot[i] + 3, 0x3F);
        }
    for (i = 0; i < 18; i++) { voice[i].on = 0; voice[i].stamp = 0; }
    stamp = 1;
}

/* Live notes (the game console's sound, see src/nesfm.c): messages sent straight to the device,
   past any per-device set-up of the tune that was loaded.  On FM they use these voices of our own:
   80 square, 81 a thinner pulse, 79 a plain sine (the console's triangle); the three drums are
   the Freedoom ones from the full table. */
static int live;
static const OplIns live_bank[] = {
    { 80,   0, 0, 0, -12,   0,   0, {0x22,0x61,0x1F,0x00,0xF0,0xF1,0x05,0x17,0x00,0x00,0x00}, {0}},
    { 81,   0, 0, 0, -12,   0,   0, {0x22,0x61,0x16,0x00,0xF0,0xF1,0x05,0x17,0x00,0x00,0x06}, {0}},
    { 79,   0, 0, 0, -12,   0,   0, {0x21,0x21,0x3F,0x00,0xF0,0xF0,0x0F,0x08,0x00,0x00,0x00}, {0}},
    {164,  21, 0, 0,   0,   0,   0, {0x00,0x00,0x01,0x00,0xC9,0xF7,0x19,0x97,0x00,0x00,0x04}, {0}},
    {166,  38, 0, 0, -12,   0,   0, {0x01,0x02,0x0D,0x00,0x88,0xB5,0xEF,0x08,0x06,0x06,0x00}, {0}},
    {170,  48, 0, 0, -17,   0,   0, {0x07,0x05,0x04,0x0B,0xF3,0xF9,0x54,0x07,0x02,0x03,0x06}, {0}},
};
static const OplIns *opl_find(int id)
{
    unsigned i;
    if (live) for (i = 0; i < sizeof live_bank / sizeof live_bank[0]; i++) if (live_bank[i].id == id) return &live_bank[i];
    for (i = 0; i < OPL_BANK_SIZE; i++)
        if (opl_bank[i].id == id) return &opl_bank[i];
    return 0;
}

static void opl_key_off(int v)
{
    int set = v >= 9 ? 0x100 : 0, c = v % 9;
    if (!voice[v].on) return;
    opl_write(set + 0xB0 + c, voice[v].bf & 0x1F);
    voice[v].on = voice[v].held = 0;
    voice[v].stamp = stamp++;
}

static void opl_set_level(int v)                    /* velocity x volume x expression -> total level */
{
    int set = v >= 9 ? 0x100 : 0, c = v % 9, m = op_slot[c], car = m + 3, lv;
    const unsigned char *p = voice[v].patch;
    int ch = voice[v].ch;
    int att = opl_att[voice[v].vel] + opl_att[ch_vol[ch]] + opl_att[ch_expr[ch]] - voice[v].boost;
    if (att > 63) att = 63;
    if (att < 0) att = 0;
    if (p[10] & 1) {                                /* additive: both operators are heard */
        lv = (p[2] & 0x3F) + att; if (lv > 63) lv = 63;
        opl_write(set + 0x40 + m, (p[2] & 0xC0) | lv);
    } else
        opl_write(set + 0x40 + m, p[2]);
    lv = (p[3] & 0x3F) + att; if (lv > 63) lv = 63;
    opl_write(set + 0x40 + car, (p[3] & 0xC0) | lv);
}

static void opl_set_pitch(int v, int keyon)
{
    int set = v >= 9 ? 0x100 : 0, c = v % 9;
    int fi = voice[v].fi + (voice[v].ch == 9 ? 0 : ch_bend[voice[v].ch]);
    int block, fnum;
    if (fi < 0) fi = 0;
    block = fi / 384 - 1;
    fnum = opl_fnum[fi % 384];
    while (block < 0) { fnum >>= 1; block++; }
    if (block > 7) block = 7;
    voice[v].bf = (block << 2) | (fnum >> 8);
    opl_write(set + 0xA0 + c, fnum & 0xFF);
    opl_write(set + 0xB0 + c, (keyon ? 0x20 : 0) | voice[v].bf);
}

/* prio: MIDI channel, +16 for a second voice.  Returns -1 when the note must not be played. */
static int opl_alloc(int prio)
{
    int i, best = -1;
    for (i = 0; i < nvoices; i++)
        if (!voice[i].on && (best < 0 || voice[i].stamp < voice[best].stamp)) best = i;
    if (best >= 0 || prio >= 16) return best;
    for (i = 0; i < nvoices; i++)
        if (voice[i].prio >= prio && (best < 0 || voice[i].prio > voice[best].prio ||
            (voice[i].prio == voice[best].prio && voice[i].stamp < voice[best].stamp))) best = i;
    if (best >= 0) { STAT(voice[best].prio >= 16 ? 3 : 1); opl_key_off(best); }
    return best;
}

static int opl_voice_on(int ch, int key, const unsigned char *p, int note, int tune, int vel, int second, int boost)
{
    int prio = (ch != 9 ? ch : key <= 40 ? 2 : key >= 82 ? 10 : 9) + (second ? 16 : 0);
    int v = opl_alloc(prio);
    int set, c, m, car;
    int wmask = dev == MID_OPL3 ? 7 : 3;

    if (v < 0) { STAT(second ? 3 : 2); return -1; }
    set = v >= 9 ? 0x100 : 0; c = v % 9; m = op_slot[c]; car = m + 3;
    voice[v].ch = ch; voice[v].note = key; voice[v].vel = vel; voice[v].patch = p;
    voice[v].prio = prio; voice[v].boost = boost;
    if (note < 0) note = 0;
    voice[v].fi = (note + 12) * 32 + tune / 2;      /* one octave up (see top) */
    opl_write(set + 0xB0 + c, 0);
    opl_write(set + 0x20 + m, p[0]);
    opl_write(set + 0x20 + car, p[1]);
    opl_set_level(v);
    opl_write(set + 0x60 + m, p[4]);
    opl_write(set + 0x60 + car, p[5]);
    opl_write(set + 0x80 + m, p[6]);
    opl_write(set + 0x80 + car, p[7]);
    opl_write(set + 0xE0 + m, p[8] & wmask);
    opl_write(set + 0xE0 + car, p[9] & wmask);
    opl_write(set + 0xC0 + c, (p[10] & 0x0F) | (dev == MID_OPL3 ? ch_pan[ch] : 0));
    opl_set_pitch(v, 1);
    voice[v].on = 1; voice[v].held = 0;
    voice[v].stamp = stamp++;
#ifdef MID_STATS
    { unsigned long n = 0; int i; for (i = 0; i < nvoices; i++) n += voice[i].on; if (n > mid_stats[4]) mid_stats[4] = n; }
#endif
    return v;
}

static void opl_note_off(int ch, int key)
{
    int i;
    for (i = 0; i < nvoices; i++)
        if (voice[i].on && !voice[i].held && voice[i].ch == ch && voice[i].note == key) {
            if (ch_sustain[ch]) voice[i].held = 1;  /* pedal down: let it ring until the pedal lifts */
            else opl_key_off(i);
        }
}

void (*mid_note_hook)(void);

static void opl_note_on(int ch, int key, int vel)
{
    const OplIns *ins = opl_find(ch == 9 ? 128 + key : ch_prog[ch]);
    int note;
    if (!ins && ch != 9 && opl_bank[0].id < 128)
        ins = &opl_bank[0];                         /* program not in the table: use the first one that is */
    if (!ins) return;
    note = ins->fixed ? ins->fixed : key;
    STAT(0);
    /* A two-voice instrument was balanced with both voices sounding.  On OPL2 only the first
       plays, so it gets back what the second would have added (measured per instrument). */
    {
        int a = opl_voice_on(ch, key, ins->v1, note + ins->off1, 0, vel, 0, dev != MID_OPL3 ? ins->boost : 0), b = -1;
        if (dev == MID_OPL3 && ins->two && a >= 0)
            b = opl_voice_on(ch, key, ins->v2, note + ins->off2, ins->tune, vel, 1, 0);
        if (b >= 0 && ch_wide[ch]) {                /* one voice to each speaker */
            opl_write((a >= 9 ? 0x100 : 0) + 0xC0 + a % 9, (ins->v1[10] & 0x0F) | 0x10);
            opl_write((b >= 9 ? 0x100 : 0) + 0xC0 + b % 9, (ins->v2[10] & 0x0F) | 0x20);
        }
    }
}

static void opl_all_off(void)
{
    int i;
    for (i = 0; i < nvoices; i++) opl_key_off(i);
}

/* ---------------------------------------------------------------- MPU-401 */

/* General MIDI program -> closest MT-32 preset (0-based) */
static const unsigned char gm_to_mt32[128] = {
      0,  1,  2,  7,  3,  4, 16, 19, 22, 101, 100, 97, 104, 103, 102, 105,     /* pianos, chromatic percussion */
      8,  9, 10, 12, 14, 15, 87, 15, 59, 60, 61, 62, 62, 62, 62, 62,           /* organs, guitars */
     64, 66, 66, 70, 68, 69, 28, 29, 52, 53, 54, 56, 48, 51, 57, 112,          /* basses, strings */
     48, 49, 50, 50, 34, 34, 34, 122, 88, 90, 94, 89, 92, 95, 24, 25,          /* ensembles, brass */
     78, 79, 80, 81, 84, 85, 86, 82, 74, 72, 76, 77, 110, 107, 108, 76,        /* reeds, pipes */
     47, 44, 46, 32, 33, 35, 44, 30, 32, 37, 34, 36, 32, 37, 38, 36,           /* synth leads, pads */
     41, 36, 39, 37, 40, 38, 33, 32, 63, 105, 105, 105, 85, 88, 53, 85,        /* synth effects, ethnic */
    100, 121, 103, 104, 117, 113, 116, 119, 124, 111, 124, 124, 123, 124, 124, 124
};

static int mpu_wait_write(void)
{
    long guard = 200000;
    while ((inportb(mpu + 1) & 0x40) && --guard) ;
    return guard != 0;
}

static void mpu_out(int b)
{
    if (mpu_wait_write()) outportb(mpu, b);
}

static int mpu_cmd(int cmd)
{
    long guard = 200000;
    if (!mpu_wait_write()) return 0;
    outportb(mpu + 1, cmd);
    while (--guard)
        if (!(inportb(mpu + 1) & 0x80) && inportb(mpu) == 0xFE) return 1;
    return 0;
}

static int mpu_reset(void)
{
    /* Reset answers FEh, except when the interface is already in UART mode: then the
       first reset only leaves UART mode, silently, and the second one answers. */
    if (!mpu_cmd(0xFF) && !mpu_cmd(0xFF)) return 0;
    mpu_cmd(0x3F);                                  /* UART mode: bytes pass straight through */
    return 1;
}

int mid_detect_mpu(int port)
{
    int old = mpu, ok;
    mpu = port;
    ok = mpu_reset();
    mpu = old;
    return ok;
}

/* Roland system-exclusive "data set": model 42h = GS (SC-55), 16h = MT-32 */
static void mpu_roland(int model, int a0, int a1, int a2, const unsigned char *d, int n)
{
    int i, sum = a0 + a1 + a2;
    mpu_out(0xF0); mpu_out(0x41); mpu_out(0x10); mpu_out(model); mpu_out(0x12);
    mpu_out(a0); mpu_out(a1); mpu_out(a2);
    for (i = 0; i < n; i++) { mpu_out(d[i]); sum += d[i]; }
    mpu_out((128 - sum % 128) % 128); mpu_out(0xF7);
}

static void mpu_bytes(const unsigned char *d, int n) { while (n--) mpu_out(*d++); }
#ifdef __DJGPP__
#include <dos.h>
#define mpu_pause() delay(60)        /* a synth needs a moment after a reset before it listens again */
#else
#define mpu_pause() ((void)0)
#endif
#define GMDEV (dev == MID_MPU || dev == MID_XG)
static void mpu_device_reset(void)                  /* at open and at close: the synth back to its power-on state */
{
    static const unsigned char zero = 0;
    if (dev == MID_MT32) mpu_roland(0x16, 0x7F, 0x00, 0x00, &zero, 1);
    else {
        static const unsigned char gm_on[6] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
        int i;
        for (i = 0; i < 6; i++) mpu_out(gm_on[i]);              /* any General MIDI synth */
        mpu_pause();
        if (dev == MID_XG) {
            /* XG System On, then a larger hall and a fuller chorus than the power-on ones; a tune's
               own XG messages still override these */
            static const unsigned char xg[] = {0xF0,0x43,0x10,0x4C,0x00,0x00,0x7E,0x00,0xF7,
                                               0xF0,0x43,0x10,0x4C,0x02,0x01,0x00,0x01,0x01,0xF7,     /* reverb: Hall 2 */
                                               0xF0,0x43,0x10,0x4C,0x02,0x01,0x20,0x41,0x02,0xF7};    /* chorus: Chorus 3 */
            mpu_bytes(xg, 9); mpu_pause(); mpu_bytes(xg + 9, 20);
        } else {
            static const unsigned char rv = 80;                     /* GS reverb time, up from 64: a longer hall */
            mpu_roland(0x42, 0x40, 0x00, 0x7F, &zero, 1);           /* GS reset: an SC-55 */
            mpu_pause();
            mpu_roland(0x42, 0x40, 0x01, 0x34, &rv, 1);
        }
    }
    mpu_pause();
}

static void mpu_all_off(void)
{
    int ch;
    for (ch = 0; ch < 16; ch++) {
        mpu_out(0xB0 | ch); mpu_out(123); mpu_out(0);       /* all notes off */
        mpu_out(0xB0 | ch); mpu_out(121); mpu_out(0);       /* reset controllers */
    }
}

/* ---------------------------------------------------------------- sequencer */

static const unsigned char *seq_start, *seq_p, *seq_end;
static unsigned ppq;
static unsigned long tempo, wait;                   /* us per quarter; ticks to the next event */
static unsigned long long acc;                      /* elapsed us x ppq not yet consumed */
static int running, looping, playing;
static int muted;                                   /* seeking: skip note-ons */
static unsigned pulse;                              /* note-on velocities since mid_pulse() */

static unsigned long varlen(void)
{
    unsigned long v = 0;
    while (seq_p < seq_end) {
        unsigned char b = *seq_p++;
        v = (v << 7) | (b & 0x7F);
        if (!(b & 0x80)) break;
    }
    return v;
}

static void cc_out(int ch, int cc, int v) { mpu_out(0xB0 | ch); mpu_out(cc); mpu_out(v); }

static void apply_block(const unsigned char *d, unsigned long len)
{
    unsigned long i;
    int ch;
    mapped = 1;
    for (ch = 0; ch < 16; ch++) ch_out[ch] = 0x7F;
    if (dev == MID_MT32 && d[4] != 0xFF) mpu_roland(0x16, 0x10, 0x00, 0x01, d + 4, 3);     /* reverb mode, time, level */
    for (i = 7; i + 10 <= len && d[i] != 0xFF; i += 10) {
        const unsigned char *r = d + i;
        int o = r[1];
        ch = r[0] & 15;
        ch_out[ch] = o; ch_wide[ch] = r[2] & 1; ch_tr[ch] = (signed char)(r[9] - 64);
        if (o == 0x7F) continue;
        if (dev == MID_OPL2 || dev == MID_OPL3) {
            ch_prog[ch] = r[3]; ch_vol[ch] = r[5];
            ch_pan[ch] = r[6] < 43 ? 0x10 : r[6] > 85 ? 0x20 : 0x30;
        } else if (dev == MID_MT32) {
            if (o != 9) { mpu_out(0xC0 | o); mpu_out(r[3]); cc_out(o, 10, 127 - r[6]); }  /* an MT-32 pans the other way */
            cc_out(o, 7, r[5]);
        } else {
            if (o != 9) { cc_out(o, 0, r[4]); cc_out(o, 32, 0); }
            mpu_out(0xC0 | o); mpu_out(o == 9 ? d[3] : r[3]);
            cc_out(o, 7, r[5]); cc_out(o, 10, r[6]); cc_out(o, 91, r[7]); cc_out(o, 93, r[8]);
        }
    }
    for (i++; i + 2 <= len; i += 2) drum_to[d[i] & 127] = d[i + 1];
}

static void channel_msg(int st, int a, int b)
{
    int ch = st & 0x0F, kind = st & 0xF0;
    if (mapped) {
        if (ch_out[ch] == 0x7F) return;
        if (kind == 0xC0 || (kind == 0xB0 && (a == 0 || a == 32 || a == 7 || a == 10 || a == 91 || a == 93))) return;
        if (kind == 0x80 || kind == 0x90) {
            if (ch == 9) { a = drum_to[a]; if (!a) return; }
            else { a += ch_tr[ch]; if (a < 0 || a > 127) return; }
        }
    }
    if (kind == 0x90 && b) { if (muted) return; if(mid_note_hook)mid_note_hook();pulse += b; }
    if (dev == MID_OPL2 || dev == MID_OPL3) {
        if (kind == 0x90 && b) opl_note_on(ch, a, b);
        else if (kind == 0x80 || kind == 0x90) opl_note_off(ch, a);
        else if (kind == 0xC0) ch_prog[ch] = a;
        else if (kind == 0xE0) {                    /* pitch bend, +-2 semitones */
            int i;
            ch_bend[ch] = (signed char)(((((b << 7) | a) - 8192) * 64) / 8192);
            for (i = 0; i < nvoices; i++) if (voice[i].on && voice[i].ch == ch) opl_set_pitch(i, 1);
        } else if (kind == 0xB0) {
            int i;
            if (a == 7 || a == 11) {                /* volume, expression */
                if (a == 7) ch_vol[ch] = b; else ch_expr[ch] = b;
                for (i = 0; i < nvoices; i++) if (voice[i].on && voice[i].ch == ch) opl_set_level(i);
            } else if (a == 10) {                   /* pan: OPL3 has left, both, right */
                ch_pan[ch] = b < 43 ? 0x10 : b > 85 ? 0x20 : 0x30;
            } else if (a == 64) {                   /* sustain pedal */
                ch_sustain[ch] = b >= 64;
                if (!ch_sustain[ch])
                    for (i = 0; i < nvoices; i++) if (voice[i].on && voice[i].held && voice[i].ch == ch) opl_key_off(i);
            } else if (a == 121) {                  /* reset controllers */
                ch_expr[ch] = 127; ch_bend[ch] = 0; ch_sustain[ch] = 0;
            } else if (a == 120 || a == 123) {      /* all sound / all notes off */
                for (i = 0; i < nvoices; i++) if (voice[i].on && voice[i].ch == ch) opl_key_off(i);
            }
        }
        return;
    }
    if (mapped) st = kind | ch_out[ch];
    else if (dev == MID_MT32) {
        /* an MT-32 listens on channels 2-9 and 10 (rhythm); it has no bank select or effect sends */
        if (ch < 8) ch++; else if (ch != 9) return;
        if (kind == 0xC0) a = gm_to_mt32[a];
        if (kind == 0xB0 && (a == 0 || a == 32 || a == 91 || a == 93)) return;
        st = kind | ch;
    }
    mpu_out(st); mpu_out(a);
    if (kind != 0xC0 && kind != 0xD0) mpu_out(b);
}

static void rewind_song(void)
{
    int i;
    mapped = 0;
    for (i = 0; i < 128; i++) drum_to[i] = i;
    for (i = 0; i < 16; i++) { ch_out[i] = i; ch_wide[i] = 0; ch_tr[i] = 0; }
    seq_p = seq_start;
    running = 0;
    tempo = 500000;
    wait = varlen();
}

static void step(void)                              /* handle the event at seq_p, then read the next delta */
{
    int st;
    if (seq_p >= seq_end) { playing = 0; return; }
    st = *seq_p;
    if (st & 0x80) seq_p++; else st = running;
    if (st == 0xFF) {
        int type = *seq_p++;
        unsigned long len = varlen();
        if (type == 0x51 && len == 3)
            tempo = ((unsigned long)seq_p[0] << 16) | (seq_p[1] << 8) | seq_p[2];
        if (type == 0x7F && len >= 8 && seq_p[0] == 'X' && seq_p[1] == 'M' && seq_p[2] == (dev == MID_XG ? MID_MPU : dev))
            apply_block(seq_p, len);
        seq_p += len;
        if (type == 0x2F) {
            if (looping) { rewind_song(); return; }
            playing = 0; return;
        }
    } else if (st == 0xF0 || st == 0xF7) {
        unsigned long len = varlen(), i;
        if (GMDEV) {                                /* GM / GS / XG reset messages go to the synth */
            if (st == 0xF0) mpu_out(0xF0);
            for (i = 0; i < len; i++) mpu_out(seq_p[i]);
        }
        seq_p += len;
    } else if (st >= 0x80) {
        int a = *seq_p++, b = 0;
        running = st;
        if ((st & 0xF0) != 0xC0 && (st & 0xF0) != 0xD0) b = *seq_p++;
        channel_msg(st, a, b);
    } else { playing = 0; return; }                 /* data byte with no status: corrupt file */
    wait = varlen();
}

/* ---------------------------------------------------------------- public */

void mid_live(int st, int a, int b)
{
    int m = mapped;
    if (dev == MID_NONE) return;
    mapped = 0; live = 1;
    channel_msg(st, a, b);
    live = 0; mapped = m;
}

int mid_open(int device, int mpu_port)
{
    int i;
    mid_close();
    for (i = 0; i < 16; i++) { ch_prog[i] = 0; ch_vol[i] = 100; ch_expr[i] = 127; ch_bend[i] = 0; ch_sustain[i] = 0; ch_pan[i] = 0x30; }
    if (device == MID_OPL2 || device == MID_OPL3) {
        dev = device;
        nvoices = device == MID_OPL3 ? 18 : 9;
        opl_reset();
        return 1;
    }
    if (device == MID_MPU || device == MID_MT32 || device == MID_XG) {
        mpu = mpu_port ? mpu_port : 0x330;
        if (!mpu_reset()) return 0;
        dev = device;
        mpu_device_reset();
        return 1;
    }
    return 0;
}

void mid_stop(void)
{
    playing = 0;
    if (dev == MID_OPL2 || dev == MID_OPL3) opl_all_off();
    else if (dev != MID_NONE) mpu_all_off();
}

void mid_close(void)
{
    if (dev == MID_NONE) return;
    mid_stop();
    if (dev == MID_OPL2 || dev == MID_OPL3) {
        opl_reset();
        if (dev == MID_OPL3) opl_write(0x105, 0x00);
    } else mpu_device_reset();
    dev = MID_NONE;
}

int mid_play(const unsigned char *smf, unsigned long len, int loop)
{
    unsigned long hlen, tlen;
    mid_stop();
    if (dev == MID_NONE || len < 22) return 0;
    if (smf[0] != 'M' || smf[1] != 'T' || smf[2] != 'h' || smf[3] != 'd') return 0;
    hlen = ((unsigned long)smf[4] << 24) | (smf[5] << 16) | (smf[6] << 8) | smf[7];
    if (smf[9] != 0) return 0;                      /* format 0 only */
    ppq = (smf[12] << 8) | smf[13];
    if (!ppq || (ppq & 0x8000) || 8 + hlen + 8 > len) return 0;
    smf += 8 + hlen;
    if (smf[0] != 'M' || smf[1] != 'T' || smf[2] != 'r' || smf[3] != 'k') return 0;
    tlen = ((unsigned long)smf[4] << 24) | (smf[5] << 16) | (smf[6] << 8) | smf[7];
    if (8 + hlen + 8 + tlen > len) return 0;
    seq_start = smf + 8;
    seq_end = seq_start + tlen;
    looping = loop;
    acc = 0;
    rewind_song();
    playing = 1;
    return 1;
}

void mid_update(unsigned long usec)
{
    int budget = 4000;                              /* never spin forever on a bad file */
    if (!playing) return;
    /* A caller's clock can jump (DJGPP's uclock() does, by a whole 55 ms timer tick).  Never
       play more than a tenth of a second of music in one call: a bad reading then costs a
       brief slow-down instead of the rest of the tune at once. */
    if (usec > MID_MAX_STEP_US) usec = MID_MAX_STEP_US;
    acc += (unsigned long long)usec * ppq;
    while (playing && budget-- && acc >= (unsigned long long)wait * tempo) {
        acc -= (unsigned long long)wait * tempo;
        step();
    }
}

/* Jump to a position (milliseconds from the start) without sounding the notes on the way;
   programs, volumes and tempo changes are applied so the tune continues correctly. */
void mid_seek(unsigned long ms)
{
    unsigned long long target = (unsigned long long)ms * 1000 * ppq, at = 0;
    long budget = 400000;
    if (dev == MID_NONE || !seq_start) return;
    mid_stop();
    rewind_song();
    playing = 1; muted = 1;
    while (playing && budget-- > 0 && at + (unsigned long long)wait * tempo <= target) {
        at += (unsigned long long)wait * tempo;
        step();
    }
    muted = 0;
    acc = playing ? target - at : 0;
}

/* Overall level (0..127) and balance (0 left .. 64 centre .. 127 right) on the MIDI port.  An
   SC-55 has both (GS master volume and pan); an MT-32 has master volume only.  FM: the caller
   uses the card's mixer instead. */
void mid_master(int vol, int pan)
{
    unsigned char v;
    if (dev == MID_MT32) { v = (unsigned char)(vol * 100 / 127); mpu_roland(0x16, 0x10, 0x00, 0x16, &v, 1); }
    else if (dev == MID_XG) {
        unsigned char m[9] = {0xF0,0x43,0x10,0x4C,0x00,0x00,0x04,0,0xF7};
        m[7] = (unsigned char)vol; mpu_bytes(m, 9);
    } else if (dev == MID_MPU) {
        v = (unsigned char)vol; mpu_roland(0x42, 0x40, 0x00, 0x04, &v, 1);
        v = (unsigned char)(pan < 1 ? 1 : pan); mpu_roland(0x42, 0x40, 0x00, 0x06, &v, 1);
    }
}

/* sum of note-on velocities since the last call: a cheap level for meters */
unsigned mid_pulse(void) { unsigned p = pulse; pulse = 0; return p; }

int mid_playing(void)
{
    return playing;
}

int mid_device(void) { return dev; }

#ifdef MID_STATS
int mid_voices_on(void)                             /* voices still keyed on: 0 after a tune that ended cleanly */
{
    int i, n = 0;
    for (i = 0; i < 18; i++) n += voice[i].on;
    return n;
}
#endif
