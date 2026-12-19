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
unsigned music_title_loops(void){return 0;}
float fw_gain;
void audio_sfx(int w){(void)w;}
static int run(void)
{
    unsigned char image[64],original[64];int i,j,changed=0,burst=0;FILE *log;
    show_text=1;pressed='t';if(skipped(2)||show_text)return 14;
    pressed='T';if(skipped(2)||!show_text)return 15;
    fire_key=0;for(i=0;i<4;i++){pressed='f';if(skipped(2))return 16;}if(fire_key!=4)return 17;
    for(i=0;i<8;i++){pressed="cCaAxXsS"[i];if(skipped(2))return 21;if(show_tree!=(i!=0)||show_aurora!=(i!=2)||show_fire!=(i!=4)||saver!=(i==6))return 22;}
    show_fire=0;fire_key=0;pressed='f';if(skipped(2)||fire_key)return 23;show_fire=1;
    if(skipped(3)||saver||skipped(95)||saver||skipped(304)||saver!=2)return 30;   /* no longer after 90 s: a whole song, or five minutes */
    mouse.x=9;if(skipped(305)||saver)return 31;
    pressed=13;if(!skipped(2))return 18;
    for(i=0;i<4;i++){pressed=" z\33q"[i];if(skipped(2))return 26;}
    moon_at[0]=314;moon_at[1]=54;santa_at[0]=150;santa_at[1]=40;
    skipped(2);mouse.pressed=1;
    mouse.x=400;mouse.y=500;if(skipped(2))return 27;
    mouse.x=640;mouse.y=110;if(!skipped(2))return 28;
    mouse.x=200;mouse.y=80;if(!skipped(2))return 29;
    mouse.pressed=0;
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
    /* Betelgeuse at 8 pm on Christmas Eve, and an hour later: up, and to the right */
    build_sky();i=star[0].sx;j=star[0].sy;log=fopen("SKY.LOG","w");fprintf(log,"%d %d",i,j);
    sky_turn(0,1,SKY_LST+1);fprintf(log," %d %d\n",star[0].sx,star[0].sy);fclose(log);
    if(star[0].sx<=i || star[0].sy>=j)return 24;
    {int filled=0,corners=0;for(i=0;i<NPT;i++){filled+=pt[i].kind==4;corners+=pt[i].kind==5;}
     if(filled!=6*(PDOT-8) || corners!=48)return 7;}
    build_sleigh();{int cat=0,nose=0;for(i=0;i<nvox;i++){cat+=vox[i].group==7;nose+=vox[i].group==6 && vox[i].c==P_BAUBLE+4;}if(cat<30 || nose!=2 || nvox>=NVOX)return 8;}
    {   /* a whole ending: the lot is opened out of sight, the stop is dead on, and nothing jumps */
        float t,off=1000,was,v=0;int x,sx;
        ndl_h=82;ndl_px=15;camera_reset();memset(town,0,sizeof town);
        for(t=8;t<190;t+=.02f){
            float remain=90-t;int plan=camera.plan;
            was=off;if(remain<=0 && camera.phase==1)camera.due=1;
            camera_step(t,.02f,remain>0?remain:200,&off,0);
            if(off<was-.001f || off-was>1.3f || fabsf((off-was)/.02f-v)>6){log=fopen("CAM.LOG","w");fprintf(log,"t %.2f phase %d off %.2f was %.2f v %.2f speed %.2f target %.1f stop %.1f\n",t,camera.phase,off,was,v,camera.speed,camera.target,camera.stop_at);fclose(log);return 9;}
            v=(off-was)/.02f;
            if(camera.plan && !plan)for(x=(int)camera.cut;x<(int)camera.cut+700;x+=50)if(front_x(x,off)<TW)return 10;
            if(camera.phase==2){sx=needle_x(off)+ndl_px;if(sx<TW/2-2 || sx>TW/2+2)return 11;
                if(front_x((int)camera.cut-1,off)>=TW/2-GAP_W/2+1 || front_x((int)camera.cut,off)<TW/2+GAP_W/2-2)return 19;}
            if(camera.restart>0)break;
        }
        if(t>125 || t<112)return 20;
    }
    {   /* fireworks off: no stop, no lot, whatever was planned */
        float t,off=1000;camera_reset();show_fire=0;
        for(t=8;t<100;t+=.02f){camera_step(t,.02f,90-t>0?90-t:200,&off,0);if(camera.phase||camera.plan)return 25;}
        show_fire=1;
    }
    camera_reset();pan_y=0;
    memset(fireworks,0,sizeof fireworks);ndl_h=82;ndl_px=15;pan_y=0;
    fireworks_add(3);
    for(i=0;i<60;i++)fireworks_draw(i*.01f,.01f,0,0);
    for(j=0;j<NFW;j++)if(fireworks[j].life>0 && !fireworks[j].rocket)return 12;
    fireworks_add(4);if(launch_left<4)return 13;
    for(i=0;i<500;i++){
        int active=0;fireworks_draw(i*.02f,.02f,0,i%10==0);
        for(j=0;j<NFW;j++)if(fireworks[j].life>0 && !fireworks[j].rocket)active++;
        if(active>=NBURST)burst=1;
    }
    if(!burst || launch_left)return 5;
    for(j=0;j<NFW;j++)if(fireworks[j].life>0)return 6;
    log=fopen("LITTEST.LOG","w");fprintf(log,"PASS two independent window groups; no change before 8s; facade unchanged; filled parcels and corners; cat leader and nose; lot opened off screen, Needle centred in it, smooth stop; rapid requests retained; bursts wait for notes and expire in bounded pool\n");fclose(log);return 0;
}

int main(void){int code=run();FILE *f=fopen("LITCODE.LOG","w");fprintf(f,"%d\n",code);fclose(f);return code;}
