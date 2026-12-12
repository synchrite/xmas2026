/* Plays a MIDI file with the real DOS driver (dos/midiplay.c) into the Nuked-OPL3
 * chip emulator on the build machine, writes 16-bit stereo PCM and prints what
 * happened as one line of JSON.  This is what the previews and the host tests use,
 * so they exercise the same code the DOS program runs.
 *
 *   fmrender in.mid out.raw opl2|opl3 [rate] [seek_ms]
 *
 * Build (opl3.c / opl3.h are Nuked-OPL3, LGPL 2.1, kept in build/third_party, not in git):
 *   zig cc -O2 -DMID_STATS -I tools/xm/dos/mock -I tools/xm/dos -I build/third_party/nuked-opl3 \
 *          tools/xm/fmrender.c tools/xm/dos/midiplay.c build/third_party/nuked-opl3/opl3.c -o build/xm/fmrender.exe
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "opl3.h"
#include "midiplay.h"

extern unsigned long mid_stats[5];
int mid_voices_on(void);

static opl3_chip chip;
static int addr[2];
static unsigned long writes;

void mock_out(int port, int value)
{
    if (port == 0x388 || port == 0x38A) addr[port == 0x38A] = value;
    else if (port == 0x389 || port == 0x38B) {
        OPL3_WriteReg(&chip, (uint16_t)(addr[port == 0x38B] | (port == 0x38B ? 0x100 : 0)), (uint8_t)value);
        writes++;
    }
}

int mock_in(int port) { (void)port; return 0; }

int main(int argc, char **argv)
{
    static unsigned char song[1 << 20];
    static int16_t buf[2 * 64];
    unsigned long len, played_ms = 0, tail_ms = 0, clipped = 0;
    int dev, rate = 44100, peak = 0, stuck;
    long seek = -1;
    double acc = 0, sumsq = 0, n = 0;
    FILE *f, *out;
    if (argc < 4) { fprintf(stderr, "usage: fmrender in.mid out.raw opl2|opl3 [rate] [seek_ms]\n"); return 2; }
    f = fopen(argv[1], "rb"); if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 1; }
    len = fread(song, 1, sizeof song, f); fclose(f);
    dev = !strcmp(argv[3], "opl2") ? MID_OPL2 : MID_OPL3;
    if (argc > 4) rate = atoi(argv[4]);
    if (argc > 5) seek = atol(argv[5]);
    out = fopen(argv[2], "wb"); if (!out) return 1;
    OPL3_Reset(&chip, (uint32_t)rate);
    if (!mid_open(dev, 0)) { fprintf(stderr, "open failed\n"); return 1; }
    if (!mid_play(song, len, 0)) { fprintf(stderr, "play failed: not a format 0 MIDI file\n"); return 1; }
    if (seek >= 0) { mid_seek((unsigned long)seek); played_ms = (unsigned long)seek; }
    /* one millisecond at a time; after the last event let the chip ring out for two seconds */
    while (tail_ms < 2000 && played_ms < 30UL * 60 * 1000) {
        int i, k;
        if (mid_playing()) { mid_update(1000); played_ms++; } else tail_ms++;
        acc += rate / 1000.0;
        k = (int)acc; acc -= k;
        if (k > 64) k = 64;
        OPL3_GenerateStream(&chip, buf, (uint32_t)k);
        for (i = 0; i < 2 * k; i++) {
            int a = abs(buf[i]);
            if (a > peak) peak = a;
            if (a >= 32767) clipped++;
            sumsq += (double)buf[i] * buf[i]; n++;
        }
        fwrite(buf, 4, (size_t)k, out);
    }
    stuck = mid_voices_on();
    fclose(out);
    printf("{\"device\": \"%s\", \"ms\": %lu, \"reached_end\": %d, \"notes\": %lu, \"stolen\": %lu, \"not_played\": %lu, "
           "\"second_skipped\": %lu, \"most_voices\": %lu, \"stuck\": %d, \"writes\": %lu, \"peak\": %d, \"clipped\": %lu, \"rms\": %.1f}\n",
           argv[3], played_ms, !mid_playing(), mid_stats[0], mid_stats[1], mid_stats[2], mid_stats[3], mid_stats[4],
           stuck, writes, peak, clipped, n ? sqrt(sumsq / n) : 0.0);
    return 0;
}
