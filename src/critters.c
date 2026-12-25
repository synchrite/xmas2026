/* Painted visitors. Source rectangles/joints: paint_hazel.py, paint_ruby.py.
   All frames are built once in RAM. Stance heels move by -distance, never
   interpolated with the swinging joints; paws retain their ground orientation.
   Run 60/12=5 px, climb 32/8=4 px, hop 24/6=4 px per frame. */
#include "xmas.h"
#include "critters.h"
#include <math.h>
#include <string.h>
#define CR_PI 3.14159265358979323846f
#define W 136
#define H 104
#define N (CR_SQ_RUN_N+CR_SQ_CLIMB_N+CR_BIRD_FLAP_N+CR_BIRD_HOP_N+CRP_N+3)
typedef struct { float x,y; } V;
/* Sheet rectangles and source joints are integral, all below 128 (paint_hazel.py). */
typedef struct { signed char x,y,w,h,ax,ay,bx,by; } Part;
/* Separate parts have at least two transparent pixels between their rectangles. */
static const Part SQ[]={
 {1,1,42,30,13,17,31,14}, {46,1,30,28,7,21,24,19},
 {1,34,60,30,3,15,57,15}, {79,1,11,16,5,4,5,12},
 {93,1,16,20,5,3,5,16}, {64,34,22,24,10,7,11,19},
 {89,34,26,22,6,3,6,19}};
static const Part BD[]={                    /* paint_ruby.py: body, head, tail, spread wing, face from the front */
 {1,1,38,28,12,16,31,8}, {42,1,30,34,11,28,24,22},
 {1,32,38,14,34,5,3,10}, {75,1,40,46,30,6,9,43}, {42,37,26,34,13,28,13,1}};
static const Asset *source[2];
static Asset frames[N],*dst;
static unsigned char pixels[N][W*H],shade[256];
static int ready,made;
static unsigned char done[N];
#ifdef CRITTERS_MEASURE
static int tracking,capture,mg,mf,mp;
extern void critters_raster(int gait,int frame,int paw,int x,int y,int c);
static void track(int gait,int frame,int paw,int active)
{mg=gait;mf=frame;mp=paw;tracking=active;}
#else
#define track(g,f,p,a) ((void)0)
#endif
static V v(float x,float y){V p;p.x=x;p.y=y;return p;}
static float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
/* IEEE single rounding avoids the x87 control-word switch on every C cast.
   Coordinates are tiny (well inside 2^21), as in the cat's rasterizer. */
static int irn(float x)
{union {float f;int i;} u;u.f=x+12582912.0f;return u.i-0x4b400000;}
static int ifl(float x){int i=irn(x);return i>x?i-1:i;}
static int rnd(float x){return ifl(x+.5f);}
static float fract(float x){return x-ifl(x);}
static float wave(float t){return sinf(t*2*CR_PI);}
static V mix(V a,V b,float t){return v(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t);}
static void pixel(int x,int y,int c)
{
 if(x>=0&&y>=0&&x<dst->w&&y<dst->h){
  dst->pix[y*dst->w+x]=(unsigned char)c;
#ifdef CRITTERS_MEASURE
  if(tracking&&capture)critters_raster(mg,mf,mp,x-dst->px,y-dst->py,c);
#endif
 }
}
static void dot(float x,float y,int c){pixel(rnd(x)+dst->px,rnd(y)+dst->py,c);}
static void line(V a,V b,int c)
{
 int i,n=ifl(fabsf(b.x-a.x)+fabsf(b.y-a.y))+1;
 for(i=0;i<=n;i++){V q=mix(a,b,(float)i/n);dot(q.x,q.y,c);}
}
static int color(int r,int g,int b){return pal_nearest(r,g,b);}
static void start(int i,int w,int h,int px,int py)
{
 dst=frames+i;memset(dst,0,sizeof(*dst));strcpy(dst->name,"critter");
 dst->w=w;dst->h=h;dst->px=px;dst->py=py;dst->pix=pixels[i];
 memset(dst->pix,0,(unsigned)(w*h));
}
/* Inverse nearest sampling: every output pixel is visited, no forward splat gaps.
   Pivot and scale are independent of the part's enclosing transparent margin. */
static void part(int who,const Part *p,V at,float angle,float sx,float sy,int far)
{
 float cs=cosf(angle),sn=sinf(angle),x0=1e6f,y0=1e6f,x1=-1e6f,y1=-1e6f;
 int i,x,y,lo,hi,top,bot;
 const Asset *src=source[who];
 for(i=0;i<4;i++){
  float u=(float)(((i&1)?p->w:0)-p->ax),z=(float)(((i&2)?p->h:0)-p->ay);
  float xx=at.x+u*sx*cs-z*sy*sn,yy=at.y+u*sx*sn+z*sy*cs;
  if(xx<x0)x0=xx;
  if(xx>x1)x1=xx;
  if(yy<y0)y0=yy;
  if(yy>y1)y1=yy;
 }
 lo=ifl(x0)+dst->px;hi=-ifl(-x1)+dst->px;
 top=ifl(y0)+dst->py;bot=-ifl(-y1)+dst->py;
 if(lo<0)lo=0;
 if(top<0)top=0;
 if(hi>dst->w)hi=dst->w;
 if(bot>dst->h)bot=dst->h;
 for(y=top;y<bot;y++)for(x=lo;x<hi;x++){
  float dx=x+.5f-dst->px-at.x,dy=y+.5f-dst->py-at.y;
  int u=ifl((dx*cs+dy*sn)/sx+p->ax),z=ifl((-dx*sn+dy*cs)/sy+p->ay),c;
  if(u<0||z<0||u>=p->w||z>=p->h)continue;
  c=src->pix[(p->y+z)*src->w+p->x+u];if(!c)continue;
  if(far)c=shade[c];
  pixel(x,y,c);
 }
}
static void bone(int who,const Part *p,V a,V b,float width,int far)
{
 float dx=b.x-a.x,dy=b.y-a.y,ux=(float)(p->bx-p->ax),uy=(float)(p->by-p->ay);
 float len=sqrtf(dx*dx+dy*dy),orig=sqrtf(ux*ux+uy*uy);
 /* All limb art bones are nearly vertical; body is nearly horizontal. */
 float ang=atan2f(dy,dx)-atan2f(uy,ux);
 part(who,p,a,ang,fabsf(ux)>fabsf(uy)?len/orig:width,
      fabsf(ux)>fabsf(uy)?width:len/orig,far);
}
static V ik(V a,V b,float l1,float l2,float side)
{
 float dx=b.x-a.x,dy=b.y-a.y,r=sqrtf(dx*dx+dy*dy),c;
 if(r<.01f)r=.01f;
 if(r>l1+l2-.1f){float s=(r+.1f)/(l1+l2);l1*=s;l2*=s;}
 c=atan2f(dy,dx)+side*acosf(clamp((l1*l1+r*r-l2*l2)/(2*l1*r),-1,1));
 return v(a.x+l1*cosf(c),a.y+l1*sinf(c));
}
/* Tail's painted length is wrapped round a five-joint curve. Nearest projection
   gives continuous coverage at bends; the strip's pale fringe stays its own. */
static void tail(const V *q)
{
 int x,y,i,lo=dst->w,hi=0,top=dst->h,bot=0;float lengths[5]={0,0,0,0,0};const Part *p=SQ+2;
 for(i=0;i<5;i++){                        /* nothing further than 15.5 from the curve is ever drawn (best>240) */
  int a=ifl(q[i].x)+dst->px,b=ifl(q[i].y)+dst->py;
  if(a-17<lo)lo=a-17;
  if(a+18>hi)hi=a+18;
  if(b-17<top)top=b-17;
  if(b+18>bot)bot=b+18;
 }
 if(lo<0)lo=0;
 if(top<0)top=0;
 if(hi>dst->w)hi=dst->w;
 if(bot>dst->h)bot=dst->h;
 for(i=0;i<4;i++){float dx=q[i+1].x-q[i].x,dy=q[i+1].y-q[i].y;
  lengths[i+1]=lengths[i]+sqrtf(dx*dx+dy*dy);}
 for(y=top;y<bot;y++)for(x=lo;x<hi;x++){
  float wx=x+.5f-dst->px,wy=y+.5f-dst->py,best=1e9f,along=0,across=0;
  int u,z,c;
  for(i=0;i<4;i++){
   float dx=q[i+1].x-q[i].x,dy=q[i+1].y-q[i].y,l=lengths[i+1]-lengths[i];
   float raw=((wx-q[i].x)*dx+(wy-q[i].y)*dy)/(l*l);
   float t=clamp(raw,0,1);
   float ex=wx-q[i].x-t*dx,ey=wy-q[i].y-t*dy,d=ex*ex+ey*ey;
   if(((i==0&&raw<0)||(i==3&&raw>1))&&d>4)continue;
   if(d<best){best=d;along=lengths[i]+t*l;across=(ex*dy-ey*dx)/l;}
  }
  u=ifl(p->ax+(p->bx-p->ax)*along/lengths[4]);z=ifl(p->ay+across);
  if(best>240||u<0||u>=p->w||z<0||z>=p->h)continue;
  c=source[1]->pix[(p->y+z)*source[1]->w+p->x+u];if(c)pixel(x,y,c);
 }
}
static void leg(V root,V foot,int hind,int far,float pawangle)
{
 V knee=ik(root,foot,hind?13.0f:9.0f,hind?16.0f:13.0f,hind?-1.0f:1.0f);
 Part shin=SQ[hind?6:4],paw=shin;
 int split=hind?16:13;
 bone(1,SQ+(hind?5:3),root,knee,far?.85f:1.0f,far);
 /* Lower coat overlaps both joints. Split off the last rows as a rigid paw:
    articulated shin rotation cannot drag a planted toe across the ground. */
 shin.h=(signed char)(split+2);shin.w=(signed char)(hind?11:9);bone(1,&shin,knee,foot,far?.85f:1.0f,far);
 paw.y=(signed char)(paw.y+split);paw.h=(signed char)(paw.h-split);
 paw.ax=paw.bx;paw.ay=(signed char)(paw.by-split);
#ifdef CRITTERS_MEASURE
 capture=1;
#endif
 part(1,&paw,foot,pawangle,1,1,far);
#ifdef CRITTERS_MEASURE
 capture=0;
#endif
}
/* Duty phase is linear in distance, including the wrap. Swing is a smooth
   Hermite return and sinusoidal clearance. Planting measured by preview's
   CRITTERS_MEASURE instrumentation, using the actual rasterized paw part. */
static V contact(float t,float offset,float duty,float lead,float travel,float lift)
{
 float p=fract(t-offset),u,x,y;
 if(p<duty){x=lead-travel*p;y=-2;}
 else {u=(p-duty)/(1-duty);x=lead-travel*duty+travel*duty*u*u*(3-2*u);
  y=-2-lift*sinf(CR_PI*u);}
 return v(x,y);
}
#ifdef CRITTERS_MEASURE
/* Host instrumentation only: no shipping code or data. */
extern void critters_contact(int gait,int frame,int paw,int planted,float x,float y);
static void measure(int gait,int frame,int paw,int down,V p)
{critters_contact(gait,frame,paw,down,p.x,p.y);}
#else
#define measure(g,f,p,d,q) ((void)0)
#endif
static void squirrel(int mode,int k)
{
 /* hip, shoulder, neck; near hind, near fore, far hind, far fore paw; five tail joints */
 static const signed char held[4][24]={
  {-5,-12,5,-29,9,-33, -6,-2,17,-21,-12,-2,14,-22, -12,-10,-23,-13,-28,-29,-24,-45,-33,-55},
  {-5,-12,5,-29,9,-33, -6,-2,21,-31,-12,-2,19,-32, -12,-10,-23,-13,-28,-29,-24,-45,-33,-55},
  {-9,-14,11,-14,20,-10, -6,-2,19,-2,-12,-2,14,-2, -15,-15,-27,-19,-32,-34,-27,-49,-36,-59},
  {-4,-18,1,-39,5,-44, -6,-2,19,-50,-12,-2,15,-51, -10,-17,-22,-18,-29,-32,-28,-48,-38,-56}};
 static const float angles[4]={0,.1f,.55f,-.35f};
 float t=(float)k/(mode==1?CR_SQ_CLIMB_N:CR_SQ_RUN_N),a=0;
 V hip,sh,head,feet[4],q[5];int j;
 if(mode==0){
  float gather=cosf(2*CR_PI*t),rise=4*wave(t-.15f);
  hip=v(-8+5*gather,-18-rise);sh=v(14-4*gather,-17+2.5f*gather-rise);
  head=v(sh.x+5,sh.y-3);a=-.12f*gather;
  for(j=0;j<4;j++){
   float off=(j&1)?.5f:0;off+=(j>=2)?.083333333f:0;
   feet[j]=contact(t,off,.25f,(j&1)?13.0f:18.0f,CR_SQ_RUN_PX,(j&1)?12.0f:16.0f);
   measure(0,k,j,fract(t-off)<.25f,feet[j]);
  }
  q[0]=v(hip.x-5,hip.y);q[1]=v(-21,-25+4*wave(t));
  q[2]=v(-32,-32+5*wave(t-.12f));q[3]=v(-43,-31+6*wave(t-.22f));
  q[4]=v(-52,-23+6*wave(t-.3f));
 }else if(mode==1){
  hip=v(-2,11);sh=v(0,-10);head=v(2,-16);a=-1.35f;
  for(j=0;j<4;j++){
   float off=(j&1)*.5f+(j>=2?.5f:0),p=fract(t-off),u;
   feet[j]=v(j>=2?19.0f:17.0f,((j&1)?-20:2)+CR_SQ_CLIMB_PX*p);
   if(p>=.5f){u=(p-.5f)*2;feet[j].x-=6*sinf(CR_PI*u);
    feet[j].y=((j&1)?-20:2)+16-16*u*u*(3-2*u);}
   measure(1,k,j,p<.5f,feet[j]);
  }
  q[0]=v(-5,16);q[1]=v(-10,29);q[2]=v(-20,38);
  q[3]=v(-32,36);q[4]=v(-38,26+2*wave(t));
 }else{
  const signed char *p=held[mode-CRP_SIT-2];
  hip=v(p[0],p[1]);sh=v(p[2],p[3]);head=v(p[4],p[5]);
  for(j=0;j<4;j++)feet[j]=v(p[6+j*2],p[7+j*2]);
  for(j=0;j<5;j++)q[j]=v(p[14+j*2],p[15+j*2]);
  a=angles[mode-CRP_SIT-2];
 }
 tail(q);
 for(j=3;j>=2;j--){
  track(mode,k,j,mode<2);
  leg((j&1)?sh:hip,feet[j],!(j&1),1,mode==1?-CR_PI/2:0);
 }
 bone(1,SQ,hip,sh,1,0);
 for(j=0;j<2;j++){
  track(mode,k,j,mode<2);
  leg((j&1)?sh:hip,feet[j],!(j&1),0,mode==1?-CR_PI/2:0);
 }
 track(0,0,0,0);
 part(1,SQ+1,head,a,1,1,0);
 if(mode==CRP_CHEW+2)for(j=0;j<4;j++)dot((float)(23+(j&1)),(float)(-31-j/2),color(87+j*9,47,23));
 if(mode==CRP_EAT+2){for(j=0;j<6;j++)dot((float)(34+j%3*2),(float)(-1-j/3),color(87+j*4,47,23));}
}
/* A bird's leg: down and back to the ankle, forward to the foot, three toes ahead and one behind. */
static void shank(V hip,V foot,int far)
{
 int c=far?color(74,34,27):color(117,54,45),l=far?c:color(167,86,50);
 V ankle=v((hip.x+foot.x)*.5f-3,(hip.y+foot.y)*.5f-.5f);
 line(hip,ankle,c);line(v(hip.x+1,hip.y),v(ankle.x+1,ankle.y),l);
 line(ankle,foot,c);line(v(ankle.x+1,ankle.y),v(foot.x+1,foot.y),l);
#ifdef CRITTERS_MEASURE
 capture=1;
#endif
 line(v(foot.x-3,foot.y),v(foot.x+6,foot.y),c);
 dot(foot.x+3,foot.y-1,l);
#ifdef CRITTERS_MEASURE
 capture=0;
#endif
}
static void bird(int mode,int k)
{
 float t=(float)k/(mode==0?CR_BIRD_FLAP_N:CR_BIRD_HOP_N),tilt=0,dy=0,headangle=0;
 int air=mode==0||mode==CRP_GLIDE+2,peck=mode==CRP_PECK+2;
 float beat=mode==0?wave(t):0;
 V body,head,foot[2];int j;
 if(mode==0){dy=-2*beat;tilt=.20f+.05f*wave(t+.25f);}
 if(mode==CRP_GLIDE+2)tilt=.16f;
 if(mode==1){float p=fract(t);dy=p<.33334f?0:-10*sinf(CR_PI*(p-.333333f)/.666667f);}
 body=v(-7,-18+dy);head=v(10,-25+dy);
 if(air){body.y-=1;head=v(13,-21+dy);headangle=.10f;}
 if(peck){body=v(-8,-17);tilt=.34f;head=v(14,-13);headangle=.80f;}
 for(j=1;j>=0;j--){
  V hip=v(-1.0f+j*6,-10+dy);
  foot[j]=v(j*7.0f,-1);
  if(mode==1){foot[j]=contact(t,0,.33333334f,4.0f+j*7,CR_BIRD_HOP_PX,9);
   foot[j].y+=1;measure(2,k,j,t<.33333334f,foot[j]);}
  if(air){hip=v(-4.0f+j*4,-11+dy);foot[j]=v(-11.0f+j*4,-6+dy);}
  track(2,k,j,mode==1);
  shank(hip,foot[j],j);
 }
 track(0,0,0,0);
 part(0,BD+2,v(peck?-13.0f:-15.0f,(peck?-24.0f:-18.0f)+dy),peck?.42f:air?.04f+.05f*beat:-.20f,1,1,0);
 if(air)part(0,BD+3,v(5,-24+dy),mode==0?1.05f+beat*1.5f:1.35f,.9f,mode==0?.45f+.5f*fabsf(beat):.6f,1);     /* the far wing */
 part(0,BD,body,tilt,1,1,0);
 if(mode==CRP_LOOK+2)part(0,BD+4,v(11,-25),-.06f,1,1,0);
 else part(0,BD+1,head,headangle,1,1,0);
 if(air)part(0,BD+3,v(1,-22+dy),mode==0?.75f+beat*1.6f:1.0f,1,mode==0?.45f+.55f*fabsf(beat):.7f,0);
}
/* Close portraits use the very same coat/head rectangles, enlarged and cropped. */
static void photo(int who)
{
 static const unsigned short letters[9]={27565,2927,18862,2905,23533,1899,3671,1395,25751};
 static const unsigned char words[2][5]={{0,1,2,3,255},{4,5,6,7,8}};
 int x,y,i,b,paper=color(226,220,204),ink=color(62,47,35);
 for(y=0;y<47;y++)for(x=0;x<42;x++){
  int c=paper;
  if(x==41||y==46)c=color(161,149,128);
  if(x>=3&&x<39&&y>=3&&y<35){
   if(who){float glow=0;int j;
    for(j=0;j<5;j++){float dx=(float)x-(6+j*19%33),dy=(float)y-(6+j*11%27);
     glow+=30*expf(-(dx*dx+dy*dy)/14);}
    c=color(23+ifl(glow),43+ifl(glow*.65f),27);}
   else {c=color(17,25+y/3,43+y/2);
    if((x*13+y*7)%71==0)c=PAL_SNOW2;
    if(x==8||y==11)c=color(59,49,41);}
  }
  pixel(x,y,c);
 }
 if(who){part(1,SQ,v(3,42),-.75f,1.2f,1.2f,0);
  part(1,SQ+1,v(11,29),-.08f,1.2f,1.2f,0);}
 else{part(0,BD,v(6,42),-.35f,1.25f,1.25f,0);
  part(0,BD+1,v(16,31),0,1.05f,1.05f,0);}
 /* Restore the paper border after cropping the portrait. */
 for(y=0;y<47;y++)for(x=0;x<42;x++)if(x<3||x>=39||y<3||y>=35)pixel(x,y,x==41||y==46?color(161,149,128):paper);
 for(i=0;i<(who?5:4);i++){
  b=letters[words[who][i]];
  for(y=0;y<5;y++)for(x=0;x<3;x++)if(b&(1<<(14-y*3-x)))pixel(11+i*4-who*2+x,39+y,ink);
 }
}
static void cassette(void)
{
 int x,y,i;
 for(y=1;y<19;y++)for(x=1;x<31;x++)pixel(x,y,
  y==1?PAL_GRAY:y<12?color(197,145,64):PAL_BLACK);
 for(i=0;i<2;i++)for(y=-2;y<=2;y++)for(x=-3;x<=3;x++)
  if(x*x+y*y<12)pixel(8+i*16+x,8+y,(x*x+y*y<3)?PAL_LGRAY:PAL_DGRAY);
 for(x=11;x<22;x++)pixel(x,15,PAL_GRAY);
 for(i=0;i<3;i++){pixel(5+i,4,PAL_RED);pixel(7-i,6,PAL_RED);}
 pixel(16,4,PAL_BLACK);pixel(17,4,PAL_BLACK);pixel(18,5,PAL_BLACK);
 pixel(17,6,PAL_BLACK);pixel(16,7,PAL_BLACK);pixel(16,10,PAL_BLACK);
}
/* frame n of the set, drawn */
static void make(int n)
{
 int i=n;
 if(done[n])return;
 done[n]=1;
 if(i<CR_SQ_RUN_N){start(n,W,H,68,92);squirrel(0,i);return;}
 i-=CR_SQ_RUN_N;if(i<CR_SQ_CLIMB_N){start(n,W,H,68,44);squirrel(1,i);return;}
 i-=CR_SQ_CLIMB_N;if(i<CR_BIRD_FLAP_N){start(n,W,H,68,74);bird(0,i);return;}
 i-=CR_BIRD_FLAP_N;if(i<CR_BIRD_HOP_N){start(n,W,H,68,84);bird(1,i);return;}
 i-=CR_BIRD_HOP_N;if(i<CRP_N){if(i<CRP_SIT){start(n,W,H,68,84);bird(i+2,0);}else{start(n,W,H,68,92);squirrel(i+2,0);}return;}
 i-=CRP_N;if(i<2){start(n,42,47,0,0);photo(i);dst->px=21;dst->py=23;return;}
 start(n,32,20,16,10);cassette();
}
/* One frame a call, until all are made.  They were all drawn before the program showed anything, which was a third of
   its start-up, for visitors who come only when the window is opened; a frame wanted sooner is drawn when asked for. */
int critters_step(void)
{
 if(!ready)return 0;
 while(made<N&&done[made])made++;
 if(made>=N)return 0;
 make(made++);return 1;
}
void critters_init(void)
{
 int i;
 ready=made=0;memset(done,0,sizeof done);source[1]=dat_find("cr_sq");source[0]=dat_find("cr_bird");
 if(!source[0]||!source[1]||!source[0]->pix||!source[1]->pix)return;
 if(source[1]->w<128||source[1]->h<72||source[0]->w<120||source[0]->h<72)return;
 /* The source coat is painted in the room's warm general colours. Preserve
    its modelling; reserved flat greys and runtime dither erase that volume. */
 for(i=0;i<256;i++)shade[i]=(unsigned char)color(dat_palette[i*3]*3/5,dat_palette[i*3+1]*3/5,dat_palette[i*3+2]*3/5);
 ready=1;
}
static const Asset *get(int first,int count,int k)
{k%=count;if(k<0)k+=count;return ready?(make(first+k),frames+first+k):0;}
const Asset *critter_run(int k){return get(0,CR_SQ_RUN_N,k);}
const Asset *critter_climb(int k){return get(CR_SQ_RUN_N,CR_SQ_CLIMB_N,k);}
const Asset *critter_flap(int k){return get(CR_SQ_RUN_N+CR_SQ_CLIMB_N,CR_BIRD_FLAP_N,k);}
const Asset *critter_hop(int k){return get(CR_SQ_RUN_N+CR_SQ_CLIMB_N+CR_BIRD_FLAP_N,CR_BIRD_HOP_N,k);}
const Asset *critter_still(int p){return p>=0&&p<CRP_N?get(34,CRP_N,p):0;}
const Asset *critter_photo(int who){return get(42,2,who==CR_SQUIRREL);}
const Asset *critter_tape(void){return get(44,1,0);}
