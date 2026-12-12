/* FM tunes: which MIDI file fm.c plays (see fm.c, music.c).  The other fm_* functions are in xmas.h. */
#ifndef FM_H
#define FM_H
void fm_select(const char *asset);      /* name of the tune's entry in XMAS.DAT; cheap when it is already selected */
#endif
