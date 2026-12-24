/* Software mixer: music through the deck's tone controls, room sound effects on top. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xmas.h"

AudioCtl actl = {0.66f, 0.5f, 0.5f, 0.5f, 1, 0, 0};

static int rate = 22050;
static float lpL = 0, lpR = 0, hpL = 0, hpR = 0;
static float bass_a, treb_a;

typedef struct { short *data; int len; } Sample;
static Sample sfx[SFX_COUNT];
typedef struct { const Sample *s; float pos, step, gain; int delay; } Play;
#define NPLAY 6
static Play play[NPLAY];

static float frand(void) { return (float)rand() / RAND_MAX * 2 - 1; }

static float lp_state;
static float g_click(float t, float d) { (void)d; return (frand() * 0.6f + sinf(t * 6.2832f * 2200)) * expf(-t * 600); }
static float g_key(float t, float d) { (void)d; lp_state += (frand() - lp_state) * 0.3f; return (lp_state * 1.4f + 0.8f * sinf(t * 6.2832f * 310)) * expf(-t * 140); }
static float g_chime(float t, float d) { (void)d; return (sinf(t * 6.2832f * 1568) * 0.6f + sinf(t * 6.2832f * 1568 * 2.76f) * 0.3f * expf(-t * 6) + sinf(t * 6.2832f * 3136) * 0.15f) * expf(-t * 2.6f) * 0.8f; }
static float g_static(float t, float d) { return frand() * 0.5f * (t < d - 0.05f ? 1 : (d - t) / 0.05f) + (rand() % 40 == 0 ? frand() : 0); }
static float g_purr(float t, float d) { lp_state += (frand() - lp_state) * 0.04f; return lp_state * 3.0f * (0.5f + 0.5f * sinf(t * 6.2832f * 24)) * sinf(3.14159f * t / d); }
static float g_gong(float t, float d)
{
    (void)d;
    return (sinf(t * 6.2832f * 110) * 0.5f + sinf(t * 6.2832f * 167.3f) * 0.35f * expf(-t * 1.5f) +
            sinf(t * 6.2832f * 244.6f) * 0.3f * expf(-t * 2.2f) + sinf(t * 6.2832f * 312.1f) * 0.2f * expf(-t * 3.0f)) *
           expf(-t * 0.9f) * (1 - expf(-t * 60));
}
static float g_whoosh(float t, float d) { lp_state += (frand() - lp_state) * (0.05f + 0.25f * t / d); return lp_state * 2.2f * sinf(3.14159f * t / d); }
static float g_clunk(float t, float d) { (void)d; lp_state += (frand() - lp_state) * 0.2f; return (sinf(t * 6.2832f * (140 - t * 600)) + lp_state) * expf(-t * 45); }

static float sq(float ph) { return ph - (int)ph < 0.5f ? 1.0f : -1.0f; }
static float g_jump(float t, float d) { (void)d; return sq(t * (300 + 900 * t / 0.18f)) * 0.35f * (1 - t / 0.2f); }
static float g_coin(float t, float d) { (void)d; return sq(t * (t < 0.07f ? 988 : 1319)) * 0.3f * expf(-t * 6); }
static float g_stomp(float t, float d) { (void)d; return sq(t * (220 - 600 * t)) * 0.4f * expf(-t * 25); }
static float g_power(float t, float d) { static const float n[8] = {523, 659, 784, 1047, 587, 740, 880, 1175}; (void)d; return sq(t * n[(int)(t / 0.06f) & 7]) * 0.28f; }
static float g_die(float t, float d) { return sq(t * (600 - 500 * t / d)) * 0.3f * (1 - t / d); }
static float g_line(float t, float d) { return (sq(t * 880) * 0.5f + frand() * 0.4f) * 0.3f * (1 - t / d); }
static float g_chomp(float t, float d) { (void)d; return sq(t * (t < 0.04f ? 330 : 440)) * 0.25f; }
static float g_shoot(float t, float d) { return (sq(t * (1400 - 1200 * t / d)) * 0.3f) * (1 - t / d); }
static float g_boom(float t, float d) { lp_state += (frand() - lp_state) * 0.15f; return lp_state * 2.5f * (1 - t / d); }
/* a shell opening a long way off: a round, warm pop (a falling sine, a puff of soft air) and a gentle hush after,
   not a bang.  Every other sound here is small; this was the one that made you jump. */
static float g_firework(float t,float d)
{
    float f=expf(-t*26),ph=6.2832f*(95*t+4.2f*(1-expf(-t*30)));
    lp_state+=(frand()-lp_state)*(.04f+.16f*f);
    return (sinf(ph)*f*.85f*(1-expf(-t*900))+lp_state*(1.1f*f+.22f*expf(-t*5))+sinf(6.2832f*58*t)*.18f*expf(-t*9))*(1-t/d);
}
/* the crackle after some of them: little dry ticks, thick at first and thinning out */
static float crk;
static float g_crackle(float t,float d)
{
    if((float)rand()/RAND_MAX<.0016f*(1-t/d)*(1-t/d)*22050/rate)crk=.6f+.4f*(float)rand()/RAND_MAX;
    crk*=.86f;
    return frand()*crk*.55f+frand()*.012f*(1-t/d);
}
/* a little boat's horn, twice: toot toot */
static float g_toot(float t,float d)
{
    float a=t<.2f?t/.2f:t>.3f&&t<.55f?(t-.3f)/.25f:0;
    (void)d;
    if(a<=0)return 0;
    a=(a<.08f?a/.08f:1)*(a>.85f?(1-a)/.15f:1);
    return (sinf(t*6.2832f*294)*.5f+sq(t*294)*.12f+sinf(t*6.2832f*441)*.18f)*a*.8f;
}
/* the living room's visitors: a cardinal's two down-slurred whistles, and a squirrel's scolding chatter */
static float g_chirp(float t, float d)
{
    float u = t < .16f ? t : t - .2f;
    (void)d;
    if (u < 0 || u > .14f) return 0;
    return sinf(6.2832f * (3900 * u - 6000 * u * u)) * sinf(3.14159f * u / .14f) * .5f;
}
static float g_chitter(float t, float d)
{
    float u = t - (int)(t / .075f) * .075f;
    (void)d;
    lp_state += (frand() - lp_state) * .5f;
    return (sinf(6.2832f * 2600 * t) * .5f + lp_state * .6f) * expf(-u * 90) * .6f;
}
static float g_rattle(float t, float d) { (void)d; lp_state += (frand() - lp_state) * 0.5f; return lp_state * (sinf(t * 6.2832f * 9) > 0.3f ? 1.4f : 0.1f) * (1 - t / d); }
static float g_ting(float t, float d) { (void)d; return (sinf(t * 6.2832f * 2350) * 0.5f + sinf(t * 6.2832f * 3920) * 0.25f) * expf(-t * 5); }
static float g_bump(float t, float d) { (void)d; return sq(t * 160) * 0.4f * expf(-t * 30); }
static float g_jingle(float t, float d)
{
    float s = 0; int k;
    (void)d;
    for (k = 0; k < 4; k++) {
        float tt = t - k * 0.06f;
        if (tt > 0) s += sinf(tt * 6.2832f * (2600 + k * 310)) * expf(-tt * 14) * (frand() * 0.3f + 0.7f);
    }
    return s * 0.35f;
}

int audio_rate(void) { return rate; }
/* The effects are worked out sample by sample from the formulas above: sixteen seconds of sound, a second and a half
   of a slow machine's time.  So they are not all made before the program shows anything: sb_update() makes a slice each
   time it runs, those the opening scene wants first, and one asked for sooner is finished on the spot. */
static const struct { unsigned char id; short ms; float (*gen)(float t, float dur); } fx_def[] = {
    {SFX_FIREWORK, 800, g_firework},
    {SFX_TING, 900, g_ting},
    {SFX_WHOOSH, 800, g_whoosh},
    {SFX_CRACKLE, 1400, g_crackle},
    {SFX_POWER, 480, g_power},
    {SFX_BUMP, 120, g_bump},
    {SFX_JINGLE, 700, g_jingle},
    {SFX_COIN, 450, g_coin},
    {SFX_TOOT, 600, g_toot},
    {SFX_CLICK, 40, g_click},
    {SFX_KEY, 70, g_key},
    {SFX_CHIME, 1600, g_chime},
    {SFX_STATIC, 380, g_static},
    {SFX_PURR, 1600, g_purr},
    {SFX_GONG, 2600, g_gong},
    {SFX_CLUNK, 120, g_clunk},
    {SFX_JUMP, 200, g_jump},
    {SFX_STOMP, 150, g_stomp},
    {SFX_DIE, 900, g_die},
    {SFX_LINE, 350, g_line},
    {SFX_CHOMP, 80, g_chomp},
    {SFX_SHOOT, 120, g_shoot},
    {SFX_BOOM, 500, g_boom},
    {SFX_RATTLE, 600, g_rattle},
    {SFX_CHIRP, 360, g_chirp},
    {SFX_CHITTER, 450, g_chitter},
};
#define NFX (int)(sizeof fx_def / sizeof fx_def[0])
static int fx_done[NFX];
static float fx_lp[NFX];
static void fx_make(int k, int n)
{
    Sample *s = &sfx[fx_def[k].id];
    float dur = fx_def[k].ms / 1000.0f, keep = lp_state;
    int i = fx_done[k], len = rate * fx_def[k].ms / 1000, end = n > len - i ? len : i + n;
    if (i >= len) return;
    if (!s->data) {
        s->data = malloc(len * sizeof(short));
        if (!s->data) { fx_done[k] = 1 << 30; return; }     /* no memory for this effect: it just stays silent */
        s->len = len;
    }
    lp_state = fx_lp[k];                        /* each noise keeps its own filter from slice to slice */
    for (; i < end; i++) {
        float v = fx_def[k].gen((float)i / rate, dur) * 20000;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        s->data[i] = (short)v;
    }
    fx_lp[k] = lp_state; lp_state = keep; fx_done[k] = i;
}
void audio_prepare(int n)
{
    static int k = 0;
    while (k < NFX && fx_done[k] >= rate * fx_def[k].ms / 1000) k++;
    if (k < NFX) fx_make(k, n);
}

void audio_init(int r)
{
    rate = r;
    bass_a = 1 - expf(-6.2832f * 220 / rate);
    treb_a = 1 - expf(-6.2832f * 3200 / rate);
}

float fw_gain=0.75f;
void audio_sfx(int which){audio_sfx_at(which,0);}
void audio_sfx_at(int which,int frames)
{
    static const float pent[5] = {1.0f, 1.122f, 1.26f, 1.498f, 1.682f};
    int i, best = 0;
    for (i = 0; i < NPLAY; i++) if (!play[i].s) { best = i; break; }
    if (i == NPLAY) {
        for (i = 1; i < NPLAY; i++) if (play[i].pos > play[best].pos) best = i;
    }
    for (i = 0; i < NFX; i++) if (fx_def[i].id == which) fx_make(i, 1 << 24);
    play[best].s = &sfx[which];
    play[best].pos = 0;play[best].delay=frames;
    play[best].step = which == SFX_CHIME ? pent[rand() % 5] : which == SFX_FIREWORK ? 0.8f + (rand() & 63) * 0.006f : 1.0f;
    play[best].gain = which == SFX_FIREWORK ? fw_gain : which == SFX_CRACKLE ? fw_gain * .8f : which == SFX_CLICK ? 0.35f : which == SFX_STATIC ? 0.3f : which >= SFX_JUMP && which <= SFX_BUMP ? 0.4f : 0.55f;
}

static struct { const short *pcm; int len, pos; float gain; } onesh[3];
void audio_play_pcm(const short *pcm, int len, float gain)
{
    int i, best = 0;
    for (i = 0; i < 3; i++) if (!onesh[i].pcm) { best = i; break; }
    onesh[best].pcm = pcm; onesh[best].len = len; onesh[best].pos = 0; onesh[best].gain = gain;
}

void audio_stop_pcm(void) { int i; for (i = 0; i < 3; i++) onesh[i].pcm = NULL; }

/* nearest whole number without touching the FPU's rounding mode (good to +-4 million) */
static int irn(float v) { union { float f; long i; } u; u.f = v + 12582912.0f; return (int)(u.i - 0x4B400000L); }

void audio_mix(short *out, int frames)
{
    static float L[4096], R[4096];
    float bg, tg, gl, gr, vol, pkL = 0, pkR = 0;
    int i, p, hush = 0;
    if (frames > 4096) frames = 4096;
    memset(L, 0, frames * sizeof(float));
    memset(R, 0, frames * sizeof(float));
    if (games_music_on()) games_music_render(L, R, frames, rate);       /* the cartridge's own music, deck on or off: the tape waits */
    else if (!actl.mute) music_render(L, R, frames, rate);
    for (p = 0; p < 3; p++) {                 /* one-shot speech */
        if (!onesh[p].pcm) continue;
        for (i = 0; i < frames && onesh[p].pos < onesh[p].len; i++) {
            float v = onesh[p].pcm[onesh[p].pos++] / 32768.0f * onesh[p].gain;
            L[i] += v; R[i] += v;
        }
        if (onesh[p].pos >= onesh[p].len) onesh[p].pcm = NULL;
    }

    bg = powf(10.0f, (actl.bass - 0.5f) * 24 / 20);       /* +-12 dB shelves */
    tg = powf(10.0f, (actl.treble - 0.5f) * 24 / 20);
    gl = actl.balance < 0.5f ? 1 : (1 - actl.balance) * 2;
    gr = actl.balance > 0.5f ? 1 : actl.balance * 2;
    vol = actl.volume * actl.volume * 1.3f;
    if (bg > 0.99f && bg < 1.01f && tg > 0.99f && tg < 1.01f) {       /* both tone knobs at the middle: nothing to filter */
        float g1 = gl * vol, g2 = gr * vol;
        union { float f; unsigned long u; } q;
        unsigned long pa = 0, pb = 0;                 /* the peaks, compared as bit patterns: no floating compare per sample */
        for (i = 0; i < frames; i++) {
            q.f = L[i] * g1; L[i] = q.f; q.u &= 0x7fffffffUL; if (q.u > pa) pa = q.u;
            q.f = R[i] * g2; R[i] = q.f; q.u &= 0x7fffffffUL; if (q.u > pb) pb = q.u;
        }
        q.u = pa; pkL = q.f; q.u = pb; pkR = q.f;
        hush = !(pa | pb);
        if (frames > 0) { lpL = hpL = L[frames - 1] / (g1 > 0.001f ? g1 : 1); lpR = hpR = R[frames - 1] / (g2 > 0.001f ? g2 : 1); }
    } else
    for (i = 0; i < frames; i++) {
        float l = L[i], r = R[i];
        lpL += (l - lpL) * bass_a; lpR += (r - lpR) * bass_a;
        hpL += (l - hpL) * treb_a; hpR += (r - hpR) * treb_a;
        l = l + (bg - 1) * lpL + (tg - 1) * (l - hpL);
        r = r + (bg - 1) * lpR + (tg - 1) * (r - hpR);
        l *= gl * vol; r *= gr * vol;
        if (fabsf(l) > pkL) pkL = fabsf(l);
        if (fabsf(r) > pkR) pkR = fabsf(r);
        L[i] = l; R[i] = r;
    }
    pkL = pkL > 1 ? 1 : pkL; pkR = pkR > 1 ? 1 : pkR;
    actl.vu_l = pkL > actl.vu_l ? pkL : actl.vu_l * 0.82f;
    actl.vu_r = pkR > actl.vu_r ? pkR : actl.vu_r * 0.82f;

    for (p = 0; p < NPLAY; p++) {
        Play *pl = &play[p];
        if (!pl->s) continue;
        for (i = 0; i < frames; i++) {
            int k = (int)pl->pos;
            if(pl->delay>0){pl->delay--;continue;}
            float v;
            if (k >= pl->s->len) { pl->s = NULL; break; }
            v = pl->s->data[k] / 32768.0f * pl->gain;
            L[i] += v; R[i] += v;
            pl->pos += pl->step;
        }
    }
    if (hush) for (p = 0; p < NPLAY; p++) if (play[p].s) hush = 0;
    if (hush) { memset(out, 0, frames * 2 * sizeof(short)); return; }      /* nothing playing at all: a block of silence */
    for (i = 0; i < frames; i++) {
        /* soft clip, x - 0.15 x^3, in whole numbers (1.0 = 32768): the same curve at a third of the instructions,
           which matters on a slow machine because this loop runs for every sample whatever else is going on */
        int l = irn(L[i] * 32768.0f), r = irn(R[i] * 32768.0f);
        l = l > 46340 ? 46340 : l < -46340 ? -46340 : l;        /* the curve goes on, flat, to 1.41: cut off at 1.0 it jumped by a seventh at every loud peak */
        r = r > 46340 ? 46340 : r < -46340 ? -46340 : r;
        l -= (((((l * l) >> 16) * l) >> 14) * 4915 >> 15);
        r -= (((((r * r) >> 16) * r) >> 14) * 4915 >> 15);
        out[i * 2] = (short)((l * 32000) >> 15);
        out[i * 2 + 1] = (short)((r * 32000) >> 15);
    }
}
