/* Tiny shared, palette-only waterfront details. No bitmap or sound assets. */
static int boat_bx[3]={-999,-999,-999},boat_by[3],boat_bw[3];static float boat_joy[3]={-99,-99,-99},christmas_t;
static void __attribute__((optimize("Os"))) christmas_boats(float off,float t)
{
    int k,j;
    boat_at[0]=-999;christmas_t=t;
    for(k=0;k<3;k++)boat_bx[k]=-999;
    if(race_on==2)return;
    for(k=0;k<3;k++){
        int w=18+k*3,x;
        float at=fmodf(228+k*151+t*(k+2)-off*.14f,460);        /* (whichever sign, however long it has been running) */
        if(at<0)at+=460;
        x=(int)at-30;
        int y=SEA_Y+20+k*6+(int)(sinf(t*1.2f+k)*.7f),mast=x+w/2;
        if(y>=TH-4)continue;
        boat_bx[k]=x;boat_by[k]=y;boat_bw[k]=w;
        vfill(x+2,x+w-2,y,y+2,P_SNOW+5);vfill(x+4,x+w-4,y+2,y+3,P_CITY+1);
        vfill(x,x+w,y-1,y,P_WIN+2);
        if(k==0){
            boat_at[0]=mast;boat_at[1]=y;
            vfill(mast,mast+1,y-14,y,C_KERB);
            for(j=1;j<11;j++){int a=mast-j*6/11;vfill(a,a+1,y-12+j,y-11+j,P_SNOW+3);}
        }else{
            vfill(x+5,x+w-5,y-5,y,C_WALL);vfill(x+4,x+w-4,y-6,y-5,P_SNOW+4);
            vfill(x+7,x+10,y-4,y-2,P_WIN+5);vfill(x+w-10,x+w-7,y-4,y-2,P_WIN+5);
        }
        for(j=0;j<7;j++){
            int a=x+2+j*(w-4)/6,b=y-2-(k==0?(j<3?j:6-j)*4:4);
            int c=P_BAUBLE+((j+k)%3)*6+3+((int)(t*.7f+j+k)%5==0);
            if(t-boat_joy[k]<3)c=P_BAUBLE+((j+(int)(t*14))%5)*6+4+((j+(int)(t*20))&1);     /* cheered: they chase and twinkle */
            vfill(a,a+1,b,b+1,c);
            vfill(a+(int)(sinf(t*2+j)),a+1+(int)(sinf(t*2+j)),y+4+j%2,y+5+j%2,c-2);
        }
        vfill(x-6,x-1,y+3,y+4,P_SEA+2);
    }
}
static int plane_at[2]={-999,0};static float plane_hit=-99,touch_plane;
static void __attribute__((optimize("Os"))) airplane(float t)
{
    float q=fmodf(t+1,57),d=t-plane_hit;
    int x=TW+25-(int)(q*(TW+50)/22),y=58+PAN(35),j,c=1024,h;
    plane_at[0]=-999;
    if(q>22)return;
    if(d<q){y+=(int)(d*d*45);if(y>CITY_Y)return;}        /* hit in the aiming game: down it goes, turning over and over */
    else {plane_at[0]=x+9;plane_at[1]=y;}
    /* one crossing in three it rolls right over, wings through the vertical and back */
    if(q>8 && q<10 && lattice((int)((t+1)/57),3)<85)c=sintab[((int)((q-8)*512)+256)&1023];
    if(touch_plane>0&&t-touch_plane<1.6f)c=sintab[((int)((t-touch_plane)*640)+256)&1023];     /* clicked: over it goes */
    if(d<q)c=sintab[((int)(d*900)+256)&1023];
    vfill(x,x+18,y,y+1,P_SNOW+5);vfill(x+2,x+15,y-1,y,P_SNOW+3);
    h=4*c>>10;vfill(x+15,x+17,h>0?y-h:y,h>0?y:y-h+1,P_SNOW+4);
    for(j=0;j<4;j++){h=(j+1)*c>>10;vfill(x+7+j,x+9+j,y-h,y-h+1,P_SNOW+4);vfill(x+7+j,x+9+j,y+h,y+h+1,P_SNOW+3);}
    h=5*c>>10;vfill(x+10,x+11,y-h,y-h+1,P_BAUBLE+4);vfill(x+10,x+11,y+h,y+h+1,P_BAUBLE+16);
    if(fmodf(t,1.3f)<.1f)vfill(x+17,x+18,y-1,y+1,P_SNOW+11);
}
/* The Alaskan Way Viaduct: VIA_N spans from VIA0 in every LOOPW of the waterfront, most of the way across
   the skyline (owner, 21 Dec).  The car race's shortcut runs on its upper deck (titlerace.h). */
#define VIA0 120
#define VIA_N 24
static void __attribute__((optimize("Os"))) viaduct(float off)
{
    int first=(int)(off-camera.lost)/LOOPW-1,k,j;
    if(first<0)first=0;
    for(k=first;k<first+3;k++)for(j=0;j<VIA_N;j++){
        int world=k*LOOPW+VIA0+j*18,x=front_x(world,off),y=CITY_Y-12;
        if(front_x(world+18,off)-x!=18 || x>=TW || x+18<=0)continue;
        vfill(x,x+18,y-1,y,C_KERB);vfill(x,x+18,y,y+2,C_WALLD);
        vfill(x,x+18,y+4,y+5,C_KERB);vfill(x,x+18,y+5,y+7,C_WALLD);
        vfill(x+2,x+4,y+2,y+13,C_WALL);vfill(x+1,x+6,y+11,y+13,C_WALLD);
        vfill(x+7,x+11,y,y+1,C_LANE);
    }
}

