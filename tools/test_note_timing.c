#include <stdio.h>
#include "../src/notetime.c"
static double clock_t;static int sounds,offset;
double now_seconds(void){return clock_t;}
void audio_sfx_at(int which,int frames){if(which==SFX_FIREWORK){sounds++;offset=frames;}}
int main(void){
    FILE *f;
    note_watch(1);note_block(10.1,22050);note_arm(2);
    note_emit(2205);if(sounds!=1||offset!=2205||note_poll(10.19))return 1;
    note_emit(2205);if(sounds!=1)return 2;
    if(note_poll(10.201)!=1)return 3;
    note_block(10.4,22050);note_emit(0);if(note_poll(10.401)!=1||sounds!=2)return 4;
    note_watch(0);note_emit(0);if(sounds!=2)return 5;
    f=fopen("NOTETEST.LOG","w");fprintf(f,"PASS audible PCM lead and frame offset; chord dedup; two rapid requests on separate notes; disabled outside intro\n");fclose(f);return 0;
}
