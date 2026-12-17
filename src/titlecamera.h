/* Loop choreography. Art remains indexed; camera scratch costs RAM only. */
static struct {int phase,manual;float start,gap,zoom,up,scroll,restart;} camera;
static float ease(float q){q=CLAMP01(q);return q*q*(3-2*q);}
static void camera_start(float t,int manual)
{if(!camera.phase){camera.phase=1;camera.start=t;camera.manual=manual;}}
static void camera_loop(float t)
{camera.phase=2;camera.start=t;camera.manual=0;}
static void camera_step(float t,float remaining,int active)
{
    float age=t-camera.start,q;
    camera.scroll=1;
    if(!camera.phase && remaining>0 && remaining<9)camera_start(t,0);
    age=t-camera.start;
    if(camera.phase==1){camera.gap=ease(age/6);camera.zoom=1+.55f*ease((age-2)/7);camera.scroll=1-ease(age/6);}
    if(camera.phase==2){camera.gap=1;camera.zoom=1.55f;camera.up=32*ease(age/3);camera.scroll=0;
        if(age>5 && !active){camera.phase=3;camera.start=t;return;}}
    if(camera.phase==3){q=ease(age/3);camera.zoom=1+.55f*(1-q);camera.up=32*(1-q);camera.scroll=0;pan_y=(int)(PAN_H*q);
        if(age>=3){camera.phase=4;camera.start=t;camera.restart=t;return;}}
    if(camera.phase==4){q=ease(age/6);pan_y=(int)(PAN_H*(1-q));camera.gap=1-q;camera.scroll=ease((age-3)/3);
        if(age>=6){camera.phase=0;camera.gap=0;camera.up=0;camera.zoom=1;}}
}
static int needle_x(float off)
{
    int x=170-(int)(off*.6f)%520;
    if(x<-48)x+=520;
    return (int)(x+(TW/2-ndl_px-x)*camera.gap);
}
static int camera_building(int x,int w)
{
    /* Move each half as a group: opening the gap never piles towers together. */
    return x+(int)((x+w/2<TW/2?-110:110)*camera.gap);
}
static void camera_apply(void)
{
    static unsigned char copy[TW*TH];short map[TW];int x,y,sy;float inv;
    if(camera.zoom<1.001f)return;
    memcpy(copy,fb,sizeof copy);inv=1/camera.zoom;
    for(x=0;x<TW;x++)map[x]=(short)(TW/2+(x-TW/2)*inv);
    for(y=0;y<TH;y++){
        sy=(int)(150-camera.up+(y-150)*inv);
        for(x=0;x<TW;x++)fb[y*TW+x]=sy>=0 && sy<TH?copy[sy*TW+map[x]]:0;
    }
}
