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
 *   - loudness = velocity x channel volume on the General MIDI curve
 *   - when voices run out: reuse the one released longest ago, else the oldest
 */
#include <pc.h>
#include "midiplay.h"
#include "oplbank.h"

#define OPL_PORT 0x388

/* ---------------------------------------------------------------- OPL */

static int dev = MID_NONE, mpu = 0x330;
static int nvoices;
static const unsigned char op_slot[9] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};

typedef struct {
    unsigned char on, ch, note, bf;
    unsigned long stamp;
} Voice;
static Voice voice[18];
static unsigned long stamp;
static unsigned char ch_prog[16], ch_vol[16];

static void opl_write(int reg, int val)
{
    int port = OPL_PORT + ((reg & 0x100) ? 2 : 0), i;
    outportb(port, reg & 0xFF);
    for (i = 0; i < 6; i++) inportb(OPL_PORT);      /* 3.3 us address delay on a real OPL2 */
    outportb(port + 1, val);
    for (i = 0; i < 35; i++) inportb(OPL_PORT);     /* 23 us data delay */
}

int mid_detect_opl(void)
{
    int s1, s2, i;
    opl_write(0x04, 0x60); opl_write(0x04, 0x80);
    s1 = inportb(OPL_PORT);
    opl_write(0x02, 0xFF); opl_write(0x04, 0x21);
    for (i = 0; i < 300; i++) inportb(OPL_PORT);    /* let timer 1 overflow (80 us) */
    s2 = inportb(OPL_PORT);
    opl_write(0x04, 0x60); opl_write(0x04, 0x80);
    if ((s1 & 0xE0) != 0x00 || (s2 & 0xE0) != 0xC0) return MID_NONE;
    return (s2 & 0x06) == 0 ? MID_OPL3 : MID_OPL2;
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

static const OplIns *opl_find(int id)
{
    unsigned i;
    for (i = 0; i < OPL_BANK_SIZE; i++)
        if (opl_bank[i].id == id) return &opl_bank[i];
    return 0;
}

static void opl_key_off(int v)
{
    int set = v >= 9 ? 0x100 : 0, c = v % 9;
    if (!voice[v].on) return;
    opl_write(set + 0xB0 + c, voice[v].bf & 0x1F);
    voice[v].on = 0;
    voice[v].stamp = stamp++;
}

static int opl_alloc(void)
{
    int i, best = -1;
    for (i = 0; i < nvoices; i++)
        if (!voice[i].on && (best < 0 || voice[i].stamp < voice[best].stamp)) best = i;
    if (best >= 0) return best;
    for (best = 0, i = 1; i < nvoices; i++)
        if (voice[i].stamp < voice[best].stamp) best = i;
    opl_key_off(best);
    return best;
}

static void opl_voice_on(int ch, int key, const unsigned char *p, int note, int tune, int att)
{
    int v = opl_alloc();
    int set = v >= 9 ? 0x100 : 0, c = v % 9, m = op_slot[c], car = m + 3;
    int wmask = dev == MID_OPL3 ? 7 : 3;
    int fi, block, fnum, lv;

    opl_write(set + 0xB0 + c, 0);
    opl_write(set + 0x20 + m, p[0]);
    opl_write(set + 0x20 + car, p[1]);
    if (p[10] & 1) {                                /* additive: both operators are heard */
        lv = (p[2] & 0x3F) + att; if (lv > 63) lv = 63;
        opl_write(set + 0x40 + m, (p[2] & 0xC0) | lv);
    } else
        opl_write(set + 0x40 + m, p[2]);
    lv = (p[3] & 0x3F) + att; if (lv > 63) lv = 63;
    opl_write(set + 0x40 + car, (p[3] & 0xC0) | lv);
    opl_write(set + 0x60 + m, p[4]);
    opl_write(set + 0x60 + car, p[5]);
    opl_write(set + 0x80 + m, p[6]);
    opl_write(set + 0x80 + car, p[7]);
    opl_write(set + 0xE0 + m, p[8] & wmask);
    opl_write(set + 0xE0 + car, p[9] & wmask);
    opl_write(set + 0xC0 + c, (p[10] & 0x0F) | (dev == MID_OPL3 ? 0x30 : 0));

    if (note < 0) note = 0;
    fi = (note + 12) * 32 + tune / 2;               /* 1/32 semitones, one octave up (see top) */
    if (fi < 0) fi = 0;
    block = fi / 384 - 1;
    fnum = opl_fnum[fi % 384];
    while (block < 0) { fnum >>= 1; block++; }
    if (block > 7) block = 7;
    voice[v].bf = (block << 2) | (fnum >> 8);
    opl_write(set + 0xA0 + c, fnum & 0xFF);
    opl_write(set + 0xB0 + c, 0x20 | voice[v].bf);
    voice[v].on = 1; voice[v].ch = ch; voice[v].note = key;
    voice[v].stamp = stamp++;
}

static void opl_note_off(int ch, int key)
{
    int i;
    for (i = 0; i < nvoices; i++)
        if (voice[i].on && voice[i].ch == ch && voice[i].note == key) opl_key_off(i);
}

static void opl_note_on(int ch, int key, int vel)
{
    const OplIns *ins = opl_find(ch == 9 ? 128 + key : ch_prog[ch]);
    int att, note;
    if (!ins) return;
    att = opl_att[vel] + opl_att[ch_vol[ch]];
    if (att > 63) att = 63;
    note = ins->fixed ? ins->fixed : key;
    opl_voice_on(ch, key, ins->v1, note + ins->off1, 0, att);
    if (dev == MID_OPL3 && ins->two)
        opl_voice_on(ch, key, ins->v2, note + ins->off2, ins->tune, att);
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

static void channel_msg(int st, int a, int b)
{
    int ch = st & 0x0F, kind = st & 0xF0;
    if (dev == MID_OPL2 || dev == MID_OPL3) {
        if (kind == 0x90 && b) opl_note_on(ch, a, b);
        else if (kind == 0x80 || kind == 0x90) opl_note_off(ch, a);
        else if (kind == 0xC0) ch_prog[ch] = a;
        else if (kind == 0xB0 && a == 7) ch_vol[ch] = b;
        else if (kind == 0xB0 && (a == 120 || a == 123)) {
            int i;
            for (i = 0; i < nvoices; i++) if (voice[i].on && voice[i].ch == ch) opl_key_off(i);
        }
        return;
    }
    if (dev == MID_MT32) {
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
        seq_p += len;
        if (type == 0x2F) {
            if (looping) { rewind_song(); return; }
            playing = 0; return;
        }
    } else if (st == 0xF0 || st == 0xF7) {
        unsigned long len = varlen(), i;
        if (dev == MID_MPU) {                       /* GM / GS / XG reset messages go to the synth */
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

int mid_open(int device, int mpu_port)
{
    int i;
    mid_close();
    for (i = 0; i < 16; i++) { ch_prog[i] = 0; ch_vol[i] = 100; }
    if (device == MID_OPL2 || device == MID_OPL3) {
        dev = device;
        nvoices = device == MID_OPL3 ? 18 : 9;
        opl_reset();
        return 1;
    }
    if (device == MID_MPU || device == MID_MT32) {
        mpu = mpu_port ? mpu_port : 0x330;
        if (!mpu_reset()) return 0;
        dev = device;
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
    }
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
    acc += (unsigned long long)usec * ppq;
    while (playing && budget-- && acc >= (unsigned long long)wait * tempo) {
        acc -= (unsigned long long)wait * tempo;
        step();
    }
}

int mid_playing(void)
{
    return playing;
}
