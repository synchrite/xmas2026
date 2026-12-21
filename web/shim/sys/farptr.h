#ifndef WEB_FARPTR_H
#define WEB_FARPTR_H
unsigned long web_bios_ticks(void);
static inline unsigned long _farpeekl(int sel, unsigned long a) { (void)sel; return a == 0x46C ? web_bios_ticks() : 0; }
static inline unsigned short _farpeekw(int sel, unsigned long a) { (void)sel; (void)a; return 0; }
static inline unsigned char _farpeekb(int sel, unsigned long a) { (void)sel; (void)a; return 0; }
static inline void _farpokeb(int sel, unsigned long a, unsigned char v) { (void)sel; (void)a; (void)v; }
static inline void _farpokew(int sel, unsigned long a, unsigned short v) { (void)sel; (void)a; (void)v; }
static inline void _farpokel(int sel, unsigned long a, unsigned long v) { (void)sel; (void)a; (void)v; }
#endif
