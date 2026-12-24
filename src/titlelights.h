/* Runtime-only office switches and Needle fireworks; no additional art files. */
#define NROOMLIGHT 2048
typedef struct {
    unsigned char *image, on[16], dark, n;
    unsigned short pos[16];
    float next;
} RoomLight;
static RoomLight office[NROOMLIGHT];
static int noffice;
static unsigned light_seed=0x6122026;
static unsigned light_rand(void) { light_seed=light_seed*1664525u+1013904223u;return light_seed>>8; }
static int office_pixel(int c)
{
    int r=pal[c*3],g=pal[c*3+1],b=pal[c*3+2];
    return c && ((c>=P_WIN && c<P_WIN+8) ||
           (c>P_LM && c<=P_LM+26 && ((r>100 && g>60 && r>b+45) || (r>100 && g>120 && b>110))));
}
static void office_register(unsigned char *image,int w,int h)
{
    int size=w*h,p;
    unsigned char *seen=calloc(size,1);
    unsigned short *queue=malloc(size*sizeof *queue);
    if(!seen || !queue) {free(seen);free(queue);return;}
    for(p=0;p<size && noffice<NROOMLIGHT;p++) if(!seen[p] && office_pixel(image[p])) {
        int head=0,tail=1,k,minx=w,maxx=0,miny=h,maxy=0,dark=P_CITY+1;
        queue[0]=p;seen[p]=1;
        while(head<tail) {
            int at=queue[head++],x=at%w,y=at/w,nb[4]={at-1,at+1,at-w,at+w};
            if(x<minx)minx=x;
            if(x>maxx)maxx=x;
            if(y<miny)miny=y;
            if(y>maxy)maxy=y;
            for(k=0;k<4;k++) {
                int q=nb[k];
                if(q<0 || q>=size || (k==0 && !x) || (k==1 && x==w-1))continue;
                if(image[q] && !office_pixel(image[q]) && luma(image[q])<95)dark=image[q];
                if(!seen[q] && office_pixel(image[q])) {seen[q]=1;queue[tail++]=q;}
            }
        }
        /* Reject connected cornices/edges: only small, separate window panes. */
        if(tail>1 && tail<=16 && maxx-minx<=5 && maxy-miny<=4) {     /* and not single dots: a wall of those all switching reads as flicker */
            RoomLight *a=&office[noffice++];a->image=image;a->n=tail;a->dark=dark;
            for(k=0;k<tail;k++){a->pos[k]=queue[k];a->on[k]=image[queue[k]];}
            a->next=8+(light_rand()%3200)*0.01f;
        }
    }
    free(seen);free(queue);
}
static void __attribute__((noinline, optimize("Os"))) office_step(float t)
{
    int i,k;
    for(i=0;i<noffice;i++) if(t>=office[i].next) {
        RoomLight *a=&office[i];int on=(light_rand()%100)<72;
        for(k=0;k<a->n;k++)a->image[a->pos[k]]=on?a->on[k]:a->dark;
        a->next=t+9+(light_rand()%3600)*0.01f;
    }
}

typedef struct {float x,y,vx,vy,age,life;unsigned char hue,rocket;} NeedleSpark;
#define NFW 300                 /* sparks in the air at once */
#define NBURST 44
static NeedleSpark fireworks[NFW];
static unsigned char spk[NFW];      /* how a spark behaves: 0 plain, 3 twinkles out, 4 a falling shower, 5 crackles */
static int burst_kind;
static int launch_left;
static float launch_at;
static int aim_on,aim_fire,aim_x,aim_y,aim_hold,resc_sight;   /* [G]: the player's own rockets, sent where the mouse points */
static void fireworks_add(int n){launch_left+=n;if(launch_left>32)launch_left=32;}
/* The closing show: nineteen seconds of it, one or two at a time, and then a handful together. */
static void __attribute__((noinline, optimize("Os"))) fireworks_show(float age)
{
    static float next,was;
    if(age<was)next=.6f;        /* a new show, however long its first frame was */
    was=age;
    if(age<next || age>18)return;
    fireworks_add(age>16.5f?2:1+(light_rand()%4==0));
    next=age+(age>16.5f?.4f:.65f+(light_rand()%80)*.01f);
}
static float burst_x,burst_y;static int burst_new;      /* the last one to go off, for whoever was flying by */
static void __attribute__((noinline, optimize("Os"))) firework_burst(float x,float y,int hue)
{
    burst_x=x;burst_y=y;burst_new|=1;
    int j,slot=0,kind=light_rand()%6,two=light_rand()%5;       /* a double ring, a ball, a willow in two colours, a twinkler, a falling shower, a crackler */
    burst_kind=kind;
    for(j=0;j<NBURST;j++) {
        float a=j*6.2831853f/NBURST,vel=kind==1||kind==5?8+light_rand()%40:kind==4?10+light_rand()%22:(j%3?38:20)+(light_rand()%(kind==0?30:120))*.1f;
        while(slot<NFW && fireworks[slot].life>0)slot++;
        if(slot==NFW)break;
        spk[slot]=kind>2?kind:0;
        fireworks[slot++]=(NeedleSpark){x,y,cosf(a)*vel,sinf(a)*vel-(kind==2||kind==4?14:3),0,(kind==4?2.4f:kind==3?2.0f:1.5f)+(light_rand()%90)*.01f,kind==4?4:kind==2 && (j&1)?two:hue,0};
    }
}
static void __attribute__((noinline, optimize("Os"))) fireworks_draw(float t,float dt,float off,int note)
{
    int ready=0,i,x=needle_x(off)+ndl_px,y=CITY_Y-3-ndl_h-pan_y+PAN(95);

    if(launch_left && t>=launch_at && pan_y<20) {
        for(i=0;i<NFW;i++)if(fireworks[i].life<=0) {
            /* each its own way: anywhere across the sky, and to its own height */
            float target=90+light_rand()%(TW-180);
            if(x<0||x>=TW)x=(int)target;
            fireworks[i]=(NeedleSpark){x,y,(target-x)/.65f,-75-(int)(light_rand()%85),0,.65f,(unsigned char)(light_rand()%5),1};
            launch_left--;launch_at=t+.1f;break;
        }
    }
    if(aim_fire && pan_y<20) {
        for(i=0;i<NFW;i++)if(fireworks[i].life<=0) {
            if(x<0||x>=TW)x=aim_x;
            fireworks[i]=(NeedleSpark){x,y,(aim_x-x)/.5f,(aim_y-y)/.5f,0,.5f,(unsigned char)(light_rand()%5),2};break;
        }
        aim_fire=aim_hold=0;
    }
    if(dt>.08f)dt=.08f;
    for(i=0;i<NFW;i++) if(fireworks[i].life>0) {
        NeedleSpark *p=&fireworks[i];int px,py,c;
        p->age+=dt;p->x+=p->vx*dt;p->y+=p->vy*dt;
        if(p->age>=p->life) {
            if(p->rocket){
                /* Hold the apex until an audible note; one burst per onset. */
                if(p->rocket==2){float o=p->age-p->life;p->x-=p->vx*o;p->y-=p->vy*o;}      /* back to the spot it was aimed at: a long frame carries it past */
                p->vx=p->vy=0;
                if(!note && p->rocket!=2 && (sb_present() || fm_ready() || p->age<p->life+.7f))continue;      /* an aimed one goes off where it was sent, at once */
                {int free=0,k,q;for(k=0;k<NFW;k++)if(fireworks[k].life<=0)free++;
                 if(p->rocket==2)for(q=7;q>=0 && free<NBURST-1;q-=2)for(k=0;k<NFW && free<NBURST-1;k++)     /* an aimed one never waits: the oldest sparks make room */
                     if(!fireworks[k].rocket && fireworks[k].life>0 && fireworks[k].age*10>=fireworks[k].life*q){fireworks[k].life=0;free++;}
                 if(free<NBURST-1)continue;}
                {float bx=p->x,by=p->y;int hue=p->hue;p->life=0;if(p->rocket==2){audio_sfx(SFX_FIREWORK);burst_new=2;}else if(note)note--;firework_burst(bx,by,hue);
                 if(burst_kind==5)audio_sfx_at(SFX_CRACKLE,audio_rate()*2/5);}
            }else p->life=0;
            continue;
        }
        if(!p->rocket){
            if(spk[i]==4){p->vy+=30*dt;p->vx*=1-dt*1.4f;if(p->vy>34)p->vy=34;}     /* a shower: it slows, and pours down */
            else p->vy+=13*dt;
        }
        px=(int)p->x;py=(int)p->y;
        {float q=p->age/p->life;c=P_BAUBLE+p->hue*6+(p->rocket||q<.12f?5:q<.6f?4:q<.8f?3:2);
         if(!p->rocket && spk[i]==4)c=q<.5f?P_STAR+22:q<.8f?P_STAR+16:P_STAR+9;
         if(!p->rocket && spk[i]==3 && q>.35f){if(light_rand()%3)continue;c=P_BAUBLE+p->hue*6+5;}      /* winks on and off as it fades */
         if(!p->rocket && spk[i]==5 && q>.6f && px>1 && px<TW-2 && py>1 && py<TH-4 && light_rand()%4==0){  /* pops of white as it crackles */
             int ox=(int)(light_rand()%5)-2,oy=(int)(light_rand()%5)-2;fb[(py+oy)*TW+px+ox]=P_SNOW+11;continue;}}
        if(px>0 && px<TW-1 && py>0 && py<TH-4) {
            if(!p->rocket && spk[i]==4 && py<TH-8){fb[(py+2)*TW+px]=P_STAR+6;if(light_rand()&1)fb[(py+4)*TW+px]=P_STAR+3;}
            fb[py*TW+px]=c;
            if(!p->rocket){                     /* the streak behind it */
                int bx=(int)(p->x-p->vx*.07f),by=(int)(p->y-p->vy*.07f);
                if(p->age>.1f && bx>0 && bx<TW && by>0 && by<TH)fb[by*TW+bx]=c>P_BAUBLE+p->hue*6+2?P_BAUBLE+p->hue*6+2:c;
            }
            if(!p->rocket && p->age<p->life*.55f)fb[py*TW+px+1]=fb[(py+1)*TW+px]=c;
            if(p->rocket) {fb[(py+1)*TW+px]=P_STAR+9;fb[(py+2)*TW+px]=P_STAR+3;}
        }
    }
    for(i=0;i<NFW;i++)if(fireworks[i].rocket==1 && fireworks[i].life>0 && fireworks[i].age>=fireworks[i].life)ready++;
    {int free=0;for(i=0;i<NFW;i++)if(fireworks[i].life<=0)free++;if(ready>free/(NBURST-1))ready=free/(NBURST-1);}
    note_arm(ready);
}
static void roof_beacon(int x,int y,float t,int phase)
{
    float s=.5f+.5f*sinf(t*1.25f+phase*1.7f);int g=(int)(s*s*s*4);
    if(x<1 || x>=TW-1 || y<1 || y>=TH-1)return;
    if(g>1){fb[y*TW+x-1]=P_BAUBLE+1;fb[y*TW+x+1]=P_BAUBLE+1;fb[(y-1)*TW+x]=P_BAUBLE+1;}
    fb[y*TW+x]=P_BAUBLE+g;
}
