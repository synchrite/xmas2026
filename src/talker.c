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
        st = wsola(fx, count, STRETCH, &sn);
        free(fx);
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
