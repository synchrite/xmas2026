#ifndef WEB_PROCESS_H
#define WEB_PROCESS_H
#define P_WAIT 0
static inline int spawnl(int m, const char *p, ...) { (void)m; (void)p; return -1; }
#endif
