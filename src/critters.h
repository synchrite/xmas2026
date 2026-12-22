#ifndef CRITTERS_H
#define CRITTERS_H
enum { CR_BIRD, CR_SQUIRREL };
#define CR_BIRD_FRAMES 8
#define CR_SQ_FRAMES 10
/* Right-facing code art: bird 46x36, feet (23,31); squirrel 72x54,
   feet (36,50), except climbing anchor (36,27).
   Bird: 0..3 flight, 4 perch, 5 peck, 6 land, 7 look.
   Squirrel: 0..5 bound, 6..7 nibble, 8..9 climb. */
void critters_init(void);
const Asset *critter_frame(int who, int k);
const Asset *critter_photo(int who);
const Asset *critter_tape(void);
#endif
