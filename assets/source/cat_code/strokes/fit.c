#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#ifndef W
#define W 137
#define H 72
#endif
typedef struct{unsigned char x,y,a,l,k,w,c;}St;   /* 8 7 5 3 2 2 5 bits */
static const int LEN[8]={1,2,3,5,7,10,14,20}; static const int CV[4]={0,-4,4,9};
static int n,C[32][3],T[W*H]; static float E[W*H][32]; static unsigned char cv[W*H];
static uint64_t s=88172645463325252ull; static unsigned R(unsigned m){s^=s<<13;s^=s>>7;s^=s<<17;return (s>>20)%m;}
static float U(void){return R(1<<24)/(float)(1<<24);}
static void dab(unsigned char*b,int x,int y,int w,int c){
 static const signed char r3[3]={1,2,1}; int i,j;
 if(w==0){if((unsigned)x<W&&(unsigned)y<H)b[y*W+x]=c;return;}
 if(w==1){for(j=0;j<2;j++)for(i=0;i<2;i++)if((unsigned)(x+i)<W&&(unsigned)(y+j)<H)b[(y+j)*W+x+i]=c;return;}
 {int r=w==2?2:5,q=w==2?5:27;for(j=-r;j<=r;j++)for(i=-r;i<=r;i++)if(i*i+j*j<=q&&(unsigned)(x+i)<W&&(unsigned)(y+j)<H)b[(y+j)*W+x+i]=c;}}
static int sn8[320];   /* sine of a 256th of a turn, times 1024 */
static void stroke(unsigned char*b,St t){int x=t.x*1024+512,y=t.y*1024+512,a=t.a*8,i;
 for(i=0;i<LEN[t.l];i++){dab(b,x>>10,y>>10,t.w,t.c);x+=sn8[a+64];y+=sn8[a];a=(a+CV[t.k])&255;}}
static float loss(unsigned char*b){float e=0;int i;for(i=0;i<W*H;i++)e+=E[i][b[i]];return e;}
static void rnd(St*t){t->x=R(W);t->y=R(H);t->a=R(32);t->l=R(8);t->k=R(4);t->w=R(4);t->c=T[t->y*W+t->x];}
static void mut(St*t){int v;switch(R(9)){case 0:case 1:v=t->x+(int)R(5)-2;if(v>=0&&v<W)t->x=v;break;case 2:case 3:v=t->y+(int)R(5)-2;if(v>=0&&v<H)t->y=v;break;
 case 4:t->a=(t->a+R(5)+30)&31;break;case 5:v=t->l+(R(2)?1:-1);if(v>=0&&v<8)t->l=v;break;case 6:t->k=R(4);break;case 7:v=t->w+(R(2)?1:-1);if(v>=0&&v<4)t->w=v;break;
 case 8:t->c=R(n+1);if(t->c==n)t->c=31;break;}}
int main(int ac,char**av){int N=atoi(av[1]);double secs=atof(av[2]);int i,j,m=0;static unsigned char base[W*H];St*S=calloc(N,sizeof*S);FILE*f=fopen(ac>4?av[4]:"t.txt","r");
 if(!f){fprintf(stderr,"t.txt not opened\n");return 3;}setbuf(stdout,0);fscanf(f,"%d",&n);for(i=0;i<n;i++)fscanf(f,"%d%d%d",C[i],C[i]+1,C[i]+2);for(i=0;i<W*H;i++)fscanf(f,"%d",T+i);fclose(f);
 for(i=0;i<320;i++)sn8[i]=(int)floor(sin(i*3.14159265358979/128)*1024+.5);
 for(i=0;i<W*H;i++){int x=i%W,y=i/W;float w=(W==137?(x>80&&x<126&&y>17&&y<64):(x>124&&y<36))?2.2f:1;for(j=0;j<32;j++){float d=0;int t=T[i];
  if(j==t)d=0;else if(j==31||t==31)d=30000;else if(j>=n)d=1e6;else{int r=C[t][0]-C[j][0],g=C[t][1]-C[j][1],b=C[t][2]-C[j][2];d=1.0f*r*r+1.6f*g*g+.6f*b*b;}
  E[i][j]=d/1000*w;}}
 memset(base,31,sizeof base);if(ac>5){FILE*g=fopen(av[5],"rb");if(!g||fread(base,1,W*H,g)!=W*H)return 5;fclose(g);}memcpy(cv,base,sizeof cv);float cur=loss(cv);unsigned char tmp[W*H];
 while(m<N){St best;float bl=1e30f;int tr;rnd(&best);for(tr=0;tr<500;tr++){St t;rnd(&t);if(E[t.y*W+t.x][cv[t.y*W+t.x]]<.05f)continue;
   memcpy(tmp,cv,sizeof tmp);stroke(tmp,t);float l=loss(tmp);if(l<bl){bl=l;best=t;}}
  for(tr=0;tr<250;tr++){St t=best;mut(&t);if(R(3)==0)mut(&t);memcpy(tmp,cv,sizeof tmp);stroke(tmp,t);float l=loss(tmp);if(l<bl){bl=l;best=t;}}
  S[m++]=best;stroke(cv,best);cur=loss(cv);}
 printf("greedy %d %.1f\n",m,cur);
 /* anneal the whole list; prefix canvases every 32 strokes make each trial cheap */
 #define K 32
 int nk=N/K+1;unsigned char(*P)[W*H]=malloc((size_t)nk*W*H);
 #define PRE(from) for(int e_=(from),q=e_;q<nk;q++){if(!q){memcpy(P[0],base,W*H);continue;}memcpy(P[q],P[q-1],W*H);for(int z=(q-1)*K;z<q*K;z++)stroke(P[q],S[z]);}
 PRE(0)
 long it,tot=(long)(secs*1e6);St*B=malloc(N*sizeof*S);memcpy(B,S,N*sizeof*S);float bst=cur;
 for(it=0;it<tot;it++){float te=1.5f*powf(.01f,(float)it/tot);St old,o2;int a=R(N),b=-1;old=S[a];
  int r=R(20);if(r==0){b=R(N);o2=S[b];S[a]=o2;S[b]=old;}else if(r==1){rnd(&S[a]);S[a].l=R(5);S[a].w=R(2);}else{mut(&S[a]);if(!R(3))mut(&S[a]);}
  int lo=b>=0&&b<a?b:a,q=lo/K;memcpy(tmp,P[q],W*H);for(i=q*K;i<N;i++)stroke(tmp,S[i]);float l=loss(tmp);
  if(l<=cur||U()<expf((cur-l)/te)){cur=l;PRE(q+1)if(l<bst){bst=l;memcpy(B,S,N*sizeof*S);}}
  else{S[a]=old;if(b>=0)S[b]=o2;}}
 printf("anneal %.1f\n",bst);
 memcpy(cv,base,sizeof cv);for(i=0;i<N;i++)stroke(cv,B[i]);
 f=fopen(av[3],"wb");if(!f){fprintf(stderr,"cannot write\n");return 4;}fwrite(cv,1,W*H,f);fclose(f);char nm[99];sprintf(nm,"%s.st",av[3]);f=fopen(nm,"wb");
 for(i=0;i<N;i++){St t=B[i];uint32_t v=t.x|t.y<<8|t.a<<15|t.l<<20|t.k<<23|t.w<<25|(uint32_t)t.c<<27;fwrite(&v,4,1,f);}return 0;}
