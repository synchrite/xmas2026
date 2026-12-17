#include <stdio.h>
#include <stdlib.h>
#include "../src/modplay.c"
static int hits,base,last=-1,bad;
static void hit(int frame){if(frame<0||frame>=512||base+frame<=last)bad=1;last=base+frame;hits++;}
int main(void){
    FILE *f=fopen("TEST.MOD","rb");unsigned char *d;long n;float l[512],r[512];int i;
    if(!f)return 1;fseek(f,0,2);n=ftell(f);rewind(f);d=malloc(n);if(!d||fread(d,1,n,f)!=n)return 2;fclose(f);
    mod_note_hook=hit;mod_length(d,n);if(hits)return 3;
    if(!mod_open(d,n,22050))return 4;
    for(i=0;i<512;i++){int made;memset(l,0,sizeof l);memset(r,0,sizeof r);base=i*512;made=mod_render(l,r,512);if(made<512)break;}
    f=fopen("TRKNOTE.LOG","w");fprintf(f,"hits=%d bad=%d\n",hits,bad);fprintf(f,"%s actual tracker note callbacks; offsets in rendered block; silent length measurement emits no events\n",hits>=3&&!bad?"PASS":"FAIL");fclose(f);return hits>=3&&!bad?0:5;
}
