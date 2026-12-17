/* DOS-target tests for individual window timing and bounded firework pools. */
#include "../src/title.c"
unsigned char rom_font[256*16],rom_font8[256*8];
double now_seconds(void){return 0;}
int main(void)
{
    unsigned char image[64],original[64];int i,j,changed=0,burst=0;FILE *log;
    build_palette();memset(image,P_CITY+1,sizeof image);
    image[9]=image[10]=image[17]=image[18]=P_WIN+5;
    image[44]=image[45]=P_WIN+3;memcpy(original,image,64);
    noffice=0;office_register(image,8,8);if(noffice!=2)return 1;
    office_step(7.9f);if(memcmp(image,original,64))return 2;
    for(i=0;i<20;i++){
        office_step(50+i*50);
        for(j=0;j<64;j++){
            if(original[j]==P_CITY+1 && image[j]!=original[j])return 3;
            if(image[j]!=original[j])changed=1;
        }
    }
    if(!changed)return 4;
    memset(fireworks,0,sizeof fireworks);ndl_h=82;ndl_px=15;pan_y=0;
    fireworks_queue(0);
    for(i=0;i<500;i++){
        int active=0;fireworks_draw(i*.02f,.02f,0);
        for(j=0;j<112;j++)if(fireworks[j].life>0 && !fireworks[j].rocket)active++;
        if(active>=28)burst=1;
    }
    if(!burst || launch_left)return 5;
    for(j=0;j<112;j++)if(fireworks[j].life>0)return 6;
    log=fopen("LITTEST.LOG","w");fprintf(log,"PASS two independent window groups; no change before 8s; facade unchanged; three rockets burst and expire in bounded pool\n");fclose(log);return 0;
}
