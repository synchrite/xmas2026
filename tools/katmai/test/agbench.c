/* How fast agnes itself plays the game under DOS, for comparison: AGBENCH ROM INPUT FRAMES
   (no picture shown, no sound taken out: only the emulator).  The result goes to KATBENCH.TXT. */
#include "agnes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct { int button, from, to; } holds[4096];
static int nholds;

int main(int argc, char **argv)
{
    static const char *names[] = { "left", "right", "up", "down", "a", "b", "start", "select" };
    static char buf[65536];
    static float snd[4096];
    FILE *f;
    long size, frames, n;
    unsigned char *rom;
    agnes_t *ag = agnes_make();
    uclock_t t0;
    char *tok;
    if (argc < 4) return 2;
    f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); size = ftell(f); fseek(f, 0, SEEK_SET);
    rom = malloc(size);
    fread(rom, 1, size, f);
    fclose(f);
    f = fopen(argv[2], "rb");
    if (f) { n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f); }
    for (tok = strtok(buf, ", \r\n"); tok && nholds < 4096; tok = strtok(0, ", \r\n")) {
        char *at = strchr(tok, '@'), *dash;
        int i;
        if (!at) continue;
        *at = 0;
        for (i = 0; i < 8; i++) if (!strcmp(tok, names[i])) break;
        if (i == 8) continue;
        dash = strchr(at + 1, '-');
        holds[nholds].button = i; holds[nholds].from = atoi(at + 1); holds[nholds].to = dash ? atoi(dash + 1) : holds[nholds].from + 1;
        nholds++;
    }
    frames = atol(argv[3]);
    agnes_set_sample_rate(ag, 22050);
    if (!agnes_load_ines_data(ag, rom, size)) return 2;
    t0 = uclock();
    for (n = 0; n < frames; n++) {
        agnes_input_t in;
        int i;
        memset(&in, 0, sizeof in);
        for (i = 0; i < nholds; i++)
            if (n >= holds[i].from && n < holds[i].to) {
                bool *b[8] = { &in.left, &in.right, &in.up, &in.down, &in.a, &in.b, &in.start, &in.select };
                *b[holds[i].button] = true;
            }
        agnes_set_input(ag, &in, 0);
        if (!agnes_next_frame(ag)) break;
        while (agnes_read_audio(ag, snd, 4096) > 0) { }
    }
    t0 = uclock() - t0;
    f = fopen("KATBENCH.TXT", "a");
    if (f) {
        double s = (double)t0 / UCLOCKS_PER_SEC;
        fprintf(f, "agnes frames %ld seconds %.2f frames/s %.2f\n", n, s, s > 0 ? n / s : 0);
        fclose(f);
    }
    return 0;
}
