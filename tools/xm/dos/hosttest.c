/* Runs midiplay.c on the build machine with fake I/O ports and logs what it
 * writes, so the byte stream can be checked without a sound card.
 *   hosttest file.mid opl2|opl3|mpu|mt32 out.log
 * Log records: uint32 microseconds, uint16 port (OPL: register incl. 0x100 bit), uint8 value, uint8 kind
 *   kind 0 = MPU data byte, 1 = MPU command, 2 = OPL register write
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "midiplay.h"

static FILE *out;
static uint32_t now_us;
static int opl_addr[2];
static int uart = 0, pending_ack = 0;

static void rec(int port, int val, int kind)
{
    uint16_t p = (uint16_t)port; uint8_t v = (uint8_t)val, k = (uint8_t)kind;
    fwrite(&now_us, 4, 1, out); fwrite(&p, 2, 1, out); fwrite(&v, 1, 1, out); fwrite(&k, 1, 1, out);
}

void mock_out(int port, int value)
{
    if (port == 0x388 || port == 0x38A) opl_addr[port == 0x38A] = value;
    else if (port == 0x389 || port == 0x38B) rec(opl_addr[port == 0x38B] | (port == 0x38B ? 0x100 : 0), value, 2);
    else if (port == 0x330) rec(port, value, 0);
    else if (port == 0x331) {
        rec(port, value, 1);
        /* like the real interface: a reset sent in UART mode is not acknowledged */
        if (value == 0xFF) { pending_ack = !uart; uart = 0; }
        else if (value == 0x3F) { pending_ack = 1; uart = 1; }
    }
}

int mock_in(int port)
{
    if (port == 0x331) return pending_ack ? 0x00 : 0x80;     /* bit 7 clear = a byte is waiting */
    if (port == 0x330) { pending_ack = 0; return 0xFE; }
    return 0;
}

int main(int argc, char **argv)
{
    static unsigned char song[400000];
    unsigned long len;
    int dev = MID_MPU;
    FILE *f;
    if (argc < 4) return 2;
    f = fopen(argv[1], "rb"); if (!f) return 1;
    len = fread(song, 1, sizeof song, f); fclose(f);
    if (!strcmp(argv[2], "opl2")) dev = MID_OPL2;
    else if (!strcmp(argv[2], "opl3")) dev = MID_OPL3;
    else if (!strcmp(argv[2], "mt32")) dev = MID_MT32;
    else if (!strcmp(argv[2], "gm") || !strcmp(argv[2], "mpu")) dev = MID_GM;
    out = fopen(argv[3], "wb");
    uart = 1;                                                /* worst case: left in UART mode by another program */
    if (!mid_open(dev, 0x330)) { fprintf(stderr, "open failed\n"); return 1; }
    if (!mid_play(song, len, 0)) { fprintf(stderr, "play failed\n"); return 1; }
    if (!strcmp(argv[2], "jump")) {
        /* a caller whose clock misbehaves: ten wild readings early in the tune */
        int k;
        for (k = 0; k < 2000; k++) { now_us += 1000; mid_update(1000); }
        for (k = 0; k < 10; k++) { now_us += 100000; mid_update(0xFFFFFFFFUL); }
    }
    while (mid_playing()) { now_us += 1000; mid_update(1000); }
    mid_close();
    fclose(out);
    return 0;
}
