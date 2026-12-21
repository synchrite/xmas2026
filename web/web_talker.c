/* XMAS 2026 for the web: the voice.
 *
 * Under DOS, src/talker.c hands each line to Creative's SBTALKER and captures what it says.
 * SBTALKER is a 1990 DOS program and cannot run in a browser, so every line the program can ask
 * for was spoken by the real SBTALKER ahead of time (web/tools/talkdump.c, run in DOSBox-X), and
 * the page fetches the recording when the line is asked for.  What comes back is exactly what
 * talker.c gets from the TSR (8-bit samples at SmoothTalker's rate); the rest -- the slower
 * speaking, the resampling, the fitting of sung syllables -- is talker.c's own code, below.
 * A line nobody recorded (text from an imported disk, say) is simply not spoken.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/xmas.h"

#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))
IMPORT("js_talk_ready") int js_talk_ready(void);
IMPORT("js_talk") int js_talk(const char *text, int len, unsigned char *dst, int cap);

#define TALK_RATE 8475
#define STRETCH 1.22

/* WSOLA time stretch, as in src/talker.c */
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
            int nat = prev + Hs;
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

/* the record of every line asked for (web/tools: the list SBTALKER is given) */
static FILE *asked = NULL;
void web_talk_log(const char *path) { asked = fopen(path, "w"); }
void web_talk_log_end(void) { if (asked) fclose(asked); asked = NULL; }

static int ok = 0;
int talker_available(void) { return ok; }

/* web/tools/talklist.js runs the program with /talklist: every line the voice can be asked for
   goes into TALKLIST.TXT, and the program ends.  talker_init is called once the data and the
   talk tape's script are loaded, which is all the list needs. */
void web_talk_enum_pc(void);
void web_talk_enum_tape(void (*say)(const char *));
static void say_one(const char *s) { int n; short *p = talker_say(s, 22050, &n); free(p); }
static void talk_list(void)
{
    web_talk_log("TALKLIST.TXT");
    web_talk_enum_tape(say_one);
    say_one("Open some presents first.");          /* rack.c's one spoken line */
    web_talk_enum_pc();
    web_talk_log_end();
    exit(0);
}
int talker_init(const char *exe_dir)
{
    (void)exe_dir;
    ok = js_talk_ready();
    if (ok == 2) { ok = 0; talk_list(); }
    return ok;
}
void talker_shutdown(void) { ok = 0; }
void talker_params(int *v, int set) { int i; if (!set) for (i = 0; i < 5; i++) v[i] = 0; }


static unsigned char raw[65536];
short *talker_say(const char *text, int out_rate, int *len)
{
    int n, i, count, outn;
    short *out;
    char t[251];
    *len = 0;
    n = (int)strlen(text);
    if (n > 250) n = 250;                   /* the TSR takes a Pascal string */
    memcpy(t, text, n); t[n] = 0;
    if (asked) { fprintf(asked, "%s\n", t); fflush(asked); }
    if (!ok) return NULL;
    count = js_talk(t, n, raw, sizeof raw);
    if (count <= 0) return NULL;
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
    *len = outn;
    return out;
}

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
