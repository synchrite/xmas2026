/* Pen-stroke dancers for the cassette label.  No bitmaps or frame sheets: a jointed figure whose
 * angles follow the clock, with heads, hand props and companions that are short pen paths.
 * A path is pairs of hex digits (x then y, 3 pixels a unit, (7,9) the point it hangs from:
 * the neck, the grip or the hip; row F is the ground); a space lifts the pen. */
static int doodle_q;                /* the clock in twelfths of a second, while a tune plays */
static unsigned doodle_hash;
static float art_sx = 1, art_x, art_y;      /* sideways scale (a turn on the spot), the pen */
static int art_ox, art_oy;
static void art_path(int x,int y,const char *s,int ink)
{
    int down=0,px=0,py=0,n=0;
    for(;*s;s++){
        int a=s[0]-'0',b,xx,yy;
        if(a<0){down=0;continue;}
        b=*++s-'0';if(a>9)a-=7;if(b>9)b-=7;
        xx=x+(int)((a-7)*3*art_sx);yy=y+(b-9)*3+(int)((doodle_hash>>(n++%23))&1);
        if(down)line(px,py,xx,yy,ink);
        px=xx;py=yy;down=1;
    }
}
static void art_to(float x,float y,int ink)
{
    line(art_ox+(int)(art_x*art_sx),art_oy+(int)art_y,art_ox+(int)(x*art_sx),art_oy+(int)y,ink);
    art_x=x;art_y=y;
}
static void art_limb(float ang,float len,int ink){art_to(art_x+len*cos(ang),art_y+len*sin(ang),ink);}
static unsigned art_hash(const char *s)
{unsigned h=2166136261u;while(s&&*s)h=(h^(unsigned char)*s++)*16777619u;return h;}
enum {A_HAT,A_CAP,A_BALLCAP,A_APE,A_VISOR,A_HELMET,A_HAIR,A_BAND,A_MAGE,A_ELF,A_SNOW,
      A_SWORD,A_SHIELD,A_STAFF,A_GUN,A_GLOVE,A_BAT,A_PIPE,A_BELL,
      A_BARREL,A_SHROOM,A_HOUSE,A_BALL,A_GHOST,A_BUBBLE,A_TETL,A_TETT,A_FLAKE,A_FLAKE2,
      A_KART,A_PLANE,A_CHOMP,A_PET,A_TOWN,A_DRAGON,A_NONE};
enum {BOUNCE=4,FALL=8,BODY=16,NOARMS=32,LONG=64,WHIP=128};
static void cassette_doodle(int x,int y,const char *title)
{
    static const char *const P[]={
        "45436282A4A6886845 4494 63619193",                 /* woolly hat */
        "26244383A4A526 466586 4757 7787 5878",             /* cap and moustache */
        "36345383A4B535 4757 7787 4888",                    /* ball cap */
        "445393A4A799594744 5595 58678798 443546 A4B5A6",            /* ape */
        "35335282A4A8884835 4494864644",                    /* visor */
        "36335181A3A7884836 3656548486A6",                  /* helmet */
        "352243316281A193B4A8884835 4757 7787",             /* wild hair */
        "36345383A4A7884836 35A5 A4C3C6",                   /* headband */
        "286271A828 48499998 5969 7989",                    /* wizard hat */
        "45476888A7A545 45527395A5 95C4D7A5",               /* long pointed cap */
        "6345476989A7A58363 33B3 53519193 76A777 6565",     /* snowman's head */
        "7971 5898",                                        /* sword */
        "46A6A97C4946 777A",                                /* shield */
        "7F76 5472947654",                                    /* staff */
        "67A7AB6B67 A8C8CAAA",                              /* arm gun */
        "6787998B6B5967",                                   /* glove */
        "79A2B379",                                         /* bat */
        "79C9C7D7D9C9",                                     /* pipe */
        "797A 5D6A8A9D5D 7D7E",                             /* hand bell */
        "5696A8AD9F5F4D4856 48A8 4DAD",                     /* barrel */
        "3B486696B8CB3B 5B5F9F9B 6D6D 8D8D",                /* mushroom */
        "3F39B9BF3F 2974C9 6F6C8C8F A7A4",                  /* house */
        "5898BABD9F5F3D3A58 3CBC",                          /* ball; the snowman's middle */
        "6B6988A9BBBFAD9F8D7F6B 7A7A 9A9A",                 /* ghost */
        "6A8A9B9D8E6E5D5B6A 6C7B",                          /* bubble */
        "557579999B5B55 5777 5979 797B",                    /* block, L */
        "47A7A9898B6B694947 6769 8789 6989",                /* block, T */
        "5999 678B 6B87",                                   /* snowflake */
        "6989 787A",                                        /* a small one */
        "1D2A5A5C9CAADBED1D 2E3D4E3F2E BECDDECFBE 9A88",    /* kart */
        "1628B8D9BA2A16 694D6D99 D7DB",      /* aeroplane */
        "5797B97BBD9F5F3D3957 6969",                        /* chomper */
        "493521436585A2C1B4B8AAAB4B49 5757 9797 6888 BAD8C6F5E8D9DB 5B4E7E 9BBE8E", /* pet */
        "2D25656D 6D61A1AD ADA7D7DD 1DED 838B 444B B9BB",   /* town */
        "64A4C6C8A9AD5D3B4764 55345637583A 9696 6D6F8F 9D9FBF"};    /* dragon */
    static const struct {const char *key;unsigned char v[5];} keys[]={  /* head, right, left or body, beside, how */
        {"Mario Kart",{A_CAP,0,A_KART,0,BODY|NOARMS|1}},{"Mario",{A_CAP,0,0,A_SHROOM,BOUNCE|1}},
        {"Giana",{A_HAIR,0,0,A_SHROOM,BOUNCE|1}},{"Snowman",{A_SNOW,0,A_BALL,A_FLAKE,BODY|FALL}},
        {"EarthBound",{A_BALLCAP,A_BAT,0,A_FLAKE,FALL}},{"DKC",{A_APE,0,0,A_BARREL,BOUNCE|LONG}},
        {"Home Alone",{A_HAT,0,0,A_HOUSE,1}},{"Chrono",{A_HAIR,A_SWORD,0,0,0}},
        {"Zelda",{A_ELF,A_SWORD,A_SHIELD,0,0}},{"Tetris",{A_HAT,0,0,A_TETL,FALL|3}},
        {"Metroid",{A_VISOR,A_GUN,0,0,0}},{"Turrican",{A_VISOR,A_GUN,0,0,2}},
        {"Mega Man",{A_HELMET,A_GUN,0,0,1}},{"Castlevania",{A_BAND,0,0,0,WHIP}},
        {"Pokemon",{A_NONE,0,A_PET,A_BALL,BODY|NOARMS|BOUNCE|1}},{"Goemon",{A_HAIR,A_PIPE,0,0,3}},
        {"Street",{A_BAND,A_GLOVE,A_GLOVE,0,2}},{"Mortal",{A_BAND,A_GLOVE,A_GLOVE,0,2}},
        {"Punch",{A_BALLCAP,A_GLOVE,A_GLOVE,0,2}},{"Final",{A_MAGE,A_STAFF,0,0,0}},
        {"Air M",{A_NONE,0,A_PLANE,0,BODY|NOARMS}},{"1942",{A_NONE,0,A_PLANE,0,BODY|NOARMS}},
        {"After",{A_NONE,0,A_PLANE,0,BODY|NOARMS}},{"Space",{A_NONE,0,A_PLANE,0,BODY|NOARMS}},
        {"Parodius",{A_NONE,0,A_PLANE,A_BUBBLE,BODY|NOARMS|BOUNCE}},
        {"Pac-Man",{A_NONE,0,A_CHOMP,A_GHOST,BODY|NOARMS|BOUNCE|1}},
        {"Sim City",{A_NONE,0,A_TOWN,A_FLAKE,BODY|NOARMS|FALL}},
        {"Bubble",{A_NONE,0,A_DRAGON,A_BUBBLE,BODY|NOARMS|BOUNCE|1}},
        {"",{A_HAT,A_BELL,0,A_FLAKE,FALL}}};               /* the Christmas tunes: a caroller, or the snowman */
    /* shoulder angle and swing, elbow bend and swing, dip, hop, kick (eighths); arms in turn */
    static const signed char sty[4][8]={{-5,6,-4,5,3,0,0,1},{-2,8,-2,2,2,4,0,0},{2,2,-11,11,2,0,0,1},{4,1,18,1,6,0,7,1}};
    const unsigned char *v;const signed char *p;
    unsigned h=doodle_hash,u=((unsigned)doodle_q+h)%100;
    int i=0,m,side,ink=c_ink,acc=(h&8)?c_red:c_marker;
    float a=(doodle_q+(int)(h&15))*.5f,s=sin(a),hop=sin(a+a),hx,hy,nx,ny;
    while(!strstr(title,keys[i].key))i++;
    v=keys[i].v;m=v[4];
    if(!*keys[i].key){if(h&1)v=keys[3].v,m=v[4];m|=h>>1&1;}
    p=sty[m&3];
    art_sx=u<13?cos(u*.5f):1;
    art_ox=x;art_oy=y-(hop>0?(int)(hop*p[5]):0);
    hx=2.5f*s;hy=-14+p[4]*(.5f-.5f*cos(a+a));
    nx=1.7f*hx;ny=hy-10;
    if(m&BODY){
        hy=-32-hy;nx=hx;ny=hy-1;
        art_path(x+(int)hx,art_oy+(int)hy,P[v[2]],ink);
    }else{
        art_x=nx-6;art_y=ny+2;
        art_to(nx+6,ny+2,ink);art_to(hx+3,hy,ink);art_to(hx-3,hy,ink);art_to(nx-6,ny+2,ink);
        for(side=-1;side<2;side+=2){
            float k=side*s*p[6],fx,fy;
            if(k<0)k=0;
            fx=side*(6+k);fy=-k*.5f;
            art_x=hx+side*3;art_y=hy;
            art_to((art_x+fx)/2+side*(2+(hy+14)*.7f),(hy+fy)/2,ink);
            art_to(fx,fy,ink);art_to(fx+side*3,fy,ink);
        }
    }
    if(v[0]<A_NONE)art_path(x+(int)(nx*art_sx),art_oy+(int)ny,P[v[0]],ink);
    if(!(m&NOARMS))for(side=-1;side<2;side+=2){
        float ph=a+(side<0?p[7]*3.14f:0),th=(p[0]+p[1]*sin(ph))/8,len=m&LONG?11:8;
        int prop=v[side>0?1:2];
        art_x=nx+side*6;art_y=ny+2;
        len*=side;
        art_to(art_x+len*cos(th),art_y+side*len*sin(th),ink);
        th+=(p[2]+p[3]*sin(ph+1))/8;
        art_to(art_x+len*cos(th),art_y+side*len*sin(th),ink);
        if(prop&&!(m&BODY))art_path(art_ox+(int)(art_x*art_sx),art_oy+(int)art_y,P[prop],acc);
        if(side>0&&m&WHIP)for(i=0;i<8;i++)art_limb(.9f*sin(a+a-i*.7f)-.4f,4,acc);
    }
    art_sx=1;
    if(v[3]){
        if(m&FALL)for(i=0;i<3;i++)art_path(x+36+i*20,y-42+(doodle_q*2+i*17+(int)(h&7))%36,P[v[3]+(i&1)],acc);
        else{s=sin(a+1);art_path(x+54,y-18-(m&BOUNCE?(int)(9*(s<0?-s:s)):0),P[v[3]],acc);}
    }
}
void liner_animate(double t,int playing)
{
    unsigned h=art_hash(music_song_title());int q=playing?(int)(t*12):doodle_q;
    if(h!=doodle_hash){Rect w={R.x,R.y,TW,TH};doodle_hash=h;dirty_addr(&w);}
    if(q!=doodle_q){Rect w={R.x+TW-166,R.y+LINE0+15,134,54};doodle_q=q;dirty_addr(&w);}
}
