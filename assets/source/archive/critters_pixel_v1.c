/* Little visitors, painted once with ellipses and short pen strokes. */
#include "xmas.h"
#include "critters.h"
#include <string.h>

enum { OUT, RED, LRED, WING, RIM, MASK, BEAK, GOLD, WHITE,
       SO, GREY, LIGHT, FLANK, CREAM, EAR, BLUE, GREEN, PAPER, SHADE, NC };
static unsigned char col[NC];
static const unsigned char rgb[NC][3]={
 {64,24,26},{207,36,35},{248,80,57},{123,39,36},{177,62,47},
 {25,22,25},{244,105,36},{216,163,75},{245,236,209},
 {61,49,42},{141,148,151},{192,199,199},{142,116,94},
 {224,211,181},{114,79,64},{20,36,74},{27,53,40},
 {226,220,204},{161,149,128}};
static Asset bird[8],sq[10],photos[2],tape;
static unsigned char bp[8][46*36],sp[10][72*54],pp[2][42*47],tp[32*20];
static Asset *dst;
static int ox,oy,turn;
static void dot(int x,int y,int c)
{
 if(turn){int t=x;if(turn==1){x=47-y;y=t-6;}else{x=y;y=-t;}}
 x+=ox;y+=oy;
 if(x>=0&&y>=0&&x<dst->w&&y<dst->h)dst->pix[y*dst->w+x]=col[c];
}
static void line(int x,int y,int a,int b,int c)
{
 int dx=a-x,dy=b-y,n,i;
 n=dx<0?-dx:dx;i=dy<0?-dy:dy;if(i>n)n=i;
 for(i=0;i<=n;i++)dot(x+(n?dx*i/n:0),y+(n?dy*i/n:0),c);
}
static void oval(int x,int y,int a,int b,int c)
{
 int i,j;
 for(j=-b;j<=b;j++)for(i=-a;i<=a;i++)
  if(i*i*b*b+j*j*a*a<=a*a*b*b)dot(x+i,y+j,c);
}
/* Each command is an ellipse, a line, or a filled triangle. */
typedef signed char Cmd[8];
#define E(c,x,y,a,b) {0,c,x,y,a,b,0,0}
#define L(c,x,y,a,b) {1,c,x,y,a,b,0,0}
#define T(c,x,y,a,b,u,v) {2,c,x,y,a,b,u,v}
static void paint(const Cmd *p,int n)
{
 int i,j,m,dx,dy;
 for(i=0;i<n;i++,p++){
  const signed char *q=*p;
  if(!q[0])oval(q[2],q[3],q[4],q[5],q[1]);
  else if(q[0]==1)line(q[2],q[3],q[4],q[5],q[1]);
  else {
   dx=q[6]-q[4];dy=q[7]-q[5];m=dx<0?-dx:dx;j=dy<0?-dy:dy;if(j>m)m=j;
   for(j=0;j<=m;j++)line(q[2],q[3],q[4]+(m?dx*j/m:0),q[5]+(m?dy*j/m:0),q[1]);
  }
 }
}
#define DRAW(a) paint(a,(int)(sizeof(a)/sizeof(*(a))))
static void start(Asset *a,unsigned char *p,const char *name,int w,int h,int px,int py)
{
 memset(a,0,sizeof(*a));strncpy(a->name,name,15);
 a->w=w;a->h=h;a->px=px;a->py=py;a->pix=p;
 memset(p,0,w*h);dst=a;ox=oy=0;
}
static const Cmd birdbody[]={
 T(OUT,22,24,2,23,5,30),T(WING,21,24,4,24,6,28),L(RIM,5,26,18,24),
 E(OUT,25,21,10,8),E(RED,25,20,9,7),E(LRED,29,19,4,6),
 E(WING,21,21,7,4),L(RIM,16,19,23,19),L(OUT,17,24,25,23)};
static const Cmd birdhead[]={
 T(OUT,25,12,28,1,34,11),T(RED,26,11,28,3,33,11),L(LRED,28,4,30,9),
 E(OUT,33,13,7,7),E(RED,33,13,6,6),L(LRED,29,9,33,8),
 E(MASK,37,15,3,4),E(MASK,36,11,3,3),
 T(OUT,39,11,45,15,39,19),T(BEAK,39,12,44,15,39,18),
 L(GOLD,40,12,42,14),L(OUT,40,16,43,15),
 E(MASK,35,11,1,2),L(WHITE,35,10,35,10)};
static void drawbird(int k)
{
 static const signed char tips[4][2]={{18,1},{4,15},{20,34},{6,13}};
 int x,y,i;
 DRAW(birdbody);
 if(k<4||k==6){
  x=k==6?12:tips[k][0];y=k==6?4:tips[k][1];
  for(i=0;i<12;i++){
   line(26,19,x+i,y+(y<19?i/3:-i/3),OUT);
   line(25,18,x+i,y+(y<19?i/3+1:-i/3-1),WING);
  }
  for(i=1;i<11;i+=3)line(24,18,x+i,y+(y<19?i/3+2:-i/3-2),RIM);
 }
 turn=k==5;DRAW(birdhead);turn=0;
 if(k>=4){
  line(24,26,22,31,SO);line(29,26,29+(k==6?4:0),31,SO);
  line(19,31,25,31,SO);line(27,31,34,31,SO);
 }else line(29,26,32,28,SO);
 if(k==7){
  oval(33,13,6,5,RED);oval(33,14,4,4,MASK);
  dot(30,12,WHITE);dot(36,12,WHITE);
  line(31,14,35,14,BEAK);line(32,15,34,15,BEAK);dot(33,16,BEAK);
 }
}
/* A continuous brush with broken, pale guard-hair fringe. */
static void tail(int x,int y,int bend)
{
 int j;
 oval(x+7,y+9,9,9,SO);oval(x,y,11,13,SO);
 oval(x+7,y+8,8,8,GREY);oval(x,y,10,12,GREY);
 oval(x-3,y-2,6,10,LIGHT);oval(x+3,y+2,5,9,FLANK);oval(x+2,y,5,9,GREY);
 for(j=0;j<10;j++){
  line(x-8+j/5,y-11+j*2,x-11+j/5,y-12+j*2,LIGHT);
  line(x-5+j%3,y-9+j*2,x-2+j%3,y-7+j*2,GREY);
 }
 line(x+8,y+13,x+17+bend,y+18,SO);line(x+8,y+12,x+17+bend,y+17,GREY);
}
static const Cmd sqhead[]={
 E(SO,0,0,9,7),E(GREY,0,0,8,6),E(FLANK,3,1,5,4),E(LIGHT,-3,-2,4,4),
 E(SO,-4,-7,3,4),T(SO,-6,-7,-5,-12,-2,-7),
 E(GREY,-4,-7,2,3),L(EAR,-4,-8,-4,-6),L(LIGHT,-5,-9,-5,-8),
 E(FLANK,7,3,4,3),L(CREAM,5,5,9,5),L(MASK,11,2,11,3),
 E(MASK,3,-2,2,2),L(WHITE,3,-3,3,-3),L(SO,6,6,10,6),L(LIGHT,8,4,13,5)};
static void head(int x,int y){ox=x;oy=y;DRAW(sqhead);ox=oy=0;}
static void squirrel(int k)
{
 /* 0 airborne extension; 2 gathered landing; six phases around the bound. */
 static const signed char run[6][6]={
  {39,32,17,23,65,40},{40,34,14,38,61,47},{40,31,12,55,57,50},
  {39,34,13,48,59,50},{38,35,15,32,63,48},{38,32,16,24,65,43}};
 int x,y,r,i,hy,fx;
 if(k<6){
  x=run[k][0];y=run[k][1];r=run[k][2];hy=run[k][5];fx=run[k][4];
  if(k==0||k==5){
   oval(16,24,15,10,SO);oval(16,23,14,9,GREY);
   oval(12,20,10,5,LIGHT);oval(17,23,11,6,GREY);
   for(i=0;i<9;i++)line(3+i*3,17+i%2,1+i*3,15+i%2,LIGHT);
   line(22,29,32,33,SO);line(22,28,32,32,GREY);
  }else tail(14,y-14,0);
  line(x-8,y+3,run[k][3]-3,hy-2,SO);line(x+9,y+2,fx-3,hy-3,SO);
  oval(x,y,r,k==2?12:8,SO);oval(x,y-1,r-1,k==2?11:7,GREY);
  oval(x+4,y+4,r-6,3,CREAM);oval(x-6,y+1,7,6,FLANK);
  oval(x-7,y,6,5,GREY);line(x-9,y-5,x+3,y-6,LIGHT);
  line(x-6,y+4,x-3,y+10,GREY);line(x-5,y+4,x-2,y+10,FLANK);
  line(x-3,y+10,run[k][3],hy,GREY);line(x-2,y+10,run[k][3],hy-1,FLANK);
  line(run[k][3]-2,hy,run[k][3]+6,hy,SO);
  line(x+9,y+3,fx,hy-1,FLANK);line(x+8,y+3,fx-1,hy-1,GREY);
  line(fx-1,hy,fx+5,hy,SO);head(x+15,y-5);
 }else if(k<8){
  tail(17,22,0);
  oval(39,38,12,12,SO);oval(39,37,11,11,GREY);
  oval(44,35,6,11,CREAM);oval(34,43,7,6,FLANK);
  oval(34,42,6,5,GREY);line(32,50,43,50,SO);line(44,49,51,49,SO);
  head(44,20);oval(54,31+k%2,4,4,GOLD);dot(55,29,SO);
  line(43,34,51,30+k%2,SO);line(44,34,51,31+k%2,LIGHT);
  line(50,36,57,32+k%2,GREY);
 }else{
  /* Side-on ascent, body centre anchor (36,27), wall to the right.
     Tail descends then curls left, away from the brickwork. */
  static const Cmd hanging[]={
   E(SO,29,34,7,11),E(SO,20,43,10,8),E(SO,12,39,6,8),
   E(GREY,29,34,6,10),E(LIGHT,20,43,9,7),E(GREY,20,41,7,6),
   E(LIGHT,11,37,4,6),E(GREY,13,37,3,6)};
  DRAW(hanging);
  for(i=0;i<6;i++)line(12+i*3,48,10+i*3,51-i%2,LIGHT);
  oval(39,28,8,15,SO);oval(39,27,7,14,GREY);
  oval(43,28,3,11,CREAM);line(35,18,34,29,LIGHT);
  for(i=0;i<2;i++){
   x=50+i*6;y=12+(i^(k%2))*8;
   line(42,21+i*2,x,y,SO);line(42,22+i*2,x,y+1,GREY);
   line(x,y,x+3,y-4,FLANK);line(x+1,y-4,x+5,y-4,SO);
   line(39,37,x-2,43-(i^(k%2))*7,SO);
   line(40,37,x-2,42-(i^(k%2))*7,GREY);
   line(x-2,43-(i^(k%2))*7,x+4,42-(i^(k%2))*7,FLANK);
  }
  turn=2;head(43,15);turn=0;
 }
}
/* A separate, larger face for each instant photo. */
static const Cmd ruby[]={
 E(OUT,19,32,14,10),E(RED,20,31,13,10),E(WING,12,30,7,7),
 L(RIM,8,28,15,31),L(RIM,7,31,14,34),
 T(OUT,12,15,17,3,26,15),T(RED,13,14,17,5,25,14),L(LRED,17,6,20,12),
 E(OUT,23,19,10,10),E(RED,23,18,9,9),E(LRED,18,17,4,6),
 E(MASK,28,21,5,7),E(MASK,27,16,4,4),
 E(LIGHT,27,16,2,2),E(MASK,27,16,1,1),L(WHITE,27,15,27,15),
 T(OUT,30,19,38,23,30,28),T(BEAK,30,20,37,23,30,27),
 L(GOLD,31,20,34,22),L(OUT,31,24,36,23)};
static const Cmd hazel[]={
 E(SO,20,30,15,10),E(GREY,20,29,14,9),E(CREAM,21,30,8,7),
 E(SO,11,10,4,5),E(GREY,11,10,3,4),E(EAR,11,10,2,3),
 E(SO,29,10,4,5),E(GREY,29,10,3,4),E(EAR,29,10,2,3),
 E(SO,20,19,12,11),E(FLANK,20,19,11,10),E(GREY,18,16,9,7),
 E(LIGHT,16,14,5,4),E(CREAM,20,23,8,5),
 E(SO,14,18,2,3),E(SO,26,18,2,3),L(WHITE,13,17,13,17),L(WHITE,25,17,25,17),
 E(SO,20,22,2,1),L(SO,20,23,20,25),L(SO,18,25,22,25),
 E(SO,21,31,7,6),E(GOLD,21,30,6,5),
 E(LIGHT,12,29,3,3),E(LIGHT,30,29,3,3),
 L(FLANK,12,28,14,30),L(FLANK,28,30,30,28),
 L(FLANK,18,28,18,29),L(SO,23,30,24,30),L(FLANK,20,33,21,33)};
static void photo(int who)
{
 /* Tiny five-row hand lettering: Ruby / Hazel. */
 static const unsigned short letters[9]={27565,2927,18862,2905,23533,1899,3671,1395,25751};
 static const unsigned char words[2][5]={{0,1,2,3,255},{4,5,6,7,8}};
 int x,y,i,b,n=who?5:4;
 for(y=0;y<47;y++)for(x=0;x<42;x++)dot(x,y,x==41||y==46?SHADE:PAPER);
 for(y=3;y<35;y++)for(x=3;x<39;x++)dot(x,y,who?GREEN:BLUE);
 if(who){
  oval(7,9,2,2,RED);oval(34,18,2,2,GOLD);oval(6,25,1,1,LIGHT);oval(32,6,1,1,BEAK);
  DRAW(hazel);
 }else{
  for(i=0;i<8;i++)dot(5+i*11%32,5+i*7%22,WHITE);
  DRAW(ruby);
  dot(5,11,WHITE);dot(36,7,WHITE);dot(35,16,LIGHT);dot(6,23,LIGHT);
 }
 /* Trim the painting to the inset, leaving the lower paper for ink. */
 for(y=35;y<46;y++)for(x=1;x<41;x++)dot(x,y,PAPER);
 for(i=0;i<n;i++){
  b=letters[words[who][i]];
  for(y=0;y<5;y++)for(x=0;x<3;x++)if(b&(1<<(14-y*3-x)))dot(11+i*4-who*2+x,39+y,SO);
 }
}
static const Cmd cassette[]={
 T(MASK,1,2,30,2,30,18),T(MASK,1,2,1,18,30,18),
 L(GREY,2,1,29,1),L(LIGHT,3,1,27,1),
 T(GOLD,3,3,28,3,28,12),T(GOLD,3,3,3,12,28,12),
 E(SO,8,9,4,3),E(SO,24,9,4,3),E(LIGHT,8,9,2,1),E(LIGHT,24,9,2,1),
 T(RED,6,3,4,7,9,4),T(RED,4,4,8,7,7,3),
 L(MASK,15,4,18,4),L(MASK,18,4,18,6),L(MASK,18,6,16,8),L(MASK,16,10,16,10),
 L(GREY,11,15,21,15),L(SO,6,17,9,13),L(SO,23,13,26,17)};
void critters_init(void)
{
 int i;
 for(i=0;i<NC;i++){
  col[i]=(unsigned char)pal_nearest(rgb[i][0],rgb[i][1],rgb[i][2]);
 }
 col[SO]=PAL_DGRAY;col[GREY]=PAL_GRAY;col[LIGHT]=PAL_LGRAY;
 col[WHITE]=PAL_WHITE;col[MASK]=PAL_BLACK;
 for(i=0;i<8;i++){start(bird+i,bp[i],"cardinal",46,36,23,31);drawbird(i);}
 for(i=0;i<10;i++){start(sq+i,sp[i],"squirrel",72,54,36,i<8?50:27);squirrel(i);}
 for(i=0;i<2;i++){start(photos+i,pp[i],i?"Hazel":"Ruby",42,47,21,23);photo(i);}
 start(&tape,tp,"secret",32,20,16,10);DRAW(cassette);
}
const Asset *critter_frame(int who,int k)
{int n=who==CR_BIRD?8:10;k%=n;if(k<0)k+=n;return who==CR_BIRD?bird+k:sq+k;}
const Asset *critter_photo(int who){return photos+(who==CR_SQUIRREL);}
const Asset *critter_tape(void){return &tape;}
