/* Loop choreography.  About a minute before the song ends the camera picks the place where it
 * will stop: the next one that has the Needle in the middle of the picture.  An empty lot is put
 * into the waterfront there while that stretch is still off the right of the screen, so it
 * simply scrolls in with everything else.  Nothing on the ground ever moves sideways by itself.
 * The zoom then travels: the front buildings grow faster than the city behind and go out of the
 * frame on both sides, as they do when you move in between them.  Two scratch pictures of RAM. */
#define GAP_W 190
#define NO_GAME -999
static float game_want=NO_GAME;  /* a game sets the pace while it is on: px/s, negative goes back left */
static int show_fire=1;         /* [O] turns the fireworks off, and with them this whole ending */
static struct {
    int phase, plan, due;       /* 0 cruising, 1 stopping and closing in, 2 fireworks, 3 up to the stars; then 0, and the opening's own way down */
    float start, restart, zoom, fore, up, speed, stop_at, target, back, v0, hush, up0;
    float cut, lost;            /* where the empty lot is, and how much of them has gone by */
} camera;
static float ease(float q){q=CLAMP01(q);return q*q*(3-2*q);}
static void camera_reset(void){memset(&camera,0,sizeof camera);camera.zoom=camera.fore=1;camera.cut=-1;}
static int needle_x(float off)
{
    int x=170-(int)(off*.6f)%520;
    return x<-48?x+520:x;
}
static int lot_split(int x);
/* where this piece of the waterfront is on the screen */
static int front_x(int world,float off)
{
    return world-(int)(off-camera.lost)+(camera.cut>=0 && world>=(int)camera.cut?(int)(GAP_W+camera.back):0);
}
/* the other way: a place on the screen (as x + off - lost) to its piece of the waterfront; in the empty lot, the lot's edge */
static float front_world(float w)
{
    if(camera.cut>=0){float g=GAP_W+camera.back;if(w>=camera.cut+g)return w-g;if(w>camera.cut)return camera.cut;}
    return w;
}
/* A game wants the camera: a closing show only planned is called off, and its empty lot goes if nobody has seen it yet */
static int camera_hold;
static void camera_free(float off)
{
    camera.plan=0;
    if(camera.cut>=0 && camera.cut-(off-camera.lost)>=TW+30)camera.cut=-1;
}
static void __attribute__((noinline, optimize("Os"))) camera_step(float t,float dt,float remaining,float *off,int active)
{
    float age=t-camera.start,want=0,q;
    if(dt>.08f)dt=.08f;
    if(camera.cut>=0 && camera.cut+GAP_W+camera.back-(*off-camera.lost)<-8){camera.lost+=GAP_W+camera.back;camera.cut=-1;}
    if(!camera.phase){
        if(t-camera.restart>=7.2f)want=26;
        if(game_want>NO_GAME)want=game_want;
        if(!show_fire || game_want>NO_GAME || camera_hold){if(camera.plan)camera_free(*off);}
        else if(!camera.plan && camera.speed>20 && remaining>20 && remaining<75 && camera.cut<0){
            float first=(170+ndl_px-TW/2)/.6f,step=520/.6f,far=26*(remaining-6),at=first;
            int x,s;
            while(at<*off+TW+220 || at+step/2<*off+far)at+=step;
            x=(int)(at-camera.lost)+TW/2-GAP_W/2;
            s=lot_split(x);
            camera.target=at;camera.stop_at=t+remaining-3;camera.plan=1;
            camera.cut=s;camera.back=x-s;         /* back: the lot reaches back to the end of the last building */
        }
        if(camera.plan){
            float left=camera.stop_at-t,go=camera.target-*off;
            want=left>3.5f?go/(left-3):60;
            if(want>60)want=60;
            if(go<=camera.speed*3){camera.phase=1;camera.plan=0;camera.start=t-dt;camera.v0=go;age=dt;}
        }
    }
    if(camera.phase==1){                /* this covers exactly what was left, from the speed it had down to none */
        q=CLAMP01(age/6);*off=camera.target-camera.v0*(1-q)*(1-q);camera.speed=0;
        camera.hush=ease(age/3);
        q=ease((age-2.5f)/7);camera.zoom=1+.5f*q;camera.fore=1+1.5f*q*q;
        if(age>=9.5f || (camera.due && age>=8)){camera.phase=2;camera.start=t;age=0;}
    }else{
        camera.speed+=(want-camera.speed)*(1-expf(-dt));
        if(!camera.phase){*off+=camera.speed*dt;if(*off<camera.lost){*off=camera.lost;if(camera.speed<0)camera.speed=0;}}   /* back left only as far as the start */
    }
    if(camera.phase==2){
        camera.due=0;camera.up=30*ease(age/3);
        if(!show_fire || (age>20 && (!active || age>23))){camera.up0=camera.up;camera.phase=3;camera.start=t;age=0;camera.v0=camera.zoom;camera.target=camera.fore;}
    }
    if(camera.phase==3){
        q=ease(age/3.5f);camera.zoom=1+(camera.v0-1)*(1-q);camera.fore=1+(camera.target-1)*(1-q);
        camera.up=camera.up0*(1-q);pan_y=(int)(PAN_H*q);
        if(age>=3.5f){camera.phase=0;camera.restart=t;camera.hush=0;camera.zoom=camera.fore=1;camera.up=0;}
    }
}

static unsigned char cam_back[TW*TH],cam_front[TW*TH];
static void cam_scale(const unsigned char *src,float zoom,int solid)
{
    short map[TW];int x,y,sy,was=-1;float inv=1/zoom,up=camera.up*camera.zoom/zoom;
    for(x=0;x<TW;x++)map[x]=(short)(TW/2+(int)floorf((x-TW/2)*inv));
    for(y=0;y<TH;y++){
        unsigned char *d=fb+y*TW;const unsigned char *s;
        sy=(int)floorf(150-up+(y-150)*inv);
        if(sy<0)sy=0;
        if(sy>=TH)sy=TH-1;
        s=src+sy*TW;
        if(solid){
            if(sy==was)memcpy(d,d-TW,TW);
            else for(x=0;x<TW;x++)d[x]=s[map[x]];
            was=sy;
        }else for(x=0;x<TW;x++){unsigned char c=s[map[x]];if(c)d[x]=c;}
    }
}
