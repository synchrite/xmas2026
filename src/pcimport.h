/* Dandy text-screen frontend. The catalogue and payloads live in imports.c. */
#define APP_IMPORT NAPP
static int ram_game=-1,ram_node;
static double scan_due;
static void ram_show(void)
{
    char b[80];int i,page=sel/8*8,n=import_count();
    cls();center(0,"DANDY DISK IMPORT / RAM LIBRARY",PAL_YELLOW);
    center(1,"Loaded into RAM only. Lost on exit or reboot.",PAL_AMBER);
    if(music_playing())center(2,music_song_title(),PAL_WHITE);
    if(ram_game>=0){
        const char *p=import_game_text(ram_game,ram_node);int row=4;
        center(3,import_title(ram_game),PAL_CYAN);
        while(*p && row<10){int k=0;while(*p && *p!='\n' && k<57)b[k++]=*p++;if(*p=='\n')p++;b[k]=0;put(row++,1,b,PAL_WHITE);}
        for(i=0;i<2;i++)if(import_game_next(ram_game,ram_node,i)!=65535){
            snprintf(b,sizeof b,"%d. %.47s",i+1,import_game_choice(ram_game,ram_node,i));put(12+i*2,2,b,PAL_GREEN);
        }
        center(18,"1/2 = choose   R = restart   Esc = RAM library",PAL_AMBERDIM);return;
    }
    put(3,1,"A: FLOPPY A",PAL_GREEN);put(3,20,"B: FLOPPY B",PAL_GREEN);put(3,39,"F: CURRENT FOLDER",PAL_GREEN);
    center(4,"Songs: MOD   TV: DTV   Adventures: DGA",PAL_CYAN);
    put(5,1,import_status(),PAL_AMBER);
    for(i=page;i<n && i<page+8;i++){
        const char *kind=import_kind(i)==IMPORT_SONG?"SONG":import_kind(i)==IMPORT_TV?"TV":"GAME";
        snprintf(b,sizeof b,"%2d %-4s %.39s",i+1,kind,import_title(i));put(7+i-page,1,b,PAL_GREEN);
    }
    if(n)hi_row=7+sel-page;
    else center(10,"Insert a content disk, then choose A or B.",PAL_GREEN);
    if(n)center(15,"S: first song   T: first TV   G: first game",PAL_AMBERDIM);
    snprintf(b,sizeof b,"%d items / %u KB in RAM. Original files stay on disk.",n,(import_bytes()+1023)/1024);center(16,b,PAL_CYAN);
    if(!import_busy() && n)center(17,"Content disk may be ejected. Return the card disk.",PAL_AMBERDIM);
    center(18,import_busy()?"Loading disk -> RAM... Esc = stop scan":"Arrows / PgUp / PgDn   Enter = use   Esc = disks",PAL_AMBERDIM);
}
static void ram_open(void)
{
    nar_stop();sing_free();zak_stop();app=APP_IMPORT;st=ST_APP;sel=0;ram_game=-1;ram_show();dirty_all();
}
static void ram_key(int k)
{
    if(ram_game>=0){
        if(k==K_Escape)ram_game=-1;
        else if(k=='r'||k=='R')ram_node=0;
        else if(k=='1'||k=='2'){
            int next=import_game_next(ram_game,ram_node,k-'1');if(next!=65535)ram_node=next;
        }
        ram_show();return;
    }
    if(k==K_Escape){
        if(import_busy()){import_cancel();ram_show();}else to_menu();return;
    }
    if(import_busy())return;
    if(k=='a'||k=='A'||k=='b'||k=='B'||k=='f'||k=='F'){
        import_begin(k=='a'||k=='A'?"A:\\":k=='b'||k=='B'?"B:\\":".");scan_due=real_t+.2;ram_show();return;
    }
    if(import_count()){
        if(k=='s'||k=='S'||k=='t'||k=='T'||k=='g'||k=='G'){
            int i,kind=k=='s'||k=='S'?IMPORT_SONG:k=='t'||k=='T'?IMPORT_TV:IMPORT_GAME;
            for(i=0;i<import_count();i++)if(import_kind(i)==kind){sel=i;k=K_Return;break;}
        }
        if(k==K_Up)sel=(sel+import_count()-1)%import_count();
        else if(k==K_Down)sel=(sel+1)%import_count();
        else if(k==K_PageUp)sel=sel>8?sel-8:0;
        else if(k==K_PageDown)sel=sel+8<import_count()?sel+8:import_count()-1;
        else if(k==K_Return||k==' '){
            if(import_kind(sel)==IMPORT_SONG)import_play_song(sel);
            else if(import_kind(sel)==IMPORT_TV){room_watch_import(sel);pc_close();return;}
            else {ram_game=sel;ram_node=0;}
        }
    }
    ram_show();
}
