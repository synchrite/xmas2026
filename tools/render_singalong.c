/* DOS review harness: use the real score parser, SBTALKER and syllable fitting
 * without opening the room. Compile with function/data sections and --gc-sections,
 * linking src/talker.c. Run beside SBTALKER.EXE and XMASCAP.DRV.
 * SINGREV.EXE SCORE.TXT "song title prefix" OUT.WAV
 * SCORE.TXT is the processed pctext (comments removed, same as the asset builder).
 */
#include "../src/pc.c"
static Asset score;
const Asset *dat_find(const char *name) { return !strcmp(name,"pctext") ? &score : NULL; }
int music_playing(void) { return 0; }
void music_play(int on) { (void)on; }
void audio_stop_pcm(void) {}
void sb_prefill(void) {}
static void le32(FILE *f, unsigned n) { fwrite(&n,4,1,f); }
int main(int argc, char **argv)
{
    FILE *f,*log; long size; int i,j,at=0,total=0,selected=-1,voiced=0;
    if(argc!=4) return 1;
    f=fopen(argv[1],"rb"); if(!f) return 2;
    fseek(f,0,SEEK_END);size=ftell(f);rewind(f);
    score.pix=malloc(size);score.w=size;score.h=1;
    fread(score.pix,1,size,f);fclose(f);load_text();
    for(i=0;i<nitems;i++) if(items[i].kind=='G' && !strncmp(items[i].title,argv[2],strlen(argv[2]))) {selected=i;break;}
    log=fopen("SINGREV.LOG","w");
    if(selected<0 || !talker_init("")) {fprintf(log,"FAIL song=%d voice=%d\n",selected,talker_available());fclose(log);return 3;}
    sing_begin(selected);
    for(i=0;i<nsyl;i++) {sing_make(i);if(syl[i].n)voiced++;}
    total=(int)((0.4+syl[nsyl-1].at+syl[nsyl-1].len8*sg_unit)*22050+0.5)+2205;   /* 0.4 s lead, as the program waits */
    f=fopen(argv[3],"wb"); if(!f) return 4;
    fwrite("RIFF",1,4,f);le32(f,36+total*2);fwrite("WAVEfmt ",1,8,f);le32(f,16);
    {unsigned short v=1;fwrite(&v,2,1,f);fwrite(&v,2,1,f);le32(f,22050);le32(f,44100);v=2;fwrite(&v,2,1,f);v=16;fwrite(&v,2,1,f);}
    fwrite("data",1,4,f);le32(f,total*2);
    {   /* mixed as the program plays them: each syllable starts its consonants pre samples early */
        int *mix=calloc(total,sizeof(int));
        for(i=0;i<nsyl;i++) {
            int s0=(int)((0.4+syl[i].at)*22050+0.5)-syl[i].pre;
            for(j=0;j<syl[i].n;j++) if(s0+j>=0 && s0+j<total) mix[s0+j]+=(int)(syl[i].pcm[j]*0.9f);
        }
        for(j=0;j<total;j++){short v=(short)(mix[j]>32767?32767:mix[j]<-32767?-32767:mix[j]);fwrite(&v,2,1,f);}
        at=total;free(mix);
    }
    fclose(f);fprintf(log,"PASS song=%s events=%d voiced=%d seconds=%.3f\n",items[selected].title,nsyl,voiced,at/22050.0);fclose(log);
    sing_free();talker_shutdown();return 0;
}
