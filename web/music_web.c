/* The web build compiles src/music.c through this file, so the voice recording list (web/tools)
   can read the XMAS TALK tape's sentences as the tape engine split them. */
#include "../src/music.c"

void web_talk_enum_tape(void (*say)(const char *))
{
    int s, i;
    for (s = 0; s < 10; s++) for (i = 0; i < talk_nsent[s]; i++) say(talk_sent[s][i]);
}
