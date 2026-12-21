/* Checks web/sbtalk86.c against the real SBTALKER: runs SBTALKER.EXE (from the release, unpacked into
   build/jsdos) on the interpreter for each line of a TALK.IDX/TALK.BIN pair that web/tools/talkdump.c
   captured under DOSBox-X, and compares the bytes.  Native build:
     zig cc -O2 -o build/sbt/check.exe web/tools/sbt_check.c web/sbtalk86.c && ALL=1 build/sbt/check.exe 1000
   (21 Dec 2026: 667 of 667 lines identical.)  TRACE=1 prints every DOS call. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int sbt_init(const unsigned char *exe, unsigned len, int (*open_file)(const char *, unsigned char **, unsigned *));
int sbt_say(const char *text, unsigned char *out, int cap);
const char *sbt_error(void);
unsigned long long sbt_instructions(void);
static unsigned char *slurp(const char *p, unsigned *n) { FILE *f = fopen(p, "rb"); unsigned char *b; if (!f) return 0; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static int op(const char *name, unsigned char **d, unsigned *n) {
    const char *b = strrchr(name, '\\'); char p[300]; b = b ? b + 1 : name; if (strchr(b, ':')) b = strchr(b, ':') + 1;
    printf("  open %s\n", name); sprintf(p, "build/jsdos/%s", b); *d = slurp(p, n); return *d != 0; }
extern int trace_unknown;
int main(int argc, char **argv) {
    trace_unknown = getenv("TRACE") != 0;
    unsigned n; unsigned char *exe = slurp("build/jsdos/SBTALKER.EXE", &n), out[65536];
    FILE *idx = fopen("web/tools/out/TALK.IDX", "rb"); unsigned tn; unsigned char *talk = slurp("web/tools/out/TALK.BIN", &tn);
    char line[400]; int k = 0, same = 0, tried = 0; clock_t t0;
    if (!sbt_init(exe, n, op)) { printf("init failed: %s (%llu instr)\n", sbt_error(), sbt_instructions()); return 1; }
    printf("resident after %llu instructions\n", sbt_instructions());
    t0 = clock();
    while (fgets(line, sizeof line, idx) && k < (argc > 1 ? atoi(argv[1]) : 40)) {
        long off; int len, c; char *t; unsigned long long i0 = sbt_instructions();
        off = strtol(line, &t, 10); len = strtol(t, &t, 10); t++; t[strcspn(t, "\r\n")] = 0;
        if (k++ % (getenv("ALL") ? 1 : 15)) continue;
        c = sbt_say(t, out, sizeof out); tried++;
        if (c == len && !memcmp(out, talk + off, len)) same++;
        else printf("  DIFF %s: got %d want %d (%s)\n", t, c, len, c < 0 ? sbt_error() : "");
        printf("  %-40.40s %6d bytes %8.1f M instr\n", t, c, (sbt_instructions() - i0) / 1e6);
    }
    printf("%d of %d identical, %.2f s\n", same, tried, (double)(clock() - t0) / CLOCKS_PER_SEC);
    return 0;
}
