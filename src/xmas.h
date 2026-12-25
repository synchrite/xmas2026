/* XMAS 2026 - shared declarations */
#ifndef XMAS_H
#define XMAS_H

#ifndef XMAS_BUILD
#define XMAS_BUILD "dev"          /* build.sh passes the real stamp on the command line */
#endif

#define SCR_W 800
#define SCR_H 600

/* ---- palette layout (matches tools/build_assets.py) ---- */
#define PAL_TRANSPARENT 0
#define PAL_BLACK       1
#define PAL_DGRAY       2
#define PAL_GRAY        3
#define PAL_LGRAY       4
#define PAL_WHITE       5
#define PAL_RED         6
#define PAL_AMBER       7
#define PAL_AMBERDIM    8
#define PAL_GREEN       9
#define PAL_NEEDLE      10
#define PAL_SNOW        11
#define PAL_SNOW2       12
#define PAL_YELLOW      13
#define PAL_BLUE        14
#define PAL_CYAN        15
#define PAL_FIRE0       16   /* 32 entries */
#define PAL_EMBER0      48   /* 16 entries */
#define PAL_BULB0       64   /* 4 groups x 6 hues */
#define PAL_GLINT0      88   /* 8 entries */
#define PAL_TV0         96   /* 16 entries */
#define PAL_GEN0        112  /* 144 scene colours */

typedef struct { int x, y, w, h; } Rect;

/* ---- assets ---- */
typedef struct {
    char name[16];
    int x, y, w, h, px, py;
    unsigned char *pix;      /* NULL for hotspots */
    const unsigned char *packed;    /* a song, left as it came off the disk until it is played (dat_song) */
    unsigned ncomp;
} Asset;

int  dat_load(const char *path);
int  dat_load_extra(const char *path);
const Asset *dat_get(const char *name);       /* fatal if missing */
const Asset *dat_find(const char *name);      /* NULL if missing */
unsigned char *dat_song(const Asset *a);      /* unpack this song and let the last one go; NULL if it cannot */
Rect dat_hot(const char *name);               /* hotspot rect, fatal if missing */
extern unsigned char dat_palette[768];        /* 8-bit RGB */
extern unsigned char dat_lite[256][4];        /* fire, tree, tv, glow weights */
void fatal(const char *fmt, ...);

/* ---- video ---- */
extern unsigned char *back;                   /* SCR_W*SCR_H back buffer */
enum { MODE_EGA, MODE_VGA, MODE_SVGA, MODE_COUNT };
int  vid_init(int mode);
int  vid_mode(void);
unsigned char *vid_half(int *pitch);       /* 400x300 doubled by the card, or NULL */
void vid_half_end(void);
void vid_zoom(int on);
void vid_leave(void);
int  vid_screenshot(const char *path);
void vid_shutdown(void);
void vid_present(const Rect *r);              /* copy rect of back buffer to VRAM */
void vid_setpal(const unsigned char *rgb8);   /* 256 entries, 8-bit components */
void vid_vsync(void);
int  vid_using_lfb(void);
unsigned char *vid_direct(int *pitch);      /* the card's memory, or NULL */

/* ---- drawing (all clipped to the current clip rect) ---- */
void gfx_clip(const Rect *r);
const Rect *gfx_clip_rect(void);
void gfx_blit(const Asset *a, int x, int y);          /* honours index 0 = transparent */
void gfx_blit_opaque(const Asset *a, int x, int y);
void gfx_blit_region(const Asset *a, int x, int y, const Rect *sub); /* opaque sub-rect */
void gfx_fill(int x, int y, int w, int h, int c);
void gfx_pixel(int x, int y, int c);
void gfx_line(int x0, int y0, int x1, int y1, int c);
void gfx_text(int x, int y, const char *s, int c);
void gfx_text_shadow(int x, int y, const char *s, int c);
void gfx_text8(int x, int y, const char *s, int c);
void gfx_blit_xform(const Asset *a, int dx, int dy, float ang, float sx, float sy);
void gfx_blit_burst(const Asset *a, int x, int y, float k);
void gfx_blit_remap(const Asset *a, int x, int y, const unsigned char *map);
int  pal_nearest(int r, int g, int b);
int  gfx_text_w(const char *s);
void gfx_load_font(void);
/* turned brass drawn in code (knob.c): sprites of d x d, index 0 outside */
void knob_make(unsigned char *dst, int d, float frac);
void reel_make(unsigned char *dst, int d, float ang);
int  rect_hit(const Rect *r, int x, int y);
int  rect_overlap(const Rect *a, const Rect *b);
Rect rect_union(const Rect *a, const Rect *b);

/* ---- dirty rectangles ---- */
void dirty_add(int x, int y, int w, int h);
void dirty_addr(const Rect *r);
void dirty_all(void);

/* ---- mouse ---- */
typedef struct { int x, y, buttons, pressed, released; } Mouse;
extern Mouse mouse;
int  mouse_init(void);
void mouse_poll(void);

/* ---- keyboard (held state from an INT 9 hook) ---- */
extern volatile unsigned char key_state[128];
extern volatile unsigned char key_hit[128];     /* set when a key goes down, cleared by whoever reads it: a tap shorter than a frame still counts */
#define KEYD(sc) (key_state[sc] || key_hit[sc])
void kb_init(void);
void kb_shutdown(void);
#define SC_ESC 0x01
#define SC_ENTER 0x1C
#define SC_CTRL 0x1D
#define SC_SPACE 0x39
#define SC_Z 0x2C
#define SC_X 0x2D
#define SC_P 0x19
#define SC_W 0x11
#define SC_A 0x1E
#define SC_S 0x1F
#define SC_D 0x20
#define SC_UP 0x48
#define SC_DOWN 0x50
#define SC_LEFT 0x4B
#define SC_RIGHT 0x4D
#define SC_ALT 0x38

/* ---- timing ---- */
double now_seconds(void);
void now_reset(void);

/* ---- audio ---- */
int  sb_init(void);
void sb_shutdown(void);
void sb_update(void);
void sb_prefill(void);                   /* call often: mixes finished halves */
void end_screen(void);               /* text-mode goodbye page shown at exit */
extern int title_half;
extern int title_saver_only;      /* XMAS /S: the intro as a screen saver and nothing else; any key or the mouse ends the program */
void title_run(int shots);           /* the demo intro, before the room appears */

/* ---- the Dandy PC's owner's manual (src/manual.c) ---- */
void manual_init(void);
void manual_open(void);
void manual_close(void);
int  manual_is_open(void);
void manual_key(int k);
void manual_click(int x, int y);
void manual_draw(void);

/* the cassette shells, drawn per tape (src/cass.c) */
const Asset *cass_art(int tape, int lit);
int  sb_present(void);
/* /perf: time spent per drawing stage this frame (seconds) */
extern int perf_on;
extern double perf_stage[12], perf_mark;
extern double perf_upd[8];
#define PERF(i) do { if (perf_on) { double n_ = now_seconds(); perf_stage[i] += n_ - perf_mark; perf_mark = n_; } } while (0)
void sb_fm_volume(float l, float r);    /* FM channel of the card's mixer, 0..1 */
void fm_init(void);
void fm_shutdown(void);
int  fm_ready(void);
void fm_service(int want, double pos, double ratio);
void fm_tick(void);                     /* between the slow parts of a frame, so an FM tune's notes are not held up by it */
void fm_select(const char *asset);   /* the tune the next fm_service calls play */
void music_fm_service(void);

typedef struct {
    float volume, bass, treble, balance; /* 0..1, 0.5 = flat / centre */
    int   mute;
    float vu_l, vu_r;                   /* 0..1 meter levels */
} AudioCtl;
extern AudioCtl actl;
void audio_init(int rate);
void audio_prepare(int n);     /* a slice of the sound effects, until all are made */
int  plat_nearptr(void);            /* near pointers to conventional memory, once */
int  audio_rate(void);              /* the rate the card is really playing at */
const char *sb_describe(void);
int  sb_irq_rate_x10(void);         /* blocks finished per second x10, -1 until measured */      /* what the card turned out to be, for the menu */
void audio_stop_pcm(void);
void audio_mix(short *out, int frames); /* stereo interleaved */
void audio_sfx(int which);
void audio_sfx_at(int which,int frames);
void note_arm(int n);
void audio_play_pcm(const short *pcm, int len, float gain);   /* mono 22050 Hz one-shot (the PC's singing) */
enum { SFX_CLICK, SFX_KEY, SFX_CHIME, SFX_STATIC, SFX_PURR, SFX_GONG, SFX_WHOOSH, SFX_CLUNK,
       SFX_JUMP, SFX_COIN, SFX_STOMP, SFX_POWER, SFX_DIE, SFX_LINE, SFX_CHOMP, SFX_SHOOT, SFX_BOOM,
       SFX_RATTLE, SFX_TING, SFX_BUMP, SFX_JINGLE, SFX_FIREWORK, SFX_CRACKLE, SFX_TOOT,
       SFX_CHIRP, SFX_CHITTER, SFX_COUNT };          /* the cardinal's cheer-cheer, the squirrel's scold */

/* music / tape transport */
#define NUM_SHELF1 9                 /* tapes on the painted rack */
#define NUM_TAPES 14                 /* ... and five more on the shelf drawn beside it */
extern const char *tape_titles[NUM_TAPES];
int  music_tape_used(int tape);     /* has this tape anything on it at all */
#define SECRET_TAPE 3                /* SECRET BONUS: hidden until the bird or squirrel drops it (props.c) */
extern int music_secret;            /* it has been found, this session (never saved) */
void cass_shelf_draw(void);         /* the little shelf of tapes beside the television */
void music_load(int tape);              /* -1 = none */
void music_load_side(int tape, int side);
int  music_ended(void);
int  music_side_empty(void);
const char *music_song_title(void);
int  music_track(void);
const char *music_side_title(int tape, int side, int i);    /* liner notes */
double music_entry_start(int i);       /* where track i of the loaded side starts, in seconds (-1 if none) */
void liner_animate(double t,int playing);
Rect liner_rect(void);
int  liner_hit(int x, int y);
int  liner_hover(int x, int y);
void liner_draw(const Rect *clip, int tape, const char *title, int side, int track, const char *status);
void music_set_tempo(int bpm);
void music_talk_script(const char *path);
void music_talk_service(void);
int  music_talk_status(const char **text, float *progress, float *level, int *aside);
void crt_draw(const Rect *clip);
int  crt_big_up(void);                    /* the enlarged talking PC is on the screen */
int  props_brush_held(void);
int  today_mmdd(void);                    /* month * 100 + day, from DOS */
void crt_update(void);
void crt_palette(unsigned char *pal);
double music_tempo_ratio(void);
int music_from_queue(void);         /* what is loaded came from a list (imports, a game), not from the tape in the deck */
void music_play(int on);
void music_seek(double seconds);
double music_pos(void);
double music_length(void);
extern float fw_gain;      /* how loud a firework is */
void music_render(float *l, float *r, int frames, int rate);
unsigned music_title_loops(void);
double music_title_remaining(void);
double music_title_start(void);         /* the title screen's module instead of the tape: seconds of one round, 0 if the disk has none */
void music_title_stop(void);
int  music_playing(void);

/* SBTALKER live voice (talker.c) */
int  talker_init(const char *exe_dir);
int  talker_available(void);
short *talker_say(const char *text, int out_rate, int *len);
short *talker_fit_pcm(const short *pcm, int n, int target);
short *talker_say_raw(const char *text, int out_rate, int *len);
short *talker_sing_pcm(const short *pcm, int n, const float *hz, const int *upto, int nseg, float vib, int *pre);
void talker_shutdown(void);
void talker_params(int *v, int set);
void say_line(const char *text);          /* say one short line now (room hints) */

/* speech */
int  speech_say(const char *phonemes, short **out_samples, int rate);

/* ---- settings ---- */
typedef struct { int gfx, sound, port, irq, dma, hdma, mouse, music, mpu, lasttune, colorprn, best[5]; } Config;
enum { MUSIC_FM, MUSIC_SYNTH, MUSIC_GM, MUSIC_MT32, MUSIC_XG, MUSIC_COUNT };   /* what plays the tape tunes */
extern Config cfg;
enum { CFG_GFX, CFG_SOUND, CFG_PORT, CFG_IRQ, CFG_DMA, CFG_HDMA, CFG_MUSIC, CFG_MOUSE, CFG_PRINTER, CFG_ITEMS };
void cfg_set_path(const char *exe_path);
int  cfg_load(void);
int  cfg_save(void);                 /* 0 if the file could not be written */
int  cfg_setup_screen(void);
void cfg_cycle(int item, int dir);
const char *cfg_value(int item);
const char *cfg_label(int item);

int  room_over_window(int x, int y);
void window_click(void);
int  room_window_open(void);
void room_window_keep(void);         /* hold it open while a visitor is inside */
void room_activity(void);
void room_unwrap_pc(void);
int  room_boxes_out(void);            /* the packing boxes are on the floor */
int props_cat_box(int go);           /* 1: the cat moves into the box on its side; 0: back to her rug */
int  props_cat_in_box(void);            /* the PC comes out of its present (if it has not already) */

/* ---- the Dandy PC ---- */
/* Zak McSanta and the Aliens: the Dandy PC's point-and-click adventure (zak.c) */
void zak_start(void);
int zak_title(void);                /* its title card is up */
void zak_stop(void);                /* leaves the title music behind */
void zak_update(double dt);
void zak_draw(int x, int y);             /* the top left corner of the PC's screen */
void zak_click(int x, int y);            /* already relative to that corner */

void pc_open(void);
void pc_close(void);
int  pc_is_open(void);
int  pc_covers(const Rect *r);
int  pc_opaque(Rect *o);              /* the part of the screen an open close-up hides completely */
int  games_opaque(Rect *o);
int  deck_opaque(Rect *o);
int  games_covers(const Rect *r);
void pc_update(double t, double dt);
void pc_draw(const Rect *clip);
void pc_key(int k);
int  pc_wants_pointer(void);
void pc_mouse(void);
int  pc_hover(int x, int y);
int  crt_hit(int x, int y);              /* the talk tape's little monitor: click it to open the PC */
void room_zzz(void);
void window_santa(void);

/* ---- Esc menu ---- */
enum { MENU_NONE, MENU_GFX, MENU_SOUND, MENU_MOUSE, MENU_SHOT, MENU_RESET, MENU_QUIT };
void menu_init(void);
void menu_open(void);
void menu_close(void);
int  menu_is_open(void);
int  menu_take_action(void);
void menu_status(const char *s);
void menu_key(int k);
int  menu_hover(int x, int y);
int  menu_mouse(void);
void menu_draw(const Rect *clip);
void mouse_ranges(void);
int  mouse_present(void);

/* ---- scene modules ---- */
void room_init(void);
void room_update(double t, double dt);
void room_draw(const Rect *clip);
int  room_click(int x, int y);
int  room_hover(int x, int y);
void room_palette(unsigned char *pal, double t);
extern float room_brightness;

void deck_init(void);
void deck_open(void);
void deck_close(void);
int  deck_is_open(void);
void deck_update(double t, double dt);
void deck_draw(const Rect *clip);
int  deck_mouse(void);                  /* returns 1 if it consumed input */
int  deck_hover(int x, int y);
void deck_insert(int tape);
void deck_stop(void);                    /* the computer takes the sound: park the transport */
int  deck_tape_needs_pc(int tape);       /* XMAS TALK, before the Dandy PC is unwrapped */

int  room_nes_on(void);
void room_sparkle(Rect r);
void room_star_burst(void);
void room_star_mode(int on);
void room_pet(void);

/* ---- animated props: cat, wall cards, ornaments, snack present ---- */
void props_init(void);
void props_update(double t, double dt);
void props_draw(const Rect *clip, int layer);
int  props_click(int x, int y);
int  props_hover(int x, int y);
void room_toast(Rect near, const char *msg);

/* ---- NES (Dandy Entertainment System) ---- */
void games_init(void);
void games_open(void);
void games_pick(int g);              /* start one game outright: the cartridge from under the tree */
void games_close(void);
void games_reset(void);
int  games_is_open(void);
int  games_music_on(void);            /* the platformer plays its own music; the tape waits */
void games_music_render(float *l, float *r, int frames, int rate);
void gmus_play(const char *lead, const char *harm, const char *bass, const char *drum, int bpm, int loop);
void gmus_stop(void);   /* the Dandy PC's adventure borrows the games' little synthesiser */
int  games_has_frame(void);
void games_update(double dt);
void games_draw(const Rect *clip);
int  games_mouse(void);
int  games_hover(int x, int y);
void games_key(int k);
void games_palette(unsigned char *pal48);
void games_tv_frame(unsigned char *d, int w, int h);      /* the game, shrunk to w x h */

void rack_init(void);
void rack_open(void);
void rack_close(void);
int  rack_is_open(void);
void rack_update(double t, double dt);
void rack_draw(const Rect *clip);
int  rack_mouse(void);
int  rack_hover(int x, int y);


/* Optional disk content: RAM only, discarded on program exit/reboot. */
enum { IMPORT_SONG=1, IMPORT_TV, IMPORT_GAME };
void import_begin(const char *path);
void import_step(void);
void import_cancel(void);
int import_busy(void);
int import_count(void);
int import_kind(int i);
const char *import_title(int i);
const char *import_status(void);
unsigned import_bytes(void);
void import_play_song(int i);
void music_import_place(int token,int tape,int side,int slot);
void rack_refresh(void);
void room_refresh_tapes(void);
void import_tv_palette(int i,unsigned char *pal);
void import_tv_render(int i,double t,unsigned char *dst,int w,int h);
const char *import_game_text(int i,int node);
const char *import_game_choice(int i,int node,int choice);
int import_game_next(int i,int node,int choice);
void music_load_imports(const int *queue,int n);
void music_load_one(int tape,int tune);
int music_shuffle(unsigned seed);
int music_game(int set);
int music_midi_add(Asset *a,const char *title,double seconds);   /* a MIDI file in RAM joins the round; -1 without a MIDI device */
const Asset *music_find(const char *name);
unsigned char *smf_flatten(const unsigned char *d, unsigned n, unsigned *out_len, double *secs);
int music_import_add(Asset *a,const char *title,const unsigned char *raw,unsigned size,int gain,double seconds);
void room_watch_import(int i);

/* Note-on timing for intro effects; no audio or image assets. */
void note_watch(int on);
void note_block(double at,int rate);
void note_emit(int frame);
void note_live(void);
void note_drums(int on);
double note_drum_last(void);
void note_drum(int frame);
extern void (*mod_drum_hook)(int frame);
int note_poll(double at);
extern void (*mod_note_hook)(int frame);
extern void (*mid_note_hook)(void);

#endif
