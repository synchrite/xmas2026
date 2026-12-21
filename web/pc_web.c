/* The web build compiles src/pc.c through this file, so the voice recording list (web/tools)
   can walk the Dandy PC's own poems, stories and songs with its own code: every line the reader
   would say and every syllable the singer would ask SBTALKER for, exactly as it would ask. */
#include "../src/pc.c"

void web_talk_enum_pc(void)
{
    int i, j;
    double t = 1;
    if (!nitems) load_text();
    for (i = 0; i < nitems; i++) {
        if (items[i].kind == 'G') {
            sing_begin(i);
            for (j = 0; j < nsyl; j++) sing_make(j);
            sing_free(); sg_state = 0;
        } else {
            rd_item = i; rd_top = 0;
            nar_on = 1; nar_line = -2; nar_n = 0; nar_until = 0; nar_resume = 0;
            while (nar_on) { nar_step(t); t += 100; }
            rd_item = -1;
        }
    }
}
