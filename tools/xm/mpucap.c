/* Runs the real driver (dos/midiplay.c) against a fake MPU-401 and logs every byte it sends,
 * for the SC-55 and MT-32 checks in fm_check.py.
 *
 *   mpucap in.mid gm|mt32 out.log [stop_ms seek_ms]
 *
 * With stop_ms: plays to there, stops (as PAUSE does), jumps to seek_ms (as winding does) and
 * plays on to the end; then closes the device.
 * Log records: uint32 microseconds, uint8 kind (0 data byte, 1 stopped, 2 jumped, 3 closing), uint8 value.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "midiplay.h"

static FILE *out;
static uint32_t now_us;
static int pending_ack;

static void rec(int kind, int val)
{
    uint8_t k = (uint8_t)kind, v = (uint8_t)val;
    fwrite(&now_us, 4, 1, out); fwrite(&k, 1, 1, out); fwrite(&v, 1, 1, out);
}

void mock_out(int port, int value)
{
    if (port == 0x330) rec(0, value);
    else if (port == 0x331) pending_ack = 1;
}

int mock_in(int port)
{
    if (port == 0x331) return pending_ack ? 0x00 : 0x80;
    if (port == 0x330) { pending_ack = 0; return 0xFE; }
    return 0;
}

int main(int argc, char **argv)
{
    static unsigned char song[1 << 20];
    unsigned long len;
    long stop = -1, seek = 0;
    FILE *f;
    if (argc < 4) return 2;
    f = fopen(argv[1], "rb"); if (!f) return 1;
    len = fread(song, 1, sizeof song, f); fclose(f);
    out = fopen(argv[3], "wb"); if (!out) return 1;
    if (argc > 5) { stop = atol(argv[4]); seek = atol(argv[5]); }
    if (!mid_open(!strcmp(argv[2], "mt32") ? MID_MT32 : MID_GM, 0x330)) return 1;
    if (!mid_play(song, len, 0)) return 1;
    while (mid_playing()) {
        now_us += 1000; mid_update(1000);
        if (stop >= 0 && now_us >= (uint32_t)stop * 1000) {
            mid_stop(); rec(1, 0);
            now_us += 500000;
            mid_seek((unsigned long)seek); rec(2, 0);
            stop = -1;
        }
    }
    rec(3, 0);
    mid_close();
    fclose(out);
    return 0;
}
