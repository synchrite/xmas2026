/* Forced into every file of the web build (-include): what DJGPP's C library has that a
   WASI one spells differently. */
#ifndef WEBCOMPAT_H
#define WEBCOMPAT_H
#include <strings.h>
#define stricmp strcasecmp
#define strnicmp strncasecmp
#define execv(p, a) (web_restart(), -1)
void web_restart(void);
#endif
