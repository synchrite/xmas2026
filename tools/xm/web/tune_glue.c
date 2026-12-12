/* Browser build of the DOS MIDI driver (dos/midiplay.c) for the tune test page (docs/tunes.html).
 * Built to WebAssembly by tools/xm/build_tunes_page.py; nothing here ships in the DOS program.
 *
 * The driver thinks it is talking to a sound card: writes to the FM chip's ports go into the
 * Nuked-OPL3 emulator (LGPL 2.1, compiled in), bytes for the MPU-401 port are collected for the
 * page, which hands them to a SoundFont synth (SC-55) or to the MT-32 emulator.
 */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "opl3.h"
#include "midiplay.h"

#define EXPORT(n) __attribute__((export_name(#n)))

static opl3_chip chip;
static int addr[2], pending_ack, rate = 44100;
static unsigned char mpu[1 << 16];
static int mpu_n;
static float out[2 * 8192];

void mock_out(int port, int value)
{
    if (port == 0x388 || port == 0x38A) addr[port == 0x38A] = value;
    else if (port == 0x389 || port == 0x38B)
        OPL3_WriteReg(&chip, (uint16_t)(addr[port == 0x38B] | (port == 0x38B ? 0x100 : 0)), (uint8_t)value);
    else if (port == 0x330) { if (mpu_n < (int)sizeof mpu) mpu[mpu_n++] = (unsigned char)value; }
    else if (port == 0x331) pending_ack = 1;
}

int mock_in(int port)
{
    if (port == 0x331) return pending_ack ? 0x00 : 0x80;
    if (port == 0x330) { pending_ack = 0; return 0xFE; }
    return 0;
}

EXPORT(w_alloc) void *w_alloc(int n) { return malloc((size_t)n); }
/* device: 1 AdLib (OPL2), 2 Sound Blaster 16 (OPL3), 3 General MIDI / SC-55, 4 MT-32 */
EXPORT(w_open) int w_open(int device, int sample_rate)
{
    rate = sample_rate;
    mid_close();
    mpu_n = 0;
    OPL3_Reset(&chip, (uint32_t)rate);
    return mid_open(device, 0x330);
}
EXPORT(w_close) void w_close(void) { mid_close(); }
EXPORT(w_play) int w_play(const unsigned char *smf, int len) { return mid_play(smf, (unsigned long)len, 0); }
EXPORT(w_seek) void w_seek(int ms) { mid_seek((unsigned long)ms); }
EXPORT(w_stop) void w_stop(void) { mid_stop(); }
EXPORT(w_playing) int w_playing(void) { return mid_playing(); }
EXPORT(w_pulse) int w_pulse(void) { return (int)mid_pulse(); }
EXPORT(w_master) void w_master(int vol, int pan) { mid_master(vol, pan); }
/* bytes the driver sent to the MIDI port since the last call */
EXPORT(w_mpu) unsigned char *w_mpu(void) { return mpu; }
EXPORT(w_mpu_take) int w_mpu_take(void) { int n = mpu_n; mpu_n = 0; return n; }
/* move the tune on by this many microseconds (MIDI devices; FM uses w_render) */
EXPORT(w_advance) void w_advance(int usec) { mid_update((unsigned long)usec); }
/* FM: play and render `frames` stereo frames (at most 8192), a millisecond of music at a time */
EXPORT(w_render) float *w_render(int frames, int advance)
{
    static int16_t buf[2 * 64];
    static double acc;
    int done = 0, i;
    if (frames > 8192) frames = 8192;
    while (done < frames) {
        int k = frames - done;
        if (k > 48) k = 48;
        if (advance) {
            acc += k * 1e6 / rate;
            mid_update((unsigned long)acc);
            acc -= (unsigned long)acc;
        }
        OPL3_GenerateStream(&chip, buf, (uint32_t)k);
        for (i = 0; i < 2 * k; i++) out[2 * done + i] = buf[i] / 32768.0f;
        done += k;
    }
    return out;
}
