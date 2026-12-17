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
        if(tail<=16 && maxx-minx<=5 && maxy-miny<=4) {
            RoomLight *a=&office[noffice++];a->image=image;a->n=tail;a->dark=dark;
            for(k=0;k<tail;k++){a->pos[k]=queue[k];a->on[k]=image[queue[k]];}
            a->next=8+(light_rand()%3200)*0.01f;
        }
    }
    free(seen);free(queue);
}
static void office_step(float t)
{
    int i,k;
    for(i=0;i<noffice;i++) if(t>=office[i].next) {
        RoomLight *a=&office[i];int on=(light_rand()%100)<72;
        for(k=0;k<a->n;k++)a->image[a->pos[k]]=on?a->on[k]:a->dark;
        a->next=t+9+(light_rand()%3600)*0.01f;
    }
}

typedef struct {float x,y,vx,vy,age,life;unsigned char hue,rocket;} NeedleSpark;
static NeedleSpark fireworks[112];
static int launch_left;
static float launch_at;
static void fireworks_add(int n){launch_left+=n;if(launch_left>32)launch_left=32;}
static void fireworks_queue(float t){(void)t;fireworks_add(3);}
static void firework_burst(float x,float y,int hue)
{
    int j,slot=0;
    for(j=0;j<28;j++) {
        float a=j*6.2831853f/28,vel=13+(light_rand()%120)*0.1f;
        while(slot<112 && fireworks[slot].life>0)slot++;
        if(slot==112)break;
        fireworks[slot++]=(NeedleSpark){x,y,cosf(a)*vel,sinf(a)*vel-3,0,1.7f+(light_rand()%90)*.01f,hue,0};
    }
}
static void fireworks_draw(float t,float dt,float off,int note)
{
    int ready=0,i,x=needle_x(off)+ndl_px,y=CITY_Y-3-ndl_h-pan_y+PAN(95);

    if(launch_left && t>=launch_at && pan_y<20 && camera.phase==2) {
        for(i=0;i<112;i++)if(fireworks[i].life<=0) {
            float target=x<60?60:x>TW-60?TW-60:x;
            if(x<0||x>=TW)x=(int)target;
            fireworks[i]=(NeedleSpark){x,y,(target-x)*.8f,-62,0,.55f,(unsigned char)(light_rand()%5),1};
            launch_left--;launch_at=t+.12f;break;
        }
    }
    if(dt>.08f)dt=.08f;
    for(i=0;i<112;i++) if(fireworks[i].life>0) {
        NeedleSpark *p=&fireworks[i];int px,py,c;
        p->age+=dt;p->x+=p->vx*dt;p->y+=p->vy*dt;
        if(p->age>=p->life) {
            if(p->rocket){
                /* Hold the apex until an audible note; one burst per onset. */
                p->vx=p->vy=0;
                if(!note)continue;
                {int free=0,k;for(k=0;k<112;k++)if(fireworks[k].life<=0)free++;if(free<27)continue;}
                {float bx=p->x,by=p->y;int hue=p->hue;p->life=0;firework_burst(bx,by,hue);note--;}
            }else p->life=0;
            continue;
        }
        if(!p->rocket)p->vy+=13*dt;
        px=(int)p->x;py=(int)p->y;
        c=P_BAUBLE+p->hue*6+(p->rocket?5:3+(int)(2*(1-p->age/p->life)));
        if(px>0 && px<TW-1 && py>0 && py<TH-4) {
            fb[py*TW+px]=c;
            if(p->rocket) {fb[(py+1)*TW+px]=P_STAR+9;fb[(py+2)*TW+px]=P_STAR+3;}
        }
    }
    for(i=0;i<112;i++)if(fireworks[i].rocket && fireworks[i].life>0 && fireworks[i].age>=fireworks[i].life)ready++;
    {int free=0;for(i=0;i<112;i++)if(fireworks[i].life<=0)free++;if(ready>free/27)ready=free/27;}
    note_arm(ready);
}
static void roof_beacon(int x,int y,float t,int phase)
{
    float s=.5f+.5f*sinf(t*1.25f+phase*1.7f);int g=(int)(s*s*s*4);
    if(x<1 || x>=TW-1 || y<1 || y>=TH-1)return;
    if(g>1){fb[y*TW+x-1]=P_BAUBLE+1;fb[y*TW+x+1]=P_BAUBLE+1;fb[(y-1)*TW+x]=P_BAUBLE+1;}
    fb[y*TW+x]=P_BAUBLE+g;
}
