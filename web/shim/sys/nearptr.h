#ifndef WEB_NEARPTR_H
#define WEB_NEARPTR_H
#define __djgpp_conventional_base 0
static inline int __djgpp_nearptr_enable(void) { return 1; }
static inline void __djgpp_nearptr_disable(void) {}
#endif
