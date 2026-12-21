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

/* how long each song takes to get ready (every syllable spoken by SBTALKER and sung to its note),
   for web/tools/talklist.js; also lists the songs and the words as shown */
void web_sing_timing(void)
{
    extern double now_seconds(void);
    int i, j;
    if (!nitems) load_text();
    for (i = 0; i < nitems; i++) if (items[i].kind == 'G') {
        double t0 = now_seconds(), t;
        char shown[400] = "";
        sing_begin(i);
        for (j = 0; j < nsyl; j++) sing_make(j);
        t = now_seconds() - t0;
        for (j = 0; j < nsyl && strlen(shown) < 330; j++) { strcat(shown, syl[j].word); strcat(shown, " "); }
        printf("song %-34.34s %3d syllables %6.0f ms (%.1f ms each)\n   %.150s\n", items[i].title, nsyl, t * 1000, t * 1000 / (nsyl ? nsyl : 1), shown);
        sing_free(); sg_state = 0;
    }
}
