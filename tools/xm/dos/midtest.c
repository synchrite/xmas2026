/* MIDTEST.EXE: play a format 0 MIDI file with midiplay.c.
 *   MIDTEST file.mid [opl2|opl3|gm|mt32] [mpu port in hex]
 * With no device named it uses the best FM chip found.  Any key stops it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include "midiplay.h"

static unsigned char song[200000];

int main(int argc, char **argv)
{
    FILE *f;
    unsigned long len;
    int device = MID_NONE, found, port = 0x330;
    uclock_t last, start;
    unsigned long long sent = 0;
    static const char *names[] = {"none", "OPL2 FM (AdLib)", "OPL3 FM", "General MIDI on the MPU-401 port", "MT-32 on the MPU-401 port"};

    if (argc < 2) { printf("usage: MIDTEST file.mid [opl2|opl3|gm|mt32] [port]\n"); return 2; }
    f = fopen(argv[1], "rb");
    if (!f) { printf("cannot open %s\n", argv[1]); return 1; }
    len = fread(song, 1, sizeof song, f);
    fclose(f);
    found = mid_detect_opl();
    printf("FM chip found: %s\n", names[found]);
    if (argc > 3) port = (int)strtol(argv[3], 0, 16);
    if (argc > 2) {
        if (!strcmp(argv[2], "opl2")) device = MID_OPL2;
        else if (!strcmp(argv[2], "opl3")) device = MID_OPL3;
        else if (!strcmp(argv[2], "mpu") || !strcmp(argv[2], "gm")) device = MID_GM;
        else if (!strcmp(argv[2], "mt32")) device = MID_MT32;
    } else device = found;
    if (!mid_open(device, port)) { printf("cannot open device: %s\n", names[device]); return 1; }
    if (!mid_play(song, len, 0)) { printf("not a format 0 MIDI file\n"); mid_close(); return 1; }
    printf("playing %s (%lu bytes) on %s\n", argv[1], len, names[device]);
    start = uclock();
    while (mid_playing() && !kbhit()) {
        /* report elapsed time without losing the fraction of a microsecond each call */
        unsigned long long us = (unsigned long long)(uclock() - start) * 1000000ULL / UCLOCKS_PER_SEC;
        if (us - sent >= 1000) {                                /* about every millisecond */
            mid_update((unsigned long)(us - sent));
            sent = us;
        }
    }
    /* let the last notes ring */
    last = uclock();
    while (uclock() - last < UCLOCKS_PER_SEC * 3 / 2 && !kbhit()) ;
    mid_close();
    printf("done\n");
    return 0;
}
