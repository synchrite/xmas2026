/* The opening scene knows what day it is (24 December 2026): the line along the foot opens with the days to go,
   Christmas Eve or Christmas Day; on those two nights Santa drops twice the presents; and if the program is running
   when Christmas Eve turns into Christmas Day, the Needle fires by itself for twelve seconds.  That frightens no reindeer.
   -DDATE_TEST=20 plays midnight 20 seconds in. */
static int day_is = 0;                /* month * 100 + day, 0 not asked yet */
static float day_party = -1, day_next = 0, day_rocket = 0;
static char day_line[96];
#if !defined(DATE_TEST) && defined(__EMSCRIPTEN__)
#include <time.h>
#elif !defined(DATE_TEST) && defined(__wasm__)
int web_date(void);                   /* the HTML5 port: the browser's local date (web_plat.c) */
#elif !defined(DATE_TEST)
#include <dpmi.h>
#endif

static int __attribute__((noinline, optimize("Os"))) day_ask(float t)
{
#ifdef DATE_TEST
    return t < DATE_TEST ? 1224 : 1225;
#elif defined(__wasm__)
    (void)t; return web_date();
#elif defined(__EMSCRIPTEN__)
    time_t n = time(0); struct tm *m = localtime(&n); (void)t;
    return (m->tm_mon + 1) * 100 + m->tm_mday;
#else
    __dpmi_regs r;                    /* DOS's own date; libc's would cost the floppy four kilobytes */
    (void)t; memset(&r, 0, sizeof r); r.h.ah = 0x2A; __dpmi_int(0x21, &r);
    return r.h.dh * 100 + r.h.dl;
#endif
}

int today_mmdd(void) { return day_ask((float)now_seconds()); }

static void __attribute__((noinline, optimize("Os"))) day_step(float t)
{
    if (t >= day_next || !day_is) {
        int was = day_is, d = day_is = day_ask(t);
        const char *s = "";
        day_next = t + 5;
        if (was == 1224 && d == 1225) day_party = t + 12;
        if (d == 1224) s = "IT'S CHRISTMAS EVE!  SANTA IS ON HIS WAY!     ";
        else if (d == 1225) s = "IT'S CHRISTMAS DAY!     ";
        else if (d == 1231 || d == 101) s = "HAPPY NEW YEAR!     ";
        day_line[0] = 0;
        if (d > 1200 && d < 1224) sprintf(day_line, "%d DAYS TO CHRISTMAS!     ", 1225 - d);
        strcat(strcat(day_line, s), "MERRY CHRISTMAS 2026!     ");
    }
    if (t < day_party && t >= day_rocket && !camera.phase && !race_on && !resc.game && !kat.st) { fire_key++; man_t = t; day_rocket = t + .3f; }
}
