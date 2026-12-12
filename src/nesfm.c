/* The game console's sound, played as notes on the music device chosen in the settings.
 *
 * Sixty times a second the emulator's four voices (two pulse, triangle, noise) are read and turned
 * into MIDI messages for the same driver that plays the tape tunes (midiplay.c):
 *   AdLib / Sound Blaster FM (OPL2, OPL3)  our own FM voices: a square and a thinner pulse for the
 *                                          two pulse voices (picked by the console's duty setting),
 *                                          a plain sine for the triangle, FM drums for the noise
 *   General MIDI (SC-55)                   square lead, ocarina for the triangle, the drum kit;
 *                                          pitch slides and vibrato follow by pitch bend
 *   MT-32                                  its square-wave preset; no pitch bend (its bend range
 *                                          is not ours to assume), so slides step by semitones
 * With no such device (music = synth) the emulator's own waveforms go through the mixer instead. */
#include <math.h>
#include <stdlib.h>
#include "xmas.h"
#include "../tools/xm/dos/midiplay.h"

typedef struct { int on, vol, duty, trig; float hz; } NesVoice;
void nes_voices(NesVoice *v);
void mid_live(int st, int a, int b);

static int started, cur[3], curprog[3], curexpr[3], curbend[3], lastvol[3], drum = -1, drum_age;

int nesfm_active(void) { return fm_ready(); }

static void bend(int ch, int b)
{
    if (b > 8191) b = 8191;
    if (b < -8191) b = -8191;
    if (abs(b - curbend[ch]) < 48 && b != 0) return;
    if (b == curbend[ch]) return;
    curbend[ch] = b; b += 8192;
    mid_live(0xE0 | ch, b & 127, b >> 7);
}

void nesfm_stop(void)
{
    int i;
    if (!started || !fm_ready()) { started = 0; return; }
    for (i = 0; i < 3; i++) { if (cur[i] >= 0) mid_live(0x80 | i, cur[i], 0); mid_live(0xB0 | i, 123, 0); mid_live(0xE0 | i, 0, 64); }
    if (drum >= 0) mid_live(0x89, drum, 0);
    drum = -1; started = 0;
}

void nesfm_frame(void)
{
    NesVoice v[4];
    int d = mid_device(), i;
    if (!fm_ready()) return;
    nes_voices(v);
    if (!started) {
        static const unsigned char pan[3] = {52, 76, 64};
        started = 1;
        for (i = 0; i < 3; i++) {
            cur[i] = curprog[i] = -1; curexpr[i] = -1; curbend[i] = 0; lastvol[i] = 0;
            mid_live(0xB0 | i, 7, i == 2 ? 118 : 104); mid_live(0xB0 | i, 10, pan[i]); mid_live(0xB0 | i, 11, 127);
            if (d == MID_MPU) { mid_live(0xB0 | i, 101, 0); mid_live(0xB0 | i, 100, 0); mid_live(0xB0 | i, 6, 2); }   /* bend range: 2 semitones */
            mid_live(0xE0 | i, 0, 64);
        }
        mid_live(0xB9, 7, 100);
    }
    for (i = 0; i < 3; i++) {
        float n;
        int note, prog, expr, want = v[i].on && v[i].vol > 0 && v[i].hz > 28 && v[i].hz < 9000;
        if (!want) { if (cur[i] >= 0) { mid_live(0x80 | i, cur[i], 0); cur[i] = -1; } lastvol[i] = 0; continue; }
        n = 69 + 12 * logf(v[i].hz / 440.0f) / 0.693147f;
        note = (int)floorf(n + 0.5f);
        if (note < 0 || note > 127) continue;
        prog = i == 2 ? 79 : (d == MID_OPL2 || d == MID_OPL3) && v[i].duty != 2 ? 81 : 80;
        expr = i == 2 ? 127 : 36 + v[i].vol * 91 / 15;
        if (cur[i] < 0 || fabsf(n - cur[i]) > (d == MID_MT32 ? 0.5f : 1.7f) || prog != curprog[i] ||
            (v[i].trig && (note != cur[i] || v[i].vol > lastvol[i]))) {
            if (cur[i] >= 0) mid_live(0x80 | i, cur[i], 0);
            if (prog != curprog[i]) { mid_live(0xC0 | i, prog, 0); curprog[i] = prog; }
            if (d != MID_MT32) bend(i, (int)((n - note) * 4096));
            if (expr != curexpr[i]) { mid_live(0xB0 | i, 11, expr); curexpr[i] = expr; }
            mid_live(0x90 | i, note, 100);
            cur[i] = note;
        } else {
            if (d != MID_MT32) bend(i, (int)((n - cur[i]) * 4096));
            if (abs(expr - curexpr[i]) >= 4) { mid_live(0xB0 | i, 11, expr); curexpr[i] = expr; }
        }
        lastvol[i] = v[i].vol;
    }
    if (drum >= 0 && ++drum_age > 8) { mid_live(0x89, drum, 0); drum = -1; }
    if (v[3].trig && v[3].on && v[3].vol > 0) {            /* noise: high = hat, middle = snare, low = kick */
        int k = v[3].hz <= 4 ? 42 : v[3].hz <= 9 ? 38 : 36;
        if (drum >= 0) mid_live(0x89, drum, 0);
        mid_live(0x99, k, 44 + v[3].vol * 5);
        drum = k; drum_age = 0;
    }
}
