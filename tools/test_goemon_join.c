/* Offline DOS mixer test using the actual two tracker files. No sound-card driver. */
#include "../src/music.c"
const Asset *dat_find(const char *n){(void)n;return NULL;}
unsigned char *dat_song(const Asset *a){return a?a->pix:NULL;}
int fm_ready(void){return 0;}
int talker_available(void){return 0;}
short *talker_say(const char *s,int rate,int *n){(void)s;(void)rate;*n=0;return NULL;}
int speech_say(const char *s,short **p,int rate){(void)s;(void)rate;*p=NULL;return 0;}
void sb_prefill(void){}
void note_emit(int n){(void)n;}
static unsigned char data[2][4000000];
int main(void)
{
    Asset a[2];int j,i,queue[2]={400,401},first=-1;long samples=0;
    float l[256],r[256];short pcm[512];FILE *f,*log;double duration;
    for(j=0;j<2;j++){
        const char *name=j?"GOETHEME.MOD":"GOEFANF.MOD";
        f=fopen(name,"rb");if(!f)return 1;
        memset(&a[j],0,sizeof a[j]);a[j].pix=data[j];a[j].w=fread(data[j],1,4000000,f);a[j].h=1;fclose(f);
        sprintf(a[j].name,"ram%d",j);ram_music[j]=&a[j];
        mdt_[j]=(FmTune){a[j].name,j?"Goemon - Theme of Goemon":"Goemon - Title Fanfare",mod_length(data[j],a[j].w),-2,0,0,100};
    }
    nmdt=2;duration=mdt_[0].secs;music_load_imports(queue,2);
    if(ent_[0].gap!=0 || fabs(ent_[0].dur-3.87)>.0001 || ent_[1].gap!=3.0)return 2;
    f=fopen("JOIN.PCM","wb");
    for(j=0;j<1000;j++){
        memset(l,0,sizeof l);memset(r,0,sizeof r);
        /* Sample-at-a-time around the boundary records the exact switch. */
        for(i=0;i<256;i++){
            music_render(l+i,r+i,1,22050);
            if(cur_ent==1 && first<0)first=samples+i;
            pcm[i*2]=(short)(l[i]*16000);pcm[i*2+1]=(short)(r[i]*16000);
        }
        fwrite(pcm,2,512,f);samples+=256;
        if(first>=0 && samples>first+22050)break;
    }
    fclose(f);log=fopen("JOIN.LOG","w");
    fprintf(log,"fanfare length %.6f; next track at %.6f; configured tail=0 gap=0; normal gap=%.1f\n",duration,first/22050.0,ent_[1].gap);
    if(first<0 || fabs(first/22050.0-3.87)>.001){fprintf(log,"FAIL\n");fclose(log);return 3;}
    fprintf(log,"PASS next track follows tracker EOF at 3.87s without file padding, tail or gap; theme lead-in skipped\n");fclose(log);return 0;
}
