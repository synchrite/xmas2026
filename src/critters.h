#ifndef CRITTERS_H
#define CRITTERS_H
enum { CR_BIRD, CR_SQUIRREL };
#define CR_SQ_RUN_N 12
#define CR_SQ_RUN_PX 60.0f
#define CR_SQ_CLIMB_N 8
#define CR_SQ_CLIMB_PX 32.0f
#define CR_BIRD_FLAP_N 8
#define CR_BIRD_HOP_N 6
#define CR_BIRD_HOP_PX 18.0f
enum { CRP_PERCH, CRP_PECK, CRP_LOOK, CRP_GLIDE, CRP_SIT, CRP_CHEW, CRP_EAT, CRP_REACH, CRP_N };
void critters_init(void);
int critters_step(void);                   /* draws one frame of them; 0 once all are made */
const Asset *critter_run(int k);
const Asset *critter_climb(int k);
const Asset *critter_flap(int k);
const Asset *critter_hop(int k);
const Asset *critter_still(int pose);
const Asset *critter_photo(int who);
const Asset *critter_tape(void);
#endif
