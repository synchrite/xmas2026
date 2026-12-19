/* Optional floppy content. Stable, separately owned RAM; never appended to the
 * main asset table (the room retains pointers into that table). No disk writes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "xmas.h"
#include "lzma.h"
#include "modpack.h"
#define MAXIMPORT 64
#define RAMLIMIT (4UL*1024*1024)
typedef struct {
    Asset song;
    char title[40];
    unsigned char *data;
    unsigned size,hash;
    int kind,token;
} Imported;
static Imported items[MAXIMPORT];
static int count,busy,added,dupes,bad,song_midi,song_gain=100,song_tape=-2,song_side,song_slot;
static unsigned used;
static double song_seconds;
static DIR *directory;
static FILE *reading;
static unsigned char *read_buffer;
static unsigned read_total,read_at;
static int read_kind;
static char read_name[40];
static char root[256],status[80];
static unsigned char *pack,*pack_at;
static int pack_n;
static char *pack_titles;
static unsigned u16(const unsigned char *p){return p[0]|(p[1]<<8);}
static unsigned u32(const unsigned char *p){return u16(p)|(u16(p+2)<<16);}
static unsigned checksum(const unsigned char *p,unsigned n)
{unsigned h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;}
static int duplicate(unsigned hash,int kind)
{int i;for(i=0;i<count;i++)if(items[i].hash==hash && items[i].kind==kind)return 1;return 0;}
/* Validate all pattern/sample extents before handing a module to the player. */
static unsigned module_size(const unsigned char *d,unsigned n)
{
    char tag[5];int ch=0,i,patterns=0;unsigned size;
    if(n<1084 || !d[950] || d[950]>128)return 0;
    memcpy(tag,d+1080,4);tag[0]&=127;tag[4]=0;
    if(!strcmp(tag,"M.K.")||!strcmp(tag,"M!K!")||!strcmp(tag,"FLT4")||!strcmp(tag,"4CHN"))ch=4;
    else if(!strcmp(tag+1,"CHN") && tag[0]>='1' && tag[0]<='9')ch=tag[0]-'0';
    else if(!strcmp(tag+2,"CH") && tag[0]>='1' && tag[0]<='3' && tag[1]>='0' && tag[1]<='9')ch=(tag[0]-'0')*10+tag[1]-'0';
    if(!ch || ch>32)return 0;
    for(i=0;i<128;i++){if(d[952+i]>127)return 0;if(d[952+i]>patterns)patterns=d[952+i];}
    size=1084+(patterns+1)*64*ch*4;
    for(i=0;i<31;i++)size+=((d[42+i*30]<<8)|d[43+i*30])*2;
    return size<=n?size:0;
}
static void title_copy(char *dst,const unsigned char *src,int n)
{int i;for(i=0;i<n && i<39 && src[i];i++)dst[i]=(src[i]>=32 && src[i]<127)?src[i]:' ';dst[i]=0;while(i && dst[i-1]==' ')dst[--i]=0;}
static int valid_text(const unsigned char *p,int n)
{int i;for(i=0;i<n;i++){if(!p[i])return 1;if(p[i]!=10 && (p[i]<32 || p[i]>126))return 0;}return 0;}
static int accept(unsigned char *data,unsigned size,int kind,const char *title,
                  const unsigned char *compressed,unsigned comp,unsigned raw)
{
    Imported *a;unsigned hash=checksum(data,size),cost=compressed?comp:size;int i,token=-1;
    if(duplicate(hash,kind)){dupes++;return 0;}
    if(count==MAXIMPORT || cost>RAMLIMIT-used){bad++;return 0;}
    a=&items[count];memset(a,0,sizeof *a);a->data=compressed?NULL:data;a->size=size;a->kind=kind;a->hash=hash;
    title_copy(a->title,(const unsigned char *)title,39);
    if(!a->title[0])strcpy(a->title,"Untitled disk content");
    if(kind==IMPORT_SONG){
        sprintf(a->song.name,"ram%d",count);a->song.w=compressed?raw:size;a->song.h=1;
        a->song.pix=compressed?NULL:data;a->song.packed=NULL;a->song.ncomp=comp;
        if(compressed){
            unsigned char *copy=malloc(comp);
            if(!copy){bad++;return 0;}
            memcpy(copy,compressed,comp);a->song.packed=copy;
        }
        token=song_midi?music_midi_add(&a->song,a->title,song_seconds):music_import_add(&a->song,a->title,data,size,song_gain,song_seconds);
        if(token<0){free((void *)a->song.packed);bad++;return 0;}
        a->token=token;music_import_place(token,song_tape,song_side,song_slot);
    } else if(kind==IMPORT_GAME) {
        int nodes=u16(data+36);
        for(i=0;i<nodes;i++){
            unsigned char *q=data+38+i*340;
            if(!valid_text(q,240)||!valid_text(q+240,48)||!valid_text(q+290,48))return 0;
        }
    }
    count++;added++;used+=cost;return 1;
}
static void release_pack(void)
{
    free(pack);
    free(pack_titles);pack_titles=NULL;pack=NULL;pack_n=0;
}
void import_cancel(void)
{if(busy && added){rack_refresh();room_refresh_tapes();}if(busy)strcpy(status,"Scan stopped; loaded copies remain in RAM.");if(directory){closedir(directory);directory=NULL;}if(reading){fclose(reading);reading=NULL;}free(read_buffer);read_buffer=NULL;release_pack();busy=0;}
int import_count(void){return count;}
int import_kind(int i){return i>=0 && i<count?items[i].kind:0;}
const char *import_title(int i){return i>=0 && i<count?items[i].title:"";}
const char *import_status(void){return status;}
unsigned import_bytes(void){return used;}
int import_busy(void){return busy;}
void import_begin(const char *path)
{
    import_cancel();strncpy(root,path,sizeof root-1);root[sizeof root-1]=0;
    added=dupes=bad=0;busy=1;
    strcpy(status,"Loading from disk into RAM...");
}
static int open_pack(unsigned char *data,unsigned size)
{
    unsigned char *p,*table=NULL;unsigned table_raw=0,table_comp=0;int n,i;
    if(size<1800 || memcmp(data,"XM26",4) || u16(data+4)<1 || u16(data+4)>3)return 0;
    n=u16(data+6);if(!n || n>96)return 0;p=data+1800;
    for(i=0;i<n;i++){
        unsigned raw,comp;
        if((unsigned)(data+size-p)<38)return 0;
        raw=u32(p+30);comp=u32(p+34);
        if(u16(p+16)!=0 || !comp || raw>RAMLIMIT || comp>(unsigned)(data+size-p-38))return 0;
        if(!strncmp((char *)p,"modtunes2",16)){
            if(table)return 0;
            table=p+38;table_raw=raw;table_comp=comp;
        }
        p+=38+comp;
    }
    if(!table)return 0;
    pack_titles=malloc(table_raw+1);
    if(!pack_titles)return 0;
    if(lzma_decode(table,table_comp,(unsigned char *)pack_titles,table_raw,3,0,0)!=(int)table_raw){free(pack_titles);pack_titles=NULL;return 0;}
    pack_titles[table_raw]=0;
    pack=data;pack_at=data+1800;pack_n=n;
    return 1;
}
static void pack_step(void)
{
    unsigned char *p=pack_at,*raw;unsigned rawlen=u32(p+30),comp=u32(p+34),length;
    char title[40];const char *name=pack_titles;song_gain=100;song_seconds=0;song_tape=-2;song_side=song_slot=0;
    pack_at+=38+comp;pack_n--;
    if(!strncmp((char *)p,"mod",3) && p[3]>='0' && p[3]<='9'){
        raw=malloc(rawlen);
        if(!raw){bad++;goto finish_pack;}
        if(lzma_decode(p+38,comp,raw,rawlen,3,0,0)!=(int)rawlen || !module_size(raw,rawlen)) {free(raw);bad++;goto finish_pack;}
        mod_unpack(raw,rawlen);length=module_size(raw,rawlen);
        title_copy(title,raw,20);
        while(name && *name){
            const char *bar=strchr(name,'|'),*e=strchr(name,'\n');
            if(bar && (!e || bar<e) && bar-name<=15 && !strncmp(name,(char *)p,bar-name) && !p[bar-name]){
                const char *end=strchr(bar+1,'|');
                if(end && (!e || end<e)){
                    const char *g=end+1;int field,*fields[4]={&song_tape,&song_side,&song_slot,&song_gain};
                    title_copy(title,(unsigned char *)bar+1,end-bar-1);
                    song_seconds=strtod(end+1,NULL);
                    for(field=0;field<4 && g;field++){
                        const char *next=strchr(g,'|');g=next && (!e || next<e)?next+1:NULL;
                        if(g)*fields[field]=atoi(g);
                    }
                }
                break;
            }
            name=e?e+1:NULL;
        }
        accept(raw,length,IMPORT_SONG,title,p+38,comp,rawlen);
        free(raw);
    }
finish_pack:
    if(!pack_n)release_pack();
}
static void process_file(unsigned char *data,unsigned size,int kind,const char *filename)
{
    if(!kind){if(open_pack(data,size))return;free(data);bad++;return;}
    if(kind==IMPORT_SONG && size>4 && !memcmp(data,"MThd",4)){     /* a MIDI file: one checked track, for the MIDI device */
        unsigned length=0;unsigned char *flat=smf_flatten(data,size,&length,&song_seconds);
        char title[40];
        free(data);
        if(flat){
            title_copy(title,(const unsigned char *)filename,39);if(strrchr(title,'.'))*strrchr(title,'.')=0;
            song_midi=1;kind=accept(flat,length,IMPORT_SONG,title,NULL,0,0);song_midi=0;
            if(kind)return;
            free(flat);return;
        }
        bad++;return;
    }
    if(kind==IMPORT_SONG){
        unsigned length=module_size(data,size);song_gain=100;song_seconds=0;song_tape=-2;song_side=song_slot=0;
        if(length && !(data[1080]&128)){
            char title[40];
            if(length<(unsigned)size){unsigned char *trim=realloc(data,length);if(!trim){free(data);bad++;return;}data=trim;}
            title_copy(title,data,20);if(!title[0])title_copy(title,(unsigned char *)filename,39);
            if(accept(data,length,kind,title,NULL,0,0)){return;}
            free(data);return;
        }
    } else if(kind==IMPORT_TV && size>=92 && !memcmp(data,"DTV1",4)){
        unsigned w=u16(data+4),h=u16(data+6),frames=u16(data+8),fps=u16(data+10);
        if(w>=8 && w<=160 && h>=8 && h<=120 && !(w*h&1) && frames && frames<=256 && fps && fps<=20 &&
           size==92+(long)w*h/2*frames && valid_text(data+12,32)){
            if(accept(data,size,kind,(char *)data+12,NULL,0,0)){return;}
            free(data);return;
        }
    } else if(kind==IMPORT_GAME && size>=38 && !memcmp(data,"DGA1",4)){
        unsigned n=u16(data+36);int i,valid=n>0 && n<=64 && size==38+n*340 && valid_text(data+4,32);
        for(i=0;valid && i<(int)n;i++){
            unsigned char *q=data+38+i*340;unsigned a=u16(q+288),b=u16(q+338);
            if((a!=65535 && a>=n)||(b!=65535 && b>=n)||!q[0]||!valid_text(q,240)||!valid_text(q+240,48)||!valid_text(q+290,48)||(a!=65535 && !q[240])||(b!=65535 && !q[290]))valid=0;
        }
        if(valid){if(accept(data,size,kind,(char *)data+4,NULL,0,0)){return;}free(data);return;}
    }
    free(data);bad++;
}
void import_step(void)
{
    struct dirent *entry;char path[520];FILE *f;long size;int kind=0;
    if(!busy)return;
    if(busy==1){
        directory=opendir(root);busy=2;
        if(!directory){busy=0;strcpy(status,"No readable disk. Insert it and scan again.");}
        return;
    }
    if(reading){
        unsigned chunk=read_total-read_at;
        unsigned char *data;
        if(chunk>8192)chunk=8192;
        sb_prefill();
        if(fread(read_buffer+read_at,1,chunk,reading)!=chunk){fclose(reading);reading=NULL;free(read_buffer);read_buffer=NULL;bad++;return;}
        read_at+=chunk;
        snprintf(status,sizeof status,"Disk -> RAM: %.30s %u/%u KB",read_name,(read_at+1023)/1024,(read_total+1023)/1024);
        if(read_at==read_total){data=read_buffer;read_buffer=NULL;fclose(reading);reading=NULL;process_file(data,read_total,read_kind,read_name);}
        return;
    }
    if(pack){pack_step();return;}
    entry=readdir(directory);
    if(!entry){
        import_cancel();sprintf(status,"%d loaded, %d already in RAM, %d skipped",added,dupes,bad);return;
    }
    {const char *dot=strrchr(entry->d_name,'.');
     if(dot && (!stricmp(dot,".MOD") || !stricmp(dot,".MID")))kind=IMPORT_SONG;
     else if(dot && !stricmp(dot,".DTV"))kind=IMPORT_TV;
     else if(dot && !stricmp(dot,".DGA"))kind=IMPORT_GAME;
     else if(stricmp(entry->d_name,"GIFT2.DAT"))return;}
    snprintf(path,sizeof path,"%s%s%s",root,root[strlen(root)-1]=='\\'||root[strlen(root)-1]=='/'?"":"/",entry->d_name);
    snprintf(status,sizeof status,"Disk -> RAM: %.50s",entry->d_name);sb_prefill();
    f=fopen(path,"rb");if(!f){bad++;return;}
    if(fseek(f,0,SEEK_END) || (size=ftell(f))<0 || size>1474560){fclose(f);bad++;return;}
    rewind(f);read_buffer=malloc(size?size:1);
    if(!read_buffer){fclose(f);bad++;return;}
    reading=f;read_at=0;read_total=size;read_kind=kind;title_copy(read_name,(unsigned char *)entry->d_name,39);
}

void import_play_song(int i)
{
    int queue[64],n=0;
    if(import_kind(i)!=IMPORT_SONG)return;
    for(;i<count;i++)if(items[i].kind==IMPORT_SONG)queue[n++]=items[i].token;
    music_load_imports(queue,n);
}
void import_tv_palette(int i,unsigned char *pal)
{if(import_kind(i)==IMPORT_TV)memcpy(pal,items[i].data+44,48);}
void import_tv_render(int i,double t,unsigned char *dst,int w,int h)
{
    const unsigned char *d;unsigned sw,sh,frame;int x,y;
    if(import_kind(i)!=IMPORT_TV)return;
    d=items[i].data;sw=u16(d+4);sh=u16(d+6);frame=(unsigned)(t*u16(d+10))%u16(d+8);d+=92+frame*sw*sh/2;
    for(y=0;y<h;y++)for(x=0;x<w;x++){
        unsigned p=(y*sh/h)*sw+x*sw/w;dst[y*w+x]=PAL_TV0+((p&1)?d[p/2]&15:d[p/2]>>4);
    }
}
const char *import_game_text(int i,int node)
{return import_kind(i)==IMPORT_GAME && node>=0 && node<(int)u16(items[i].data+36)?(char *)items[i].data+38+node*340:"";}
const char *import_game_choice(int i,int node,int choice)
{const char *p=import_game_text(i,node);return *p?p+240+choice*50:"";}
int import_game_next(int i,int node,int choice)
{const char *p=import_game_text(i,node);return *p?(int)u16((const unsigned char *)p+288+choice*50):65535;}
