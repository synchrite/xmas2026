/* DJGPP's <pc.h> for the web build: port I/O goes to the emulated FM chip and the VGA status
   port (web_plat.c); the keyboard comes from the page. */
#ifndef WEB_PC_H
#define WEB_PC_H
unsigned char inportb(unsigned short port);
void outportb(unsigned short port, unsigned char v);
unsigned short inportw(unsigned short port);
void outportw(unsigned short port, unsigned short v);
int kbhit(void);
int getkey(void);
int getxkey(void);
#endif
