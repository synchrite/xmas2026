/* Live text-to-speech through Creative's SBTALKER (First Byte SmoothTalker),
 * loaded with our XMASCAP.DRV output driver so the voice is captured into a
 * DOS buffer and mixed by our own engine instead of grabbing the Sound Blaster.
 *
 * SBTALKER interface (from READ.EXE): INT 2Fh AX=FBFBh -> AX=0, ES:BX = block;
 * far function at [block+4]; English text as a Pascal string at block+20h;
 * function AL=7 speaks it. XMASCAP.DRV appends every sample to the buffer
 * whose address we put in interrupt vector 6Eh (word count, then bytes). */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <process.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include <signal.h>
#include <setjmp.h>

/* SBTALKER is a 1990 TSR, reached by asking the DPMI host to call real-mode code.  Not every
   host survives that: DOSBox-X in a browser faults inside it, and a fault in a corner of the
   demo should not take the whole demo down.  So the two calls that go out to the TSR run
   under a guard, and if one of them falls over the voice simply switches itself off. */
static jmp_buf boom;
static void on_boom(int sig) { (void)sig; longjmp(boom, 1); }
static void (*old_segv)(int), (*old_fpe)(int);
static void guard_on(void) { old_segv = signal(SIGSEGV, on_boom); old_fpe = signal(SIGFPE, on_boom); }
static void guard_off(void) { signal(SIGSEGV, old_segv); signal(SIGFPE, old_fpe); }

#include "xmas.h"

#define TALK_RATE 8475          /* SmoothTalker output rate through the SB driver */
#define STRETCH 1.22            /* speak this much slower, same pitch (WSOLA) */

/* WSOLA time stretch: overlap-add Hann-windowed slices, each aligned to the
 * waveform so the pitch and the robot timbre are kept */
static float *wsola(const float *x, int n, float alpha, int *outn)
{
    const int W = 256, Hs = W / 2, D = 40;
    float Ha = Hs / alpha, *y, *win;
    int frames = (int)((n - W) / Ha), k, i, prev = 0, len = frames * Hs + W;
    if (frames < 2) { y = malloc(n * sizeof(float)); memcpy(y, x, n * sizeof(float)); *outn = n; return y; }
    y = calloc(len, sizeof(float));
    win = malloc(W * sizeof(float));
    for (i = 0; i < W; i++) win[i] = 0.5f - 0.5f * cosf(6.2831853f * i / W);
    for (k = 0; k < frames; k++) {
        int ideal = (int)(k * Ha), best = ideal, d;
        if (k > 0) {
            float bestc = -1e30f;
            int nat = prev + Hs;                     /* natural continuation of the last slice */
            for (d = -D; d <= D; d++) {
                int c0 = ideal + d;
                float c = 0;
                if (c0 < 0 || c0 + W > n || nat + W > n) continue;
                for (i = 0; i < W; i += 2) c += x[c0 + i] * x[nat + i];
                if (c > bestc) { bestc = c; best = c0; }
            }
        }
        if (best < 0) best = 0;
        if (best + W > n) best = n - W;
        for (i = 0; i < W; i++) y[k * Hs + i] += x[best + i] * win[i];
        prev = best;
    }
    free(win);
    *outn = len;
    return y;
}

/* Fit a sung syllable to its score duration without changing its pitch.
   Caller owns both the original buffer and the returned buffer. */
short *talker_fit_pcm(const short *pcm, int n, int target)
{
    float *x, *y; short *out; int i, yn;
    if (n < 256 || target < 256) return NULL;
    x = malloc(n * sizeof(float));
    if (!x) return NULL;
    for (i = 0; i < n; i++) x[i] = pcm[i];
    y = wsola(x, n, target / (float)n, &yn); free(x);
    if (!y) return NULL;
    out = malloc(target * sizeof(short));
    if (out) for (i = 0; i < target; i++) {
        float v = i < yn ? y[i] : 0;
        out[i] = (short)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
    }
    free(y); return out;
}

/* ---- singing: pitch-synchronous overlap-add (TD-PSOLA) ----
   SmoothTalker speaks on a steady pitch near 90 Hz.  Each of its pitch pulses is cut out with a
   two-period Hann window and laid down again one sung period apart, so the note is exact and
   steady while the vowel keeps the speaker's own colour (resampling would also squeeze the
   formants: a chipmunk on high notes, a growl on low ones).  The vowel is held to fill the
   note and the consonants keep their spoken length, as a singer does; *pre says how long the
   consonants before the vowel last, so the caller can start early and put the vowel on the beat.
   A word held over several notes (a slur) is one sound: note s is sung at hz[s] until output
   sample upto[s], with a 25 ms glide into each new note. */
#define SING_RATE 22050
#define AH 110                                  /* analysis hop, 5 ms */
#define LAG0 110                                /* pitch search 200 Hz ... */
#define LAG1 368                                /* ... 60 Hz */
static float hann[257];                        /* half a Hann window, 0 .. 1 of its width */
static float sing_ac(const short *x, int c, int lag, int nw)   /* normalised autocorrelation, every 2nd sample */
{
    float s = 0, e0 = 1, e1 = 1;
    int i;
    for (i = 0; i < nw; i += 2) { float a = x[c + i], b = x[c + i + lag]; s += a * b; e0 += a * a; e1 += b * b; }
    return s / sqrtf(e0 * e1);
}
short *talker_sing_pcm(const short *pcm, int n, const float *hz, const int *upto, int nseg, float vib, int *pre)
{
    int target = upto[nseg - 1], sg = 0;
    const int NW = 512;
    const short *x;
    int a = 0, b = n, len, nf, f, i, k, nmk = 0, last, pos, V = 0, U = 0, fv = -1;
    short *per, *out;
    int *mk, *mp;
    unsigned char *vo;
    float *rms, *opos, *acc, emax = 1, sv, su, t, gain, pk = 1, ev = 0;
    long nv = 0;
    *pre = 0;
    if (hann[0] == 0) for (i = 0; i <= 256; i++) hann[i] = 0.5f + 0.5f * cosf(3.14159265f * i / 256);
    while (a < n - 1 && abs(pcm[a]) < 300) a++;                  /* trim the silence around the word (not a soft s) */
    while (b > a + 1 && abs(pcm[b - 1]) < 300) b--;
    x = pcm + a; len = b - a;
    if (len < NW + LAG1 + 4 * AH || target < 512 || hz[0] < 40) return NULL;
    nf = len / AH + 1;
    per = malloc(nf * sizeof(short)); vo = malloc(nf); rms = malloc(nf * sizeof(float)); opos = malloc((nf + 1) * sizeof(float));
    mk = malloc((len / 40 + 16) * sizeof(int)); mp = malloc((len / 40 + 16) * sizeof(int));
    acc = calloc(target + 2 * LAG1 + 2, sizeof(float));
    if (!per || !vo || !rms || !opos || !mk || !mp || !acc) { free(per); free(vo); free(rms); free(opos); free(mk); free(mp); free(acc); return NULL; }
    {   /* loudness of each 5 ms, and its pitch every 10 ms: a coarse search in whole numbers on a
           quarter-rate copy, then a fine one round the best lag (a Pentium 200 has a song to sing) */
        int n4 = len / 4, *y4 = malloc((n4 + 1) * sizeof(int));
        double *e4 = malloc((n4 + 2) * sizeof(double));
        if (!y4 || !e4) { free(y4); free(e4); free(per); free(vo); free(rms); free(opos); free(mk); free(mp); free(acc); return NULL; }
        for (i = 0; i < n4; i++) y4[i] = (x[4 * i] + x[4 * i + 1] + x[4 * i + 2] + x[4 * i + 3]) >> 6;
        for (e4[0] = 0, i = 0; i < n4; i++) e4[i + 1] = e4[i] + (double)y4[i] * y4[i];
        for (f = 0; f < nf; f++) {
            int c = f * AH - NW / 2, best = 0, c4, l4, b4 = 0;
            float e = 0, br = -1;
            double bs = -1;
            if (c < 0) c = 0;
            if (c > len - NW - LAG1 - 4) c = len - NW - LAG1 - 4;
            for (i = 0; i < NW; i += 2) e += (float)x[c + i] * x[c + i];
            rms[f] = sqrtf(e / (NW / 2));
            if (rms[f] > emax) emax = rms[f];
            if (f & 1) { per[f] = per[f - 1]; vo[f] = vo[f - 1]; continue; }
            c4 = c / 4;
            for (l4 = LAG0 / 4; l4 <= LAG1 / 4; l4++) {
                int sm = 0; double sc;
                for (i = 0; i < NW / 4; i++) sm += y4[c4 + i] * y4[c4 + i + l4];
                if (sm <= 0) continue;
                sc = (double)sm * sm / ((e4[c4 + NW / 4] - e4[c4] + 1) * (e4[c4 + l4 + NW / 4] - e4[c4 + l4] + 1));
                if (sc > bs) { bs = sc; b4 = l4; }
            }
            for (k = b4 * 4 - 3; k <= b4 * 4 + 3; k++) if (k >= LAG0 - 3 && k <= LAG1 + 3) { float r = sing_ac(x, c, k, NW); if (r > br) { br = r; best = k; } }
            per[f] = (short)(best ? best : b4 * 4); vo[f] = br > 0.45f;
        }
        free(y4); free(e4);
    }
    for (f = 0; f < nf; f++) if (rms[f] < emax * 0.08f) vo[f] = 0;  /* quiet edges are breath, not voice */
    for (f = 1; f + 1 < nf; f++) {                               /* no one-frame islands */
        if (vo[f] && !vo[f - 1] && !vo[f + 1]) vo[f] = 0;
        else if (!vo[f] && vo[f - 1] && vo[f + 1]) { vo[f] = 1; per[f] = per[f - 1]; }
    }
    for (f = 1; f + 1 < nf; f++) if (vo[f - 1] && vo[f] && vo[f + 1]) {   /* octave slips: median of three */
        int p0 = per[f - 1], p1 = per[f], p2 = per[f + 1];
        per[f] = (short)(p0 > p1 ? (p1 > p2 ? p1 : p0 > p2 ? p2 : p0) : (p0 > p2 ? p0 : p1 > p2 ? p2 : p1));
    }
    {   /* the vowel is the loud voiced part; m, n, l and r are voiced too but keep their length */
        float vmax = 1; int nv2 = 0;
        for (f = 0; f < nf; f++) if (vo[f] && rms[f] > vmax) vmax = rms[f];
        for (f = 0; f < nf; f++) if (vo[f] && rms[f] > vmax * 0.5f) nv2++;
        if (nv2 >= 3) for (f = 0; f < nf; f++) if (vo[f] && rms[f] > vmax * 0.5f) vo[f] = 2;
        if (nv2 < 3) for (f = 0; f < nf; f++) if (vo[f]) vo[f] = 2;
    }
    for (f = 0; f < nf; f++) { if (vo[f] == 2) { V += AH; if (fv < 0) fv = f; } else U += AH; }
    for (last = -1, pos = 0; pos < len; ) {                      /* pitch marks: one per pulse, on its peak */
        int P, lo, hi, m;
        f = pos / AH; if (f >= nf) f = nf - 1;
        if (!vo[f]) { last = -1; pos += AH / 2; continue; }
        P = per[f];
        if (last >= 0) { lo = last + P - P / 4; hi = last + P + P / 4; } else { lo = pos; hi = pos + P; }
        if (hi > len - 1) hi = len - 1;
        if (lo > hi) break;
        for (m = lo, i = lo; i <= hi; i++) if (x[i] > x[m]) m = i;
        mk[nmk] = m; mp[nmk] = P; nmk++;
        last = m; pos = m + P - P / 4;
    }
    if (V < 3 * AH || nmk < 3) { sv = su = (float)target / len; fv = -1; }
    else {                                                       /* hold the vowel, keep the consonants */
        su = 1; sv = (float)(target - U) / V;
        if (sv < 0.6f * su) { su = target / (U + 0.6f * V); sv = 0.6f * su; }
    }
    for (opos[0] = 0, f = 0; f < nf; f++) opos[f + 1] = opos[f] + AH * (vo[f] == 2 && fv >= 0 ? sv : su);
    if (fv >= 0) *pre = (int)opos[fv];
    for (t = 0, f = 0, k = 0; t < target; ) {                    /* the sung syllable, grain by grain */
        float ti, step, w, vf = 1, sec, h;
        int c, L, j;
        while (f < nf - 1 && opos[f + 1] <= t) f++;
        ti = f * AH + (t - opos[f]) / ((vo[f] == 2 && fv >= 0) ? sv : su);
        if (ti > len - 1) ti = (float)(len - 1);
        if (vo[f] && fv >= 0) {
            while (k + 1 < nmk && fabsf(mk[k + 1] - ti) <= fabsf(mk[k] - ti)) k++;
            c = mk[k]; L = mp[k];
            while (sg < nseg - 1 && t >= upto[sg]) sg++;
            sec = (t - (sg ? upto[sg - 1] : 0)) / SING_RATE;      /* time into this note */
            h = hz[sg];
            if (sg && sec < 0.025f) h = hz[sg - 1] * powf(hz[sg] / hz[sg - 1], sec / 0.025f);
            if (vib > 0 && sec > 0.2f && (sg ? upto[sg] - upto[sg - 1] : upto[0]) > SING_RATE * 2 / 5) {   /* a little vibrato on held notes */
                float d = vib * (sec < 0.5f ? (sec - 0.2f) / 0.3f : 1);
                vf = powf(2.0f, d * sinf(6.2831853f * 5.5f * sec) / 12);
            }
            step = SING_RATE / (h * vf);
        } else { c = (int)ti; L = AH; step = AH; }
        for (j = -L; j < L; j++) {
            int s = c + j, d = (int)t + j + LAG1;
            if (s < 0 || s >= len || d < 0 || d >= target + 2 * LAG1) continue;
            w = hann[(j < 0 ? -j : j) * 256 / L] * (vo[f] ? 1 : 1.5f);   /* s, f and t a little clearer */
            acc[d] += x[s] * w;
        }
        t += step;
    }
    for (f = 0; f < nf; f++) if (vo[f] == 2 && fv >= 0) {        /* the vowel's loudness, for the level */
        int o0 = (int)opos[f], o1 = (int)opos[f + 1];
        for (i = o0; i < o1 && i < target; i++) { ev += acc[i + LAG1] * acc[i + LAG1]; nv++; }
    }
    for (i = 0; i < target; i++) if (fabsf(acc[i + LAG1]) > pk) pk = fabsf(acc[i + LAG1]);
    gain = nv ? 6500.0f / sqrtf(ev / nv + 1) : 1;
    if (pk * gain > 30000) gain = 30000 / pk;
    out = malloc(target * sizeof(short));
    if (out) for (i = 0; i < target; i++) out[i] = (short)(acc[i + LAG1] * gain);
    free(per); free(vo); free(rms); free(opos); free(mk); free(mp); free(acc);
    return out;
}

static int loaded = 0, ok = 0, buf_sel = 0, buf_seg = 0;
static unsigned short blk_seg, blk_off, fn_seg, fn_off;
static unsigned long old_6e;
static char dir[256];

int talker_available(void) { return ok; }

static int talker_init_(const char *exe_dir);
int talker_init(const char *exe_dir)
{
    int r;
    guard_on();
    if (setjmp(boom)) { guard_off(); ok = 0; return 0; }
    r = talker_init_(exe_dir);
    guard_off();
    return r;
}
static int talker_init_(const char *exe_dir)
{
    char path[300], cwd[256];
    __dpmi_regs r;
    strcpy(dir, exe_dir);
    sprintf(path, "%sSBTALKER.EXE", exe_dir);
    if (access(path, R_OK) != 0) return 0;
    sprintf(cwd, "%sXMASCAP.DRV", exe_dir);
    if (access(cwd, R_OK) != 0) return 0;

    /* capture buffer in DOS memory, address published in vector 6Eh */
    buf_seg = __dpmi_allocate_dos_memory(4096, &buf_sel);       /* 64 KB */
    if (buf_seg < 0) return 0;
    _farpokew(_dos_ds, buf_seg * 16, 0);
    old_6e = _farpeekl(_dos_ds, 0x6E * 4);
    _farpokel(_dos_ds, 0x6E * 4, (unsigned long)buf_seg << 16);

    /* already resident? otherwise load it with our driver */
    memset(&r, 0, sizeof r); r.x.ax = 0xFBFB; __dpmi_int(0x2F, &r);
    if (r.x.ax != 0) {
        getcwd(cwd, sizeof cwd);
        if (exe_dir[0]) {
            char d[256]; strcpy(d, exe_dir);
            if (strlen(d) > 3 && (d[strlen(d) - 1] == '\\' || d[strlen(d) - 1] == '/')) d[strlen(d) - 1] = 0;
            chdir(d);
        }
        spawnl(P_WAIT, path, path, "/dXMASCAP", NULL);
        chdir(cwd);
        loaded = 1;
        memset(&r, 0, sizeof r); r.x.ax = 0xFBFB; __dpmi_int(0x2F, &r);
        if (r.x.ax != 0) return 0;
    }
    blk_seg = r.x.es; blk_off = r.x.bx;
    fn_off = _farpeekw(_dos_ds, blk_seg * 16 + blk_off + 4);
    fn_seg = _farpeekw(_dos_ds, blk_seg * 16 + blk_off + 6);
    ok = fn_seg != 0;
    return ok;
}

static short *talker_say_(const char *text, int out_rate, int *len);
static int say_plain = 0;
short *talker_say_raw(const char *text, int out_rate, int *len)   /* as spoken: not slowed */
{
    short *r;
    say_plain = 1; r = talker_say(text, out_rate, len); say_plain = 0;
    return r;
}
short *talker_say(const char *text, int out_rate, int *len)
{
    short *r;
    *len = 0;
    if (!ok) return NULL;
    guard_on();
    if (setjmp(boom)) { guard_off(); ok = 0; *len = 0; return NULL; }
    r = talker_say_(text, out_rate, len);
    guard_off();
    return r;
}
static short *talker_say_(const char *text, int out_rate, int *len)
{
    unsigned char pas[256];
    __dpmi_regs r;
    int n, i, count, outn;
    unsigned char *raw;
    short *out;
    *len = 0;
    if (!ok) return NULL;
    n = (int)strlen(text);
    if (n > 250) n = 250;
    pas[0] = (unsigned char)n;
    memcpy(pas + 1, text, n);
    dosmemput(pas, n + 1, blk_seg * 16 + blk_off + 0x20);
    _farpokew(_dos_ds, buf_seg * 16, 0);
    memset(&r, 0, sizeof r);
    r.h.al = 7;
    r.x.cs = fn_seg; r.x.ip = fn_off;
    r.x.ds = blk_seg; r.x.es = blk_seg;
    __dpmi_simulate_real_mode_procedure_retf(&r);
    count = _farpeekw(_dos_ds, buf_seg * 16);
    if (count <= 0) return NULL;
    raw = malloc(count);
    dosmemget(buf_seg * 16 + 2, count, raw);
    {
        float *fx = malloc(count * sizeof(float)), *st;
        int sn;
        for (i = 0; i < count; i++) fx[i] = raw[i] - 128.0f;
        if (say_plain) { st = fx; sn = count; }
        else { st = wsola(fx, count, STRETCH, &sn); free(fx); }
        outn = (int)((long long)sn * out_rate / TALK_RATE);
        out = malloc(outn * sizeof(short));
        for (i = 0; i < outn; i++) {
            double p = (double)i * TALK_RATE / out_rate;
            int k = (int)p;
            float f = (float)(p - k);
            float a = st[k < sn ? k : sn - 1], b = st[k + 1 < sn ? k + 1 : sn - 1];
            float v = (a + (b - a) * f) * 200;
            out[i] = (short)(v > 32000 ? 32000 : v < -32000 ? -32000 : v);
        }
        free(st);
    }
    free(raw);
    *len = outn;
    return out;
}

/* voice settings block at +200h: gender, tone, volume, pitch, speed (words); AL=2 applies */
void talker_params(int *v, int set)
{
    int i;
    __dpmi_regs r;
    if (!ok) return;
    if (!set) { for (i = 0; i < 5; i++) v[i] = _farpeekw(_dos_ds, blk_seg * 16 + blk_off + 0x200 + i * 2); return; }
    for (i = 0; i < 5; i++) _farpokew(_dos_ds, blk_seg * 16 + blk_off + 0x200 + i * 2, (unsigned short)v[i]);
    memset(&r, 0, sizeof r);
    r.h.al = 2; r.x.cs = fn_seg; r.x.ip = fn_off; r.x.ds = blk_seg; r.x.es = blk_seg;
    __dpmi_simulate_real_mode_procedure_retf(&r);
}

void talker_shutdown(void)
{
    if (buf_seg > 0) {
        _farpokel(_dos_ds, 0x6E * 4, old_6e);
        __dpmi_free_dos_memory(buf_sel);
        buf_seg = 0;
    }
    if (loaded) {
        char p[300];
        sprintf(p, "%sREMOVE.EXE", dir);
        if (access(p, R_OK) == 0) spawnl(P_WAIT, p, p, NULL);
        loaded = 0;
    }
    ok = 0;
}

/* One short spoken line, outside the tape and the computer: the room uses this to
   answer a click.  The buffer stays ours until the next line replaces it. */
static short *line_pcm = NULL;
void say_line(const char *text)
{
    int len = 0;
    if (!talker_available()) return;
    audio_stop_pcm();
    if (line_pcm) { free(line_pcm); line_pcm = NULL; }
    sb_prefill();
    line_pcm = talker_say(text, 22050, &len);
    if (line_pcm && len > 0) audio_play_pcm(line_pcm, len, 1.0f);
}
