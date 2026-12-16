/* Offline authoring capture: Needle/Dome geometry is exported to indexed PNGs;
 * ferry uses the live title routine. Compile with function/data sections and gc-sections. */
#include "../src/title.c"
#include "title_landmark_art.h"

unsigned char rom_font[256*16], rom_font8[256*8];
double now_seconds(void) { return 0; }

static void capture(const char *name)
{
    FILE *f=fopen(name,"wb");
    if(f){fwrite(fb,1,sizeof fb,f);fclose(f);}
}

int main(void)
{
    FILE *f;build_palette();
    f=fopen("ARTPAL.BIN","wb");if(f){fwrite(pal,1,sizeof pal,f);fclose(f);}
    memset(fb,0,sizeof fb);draw_needle(200,240,P_CITY+5,P_WIN+6);capture("ARTNEED.RAW");
    memset(fb,0,sizeof fb);draw_dome(200,240,P_CITY+5,P_WIN+6);capture("ARTDOME.RAW");
    memset(fb,0,sizeof fb);draw_ferry(134,225);capture("ARTBOAT.RAW");
    return 0;
}
