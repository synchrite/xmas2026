/* Offline export of our own procedural title art, using the game's exact
 * drawing code and palette. Never reads or embeds SNES ROM data. */
#define TITLE_ASSET_EXPORT
#include "../src/title.c"
#include <dpmi.h>
#include <sys/movedata.h>
#include <stdlib.h>

unsigned char rom_font[256*16], rom_font8[256*8];
double now_seconds(void) { return 0; }

static void save(const char *name)
{
    FILE *f=fopen(name,"wb");
    if(!f) exit(2);
    fwrite(fb,1,sizeof fb,f); fclose(f);
}
int main(void)
{
    __dpmi_regs r;
    FILE *f;
    memset(&r,0,sizeof r);r.x.ax=0x1130;r.h.bh=3;__dpmi_int(0x10,&r);
    dosmemget(r.x.es*16+r.x.bp,128*8,rom_font8);
    build_palette();skyline_palette();
    f=fopen("TPAL.BIN","wb");fwrite(pal,1,sizeof pal,f);fclose(f);
#define BEGIN() memset(fb,0,sizeof fb)
    BEGIN();draw_needle(200,276,P_CITY+4,P_WIN+7);save("NEEDLE.RAW");
    BEGIN();draw_dome(200,276,P_SNOW+5,P_WIN+7);save("DOME.RAW");
    BEGIN();skyline_tower(180,49,154,1,5,0);save("COLUMBIA.RAW");
    BEGIN();skyline_tower(185,27,88,2,7,0);save("SMITH.RAW");
    BEGIN();skyline_tower(183,34,91,3,3,0);save("RAINIER.RAW");
    BEGIN();skyline_tower(174,53,116,4,2,0);save("THIRD.RAW");
    BEGIN();skyline_tower(180,35,124,5,6,0);save("UNION.RAW");
    BEGIN();skyline_tower(180,43,120,6,8,0);save("OFFICE.RAW");
    BEGIN();skyline_market(156,276);save("MARKET.RAW");
    BEGIN();skyline_near(0);save("NEAR0.RAW");
    BEGIN();skyline_near(-400);save("NEAR1.RAW");
    BEGIN();{
        int k;for(k=0;k<8;k++)skyline_tower(k*32,24+(k%3)*3,60+(k*29)%60,0,k,1);
    }save("FAR.RAW");
    return 0;
}
