/* Tiny pen-stroke doodles: shared body/poses, a few heads and game props.
 * No bitmap assets or frame sheets. Coordinates are hexadecimal pen points. */
static int doodle_pose;
static unsigned doodle_hash;
static int art_digit(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;}
static void art_path(int x,int y,const char *s,int ink,int pose)
{
    int down=0,px=0,py=0,n=0,lean=pose==1?1:pose==3?-1:0;
    while(*s){
        int a=art_digit(s[0]),b=s[1]?art_digit(s[1]):-1;
        if(*s==';'){down=0;s++;continue;}
        if(a<0||b<0){s++;continue;}
        {int xx=x+a*2+(b-7)*lean/4,yy=y+b*2+(pose&1?1:0)+(int)((doodle_hash>>(n++%23))&1);
         if(down)line(px,py,xx,yy,ink);
         px=xx;py=yy;down=1;}
        s+=2;
    }
}
static unsigned art_hash(const char *s)
{unsigned h=2166136261u;while(s&&*s)h=(h^(unsigned char)*s++)*16777619u;return h;}
static int art_kind(const char *s)
{
    static const struct {const char *key;unsigned char kind;} keys[]={
        {"Mario",1},{"EarthBound",2},{"DKC",3},{"Donkey",3},{"Metroid",4},
        {"Mega Man",5},{"Goemon",6},{"Street Fighter",7},{"Mortal",7},{"Punch-Out",7},
        {"Final Fantasy",8},{"Chrono",8},{"Air Management",9},{"Pac-Man",10},
        {"Pokemon",11},{"Sim City",12},{"Bubble Bobble",13},{"Giana",1},
        {"Parodius",14},{"Space Harrier",14},{"After Burner",14},{"Turrican",4}};
    int i;for(i=0;i<(int)(sizeof keys/sizeof keys[0]);i++)if(strstr(s,keys[i].key))return keys[i].kind;
    return 0;
}
static void cassette_doodle(int x,int y,const char *title)
{
    static const char *heads[]={
        "45,43,62,82,A4,A6,88,68,45;44,94;63,61,91,93", /* winter hat */
        "26,24,43,83,A4,A5,26;46,65,86;47,57;77,87;58,78", /* cap and moustache */
        "36,34,53,83,A4,B5,35;47,57;77,87;48,88", /* Ness's baseball cap */
        "46,32,53,63,81,A3,B6,A9,49,36,46;58,88;56,66;86,96", /* gorilla */
        "35,33,52,82,A4,A8,88,48,35;44,94,86,46,44", /* visor */
        "36,33,51,81,A3,A7,88,48,36;36,56,54,84,86,A6", /* helmet */
        "35,22,43,31,62,81,A1,93,B4,A8,88,48,35;47,57;77,87", /* Goemon hair */
        "36,34,53,83,A4,A7,88,48,36;35,A5;A4,C3,C6", /* headband */
        "28,62,71,A8,28;48,49,99,98;59,69;79,89"}; /* mage hat */
    int kind=art_kind(title),pose=(doodle_pose+(doodle_hash&3))&3;
    int ink=c_ink,accent=(doodle_hash&8)?c_red:c_marker,swing=pose==1?2:pose==3?-2:0;
    if(kind<=8){
        art_path(x,y,heads[kind],ink,pose);
        art_path(x,y,"58,4B,AB,98;5B,9B",ink,pose);
        line(x+9,y+17,x+3,y+15+swing,ink);line(x+19,y+17,x+27,y+13-swing,ink);
        line(x+12,y+23,x+7-swing,y+31,ink);line(x+7-swing,y+31,x+3-swing,y+31,ink);
        line(x+17,y+23,x+22+swing,y+30,ink);line(x+22+swing,y+30,x+27+swing,y+30,ink);
        if(kind==1)art_path(x,y,"44,54,65,74,84",accent,pose);
        if(kind==2)art_path(x,y,"59,99;2A,11,22,3A",accent,pose);
        if(kind==3)art_path(x,y,"68,89,7B,68",accent,pose);
        if(kind==4||kind==5)art_path(x,y,"A8,D8,DA,AA,A8;DA,EA",accent,pose);
        if(kind==6)art_path(x,y,"A8,D8,D6,E6,E9,D9",accent,pose);
        if(kind==7)art_path(x,y,"18,07,05,26,28;D6,E5,F6,E8,D6",accent,pose);
        if(kind==8)art_path(x,y,"D3,DB;C3,D1,E3,D4,C3",accent,pose);
    }else if(kind==9||kind==14){
        art_path(x,y,kind==9?"05,65,92,B4,96,F7,C8,BA,98,58,05;67,6B,8A,98;13,24,26;58,59":
            "07,58,AB,F7,A6,51,65,07;58,A8,97;13,33;1B,3A",ink,pose);
    }else if(kind==10){
        art_path(x,y,"A3,72,43,25,27,49,79,AA,67,A3;55,55",ink,pose);
        art_path(x+18,y+3,"67,65,84,A5,B7,BB,A9,9B,89,7B,67;76,76;96,96",accent,pose);
    }else if(kind==11){
        art_path(x,y,"49,35,21,43,65,85,A2,C1,B4,B8,AA,AB,4B,49;57,57;97,97;68,88;49,39;A9,B9",ink,pose);
        art_path(x,y,"BA,D8,C6,F5,E8,D9,DB;5B,4E,7E;9B,BE,8E",accent,pose);
    }else if(kind==12){
        art_path(x,y,"2D,25,65,6D;6D,61,A1,AD;AD,A7,D7,DD;1D,ED;83,8B;44,4B;B9,BB",ink,pose);
    }else{
        art_path(x,y,"3A,25,42,73,A4,B7,99,AB,5C,3A;45,65;87,A7;6B,5E,3E;9B,BE,DE",ink,pose);
        art_path(x+15,y-4,"42,63,65,47,25,23,42;A5,B6,A7,96,A5",accent,pose);
    }
    /* Little eighth notes double as per-track pen flourishes. */
    line(x+39,y+7+swing,x+39,y+15+swing,ink);line(x+39,y+7+swing,x+44,y+9+swing,ink);
    line(x+36,y+16+swing,x+39,y+15+swing,ink);
    if(doodle_hash&1){line(x+44,y+24-swing,x+44,y+30-swing,accent);line(x+41,y+31-swing,x+44,y+30-swing,accent);}
}
void liner_animate(double t,int playing)
{
    unsigned h=art_hash(music_song_title());int pose=playing?(int)(t*6)&3:0;
    if(h!=doodle_hash){Rect q={R.x,R.y,TW,TH};doodle_hash=h;dirty_addr(&q);}
    if(pose!=doodle_pose){Rect q={R.x+TW-105,R.y+LINE0+21,78,43};doodle_pose=pose;dirty_addr(&q);}
}
