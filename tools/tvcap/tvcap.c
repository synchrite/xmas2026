/* Contact-sheet grabber for the TV's movie channels (tvmov.c), built for DOS with DJGPP and run
 * under DOSBox-X: it writes one PPM per channel, a grid of shots down and time across, so the
 * channels can be looked at without playing the whole program.  Not part of XMAS.EXE. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

#define TVW 120
#define TVH 109
#define NSAMP 4
#define PAL_TV0 96

void tvmov_palette(int m, unsigned char *pal, float *level, float *col);
void tvmov_render(int m, double t, unsigned char *buf, int w, int h);
extern const unsigned char tvmov_nshot[];
extern const int tvmov_count;

static unsigned char guard1[4096], tvbuf[TVW * TVH], guard2[4096];
#define tv tvbuf
static unsigned char sheet[(TVH + 2) * 10][(TVW + 2) * NSAMP][3];

static void bang(int sig)
{
    FILE *g = fopen("CRASH.TXT", "w");
    if (g) { fprintf(g, "signal %d\n", sig); fclose(g); }
    exit(2);
}
int main(int argc, char **argv)
{
    signal(SIGSEGV, bang); signal(SIGFPE, bang); signal(SIGILL, bang); signal(SIGABRT, bang);
    static const float samp[NSAMP] = {0.7f, 2.6f, 4.6f, 7.0f};
    int m, s, k, x, y, ns, rows;
    unsigned char pal[48];
    float level, col[3];
    char name[32];
    FILE *f;
    for (m = argc > 1 ? atoi(argv[1]) : 0; m < (argc > 2 ? atoi(argv[2]) : tvmov_count); m++) {
        ns = tvmov_nshot[m];
        if (!ns) continue;
        { FILE *g = fopen("PROG.TXT", "w"); if (g) { fprintf(g, "at %d shot ?\n", m); fclose(g); } }
        rows = ns > 10 ? 10 : ns;
        tvmov_palette(m, pal, &level, col);
        memset(sheet, 40, sizeof(sheet));
        for (s = 0; s < rows; s++)
            for (k = 0; k < NSAMP; k++) {
                memset(tv, PAL_TV0, sizeof(tvbuf));
                memset(guard1, 0xA5, sizeof(guard1)); memset(guard2, 0xA5, sizeof(guard2));
                tvmov_render(m, s * 8.0 + samp[k], tv, TVW, TVH);
                { int q; for (q = 0; q < 4096; q++) if (guard1[q] != 0xA5 || guard2[q] != 0xA5) {
                    FILE *g = fopen("OOB.TXT", "a"); if (g) { fprintf(g, "out of bounds at %d shot %d samp %d (%s %d)\n", m, s, k, guard1[q] != 0xA5 ? "before" : "after", q); fclose(g); } break; } }
                for (y = 0; y < TVH; y++)
                    for (x = 0; x < TVW; x++) {
                        int c = (tv[y * TVW + x] - PAL_TV0) & 15, r = s * (TVH + 2) + y, cc = k * (TVW + 2) + x;
                        sheet[r][cc][0] = pal[c * 3]; sheet[r][cc][1] = pal[c * 3 + 1]; sheet[r][cc][2] = pal[c * 3 + 2];
                    }
            }
        sprintf(name, "M%02d.PPM", m);
        f = fopen(name, "wb");
        if (!f) { printf("cannot write %s\n", name); return 1; }
        fprintf(f, "P6\n%d %d\n255\n", (TVW + 2) * NSAMP, rows * (TVH + 2));
        fwrite(sheet, 1, (size_t)rows * (TVH + 2) * (TVW + 2) * NSAMP * 3, f);
        fclose(f);
        printf("%s %d shots\n", name, ns);
    }
    printf("done %d channels\n", tvmov_count);
    return 0;
}
