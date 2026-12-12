#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "xmas.h"
unsigned char buffer[SCR_W*SCR_H], *back=buffer;
unsigned char rom_font[4096],rom_font8[2048];
int main(void) {
 static unsigned char p[90*120]; Asset a={0}; Rect r={0,0,800,600}; int i,k; clock_t start; unsigned long hash=0;
 for(i=0;i<sizeof p;i++) p[i]=(i%7)?(i%255+1):0;
 a.w=90;a.h=120;a.px=45;a.py=60;a.pix=p; gfx_clip(&r);
 start=clock(); for(k=0;k<20000;k++) gfx_blit_xform(&a,200+(k%100),200,0,1,1);
 for(i=0;i<sizeof buffer;i++) hash=hash*33+buffer[i];
 printf("elapsed=%.3f s hash=%lu\n",(double)(clock()-start)/CLOCKS_PER_SEC,hash); return 0;
}
