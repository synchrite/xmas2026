/* DOS-target regression harness for malformed input, deduplication and RAM
 * ownership. Runtime UI/playback is also exercised with XMAS.EXE /script.
 * Compile with function/data sections and gc-sections, linking src/lzma.c. */
#include "../src/imports.c"
static int registered;
void sb_prefill(void) {}
void music_import_place(int a,int b,int c,int d){(void)a;(void)b;(void)c;(void)d;}
void rack_refresh(void){}
void room_refresh_tapes(void){}
int music_import_add(Asset *a,const char *title,const unsigned char *raw,unsigned size,int gain,double seconds)
{(void)a;(void)title;(void)gain;(void)seconds;return module_size(raw,size)?400+registered++:-1;}
void music_load_imports(const int *q,int n){(void)q;(void)n;}
void music_load_one(int tp,int tune){(void)tp;(void)tune;}
void music_play(int on){(void)on;}
static void scan(const char *path)
{int guard=0;import_begin(path);while(import_busy() && guard++<1000)import_step();if(guard>=1000)exit(9);}
int main(int argc,char **argv)
{
    FILE *log=fopen("IMPTEST.LOG","w");int i,first,expected=argc>2?atoi(argv[2]):3,minbad=argc>3?atoi(argv[3]):3;unsigned bytes;
    if(argc<2)return 1;
    if(expected>3){
        int guard=0;unsigned char *raw;Asset *a;
        import_begin(argv[1]);while(import_busy() && !count && guard++<1000)import_step();
        import_cancel();if(count!=1)return 7;
        a=&items[0].song;raw=malloc(a->w*a->h);
        if(!raw || lzma_decode(a->packed,a->ncomp,raw,a->w*a->h,3,0,0)!=a->w*a->h)return 8;
        mod_unpack(raw,a->w*a->h);if(!module_size(raw,a->w*a->h))return 10;free(raw);
        fprintf(log,"partial pack cancel keeps first song independently in RAM\n");
    }
    scan(argv[1]);first=import_count();bytes=import_bytes();
    fprintf(log,"first count=%d bytes=%u bad=%d duplicates=%d\n",first,bytes,bad,dupes);
    if(first!=expected || bad<minbad){fprintf(log,"FAIL validation\n");fclose(log);return 2;}
    for(i=0;i<first;i++){
        if(import_kind(i)==IMPORT_TV){unsigned char image[128],pal[48];import_tv_palette(i,pal);import_tv_render(i,1,image,16,8);if(image[0]<PAL_TV0)return 3;}
        if(import_kind(i)==IMPORT_GAME && import_game_next(i,0,0)!=1)return 4;
    }
    scan(argv[1]);if(import_count()!=first || import_bytes()!=bytes)return 5;
    fprintf(log,"dedup count=%d bytes=%u duplicates=%d\n",count,used,dupes);
    scan("NO_SUCH_DIRECTORY");if(import_busy() || import_count()!=first)return 6;
    fprintf(log,"PASS malformed files skipped; duplicate scan stable; missing disk safe; all content retained in RAM\n");
    fclose(log);return 0;
}
