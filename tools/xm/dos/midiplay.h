/* Standard MIDI File player for DOS sound cards.  See midiplay.c. */
#ifndef MIDIPLAY_H
#define MIDIPLAY_H

enum {
    MID_NONE = 0,
    MID_OPL2,       /* AdLib, Sound Blaster 1.x/2.0/Pro: 9 FM voices at 388h          */
    MID_OPL3,       /* Sound Blaster Pro 2/16/AWE, Yamaha OPL3 cards: 18 FM voices    */
    MID_MPU,        /* any General MIDI synth on the MPU-401 port; also GS and XG
                       (SC-55, Yamaha XG, Sound Blaster Live and AWE via their DOS drivers) */
    MID_MT32,       /* Roland MT-32 on the MPU-401 port: programs and channels remapped */
    MID_XG          /* Yamaha XG on the MPU-401 port (DB50XG, MU series, YMF7xx): as MID_MPU, XG mode and effects */
};

int  mid_detect_opl(void);                 /* MID_NONE, MID_OPL2 or MID_OPL3            */
int  mid_detect_mpu(int port);             /* 1 if an MPU-401 answers at port (330h)    */
int  mid_open(int device, int mpu_port);   /* 1 on success                              */
void mid_close(void);                      /* silence and release the device            */
int  mid_play(const unsigned char *smf, unsigned long len, int loop);   /* format 0 file; data must stay valid */
void mid_stop(void);
void mid_update(unsigned long usec);       /* call often with the time since the last call;
                                              one call advances at most 100 ms of music     */
int  mid_playing(void);
void mid_live(int st, int a, int b);      /* one channel message straight to the device (live notes) */
void mid_seek(unsigned long ms);           /* after mid_play: jump, silently             */
unsigned mid_pulse(void);                  /* note-on velocities since the last call     */
void mid_master(int vol, int pan);         /* MIDI port: overall level 0..127, balance 0..127 (64 centre) */
int  mid_device(void);                     /* the open device, MID_NONE if none          */

#define MID_GM MID_MPU     /* General MIDI is the plain MPU-401 device */

#endif
