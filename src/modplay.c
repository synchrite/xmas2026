/* A ProTracker module (.MOD) player for the tape deck.
 *
 * 4-channel "M.K." modules and the multi-channel "xCHN"/"nnCH" kinds (up to 32 channels);
 * 31 samples; the usual effects
 * (arpeggio, slides, tone portamento, vibrato, tremolo, sample offset, volume slides, jumps,
 * pattern break, speed/tempo, and the E-commands for fine slides, loops, retrigger, cut and delay).
 * mod_render mixes a block at a time, cut at the song's ticks; the tape engine (music.c) keeps the clock: PLAY, PAUSE,
 * F.FWD, REW, the counter and the liner notes work as for any other song.
 *
 * Modules are not part of this project.  They come from the owner's private gift folder (GIFT.DAT,
 * see tools/package.py) and are never in the repository or the web version. */
#include <math.h>
#include <string.h>

void (*mod_note_hook)(int frame);
static int note_hit, note_drm;
void (*mod_drum_hook)(int frame);       /* a drum was struck: a sample named drum, kick or snare */
#define MAXCH 32
typedef struct {
    const signed char *data; long len, lstart, llen; int vol, fine, drum;
} Smp;
typedef struct {
    const Smp *s; double pos, step; int period, target, vol, fine, note_period;
    int fx, arg, porta, vib_pos, vib_arg, trem_pos, trem_arg, offs, loop_row, loop_cnt, pan, delay_smp, delay_per;
} Chan;

static const unsigned char *mod; static long mod_len;
static Smp smp[32];
static Chan ch[MAXCH];
static int nch, song_len, order_pos, row, tickn, speed, bpm, ended, pbreak, pjump, ok, loop_ord, loop_row;
static const unsigned char *orders, *patterns;
static double smp_left, out_rate = 22050, played, limit_s = 1e9;
static float user_gain = 1;
static const signed char sine[32] = {0,24,49,74,97,120,141,161,180,197,212,224,235,244,250,253,255,253,250,244,235,224,212,197,180,161,141,120,97,74,49,24};

static int tuned(int period, int fine) { return fine ? (int)(period * pow(2.0, -fine / 96.0) + 0.5) : period; }
static void set_step(Chan *c, int period) { c->step = period > 0 ? 3546894.6 / period / out_rate : 0; }

int mod_open(const unsigned char *d, long len, double rate)
{
    int i, npat = 0;
    long off;
    ok = 0;
    if (!d || len < 1084) return 0;
    nch = !memcmp(d + 1080, "M.K.", 4) || !memcmp(d + 1080, "M!K!", 4) || !memcmp(d + 1080, "FLT4", 4) || !memcmp(d + 1080, "4CHN", 4) ? 4 :
          !memcmp(d + 1081, "CHN", 3) && d[1080] >= '1' && d[1080] <= '9' ? d[1080] - '0' :
          /* TakeTracker and friends write the channel count as two digits: "10CH" .. "32CH". */
          !memcmp(d + 1082, "CH", 2) && d[1080] >= '1' && d[1080] <= '3' && d[1081] >= '0' && d[1081] <= '9'
              ? (d[1080] - '0') * 10 + (d[1081] - '0') : 0;
    if (nch > MAXCH) nch = 0;
    if (!nch) return 0;
    mod = d; mod_len = len; out_rate = rate;
    song_len = d[950]; orders = d + 952; patterns = d + 1084;
    if (song_len < 1 || song_len > 128) return 0;
    for (i = 0; i < 128; i++) if (orders[i] > npat) npat = orders[i];
    off = 1084 + (long)(npat + 1) * 64 * nch * 4;
    memset(smp, 0, sizeof smp);
    for (i = 1; i <= 31; i++) {
        const unsigned char *h = d + 20 + (i - 1) * 30;
        Smp *s = &smp[i];
        s->len = ((h[22] << 8) | h[23]) * 2L; s->fine = h[24] & 15; if (s->fine > 7) s->fine -= 16;
        s->vol = h[25] > 64 ? 64 : h[25];
        s->lstart = ((h[26] << 8) | h[27]) * 2L; s->llen = ((h[28] << 8) | h[29]) * 2L;
        if (off + s->len > len) s->len = len > off ? len - off : 0;
        if (s->llen <= 2) s->llen = 0;
        else if (s->lstart + s->llen > s->len) s->llen = s->lstart < s->len ? s->len - s->lstart : 0;
        s->data = (const signed char *)d + off; off += s->len;
        { int k; char nm[23]; for (k = 0; k < 22; k++) nm[k] = (char)(h[k] | 32); nm[22] = 0;
          s->drum = strstr(nm, "drum") || strstr(nm, "kick") || strstr(nm, "snare"); }
    }
    memset(ch, 0, sizeof ch);
    for (i = 0; i < nch; i++) ch[i].pan = (i & 3) == 0 || (i & 3) == 3 ? 0 : 1;
    order_pos = 0; row = 0; tickn = 0; speed = 6; bpm = 125; ended = 0; pbreak = pjump = -1; smp_left = 0; played = 0;
    /* a tune stored as one pass of its loop (tools/xm/modloop.py): where to go back to at the end */
    loop_ord = d[951] & 0x80 ? d[951] & 0x7F : -1; loop_row = d[19] & 63;
    if (loop_ord >= song_len) loop_ord = -1;
    ok = 1;
    return 1;
}

static void trigger(Chan *c)
{
    if(c->s && c->s->len && c->vol){note_hit=1;if(c->s->drum)note_drm=1;}
    c->pos = c->offs; c->offs = 0;
    c->period = c->note_period; set_step(c, c->period);
    if (!(c->vib_arg & 0x100)) c->vib_pos = 0;
}
static void do_row(void)
{
    const unsigned char *p = patterns + (long)orders[order_pos] * 64 * nch * 4 + row * nch * 4;
    int i;
    if (p + nch * 4 > mod + mod_len) { ended = 1; return; }
    for (i = 0; i < nch; i++, p += 4) {
        Chan *c = &ch[i];
        int sn = (p[0] & 0xF0) | (p[2] >> 4), per = ((p[0] & 15) << 8) | p[1], fx = p[2] & 15, arg = p[3];
        c->fx = fx; c->arg = arg;
        if (sn > 0 && sn < 32) { c->s = &smp[sn]; c->vol = c->s->vol; c->fine = c->s->fine; }
        if (fx == 14 && (arg >> 4) == 5) c->fine = (arg & 15) > 7 ? (arg & 15) - 16 : (arg & 15);
        if (per) {
            int np = tuned(per, c->fine);
            if (fx == 3 || fx == 5) c->target = np;
            else {
                c->note_period = np;
                if (fx == 9) { if (arg) c->offs = arg * 256; else c->offs = 0; }
                if (fx == 14 && (arg >> 4) == 13 && (arg & 15)) c->delay_smp = 1;
                else trigger(c);
            }
        }
        switch (fx) {
        case 3: if (arg) c->porta = arg; break;
        case 4: if (arg & 15) c->vib_arg = (c->vib_arg & 0xF0) | (arg & 15); if (arg >> 4) c->vib_arg = (c->vib_arg & 0x0F) | (arg & 0xF0); break;
        case 7: if (arg & 15) c->trem_arg = (c->trem_arg & 0xF0) | (arg & 15); if (arg >> 4) c->trem_arg = (c->trem_arg & 0x0F) | (arg & 0xF0); break;
        case 11: pjump = arg; if (pbreak < 0) pbreak = 0; break;
        case 12: c->vol = arg > 64 ? 64 : arg; break;
        case 13: pbreak = (arg >> 4) * 10 + (arg & 15); if (pbreak > 63) pbreak = 0; if (pjump < 0) pjump = order_pos + 1; break;
        case 15: if (arg) { if (arg < 32) speed = arg; else bpm = arg; } break;
        case 14:
            switch (arg >> 4) {
            case 1: c->period -= arg & 15; if (c->period < 113) c->period = 113; set_step(c, c->period); break;
            case 2: c->period += arg & 15; if (c->period > 856) c->period = 856; set_step(c, c->period); break;
            case 6:
                if (!(arg & 15)) c->loop_row = row;
                else if (c->loop_cnt == 0) { c->loop_cnt = arg & 15; pbreak = c->loop_row; pjump = order_pos; }
                else if (--c->loop_cnt) { pbreak = c->loop_row; pjump = order_pos; }
                break;
            case 10: c->vol += arg & 15; if (c->vol > 64) c->vol = 64; break;
            case 11: c->vol -= arg & 15; if (c->vol < 0) c->vol = 0; break;
            }
            break;
        }
    }
}
static void do_tick(void)
{
    int i;
    for (i = 0; i < nch; i++) {
        Chan *c = &ch[i];
        int a = c->arg, per = c->period;
        switch (c->fx) {
        case 0: if (a && c->period) { int k = tickn % 3, semi = k == 1 ? a >> 4 : k == 2 ? a & 15 : 0; per = (int)(c->period * pow(2.0, -semi / 12.0)); } break;
        case 1: c->period -= a; if (c->period < 113) c->period = 113; per = c->period; break;
        case 2: c->period += a; if (c->period > 856) c->period = 856; per = c->period; break;
        case 5: case 6: case 10: {
            int up = a >> 4, dn = a & 15;
            if (up) c->vol += up; else c->vol -= dn;
            if (c->vol > 64) c->vol = 64;
            if (c->vol < 0) c->vol = 0;
            if (c->fx == 10) break; }
            if (c->fx == 6) goto vib;
            /* fall through: 5 = tone portamento + volume slide */
        case 3:
            if (c->target && c->period) {
                if (c->period < c->target) { c->period += c->porta; if (c->period > c->target) c->period = c->target; }
                else { c->period -= c->porta; if (c->period < c->target) c->period = c->target; }
                per = c->period;
            }
            break;
        case 4: vib:
            c->vib_pos = (c->vib_pos + (c->vib_arg >> 4 & 15)) & 63;
            per = c->period + ((c->vib_pos < 32 ? sine[c->vib_pos] : -sine[c->vib_pos - 32]) * (c->vib_arg & 15)) / 128;
            break;
        case 7: c->trem_pos = (c->trem_pos + (c->trem_arg >> 4)) & 63; break;
        case 14:
            if ((a >> 4) == 9 && (a & 15) && tickn % (a & 15) == 0) c->pos = 0;
            else if ((a >> 4) == 12 && tickn == (a & 15)) c->vol = 0;
            else if ((a >> 4) == 13 && tickn == (a & 15) && c->delay_smp) { c->delay_smp = 0; trigger(c); per = c->period; }
            break;
        }
        set_step(c, per);
    }
}
static void advance(void)        /* one tick of the song */
{
    if (ended) return;
    if (tickn == 0) do_row(); else do_tick();
    if (++tickn >= speed) {
        tickn = 0;
        if (pjump >= 0 || pbreak >= 0) {
            int np = pjump >= 0 ? pjump : order_pos + 1;
            if (np < order_pos || (np == order_pos && pbreak <= row && ch[0].loop_cnt == 0 && ch[1].loop_cnt == 0 && ch[2].loop_cnt == 0 && ch[3].loop_cnt == 0)) ended = 1;   /* the song loops: once is enough */
            order_pos = np; row = pbreak >= 0 ? pbreak : 0; pjump = pbreak = -1;
        } else if (++row >= 64) { row = 0; order_pos++; }
        if (order_pos >= song_len) {
            if (loop_ord >= 0) { order_pos = loop_ord; row = loop_row; }       /* round again: mod_limit() ends it */
            else ended = 1;
        }
    }
}

/* Mix n samples of one channel into acc.  Integer arithmetic and one tight loop per stretch of
   sample: a tape used to cost a third of the machine at one call and forty floating point steps
   per channel per output sample.  acc holds sample * 256 * volume. */
#ifdef __i386__
void ta_mix(int *acc, const signed char *p, int n, unsigned frac, unsigned stepf, int stepi, int vol);
#endif
static void mix_chan(Chan *c, int *acc, int n)
{
    const Smp *s = c->s;
    int v = c->vol;
    long end;
    if (!s || !s->len || c->step <= 0) return;
    if (c->fx == 7) { v += ((c->trem_pos < 32 ? sine[c->trem_pos] : -sine[c->trem_pos - 32]) * (c->trem_arg & 15)) / 64; if (v < 0) v = 0; if (v > 64) v = 64; }
    end = s->llen ? s->lstart + s->llen : s->len;
    if (end > s->len) end = s->len;
    while (n > 0) {
        long ip = (long)c->pos;
        int run;
        if (ip >= end) {
            if (!s->llen) return;
            c->pos = s->lstart + fmod(c->pos - s->lstart, (double)s->llen);
            ip = (long)c->pos;
            if (ip >= end) return;
        }
        run = (int)((end - 1 - c->pos) / c->step);      /* all of these have a next sample to lean on */
        if (run > n) run = n;
        if (run <= 0) {                                 /* one at a time at the very end; the last leans on the loop's start */
            int a = s->data[ip], b = ip + 1 < end ? s->data[ip + 1] : s->llen ? s->data[s->lstart] : 0;
            *acc++ += (a * 256 + (int)((b - a) * (c->pos - ip) * 256)) * v;
            c->pos += c->step; n--;
            continue;
        }
        if (v) {
            const signed char *p = s->data + ip;
            unsigned f = (unsigned)((c->pos - ip) * 65536), st = (unsigned)(c->step * 65536);
#if defined __i386__ && !defined MIX_IN_C
            ta_mix(acc, p, run, f << 16, st << 16, (int)(st >> 16), v);       /* the loop below, by hand (titleasm.S) */
#else
            int i;
            for (i = 0; i < run; i++) {
                int a = p[0];
                acc[i] += (a * 256 + (((p[1] - a) * (int)(f >> 1)) >> 7)) * v;
                f += st; p += f >> 16; f &= 0xFFFF;
            }
#endif
        }
        acc += run; n -= run; c->pos += c->step * run;
    }
}

/* add n samples to L and R; returns how many were made (fewer when the song ends) */
int mod_render(float *L, float *R, int n)
{
    static int acc[2][512];
    int done = 0, i, k;
    while (done < n && ok && !ended) {
        float g, dg = 0;
        if (smp_left <= 0) { note_hit=note_drm=0;advance();if(note_hit && mod_note_hook)mod_note_hook(done);if(note_drm && mod_drum_hook)mod_drum_hook(done); smp_left += out_rate * 2.5 / bpm; if (ended) break; }
        k = (int)ceil(smp_left);
        if (k > 512) k = 512;
        if (k > n - done) k = n - done;
        memset(acc, 0, sizeof acc);
        for (i = 0; i < nch; i++) mix_chan(&ch[i], acc[ch[i].pan], k);
        g = user_gain * 0.26f / (256.0f * 128.0f * 64.0f) * (nch > 4 ? 4.0f / nch + 0.3f : 1.0f);
        if (played > limit_s - 2.5) {                   /* fade out at the cut */
            float a = (float)((limit_s - played) / 2.5);
            dg = -g * (float)(1 / (2.5 * out_rate)); g *= a > 0 ? a : 0; if (a <= 0) dg = 0;
        }
        for (i = 0; i < k; i++, g += dg) {
            float l = acc[0][i], r = acc[1][i];
            L[done + i] += (l * 0.72f + r * 0.28f) * g;
            R[done + i] += (r * 0.72f + l * 0.28f) * g;
        }
        smp_left -= k; played += k / out_rate; done += k;
    }
    return done;
}
int mod_ended(void) { return !ok || ended; }
void mod_limit(double secs) { limit_s = secs > 0 ? secs : 1e9; }
void mod_gain(float g) { user_gain = g > 0 ? g : 1; }

/* run the song silently to a time (the deck's F.FWD and REW, and the length measurement) */
static double run_to(double secs)
{
    double t = 0;
    while (!ended && t < secs) { advance(); t += 2.5 / bpm; }
    return t;
}
void mod_seek(double secs)
{
    if (!ok) return;
    mod_open(mod, mod_len, out_rate);
    played = run_to(secs);
}
double mod_length(const unsigned char *d, long len)        /* seconds until the song ends or loops; 0 if it is not a module */
{
    double t;
    if (!mod_open(d, len, 22050)) return 0;
    t = run_to(900);
    ok = 0;
    return t;
}
