/* How many seconds each module runs, by the program's own player.  Any C compiler on the PC:
 *     zig cc -O2 -o modlen tools/xm/modlen.c
 *     modlen gift/A.MOD gift/B.MOD ... > gift/lengths.txt
 * tools/package.py puts the figures in the tune tables. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/modplay.c"
int main(int c, char **v)
{
    int i;
    puts("# seconds each module runs: tools/xm/modlen.c");
    for (i = 1; i < c; i++) {
        FILE *f = fopen(v[i], "rb");
        static unsigned char b[4000000];
        const char *n = v[i], *s;
        long len;
        if (!f) continue;
        len = (long)fread(b, 1, sizeof b, f); fclose(f);
        for (s = n; *s; s++) if (*s == '/' || *s == '\\') n = s + 1;
        printf("%s %.3f\n", n, mod_length(b, len));
    }
    return 0;
}
