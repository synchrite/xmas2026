/* Plays a list of timed OPL register writes through the Nuked-OPL3 emulator
 * and writes 16-bit stereo PCM.  Used only for previews on the build machine.
 *
 *   opl_render events.bin out.raw 44100
 *
 * events.bin: uint32 count, uint32 total_samples, then count records of
 *             { uint32 sample_time; uint16 reg; uint8 value; uint8 pad; }
 * Build (opl3.c / opl3.h are Nuked-OPL3, LGPL 2.1, fetched into build/third_party):
 *   zig cc -O2 -I build/third_party/nuked-opl3 tools/xm/opl_render.c \
 *          build/third_party/nuked-opl3/opl3.c -o build/xm/opl_render.exe
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "opl3.h"

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: opl_render events.bin out.raw rate\n"); return 2; }
    FILE *in = fopen(argv[1], "rb");
    FILE *out = fopen(argv[2], "wb");
    if (!in || !out) { fprintf(stderr, "cannot open files\n"); return 1; }
    uint32_t count, total, done = 0;
    if (fread(&count, 4, 1, in) != 1 || fread(&total, 4, 1, in) != 1) return 1;
    static opl3_chip chip;
    OPL3_Reset(&chip, (uint32_t)atoi(argv[3]));
    int16_t buf[2 * 1024];
    for (uint32_t i = 0; i <= count; i++) {
        uint32_t t = total; uint16_t reg = 0; uint8_t val = 0, pad;
        if (i < count) {
            if (fread(&t, 4, 1, in) != 1 || fread(&reg, 2, 1, in) != 1 ||
                fread(&val, 1, 1, in) != 1 || fread(&pad, 1, 1, in) != 1) return 1;
            if (t > total) t = total;
        }
        while (done < t) {
            uint32_t n = t - done; if (n > 1024) n = 1024;
            OPL3_GenerateStream(&chip, buf, n);
            fwrite(buf, 4, n, out);
            done += n;
        }
        if (i < count) OPL3_WriteReg(&chip, reg, val);
    }
    fclose(out); fclose(in);
    return 0;
}
