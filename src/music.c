/* Tape music: a small tracker-style arranger with synthesized instruments.
 * Each tape is a set of public-domain carols (or original tunes) with chord charts
 * and a style: who plays the tune, the band behind it, and how it grows from
 * verse to verse. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "xmas.h"

const char *tape_titles[NUM_TAPES] = {
    "CHRISTMAS MIX", "8-BIT ARCADE", "CHRISTMAS 16-BIT", "SECRET BONUS", "",     /* 3 was CHRISTMAS 80s, empty since 15 Dec: now the bird and squirrel's tape */
    "", "XMAS JAZZ", "XMAS ROCK", "XMAS TALK",      /* 4 and 5 were Chinese New Year and Restaurant: dropped 15 Dec 2026, the places stay so the numbers do not move */
    /* the shelf drawn beside the painted rack.  The first of them is a song tape like the
       painted nine - the painted rack simply has no tenth slot in the picture - and the
       three after it are tracker modules, which only the owner's own build has, so those
       appear only when there is something on them */
    "BONUS STAGE", "PLAYER TWO",
    "PLAYER THREE", "SLEIGH BELLS", "PLAYER ONE"
};

enum { I_SQ25, I_SQ50, I_TRI, I_SAW, I_PAD, I_BELL, I_EPIANO, I_ORGAN, I_PLUCK, I_DIST, I_SINEB,
       I_FLUTE, I_VIBES, I_KICK, I_SNARE, I_HAT, I_RIDE, I_WOOD, I_GONG, I_CHIPN, I_CRASH, I_TOM, I_ERHU,
       I_BRASS, I_CLAR, I_FMBASS, I_UPR, I_MUTE, I_OHAT, I_CLAP, I_SLEIGH, I_GSNARE, I_SEQ, NINS };
enum { ST_WALTZBELL, ST_CHIP, ST_16BIT, ST_80S, ST_CNY, ST_LOUNGE, ST_SWING, ST_ROCK, ST_TALK,
       ST_TEAHOUSE };

typedef struct {
    int bpm, bar8;            /* tempo (quarter notes), bar length in eighths */
    float swing;
    int style, transpose;
    const char *melody, *chords, *riff;
    int flavor;
} Song;
static Song cur_song;
static const Song *S = &cur_song;

/* ---- the song book: carols, mash-ups and originals, read from the 'songs' entry of XMAS.DAT
   (source: assets/source/music/songs.txt, converted by tools/build_songs.py; lengths in sixteenths) ---- */
typedef struct { const char *name; int bpm, bar8, key, minor, flavor; const char *melody, *chords, *riff; } Tune;
#define MAXT 96
static Tune tunes[MAXT];
static int ntunes = 0;
#define PENTA(n) (100 + (n))
#define TALK(n) (200 + (n))

/* ---- the tapes: a style, and five songs on each side ---- */
static const struct { int style; float tempo, swing; int lead; } tapes[NUM_TAPES] = {
    {ST_WALTZBELL, 1.0f, 0, 79}, {ST_CHIP, 1.08f, 0, 76}, {ST_16BIT, 1.0f, 0, 74}, {ST_80S, 1.0f, 0, 74},
    {ST_CNY, 1.0f, 0, 76}, {ST_LOUNGE, 0.8f, 0, 64}, {ST_SWING, 1.05f, 1.0f, 72}, {ST_ROCK, 1.08f, 0, 67}, {ST_TALK, 1.0f, 0, 60},
    {ST_16BIT, 1.0f, 0, 74},        /* BONUS STAGE, on the drawn shelf: the console-era tape's own style */
    {ST_LOUNGE, 0.8f, 0, 64},       /* TEA AND TINSEL: the Restaurant tape's other half, mixed the
                                       same way - the silk-and-bamboo songs carry their own style */
    /* the module tapes need no style: nothing on them goes through the arranger */
};
/* FM tunes: MIDI files played by fm.c on the card's OPL chip.  The table (the 'fmtunes' entry
   of XMAS.DAT, written by tools/build_assets.py from tools/xm/tunes) says which tape, side and
   place each one takes.  When the card has FM the tune replaces the synth song in that place;
   its entry here is silent and only keeps time.  Entry numbers FMT + index. */
#define FMT 300
#define FM_TAIL 1.5         /* seconds of silence kept after a tune so its last notes can ring out */
#define MAXFM 96
typedef struct { const char *asset, *title; double secs; int tape, side, slot, gain; } FmTune;
static FmTune fmt_[MAXFM];
static int nfmt = 0;
/* Gift tunes: tracker modules from the private gift file (GIFT.DAT), played by modplay.c through
   the mixer.  Their table ('modtunes') has the same lines; the seconds are the longest a tune may
   run (it fades out there).  A gift tune takes its place on the tape whatever the music device.
   Entry numbers MODT + index. */
#define MODT 400
#include "modpack.h"
int mod_open(const unsigned char *d, long len, double rate);
int mod_render(float *L, float *R, int n);
void mod_seek(double secs);
void mod_limit(double secs);static int game_round, game_next, from_queue;          /* a game's one tune goes round for as long as the game wants it; what is loaded came from a queue, not the tape */
void mod_gain(float g);
int mod_ended(void);
double mod_length(const unsigned char *d, long len);
static FmTune mdt_[MAXFM];
static int title_on = 0;                /* the title screen has the module player: no tape may open it (see music_title_start) */
static int nmdt = 0;
static Asset *ram_music[MAXFM];
static int source_slot[MAXFM];
static Asset *ram_fm[MAXFM];
const Asset *music_find(const char *name)
{
    int i;
    for(i=0;i<nfmt;i++)if(ram_fm[i] && !strcmp(ram_fm[i]->name,name))return ram_fm[i];
    return dat_find(name);
}
static const Asset *music_asset(const char *name)
{
    int i;
    for(i=0;i<nmdt;i++)if(ram_music[i] && !strcmp(ram_music[i]->name,name))return ram_music[i];
    return dat_find(name);
}
#if defined(__DJGPP__) || defined(__wasm__)
#include "fm.h"
#else
#define fm_ready() 0
#endif
static short tape_list[NUM_TAPES][2][5] = {
    {{0}}, {{0}}, {{0}}, {{0}}, {{0}}, {{0}}, {{0}}, {{0}},
    {{TALK(0), TALK(1), TALK(2), TALK(3), TALK(4)}, {TALK(5), TALK(6), TALK(7), TALK(8), TALK(9)}},
    {{0}}, {{0}}, {{0}}, {{0}},
};
/* which tapes the song book put a side list on.  The painted rack's tapes always have one;
   a tape on the drawn shelf may be a song tape (BONUS STAGE) or modules only, and the two
   are told apart by this and nothing else, so a tape can be added at either end. */
static unsigned char tape_songs[NUM_TAPES];
#define TALK_TAPE (NUM_SHELF1 - 1)      /* XMAS TALK: speech, the one tape that is not tracker modules */

static int goemon_fanfare(int tune){return tune>=MODT && strstr(mdt_[tune-MODT].title,"Goemon") && strstr(mdt_[tune-MODT].title,"Fanfare");}
/* a module ready to play: unpacked, and put back from the shape it is stored in (modpack.h) */
static unsigned char *song_data(const Asset *a)
{
    unsigned char *d = dat_song(a);
    if (d) mod_unpack(d, (long)a->w * a->h);
    return d;
}
/* a tune table: asset|TITLE|seconds|tape|side|slot|gain|exact, one per line.  The last is there when
   the seconds are already the shorter of the song and its limit, worked out when the disk was made */
static void read_table(const char *name, FmTune *tab, int *n, int is_mod)
{
    const Asset *f = dat_find(name);
    char *fb, *q, *p, *e;
    if (!f || !f->pix || (fb = malloc(f->w * f->h + 1)) == NULL) return;
    memcpy(fb, f->pix, f->w * f->h);
    fb[f->w * f->h] = 0;
    for (p = fb; *p && *n < MAXFM; p = e) {
        FmTune *x = &tab[*n];
        const Asset *m;
        e = strchr(p, '\n');
        if (e) *e++ = 0; else e = p + strlen(p);
        x->asset = p;
        if (!(q = strchr(p, '|'))) continue;
        *q++ = 0; x->title = q;
        if (!(q = strchr(q, '|'))) continue;
        *q++ = 0;
        x->secs = strtod(q, &q);
        x->tape = *q == '|' ? (int)strtol(q + 1, &q, 10) : -1;
        x->side = *q == '|' ? (int)strtol(q + 1, &q, 10) : -1;
        x->slot = *q == '|' ? (int)strtol(q + 1, &q, 10) : -1;
        x->gain = *q == '|' ? (int)strtol(q + 1, &q, 10) : 100;      /* loudness, percent (gift tunes) */
        m = dat_find(x->asset);
        if (is_mod && m && m->packed && *q != '|') {    /* no exact length in the table (gift/lengths.txt has none): measure it here.  A module runs to its end or to the given limit, whichever is sooner */
            double len;
            unsigned char *d = song_data(m);
            len = d ? mod_length(d, (long)m->w * m->h) : 0;
            if (len < x->secs || x->secs <= 1) x->secs = len;
        }
        if (x->secs > 1 && m) {if(is_mod)source_slot[*n]=x->slot;(*n)++;}
    }
}
static void songs_init(void)
{
    static int done = 0;
    const Asset *a;
    char *p, *e, *buf;
    Tune *t = NULL;
    if (done) return;
    done = 1;
    a = dat_find("songs");
    if (!a || !a->pix) return;
    read_table("fmtunes", fmt_, &nfmt, 0);
    read_table("modtunes", mdt_, &nmdt, 1);
    read_table("modtunes2", mdt_, &nmdt, 1);      /* the second disk's modules (GIFT2.DAT), when it is there */
    /* without the second disk a side has places with no song.  Close them up, so that line 3 of
       the card is the third song the player has (music_entry_start counts songs, not places) */
    { int tp, sd, at, want, j;
      for (tp = 0; tp < NUM_TAPES; tp++) for (sd = 0; sd < 2; sd++)
          for (at = want = 0; at < 5; at++)
              for (j = 0; j < nmdt; j++)
                  if (mdt_[j].tape == tp && mdt_[j].side == sd && mdt_[j].slot == at) { mdt_[j].slot = want++; break; } }
    buf = malloc(a->w * a->h + 1);
    memcpy(buf, a->pix, a->w * a->h);
    buf[a->w * a->h] = 0;
    for (p = buf; *p; p = e) {
        e = strchr(p, '\n');
        if (e) *e++ = 0; else e = p + strlen(p);
        if (*p == '=' && ntunes < MAXT) {
            char *q = strchr(p, '|');
            t = &tunes[ntunes++];
            memset(t, 0, sizeof *t);
            t->name = p + 1; t->bpm = 120; t->bar8 = 8;
            if (q) {
                int *f[5], k;
                f[0] = &t->bpm; f[1] = &t->bar8; f[2] = &t->key; f[3] = &t->minor; f[4] = &t->flavor;
                *q++ = 0;
                for (k = 0; k < 5 && *q; k++) { *f[k] = (int)strtol(q, &q, 10); if (*q == '|') q++; }
            }
        } else if (t && p[1] == ' ' && *p == 'M') t->melody = p + 2;
        else if (t && p[1] == ' ' && *p == 'C') t->chords = p + 2;
        else if (t && p[1] == ' ' && *p == 'R') t->riff = p + 2;
        else if (*p == '@') {
            int tp, sd, n[5];
            char *q = p + 1;
            int k2, got = 0, v7[7];
            for (k2 = 0; k2 < 7; k2++) { char *e2; v7[k2] = (int)strtol(q, &e2, 10); if (e2 == q) break; q = e2; got++; }
            tp = v7[0]; sd = v7[1];
            for (k2 = 0; k2 < 5; k2++) n[k2] = v7[k2 + 2];
            if (got == 7 && tp >= 0 && tp < NUM_TAPES && tp != NUM_SHELF1 - 1 && sd >= 0 && sd < 2) {
                int k;                  /* the talking tape keeps its own built-in side lists */
                for (k = 0; k < 5; k++) tape_list[tp][sd][k] = (short)((n[k] < 100 && n[k] >= ntunes) ? PENTA(k + 1) : n[k]);
                tape_songs[tp] = 1;
            }
        }
    }
}

/* original pentatonic tunes, generated from a seed (Chinese New Year / restaurant tapes) */
static char genbuf[2048];
static const char *gen_penta(int seed)
{
    static const char *nn[11] = {"C4", "D4", "E4", "G4", "A4", "C5", "D5", "E5", "G5", "A5", "C6"};
    static const int rhy[8][6] = {{2, 2, 2, 2, 0}, {2, 1, 1, 2, 2, 0}, {4, 2, 2, 0}, {3, 1, 2, 2, 0}, {2, 2, 4, 0},
                                  {1, 1, 2, 2, 2, 0}, {6, 2, 0}, {8, 0}};
    static const int steps[7] = {-2, -1, -1, 0, 1, 1, 2};
    unsigned st = (unsigned)seed * 2654435761u + 12345u;
    int bars[4][8], ph, b, k, n = 0, idx = 5, a_r[4];
    char *p = genbuf;
#define RND(m) ((int)((st = st * 1103515245u + 12345u) >> 16) % (m))
    for (b = 0; b < 4; b++) a_r[b] = RND(6);
    (void)bars;
    for (ph = 0; ph < 4; ph++) {           /* A A' B A'' */
        int base = ph == 2 ? 7 : 5;
        idx = base;
        for (b = 0; b < 4; b++) {
            int r = (ph == 2) ? RND(6) : a_r[b];
            if (b == 3) r = ph == 3 ? 7 : 6;
            for (k = 0; rhy[r][k]; k++) {
                int last = b == 3 && rhy[r][k + 1] == 0;
                idx += steps[RND(7)];
                if (idx < 2) idx = 2;
                if (idx > 10) idx = 10;
                if (last) idx = ph == 3 ? 5 : (ph == 1 ? 3 : (RND(2) ? 4 : 8));
                p += sprintf(p, "%s:%d ", nn[idx], rhy[r][k] * 2);
                n++;
            }
        }
    }
#undef RND
    return genbuf;
}

static const char *talk_phrases[] = {
    "M EH R IY / K R IH S M AH S / T W EH N T IY / T W EH N T IY / S IH K S",
    "HH AE P IY / HH AA L IH D EY Z / F R AH M / D AE N D IY / R EY D IY OW",
    "P IY S / AA N / ER TH",
    "S IY Z AH N Z / G R IY T IH NG Z",
    "HH AE P IY / N UW / Y IH R",
    "G AO NG / HH EY / F AE T / CH OY",
    "TH AE NG K / Y UW / F AO R / L IH S AH N IH NG",
    "HH OW / HH OW / HH OW",
    "W EH L K AH M / T UW / DH AH / D AE N D IY / L IH V IH NG / R UW M",
    "P L IY Z / S IH T / B AY / DH AH / F AY ER",
    "DH AH / K AE T / IH Z / AH S L IY P",
    "D OW N T / F ER G EH T / T UW / L IY V / K UH K IY Z / F AO R / S AE N T AH",
    "IH T / IH Z / S N OW IH NG / AW T S AY D",
    "W IY / W IH SH / Y UW / W AO R M TH / AH N D / P IY S",
    "N UW / Y IH R Z / IY V / IH Z / K AH M IH NG",
};
static const signed char talk_seg[10][4] = {
    {0, 7, -1}, {8, 1, -1}, {9, 10, 11, -1}, {2, 3, -1}, {4, 5, -1},
    {12, 13, 14, -1}, {7, 0, 6, -1}, {9, 8, -1}, {10, 3, -1}, {1, 6, 0, -1}};
#define NPHRASE (int)(sizeof talk_phrases / sizeof talk_phrases[0])
static short *phrase_pcm[NPHRASE];
static int phrase_len[NPHRASE];
static short *seg_pcm[10];
static int seg_len[10];

/* ------------------------------------------------------- parsed song ---- */
typedef struct { int start, len, note; } Note;           /* ticks are 16ths */
typedef struct { int start, len, root, type; } Chord;    /* type 0 maj, 1 min, 2 dom7 */
#define MAXN 512
static Note mel[MAXN]; static int nmel;
static Note rif[128]; static int nrif, rif_ticks = 1;
static Chord chd[MAXN]; static int nchd;
static int song_ticks = 1, cur = -1, playing = 0, cur_bar8 = 8;
static const Song *S;

static int parse_note(const char **p)
{
    static const int pcs[7] = {9, 11, 0, 2, 4, 5, 7};   /* A..G */
    const char *s = *p;
    int pc, oct, n;
    if (*s == 'R') { *p = s + 1; return -1; }
    pc = pcs[*s - 'A']; s++;
    if (*s == '#') { pc++; s++; } else if (*s == 'b') { pc--; s++; }
    oct = *s++ - '0';
    n = 12 * (oct + 1) + pc;
    *p = s;
    return n;
}

static void parse_song(const Song *sg)
{
    const char *p = sg->melody;
    int t = 0;
    nmel = 0;
    while (*p) {
        int n, d;
        while (*p == ' ') p++;
        if (!*p) break;
        n = parse_note(&p);
        if (*p == ':') p++;
        d = (int)strtol(p, (char **)&p, 10);
        if (n >= 0 && nmel < MAXN) { mel[nmel].start = t; mel[nmel].len = d; mel[nmel].note = n + sg->transpose; nmel++; }
        t += d;
    }
    song_ticks = t > 0 ? t : 32;
    nrif = 0; rif_ticks = 1;
    if (sg->riff) {                       /* a hook that loops under the tune */
        p = sg->riff; t = 0;
        while (*p) {
            int n, d;
            while (*p == ' ') p++;
            if (!*p) break;
            n = parse_note(&p);
            if (*p == ':') p++;
            d = (int)strtol(p, (char **)&p, 10);
            if (n >= 0 && nrif < 128) { rif[nrif].start = t; rif[nrif].len = d; rif[nrif].note = n; nrif++; }
            t += d;
        }
        if (t > 0) rif_ticks = t;
    }
    p = sg->chords; t = 0; nchd = 0;
    while (*p) {
        static const int pcs[7] = {9, 11, 0, 2, 4, 5, 7};
        int root, type = 0, d;
        while (*p == ' ') p++;
        if (!*p) break;
        root = pcs[*p - 'A']; p++;
        if (*p == '#') { root++; p++; } else if (*p == 'b') { root--; p++; }
        if (*p == 'm') { type = 1; p++; }
        if (*p == '7') { type = 2; p++; }
        if (*p == ':') p++;
        d = (int)strtol(p, (char **)&p, 10);
        if (nchd < MAXN) { chd[nchd].start = t; chd[nchd].len = d; chd[nchd].root = (root + 12) % 12; chd[nchd].type = type; nchd++; }
        t += d;
    }
}

static void harmonize(int key, int minor, int bar8)
{
    static const int cmaj[6][2] = {{0, 0}, {5, 0}, {7, 2}, {9, 1}, {2, 1}, {4, 1}};
    static const int cmin[6][2] = {{0, 1}, {5, 1}, {7, 2}, {3, 0}, {8, 0}, {10, 0}};
    static const float bias[6] = {0.5f, 0.3f, 0.35f, 0.1f, 0.05f, 0.0f};
    static const int iv[3][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}};
    int seg = bar8 == 6 ? 12 : 8, t, prev = 0;
    nchd = 0;
    for (t = 0; t < song_ticks && nchd < MAXN; t += seg) {
        int c, best = 0, i;
        float bs = -1e9f;
        for (c = 0; c < 6; c++) {
            const int *cd = minor ? cmin[c] : cmaj[c];
            float sc = bias[c] + (c == prev ? 0.15f : 0);
            for (i = 0; i < nmel; i++) {
                int s0 = mel[i].start > t ? mel[i].start : t;
                int e0 = mel[i].start + mel[i].len < t + seg ? mel[i].start + mel[i].len : t + seg;
                int pc, k, hit = 0;
                float w;
                if (e0 <= s0) continue;
                w = (float)(e0 - s0) * (mel[i].start == t ? 1.6f : 1.0f);
                pc = ((mel[i].note - key - cd[0]) % 12 + 12) % 12;
                for (k = 0; k < 4; k++) if (iv[cd[1]][k] == pc) hit = 1;
                sc += hit ? w : -0.45f * w;
            }
            if (sc > bs) { bs = sc; best = c; }
        }
        if (t == 0 || t + seg >= song_ticks) best = 0;
        prev = best;
        chd[nchd].start = t; chd[nchd].len = seg;
        chd[nchd].root = (key + (minor ? cmin : cmaj)[best][0]) % 12;
        chd[nchd].type = (minor ? cmin : cmaj)[best][1];
        nchd++;
    }
}

/* ----------------------------------------------------------- voices ---- */
typedef struct {
    int active, ins, note, off_tick, released;
    int chan, prio;           /* chip channel (0 = none) and who owns it; see chip_on */
    float freq, f2, f3, phase, phase2, phase3, lfo, amp, env, vel, pan, slide, age;
    float lp, lp2, noise_lp;
    float *ks; int ks_len, ks_pos;
    float ks_c, ks_x1, ks_y1;         /* tuning filter of the string loop */
    const short *pcm; int pcm_len; float pcm_pos;
} Voice;
#define NV 28
static Voice v[NV];
static float ksbuf[NV][1024];
static int rate_hz = 22050;
static long sample_in_tick = 0;
static int tick = 0;
static float tick_len[4];                 /* samples per 16th within a beat (swing) */
static int loop_count = 0, talk_cur = -1, talk_live = 0;
static unsigned noise_seed = 12345;
static float k_bell = 0.9997f, k_fast = 0.9989f, k_kick = 0.9993f;   /* per-sample decays, set from the rate */
static float g_dt = 1.0f / 22050, e_atk[64], e_dec[64], e_rel[64];    /* per-sample envelope steps */

static float noise(void) { noise_seed = noise_seed * 1103515245u + 12345u; return ((noise_seed >> 9) & 0xFFFF) / 32768.0f - 1; }
static float mtof(int n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }

/* attack, decay, sustain, release, gain, reverb send, vibrato depth */
static const struct { float atk, dec, sus, rel, gain, send, vib; } env_tab[NINS] = {
    /* SQ25 */   {0.002f, 0.10f, 0.6f, 0.05f, 0.26f, 0.0f, 0.004f},
    /* SQ50 */   {0.002f, 0.08f, 0.5f, 0.04f, 0.15f, 0.0f, 0.004f},
    /* TRI */    {0.002f, 0.20f, 0.8f, 0.05f, 0.27f, 0.0f, 0},
    /* SAW */    {0.008f, 0.25f, 0.7f, 0.12f, 0.20f, 0.35f, 0.005f},
    /* PAD */    {0.25f, 0.50f, 0.8f, 0.60f, 0.055f, 0.5f, 0},
    /* BELL */   {0.001f, 0.8f, 0.0f, 0.45f, 0.32f, 0.6f, 0},
    /* EPIANO */ {0.002f, 0.9f, 0.15f, 0.35f, 0.26f, 0.35f, 0},
    /* ORGAN */  {0.01f, 0.1f, 0.9f, 0.08f, 0.11f, 0.3f, 0},
    /* PLUCK */  {0.001f, 0.0f, 1.0f, 0.25f, 0.46f, 0.4f, 0},
    /* DIST */   {0.001f, 0.0f, 1.0f, 0.12f, 0.22f, 0.25f, 0},
    /* SINEB */  {0.003f, 0.30f, 0.7f, 0.08f, 0.30f, 0.0f, 0},
    /* FLUTE */  {0.05f, 0.2f, 0.85f, 0.12f, 0.32f, 0.5f, 0.006f},
    /* VIBES */  {0.001f, 1.5f, 0.0f, 0.9f, 0.34f, 0.5f, 0},
    /* KICK */   {0.001f, 0.18f, 0.0f, 0.05f, 0.65f, 0.0f, 0},
    /* SNARE */  {0.001f, 0.13f, 0.0f, 0.05f, 0.42f, 0.2f, 0},
    /* HAT */    {0.001f, 0.035f, 0.0f, 0.02f, 0.14f, 0.05f, 0},
    /* RIDE */   {0.001f, 0.35f, 0.0f, 0.10f, 0.11f, 0.2f, 0},
    /* WOOD */   {0.001f, 0.05f, 0.0f, 0.02f, 0.32f, 0.3f, 0},
    /* GONG */   {0.005f, 3.0f, 0.0f, 1.5f, 0.32f, 0.6f, 0},
    /* CHIPN */  {0.001f, 0.07f, 0.0f, 0.02f, 0.22f, 0.0f, 0},
    /* CRASH */  {0.001f, 1.2f, 0.0f, 0.4f, 0.13f, 0.3f, 0},
    /* TOM */    {0.001f, 0.22f, 0.0f, 0.05f, 0.36f, 0.25f, 0},
    /* ERHU */   {0.09f, 0.4f, 0.85f, 0.18f, 0.26f, 0.5f, 0.010f},
    /* BRASS */  {0.035f, 0.3f, 0.75f, 0.10f, 0.24f, 0.4f, 0.004f},
    /* CLAR */   {0.03f, 0.2f, 0.85f, 0.10f, 0.28f, 0.45f, 0.005f},
    /* FMBASS */ {0.001f, 0.25f, 0.5f, 0.06f, 0.30f, 0.0f, 0},
    /* UPR */    {0.004f, 0.5f, 0.25f, 0.10f, 0.36f, 0.1f, 0},
    /* MUTE */   {0.001f, 0.0f, 1.0f, 0.03f, 0.22f, 0.1f, 0},
    /* OHAT */   {0.001f, 0.25f, 0.0f, 0.06f, 0.12f, 0.1f, 0},
    /* CLAP */   {0.001f, 0.12f, 0.0f, 0.05f, 0.30f, 0.35f, 0},
    /* SLEIGH */ {0.001f, 0.10f, 0.0f, 0.05f, 0.11f, 0.3f, 0},
    /* GSNARE */ {0.001f, 0.25f, 0.75f, 0.015f, 0.36f, 0.5f, 0},
    /* SEQ */    {0.001f, 0.09f, 0.0f, 0.05f, 0.16f, 0.3f, 0},
};

static Voice *alloc_voice(void)
{
    int i, best = 0;
    for (i = 0; i < NV; i++) if (!v[i].active) return &v[i];
    for (i = 1; i < NV; i++) if (v[i].env < v[best].env) best = i;
    return &v[best];
}

static int note_frame;
static Voice *note_on(int ins, int note, int len_ticks, float vel, float pan)
{
    Voice *x = alloc_voice();
    note_emit(note_frame);
    int idx = (int)(x - v);
    memset(x, 0, sizeof *x);
    x->active = 1; x->ins = ins; x->note = note;
    x->freq = note >= 0 ? mtof(note) : 0;
    x->vel = vel; x->pan = pan;
    x->off_tick = tick + (len_ticks > 0 ? len_ticks : 1);
    x->env = 0;
    if (ins == I_PLUCK || ins == I_DIST || ins == I_MUTE) {
        int k;
        float prev = 0, bright = ins == I_PLUCK ? 0.55f + 0.4f * vel : 1.0f;
        x->ks = ksbuf[idx];
        /* The loop below averages each sample with the one AFTER it, so a string of n samples
           repeats every n - 1/2: left at that, a whole number of samples put every note sharp
           by a different amount, 16 cents at middle C and over 100 two octaves up, against a
           bass that was exact.  A first-order all-pass makes up the fraction (Jaffe and Smith). */
        {
            float per = rate_hz / x->freq + 0.5f, d;
            x->ks_len = (int)per;
            d = per - x->ks_len;
            if (d < 0.1f) { x->ks_len--; d += 1.0f; }
            if (x->ks_len > 1023) { x->ks_len = 1023; d = 1.0f; }
            if (x->ks_len < 2) { x->ks_len = 2; d = 1.0f; }
            x->ks_c = (1.0f - d) / (1.0f + d);
        }
        for (k = 0; k < x->ks_len; k++) {      /* softer plucks start duller */
            prev += (noise() - prev) * bright;
            x->ks[k] = prev * (ins == I_PLUCK ? 0.6f : 0.8f);
        }
        x->env = 1;
    }
    if (ins == I_KICK || ins == I_BELL || ins == I_EPIANO || ins == I_FMBASS || ins == I_UPR ||
        ins == I_SNARE || ins == I_GSNARE || ins == I_VIBES) x->slide = 1;
    if (ins == I_ERHU) {
        static float last = 0;
        x->slide = last > 0 ? (last / x->freq - 1) : 0;
        if (x->slide > 0.3f || x->slide < -0.3f) x->slide = 0;
        last = x->freq;
    }
    return x;
}

/* The 8-bit tape keeps to a chip's channels: two pulses, one triangle, one noise.  A note takes
   its channel from whatever is still sounding there, unless that note matters more (a lead or a
   hook outranks the arpeggio), which is what stops the arpeggio stepping on the harmony. */
enum { CH_PULSE1 = 1, CH_PULSE2, CH_TRI, CH_NOISE };
static void chip_on(int chan, int prio, int ins, int note, int len_ticks, float vel, float pan)
{
    int i;
    for (i = 0; i < NV; i++)
        if (v[i].active && !v[i].released && v[i].chan == chan) {
            if (v[i].prio > prio) return;
            v[i].released = 1;
        }
    { Voice *x = note_on(ins, note, len_ticks, vel, pan); x->chan = chan; x->prio = prio; }
}

/* three notes in one voice (string pad or electric piano): much cheaper than three voices */
static void chord3(int ins, int n1, int n2, int n3, int len_ticks, float vel)
{
    Voice *x;
    note_on(ins, n1, len_ticks, vel, 0.5f);
    for (x = v; x < v + NV; x++) if (x->active && x->ins == ins && x->note == n1 && x->age == 0 && x->f2 == 0) { x->f2 = mtof(n2); x->f3 = mtof(n3); break; }
}

static Voice *voice_pcm(const short *pcm, int len)
{
    Voice *x = alloc_voice();
    memset(x, 0, sizeof *x);
    x->active = 1; x->ins = -1; x->pcm = pcm; x->pcm_len = len; x->vel = 0.9f; x->pan = 0.5f;
    x->off_tick = 1 << 30;
    return x;
}

#define TWO_PI 6.2831853f
/* band-limited steps, so the pulse and saw waves do not alias into a harsh fizz */
static float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}
static float osc_saw(float ph, float inc) { return 2 * ph - 1 - blep(ph, inc); }
static float osc_pulse(float ph, float inc, float duty)
{
    float p2 = ph + 1 - duty;
    if (p2 >= 1) p2 -= 1;
    return (ph < duty ? 1.0f : -1.0f) + blep(ph, inc) - blep(p2, inc);
}
#define ADV(p, hz) { (p) += (hz) * dt; while ((p) >= 1) (p) -= 1; }
/* sine from a table: libm's sinf is far too slow to call dozens of times per sample on a Pentium */
#define INV2PI 0.15915494f
static float sintab[4096];
#define FSIN(cyc) sintab[__builtin_lrintf((cyc) * 4096.0f) & 4095]

static float voice_sample(Voice *x)
{
    float s = 0, dt = g_dt, ph, f, inc;
    int ins = x->ins;
    if (ins < 0) {   /* PCM (speech) */
        int k = (int)x->pcm_pos;
        if (k >= x->pcm_len) { x->active = 0; return 0; }
        x->pcm_pos += 1;
        return x->pcm[k] / 32768.0f * x->vel;
    }
    /* envelope */
    if (!x->released) {
        if (x->amp < 1 && x->env < 1 && !x->ks) {
            x->env += e_atk[ins];
            if (x->env >= 1) { x->env = 1; x->amp = 1; }
        } else {
            x->amp = 1;
            x->env += (env_tab[ins].sus - x->env) * e_dec[ins];
        }
    } else {
        x->env -= x->env * e_rel[ins];
        if (x->env < 0.001f) { x->active = 0; return 0; }
    }
    x->age += dt;
    f = x->freq;
    if (env_tab[ins].vib > 0 && x->age > 0.22f) {      /* vibrato comes in after the note has settled */
        f *= 1 + env_tab[ins].vib * FSIN(x->lfo);
        ADV(x->lfo, 5.6f);
    }
    inc = f * dt;
    ph = x->phase;
    switch (ins) {
    case I_SQ25: s = osc_pulse(ph, inc, 0.25f); break;
    case I_SQ50: case I_SEQ: s = osc_pulse(ph, inc, 0.5f); break;
    case I_TRI: s = ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph; break;
    case I_SAW: case I_BRASS: {
        float a = ins == I_SAW ? 0.18f + 0.45f * x->env : 0.07f + 0.45f * x->env * x->env;
        ADV(x->phase2, f * 1.007f);
        s = osc_saw(ph, inc) * 0.6f + osc_saw(x->phase2, inc) * 0.4f;
        x->lp += (s - x->lp) * a; x->lp2 += (x->lp - x->lp2) * a; s = x->lp2 * 1.3f; break; }
    case I_PAD:      /* string section: three detuned saws through a soft filter */
        if (x->f2 > 0) {                       /* a whole chord in one voice */
            ADV(x->phase2, x->f2); ADV(x->phase3, x->f3);
            s = osc_saw(ph, inc) + osc_saw(x->phase2, x->f2 * dt) + osc_saw(x->phase3, x->f3 * dt);
        } else {
            ADV(x->phase2, f * 1.008f); ADV(x->phase3, f * 0.993f);
            s = osc_saw(ph, inc) + osc_saw(x->phase2, inc) + osc_saw(x->phase3, inc);
        }
        x->lp += (s - x->lp) * 0.11f; x->lp2 += (x->lp - x->lp2) * 0.25f; s = x->lp2; break;
    case I_BELL:
        x->slide *= k_bell;
        s = FSIN(ph + (0.35f + 2.3f * x->slide) * INV2PI * FSIN(ph * 3.5f)); break;
    case I_EPIANO: {
        float t2 = x->slide * x->slide, t8;
        x->slide *= k_bell;
        t2 *= t2; t8 = t2 * t2;
        s = FSIN(ph + (0.25f + 1.1f * x->slide) * INV2PI * FSIN(ph));
        if (x->f2 > 0) {                       /* a whole chord in one voice */
            float ix = (0.25f + 1.1f * x->slide) * INV2PI;
            ADV(x->phase2, x->f2); ADV(x->phase3, x->f3);
            s += FSIN(x->phase2 + ix * FSIN(x->phase2)) + FSIN(x->phase3 + ix * FSIN(x->phase3));
        }
        if (f * 14 < rate_hz * 0.45f) s += 0.3f * t8 * FSIN(ph * 14);     /* tine */
        break; }
    case I_ORGAN: s = FSIN(ph) + 0.5f * FSIN(ph * 2) + 0.3f * FSIN(ph * 3); s *= 0.6f; break;
    case I_SINEB: s = FSIN(ph) + 0.2f * FSIN(ph * 2); break;
    case I_UPR:      /* upright bass: a round note with a plucked edge */
        x->slide *= k_fast;
        s = FSIN(ph) + (0.15f + 0.5f * x->slide) * FSIN(ph * 2) + 0.3f * x->slide * FSIN(ph * 3); break;
    case I_FMBASS:
        x->slide *= k_kick;
        s = FSIN(ph + (0.5f + 3.0f * x->slide) * INV2PI * FSIN(ph)); break;
    case I_FLUTE:
        s = FSIN(ph) + 0.15f * FSIN(ph * 2);
        x->noise_lp += (noise() - x->noise_lp) * 0.2f;
        s += x->noise_lp * 0.15f; break;
    case I_CLAR:     /* hollow reed: odd harmonics, softly filtered */
        s = osc_pulse(ph, inc, 0.5f);
        x->lp += (s - x->lp) * 0.24f; x->lp2 += (x->lp - x->lp2) * 0.4f;
        x->noise_lp += (noise() - x->noise_lp) * 0.1f;
        s = x->lp2 * 1.2f + x->noise_lp * 0.05f; break;
    case I_ERHU:     /* bowed two-string fiddle: saw through a soft filter, slide-in */
        inc = f * (1 + x->slide) * dt;
        x->slide *= 0.9985f;
        s = osc_saw(ph, inc);
        x->lp += (s - x->lp) * 0.22f;
        x->noise_lp += (noise() - x->noise_lp) * 0.1f;
        s = x->lp + x->noise_lp * 0.08f; break;
    case I_VIBES: {
        float trem = 0.75f + 0.25f * FSIN(x->phase2);
        ADV(x->phase2, 5.0f);
        x->slide *= k_fast;
        s = (FSIN(ph + 0.8f * x->slide * INV2PI * FSIN(ph * 4)) + 0.2f * FSIN(ph * 4)) * trem; break; }
    case I_PLUCK: case I_DIST: case I_MUTE: {
        int a = x->ks_pos, b = (a + 1) % x->ks_len;
        float o = x->ks[a];
        float in = (x->ks[a] + x->ks[b]) * (ins == I_DIST ? 0.4985f : ins == I_MUTE ? 0.475f : 0.4972f);
        float ap = x->ks_c * in + x->ks_x1 - x->ks_c * x->ks_y1;
        x->ks_x1 = in; x->ks_y1 = ap;
        x->ks[a] = ap;
        x->ks_pos = b;
        s = o;
        if (ins != I_PLUCK) {                  /* amp and speaker cabinet */
            s *= 8; s = s / (1 + fabsf(s));
            x->lp += (s - x->lp) * 0.45f; s = x->lp;
        }
        return s * x->env * x->vel * env_tab[ins].gain;
    }
    case I_KICK:
        x->slide *= k_kick;
        s = FSIN(ph);
        if (x->age < 0.004f) s += noise() * 0.5f;                  /* beater click */
        ADV(x->phase, 45 + 110 * x->slide * x->slide);
        return s * x->env * x->vel * env_tab[ins].gain;
    case I_TOM:
        s = FSIN(ph);
        ADV(x->phase, x->freq * (0.7f + 0.3f * x->env));
        return s * x->env * x->vel * env_tab[ins].gain;
    case I_SNARE: case I_GSNARE: {              /* drum head tone under a band of snare-wire noise */
        float n = noise();
        x->slide *= k_fast;
        x->noise_lp += (n - x->noise_lp) * 0.30f;
        s = (n - x->noise_lp) * 0.9f + 0.55f * x->slide * FSIN(ph);
        ADV(x->phase, 165 + 90 * x->slide);
        return s * x->env * x->vel * env_tab[ins].gain; }
    case I_HAT: case I_OHAT: case I_CRASH: { float n = noise(); s = n - x->noise_lp; x->noise_lp = n; break; }
    case I_RIDE: {
        float n = noise();
        s = (n - x->noise_lp) * 0.5f + 0.35f * FSIN(ph) + 0.25f * FSIN(x->phase2);
        x->noise_lp = n;
        ADV(x->phase, 5100); ADV(x->phase2, 7350);
        return s * x->env * x->vel * env_tab[ins].gain; }
    case I_CLAP: {                              /* three quick bursts, then a tail */
        float n = noise(), g = (x->age < 0.008f || (x->age > 0.012f && x->age < 0.020f) || x->age > 0.024f) ? 1.0f : 0.15f;
        x->noise_lp += (n - x->noise_lp) * 0.45f;
        x->lp += (x->noise_lp - x->lp) * 0.12f;
        s = (x->noise_lp - x->lp) * 1.6f * g; break; }
    case I_SLEIGH: {                            /* sleigh bells: a cluster of tiny high bells, jangling */
        float n = noise();
        s = (FSIN(ph) + FSIN(x->phase2) + FSIN(x->phase3)) * (0.45f + 0.35f * n) + (n - x->noise_lp) * 0.35f;
        x->noise_lp = n;
        ADV(x->phase, 2850); ADV(x->phase2, 3720); ADV(x->phase3, 4610);
        return s * x->env * x->vel * env_tab[ins].gain; }
    case I_WOOD: s = FSIN(ph); break;
    case I_GONG: s = FSIN(ph) + 0.6f * FSIN(ph * 1.52f) + 0.4f * FSIN(ph * 2.22f); s *= 0.5f; break;
    case I_CHIPN: s = noise() > 0 ? 1 : -1; break;
    }
    x->phase += inc;
    while (x->phase >= 1) x->phase -= 1;
    return s * x->env * x->vel * env_tab[ins].gain;
}

/* a small room reverb: four damped combs and an allpass per side */
#define RVN 4
static float rv_buf[RVN][2048], rv_lp[RVN], rv_ap[2][512];
static int rv_len[RVN], rv_pos[RVN], ap_len[2], ap_pos[2], rv_rate = 0;
static void reverb_setup(int rate)
{
    static const int base[RVN] = {1116, 1277, 1422, 1617};
    int i;
    memset(rv_buf, 0, sizeof rv_buf); memset(rv_ap, 0, sizeof rv_ap); memset(rv_lp, 0, sizeof rv_lp);
    for (i = 0; i < RVN; i++) { rv_len[i] = (int)((long)base[i] * rate / 44100); if (rv_len[i] > 2047) rv_len[i] = 2047; rv_pos[i] = 0; }
    ap_len[0] = (int)(556L * rate / 44100); ap_len[1] = (int)(441L * rate / 44100);
    if (ap_len[0] > 511) ap_len[0] = 511;
    if (ap_len[1] > 511) ap_len[1] = 511;
    ap_pos[0] = ap_pos[1] = 0;
    rv_rate = rate;
    for (i = 0; i < 4096; i++) sintab[i] = sinf(i * (TWO_PI / 4096));
    g_dt = 1.0f / rate;
    for (i = 0; i < NINS; i++) {
        e_atk[i] = env_tab[i].atk > 0 ? g_dt / env_tab[i].atk : 1;
        e_dec[i] = env_tab[i].dec > 0 ? g_dt / env_tab[i].dec * 3 : 0;
        e_rel[i] = g_dt / env_tab[i].rel * 3;
    }
    k_bell = expf(-5.0f / rate); k_fast = expf(-25.0f / rate); k_kick = expf(-15.4f / rate);
}
static void reverb(float in, float *wl, float *wr)
{
    float o[RVN], y[2];
    int i;
    for (i = 0; i < RVN; i++) {
        o[i] = rv_buf[i][rv_pos[i]];
        rv_lp[i] += (o[i] - rv_lp[i]) * 0.45f;
        rv_buf[i][rv_pos[i]] = in + rv_lp[i] * 0.80f;
        if (++rv_pos[i] >= rv_len[i]) rv_pos[i] = 0;
    }
    y[0] = o[0] + o[2]; y[1] = o[1] + o[3];
    for (i = 0; i < 2; i++) {
        float b = rv_ap[i][ap_pos[i]], out = b - y[i];
        rv_ap[i][ap_pos[i]] = y[i] + b * 0.5f;
        if (++ap_pos[i] >= ap_len[i]) ap_pos[i] = 0;
        y[i] = out;
    }
    *wl = y[0] * 0.3f; *wr = y[1] * 0.3f;
}

/* ---------------------------------------------------------- arranger ---- */
/* Every song is played as: a two-bar introduction (its own last phrase, the way an
   organist introduces a carol), then the tune several times with the band growing
   each time, then a held final chord. */
static int intro_ticks = 0, outro_ticks = 0, total_ticks = 1, body_reps = 1, kshift = 0;

static const Chord *chord_at(int t)
{
    int i;
    for (i = 0; i < nchd; i++) if (t >= chd[i].start && t < chd[i].start + chd[i].len) return &chd[i];
    return nchd ? &chd[0] : NULL;
}

static int ctone(const Chord *c, int k, int base)
{
    static const int iv[3][4] = {{0, 4, 7, 12}, {0, 3, 7, 12}, {0, 4, 7, 10}};
    return base + c->root + iv[c->type][k & 3] + 12 * (k >> 2) + kshift;
}

static int chord_has(const Chord *c, int note)
{
    int pc = ((note - kshift - c->root) % 12 + 12) % 12;
    return pc == 0 || pc == 7 || pc == (c->type == 1 ? 3 : 4) || (c->type == 2 && pc == 10);
}
/* a harmony line: the nearest chord note a third to a sixth away from the tune */
static int harm_below(const Chord *c, int note)
{
    int p;
    if (c) for (p = note - 3; p >= note - 9; p--) if (chord_has(c, p)) return p;
    return note - 12;
}
static int harm_above(const Chord *c, int note)
{
    int p;
    if (c) for (p = note + 3; p <= note + 9; p++) if (chord_has(c, p)) return p;
    return note + 12;
}
static float hum(float vel) { return vel * (0.93f + 0.07f * noise()); }     /* players are not machines */
static int pat(const char *p, int i) { int n = (int)strlen(p); return p[i % n]; }

/* the tune: who plays it changes from verse to verse (sch -1 = introduction, then 0, 1, 2) */
static void play_lead(const Chord *c, int note, int len, int sch)
{
    int h = harm_below(c, note);
    switch (S->style) {
    case ST_WALTZBELL:
        if (sch < 0) { note_on(I_BELL, note + 12, len, 0.5f, 0.5f); break; }
        if (sch == 0) { note_on(I_BELL, note, len, hum(0.9f), 0.45f); break; }
        note_on(I_FLUTE, note, len, hum(0.85f), 0.45f);
        note_on(I_BELL, note + 12, len, 0.28f, 0.6f);
        if (sch == 2) { note_on(I_BRASS, note - 12, len, 0.5f, 0.35f); note_on(I_FLUTE, h, len, 0.4f, 0.65f); }
        break;
    case ST_CHIP:
        if (sch < 0) { chip_on(CH_PULSE1, 3, I_SQ50, note, len - 1, 0.6f, 0.5f); break; }
        chip_on(CH_PULSE1, 3, sch == 1 ? I_SQ50 : I_SQ25, note + (sch == 2 ? 12 : 0), len - 1, hum(0.9f), 0.5f);
        if (sch == 1) chip_on(CH_PULSE2, 2, I_SQ25, h, len - 1, 0.4f, 0.65f);
        break;
    case ST_16BIT:
        if (sch < 0) { note_on(I_EPIANO, note, len, 0.7f, 0.5f); break; }
        if (sch == 1) { note_on(I_FLUTE, note + 12, len, hum(0.8f), 0.5f); note_on(I_SAW, note, len, 0.35f, 0.6f); }
        else { note_on(I_BRASS, note, len, hum(0.9f), 0.5f); if (sch == 2) note_on(I_BRASS, h, len, 0.5f, 0.3f); }
        break;
    case ST_80S:
        if (sch < 0) { note_on(I_BELL, note, len, 0.6f, 0.5f); break; }
        note_on((S->flavor & 3) == 1 ? I_BRASS : I_SAW, note, len, hum(0.9f), 0.45f);
        if (sch >= 1) note_on(I_BELL, note + 12, len, 0.3f, 0.6f);
        if (sch == 2) note_on(I_SAW, harm_above(c, note), len, 0.4f, 0.7f);
        break;
    case ST_CNY:
        if (sch < 0) { note_on(I_PLUCK, note, len, 0.7f, 0.5f); break; }
        if (sch != 1) { note_on(I_FLUTE, note, len, hum(0.85f), 0.45f); note_on(I_PLUCK, note - 12, len, 0.35f, 0.65f); }
        if (sch >= 1) note_on(I_ERHU, note - (sch == 2 ? 12 : 0), len, hum(0.8f), 0.55f);
        break;
    case ST_TEAHOUSE:           /* a dizi over a guzheng: breathy on top, plucked underneath */
        if (sch < 0) { note_on(I_PLUCK, note, len, 0.7f, 0.5f); break; }
        note_on(I_FLUTE, note, len, hum(0.85f), 0.5f);
        if (sch >= 1) note_on(I_PLUCK, note - 12, len, 0.3f, 0.65f);
        if (sch == 2) note_on(I_PAD, note - 12, len, 0.2f, 0.5f);
        break;
    case ST_LOUNGE:
        /* a hotel lounge trio, not the Chinese New Year band: vibraphone, flute and the
           keyboard's "saxophone" take the tune; the erhu stays on tape 4 */
        if (sch < 0) { note_on(I_VIBES, note + 12, len, 0.6f, 0.5f); break; }
        if (sch == 1) {                      /* flute over electric piano */
            note_on(I_FLUTE, note + 12, len, hum(0.75f), 0.55f);
            note_on(I_EPIANO, note, len, 0.45f, 0.35f);
        } else {
            note_on(sch == 2 ? I_CLAR : I_VIBES, note + 12, len, hum(0.85f), 0.5f);    /* last verse: the "sax" preset */
            if (sch == 2) note_on(I_FLUTE, h + 12, len, 0.4f, 0.65f);
        }
        break;
    case ST_SWING:
        if (sch < 0) { note_on(I_EPIANO, note, len, 0.7f, 0.5f); break; }
        if (sch == 0) { note_on(I_VIBES, note, len, hum(0.85f), 0.55f); break; }
        note_on(I_CLAR, note, len, hum(0.85f), 0.45f);
        if (sch == 2) note_on(I_VIBES, h, len, 0.5f, 0.65f);
        break;
    case ST_ROCK:
        if (sch < 0) { note_on(I_PLUCK, note, len, 0.8f, 0.5f); break; }
        note_on(I_DIST, note, len, hum(0.85f), 0.4f);
        if (sch >= 1) note_on(I_DIST, h, len, 0.5f, 0.65f);         /* twin guitars */
        if (sch == 2) note_on(I_DIST, note + 12, len, 0.3f, 0.5f);
        break;
    }
}

/* a song's own hook, looping under the tune */
static void play_riff(int note, int len, int sch)
{
    float q = sch < 0 ? 1.25f : 1.0f;        /* the hook carries the introduction */
    switch (S->style) {
    case ST_CHIP: chip_on(CH_PULSE2, 2, I_SQ50, note, len - 1, 0.35f * q, 0.3f); break;
    case ST_16BIT: note_on(I_EPIANO, note, len, 0.45f * q, 0.3f); break;
    case ST_80S:
        if ((S->flavor & 3) == 1) { note_on(I_BRASS, note, len, 0.5f * q, 0.3f); note_on(I_BRASS, note - 12, len, 0.35f * q, 0.7f); }
        else if ((S->flavor & 3) == 2) note_on(I_EPIANO, note, len + 1, 0.5f * q, 0.35f);
        else { note_on(I_SEQ, note, len, 0.55f * q, 0.3f); note_on(I_BELL, note, len, 0.15f * q, 0.7f); }
        break;
    case ST_ROCK: note_on(I_DIST, note, len, 0.5f * q, 0.3f); note_on(I_DIST, note + 7, len, 0.3f * q, 0.7f); break;
    case ST_SWING: note_on(I_EPIANO, note, len, 0.4f * q, 0.3f); break;
    case ST_LOUNGE: note_on(I_VIBES, note, len, 0.35f * q, 0.3f); break;
    default: note_on(I_PLUCK, note, len, 0.45f * q, 0.3f); break;
    }
}

/* the band behind the tune.  light = introduction (no drum kit), fill = last beat before a new phrase */
static void backing(int t, int inbar, int bar16, const Chord *c, int chord_start, int sch, int light, int fill, int newsec)
{
    int three = bar16 == 12, sub = inbar & 3, dense = sch >= 1, fk = inbar - (bar16 - 4);
    int tr = ((S->transpose % 12) + 12) % 12 + kshift;
    if (S->bpm >= 200 && (inbar & 1)) return;     /* very fast tunes: nothing on the off sixteenths */
#define P(p4, p3) (pat(three ? (p3) : (p4), inbar) == 'x')
    switch (S->style) {
    case ST_WALTZBELL: {     /* strings, harp, sleigh bells */
        static const int arp4[8] = {0, 1, 2, 3, 2, 3, 2, 1}, arp3[6] = {0, 1, 2, 3, 2, 1};
        if (chord_start) chord3(I_PAD, ctone(c, 0, 48), ctone(c, 1, 48), ctone(c, 2, 48), c->len, 0.8f);
        if ((inbar & 1) == 0 && (dense || sub == 0)) {
            int k = three ? arp3[(inbar >> 1) % 6] : arp4[(inbar >> 1) & 7];
            note_on(I_PLUCK, ctone(c, k, 60), 3, hum(0.36f), 0.3f + 0.4f * ((inbar >> 1) & 1));
        }
        if (inbar == 0) note_on(I_UPR, ctone(c, 0, 36), 6, 0.8f, 0.5f);
        if (!three && inbar == 8) note_on(I_UPR, ctone(c, 2, 36), 6, 0.65f, 0.5f);
        if (sub == 0 || (dense && (inbar & 1) == 0)) note_on(I_SLEIGH, -1, 1, sub == 0 ? 0.6f : 0.35f, 0.6f);
        if (light) break;
        if (inbar == 0) note_on(I_KICK, -1, 1, 0.3f, 0.5f);
        if (fill) note_on(I_BELL, ctone(c, fk, 72), 2, 0.3f, 0.3f + 0.1f * fk);
        if (newsec && sch == 2) note_on(I_CRASH, -1, 1, 0.35f, 0.5f);
        break; }
    case ST_CHIP: {
        static const int arp[4] = {0, 1, 2, 3};
        chip_on(CH_PULSE2, 1, I_SEQ, ctone(c, arp[sub], 60), 1, dense ? 0.5f : 0.4f, 0.65f);
        if ((inbar & 1) == 0)
            chip_on(CH_TRI, 2, I_TRI, dense ? ctone(c, 0, 36) + ((inbar >> 1) & 1) * 12 : ctone(c, (inbar & 4) ? 2 : 0, 36), 2, 0.7f, 0.4f);
        if (light) break;
        if (fill) { chip_on(CH_NOISE, 3, I_CHIPN, -1, 1, 0.4f + 0.15f * fk, 0.5f); break; }
        if (P("x...x...x...x...", "x...........")) chip_on(CH_TRI, 3, I_TOM, 40, 1, 0.9f, 0.5f);
        if (P("....x.......x...", "....x...x...")) chip_on(CH_NOISE, 3, I_CHIPN, -1, 1, 0.8f, 0.5f);
        if (dense) chip_on(CH_NOISE, 1, I_HAT, -1, 1, (inbar & 1) ? 0.45f : 0.25f, 0.5f);
        else if (inbar & 1) chip_on(CH_NOISE, 1, I_HAT, -1, 1, 0.4f, 0.5f);
        break; }
    case ST_16BIT: {
        int ch = pat(three ? "0.....5...0." : "0..0..8.0.5...8.", inbar);
        if (chord_start) chord3(I_PAD, ctone(c, 0, 48), ctone(c, 1, 48), ctone(c, 2, 48), c->len, 0.55f);
        if (P("x..x..x...x.x...", "....x...x..."))
            chord3(I_EPIANO, ctone(c, 0, 60), ctone(c, 1, 60), ctone(c, 2, 60), 2, hum(0.4f));
        if (ch != '.') note_on(I_FMBASS, ch == '5' ? ctone(c, 2, 36) : ctone(c, 0, 36) + (ch == '8' ? 12 : 0), 2, 0.85f, 0.5f);
        if (light) { if (sub == 0) note_on(I_HAT, -1, 1, 0.4f, 0.55f); break; }
        if (newsec) note_on(I_CRASH, -1, 1, 0.7f, 0.45f);
        if (fill) { static const int tm[4] = {57, 55, 50, 45}; note_on(I_TOM, tm[fk], 2, 0.7f + 0.08f * fk, 0.3f + 0.13f * fk); break; }
        if (P("x.......x.x.....", "x.........x.")) note_on(I_KICK, -1, 1, 0.85f, 0.5f);
        if (P("....x.......x...", "....x...x...")) { note_on(I_SNARE, -1, 1, 0.75f, 0.5f); if (sch == 2) note_on(I_CLAP, -1, 1, 0.5f, 0.5f); }
        if (P("..............x.", "..........x.")) note_on(I_OHAT, -1, 2, 0.5f, 0.6f);
        else if (dense || (inbar & 1) == 0) note_on(I_HAT, -1, 1, (inbar & 1) ? 0.35f : 0.65f, 0.6f);
        break; }
    case ST_80S: {
        static const int seq[8] = {0, 2, 1, 3, 2, 1, 3, 2};
        if (chord_start) chord3(I_PAD, ctone(c, 0, 60), ctone(c, 1, 60), ctone(c, 2, 60), c->len, 0.7f);
        if (P("..x...x...x...x.", "....x...x..."))
            chord3(I_EPIANO, ctone(c, 0, 60), ctone(c, 1, 60), ctone(c, 2, 60), 2, hum(0.4f));
        if (light) { if (sub == 0) { note_on(I_FMBASS, ctone(c, 0, 36), 3, 0.7f, 0.5f); note_on(I_HAT, -1, 1, 0.4f, 0.6f); } break; }
        if (dense) note_on(I_SEQ, ctone(c, seq[inbar & 7], 72), 1, 0.3f, (inbar & 1) ? 0.75f : 0.25f);
        if ((inbar & 1) == 0) note_on(I_FMBASS, ctone(c, 0, 36) + (((inbar >> 1) & 1) ? 12 : 0), 2, 0.8f, 0.5f);
        if (newsec) note_on(I_CRASH, -1, 1, 0.8f, 0.45f);
        if (fill) { static const int tm[4] = {60, 57, 52, 47}; note_on(I_TOM, tm[fk], 2, 0.9f, 0.25f + 0.17f * fk); break; }
        if ((S->flavor & 3) == 2) {             /* power ballad: half-time, huge snare */
            if (P("x.....x...x.....", "x...........")) note_on(I_KICK, -1, 1, 1.0f, 0.5f);
            if (P("........x.......", "........x...")) { note_on(I_GSNARE, -1, 3, 1.0f, 0.5f); note_on(I_CLAP, -1, 1, 0.4f, 0.5f); }
            if ((inbar & 1) == 0) note_on(I_HAT, -1, 1, sub ? 0.3f : 0.5f, 0.6f);
            break;
        }
        if (three ? inbar == 0 : sub == 0) note_on(I_KICK, -1, 1, 1.0f, 0.5f);
        if (P("....x.......x...", "........x...")) { note_on(I_GSNARE, -1, 2, 1.0f, 0.5f); if (dense) note_on(I_CLAP, -1, 1, 0.45f, 0.5f); }
        if (dense && sub == 2) note_on(I_OHAT, -1, 1, 0.4f, 0.6f);
        else note_on(I_HAT, -1, 1, (inbar & 1) ? 0.3f : 0.55f, 0.6f);
        break; }
    case ST_TEAHOUSE: {         /* the guzheng ripples under it, and nothing at all is struck */
        static const int rip[4] = {0, 4, 7, 11};
        if ((inbar & 1) == 0)
            note_on(I_PLUCK, ctone(c, (inbar >> 1) % 3, 60), 3, hum(0.42f), 0.25f + 0.5f * (((inbar >> 1) & 1)));
        if (inbar == 0) {
            note_on(I_SINEB, ctone(c, 0, 36), 8, 0.5f, 0.5f);
            if (!light) note_on(I_PAD, ctone(c, 0, 48), bar16, 0.18f, 0.5f);
        }
        if (!light && (inbar & 3) == 1) note_on(I_PLUCK, 72 + tr + rip[(t / 2) & 3], 3, 0.22f, 0.7f);
        break; }
    case ST_CNY: {
        static const int run[8] = {0, 2, 4, 7, 9, 12, 14, 16};
        int ph = t % (bar16 * 4);
        if ((inbar & 1) == 0) note_on(I_PLUCK, ctone(c, (inbar >> 1) % 3, 60), 2, hum(0.45f), 0.3f + 0.4f * ((inbar >> 1) & 1));
        if (inbar == 0) note_on(I_SINEB, ctone(c, 0, 36), 6, 0.55f, 0.5f);
        if (!three && inbar == 8) note_on(I_SINEB, ctone(c, 2, 36), 6, 0.45f, 0.5f);
        if (ph < 8 && !light) note_on(I_PLUCK, 72 + tr + run[ph], 4, 0.3f, 0.2f + 0.08f * ph);
        if (light) { if (sub == 0) note_on(I_WOOD, 84, 1, 0.5f, 0.7f); break; }
        if (t % (bar16 * 8) == 0) note_on(I_GONG, 43, 16, 0.8f, 0.5f);
        if (fill) { note_on(I_TOM, (fk & 1) ? 48 : 41, 2, 0.6f + 0.12f * fk, 0.4f); break; }
        if (P(dense ? "x..x..x.x.x.x.x." : "x.....x.x...x...", dense ? "x...x.x.x.x." : "x.....x.x...")) note_on(I_TOM, 41, 2, 0.6f, 0.4f);
        if (P("....x.......x...", "....x...x...")) note_on(I_OHAT, -1, 1, 0.5f, 0.6f);
        if (sub == 2) note_on(I_WOOD, 84, 1, 0.5f, 0.7f);
        break; }
    case ST_LOUNGE: {
        /* 1991 keyboard preset bank: soft string pad with an added sixth, bossa-ish bass, rim and shaker */
        static const int run[8] = {0, 2, 4, 7, 9, 12, 14, 16};
        int ph = t % (bar16 * 4);
        if (chord_start) {
            chord3(I_PAD, ctone(c, 0, 60), ctone(c, 1, 60), ctone(c, 2, 60), c->len, 0.75f);
            note_on(I_EPIANO, c->root + 60 + (c->type == 1 ? 10 : 9), c->len, 0.3f, 0.7f);
        }
        if (P("x..x..x.x..x..x.", "x.....x..x.."))
            note_on(I_SINEB, ctone(c, (inbar % 6 == 3) ? 2 : 0, 36), 2, 0.55f, 0.5f);
        if (ph < 8) note_on(I_PLUCK, 72 + tr + run[ph], 4, 0.28f, 0.2f + 0.08f * ph);      /* harp run into each phrase */
        if (sub == 2) note_on(I_PLUCK, ctone(c, (inbar >> 2) % 3, 60), 2, 0.3f, 0.75f);
        note_on(I_HAT, -1, 1, (inbar & 1) ? 0.22f : 0.35f, 0.7f);
        if (light) break;
        if (P("x.....x.x.......", "x.........x.")) note_on(I_KICK, -1, 1, 0.45f, 0.5f);
        if (P("....x.......x...", "....x...x...")) note_on(I_WOOD, 91, 1, 0.45f, 0.4f);
        /* maximum cheese: wind chimes into every section, a drum-machine "fill" before each key change */
        if (t % (bar16 * 8) < 6) { int k = t % (bar16 * 8); note_on(I_BELL, 103 - 2 * k - (k > 2), 2, 0.16f, 0.2f + 0.12f * k); }
        if (fill) note_on(I_TOM, 60 - 4 * fk, 2, 0.5f, 0.3f + 0.13f * fk);
        if (t >= song_ticks - 2 && sub == 2) note_on(I_CLAP, -1, 1, 0.5f, 0.5f);
        break; }
    case ST_SWING: {
        int third = c->root + (c->type == 1 ? 3 : 4), sev = c->root + (c->type == 0 ? 9 : 10);
        if (sub == 0) {      /* walking bass, stepping into the next chord */
            int beat = inbar >> 2, nb = bar16 >> 2, n;
            const Chord *nx = chord_at((t - inbar + bar16) % song_ticks);
            if (beat == 0) n = ctone(c, 0, 36);
            else if (beat == nb - 1 && nx) n = ctone(nx, 0, 36) + (((t / bar16) & 1) ? 1 : -1);
            else n = ctone(c, beat == 1 ? 1 : 2, 36);
            note_on(I_UPR, n, 3, hum(0.7f), 0.45f);
        }
        if (P("x.....x.........", "x.....x.....") || (dense && P("..............x.", "..........x."))) {
            chord3(I_EPIANO, 48 + third + kshift, 48 + sev + kshift, 62 + c->root + kshift, 2, hum(0.32f));   /* rootless piano voicing */
        }
        if (light) { if (P("....x.......x...", "....x...x...")) note_on(I_HAT, -1, 1, 0.5f, 0.6f); break; }
        if (newsec) note_on(I_CRASH, -1, 1, 0.35f, 0.4f);
        if (P("x...x.x.x...x.x.", "x...x.x.x.x.")) note_on(I_RIDE, -1, 1, hum(0.8f), 0.65f);
        if (P("....x.......x...", "....x...x...")) note_on(I_HAT, -1, 1, 0.55f, 0.6f);
        if (inbar == 0) note_on(I_KICK, -1, 1, 0.25f, 0.5f);
        if (fill) { if (fk != 1) note_on(I_SNARE, -1, 1, 0.4f + 0.12f * fk, 0.5f); }
        else if (dense && P("..............x.", "..........x.")) note_on(I_SNARE, -1, 1, 0.22f, 0.5f);
        break; }
    case ST_ROCK: {
        int root = 40 + ((c->root + kshift + 8) % 12);          /* E2 and up */
        /* a song's own feel (flavor & 3): 0 straight eights, 1 shuffle boogie (the fifth rocks up
           to the sixth), 2 half-time stomp, 3 gallop (an eighth and two sixteenths, double kick) */
        int fl = S->flavor & 3, up = (fl == 1 && ((inbar >> 2) & 1)) ? 9 : 7;
        if (light) {         /* clean guitar picks the chord before the band comes in */
            if ((inbar & 1) == 0) note_on(I_PLUCK, ctone(c, (inbar >> 1) % 3, 52), 3, hum(0.6f), 0.4f);
            if (inbar == 0) note_on(I_FMBASS, root - 12, 6, 0.7f, 0.5f);
            if (sub == 0) note_on(I_HAT, -1, 1, 0.5f, 0.6f);
            break;
        }
        if ((inbar & 1) == 0) {
            if (chord_start || P(fl == 2 ? "x.........x....." : "x.....x...x.....", "x.....x.....")) {
                note_on(I_DIST, root, fl == 2 ? 6 : 3, 0.5f, 0.25f); note_on(I_DIST, root + up, fl == 2 ? 6 : 3, 0.45f, 0.75f);
                note_on(I_DIST, root + 12, 3, 0.3f, 0.5f);
            } else {         /* palm-muted chug */
                note_on(I_MUTE, root, 1, hum(0.55f), 0.3f); note_on(I_MUTE, root + up, 1, hum(0.45f), 0.7f);
            }
            note_on(I_FMBASS, root - 12, 2, 0.6f, 0.5f);
        } else if (fl == 3 && sub == 3) {      /* the gallop's second sixteenth */
            note_on(I_MUTE, root, 1, hum(0.45f), 0.3f); note_on(I_MUTE, root + 7, 1, hum(0.38f), 0.7f);
        }
        if (newsec) note_on(I_CRASH, -1, 1, 0.9f, 0.4f);
        if (fill) {
            static const int tm[4] = {55, 52, 48, 43};
            note_on(I_TOM, tm[fk], 2, 0.9f, 0.3f + 0.13f * fk);
            if (sch == 2 || fk == 0) note_on(I_KICK, -1, 1, 0.9f, 0.5f);
            break;
        }
        if (P(fl == 2 ? "x.....x...x....." : fl == 3 ? "x.xxx.xxx.xxx.xx" : dense ? "x.....x.x.x....." : "x.......x.x.....", "x.........x."))
            note_on(I_KICK, -1, 1, fl == 3 && sub ? 0.7f : 1.0f, 0.5f);
        if (P(fl == 2 ? "........x......." : "....x.......x...", "......x.....")) note_on(I_SNARE, -1, 1, 1.0f, 0.5f);
        if (dense) { if (sub == 0) note_on(I_OHAT, -1, 1, 0.45f, 0.6f); else if (sub == 2) note_on(I_HAT, -1, 1, 0.5f, 0.6f); }
        else if ((inbar & 1) == 0) note_on(I_HAT, -1, 1, 0.6f, 0.6f);
        break; }
    }
#undef P
}

/* the last chord, held, with a little flourish */
static void ending(int to, int bar16, int sch)
{
    const Chord *c = chord_at(song_ticks - 1);
    int st = S->style, i;
    if (!c) return;
    if (to == 0) {
        if (st != ST_CHIP) chord3(I_PAD, ctone(c, 0, 48), ctone(c, 1, 48), ctone(c, 2, 48), bar16, 0.7f);
        note_on(st == ST_CHIP ? I_TRI : st == ST_SWING || st == ST_WALTZBELL ? I_UPR : st == ST_CNY || st == ST_LOUNGE || st == ST_TEAHOUSE ? I_SINEB : I_FMBASS,
                ctone(c, 0, 36), bar16, 0.9f, 0.5f);
        if (nmel) play_lead(c, mel[nmel - 1].note + kshift, bar16, sch);
        switch (st) {
        case ST_WALTZBELL: for (i = 0; i < 3; i++) note_on(I_BELL, ctone(c, i, 72), bar16, 0.4f, 0.3f + 0.2f * i); break;
        case ST_CHIP: note_on(I_CHIPN, -1, 1, 0.8f, 0.5f); break;
        case ST_16BIT: case ST_80S: note_on(I_KICK, -1, 1, 1.0f, 0.5f); note_on(I_CRASH, -1, 1, 0.8f, 0.45f); break;
        case ST_ROCK: {
            int root = 40 + ((c->root + kshift + 8) % 12);
            note_on(I_KICK, -1, 1, 1.0f, 0.5f); note_on(I_CRASH, -1, 1, 0.9f, 0.45f);
            note_on(I_DIST, root, bar16, 0.55f, 0.25f); note_on(I_DIST, root + 7, bar16, 0.5f, 0.75f); note_on(I_DIST, root + 12, bar16, 0.35f, 0.5f);
            break; }
        case ST_CNY: note_on(I_GONG, 43, 16, 0.9f, 0.5f); note_on(I_TOM, 41, 2, 0.9f, 0.4f); break;
        case ST_TEAHOUSE: note_on(I_GONG, 43, 16, 0.45f, 0.5f); break;   /* one soft gong, no drum */
        case ST_SWING: note_on(I_CRASH, -1, 1, 0.35f, 0.4f); note_on(I_KICK, -1, 1, 0.3f, 0.5f); break;
        }
    }
    if (st == ST_LOUNGE) {               /* ...cha-cha-cha */
        if (to == 4 || to == 6 || to == 8) {
            chord3(I_EPIANO, ctone(c, 0, 60), ctone(c, 1, 60), ctone(c, 2, 60), 1, 0.6f);
            note_on(I_WOOD, 91, 1, 0.6f, 0.4f); note_on(I_KICK, -1, 1, 0.5f, 0.5f);
        }
        if (to == 10) note_on(I_GONG, 43, 6, 0.5f, 0.5f);
    }
    if (to < 8 && st != ST_ROCK) {       /* a run up the chord */
        int gi = st == ST_CHIP || st == ST_80S ? I_SEQ : st == ST_SWING ? I_VIBES : st == ST_16BIT ? I_EPIANO : I_PLUCK;
        note_on(gi, ctone(c, to, 60), 6, 0.3f + 0.03f * to, 0.2f + 0.08f * to);
    }
    if (st == ST_WALTZBELL && (to & 1) == 0) note_on(I_SLEIGH, -1, 1, 0.6f - 0.03f * to, 0.6f);
}

static void on_tick(int tk)
{
    int bar16 = S->bar8 * 2, t, inbar, i, pass = 0, sch, light = 0, fill, body = song_ticks * body_reps;
    const Chord *c;

    if (S->style == ST_TALK) {            /* a quiet pad under the voice */
        t = tk % song_ticks;
        c = chord_at(t);
        if (t == 0 && tk > 0) loop_count++;
        if (!c) return;
        if (c->start == t) chord3(I_PAD, ctone(c, 0, 48), ctone(c, 1, 48), ctone(c, 2, 48), c->len, 0.6f);
        if (!talk_live && t == 2 && loop_count == 0 && talk_cur >= 0 && seg_pcm[talk_cur]) voice_pcm(seg_pcm[talk_cur], seg_len[talk_cur]);
        return;
    }
    /* which verse, and how full the band is */
    if (tk < intro_ticks) { t = song_ticks - intro_ticks + tk; sch = -1; light = t < song_ticks - 4; }
    else {
        int k = tk - intro_ticks;
        if (k >= body) k = body - 1;
        t = k % song_ticks; pass = k / song_ticks;
        if (body_reps == 1) sch = t < song_ticks / 2 ? 0 : 1;
        else sch = pass == 0 ? 0 : (pass == body_reps - 1 && body_reps > 2) ? 2 : 1;
    }
    loop_count = pass;
    kshift = (sch == 2 && (S->style == ST_80S || S->style == ST_ROCK)) ? 2 : 0;    /* last verse up a tone */
    if (S->style == ST_LOUNGE) kshift = pass;                                       /* every verse up a semitone, shamelessly */
    if (tk >= intro_ticks + body) { ending(tk - intro_ticks - body, bar16, sch); return; }

    inbar = t % bar16;
    c = chord_at(t);
    for (i = 0; i < nrif; i++)
        if (rif[i].start == t % rif_ticks) play_riff(rif[i].note + kshift, rif[i].len, sch);
    if ((S->flavor & 16) && sch >= 0 && S->style != ST_WALTZBELL && ((inbar & 3) == 0 || (sch >= 1 && (inbar & 1) == 0)))
        note_on(I_SLEIGH, -1, 1, (inbar & 3) == 0 ? 0.55f : 0.3f, 0.65f);
    for (i = 0; i < nmel; i++) {
        if (sch < 0 && nrif) break;           /* a song with a hook opens on the hook alone */
        if (mel[i].start == t) play_lead(c, mel[i].note + kshift, mel[i].len, sch);
        /* chip echo: the tune again, an eighth late and quiet */
        if (S->style == ST_CHIP && sch != 1 && sch >= 0 && mel[i].start + 2 == t)
            note_on(I_SQ50, mel[i].note + (sch == 2 ? 12 : 0), mel[i].len - 1, 0.22f, 0.7f);
        /* yangqin tremolo on long notes */
        if ((S->style == ST_CNY || S->style == ST_TEAHOUSE) && sch >= 1 && mel[i].len >= 6 && t > mel[i].start && t < mel[i].start + mel[i].len)
            note_on(I_PLUCK, mel[i].note, 1, 0.26f, 0.6f);
    }
    if (!c) return;
    fill = !light && (tk < intro_ticks || (t / bar16) % 4 == 3) && inbar >= bar16 - 4;
    backing(t, inbar, bar16, c, c->start == t || tk == 0, sch, light, fill, tk >= intro_ticks && t % (bar16 * 8) == 0);
}

static int tempo_override = 0;
static void compute_tick_len(void)
{
    float beat = rate_hz * 60.0f / (tempo_override ? tempo_override : S->bpm);
    float f = 0.5f + S->swing / 6.0f;
    tick_len[0] = tick_len[1] = beat * f / 2;
    tick_len[2] = tick_len[3] = beat * (1 - f) / 2;
}

/* ---- side playlist ---- */
typedef struct { int tune, reps, bpm, transpose; double start, dur, one, extra, gap, lead; } Entry;
static Entry ent_[64];
static int nent = 0, cur_ent = 0, in_gap = 0, ended = 0, cur_side = 0;
static double entry_pcm_time;
static long gap_left = 0;
static double side_len = 1;
static const double GAP = 3.0;

static void talk_build(int k)
{
    int i, n = 0, total = 0, pos = 0;
    if (seg_pcm[k]) return;
    for (i = 0; talk_seg[k][i] >= 0; i++) {
        int ph = talk_seg[k][i];
        if (!phrase_pcm[ph]) phrase_len[ph] = speech_say(talk_phrases[ph], &phrase_pcm[ph], rate_hz);
        total += phrase_len[ph] + rate_hz * 7 / 10;
        n++;
    }
    seg_pcm[k] = calloc(total + 1, sizeof(short));
    for (i = 0; talk_seg[k][i] >= 0; i++) {
        int ph = talk_seg[k][i];
        memcpy(seg_pcm[k] + pos, phrase_pcm[ph], phrase_len[ph] * sizeof(short));
        pos += phrase_len[ph] + rate_hz * 7 / 10;
    }
    seg_len[k] = total;
    (void)n;
}

static int in_gap_flag(void);
/* ---- live SBTALKER script ---- */
#define MAXSENT 64
static char *talk_script = NULL;
static char *talk_sent[10][MAXSENT];
static unsigned char talk_aside[10][MAXSENT];
static const char *talk_now = NULL;
static int talk_now_aside = 0, talk_now_len = 0;
static int talk_nsent[10];
static int talk_idx = 0, talk_done = 0;
static double talk_next = 0;
static short *talk_pcm[2];
static int talk_buf = 0;
static Voice *talk_voice = NULL;

void music_talk_script(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *p, *line;
    int sec = -1;
    if (f) {                        /* a script file next to the program wins */
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        talk_script = malloc(n + 2);
        fread(talk_script, 1, n, f); talk_script[n] = 0;
        fclose(f);
    } else {                        /* otherwise the one packed in XMAS.DAT */
        const Asset *a = dat_find("talktxt");
        if (!a || !a->pix) return;
        n = a->w * a->h;
        talk_script = malloc(n + 2);
        memcpy(talk_script, a->pix, n); talk_script[n] = 0;
    }
    for (p = talk_script; *p; ) {
        line = p;
        while (*p && *p != '\n') p++;
        if (*p) *p++ = 0;
        if (line[0] && line[strlen(line) - 1] == '\r') line[strlen(line) - 1] = 0;
        if (line[0] == '#' || !line[0]) continue;
        if (line[0] == '=' && (line[1] == 'A' || line[1] == 'B')) { sec = (line[1] - 'A') * 5 + line[2] - '1'; continue; }
        if (sec < 0 || sec > 9) continue;
        {   /* ~ marks the computer interrupting himself */
            int aside = 0;
            if (line[0] == '~') { aside = 1; line++; }
        /* split into sentences */
        while (*line) {
            char *e = line;
            while (*e == ' ') e++;
            line = e;
            while (*e && !((*e == '.' || *e == '!' || *e == '?') && (e[1] == ' ' || !e[1]))) e++;
            if (*e) { e++; if (*e) *e++ = 0; }
            while (*line && talk_nsent[sec] < MAXSENT) {
                /* SBTALKER's buffer holds about 7.7 s (some 105 letters): cut longer sentences at the comma nearest the middle */
                int len = (int)strlen(line), mid = len / 2, best = -1, k;
                if (len > 100)
                    for (k = 20; k < len - 20; k++)
                        if ((line[k] == ',' || line[k] == ';' || line[k] == ':') && line[k + 1] == ' ' && (best < 0 || abs(k - mid) < abs(best - mid))) best = k;
                talk_aside[sec][talk_nsent[sec]] = (unsigned char)aside; talk_sent[sec][talk_nsent[sec]++] = line;
                if (best < 0) break;
                line[best + 1] = 0; line += best + 2;
            }
            line = e;
        }
        }
    }
}

static double talk_estimate(int k)
{
    int i; double d = 2;
    for (i = 0; i < talk_nsent[k]; i++) d += strlen(talk_sent[k][i]) * 0.066 + 0.5;
    return d;
}

/* called from the main loop: speak the next sentence when the last one is done */
/* for the CRT: current sentence, how far it has been spoken (0..1), loudness */
int music_talk_status(const char **text, float *progress, float *level, int *aside)
{
    int k, n = 0;
    float a = 0;
    if (!talk_live || !talk_now || !playing) return 0;
    *text = talk_now; *aside = talk_now_aside;
    if (talk_voice && talk_voice->active && talk_voice->pcm == talk_pcm[talk_buf] && talk_now_len) {
        int p = (int)talk_voice->pcm_pos;
        *progress = (float)p / talk_now_len;
        for (k = p; k < p + 600 && k < talk_now_len; k += 3) { a += fabsf(talk_voice->pcm[k]); n++; }
        *level = n ? a / n / 9000.0f : 0;
        if (*level > 1) *level = 1;
    } else { *progress = 1; *level = 0; }
    return 1;
}

void music_talk_service(void)
{
    double now;
    if (!talk_live || !playing || in_gap_flag() || talk_done) return;
    now = tick / 4.0;
    if (talk_voice && talk_voice->active && talk_voice->pcm == talk_pcm[talk_buf]) return;
    if (now < talk_next) return;
    if (talk_idx >= talk_nsent[talk_cur]) { talk_done = 1; return; }
    {
        int len = 0;
        short *pcm;
        talk_now = talk_sent[talk_cur][talk_idx];
        talk_now_aside = talk_aside[talk_cur][talk_idx];
        sb_prefill();              /* synthesis blocks for a moment: keep the sound going meanwhile */
        pcm = talker_say(talk_sent[talk_cur][talk_idx++], rate_hz, &len);
        talk_now_len = len;
        talk_buf ^= 1;
        free(talk_pcm[talk_buf]);
        talk_pcm[talk_buf] = pcm;
        if (pcm && len) { talk_voice = voice_pcm(pcm, len); talk_next = now + (double)len / rate_hz + 0.45; }
        else talk_next = now + 0.3;
    }
}

/* parse one playlist entry into mel/chd and set up the current song */
static void load_entry(const Entry *e)
{
    int i, sum = 0;
    const char *melody, *chords = NULL, *riff = NULL;
    int key = 0, minor = 0, bar8 = 8, flavor = 0;
    talk_live = 0; talk_done = 0; talk_voice = NULL;
    if (e->tune >= FMT) {                   /* an FM tune: this entry only keeps time */
        talk_cur = -1; melody = "R:32"; chords = "C:32";
        if (e->tune >= MODT) {              /* a gift tune: the module player takes over */
            const Asset *ma = music_asset(mdt_[e->tune - MODT].asset);
            const unsigned char *md = title_on ? NULL : song_data(ma);
            if (md) { mod_open(md, (long)ma->w * ma->h, rate_hz > 0 ? rate_hz : 22050); mod_limit(goemon_fanfare(e->tune)||game_round?0:mdt_[e->tune - MODT].secs); mod_gain(mdt_[e->tune - MODT].gain / 100.0f);if(e->lead>0)mod_seek(e->lead); }
        }
    } else if (e->tune >= 200 && talker_available() && talk_nsent[e->tune - 200]) {
        talk_cur = e->tune - 200; talk_live = 1; talk_idx = 0; talk_next = 1.0;
        melody = "R:32"; chords = "C:32 Am:32 F:32 G:32";
    } else if (e->tune >= 200) {
        static char rbuf[32];
        talk_cur = e->tune - 200;
        talk_build(talk_cur);
        sprintf(rbuf, "R:%d", (((int)((double)seg_len[talk_cur] / rate_hz * 2) + 3) / 16 * 16 + 16) * 2);
        melody = rbuf; chords = "C:32 Am:32 F:32 G:32 C:32 Am:32 F:32 G:32 C:32 Am:32 F:32 G:32 C:32 Am:32 F:32 G:32";
    } else if (e->tune >= 100) {
        talk_cur = -1; melody = gen_penta(e->tune);
    } else {
        talk_cur = -1; melody = tunes[e->tune].melody; chords = tunes[e->tune].chords;
        key = tunes[e->tune].key; minor = tunes[e->tune].minor; bar8 = tunes[e->tune].bar8;
        riff = tunes[e->tune].riff; flavor = tunes[e->tune].flavor;
    }
    cur_song.bpm = e->bpm; cur_song.bar8 = bar8; cur_song.swing = tapes[cur].swing;
    if (tapes[cur].style == ST_ROCK && (flavor & 3) == 1) cur_song.swing = 1.0f;      /* a rock shuffle */
    cur_song.style = tapes[cur].style; cur_song.transpose = e->transpose;
    /* flavor bit 32: this song brings its own style with it, whatever tape it is on.  The two
       Restaurant tapes are mixed - lounge records and silk-and-bamboo pieces side by side, the
       way a restaurant's CD changer is - so the style has to follow the song, not the tape. */
    if (flavor & 32) cur_song.style = ST_TEAHOUSE;
    cur_song.melody = melody ? melody : "R:32"; cur_song.chords = chords ? chords : "";
    cur_song.riff = riff; cur_song.flavor = flavor;
    cur_bar8 = bar8;
    parse_song(&cur_song);
    if (!chords) harmonize(key, minor, bar8);
    if (e->tune >= 200) { song_ticks = (int)(e->one * 4 * e->bpm / 60 + 0.5); }      /* as long as the spoken segment */
    if (talk_live) song_ticks = 128;
    body_reps = e->reps;
    intro_ticks = outro_ticks = 0;
    if (e->tune < 200) { intro_ticks = bar8 * 4; outro_ticks = bar8 * 2; }      /* two bars in, one bar out */
    if (intro_ticks > song_ticks) intro_ticks = 0;
    total_ticks = intro_ticks + song_ticks * e->reps + outro_ticks;
    for (i = 0; i < nmel; i++) sum += mel[i].note;
    (void)sum;
    compute_tick_len();
}

static void songs_init(void);
/* The FM tune (index into fmt_) that takes place i (0-4) of a tape side when the music device is
   there, else -1.  For the liner notes: music_side_title() should return fmt_[k].title for k >= 0. */
static int fm_at(int tp, int side, int i)
{
    int k;
    songs_init();
    if (!fm_ready()) return -1;
    for (k = 0; k < nfmt; k++)
        if (fmt_[k].tape == tp && fmt_[k].side == side && fmt_[k].slot == i) return k;
    return -1;
}
static int mod_at(int tp, int side, int i)
{
    int k;
    songs_init();
    for (k = 0; k < nmdt; k++)
        if (mdt_[k].tape == tp && mdt_[k].side == side && mdt_[k].slot == i) return k;
    return -1;
}
/* The secret bonus tape (gift/tunes.txt, its #SECRET lines): found when the bird or the squirrel
   drops it in the living room, and for this session only -- nothing about it goes in XMAS.CFG. */
int music_secret = 0;
int music_tape_used(int tp)
{
    int side, i;
    songs_init();
    if (tp < 0 || tp >= NUM_TAPES) return 0;
    /* The owner, 14 Dec 2026: "all of these songs suck. Lets only use our mod tracker tunes".
       A music tape is its tracker modules and nothing else, so a tape with none is not in the
       rack.  The talking tape is speech, not songs, and stays. */
    if (tp == TALK_TAPE) return 1;
    if (tp == SECRET_TAPE && !music_secret) return 0;   /* hidden until a visitor leaves it in the room */
    for (side = 0; side < 2; side++)
        for (i = 0; i < 5; i++) if (mod_at(tp, side, i) >= 0) return 1;
    return 0;
}
const char *music_fm_title(int tp, int side, int i)
{
    int k = mod_at(tp, side, i);
    if (k >= 0) return mdt_[k].title;
    k = fm_at(tp, side, i);
    return k >= 0 ? fmt_[k].title : NULL;
}

static int import_queue[64],import_queue_n;
static int single_tune = -1;        /* >= 0: the 'side' is just this one song (song-library preview) */
static void build_side(int tp, int side)
{
    int i;
    songs_init();
    double t = 0;
    nent = 0;
    for (i = 0; i < (import_queue_n?import_queue_n:single_tune>=0?1:5); i++) {
        Entry *e = &ent_[nent];
        int tune = import_queue_n?import_queue[i]:single_tune>=0?single_tune:tape_list[tp][side][i], total = 0, n = 0, k;
        if (!import_queue_n && single_tune < 0 && fm_at(tp, side, i) >= 0) tune = FMT + fm_at(tp, side, i);
        if (!import_queue_n && single_tune < 0 && mod_at(tp, side, i) >= 0) tune = MODT + mod_at(tp, side, i);
        /* every music tape holds nothing but tracker modules: a place with none is not a
           silent song, it is simply not there.  (The song book and the FM tunes are still in
           the program for the song-library preview; no tape plays them.) */
        if (!import_queue_n && single_tune < 0 && tp != TALK_TAPE && tune < MODT) continue;
        double one;
        const char *mel_s;
        memset(e, 0, sizeof *e);
        e->tune = tune;e->gap=goemon_fanfare(tune)?0:import_queue_n?0.8:GAP;
        if (tune >= FMT) {
            double secs=tune>=MODT?mdt_[tune-MODT].secs:fmt_[tune-FMT].secs;
            if(goemon_fanfare(tune) && fabs(secs-5.454545)<.05)secs=3.87; /* this SPC conversion has silent padding */
            if(nent && goemon_fanfare(ent_[nent-1].tune) && tune>=MODT && strstr(mdt_[tune-MODT].title,"Theme of Goemon"))e->lead=.36;
            e->bpm=120;e->reps=1;one=secs-e->lead+(goemon_fanfare(tune)?0:FM_TAIL);
        } else if (tune >= 200 && talker_available() && talk_nsent[tune - 200]) {
            e->bpm = 60; e->transpose = 0;
            one = talk_estimate(tune - 200);
            e->reps = 1000;                 /* the pad loops until the last sentence ends */
            e->start = t; e->dur = one; t += one + e->gap; nent++;
            continue;
        } else if (tune >= 200) {
            e->bpm = 60; e->reps = 1; e->transpose = 0;
            talk_build(tune - 200);
            one = ((int)((double)seg_len[tune - 200] / rate_hz * 2) + 3) / 16 * 16 + 16;   /* eighths */
            one = one / 2 * 60.0 / e->bpm;
        } else {
            int base_bpm = tune >= 100 ? (tapes[tp].style == ST_LOUNGE ? 92 : 118) : tunes[tune].bpm;
            mel_s = tune >= 100 ? gen_penta(tune) : tunes[tune].melody;
            if (!mel_s) mel_s = "R:32";
            /* melody length and average pitch */
            {
                const char *p = mel_s;
                int len8 = 0;
                while (*p) {
                    int nn, d;
                    while (*p == ' ') p++;
                    if (!*p) break;
                    nn = parse_note(&p);
                    if (*p == ':') p++;
                    d = (int)strtol(p, (char **)&p, 10);
                    if (nn >= 0) { total += nn; n++; }
                    len8 += d;
                }
                e->bpm = (int)(base_bpm * tapes[tp].tempo);
                one = len8 / 4.0 * 60.0 / e->bpm;
            }
            k = n ? total / n : 72;
            e->transpose = 0;
            while (k + e->transpose < tapes[tp].lead - 6) e->transpose += 12;
            while (k + e->transpose > tapes[tp].lead + 6) e->transpose -= 12;
            e->reps = (int)(52.0 / one + 0.5);
            if (e->reps < 1) e->reps = 1;
            if (e->reps > 4) e->reps = 4;
            /* introduction and final chord: three bars */
            e->extra = 3 * (tune >= 100 ? 8 : tunes[tune].bar8) / 2.0 * 60.0 / e->bpm;
        }
        e->start = t;
        e->one = one;
        e->dur = one * e->reps + e->extra;
        t += e->dur + e->gap;
        nent++;
    }
    /* keep a side at five minutes or less (a live spoken side runs as long as its script) */
    for (i = 0; i < nent; i++) if (ent_[i].reps == 1000) { side_len = t; return; }
    while (t > 300) {
        int longest = 0, has_fm = 0;
        for (i = 0; i < nent; i++) if (ent_[i].tune >= FMT) has_fm = 1;
        if (has_fm) {           /* FM tunes cannot be shortened: take repeats off the longest song that has some */
            longest = -1;
            for (i = 0; i < nent; i++) if (ent_[i].reps > 1 && (longest < 0 || ent_[i].dur > ent_[longest].dur)) longest = i;
            if (longest < 0) break;
        } else {                /* every other side is trimmed exactly as before */
            for (i = 1; i < nent; i++) if (ent_[i].dur > ent_[longest].dur) longest = i;
            if (ent_[longest].reps <= 1) break;
        }
        ent_[longest].reps--;
        ent_[longest].dur = ent_[longest].one * ent_[longest].reps + ent_[longest].extra;
        t = 0;
        for (i = 0; i < nent; i++) { ent_[i].start = t; t += ent_[i].dur + ent_[i].gap; }
    }
    /* still over five minutes (long songs played once): take the tempo up a little.  Not on a
       side that carries tracker modules: they play at their own length (the owner wants them
       whole), the side simply runs long, and a song beside them is not rushed to make up. */
    for (i = 0; i < nent; i++) if (ent_[i].tune >= MODT) { side_len = t; return; }
    if (t > 300) {
        double music = t - GAP * nent, fixed = 0, f;
        for (i = 0; i < nent; i++) if (ent_[i].tune >= 200) fixed += ent_[i].dur;
        f = (music - fixed) / (300 - GAP * nent - fixed);
        if (f > 1.5 || f <= 0) f = 1.5;     /* FM tunes fill most of the side: the rest goes no faster than this and the side runs long */
        t = 0;
        for (i = 0; i < nent; i++) {
            Entry *e = &ent_[i];
            int nb = (int)(e->bpm * f) + 1;
            if (e->tune < 200) { double k = (double)e->bpm / nb; e->one *= k; e->extra *= k; e->dur *= k; e->bpm = nb; }
            e->start = t; t += e->dur + e->gap;
        }
    }
    side_len = t;
}

static int in_gap_flag(void) { return in_gap; }

#if defined(__DJGPP__) || defined(__wasm__)
/* keep the FM driver in step with the tape (called once a frame) */
void music_fm_service(void)
{
    int want = playing && !ended && !in_gap && cur >= 0 && ent_[cur_ent].tune >= FMT && ent_[cur_ent].tune < MODT;
    double pos = 0;
    if (want) fm_select(fmt_[ent_[cur_ent].tune - FMT].asset);
    if (want) pos = (tick - (tick_len[0] > 0 ? sample_in_tick / tick_len[0] : 0)) / 4.0 * 60.0 / ent_[cur_ent].bpm;
    fm_service(want, pos < 0 ? 0 : pos, music_tempo_ratio());
}
#endif

static void start_entry(int i)
{
    cur_ent = i; in_gap = 0;entry_pcm_time=0;
    load_entry(&ent_[i]);
    tick = 0; sample_in_tick = 0; loop_count = 0;
}

void music_load_side(int tp, int side)
{
    memset(v, 0, sizeof v);
    playing = 0; ended = 0; game_round = game_next; game_next = 0; from_queue = import_queue_n > 0;
    cur = tp; cur_side = side;
    if (tp < 0 || tp >= NUM_TAPES) { cur = -1; return; }
    build_side(tp, side);
    /* Nothing is recorded on this side.  ent_[0] still holds the first song of whatever side
       played last, so loading it would quietly play that song again - which is heard as the
       tape starting over instead of moving on.  Leave the side empty and over. */
    if (nent == 0) { memset(&ent_[0], 0, sizeof ent_[0]); cur_ent = 0; in_gap = 0; ended = 1; side_len = 0; return; }
    start_entry(0);
}

/* True when the side in the deck has no song on it at all. */
int music_from_queue(void) { return from_queue; }
int music_side_empty(void) { return cur >= 0 && nent == 0; }

void music_load(int tp) { music_load_side(tp, 0); }
/* song library (used by the standalone player): any song in any tape's style */
void music_load_imports(const int *queue,int n)
{
    int i;if(n<1)return;if(n>64)n=64;
    for(i=0;i<n;i++)import_queue[i]=queue[i];
    import_queue_n=n;music_load_side(0,0);import_queue_n=0;music_play(1);
}
/* Three tracker tunes of the tapes, for the title's screen saver: drawn from a bag that is only filled
   again when every one has been heard.  Returns 0 when the disk has none. */
int music_shuffle(unsigned seed)
{
    static unsigned char bag[2 * MAXFM];
    static int left = 0;
    int q[3], n = 0, k, at;
    songs_init();
    while (n < 3) {
        if (!left) {
            for (k = 0; k < nmdt; k++) if (mdt_[k].tape != -1 && mdt_[k].tape != SECRET_TAPE && !goemon_fanfare(MODT + k)) bag[left++] = (unsigned char)k;      /* -2: a module read from the folder */
            if (fm_ready()) for (k = 0; k < nfmt; k++) if (ram_fm[k]) bag[left++] = (unsigned char)(128 + k);       /* MIDI files from the folder */
        }
        if (!left) return 0;
        at = (int)(seed % left); seed = seed * 1103515245u + 12345u; seed ^= seed >> 15;
        q[n++] = bag[at] >= 128 ? FMT + bag[at] - 128 : MODT + bag[at]; bag[at] = bag[--left];
    }
    music_load_imports(q, n);
    return 1;
}
/* The rescue game's own music: three tunes of the disk by name, whichever of them are there. */
int music_game(int set)
{
    static const char *const all[9][3] = {{"Metroid - Kraid", "Mario Kart - Battle Mode", "Metroid"},
        {"Mario Kart - Main Theme", "Mario Kart - Mario Circuit", "Mario Kart - Donut Plains"},
        {"Mario Kart - Koopa Beach", "Mario Kart - Vanilla Lake", "Mario Kart - Ghost Valley"},
        {"Jingle Bells Remix - 4-Mat", "Christmas '97 - Roger/Victims", "Xmas 1 - Nuke"},
        {"Mario Kart - Ghost Valley", "Mario Kart - Ghost Valley", "Mario Kart - Ghost Valley"},
        {"Mario Kart - Choose Your Driver", "Mario Kart - Choose Your Driver", "Mario Kart - Choose Your Driver"},
        {"Mario Kart - Koopa Beach", "Mario Kart - Koopa Beach", "Mario Kart - Koopa Beach"},
        {"Mario Kart - Vanilla Lake", "Mario Kart - Vanilla Lake", "Mario Kart - Vanilla Lake"},
        {"Mario Kart - Battle Mode", "Mario Kart - Battle Mode", "Mario Kart - Battle Mode"}};
    const char *const *want = all[set];
    int q[3], n = 0, i, k;
    songs_init();
    for (i = 0; i < 3; i++) for (k = 0; k < nmdt; k++) if (mdt_[k].tape != -1 && !strcmp(mdt_[k].title, want[i])) { q[n++] = MODT + k; break; }
    if (!n) return 0;
    game_next = q[0] == q[n - 1];       /* one tune: round and round; several: one after another */
    music_load_imports(q, n);
    return 1;
}
void music_load_one(int tp, int tune) { single_tune = tune; music_load_side(tp, 0); single_tune = -1; }
int music_tune_count(void) { songs_init(); return ntunes; }
const char *music_tune_name(int i) { songs_init(); return i >= 0 && i < ntunes ? tunes[i].name : ""; }
void music_set_tempo(int bpm)
{
    if (cur >= 0 && tapes[cur].style == ST_TALK) bpm = 0;       /* speech keeps its own pace */
    tempo_override = bpm; if (cur >= 0) compute_tick_len();
}
double music_tempo_ratio(void) { return tempo_override && cur >= 0 && !ended ? (double)tempo_override / ent_[cur_ent].bpm : 1.0; }

void music_play(int on) { playing = on && cur >= 0 && !ended; if (!playing) { int i; for (i = 0; i < NV; i++) v[i].released = 1; } }
int music_playing(void) { return playing; }
int music_ended(void) { return ended; }
double music_length(void) { return cur < 0 ? 1 : side_len; }
const char *music_song_title(void)
{
    const Entry *e;
    if (cur < 0 || ended) return "";
    e = &ent_[cur_ent];
    if (e->tune >= MODT) return mdt_[e->tune - MODT].title;
    if (e->tune >= FMT) return fmt_[e->tune - FMT].title;
    if (e->tune >= 200) return "XMAS TALK";
    if (e->tune >= 100) { static char b[32]; sprintf(b, "ORIGINAL TUNE #%d", e->tune - 100); return b; }
    return tunes[e->tune].name;
}
int music_track(void) { return cur_ent + 1; }
/* Liner notes: the title of track i (0-4) on a side of a tape, whether or not that side is loaded. */
const char *music_side_title(int tp, int side, int i)
{
    static const char *talk[10] = {"Hello from the computer", "Christmas facts", "A Visit from St. Nicholas", "St. Nicholas, part two",
                                   "Christmas jokes", "Winter evenings", "Around the world", "The Cat Who Guarded Christmas",
                                   "The Gift of the Magi", "Goodbye"};
    static char b[32];
    int tune;
    songs_init();
    if (tp < 0 || tp >= NUM_TAPES || side < 0 || side > 1 || i < 0 || i > 4) return "";
    tune = tape_list[tp][side][i];
    if (tp == SECRET_TAPE) { int k = mod_at(tp, side, i); return k >= 0 ? mdt_[k].title : ""; }   /* only its #SECRET tunes, never the old 80s tape's FM ones */
    { const char *ft = music_fm_title(tp, side, i); if (ft) return ft; }     /* an FM tune sits in this slot */
    if (tp != TALK_TAPE) return "";                      /* a music tape: no module in this place, no line */
    if (tune >= 200) return talk[(tune - 200) % 10];
    if (tune >= 100) { sprintf(b, "Original Tune %d", tune - 100); return b; }
    return tune < ntunes ? tunes[tune].name : "";
}
/* where each song on the loaded side starts (used by the offline preview tool) */
double music_entry_start(int i) { return i >= 0 && i < nent ? ent_[i].start : -1; }

double music_pos(void)
{
    const Entry *e;
    if (cur < 0) return 0;
    if (ended) return side_len;
    e = &ent_[cur_ent];
    if (in_gap) return e->start + e->dur + (e->gap - (double)gap_left / rate_hz);
    return e->start + tick / 4.0 * 60.0 / e->bpm;
}

void music_seek(double sec)
{
    int i;
    if (cur < 0) return;
    memset(v, 0, sizeof v);
    ended = 0;
    if (sec >= side_len) { ended = 1; playing = 0; return; }
    if (sec < 0) sec = 0;
    for (i = nent - 1; i > 0; i--) if (sec >= ent_[i].start) break;
    start_entry(i);
    if (sec >= ent_[i].start + ent_[i].dur) {
        in_gap = 1; gap_left = (long)((ent_[i].start + ent_[i].dur + ent_[i].gap - sec) * rate_hz);
    } else {
        double beats = (sec - ent_[i].start) * ent_[i].bpm / 60.0;
        tick = (int)(beats * 4);
        loop_count = tick > intro_ticks ? (tick - intro_ticks) / song_ticks : 0;
        if (ent_[i].tune >= MODT && !title_on){entry_pcm_time=sec-ent_[i].start;mod_seek(entry_pcm_time+ent_[i].lead);}
        if (talk_live) {   /* jump to the matching sentence */
            talk_idx = (int)((sec - ent_[i].start) / ent_[i].dur * talk_nsent[talk_cur]);
            if (talk_idx >= talk_nsent[talk_cur]) talk_idx = talk_nsent[talk_cur] - 1;
            talk_next = tick / 4.0;
        }
    }
}

/* ---- the title screen's own module: the line in gift/tunes.txt whose tape is -1.
   music_title_start() opens it and returns the seconds of one round, or 0 when the disk does not
   carry it (the caller then plays the FM tune).  From there the mixer plays it, round and round,
   instead of the tape until music_title_stop().  There is one module player, so while the title
   has it a tape that is loaded or started does not touch it. */
static int title_rate = 0;
static unsigned title_rounds=0;
unsigned music_title_loops(void) {return title_rounds;}
static const FmTune *title_mod(void);
static double title_at = 0;
double music_title_remaining(void){const FmTune *m=title_mod();return m?m->secs-title_at:0;}             /* seconds into this round */
static const FmTune *title_mod(void)
{
    int k;
    songs_init();
    for (k = 0; k < nmdt; k++) if (mdt_[k].tape == -1) return &mdt_[k];
    return NULL;
}
static int title_open(int rate)
{
    const FmTune *t = title_mod();
    const Asset *a = t ? dat_find(t->asset) : NULL;
    const unsigned char *d = song_data(a);
    if (!d || !mod_open(d, (long)a->w * a->h, rate)) return 0;
    mod_limit(0);                       /* no fade at the end: it goes round */
    mod_gain(t->gain / 100.0f);
    title_rate = rate;
    return 1;
}
double music_title_start(void)
{
    title_rounds=0;title_at = 0;
    title_on = title_open(rate_hz > 0 ? rate_hz : 22050);
    return title_on ? title_mod()->secs : 0;
}
void music_title_stop(void)
{
    if (!title_on) return;
    title_on = 0;
    /* there is one module player: give it back to the tape if a tape was using it */
    if (cur >= 0 && nent > 0 && ent_[cur_ent].tune >= MODT) { double at = music_pos(); start_entry(cur_ent); music_seek(at); }
}

void music_import_place(int token,int tape,int side,int slot)
{
    int i,k,at=0,index=token-MODT;
    if(index<0||index>=nmdt||!ram_music[index]||tape<0||tape>=NUM_TAPES||tape==8||side<0||side>1||slot<0||slot>4)return;
    mdt_[index].tape=tape;mdt_[index].side=side;source_slot[index]=slot;
    for(k=0;k<5;k++)for(i=0;i<nmdt;i++)if(mdt_[i].tape==tape&&mdt_[i].side==side&&source_slot[i]==k)mdt_[i].slot=at++;
}

int music_midi_add(Asset *a,const char *title,double seconds)
{
    songs_init();
    if(!fm_ready() || nfmt>=MAXFM || !(seconds>0 && seconds<=900))return -1;
    ram_fm[nfmt]=a;
    fmt_[nfmt]=(FmTune){a->name,title,seconds,-2,0,0,100};
    return FMT+nfmt++;
}

int music_import_add(Asset *a,const char *title,const unsigned char *raw,unsigned size,int gain,double seconds)
{
    int was=playing,index;double secs,at=music_pos();
    songs_init();if(nmdt>=MAXFM)return -1;
    secs=seconds;
    if(!(secs>0 && secs<=900)){
        playing=0;secs=mod_length(raw,size);
        if(cur>=0 && nent>0 && ent_[cur_ent].tune>=MODT && !title_on){start_entry(cur_ent);music_seek(at);}
        playing=was;
    }
    if(!(secs>0 && secs<=900))return -1;
    index=nmdt++;ram_music[index]=a;
    mdt_[index]=(FmTune){a->name,title,secs,-2,0,0,gain>0 && gain<=800?gain:100};
    return MODT+index;
}

void music_render(float *L, float *R, int frames, int rate)
{
    int i, k;
    static const float room[9] = {0.50f, 0.05f, 0.30f, 0.38f, 0.35f, 0.30f, 0.25f, 0.20f, 0.30f};   /* reverb per style */
    static float lim = 1;
    rate_hz = rate;
    if (title_on) {
        if (rate != title_rate && title_open(rate)) mod_seek(title_at);      /* the mixer changed speed: go on from here */
        title_at += (double)frames / rate;
        for (i = 0, k = 0; i < frames && k < 4; k++) {
            i += mod_render(L + i, R + i, frames - i);
            if (i < frames) { title_rounds++;title_open(rate); title_at = (double)(frames - i) / rate; }       /* round again */
        }
        return;
    }
    if (rv_rate != rate) reverb_setup(rate);
    if (cur < 0) return;
    for (i = 0; i < frames; i++) {
        float l = 0, r = 0, wet = 0, wl, wr, pk;
        note_frame=i;
        if (playing) {
            if (in_gap) {
                if (--gap_left <= 0) {
                    if (cur_ent + 1 < nent) start_entry(cur_ent + 1);
                    else { ended = 1; playing = 0; }
                }
            } else {
                if (talk_live && talk_done && !(talk_voice && talk_voice->active)) {
                    /* the spoken track is over: its real length replaces the estimate */
                    int k2; double t2;
                    ent_[cur_ent].dur = tick / 4.0;
                    for (t2 = ent_[0].start, k2 = 0; k2 < nent; k2++) { ent_[k2].start = t2; t2 += ent_[k2].dur + ent_[k2].gap; }
                    side_len = t2;
                    talk_live = 0;
                    tick = total_ticks; sample_in_tick = 0;     /* into the gap on this very sample: until then music_pos() reads hours */
                }
                if (sample_in_tick <= 0) {
                    if (tick >= total_ticks) {
                        int k2;
                        if((game_round || goemon_fanfare(ent_[cur_ent].tune)) && ent_[cur_ent].tune >= MODT && !mod_ended())total_ticks++;
                        else {in_gap = 1; gap_left = (long)(ent_[cur_ent].gap * rate_hz);}
                        for (k2 = 0; k2 < NV; k2++) v[k2].released = 1;
                    } else {
                        if (ent_[cur_ent].tune < FMT) on_tick(tick);
                        sample_in_tick += (long)tick_len[tick & 3];
                        tick++;
                    }
                }
                sample_in_tick--;
            }
        }
        if (playing && !in_gap && ent_[cur_ent].tune >= MODT) {            /* a gift tune: the module player's sample */
            int n = sample_in_tick + 1 < frames - i ? (int)sample_in_tick + 1 : frames - i;       /* up to the next tick in one go */
            if (n < 1) n = 1;
            if(goemon_fanfare(ent_[cur_ent].tune)){
                int left=(int)((ent_[cur_ent].dur-entry_pcm_time)*rate+.5);
                if(left<=0){if(cur_ent+1<nent)start_entry(cur_ent+1);else{ended=1;playing=0;}i--;continue;}
                if(n>left)n=left;
            }
            int made=mod_render(L + i,R + i,n);entry_pcm_time+=(double)made/rate;
            if(made<n && goemon_fanfare(ent_[cur_ent].tune)){
                if(cur_ent+1<nent)start_entry(cur_ent+1);else{ended=1;playing=0;}
                i+=made-1;continue;         /* next track starts on the next audio sample */
            }
            sample_in_tick -= n - 1; i += n - 1;
            continue;
        }
        if (playing && !in_gap && ent_[cur_ent].tune >= FMT) {              /* the FM chip is playing: nothing to mix */
            int n = sample_in_tick + 1 < frames - i ? (int)sample_in_tick + 1 : frames - i;
            if (n > 1) { sample_in_tick -= n - 1; i += n - 1; }
            continue;
        }
        for (k = 0; k < NV; k++) {
            Voice *x = &v[k];
            float s;
            if (!x->active || (!playing && x->ins < 0)) continue;       /* speech stops with the tape, and goes on from there */
            if (!x->released && x->ins >= 0 && tick >= x->off_tick) x->released = 1;
            s = voice_sample(x);
            l += s * (1 - x->pan) * 1.4f;
            r += s * x->pan * 1.4f;
            if (x->ins >= 0) wet += s * env_tab[x->ins].send;
        }
        reverb(wet * room[S->style], &wl, &wr);
        l += wl; r += wr;
        if (S->style == ST_LOUNGE) {        /* cheap digital echo, straight off a 1991 keyboard */
            static float dl[8192], dr[8192];
            static int dp = 0;
            int tap = (dp + 8192 - (int)(rate * 0.33f)) & 8191;
            float el = dl[tap], er = dr[tap];
            dl[dp] = l + er * 0.38f;
            dr[dp] = r + el * 0.38f;
            dp = (dp + 1) & 8191;
            l += el * 0.45f; r += er * 0.45f;
        }
        /* gentle limiter so a full band never clips */
        pk = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r);
        if (pk * lim > 1.4f) lim = 1.4f / pk;
        else if (lim < 1) lim += (1 - lim) * 0.0004f;
        L[i] += l * lim * 0.65f;
        R[i] += r * lim * 0.65f;
    }
}
