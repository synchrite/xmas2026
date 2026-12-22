/* Felt-tip dancers for the cassette label, drawn the way a child who draws well would: big round
 * heads with cheerful faces, bean bodies, noodle limbs, things coloured in with scribble that goes
 * a little over the lines.  No bitmaps or frame sheets: a jointed figure whose angles follow the
 * clock, with hats, hand props and companions that are short pen paths.
 * A path is strokes parted by spaces.  A stroke is pairs of hex digits (x then y, 3 pixels a unit,
 * (7,9) the point it hangs from: the neck, the grip or the hip; row F is the ground), rounded
 * through its points unless it starts with '-'; a point given twice is a sharp corner.  Before the
 * digits a small letter picks the pen (k r b g y n o p; x the figure's own colour) and '#' then a
 * letter colours the shape in.  The pen is two pixels wide, wobbles afresh three times a second,
 * runs a little past the end of straight lines and now and then goes over a line twice. */
static float doodle_t;              /* the clock in twelfths of a second, while a tune plays */
static int doodle_q;
static unsigned doodle_hash;
static float art_sx = 1, art_ox, art_oy, art_w = 1;     /* sideways scale (a turn on the spot), where, wobble */
static unsigned art_seed;
static float pt[2][26];
static int art_col[9];
#define ART_K 1.2f                  /* how big it is all drawn */
static float art_wob(int i)
{
    unsigned h=((unsigned)i+art_seed)*2654435761u;
    h^=h>>15;h*=2246822519u;h^=h>>13;
    return (int)(h&255)/128.f-1;
}
static void art_pen(float x0,float y0,float x1,float y1,int c)
{
    int a=(int)floor(art_ox+x0*art_sx*ART_K+.5f),b=(int)floor(art_oy+y0*ART_K+.5f);
    int e=(int)floor(art_ox+x1*art_sx*ART_K+.5f),f=(int)floor(art_oy+y1*ART_K+.5f),v=abs(f-b)>abs(e-a);
    line(a,b,e,f,c);line(a+v,b+!v,e+v,f+!v,c);
}
/* the points in pt[]: n of them, straight or rounded, drawn in ink (or not, below 0) over a scribble of fill */
static void art_stroke(int n,int straight,int ink,int fill)
{
    float q[2][110],w=art_w*(straight?.7f:1);
    int i,j,k,m=0,closed=n>2&&pt[0][0]==pt[0][n-1]&&pt[1][0]==pt[1][n-1];
    if(closed)n--;
    for(i=0;i<n;i++)for(k=0;k<2;k++)pt[k][i]+=w*art_wob(i*2+k);
    if(straight||n<3)for(i=0;i<n;i++){q[0][m]=pt[0][i];q[1][m++]=pt[1][i];}
    else for(i=closed?0:1;i<(closed?n:n-1);i++){
        int p=(i+n-1)%n,x=(i+1)%n;
        for(j=m?1:0;j<5;j++,m++)for(k=0;k<2;k++){
            float u=j*.25f,a=(pt[k][p]+pt[k][i])/2,c=(pt[k][i]+pt[k][x])/2;
            if(!closed){if(i==1)a=pt[k][0];if(i==n-2)c=pt[k][n-1];}
            q[k][m]=a+u*(2*(pt[k][i]-a)+u*(a+c-2*pt[k][i]));
        }
    }
    if(fill>=0&&closed){
        float lo=1e9f,hi=-1e9f,s;
        for(i=0;i<m;i++){s=q[0][i]+q[1][i];if(s<lo)lo=s;if(s>hi)hi=s;}
        for(s=2.5f*(float)ceil(lo/2.5f)+.5f;s<hi;s+=2.5f){
            float c[8],o;int nc=0;
            for(i=0;i<m&&nc<8;i++){
                float a,b;
                j=(i+1)%m;a=q[0][i]+q[1][i]-s;b=q[0][j]+q[1][j]-s;
                if((a<0)!=(b<0)){
                    a/=a-b;c[nc]=q[0][i]-q[1][i]+a*(q[0][j]-q[1][j]-q[0][i]+q[1][i]);
                    for(k=nc++;k&&c[k]<c[k-1];k--){b=c[k];c[k]=c[k-1];c[k-1]=b;}
                }
            }
            for(i=0;i+1<nc;i+=2){
                o=.8f+.9f*art_wob((int)s+i);
                art_pen((s+c[i]-o)/2,(s-c[i]+o)/2,(s+c[i+1]+o)/2,(s-c[i+1]-o)/2,fill);
            }
        }
    }
    if(ink>=0){
        if(straight&&!closed){                              /* the ruler slips a little past the end */
            float dx=q[0][m-1]-q[0][m-2],dy=q[1][m-1]-q[1][m-2],d=(float)sqrt(dx*dx+dy*dy)+.01f;
            q[0][m-1]+=1.6f*dx/d;q[1][m-1]+=1.6f*dy/d;
        }
        if(closed&&straight){q[0][m]=q[0][0]+art_wob(90);q[1][m]=q[1][0]+art_wob(91);m++;}
        for(i=0;i<m-1;i++)art_pen(q[0][i],q[1][i],q[0][i+1],q[1][i+1],ink);
        if(!(art_seed&3)&&m>3)for(i=0;i<m/2;i++)           /* gone over twice */
            art_pen(q[0][i]+.9f,q[1][i]-.6f,q[0][i+1]+.9f,q[1][i+1]-.6f,ink);
    }
    art_seed+=7;
}
static void art_path(float x,float y,const char *s,float rot,float sc,int cx)
{
    static const char names[]="krbgynop";
    float co=3*sc*(float)cos(rot),si=3*sc*(float)sin(rot);
    while(*s){
        int n=0,fill=-1,ink=art_col[0],str=0,f=0,c;
        for(;(c=*s)&&(c<'0'||c>='a');s++){
            if(c=='-')str=1;
            else if(c=='#')f=1;
            else if(c>='a'){
                c=c=='x'?cx:(int)(strchr(names,c)-names);
                c=c>8?-1:art_col[c];
                if(f)fill=c;else ink=c;
                f=0;
            }
        }
        for(;*s>='0'&&*s<'a'&&s[1];s+=2){
            int a=s[0]-'0',b=s[1]-'0';
            if(a>9)a-=7;
            if(b>9)b-=7;
            a-=7;b-=9;
            if(n<26){pt[0][n]=x+a*co-b*si;pt[1][n++]=y+a*si+b*co;}
        }
        if(n)art_stroke(n,str,ink,fill);
    }
}
static void art_blob(float x,float y,float rx,float ry,int ink,int fill)
{
    pt[0][0]=pt[0][2]=pt[0][4]=x;pt[1][1]=pt[1][3]=y;
    pt[0][1]=x+rx;pt[0][3]=x-rx;pt[1][0]=pt[1][4]=y-ry;pt[1][2]=y+ry;
    art_stroke(5,0,ink,fill);
}
/* a noodle limb from pt[][0] through the joint (jx,jy) to the end (ex,ey) */
static void art_limb(float jx,float jy,float ex,float ey,int ink)
{
    pt[0][1]=2*jx-(pt[0][0]+ex)/2;pt[1][1]=2*jy-(pt[1][0]+ey)/2;
    pt[0][2]=ex;pt[1][2]=ey;
    art_stroke(3,0,ink,-1);
}
static unsigned art_hash(const char *s)
{unsigned h=2166136261u;while(s&&*s)h=(h^(unsigned char)*s++)*16777619u;return h;}
enum {A_HAT,A_CAP,A_BALLCAP,A_HAIR,A_BAND,A_MAGE,A_ELF,A_SNOW,A_HELMET,A_APE,   /* worn on the round head */
      A_VISOR,                                                        /* heads of their own */
      A_SWORD,A_STAFF,A_BAT,A_PIPE,A_BELL,A_BANANA,A_GUN,A_GLOVE,A_SHIELD,  /* held; up to the banana they wave */
      A_BARREL,A_SHROOM,A_HOUSE,A_GEM,A_BALL,A_SNOWB,A_GHOST,A_VBAT,A_BUBBLE,A_TETL,A_TETT,A_FLAKE,A_FLAKE2,
      A_TREE,A_HEART,A_COIN,A_KART,A_PLANE,A_CHOMP,A_CHOMP2,A_PET,A_TOWN,A_DRAGON,A_HEAD,A_NONE};
enum {BOUNCE=4,FALL=8,BODY=16,NOARMS=32,LONG=64,WHIP=128};
enum {RISE=1,LEFT=2,SPIN=4,FLIP=8,NOEYES=16,NOMOUTH=32,OH=64,CAROL=128};
#define INK(a,b) ((a)|(b)<<4)       /* the figure's own colour (hat, hair, machine) and its jumper; 15 for none */
static void cassette_doodle(int x,int y,const char *title)
{
    static const char *const P[]={
        "#x44444170A1A4A444 -34B4 #y6080816160",                    /* woolly hat with a bobble */
        "#x44444170A2A4A444 #x-A3D4D5A5A3 5768778897",              /* cap and moustache */
        "#x44444170A2A4A444 #x-A3E4E5A5A3",                         /* ball cap */
        "#x-46244331627182B1A3C4A6A4734446",                        /* wild hair */
        "-435162708291A3 x-33B3 x-34B4 xB3D2E4 xB4D5E7",          /* headband, its tails flying */
        "#x-3470B434 -24C4 y-5292",                                 /* wizard hat */
        "#x44445180D2A3A4A444",                                     /* long pointed cap */
        "#k-5350909353 -33B3 #o-76977776 r-49A9 r-99AB",            /* top hat, carrot nose and scarf */
        "#x-3733527192B3B7A7A4444737",                              /* helmet */
        "#n-3733527192B3B7A7A4444737 #n1524352615 #nB5C4D5C6B5 -6778 -8778", /* ape: fur, ears, nose */
        "#x72A3B6A9A94949364372 #g5595975755",                      /* visor */
        "-7971 y-5898",                                             /* sword */
        "n-7D72 #y6080826260",                                      /* staff */
        "#n-79A2B379",                                              /* bat */
        "-79C9 #n-C9C7D7D9C9",                                      /* pipe */
        "-797A #y5D5D6A8A9D9D5D -7D7E",                             /* hand bell */
        "#y566889A8B6977756",                                       /* banana */
        "#x-68B8BA6A68 -C7CB",                                       /* arm gun */
        "#r6787998B6B5967",                                         /* glove */
        "#b4646A6A6A97C4946 y-777A",                                /* shield */
        "#n5696A8AD9F5F4D4856 -48A8 -4DAD",                         /* barrel */
        "#r3B3B486696B8CBCB3B -5B5F9F9B -6D6E -8D8E",               /* mushroom */
        "-3F39B9BF3F #r-2974C929 #n-5F5C7C7F5F #y-8B8DADAB8B -A6A4", /* house */
        "#b-76A97D4976",                                            /* gem */
        "#r5898BABD9F5F3D3A58 -3CBC",                               /* ball */
        "5898BABD9F5F3D3A58 -7A7B -7D7E",                           /* the snowman's middle */
        "#p-6F697898A9AFAF9E8F7E6F -7B7C -9B9C",                    /* ghost */
        "#k-355665768596B594735435",                                /* a bat on the wing */
        "b6A8A9C8E6E5C6A b-6B6C",                                   /* bubble */
        "#o-557579999B5B55 -5777 -5979 -797B",                      /* block, L */
        "#p-47A7A9898B6B694947 -6769 -8789 -6989",                  /* block, T */
        "b-5999 b-678B b-6B87",                                     /* snowflake */
        "b-6989 b-787A",                                            /* a small one */
        "#g-7247673CBC87A772 #n-6C6F8F8C6C #y-60807160 r-595A r-8A8B", /* Christmas tree */
        "#r-7C49475666778696A7A97C",                                /* heart */
        "#y76A97C4976 -787A",                                       /* coin */
        "#x1E1B4A4C9CAAEBEE1E #k1E3C5E3F1E #kAECCEECFAE -9A89",     /* kart */
        "#x2857B7E9BB4B2A28 #x-28154728 #x-6A4E7E9A6A #x-6855759868 b-A8A9 b-C8C9",                    /* aeroplane */
        "#y5797B9B97B7BBDBD9F5F3D3957 -6869",                       /* chomper */
        "#y5797B9BD9F5F3D3957 -6869 -8BBB",                         /* and with its mouth shut */
        "#y-493521436585A2C1B4B8AAAB4B49 -5759 -9799 687988 #y-BAD8C6F5E8D9DBBA -5B4E7E -9BBE8E", /* pet */
        "#b-2D25656D2D #r-6D61A1AD6D #g-ADA7D7DDAD -1DED y-838B y-444B y-B9BB", /* town */
        "#g-64A4C6C8A9AD5D3B4764 -55345637583A -9697 -6D6F8F -9D9FBF", /* dragon */
        "7394A6987958465473"};                                      /* the round head */
    static const struct {const char *key;unsigned char v[7];} keys[]={  /* head, right, left or body, beside, how, colours, more */
        {"Mario Kart",{A_CAP,0,A_KART,A_BUBBLE,BODY|NOARMS|1,INK(1,1),RISE|LEFT|NOMOUTH}},
        {"Mario",{A_CAP,0,0,A_SHROOM,BOUNCE|1,INK(1,2),NOMOUTH}},
        {"Giana",{A_HAIR,0,0,A_GEM,BOUNCE|1,INK(4,7),FLIP}},
        {"Snowman",{A_SNOW,0,A_SNOWB,A_FLAKE,BODY|FALL,INK(0,15),0}},
        {"EarthBound",{A_BALLCAP,A_BAT,0,A_FLAKE,FALL,INK(1,4),0}},
        {"DKC",{A_APE,A_BANANA,0,A_BARREL,BOUNCE|LONG,INK(5,5),SPIN}},
        {"Home Alone",{A_HAT,0,0,A_HOUSE,1,INK(1,3),OH}},
        {"Chrono",{A_HAIR,A_SWORD,0,0,0,INK(6,2),0}},
        {"Zelda",{A_ELF,A_SWORD,A_SHIELD,A_HEART,BOUNCE,INK(3,3),0}},
        {"Tetris",{A_HAT,0,0,A_TETL,FALL|3,INK(5,1),SPIN}},
        {"Metroid",{A_VISOR,A_GUN,0,0,0,INK(6,6),NOEYES|NOMOUTH}},
        {"Turrican",{A_VISOR,A_GUN,0,0,2,INK(2,2),NOEYES|NOMOUTH}},
        {"Mega Man",{A_HELMET,A_GUN,0,0,1,INK(2,2),0}},
        {"Castlevania",{A_BAND,0,0,A_VBAT,WHIP|BOUNCE,INK(1,5),0}},
        {"Pokemon",{A_NONE,0,A_PET,A_BALL,BODY|NOARMS|BOUNCE|1,0,SPIN}},
        {"Goemon",{A_HAIR,A_PIPE,0,A_COIN,BOUNCE|3,INK(2,1),FLIP}},
        {"Street",{A_BAND,A_GLOVE,A_GLOVE,0,2,INK(1,15),0}},
        {"Mortal",{A_BAND,A_GLOVE,A_GLOVE,0,2,INK(2,4),0}},
        {"Punch",{A_BAND,A_GLOVE,A_GLOVE,0,2,INK(3,15),0}},
        {"Final",{A_MAGE,A_STAFF,0,0,0,INK(2,2),0}},
        {"Air M",{A_NONE,0,A_PLANE,0,BODY|NOARMS,2,0}},{"1942",{A_NONE,0,A_PLANE,0,BODY|NOARMS,3,0}},
        {"After",{A_NONE,0,A_PLANE,0,BODY|NOARMS,1,0}},{"Space",{A_NONE,0,A_PLANE,0,BODY|NOARMS,6,0}},
        {"Parodius",{A_NONE,0,A_PLANE,A_BUBBLE,BODY|NOARMS|BOUNCE,7,0}},
        {"Pac-Man",{A_NONE,0,A_CHOMP,A_GHOST,BODY|NOARMS|BOUNCE|1,0,0}},
        {"Sim City",{A_NONE,0,A_TOWN,A_FLAKE,BODY|NOARMS|FALL,0,0}},
        {"Bubble",{A_NONE,0,A_DRAGON,A_BUBBLE,BODY|NOARMS|1,0,RISE}},
        {"",{A_HAT,A_BELL,0,A_FLAKE,FALL,INK(1,3),CAROL}}};  /* the Christmas tunes: a caroller, or the snowman */
    /* shoulder angle and swing, elbow bend and swing, dip, hop, kick (eighths); arms in turn */
    static const signed char sty[4][8]={{-5,6,-4,5,3,0,0,1},{-2,8,-2,2,2,4,0,0},{2,2,-11,11,2,0,0,1},{4,1,18,1,6,0,7,1}};
    static const unsigned char rgb[8][3]={{24,22,26},{214,40,36},{46,96,208},{44,150,66},{246,200,40},{150,92,46},{240,128,30},{240,136,164}};
    const unsigned char *v;const signed char *p;
    unsigned h=doodle_hash;
    int i=0,m,f2,side,k=art_col[0],c1,c2,beside;
    float t=doodle_t,u=(float)fmod(t+h%100,100),a=(t+(int)(h&15))*.5f,s=(float)sin(a),hop=(float)sin(a+a);
    float hx,hy,nx,ny,fx,fy,r;
    if(!art_col[1])for(i=0;i<8;i++)art_col[i]=pal_nearest(rgb[i][0],rgb[i][1],rgb[i][2]);
    art_col[8]=-1;k=art_col[0];
    for(i=0;!strstr(title,keys[i].key);i++);
    v=keys[i].v;m=v[4];beside=v[3];c1=v[5]&15;
    if(!*keys[i].key){
        if(h&1)v=keys[3].v,m=v[4];
        else{if(h&4)beside=A_TREE,m&=~FALL;if(h&8)c1=3;}
        m|=h>>1&1;
    }
    f2=v[6];c2=v[5]>>4;p=sty[m&3];
    if(c1>8)c1=8;
    if(c2>8)c2=8;
    art_seed=h+(unsigned)(t/4)*977u;art_w=.8f;
    art_sx=u<13&&!(m&BODY)?(float)cos(u*.5f):1;
    if(art_sx*art_sx<.3f)art_sx=art_sx<0?-.55f:.55f;
    art_ox=x;art_oy=y-(hop>0?hop*p[5]*ART_K:0);
    hx=2.5f*s;hy=-10+p[4]*(.5f-.5f*(float)cos(a+a));
    nx=1.7f*hx;ny=hy-10;
    if(m&BODY){
        hy=-28-hy;nx=hx;
        if(v[2]==A_TOWN)hx=nx=0,hy=-18;
        if(v[2]==A_PLANE){
            hy=-28+4*(float)sin(a*.5f);
            r=7*(float)sin(t*2.2f);art_pen(hx+24,hy-r,hx+24,hy+r,k);          /* its propeller */
        }
        ny=hy-1+5*(v[2]==A_KART);
        art_path(hx,hy,P[v[2]+(v[2]==A_CHOMP&&sin(t*1.3f)>0)],v[2]==A_PLANE?.1f*s:0,1,c1);
        if(v[2]==A_CHOMP)for(i=0;i<2;i++){r=hx+18+(float)fmod(400-t*1.3f+i*11,22);art_pen(r,hy+3,r,hy+4,art_col[4]);}
    }else{
        for(side=-1;side<2;side+=2){                        /* legs and shoes: the feet stay where they are */
            float kk=side*s*p[6];
            if(kk<0)kk=0;
            fx=side*(5+kk);fy=-kk*.6f-2;
            pt[0][0]=hx+side*3;pt[1][0]=hy;
            art_limb((pt[0][0]+fx)/2+side*(1.5f+(hy+10)*.9f),(hy+fy)/2,fx,fy,k);
            pt[0][0]=pt[0][4]=fx-side*2;pt[0][1]=pt[0][2]=fx+side*6;pt[0][3]=fx-side*2;
            pt[1][0]=pt[1][1]=pt[1][4]=fy-2;pt[1][2]=pt[1][3]=fy+2;
            art_stroke(5,0,k,art_col[c2==5?0:5]);
        }
        pt[0][0]=pt[0][4]=nx-7;pt[0][1]=nx+7;pt[0][2]=hx+6;pt[0][3]=hx-6;  /* a bean of a body in its jumper */
        pt[1][0]=pt[1][1]=pt[1][4]=ny;pt[1][2]=pt[1][3]=hy+2;
        art_stroke(5,0,k,art_col[c2]);
    }
    if(!(m&NOARMS))for(side=-1;side<2;side+=2){
        float ph=a+(side<0?p[7]*3.14f:0),th=(p[0]+p[1]*(float)sin(ph))/8,len=side*(m&LONG?10:7),ex,ey;
        int prop=v[side>0?1:2];
        pt[0][0]=nx+side*5;pt[1][0]=ny+3;
        ex=pt[0][0]+len*(float)cos(th);ey=pt[1][0]+side*len*(float)sin(th);
        if(prop==A_GUN)th=.2f*(float)sin(ph)-.1f;               /* held out level */
        else if(prop==A_SHIELD)th=1+.2f*(float)sin(ph);        /* kept low, off the face */
        else th+=(p[2]+p[3]*(float)sin(ph+1))/8;
        fx=ex+len*(float)cos(th);fy=ey+side*len*(float)sin(th);
        if(f2&OH&&u>50&&u<80){ex=nx+side*12;ey=ny+1;fx=nx+side*8;fy=ny-6;}  /* hands to the cheeks */
        art_limb(ex,ey,fx,fy,k);
        if(prop&&!(m&BODY)){
            art_path(fx,fy,P[prop],prop==A_GUN?th:prop<=A_BANANA?side*(.25f+.4f*(float)sin(ph+1)):0,1,c1);
            if(prop==A_GUN)for(i=0;i<2;i++){                /* and what it fires */
                r=20+(float)fmod(t*2.5f+i*12,24);
                art_pen(fx+r*(float)cos(th),fy+r*(float)sin(th),fx+(r+2)*(float)cos(th),fy+(r+2)*(float)sin(th),art_col[6]);
            }
        }else art_blob(fx,fy,3,3,k,-1);
        if(side>0&&m&WHIP){
            pt[0][0]=fx;pt[1][0]=fy;
            for(i=1;i<9;i++){
                r=.9f*(float)sin(a+a-i*.7f)-.4f;
                pt[0][i]=pt[0][i-1]+4*(float)cos(r);pt[1][i]=pt[1][i-1]+4*(float)sin(r);
            }
            art_stroke(9,0,art_col[5],-1);
        }
    }
    if(v[0]<A_NONE){                                        /* the head lolls with the sway; then its face; then the hat */
        int oh=f2&OH&&u>50&&u<80,sing=f2&CAROL&&hop>0;
        r=.14f*s;fx=nx+9*r+s;fy=ny-9;
        art_path(nx,ny,P[v[0]<A_VISOR?A_HEAD:v[0]],r,1,c1);
        art_w=.3f;
        if(!(f2&NOEYES))for(side=-1;side<2;side+=2){
            if(fmod(t+h%37,37)<1.5f)art_pen(fx+side*3-1,fy-1,fx+side*3+1,fy-1,k);       /* a blink */
            else art_pen(fx+side*3,fy-2,fx+side*3,fy-1,k);
            art_pen(fx+side*5.5f,fy+1,fx+side*5.5f,fy+2,art_col[7]);                    /* rosy cheeks */
        }
        if(!(f2&NOMOUTH)){
            if(oh||sing)art_blob(fx,fy+4,2.6f,2.6f,k,-1);
            else{pt[0][0]=fx-4;pt[1][0]=fy+2;pt[0][1]=fx;pt[1][1]=fy+7;pt[0][2]=fx+4;pt[1][2]=fy+2;art_stroke(3,0,k,-1);}
        }
        art_w=.8f;
        if(v[0]<A_VISOR)art_path(nx,ny,P[v[0]],r,1,c1);
    }
    art_sx=1;art_oy=y;
    if(beside){
        if(m&FALL)for(i=0;i<3;i++){
            r=(float)fmod(t*2+i*17+(int)(h&7),30);
            art_path(30+i*16+2*(float)sin(t*.25f+i*2),-38+r,P[beside+(i&1)],f2&SPIN?(int)(r/10)*1.5708f:0,1,c1);
        }else if(f2&RISE)for(i=0;i<2;i++){
            r=(float)fmod(t*.04f+i*.5f,1);
            art_path((f2&LEFT?-34-12*r:34+6*(float)sin(r*6)),-22-(f2&LEFT?8:22)*r,P[beside],0,.4f+.6f*r,c1);
        }else{
            r=(float)sin(a+1);
            if(f2&FLIP)art_sx=(float)cos(t*.35f);
            art_ox=x+54*ART_K;art_oy=y-ART_K*(18+(m&BOUNCE?10*(r<0?-r:r):0));
            art_path(0,0,P[beside],f2&SPIN?t*.2f:0,1,c1);
        }
    }
    art_sx=1;
}
void liner_animate(double t,int playing)
{
    unsigned h=art_hash(music_song_title());int q;
    if(playing)doodle_t=(float)fmod(t,36000)*12;
    q=(int)(doodle_t*1.25f);                                /* fifteen pictures a second */
    if(h!=doodle_hash){Rect w={R.x,R.y,TW,TH};doodle_hash=h;dirty_addr(&w);}
    if(q!=doodle_q){Rect w={R.x+TW-178,R.y+LINE0+4,164,70};doodle_q=q;dirty_addr(&w);}
}
