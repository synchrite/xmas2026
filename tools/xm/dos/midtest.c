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

/* Microseconds that never run backwards.  DJGPP's uclock() combines the BIOS tick count with
   the timer chip's counter and, when a tick lands between the two reads, can return a value a
   whole tick (55 ms) too low, then jump forward again.  Take two readings that agree and keep
   the highest value seen. */
static unsigned long long now_us(void)
{
    static uclock_t high;
    uclock_t a, b;
    int tries = 4;
    do {
        a = uclock();
        b = uclock();
    } while ((b < a || b - a > UCLOCKS_PER_SEC / 1000) && --tries);
    if (b > high) high = b;
    return (unsigned long long)high * 1000000ULL / UCLOCKS_PER_SEC;
}

int main(int argc, char **argv)
{
    FILE *f;
    unsigned long len;
    int device = MID_NONE, found, port = 0x330;
    unsigned long long start, sent = 0;
    static const char *names[] = {"none", "OPL2 FM (AdLib)", "OPL3 FM", "General MIDI on the MPU-401 port", "MT-32 on the MPU-401 port"};

    setbuf(stdout, 0);                      /* so messages survive a redirect if the run is cut short */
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
    start = now_us();
    while (mid_playing() && !kbhit()) {
        unsigned long long us = now_us() - start;
        if (us - sent >= 1000) {                                /* about every millisecond */
            mid_update((unsigned long)(us - sent));
            sent = us;
        }
    }
    printf("played for %lu.%lu s%s\n", (unsigned long)(sent / 1000000), (unsigned long)(sent / 100000 % 10),
           mid_playing() ? " (stopped by a key)" : " (reached the end)");
    /* let the last notes ring */
    start = now_us();
    while (now_us() - start < 1500000 && !kbhit()) ;
    mid_close();
    printf("done\n");
    return 0;
}
