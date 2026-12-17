/* DOS-target tests for individual window timing and bounded firework pools. */
#define kbhit test_kbhit
#define getch test_getch
#include "../src/title.c"
unsigned char rom_font[256*16],rom_font8[256*8];
static int pressed;
int _conio_kbhit(void){return pressed!=0;}
int test_getch(void){int k=pressed;pressed=0;return k;}
Mouse mouse;
void mouse_poll(void){}
double now_seconds(void){return 0;}
void note_arm(int n){(void)n;}
static int run(void)
{
    unsigned char image[64],original[64];int i,j,changed=0,burst=0;FILE *log;
    show_text=1;pressed='t';if(skipped(2)||show_text)return 14;
    pressed='T';if(skipped(2)||!show_text)return 15;
    fire_key=0;for(i=0;i<4;i++){pressed='f';if(skipped(2))return 16;}if(fire_key!=4)return 17;
    pressed=13;if(!skipped(2))return 18;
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
    build_tree();
    {int filled=0,corners=0;for(i=0;i<NPT;i++){filled+=pt[i].kind==4;corners+=pt[i].kind==5;}
     if(filled!=708 || corners!=48)return 7;}
    build_sleigh();{int cat=0,nose=0;for(i=0;i<nvox;i++){cat+=vox[i].group==7;nose+=vox[i].group==6 && vox[i].c==P_BAUBLE+4;}if(cat<30 || nose!=2 || nvox>=NVOX)return 8;}
    camera.phase=0;camera.zoom=1;camera_start(0,0);camera_step(6,3,1);
    if(camera.scroll>.001 || camera.gap<.99)return 9;
    camera_loop(9);camera_step(12,100,1);if(camera.up<31 || camera.zoom<1.5)return 10;
    camera_step(15,100,0);camera_step(18,100,0);camera_step(18.1f,100,0);camera_step(24.2f,100,0);
    if(camera.phase || camera.zoom!=1)return 11;
    camera.gap=0;camera.phase=2;
    memset(fireworks,0,sizeof fireworks);ndl_h=82;ndl_px=15;pan_y=0;
    fireworks_queue(0);
    for(i=0;i<60;i++)fireworks_draw(i*.02f,.02f,0,0);
    for(j=0;j<112;j++)if(fireworks[j].life>0 && !fireworks[j].rocket)return 12;
    fireworks_add(4);if(launch_left<4)return 13;
    for(i=0;i<500;i++){
        int active=0;fireworks_draw(i*.02f,.02f,0,i%10==0);
        for(j=0;j<112;j++)if(fireworks[j].life>0 && !fireworks[j].rocket)active++;
        if(active>=28)burst=1;
    }
    if(!burst || launch_left)return 5;
    for(j=0;j<112;j++)if(fireworks[j].life>0)return 6;
    log=fopen("LITTEST.LOG","w");fprintf(log,"PASS two independent window groups; no change before 8s; facade unchanged; filled parcels and corners; cat leader and nose; smooth loop camera; rapid requests retained; bursts wait for notes and expire in bounded pool\n");fclose(log);return 0;
}

int main(void){int code=run();FILE *f=fopen("LITCODE.LOG","w");fprintf(f,"%d\n",code);fclose(f);return code;}
