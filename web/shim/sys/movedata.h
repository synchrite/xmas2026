#ifndef WEB_MOVEDATA_H
#define WEB_MOVEDATA_H
#include <string.h>
static inline void dosmemget(unsigned long a, unsigned long n, void *d) { (void)a; memset(d, 0, n); }
static inline void dosmemput(const void *s, unsigned long n, unsigned long a) { (void)s; (void)n; (void)a; }
#endif
