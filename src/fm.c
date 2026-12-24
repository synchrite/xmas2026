/* Tape tunes: MIDI files from XMAS.DAT played on the sound card's OPL2/OPL3 FM chip.  Each tune
 * file still carries set-up blocks for a General MIDI synth and an MT-32 as well (see
 * midiplay.c).  Settings choose the device: the FM chip, or an SC-55 / General MIDI synth, an MT-32
 * or a Yamaha XG synth on the MPU-401 port (fm_init falls back to the FM chip if none answers).
 *
 * The tape engine (music.c) keeps the clock: each FM tune is a silent entry on a
 * tape, and each frame music.c tells us which tune it is (fm_select), whether it
 * is playing and where it is.  We follow with the MIDI driver, so PLAY, PAUSE, F.FWD, REW, the counter
 * and the end of the side all work as for any other song.  FM sound does not pass
 * through the mixer, so volume and balance go to the card's FM mixer channel and
 * the VU meters follow the notes; BASS and TREBLE do not affect it.
 */
#include <string.h>
#include "xmas.h"
#include "fm.h"
#include "../tools/xm/dos/midiplay.h"

static int ready = 0, on = 0, loaded = 0;
static char cur_asset[17];
static double fm_pos = 0, fm_off = 0, last_t = 0, last_ratio = 1;
static float level = 0;
static int master_v = -1, master_p = -1;
static double master_t = 0;

int fm_ready(void) { return ready; }

void fm_init(void)
{
    int d;
    ready = on = loaded = 0;
    cur_asset[0] = 0;
    if (!cfg.sound || cfg.music == MUSIC_SYNTH) return;
    /* a synth on the MPU-401 port when the settings name one and it answers; else the FM chip */
    d = cfg.music == MUSIC_MT32 ? MID_MT32 : cfg.music == MUSIC_XG ? MID_XG : cfg.music == MUSIC_GM ? MID_MPU : 0;
    if (d && !mid_open(d, cfg.mpu)) d = 0;
    if (!d) {
        d = mid_detect_opl();
        if (!d || !mid_open(d, 0)) return;
    }
    master_v = master_p = -1;
    ready = 1;
}

/* choose the tune the next fm_service calls play */
void fm_select(const char *asset)
{
    const Asset *a;
    if (!ready || !asset || !strcmp(asset, cur_asset)) return;
    if (on) { mid_stop(); on = 0; }
    strncpy(cur_asset, asset, 16); cur_asset[16] = 0;
    a = music_find(asset);
    loaded = a && a->pix && mid_play(a->pix, (unsigned long)a->w * a->h, 0);
    mid_stop();
}

void fm_shutdown(void)
{
    if (ready) mid_close();
    ready = on = loaded = 0;
    cur_asset[0] = 0;
}

/* the player takes a tenth of a second at a time and drops the rest, so a long frame is fed to it in pieces */
static void fm_step(double s)
{
    fm_pos += s;
    for (; s > 0.1; s -= 0.1) mid_update(100000UL);
    if (s > 0) mid_update((unsigned long)(s * 1e6));
}

/* want: the FM entry is audible now; pos: seconds into it; ratio: tempo multiplier */
void fm_service(int want, double pos, double ratio)
{
    double t = now_seconds(), dt = t - last_t;
    last_t = t;
    last_ratio = ratio;
    if (!ready) return;
    if (!want || actl.mute || !loaded) {
        if (on) { mid_stop(); on = 0; }
        level *= 0.8f;
        return;
    }
    if (dt < 0) dt = 0;
    if (dt > 0.25) dt = 0.25;
    if (on) {
        /* the tape clock is ahead of us by the sound buffer; only a real jump (F.FWD, REW) resyncs */
        double d = pos - fm_pos - fm_off;
        if (d > 0.6 || d < -0.6 || !mid_playing()) on = 0;
    }
    if (!on) {
        fm_pos = pos < 0.4 ? 0 : pos;
        fm_off = pos - fm_pos;
        mid_seek((unsigned long)(fm_pos * 1000));
        on = 1;
        if (!mid_playing()) return;         /* past the end of the tune: the entry's last second is silence */
    } else {
        fm_step(dt * ratio);
    }
    {   /* volume, balance and meters */
        float v = actl.volume * actl.volume * 1.3f, l, r, p;
        l = actl.balance < 0.5f ? v : v * (1 - actl.balance) * 2;
        r = actl.balance > 0.5f ? v : v * actl.balance * 2;
        if (mid_device() == MID_OPL2 || mid_device() == MID_OPL3) sb_fm_volume(l, r);
        else {
            /* an external MIDI synth is not in the card's mixer: the knobs go to the synth
               itself, at most ten times a second */
            int mv = (int)(actl.volume * 127), mp = (int)(actl.balance * 127);
            if (mv > 127) mv = 127;
            if ((mv != master_v || mp != master_p) && (t - master_t > 0.1 || t < master_t)) {
                mid_master(mv, mp);
                master_v = mv; master_p = mp; master_t = t;
            }
        }
        p = mid_pulse() / 260.0f;
        if (p > 1) p = 1;
        level = p > level ? p : level * 0.90f + 0.035f * (level > 0.3f);
        if (level * l > actl.vu_l) actl.vu_l = level * (l > 1 ? 1 : l);
        if (level * r > actl.vu_r) actl.vu_r = level * (r > 1 ? 1 : r);
    }
}

/* The notes of an FM tune are register writes made the moment this program gets round to them, so
   a tune served once a frame plays its notes in lumps a frame long.  Call this between the slow
   parts of a frame: it plays whatever has come due since the last call, by the real clock, and
   costs next to nothing when nothing has.  fm_service must still be called once a frame; several
   fm_service calls in a row do not help, because no time passes between them. */
void fm_tick(void)
{
    double t, dt;
    if (!ready || !on || !loaded || actl.mute) return;
    t = now_seconds(); dt = t - last_t;
    if (dt <= 0) return;
    last_t = t;
    if (dt > 0.25) dt = 0.25;
    fm_step(dt * last_ratio);
}
