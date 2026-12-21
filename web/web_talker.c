/* XMAS 2026 for the web: the voice.
 *
 * Under DOS, src/talker.c hands each line to Creative's SBTALKER and captures what it says through
 * our XMASCAP.DRV.  Here the very same SBTALKER.EXE and XMASCAP.DRV run on a small 80186
 * interpreter (sbtalk86.c), so anything at all can be spoken, live, exactly as under DOS: every one
 * of the 667 lines the program's own disks use came out byte for byte the same as SBTALKER's
 * output captured in DOSBox-X.  The rest -- the slower speaking, the resampling, the fitting of sung
 * syllables -- is talker.c's own code, below.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/xmas.h"

#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))
IMPORT("js_talk_ready") int js_talk_ready(void);
int sbt_init(const unsigned char *exe, unsigned len, int (*open_file)(const char *, unsigned char **, unsigned *));
int sbt_say(const char *text, unsigned char *out, int cap);
const char *sbt_error(void);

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
void talker_shutdown(void) { ok = 0; }
void talker_params(int *v, int set) { int i; if (!set) for (i = 0; i < 5; i++) v[i] = 0; }

/* web/tools/talklist.js runs the program with /talklist: every line the voice can be asked for
   goes into TALKLIST.TXT, and the program ends.  talker_init is called once the data and the
   talk tape's script are loaded, which is all the list needs. */
void web_talk_enum_pc(void);
void web_talk_enum_tape(void (*say)(const char *));
static unsigned char *slurp(const char *name, unsigned *n);
static int open_file(const char *name, unsigned char **data, unsigned *len);
static unsigned char raw[65536];
static void say_one(const char *s) { int n; short *p = talker_say(s, 22050, &n); free(p); }
static void talk_list(void)
{
    web_talk_log("TALKLIST.TXT");
    web_talk_enum_tape(say_one);
    say_one("Open some presents first.");          /* rack.c's one spoken line */
    web_talk_enum_pc();
    web_talk_log_end();
    {   /* and how long the live voice takes for all of them, as a measure of speed */
        unsigned n; unsigned char *exe = slurp("SBTALKER.EXE", &n);
        FILE *f = fopen("TALKLIST.TXT", "r");
        char line[300]; int k = 0; long bytes = 0; double t0;
        extern double now_seconds(void);
        if (exe && f && sbt_init(exe, n, open_file)) {
            t0 = now_seconds();
            while (fgets(line, sizeof line, f)) { line[strcspn(line, "\r\n")] = 0; bytes += sbt_say(line, raw, sizeof raw); k++; }
            printf("live voice: %d lines, %ld bytes, %.0f ms\n", k, bytes, (now_seconds() - t0) * 1000);
        } else printf("live voice: %s\n", sbt_error());
        if (f) fclose(f);
    }
    exit(0);
}
/* SBTALKER's files, from the program's own folder (the page puts them there) */
static unsigned char *slurp(const char *name, unsigned *n)
{
    FILE *f = fopen(name, "rb");
    unsigned char *b;
    long len;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(len > 0 ? len : 1);
    if (b && fread(b, 1, len, f) != (size_t)len) { free(b); b = NULL; }
    fclose(f);
    *n = (unsigned)len;
    return b;
}
static int open_file(const char *name, unsigned char **data, unsigned *len)
{
    const char *b = name, *p;
    for (p = name; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    *data = slurp(b, len);
    return *data != NULL;
}
int talker_init(const char *exe_dir)
{
    unsigned n;
    unsigned char *exe;
    (void)exe_dir;
    if (js_talk_ready() == 2) talk_list();
    exe = slurp("SBTALKER.EXE", &n);
    ok = exe && sbt_init(exe, n, open_file);
    if (!ok) printf("SBTALKER did not start: %s\n", exe ? sbt_error() : "SBTALKER.EXE missing");
    free(exe);
    return ok;
}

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
    count = sbt_say(t, raw, sizeof raw);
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
