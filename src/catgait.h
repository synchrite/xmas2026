/* catgait.c: the cat's side-on walk and gallop, drawn by the program from cw_0 */
#ifndef CATGAIT_H
#define CATGAIT_H
#define CG_WALK_PX 71.9f      /* how far one walk cycle carries her */
#define CG_RUN_PX 274.1f      /* and one gallop */
#define CG_FRAMES 16          /* frames in a cycle */
int catgait_begin(const Asset *src);        /* once: from the painted step cw_0; 0 if it is not there */
int catgait_step(void);                     /* a slice of the work (one pass); 0 once both sets are made */
void catgait_finish(void);                  /* all of what is left, now */
const Asset *catgait_get(int run, int k);   /* frame k of the walk (run 0) or gallop (1): the nearest made, or NULL */
void catgait_size(int *w, int *h, int *px, int *py);    /* every frame's size and pivot */
int catgait_is(const Asset *a);             /* one of those frames? */
#endif
