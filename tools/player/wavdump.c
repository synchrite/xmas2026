/* Host build of the tape music engine (src/music.c): renders a song or a whole tape side
 * to a 16-bit stereo WAV, exactly as the DOS program synthesises it.  Nothing here ships.
 *   zig cc -O2 -I src tools/player/wavdump.c src/music.c src/modplay.c -o build/wavdump
 *   build/wavdump assets/build/SONGS.BIN out.wav --tape 1 --tune 12 [--rate 22050] [--secs 120]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xmas.h"

double music_entry_start(int i);
void music_load_one(int tp, int tune);
int music_tune_count(void);
const char *music_tune_name(int i);

static Asset songs;
const Asset *dat_find(const char *name) { return !strcmp(name, "songs") && songs.pix ? &songs : NULL; }
int talker_available(void) { return 0; }
short *talker_say(const char *t, int rate, int *len) { (void)t; (void)rate; *len = 0; return NULL; }
int speech_say(const char *ph, short **pcm, int rate) { (void)ph; *pcm = calloc(rate, 2); return rate; }
void sb_prefill(void) {}

static void w32(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc((v >> 24) & 255, f); }
static void w16(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }

int main(int argc, char **argv)
{
    const char *binp = argc > 1 ? argv[1] : NULL, *outp = (argc > 2 && strncmp(argv[2], "--", 2)) ? argv[2] : NULL;
    int tape = 0, tune = -1, side = -1, rate = 22050, i, n = 0;
    double maxsecs = 0, len;
    FILE *f;
    unsigned char *blob;
    long blen;
    static float L[1024], R[1024];

    for (i = outp ? 3 : 2; i < argc; i++) {
        if (!strcmp(argv[i], "--tape") && i + 1 < argc) tape = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--tune") && i + 1 < argc) tune = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--side") && i + 1 < argc) side = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rate") && i + 1 < argc) rate = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--secs") && i + 1 < argc) maxsecs = atof(argv[++i]);
        else if (!strcmp(argv[i], "--list")) tune = -2;
        else { fprintf(stderr, "unknown option %s\n", argv[i]); return 2; }
    }
    if (!binp) { fprintf(stderr, "usage: wavdump SONGS.BIN out.wav [--tape N] [--tune N | --side N | --list]\n"); return 2; }
    f = fopen(binp, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", binp); return 1; }
    fseek(f, 0, SEEK_END); blen = ftell(f); fseek(f, 0, SEEK_SET);
    blob = malloc(blen + 1);
    if (fread(blob, 1, blen, f) != (size_t)blen) { fprintf(stderr, "short read\n"); return 1; }
    fclose(f);
    songs.pix = blob; songs.w = (int)blen; songs.h = 1;

    if (tune == -2) {
        int nt = music_tune_count();
        for (i = 0; i < nt; i++) printf("%d\t%s\n", i, music_tune_name(i));
        return 0;
    }
    if (tune >= 0) music_load_one(tape, tune);
    else music_load_side(tape, side < 0 ? 0 : side);
    music_play(1);
    len = music_length();
    if (maxsecs > 0 && len > maxsecs) len = maxsecs;

    if (!outp) { printf("%.2f\n", music_length()); return 0; }
    f = fopen(outp, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", outp); return 1; }
    fwrite("RIFF", 1, 4, f); w32(f, 0); fwrite("WAVEfmt ", 1, 8, f);
    w32(f, 16); w16(f, 1); w16(f, 2); w32(f, rate); w32(f, rate * 4); w16(f, 4); w16(f, 16);
    fwrite("data", 1, 4, f); w32(f, 0);
    while (n < (int)(len * rate)) {
        int k, frames = 1024;
        memset(L, 0, sizeof L); memset(R, 0, sizeof R);
        music_render(L, R, frames, rate);
        for (k = 0; k < frames; k++) {
            int a = (int)(L[k] * 32767.0f), b = (int)(R[k] * 32767.0f);
            if (a > 32767) a = 32767; if (a < -32768) a = -32768;
            if (b > 32767) b = 32767; if (b < -32768) b = -32768;
            w16(f, a & 0xFFFF); w16(f, b & 0xFFFF);
        }
        n += frames;
    }
    fseek(f, 4, SEEK_SET); w32(f, 36 + n * 4);
    fseek(f, 40, SEEK_SET); w32(f, n * 4);
    fclose(f);
    fprintf(stderr, "%s: %.1f s\n", outp, (double)n / rate);
    return 0;
}
