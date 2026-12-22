/* Offline contact sheet of the exact procedural cassette art/poses. */
#include <stdio.h>
#include "../src/liner.c"
static unsigned char canvas[800*600];
void gfx_pixel(int x,int y,int c){if(x>=0&&x<800&&y>=0&&y<600)canvas[y*800+x]=c;}
int main(void)
{
    static const char *names[]={"Mario Kart - Driver","EarthBound - Snowman","DKC - Ice Cave",
        "Super Metroid - Theme","Mega Man 3","Goemon - Title Fanfare","Street Fighter II",
        "Final Fantasy","Air Management - Opening","Pac-Man","Pokemon Center","Sim City",
        "Bubble Bobble","Parodius","Xmas"};
    int i,j;FILE *f;c_ink=1;c_red=2;c_marker=3;
    for(i=0;i<15;i++)for(j=0;j<4;j++){
        doodle_hash=art_hash(names[i]);doodle_t=j*3;cassette_doodle(100+j*140,56+i*38,names[i]);
    }
    f=fopen("DOODLES.RAW","wb");fwrite(canvas,1,sizeof canvas,f);fclose(f);return 0;
}
