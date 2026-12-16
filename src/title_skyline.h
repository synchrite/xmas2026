/* Original procedural Seattle scene, matching the supplied SNES reference's
 * flat composition and tight window grids, with real neutral-shaded facets.
 * Coordinates are native 400x300 pixels. No screenshot pixels are embedded. */
#define SC_BLUE 160
#define SC_CYAN 161
#define SC_PINK 162
#define SC_DARK 163
#define SC_GLASS 164
#define SC_WHITE 165
#define SC_GOLD 166
#define SC_SIDE 167
#define SC_ROOF 168
#define SC_TRIM 169
#define SC_STONE 170
#define SC_COPPER 171
#define SC_NEON 172

static const Asset *ref_near, *ref_far, *ref_sky, *ref_landmark[9];

static void title_reference_init(void)
{
#ifndef TITLE_ASSET_EXPORT
    const Asset *p;int i;char name[16];
    ref_near=dat_find("ti_near");ref_far=dat_find("ti_far");ref_sky=dat_find("ti_sky");
    p=dat_find("ti_pal");if(p)memcpy(pal,p->pix,96*3);
    for(i=0;i<9;i++){sprintf(name,"ti_l%d",i);ref_landmark[i]=dat_find(name);}
#endif
}

static void title_blit(const Asset *a,int dx,int dy)
{
    int x,y;if(!a)return;
    for(y=0;y<a->h;y++) {
        if(y+dy<0 || y+dy>=TH)continue;
        for(x=0;x<a->w;x++) {
            int c=a->pix[y*a->w+x];
            if(c && x+dx>=0 && x+dx<TW)fb[(y+dy)*TW+x+dx]=(unsigned char)c;
        }
    }
}

static void skyline_palette(void)
{
    static const unsigned char accents[13][3] = {
        {32,42,194}, {58,220,244}, {169,42,159}, {4,9,35},
        {12,49,75}, {196,242,236}, {255,237,120},
        {4,7,11}, {53,61,68}, {107,122,132}, {58,64,68}, {39,78,62}, {218,80,68}
    };
    int i;
    ramp(1,16,0,0,3,0,45,48);
    ramp(17,32,1,22,27,47,132,102);
    ramp(49,16,14,10,39,83,46,104);
    for(i=0;i<13;i++) memcpy(pal+(160+i)*3,accents[i],3);
    ramp(128,32,1,22,27,47,132,102);
    ramp(180,16,0,0,3,0,45,48);
    ramp(P_CITY,8,7,11,15,39,49,56);
    ramp(P_WIN,8,16,64,108,183,240,246);
    ramp(P_SEA,5,0,3,31,13,79,187);
}

static void skyline_sky(float t)
{
    int x,y,k;
    if(ref_sky) {
        memset(fb,0,sizeof fb);
        for(k=0;k<3;k++)title_blit(ref_sky,k*256,68);
    } else for(y=0;y<TH;y++) for(x=0;x<TW;x++) {
        int level=y<80?0:(y-80)*15/190;
        if(level>15) level=15;
        if(y>80 && ((x^y)&1) && y%12<3 && level>0) level--;
        fb[y*TW+x]=(unsigned char)(level?180+level:0);
    }
    /* Two quiet curtains, behind the skyline rather than a full-screen plasma. */
    for(x=0;x<TW;x++) for(k=0;k<2;k++) {
        float phase=x*.018f+t*.07f+k*2.1f;
        int foot=116+(int)(9*sinf(phase)+5*sinf(phase*2.3f));
        float ray=sinf(x*.31f+k+t*.14f);
        float amp=(.55f+.25f*sinf(x*.013f+k+t*.09f))*(.6f+.4f*ray*ray);
        for(y=0;y<48;y++) {
            float u=1-y/48.0f;
            int py=foot-y, c=(int)(amp*u*u*30);
            if(py<24 || c<2 || ((x+py)&1)) continue;
            fb[py*TW+x]=(unsigned char)(128+c);
        }
    }
    for(k=0;k<43;k++) {
        int sx=(k*89+17)%TW,sy=(k*47+11)%146;
        int bright=(k%9==0 && ((int)(t*.7f)+k)%4==0);
        vfill(sx,sx+1,sy,sy+1,bright?SC_WHITE:P_WIN+1);
        if(bright) {vfill(sx-1,sx+2,sy,sy+1,SC_CYAN);vfill(sx,sx+1,sy-1,sy+2,SC_CYAN);}
    }
}

#ifdef TITLE_ASSET_EXPORT
static int skyline_inset(int kind,int y,int top,int base,int w)
{
    if(kind==3 && y>base-24) return (y-(base-24))*12/24;
    if(kind==1) return y<top+5?8:y<top+22?4:0;
    if((kind==2 || kind==4) && y<top+18) return (top+18-y)*w/36;
    if(kind==5 && y<top+6) return (top+6-y)*(top+6-y)/6;
    if(kind==6 && y<top+18) return (top+18-y)/2;
    return 0;
}

static void skyline_block(int x,int w,int h,int kind,int seed_,int far_)
{
    int y,c,q,base=276,top=base-h,depth=far_?4:7;
    if(x+w<0 || x>TW) return;
    for(y=top;y<base;y++) {
        int inset=skyline_inset(kind,y,top,base,w);
        int left=x+inset,right=x+w-inset,d=depth;
        if(d>(right-left)/3) d=(right-left)/3;
        if(d<1) d=1;
        vfill(left,right-d,y,y+1,far_?P_CITY+1:kind==2?SC_STONE:SC_DARK);
        vfill(left,left+1,y,y+1,far_?P_CITY+3:SC_TRIM);
        /* Real right face: each column rises toward the receding back edge.
           No displaced blue or red shadow silhouette is drawn. */
        for(q=0;q<d;q++)
            vfill(right-d+q,right-d+q+1,y-q/2,y-q/2+1,far_?P_CITY+1:SC_SIDE);
        if((kind==2 || kind==4) && y<top+18)
            vfill(left,right-d,y,y+1,kind==2?SC_COPPER:SC_ROOF);
    }
    if(kind!=2 && kind!=4) {
        int inset=skyline_inset(kind,top,top,base,w);
        for(q=0;q<depth;q++) {
            int left=x+inset+q,right=x+w-inset-depth+q;
            vfill(left,right,top-q/2,top-q/2+1,far_?P_CITY+2:SC_ROOF);
            vfill(left,left+1,top-q/2,top-q/2+1,SC_TRIM);
        }
        if(kind!=5 && kind!=6) vfill(x+inset,x+w-inset-depth,top,top+1,SC_TRIM);
    }
    for(y=top+5;y<base-2;y+=4) {
        int inset=skyline_inset(kind,y,top,base,w);
        int left=x+inset,right=x+w-inset,d=depth;
        if(d>(right-left)/3) d=(right-left)/3;
        if(d<1) d=1;
        if(kind==3 && y>base-24) continue;
        if(kind==4 && y>top+18) vfill(left+2,right-d-1,y,y+1,SC_TRIM);
        for(c=left+3;c<right-d-1;c+=4) {
            unsigned z=(unsigned)(seed_*37+(c-x)*13+(y-top)*7);
            int colour=far_?P_WIN+2:P_WIN+5;
            if(z%13<2) colour=P_CITY+2;
            if((c-x)/4==seed_%5 && y%16<9) colour=SC_GOLD;
            vfill(c,c+2,y,y+1,colour);
        }
        for(q=1;q<d-1;q+=3)
            vfill(right-d+q,right-d+q+1,y-q/2,y-q/2+1,far_?P_WIN+1:P_WIN+3);
    }
    if(kind==2) {
        vfill(x+w/2,x+w/2+1,top-10,top+3,SC_TRIM);
        vfill(x+w/2-1,x+w/2+2,top-4,top-1,SC_COPPER);
        vfill(x+w/2,x+w/2+1,top-11,top-10,SC_GOLD);
    } else if(!far_) {
        vfill(x+w/2,x+w/2+1,top-3,top-2,SC_GOLD);
    }
}

static void skyline_tower(int x,int w,int h,int kind,int seed_,int far_)
{
    if(kind==1 && seed_==5 && !far_) {
        /* Columbia Center: three distinct, stepped rounded glass masses. */
        int j;
        for(j=0;j<3;j++) {
            int sx=x+j*(w/3),sh=h-(2-j)*9;
            skyline_block(sx,w/3+1,sh,5,seed_+j,0);
        }
    } else skyline_block(x,w,h,kind,seed_,far_);
}

static void market_label(int x,int y,const char *text)
{
    static const char letters[]="PUBLICMARKET";
    static const unsigned char glyph[12][5]={
        {6,5,6,4,4},{5,5,5,5,7},{6,5,6,5,6},{4,4,4,4,7},
        {7,2,2,2,7},{7,4,4,4,7},{5,7,7,5,5},{2,5,7,5,5},
        {6,5,6,5,5},{5,5,6,5,5},{7,4,6,4,7},{7,2,2,2,2}
    };
    for(;*text;text++,x+=4) {
        const char *p=strchr(letters,*text);
        int r,c;if(!p)continue;
        for(r=0;r<5;r++)for(c=0;c<3;c++)
            if(glyph[p-letters][r]&(4>>c))vfill(x+c,x+c+1,y+r,y+r+1,SC_NEON);
    }
}

static void skyline_market(int x,int base)
{
    int y,k;
    vfill(x,x+88,base-19,base,SC_STONE);
    for(y=0;y<6;y++)vfill(x+y,x+88-y,base-19-y,base-18-y,SC_ROOF);
    for(k=3;k<85;k+=8) {
        vfill(x+k,x+k+5,base-14,base-3,SC_SIDE);
        vfill(x+k,x+k+5,base-12,base-11,P_WIN+3);
    }
    vfill(x+29,x+30,base-44,base-24,SC_TRIM);
    vfill(x+58,x+59,base-44,base-24,SC_TRIM);
    market_label(x+32,base-42,"PUBLIC");
    market_label(x+32,base-34,"MARKET");
    for(y=-5;y<=5;y++) {
        int half=(int)sqrtf(25-y*y);
        vfill(x+68-half,x+69+half,base-36+y,base-35+y,SC_TRIM);
    }
    vfill(x+68,x+69,base-40,base-35,SC_DARK);
    vfill(x+68,x+72,base-36,base-35,SC_DARK);
}

static void skyline_near(int dx)
{
    skyline_tower(-9+dx,31,97,0,1,0);
    skyline_tower(66+dx,26,105,0,4,0);
    skyline_tower(98+dx,53,116,4,2,0);            /* 1201 Third Avenue's pitched crown */
    /* Rainier Tower's inverted pedestal: the gap remains open to the sky. */
    skyline_tower(158+dx,34,91,3,3,0);
    skyline_tower(202+dx,49,154,1,5,0);            /* Columbia / former Bank of America Tower */
    skyline_tower(255+dx,27,88,2,7,0);             /* Smith Tower's lit pyramidal crown */
    skyline_tower(289+dx,43,120,6,8,0);
    vfill(293+dx,329+dx,180,192,SC_ROOF);
    vfill(295+dx,327+dx,182,190,SC_DARK);
    small_text(295+dx,182,"XMAS",SC_CYAN);
    skyline_tower(340+dx,35,124,5,6,0);
    skyline_tower(380+dx,30,111,0,9,0);
    draw_needle(43+dx,276,P_CITY+4,P_WIN+7);
    draw_dome(111+dx,276,P_SNOW+5,P_WIN+7);        /* Kingdome in front, not hidden by piers */
    skyline_tower(430+dx,34,104,0,10,0);
    skyline_tower(477+dx,31,88,0,11,0);
    skyline_market(300+dx,276);
}

#endif

static void skyline_city(float t)
{
    int k,copy;
    /* Measured in the supplied ROM: BG1 +0.5px/frame, BG2 +0.25px/frame.
       Its first scroll starts at frame 942 (~15.7 seconds); BG3 stays fixed. */
    float moving=t>15.7f?t-15.7f:0;
    int near_=(int)(moving*30)%512, far_=(int)(moving*15)%256;
    if(ref_near && ref_far) {
        static const short anchor[9]={43,111,202,268,175,124,357,310,344};
        for(copy=0;copy<3;copy++)title_blit(ref_far,copy*256-far_,164);
        for(copy=0;copy<2;copy++)title_blit(ref_near,copy*512-near_,164);
        for(copy=0;copy<2;copy++)for(k=0;k<9;k++) {
            static const unsigned char order[9]={7,6,5,4,3,2,0,1,8};
            int n=order[k];const Asset *a=ref_landmark[n];
            if(a)title_blit(a,anchor[n]+copy*512-near_-a->px,276-a->py);
        }
        return;
    }
}
