/* Tiny audible-note queue. PCM notes include the Sound Blaster's queued lead;
 * OPL notes are emitted when the hardware is keyed. Chords share one event. */
#include "xmas.h"
static double due[64],base,last;
static int head,tail,watch,ready,reserved,hz=22050;
void note_arm(int n){ready=n;}
void note_watch(int on){watch=on;head=tail=ready=reserved=0;last=-1;}
void note_block(double at,int rate){base=at;hz=rate;}
static void emit(double at,int frame)
{
    int next=(tail+1)&63;
    if(!watch || ready<=reserved || at-last<.09 || next==head)return;
    audio_sfx_at(SFX_FIREWORK,frame);reserved++;
    due[tail]=last=at;tail=next;
}
static int drums;static double drum_last=-9;
/* while somebody is setting off fireworks by hand, only the drums let them go */
void note_drums(int on){drums=on;}
double note_drum_last(void){return drum_last;}
void note_emit(int frame){if(!drums)emit(base+(double)frame/hz,frame);}
void note_drum(int frame){double at=base+(double)frame/hz;drum_last=at;if(drums)emit(at,frame);}
void note_live(void){if(!drums)emit(now_seconds(),0);}
int note_poll(double at)
{
    int n=0;
    while(head!=tail && due[head]<=at){reserved--;ready--;if(at-due[head]<.12)n++;head=(head+1)&63;}
    return n;
}
