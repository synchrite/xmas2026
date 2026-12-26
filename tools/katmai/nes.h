/* A small NES (MMC3 cartridge) for KATMAI.EXE.  See README.txt. */
#ifndef KAT_NES_H
#define KAT_NES_H
#include <stdint.h>

#define NES_W 256
#define NES_H 240
#define NES_PITCH 272                 /* a row of the picture: 8 spare bytes, 256 pixels, 8 spare bytes */
#define NES_ROW(y) (nes_fb + (y) * NES_PITCH + 8)

/* buttons, as bits of nes_pad[] */
enum { NES_A = 1, NES_B = 2, NES_SELECT = 4, NES_START = 8, NES_UP = 16, NES_DOWN = 32, NES_LEFT = 64, NES_RIGHT = 128 };

extern uint8_t nes_ram[0x800];        /* the console's memory */
extern uint8_t nes_sram[0x2000];      /* the cartridge's memory, $6000-$7FFF (kept by its battery) */
extern uint8_t nes_fb[NES_H * NES_PITCH]; /* the picture: colour numbers 0-63 */
extern const uint8_t nes_rgb[64][3];  /* what the colour numbers look like */
extern uint8_t nes_pad[2];
extern int nes_frame_drawn;           /* some line of the last frame was drawn (the screen was on) */
extern unsigned long nes_instr;       /* instructions run, when built with NES_COUNT */

/* The file's bytes must stay where they are while the game runs.  0, or why it cannot be played.
   Before it, nes_pk_space must point at as many bytes as the file is long (the tiles, unpacked). */
extern uint16_t *nes_pk_space;
const char *nes_load(const uint8_t *file, long size);
/* Runs to the start of the next vertical blank.  draw 0 leaves the picture alone (the game runs the same).
   0 if the program ran into an instruction that does not exist. */
int nes_frame(int draw);

/* Sound: n more samples, unsigned 8 bit, at the rate given to nes_audio_rate. */
void nes_audio_rate(int hz);
void nes_audio(uint8_t *out, int n);

#endif
