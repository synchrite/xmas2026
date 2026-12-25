/* catgait.c: the cat drawn by the program from her paintings cw_0, cf_0 and cb_0 */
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
int catgait_is(const Asset *a);             /* one of her drawn frames? */
int catgait_kind(const Asset *a);           /* 0 not hers, 1 side on (walk, gallop, held poses), 2 head-on, 3 tail-on */
void catgait_mouth(const Asset *a, int *dx, int *dy);  /* her mouth from the feet point on a side-on frame, facing right */
void catgait_mouthf(const Asset *a, float *dx, float *dy, float *tilt);    /* the same, and her head's tilt (radians, + = nose down) */
#define CG_VIEW_N 12          /* frames in a head-on or tail-on step cycle */
#define CG_VIEW_PX 40.0f      /* how far one such cycle carries her */
#define CG_RISE_N 10          /* steps of getting up: the curl melts into a sphinx, a stretch, standing */
#define CG_LIE_N 7            /* and of lying down */
#define CG_POSE_T 0.15f       /* seconds a step */
void catgait_views(const Asset *front, const Asset *back);  /* once: the paintings cf_0 and cb_0 */
void catgait_view_size(int back, int *w, int *h, int *px, int *py);
const Asset *catgait_view(int back, int k);  /* head-on (back 0) or tail-on step frame k, made now if need be */
const Asset *catgait_stand(void);           /* standing still */
const Asset *catgait_eat(int k);            /* lying up and eating: 0 on the way down, 1 head at the food, 2 a bite, 3 head up, chewing */
/* step k of getting up (lie 0) or lying down (1); curl is the sleeping painting with its top-left at (cx, cy)
   from the feet point, or NULL for no melt */
const Asset *catgait_rise(int lie, int k, const Asset *curl, int cx, int cy);
#endif
