/* Browser build of the tape music engine (src/music.c) for the standalone song player.
 * Built to WebAssembly by tools/build_player.py; nothing here ships in the DOS program. */
#include <stdlib.h>
#include <string.h>
#include "xmas.h"

#define EXPORT(n) __attribute__((export_name(#n)))
double music_entry_start(int i);
void music_load_one(int tp, int tune);
int music_tune_count(void);
const char *music_tune_name(int i);

static Asset songs;
const Asset *dat_find(const char *name) { return !strcmp(name, "songs") && songs.pix ? &songs : NULL; }
int talker_available(void) { return 0; }
short *talker_say(const char *t, int rate, int *len) { (void)t; (void)rate; *len = 0; return NULL; }
int speech_say(const char *ph, short **pcm, int rate) { (void)ph; *pcm = calloc(rate, 2); return rate; }
void sb_prefill(void) {}

static float L[4096], R[4096], out[8192];

EXPORT(p_alloc) void *p_alloc(int n) { return malloc(n); }
EXPORT(p_init) void p_init(unsigned char *blob, int len) { songs.pix = blob; songs.w = len; songs.h = 1; }
EXPORT(p_load) void p_load(int tape, int side) { music_load_side(tape, side); music_play(1); }
EXPORT(p_load_one) void p_load_one(int tape, int tune) { music_load_one(tape, tune); music_play(1); }
EXPORT(p_ntunes) int p_ntunes(void) { return music_tune_count(); }
EXPORT(p_tune_name) const char *p_tune_name(int i) { return music_tune_name(i); }
EXPORT(p_seek) void p_seek(double sec) { music_seek(sec); music_play(1); }
EXPORT(p_play) void p_play(int on) { music_play(on); }
EXPORT(p_pos) double p_pos(void) { return music_pos(); }
EXPORT(p_len) double p_len(void) { return music_length(); }
EXPORT(p_start) double p_start(int i) { return music_entry_start(i); }
EXPORT(p_track) int p_track(void) { return music_track(); }
EXPORT(p_ended) int p_ended(void) { return music_ended(); }
EXPORT(p_title) const char *p_title(void) { return music_song_title(); }
EXPORT(p_render) float *p_render(int frames, int rate)
{
    int i;
    if (frames > 4096) frames = 4096;
    memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames);
    music_render(L, R, frames, rate);
    for (i = 0; i < frames; i++) { out[i * 2] = L[i]; out[i * 2 + 1] = R[i]; }
    return out;
}
