/* Tape music: a small tracker-style arranger with synthesized instruments.
 * Each tape is a public-domain carol (or an original tune) with a chord chart
 * and a style that generates bass, accompaniment and drums.
 * Placeholder until composed XM modules replace it. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "xmas.h"

const char *tape_titles[NUM_TAPES] = {
    "CHRISTMAS 2026", "XMAS 8-BIT", "CHRISTMAS 16-BIT", "CHRISTMAS 80s", "CHINESE NEW YEAR",
    "RESTAURANT", "XMAS JAZZ", "XMAS ROCK", "XMAS TALK"
};

enum { I_SQ25, I_SQ50, I_TRI, I_SAW, I_PAD, I_BELL, I_EPIANO, I_ORGAN, I_PLUCK, I_DIST, I_SINEB,
       I_FLUTE, I_VIBES, I_KICK, I_SNARE, I_HAT, I_RIDE, I_WOOD, I_GONG, I_CHIPN, I_CRASH, I_TOM, I_ERHU, NINS };
enum { ST_WALTZBELL, ST_CHIP, ST_16BIT, ST_80S, ST_CNY, ST_LOUNGE, ST_SWING, ST_ROCK, ST_TALK };

typedef struct {
    int bpm, bar8;            /* tempo (quarter notes), bar length in eighths */
    float swing;
    int style, transpose;
    const char *melody, *chords;
} Song;
static Song cur_song;
static const Song *S = &cur_song;

/* ---- public-domain carol library (melody in eighth-note units) ---- */
typedef struct { const char *name; int bpm, bar8, key, minor; const char *melody, *chords; } Tune;
enum { L_WISH, L_JINGLE, L_DECK, L_WENCES, L_JOY, L_SILENT, L_GODREST, L_HARK, L_ANGELS, L_AULD, L_BELLS, L_JASMINE, NTUNES };
static const Tune tunes[NTUNES] = {
    {"WE WISH YOU A MERRY CHRISTMAS", 168, 6, 7, 0,
     "G4:2 G4:1 A4:1 G4:1 F#4:1 E4:2 E4:2 E4:2 A4:2 A4:1 B4:1 A4:1 G4:1 F#4:2 D4:2 D4:2 "
     "B4:2 B4:1 C5:1 B4:1 A4:1 G4:2 E4:2 D4:1 D4:1 E4:2 A4:2 F#4:2 G4:4 D4:2 "
     "G4:2 G4:2 G4:2 F#4:4 F#4:2 G4:2 F#4:2 E4:2 D4:4 A4:2 B4:2 A4:2 G4:2 D5:2 D4:2 D4:1 D4:1 "
     "E4:2 A4:2 F#4:2 G4:4 D4:2",
     "G:6 C:6 A7:6 D:6 B7:6 Em:6 C:3 D7:3 G:6 G:6 D:6 C:6 D:6 Em:6 G:6 C:3 D7:3 G:6"},
    {"JINGLE BELLS", 150, 8, 0, 0,
     "G4:2 E5:2 D5:2 C5:2 G4:6 G4:1 G4:1 G4:2 E5:2 D5:2 C5:2 A4:8 A4:2 F5:2 E5:2 D5:2 B4:8 "
     "G5:2 G5:2 F5:2 D5:2 E5:8 G4:2 E5:2 D5:2 C5:2 G4:8 G4:2 E5:2 D5:2 C5:2 A4:6 A4:2 "
     "A4:2 F5:2 E5:2 D5:2 G5:2 G5:2 G5:2 G5:2 A5:2 G5:2 F5:2 D5:2 C5:8 "
     "E5:2 E5:2 E5:4 E5:2 E5:2 E5:4 E5:2 G5:2 C5:3 D5:1 E5:8 F5:2 F5:2 F5:3 F5:1 F5:2 E5:2 E5:2 E5:1 E5:1 "
     "E5:2 D5:2 D5:2 E5:2 D5:4 G5:4 E5:2 E5:2 E5:4 E5:2 E5:2 E5:4 E5:2 G5:2 C5:3 D5:1 E5:8 "
     "F5:2 F5:2 F5:3 F5:1 F5:2 E5:2 E5:2 E5:1 E5:1 G5:2 G5:2 F5:2 D5:2 C5:8",
     "C:8 C:8 C:8 F:8 F:8 G:8 G7:8 C:8 C:8 C:8 C:8 F:8 F:8 G:8 G7:8 C:8 "
     "C:8 C:8 C:8 C:8 F:8 C:8 D7:8 G:8 C:8 C:8 C:8 C:8 F:8 C:8 G7:8 C:8"},
    {"DECK THE HALLS", 128, 8, 0, 0,
     "G4:3 F4:1 E4:2 D4:2 C4:2 D4:2 E4:2 C4:2 D4:1 E4:1 F4:1 D4:1 E4:3 D4:1 C4:2 B3:2 C4:4 "
     "G4:3 F4:1 E4:2 D4:2 C4:2 D4:2 E4:2 C4:2 D4:1 E4:1 F4:1 D4:1 E4:3 D4:1 C4:2 B3:2 C4:4 "
     "D4:3 E4:1 F4:2 D4:2 E4:3 F4:1 G4:2 D4:2 E4:1 F4:1 G4:2 A4:1 B4:1 C5:2 B4:2 A4:2 G4:4 "
     "G4:3 F4:1 E4:2 D4:2 C4:2 D4:2 E4:2 C4:2 A4:1 A4:1 A4:1 A4:1 G4:3 F4:1 E4:2 D4:2 C4:4",
     "C:8 C:8 G:4 C:4 C:2 G:2 C:4 C:8 C:8 G:4 C:4 C:2 G:2 C:4 "
     "G:8 C:4 G:4 C:4 Am:4 D:4 G:4 C:8 C:8 F:4 C:4 G:4 C:4"},
    {"GOOD KING WENCESLAS", 116, 8, 7, 0,
     "G4:2 G4:2 G4:2 A4:2 G4:2 G4:2 D4:4 E4:2 D4:2 E4:2 F#4:2 G4:4 G4:4 "
     "G4:2 G4:2 G4:2 A4:2 G4:2 G4:2 D4:4 E4:2 D4:2 E4:2 F#4:2 G4:4 G4:4 "
     "D5:2 C5:2 B4:2 A4:2 B4:2 A4:2 G4:4 E4:2 D4:2 E4:2 F#4:2 G4:4 G4:4 "
     "D4:2 D4:2 E4:2 F#4:2 G4:2 G4:2 A4:4 D5:2 C5:2 B4:2 A4:2 G4:4 C5:4 G4:8 R:8",
     "G:8 G:4 D:4 C:4 D:4 G:8 G:8 G:4 D:4 C:4 D:4 G:8 G:4 D:4 G:4 Em:4 C:4 D:4 G:8 "
     "D:8 G:4 D:4 G:4 D:4 G:4 C:4 G:8 G:8"},
    {"JOY TO THE WORLD", 132, 8, 0, 0,
     "C5:4 B4:3 A4:1 G4:6 F4:2 E4:4 D4:4 C4:6 G4:2 A4:6 A4:2 B4:6 B4:2 C5:8 C5:6 C5:2 "
     "C5:2 B4:2 A4:2 G4:2 G4:3 F4:1 E4:2 C5:2 C5:2 B4:2 A4:2 G4:2 G4:3 F4:1 E4:2 E4:2 "
     "E4:2 E4:2 E4:2 E4:1 F4:1 G4:6 F4:1 E4:1 D4:2 D4:2 D4:2 D4:1 E4:1 F4:6 E4:1 D4:1 "
     "C4:2 C5:4 A4:2 G4:3 F4:1 E4:2 F4:2 E4:4 D4:4 C4:8",
     "C:8 G:4 C:4 F:4 G:4 C:8 F:8 G:8 C:8 C:8 C:4 G:4 C:8 C:4 G:4 C:8 C:8 G:8 G:8 G:8 "
     "C:4 F:4 C:4 F:4 C:4 G:4 C:8"},
    {"SILENT NIGHT", 84, 6, 0, 0,
     "G4:3 A4:1 G4:2 E4:6 G4:3 A4:1 G4:2 E4:6 D5:4 D5:2 B4:6 C5:4 C5:2 G4:6 "
     "A4:4 A4:2 C5:3 B4:1 A4:2 G4:3 A4:1 G4:2 E4:6 A4:4 A4:2 C5:3 B4:1 A4:2 G4:3 A4:1 G4:2 E4:6 "
     "D5:4 D5:2 F5:3 D5:1 B4:2 C5:6 E5:6 C5:3 G4:1 E4:2 G4:3 F4:1 D4:2 C4:6 R:6",
     "C:6 C:6 C:6 C:6 G:6 G:6 C:6 C:6 F:6 F:6 C:6 C:6 F:6 F:6 C:6 C:6 G:6 G7:6 C:6 C:6 C:6 G7:6 C:6 C:6"},
    {"GOD REST YE MERRY GENTLEMEN", 126, 8, 4, 1,
     "E4:2 B4:2 B4:2 A4:2 G4:2 F#4:2 E4:2 D4:2 E4:2 F#4:2 G4:2 A4:2 B4:6 E4:2 "
     "E4:2 B4:2 B4:2 A4:2 G4:2 F#4:2 E4:2 D4:2 E4:2 F#4:2 G4:2 A4:2 B4:6 B4:2 "
     "C5:2 A4:2 B4:2 C5:2 D5:2 E5:2 B4:2 A4:2 G4:2 E4:2 F#4:2 G4:2 A4:4 G4:2 A4:2 "
     "B4:4 C5:2 B4:2 B4:2 A4:2 G4:2 F#4:2 E4:4 G4:2 F#4:1 E4:1 A4:4 G4:2 A4:2 "
     "B4:2 C5:2 D5:2 E5:2 B4:2 A4:2 G4:2 F#4:2 E4:6 E4:2",
     "Em:8 Em:4 B7:4 Em:4 D:4 G:4 B7:4 Em:8 Em:4 B7:4 Em:4 D:4 G:8 Am:8 G:4 Em:4 Em:8 D:8 "
     "Em:4 G:4 Em:4 B7:4 Em:8 D:8 G:4 C:4 Em:4 B7:4 Em:8"},
    {"HARK THE HERALD ANGELS SING", 112, 8, 7, 0,
     "D4:2 G4:2 G4:3 F#4:1 G4:2 B4:2 B4:2 A4:2 D5:2 D5:2 D5:3 C5:1 B4:2 A4:2 B4:4 "
     "D4:2 G4:2 G4:3 F#4:1 G4:2 B4:2 B4:2 A4:2 D5:2 A4:2 A4:3 F#4:1 F#4:2 E4:2 D4:4 "
     "D5:2 D5:2 D5:2 G4:2 C5:2 B4:2 B4:4 D5:2 D5:2 D5:2 G4:2 C5:2 B4:2 B4:4 "
     "E5:3 E5:1 E5:2 D5:2 C5:2 B4:2 C5:4 A4:2 B4:1 C5:1 D5:3 G4:1 G4:2 A4:2 B4:4 "
     "E5:3 E5:1 E5:2 D5:2 C5:2 B4:2 C5:4 A4:2 B4:1 C5:1 D5:3 G4:1 G4:2 A4:2 G4:4", NULL},
    {"ANGELS WE HAVE HEARD ON HIGH", 112, 8, 0, 0,
     "E4:2 E4:2 E4:2 G4:2 G4:3 F4:1 E4:4 E4:2 D4:2 E4:2 G4:2 E4:3 D4:1 C4:4 "
     "E4:2 E4:2 E4:2 G4:2 G4:3 F4:1 E4:4 E4:2 D4:2 E4:2 G4:2 E4:3 D4:1 C4:4 "
     "G4:4 A4:1 G4:1 F4:1 E4:1 F4:4 G4:1 F4:1 E4:1 D4:1 E4:4 F4:1 E4:1 D4:1 C4:1 D4:6 G3:2 "
     "C4:2 D4:2 E4:2 F4:2 E4:4 D4:4 G4:4 A4:1 G4:1 F4:1 E4:1 F4:4 G4:1 F4:1 E4:1 D4:1 "
     "E4:4 F4:1 E4:1 D4:1 C4:1 D4:6 G3:2 C4:2 D4:2 E4:2 F4:2 E4:2 D4:2 C4:4", NULL},
    {"AULD LANG SYNE", 96, 8, 0, 0,
     "C5:3 C5:1 C5:2 E5:2 D5:3 C5:1 D5:2 E5:1 D5:1 C5:3 C5:1 E5:2 G5:2 A5:6 A5:2 "
     "G5:3 E5:1 E5:2 C5:2 D5:3 C5:1 D5:2 E5:1 D5:1 C5:3 A4:1 A4:2 G4:2 C5:6 A5:2 "
     "G5:3 E5:1 E5:2 C5:2 D5:3 C5:1 D5:2 A5:2 G5:3 E5:1 E5:2 G5:2 A5:6 C6:2 "
     "G5:3 E5:1 E5:2 C5:2 D5:3 C5:1 D5:2 E5:1 D5:1 C5:3 A4:1 A4:2 G4:2 C5:6 G4:2", NULL},
    {"CAROL OF THE BELLS", 160, 6, 9, 1,
     "C5:2 B4:1 C5:1 A4:2 C5:2 B4:1 C5:1 A4:2 C5:2 B4:1 C5:1 A4:2 C5:2 B4:1 C5:1 A4:2 "
     "E5:2 D5:1 E5:1 C5:2 E5:2 D5:1 E5:1 C5:2 E5:2 D5:1 E5:1 C5:2 E5:2 D5:1 E5:1 C5:2 "
     "A5:2 G5:1 F5:1 E5:2 D5:2 C5:1 B4:1 A4:2 A5:2 G5:1 F5:1 E5:2 D5:2 C5:1 B4:1 A4:2 "
     "A4:1 B4:1 C5:1 D5:1 E5:1 F5:1 G5:2 F5:2 E5:2 F5:1 E5:1 D5:1 C5:1 B4:1 A4:1 E5:6 "
     "C5:2 B4:1 C5:1 A4:2 C5:2 B4:1 C5:1 A4:2 C5:2 B4:1 C5:1 A4:2 A4:6", NULL},
    {"JASMINE FLOWER", 72, 8, 0, 0,
     "E5:2 E5:1 G5:1 A5:1 C6:1 C6:1 A5:1 G5:2 G5:1 A5:1 G5:4 "
     "E5:2 E5:1 G5:1 A5:1 C6:1 C6:1 A5:1 G5:2 G5:1 A5:1 G5:4 "
     "G5:2 G5:2 G5:2 E5:1 G5:1 A5:2 A5:2 G5:4 E5:2 D5:1 E5:1 G5:2 E5:1 D5:1 C5:2 C5:1 D5:1 C5:4 "
     "E5:1 D5:1 C5:1 E5:1 D5:3 E5:1 G5:2 A5:1 C6:1 G5:4 D5:2 E5:1 G5:1 D5:1 E5:1 C5:1 A4:1 "
     "G4:4 A4:2 C5:2 D5:3 E5:1 C5:1 D5:1 C5:1 A4:1 G4:8",
     "C:8 C:8 Am:8 C:8 C:8 F:8 Am:8 C:8 Am:8 C:8 G:8 C:8 G:8 C:8"},
};
#define PENTA(n) (100 + (n))
#define TALK(n) (200 + (n))

/* ---- the tapes: a style, and five songs on each side ---- */
static const struct { int style; float tempo, swing; int lead; short list[2][5]; } tapes[NUM_TAPES] = {
    {ST_WALTZBELL, 1.0f, 0, 79, {{L_WISH, L_HARK, L_JINGLE, L_SILENT, L_ANGELS}, {L_DECK, L_BELLS, L_JOY, L_WENCES, L_AULD}}},
    {ST_CHIP, 1.08f, 0, 76, {{L_JINGLE, L_DECK, L_WENCES, L_ANGELS, L_JOY}, {L_WISH, L_HARK, L_GODREST, L_BELLS, L_AULD}}},
    {ST_16BIT, 1.0f, 0, 74, {{L_DECK, L_HARK, L_BELLS, L_JINGLE, L_JOY}, {L_WENCES, L_WISH, L_ANGELS, L_GODREST, L_SILENT}}},
    {ST_80S, 0.95f, 0, 74, {{L_WENCES, L_JINGLE, L_JOY, L_ANGELS, L_BELLS}, {L_HARK, L_DECK, L_WISH, L_GODREST, L_AULD}}},
    {ST_CNY, 1.0f, 0, 76, {{PENTA(1), L_JASMINE, PENTA(2), PENTA(3), PENTA(4)}, {PENTA(5), PENTA(6), PENTA(7), L_JASMINE, PENTA(8)}}},
    {ST_LOUNGE, 0.75f, 0, 64, {{L_JASMINE, PENTA(11), PENTA(12), L_SILENT, PENTA(13)}, {PENTA(14), PENTA(15), L_JASMINE, L_AULD, PENTA(16)}}},
    {ST_SWING, 1.05f, 1.0f, 72, {{L_GODREST, L_JINGLE, L_SILENT, L_HARK, L_WENCES}, {L_ANGELS, L_WISH, L_DECK, L_JOY, L_AULD}}},
    {ST_ROCK, 1.12f, 0, 67, {{L_JOY, L_JINGLE, L_GODREST, L_DECK, L_BELLS}, {L_WENCES, L_HARK, L_ANGELS, L_WISH, L_AULD}}},
    {ST_TALK, 1.0f, 0, 60, {{TALK(0), TALK(1), TALK(2), TALK(3), TALK(4)}, {TALK(5), TALK(6), TALK(7), TALK(8), TALK(9)}}},
};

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
                p += sprintf(p, "%s:%d ", nn[idx], rhy[r][k]);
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
#define MAXN 256
static Note mel[MAXN]; static int nmel;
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
        d = (int)strtol(p, (char **)&p, 10) * 2;
        if (n >= 0 && nmel < MAXN) { mel[nmel].start = t; mel[nmel].len = d; mel[nmel].note = n + sg->transpose; nmel++; }
        t += d;
    }
    song_ticks = t > 0 ? t : 32;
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
        d = (int)strtol(p, (char **)&p, 10) * 2;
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
    float freq, phase, phase2, amp, env, vel, pan, slide;
    float lp, noise_lp;
    float *ks; int ks_len, ks_pos;
    const short *pcm; int pcm_len; float pcm_pos;
} Voice;
#define NV 20
static Voice v[NV];
static float ksbuf[NV][1024];
static int rate_hz = 22050;
static long sample_in_tick = 0;
static int tick = 0;
static float tick_len[4];                 /* samples per 16th within a beat (swing) */
static int loop_count = 0, talk_cur = -1, talk_live = 0;
static unsigned noise_seed = 12345;

static float noise(void) { noise_seed = noise_seed * 1103515245u + 12345u; return ((noise_seed >> 9) & 0xFFFF) / 32768.0f - 1; }
static float mtof(int n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }

static const struct { float atk, dec, sus, rel, gain; } env_tab[NINS] = {
    /* SQ25 */ {0.002f, 0.10f, 0.6f, 0.05f, 0.20f}, /* SQ50 */ {0.002f, 0.08f, 0.5f, 0.04f, 0.14f},
    /* TRI */ {0.002f, 0.20f, 0.8f, 0.05f, 0.40f}, /* SAW */ {0.005f, 0.25f, 0.6f, 0.10f, 0.20f},
    /* PAD */ {0.30f, 0.50f, 0.8f, 0.60f, 0.09f}, /* BELL */ {0.001f, 1.2f, 0.0f, 0.8f, 0.30f},
    /* EPIANO */ {0.002f, 1.0f, 0.2f, 0.4f, 0.30f}, /* ORGAN */ {0.01f, 0.1f, 0.9f, 0.08f, 0.12f},
    /* PLUCK */ {0.001f, 0.0f, 1.0f, 0.2f, 0.45f}, /* DIST */ {0.001f, 0.0f, 1.0f, 0.15f, 0.30f},
    /* SINEB */ {0.003f, 0.30f, 0.7f, 0.08f, 0.45f}, /* FLUTE */ {0.06f, 0.2f, 0.85f, 0.12f, 0.28f},
    /* VIBES */ {0.001f, 1.5f, 0.0f, 0.9f, 0.30f}, /* KICK */ {0.001f, 0.18f, 0.0f, 0.05f, 0.80f},
    /* SNARE */ {0.001f, 0.14f, 0.0f, 0.05f, 0.40f}, /* HAT */ {0.001f, 0.04f, 0.0f, 0.02f, 0.12f},
    /* RIDE */ {0.001f, 0.40f, 0.0f, 0.10f, 0.08f}, /* WOOD */ {0.001f, 0.05f, 0.0f, 0.02f, 0.35f},
    /* GONG */ {0.005f, 3.0f, 0.0f, 1.5f, 0.35f}, /* CHIPN */ {0.001f, 0.07f, 0.0f, 0.02f, 0.25f},
    /* CRASH */ {0.001f, 1.2f, 0.0f, 0.4f, 0.12f}, /* TOM */ {0.001f, 0.20f, 0.0f, 0.05f, 0.45f},
    /* ERHU */ {0.09f, 0.4f, 0.85f, 0.18f, 0.24f},
};

static Voice *alloc_voice(void)
{
    int i, best = 0;
    for (i = 0; i < NV; i++) if (!v[i].active) return &v[i];
    for (i = 1; i < NV; i++) if (v[i].env < v[best].env) best = i;
    return &v[best];
}

static void note_on(int ins, int note, int len_ticks, float vel, float pan)
{
    Voice *x = alloc_voice();
    int idx = (int)(x - v);
    memset(x, 0, sizeof *x);
    x->active = 1; x->ins = ins; x->note = note;
    x->freq = note >= 0 ? mtof(note) : 0;
    x->vel = vel; x->pan = pan;
    x->off_tick = tick + (len_ticks > 0 ? len_ticks : 1);
    x->env = 0;
    if (ins == I_PLUCK || ins == I_DIST) {
        int k;
        x->ks = ksbuf[idx];
        x->ks_len = (int)(rate_hz / x->freq);
        if (x->ks_len > 1023) x->ks_len = 1023;
        if (x->ks_len < 2) x->ks_len = 2;
        for (k = 0; k < x->ks_len; k++) x->ks[k] = noise() * (ins == I_DIST ? 0.8f : 0.6f);
        x->env = 1;
    }
    if (ins == I_KICK) x->slide = 1;
    if (ins == I_ERHU) {
        static float last = 0;
        x->slide = last > 0 ? (last / x->freq - 1) : 0;
        if (x->slide > 0.3f || x->slide < -0.3f) x->slide = 0;
        last = x->freq;
    }
}

static Voice *voice_pcm(const short *pcm, int len)
{
    Voice *x = alloc_voice();
    memset(x, 0, sizeof *x);
    x->active = 1; x->ins = -1; x->pcm = pcm; x->pcm_len = len; x->vel = 0.9f; x->pan = 0.5f;
    x->off_tick = 1 << 30;
    return x;
}

static float voice_sample(Voice *x)
{
    float s = 0, dt = 1.0f / rate_hz, ph;
    int ins = x->ins;
    if (ins < 0) {   /* PCM (speech) */
        int k = (int)x->pcm_pos;
        if (k >= x->pcm_len) { x->active = 0; return 0; }
        x->pcm_pos += 1;
        return x->pcm[k] / 32768.0f * x->vel;
    }
    /* envelope */
    if (!x->released) {
        if (env_tab[ins].atk > 0 && x->amp < 1 && x->env < 1 && ins != I_PLUCK && ins != I_DIST) {
            x->env += dt / env_tab[ins].atk;
            if (x->env >= 1) { x->env = 1; x->amp = 1; }
        } else {
            float sus = env_tab[ins].sus;
            x->amp = 1;
            if (env_tab[ins].dec > 0) x->env += (sus - x->env) * (dt / env_tab[ins].dec) * 3;
        }
    } else {
        x->env -= x->env * (dt / env_tab[ins].rel) * 3;
        if (x->env < 0.001f) { x->active = 0; return 0; }
    }
    ph = x->phase;
    switch (ins) {
    case I_SQ25: s = ph < 0.25f ? 1 : -1; break;
    case I_SQ50: s = ph < 0.5f ? 1 : -1; break;
    case I_TRI: s = ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph; break;
    case I_SAW: s = 2 * ph - 1; x->phase2 += x->freq * 1.006f * dt; if (x->phase2 >= 1) x->phase2 -= 1;
        s = s * 0.6f + (2 * x->phase2 - 1) * 0.4f; x->lp += (s - x->lp) * 0.35f; s = x->lp; break;
    case I_PAD: x->phase2 += x->freq * 1.009f * dt; if (x->phase2 >= 1) x->phase2 -= 1;
        s = (2 * ph - 1) + (2 * x->phase2 - 1); x->lp += (s - x->lp) * 0.08f; s = x->lp; break;
    case I_BELL: s = sinf(ph * 6.2832f + 1.8f * x->env * sinf(ph * 6.2832f * 3.5f)); break;
    case I_EPIANO: s = sinf(ph * 6.2832f + 0.9f * x->env * sinf(ph * 6.2832f)); break;
    case I_ORGAN: s = sinf(ph * 6.2832f) + 0.5f * sinf(ph * 12.566f) + 0.3f * sinf(ph * 18.85f); s *= 0.6f; break;
    case I_SINEB: s = sinf(ph * 6.2832f) + 0.2f * sinf(ph * 12.566f); break;
    case I_FLUTE: {
        float vib = 1 + 0.006f * sinf(x->phase2 * 6.2832f);
        x->phase2 += 5.5f * dt; if (x->phase2 >= 1) x->phase2 -= 1;
        s = sinf(ph * 6.2832f) + 0.15f * sinf(ph * 12.566f); x->noise_lp += (noise() - x->noise_lp) * 0.2f;
        s += x->noise_lp * 0.15f;
        x->phase += x->freq * (vib - 1) * dt;
        break; }
    case I_ERHU: {
        /* bowed two-string fiddle: bright saw through a soft filter, delayed vibrato, slide-in */
        float vd = x->env > 0.6f ? 0.012f : 0.003f;
        float f = x->freq * (1 + vd * sinf(x->phase2 * 6.2832f)) * (1 + x->slide);
        x->phase2 += 6.0f * dt; if (x->phase2 >= 1) x->phase2 -= 1;
        x->slide *= 0.9985f;
        s = 2 * ph - 1;
        x->lp += (s - x->lp) * 0.22f;
        x->noise_lp += (noise() - x->noise_lp) * 0.1f;
        s = x->lp + x->noise_lp * 0.08f;
        x->phase += f * dt;
        if (x->phase >= 1) x->phase -= (float)(int)x->phase;
        return s * x->env * x->vel * env_tab[ins].gain; }
    case I_VIBES: {
        float trem = 0.75f + 0.25f * sinf(x->phase2 * 6.2832f);
        x->phase2 += 5.0f * dt; if (x->phase2 >= 1) x->phase2 -= 1;
        s = (sinf(ph * 6.2832f) + 0.25f * sinf(ph * 6.2832f * 4)) * trem; break; }
    case I_PLUCK: case I_DIST: {
        int a = x->ks_pos, b = (a + 1) % x->ks_len;
        float o = x->ks[a];
        x->ks[a] = (x->ks[a] + x->ks[b]) * (ins == I_DIST ? 0.4985f : 0.496f);
        x->ks_pos = b;
        s = o;
        if (ins == I_DIST) { s *= 6; s = s / (1 + fabsf(s)); }
        return s * x->env * x->vel * env_tab[ins].gain;
    }
    case I_KICK:
        x->slide *= 0.9993f;
        s = sinf(ph * 6.2832f);
        x->phase += (45 + 110 * x->slide * x->slide) * dt; if (x->phase >= 1) x->phase -= 1;
        return s * x->env * x->vel * env_tab[ins].gain;
    case I_TOM:
        s = sinf(ph * 6.2832f); x->phase += (x->freq * (0.7f + 0.3f * x->env)) * dt;
        if (x->phase >= 1) x->phase -= 1;
        return s * x->env * x->vel * env_tab[ins].gain;
    case I_SNARE: x->noise_lp += (noise() - x->noise_lp) * 0.6f; s = x->noise_lp + 0.4f * sinf(ph * 6.2832f); break;
    case I_HAT: case I_CRASH: { float n = noise(); s = n - x->noise_lp; x->noise_lp = n; break; }
    case I_RIDE: { float n = noise(); s = (n - x->noise_lp) * 0.6f + 0.4f * sinf(ph * 6.2832f); x->noise_lp = n; break; }
    case I_WOOD: s = sinf(ph * 6.2832f); break;
    case I_GONG: s = sinf(ph * 6.2832f) + 0.6f * sinf(ph * 6.2832f * 1.52f) + 0.4f * sinf(ph * 6.2832f * 2.22f); s *= 0.5f; break;
    case I_CHIPN: s = noise() > 0 ? 1 : -1; break;
    }
    x->phase += x->freq * dt;
    if (x->phase >= 1) x->phase -= (float)(int)x->phase;
    return s * x->env * x->vel * env_tab[ins].gain;
}

/* ---------------------------------------------------------- arranger ---- */
static const Chord *chord_at(int t)
{
    int i;
    for (i = 0; i < nchd; i++) if (t >= chd[i].start && t < chd[i].start + chd[i].len) return &chd[i];
    return nchd ? &chd[0] : NULL;
}

static int ctone(const Chord *c, int k, int base)
{
    static const int iv[3][4] = {{0, 4, 7, 12}, {0, 3, 7, 12}, {0, 4, 7, 10}};
    return base + c->root + iv[c->type][k & 3] + 12 * (k >> 2);
}

static int pat(const char *p, int i) { int n = (int)strlen(p); return p[i % n]; }

static void on_tick(int tk)
{
    int t = tk % song_ticks;
    int bar16 = S->bar8 * 2;
    int inbar = t % bar16;
    int i;
    const Chord *c = chord_at(t);
    int chord_start = c && c->start == t;

    if (t == 0 && tk > 0) loop_count++;

    /* melody */
    for (i = 0; i < nmel; i++) {
        if (mel[i].start != t) continue;
        switch (S->style) {
        case ST_WALTZBELL: note_on(I_BELL, mel[i].note, mel[i].len, 0.9f, 0.45f); break;
        case ST_CHIP: note_on(I_SQ25, mel[i].note, mel[i].len - 1, 0.9f, 0.5f); break;
        case ST_16BIT: note_on(I_SAW, mel[i].note, mel[i].len - 1, 0.9f, 0.5f);
            note_on(I_SQ50, mel[i].note - 12, mel[i].len - 1, 0.35f, 0.7f); break;
        case ST_80S: note_on(I_SAW, mel[i].note, mel[i].len, 0.9f, 0.45f);
            note_on(I_BELL, mel[i].note + 12, mel[i].len, 0.3f, 0.6f); break;
        case ST_CNY: note_on(I_FLUTE, mel[i].note, mel[i].len, 0.85f, 0.45f);
            note_on(I_PLUCK, mel[i].note - 12, mel[i].len, 0.35f, 0.65f); break;
        case ST_LOUNGE:
            if (loop_count & 1) {            /* second pass: dizi flute + guzheng */
                note_on(I_FLUTE, mel[i].note + 12, mel[i].len, 0.75f, 0.55f);
                note_on(I_PLUCK, mel[i].note, mel[i].len, 0.45f, 0.35f);
            } else {
                note_on(I_ERHU, mel[i].note + 12, mel[i].len, 0.85f, 0.5f);
            }
            break;
        case ST_SWING: note_on(I_VIBES, mel[i].note, mel[i].len, 0.85f, 0.55f); break;
        case ST_ROCK: note_on(I_DIST, mel[i].note, mel[i].len, 0.8f, 0.4f);
            note_on(I_DIST, mel[i].note + 7, mel[i].len, 0.35f, 0.6f); break;
        }
    }
    if (!c) return;

    /* accompaniment */
    if (bar16 == 12 && S->style != ST_WALTZBELL && S->style != ST_TALK) {
        static const int padi[9] = {0, I_SQ50, I_ORGAN, I_PAD, I_PLUCK, I_PAD, I_EPIANO, I_DIST, 0};
        int pi = padi[S->style];
        if (inbar == 0) note_on(S->style == ST_80S ? I_SAW : S->style == ST_CHIP ? I_TRI : I_SINEB, ctone(c, 0, 36), 4, 0.9f, 0.5f);
        if (inbar == 4 || inbar == 8) for (i = 0; i < 3; i++) note_on(pi, ctone(c, i, 60), 3, 0.45f, 0.3f + 0.2f * i);
        if ((inbar & 3) == 0) note_on(I_HAT, -1, 1, inbar ? 0.4f : 0.6f, 0.6f);
        if (inbar == 0 && S->style != ST_LOUNGE) note_on(I_KICK, -1, 1, 0.6f, 0.5f);
        return;
    }
    switch (S->style) {
    case ST_WALTZBELL:
        if (chord_start) for (i = 0; i < 3; i++) note_on(I_PAD, ctone(c, i, 48), c->len, 0.8f, 0.3f + 0.2f * i);
        if (inbar == 0) note_on(I_SINEB, ctone(c, 0, 36), 4, 0.9f, 0.5f);
        if (inbar == 4 || inbar == 8) note_on(I_HAT, -1, 1, 0.8f, 0.6f);
        if (inbar == 0) note_on(I_KICK, -1, 1, 0.5f, 0.5f);
        break;
    case ST_CHIP:
        note_on(I_SQ50, ctone(c, (tk % 3), 60), 1, 0.6f, 0.65f);                 /* arpeggio */
        if ((inbar & 1) == 0) note_on(I_TRI, ctone(c, (inbar & 2) ? 2 : 0, 36), 2, 1.0f, 0.4f);
        if (pat("x...x...x...x...", inbar) == 'x') note_on(I_CHIPN, -1, 1, 0.9f, 0.5f);
        if (pat("....x.......x...", inbar) == 'x') note_on(I_SNARE, -1, 1, 0.5f, 0.5f);
        if ((inbar & 1) == 1) note_on(I_HAT, -1, 1, 0.5f, 0.5f);
        break;
    case ST_16BIT:
        if (chord_start) for (i = 0; i < 3; i++) note_on(I_ORGAN, ctone(c, i, 60), c->len, 0.6f, 0.3f + 0.2f * i);
        if ((inbar & 3) == 0) note_on(I_SINEB, ctone(c, 0, (inbar & 4) ? 48 : 36), 3, 0.9f, 0.5f);
        if (pat("x.......x.x.....", inbar) == 'x') note_on(I_KICK, -1, 1, 0.8f, 0.5f);
        if (pat("....x.......x...", inbar) == 'x') note_on(I_SNARE, -1, 1, 0.7f, 0.5f);
        if ((inbar & 1) == 0) note_on(I_HAT, -1, 1, 0.7f, 0.55f);
        break;
    case ST_80S:
        if (chord_start) for (i = 0; i < 3; i++) note_on(I_PAD, ctone(c, i, 60), c->len, 0.8f, 0.25f + 0.25f * i);
        if ((inbar & 1) == 0) note_on(I_SAW, ctone(c, 0, 36), 1, 0.7f, 0.5f);           /* pumping bass */
        if (pat("x.......x.......", inbar) == 'x') note_on(I_KICK, -1, 1, 1.0f, 0.5f);
        if (pat("....x.......x...", inbar) == 'x') { note_on(I_SNARE, -1, 1, 1.0f, 0.5f); note_on(I_CRASH, -1, 1, 0.25f, 0.5f); }
        note_on(I_HAT, -1, 1, (inbar & 1) ? 0.4f : 0.7f, 0.6f);
        break;
    case ST_CNY:
        if ((inbar & 1) == 0) note_on(I_PLUCK, ctone(c, (inbar >> 1) % 3, 60), 2, 0.5f, 0.3f + 0.4f * ((inbar >> 1) & 1));
        if ((inbar & 3) == 0) note_on(I_WOOD, 84, 1, 0.6f, 0.7f);
        if (pat("x.....x.x.......", inbar) == 'x') note_on(I_TOM, 45, 2, 0.9f, 0.4f);
        if (t % (bar16 * 4) == 0) note_on(I_GONG, 43, 16, 0.8f, 0.5f);
        if (inbar == 0) note_on(I_SINEB, ctone(c, 0, 36), 6, 0.7f, 0.5f);
        break;
    case ST_LOUNGE:
        /* 1991 keyboard preset bank: soft string pad with an added sixth, bossa-ish bass, rim and shaker */
        if (chord_start) {
            for (i = 0; i < 3; i++) note_on(I_PAD, ctone(c, i, 60), c->len, 0.75f, 0.25f + 0.25f * i);
            note_on(I_EPIANO, c->root + 60 + (c->type == 1 ? 10 : 9), c->len, 0.3f, 0.7f);
        }
        if (pat("x..x..x.x..x..x.", inbar) == 'x') note_on(I_SINEB, ctone(c, (inbar % 6 == 3) ? 2 : 0, 36), 2, 0.7f, 0.5f);
        if (pat("x.....x.x.......", inbar) == 'x') note_on(I_KICK, -1, 1, 0.45f, 0.5f);
        if (pat("....x.......x...", inbar) == 'x') note_on(I_WOOD, 91, 1, 0.45f, 0.4f);
        note_on(I_HAT, -1, 1, (inbar & 1) ? 0.22f : 0.35f, 0.7f);
        {                                     /* guzheng glissando into each phrase */
            static const int run[8] = {0, 2, 4, 7, 9, 12, 14, 16};
            int ph = t % (bar16 * 4);
            if (ph < 8) note_on(I_PLUCK, 72 + run[ph], 4, 0.28f, 0.2f + 0.08f * ph);
        }
        if ((inbar & 3) == 2) note_on(I_PLUCK, ctone(c, (inbar >> 2) % 3, 60), 2, 0.3f, 0.75f);
        break;
    case ST_SWING:
        if ((inbar & 3) == 0) {   /* walking bass */
            int beat = inbar / 4;
            int n = beat == 0 ? ctone(c, 0, 36) : beat == 1 ? ctone(c, 1, 36) : beat == 2 ? ctone(c, 2, 36) : ctone(c, 0, 36) + ((tk / 16) & 1 ? -1 : 2);
            note_on(I_SINEB, n, 3, 0.9f, 0.45f);
        }
        if (pat("x...x.x.x...x.x.", inbar) == 'x') note_on(I_RIDE, -1, 1, 0.8f, 0.65f);
        if (pat("....x.......x...", inbar) == 'x') note_on(I_HAT, -1, 1, 0.6f, 0.6f);
        if (pat("......x.......x.", inbar) == 'x' || (chord_start && inbar == 0))
            for (i = 0; i < 4; i++) note_on(I_EPIANO, ctone(c, i == 3 ? 6 : i + 1, 48), 2, 0.3f, 0.35f + 0.1f * i);
        break;
    case ST_ROCK:
        if ((inbar & 1) == 0) {
            note_on(I_DIST, ctone(c, 0, 40), 2, 0.55f, 0.3f);
            note_on(I_DIST, ctone(c, 0, 40) + 7, 2, 0.45f, 0.7f);
            note_on(I_SINEB, ctone(c, 0, 28), 2, 0.9f, 0.5f);
        }
        if (pat("x.....x.x.......", inbar) == 'x') note_on(I_KICK, -1, 1, 1.0f, 0.5f);
        if (pat("....x.......x...", inbar) == 'x') note_on(I_SNARE, -1, 1, 1.0f, 0.5f);
        if ((inbar & 1) == 0) note_on(I_HAT, -1, 1, 0.6f, 0.6f);
        if (t % (bar16 * 4) == 0) note_on(I_CRASH, -1, 1, 0.9f, 0.4f);
        break;
    case ST_TALK:
        if (chord_start) for (i = 0; i < 3; i++) note_on(I_PAD, ctone(c, i, 48), c->len, 0.6f, 0.3f + 0.2f * i);
        if (!talk_live && t == 2 && loop_count == 0 && talk_cur >= 0 && seg_pcm[talk_cur]) voice_pcm(seg_pcm[talk_cur], seg_len[talk_cur]);
        break;
    }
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
typedef struct { int tune, reps, bpm, transpose; double start, dur; } Entry;
static Entry ent_[5];
static int nent = 0, cur_ent = 0, in_gap = 0, ended = 0, cur_side = 0;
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
    if (!f) return;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    talk_script = malloc(n + 2);
    fread(talk_script, 1, n, f); talk_script[n] = 0;
    fclose(f);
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
            if (*line && talk_nsent[sec] < MAXSENT) { talk_aside[sec][talk_nsent[sec]] = (unsigned char)aside; talk_sent[sec][talk_nsent[sec]++] = line; }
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
    const char *melody, *chords = NULL;
    int key = 0, minor = 0, bar8 = 8;
    talk_live = 0; talk_done = 0; talk_voice = NULL;
    if (e->tune >= 200 && talker_available() && talk_nsent[e->tune - 200]) {
        talk_cur = e->tune - 200; talk_live = 1; talk_idx = 0; talk_next = 1.0;
        melody = "R:16"; chords = "C:16 Am:16 F:16 G:16";
    } else if (e->tune >= 200) {
        static char rbuf[32];
        talk_cur = e->tune - 200;
        talk_build(talk_cur);
        sprintf(rbuf, "R:%d", ((int)((double)seg_len[talk_cur] / rate_hz * 2) + 3) / 16 * 16 + 16);
        melody = rbuf; chords = "C:16 Am:16 F:16 G:16 C:16 Am:16 F:16 G:16 C:16 Am:16 F:16 G:16 C:16 Am:16 F:16 G:16";
    } else if (e->tune >= 100) {
        talk_cur = -1; melody = gen_penta(e->tune);
    } else {
        talk_cur = -1; melody = tunes[e->tune].melody; chords = tunes[e->tune].chords;
        key = tunes[e->tune].key; minor = tunes[e->tune].minor; bar8 = tunes[e->tune].bar8;
    }
    cur_song.bpm = e->bpm; cur_song.bar8 = bar8; cur_song.swing = tapes[cur].swing;
    cur_song.style = tapes[cur].style; cur_song.transpose = e->transpose;
    cur_song.melody = melody; cur_song.chords = chords ? chords : "";
    cur_bar8 = bar8;
    parse_song(&cur_song);
    if (!chords) harmonize(key, minor, bar8);
    if (e->tune >= 200) { song_ticks = chd[nchd - 1].start + chd[nchd - 1].len; }
    if (talk_live) song_ticks = 128;
    for (i = 0; i < nmel; i++) sum += mel[i].note;
    (void)sum;
    compute_tick_len();
}

static void build_side(int tp, int side)
{
    int i;
    double t = 0;
    nent = 0;
    for (i = 0; i < 5; i++) {
        Entry *e = &ent_[nent];
        int tune = tapes[tp].list[side][i], total = 0, n = 0, k;
        double one;
        const char *mel_s;
        memset(e, 0, sizeof *e);
        e->tune = tune;
        if (tune >= 200 && talker_available() && talk_nsent[tune - 200]) {
            e->bpm = 60; e->transpose = 0;
            one = talk_estimate(tune - 200);
            e->reps = 1000;                 /* the pad loops until the last sentence ends */
            e->start = t; e->dur = one; t += one + GAP; nent++;
            continue;
        } else if (tune >= 200) {
            e->bpm = 60; e->reps = 1; e->transpose = 0;
            talk_build(tune - 200);
            one = ((int)((double)seg_len[tune - 200] / rate_hz * 2) + 3) / 16 * 16 + 16;   /* eighths */
            one = one / 2 * 60.0 / e->bpm;
        } else {
            int base_bpm = tune >= 100 ? (tapes[tp].style == ST_LOUNGE ? 92 : 118) : tunes[tune].bpm;
            mel_s = tune >= 100 ? gen_penta(tune) : tunes[tune].melody;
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
                one = len8 / 2.0 * 60.0 / e->bpm;
            }
            k = n ? total / n : 72;
            e->transpose = 0;
            while (k + e->transpose < tapes[tp].lead - 6) e->transpose += 12;
            while (k + e->transpose > tapes[tp].lead + 6) e->transpose -= 12;
            if (tune == L_JASMINE && i > 2) e->transpose += 5;     /* second appearance in a new key */
            e->reps = (int)(52.0 / one + 0.5);
            if (e->reps < 1) e->reps = 1;
            if (e->reps > 4) e->reps = 4;
        }
        e->start = t;
        e->dur = one * e->reps;
        t += e->dur + GAP;
        nent++;
    }
    /* keep a side at five minutes or less */
    while (t > 300) {
        int longest = 0;
        for (i = 1; i < nent; i++) if (ent_[i].dur > ent_[longest].dur) longest = i;
        if (ent_[longest].reps <= 1) break;
        ent_[longest].dur = ent_[longest].dur / ent_[longest].reps * (ent_[longest].reps - 1);
        ent_[longest].reps--;
        t = 0;
        for (i = 0; i < nent; i++) { ent_[i].start = t; t += ent_[i].dur + GAP; }
    }
    side_len = t;
}

static int in_gap_flag(void) { return in_gap; }

static void start_entry(int i)
{
    cur_ent = i; in_gap = 0;
    load_entry(&ent_[i]);
    tick = 0; sample_in_tick = 0; loop_count = 0;
}

void music_load_side(int tp, int side)
{
    memset(v, 0, sizeof v);
    playing = 0; ended = 0;
    cur = tp; cur_side = side;
    if (tp < 0 || tp >= NUM_TAPES) { cur = -1; return; }
    build_side(tp, side);
    start_entry(0);
}

void music_load(int tp) { music_load_side(tp, 0); }
void music_set_tempo(int bpm) { tempo_override = bpm; if (cur >= 0) compute_tick_len(); }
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
    if (e->tune >= 200) return "XMAS TALK";
    if (e->tune >= 100) { static char b[32]; sprintf(b, "ORIGINAL TUNE #%d", e->tune - 100); return b; }
    return tunes[e->tune].name;
}
int music_track(void) { return cur_ent + 1; }

double music_pos(void)
{
    const Entry *e;
    if (cur < 0) return 0;
    if (ended) return side_len;
    e = &ent_[cur_ent];
    if (in_gap) return e->start + e->dur + (GAP - (double)gap_left / rate_hz);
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
        in_gap = 1; gap_left = (long)((ent_[i].start + ent_[i].dur + GAP - sec) * rate_hz);
    } else {
        double beats = (sec - ent_[i].start) * ent_[i].bpm / 60.0;
        tick = (int)(beats * 4);
        loop_count = tick / song_ticks;
        if (talk_live) {   /* jump to the matching sentence */
            talk_idx = (int)((sec - ent_[i].start) / ent_[i].dur * talk_nsent[talk_cur]);
            if (talk_idx >= talk_nsent[talk_cur]) talk_idx = talk_nsent[talk_cur] - 1;
            talk_next = tick / 4.0;
        }
    }
}

void music_render(float *L, float *R, int frames, int rate)
{
    int i, k;
    rate_hz = rate;
    if (cur < 0) return;
    for (i = 0; i < frames; i++) {
        float l = 0, r = 0;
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
                    for (t2 = ent_[0].start, k2 = 0; k2 < nent; k2++) { ent_[k2].start = t2; t2 += ent_[k2].dur + GAP; }
                    side_len = t2;
                    talk_live = 0;
                    tick = song_ticks * ent_[cur_ent].reps;
                }
                if (sample_in_tick <= 0) {
                    if (tick >= song_ticks * ent_[cur_ent].reps) {
                        int k2;
                        in_gap = 1; gap_left = (long)(GAP * rate_hz);
                        for (k2 = 0; k2 < NV; k2++) v[k2].released = 1;
                    } else {
                        on_tick(tick);
                        sample_in_tick += (long)tick_len[tick & 3];
                        tick++;
                    }
                }
                sample_in_tick--;
            }
        }
        for (k = 0; k < NV; k++) {
            Voice *x = &v[k];
            float s;
            if (!x->active) continue;
            if (!x->released && x->ins >= 0 && tick >= x->off_tick) x->released = 1;
            s = voice_sample(x);
            l += s * (1 - x->pan) * 1.4f;
            r += s * x->pan * 1.4f;
        }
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
        L[i] += l * 0.5f;
        R[i] += r * 0.5f;
    }
}
