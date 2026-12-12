/* Stand-in for DJGPP's <pc.h> so midiplay.c can be compiled and tested on the build machine. */
#ifndef MOCK_PC_H
#define MOCK_PC_H
void mock_out(int port, int value);
int mock_in(int port);
#define outportb(p, v) mock_out((p), (v))
#define inportb(p) mock_in(p)
#endif
