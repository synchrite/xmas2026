/* Santa's plate (25 December 2026): cookies and a glass of milk on the hearth, included by props.c.
   Up to Christmas Eve the plate is full and the front cookie can be nibbled, three bites and there is a fresh one.
   From Christmas Day to New Year's Day Santa has been: crumbs, an empty glass and a note, which a click reads.
   If midnight comes while the room is on the screen, it happens then.  Clicking the note a second time brings out a
   fresh plate for the rest of the session.  Nothing is saved.  tools/paint_cookies.py writes the art below. */
/* art */
#define CK_W 74
#define CK_H 34
#define CK_X 458
#define CK_Y 392
#define CKF_W 17
#define CKF_H 11
#define CKF_X 12
#define CKF_Y 16
static const unsigned char ck_rgb[62][3] = {{30, 2, 0}, {39, 9, 4}, {50, 11, 5}, {60, 16, 7}, {58, 18, 12}, {67, 27, 6}, {81, 26, 15}, {68, 30, 25}, {87, 35, 7}, {73, 36, 33}, {110, 37, 6}, {88, 37, 29}, {94, 51, 11}, {105, 50, 7}, {40, 96, 36}, {91, 45, 39}, {102, 48, 37}, {142, 34, 15}, {128, 55, 13}, {123, 67, 14}, {121, 52, 35}, {117, 54, 45}, {134, 57, 35}, {143, 74, 9}, {100, 64, 65}, {131, 63, 54}, {145, 66, 44}, {177, 63, 30}, {151, 70, 50}, {167, 86, 20}, {135, 74, 73}, {129, 102, 63}, {176, 78, 49}, {224, 44, 35}, {218, 53, 34}, {163, 82, 65}, {186, 108, 24}, {147, 85, 92}, {190, 84, 51}, {195, 86, 50}, {186, 93, 67}, {208, 97, 57}, {138, 128, 104}, {236, 90, 44}, {169, 108, 97}, {221, 104, 60}, {203, 129, 65}, {229, 111, 62}, {207, 109, 87}, {238, 120, 67}, {188, 128, 123}, {221, 142, 93}, {240, 155, 101}, {210, 160, 134}, {206, 196, 168}, {247, 184, 148}, {255, 223, 155}, {250, 204, 189}, {236, 230, 208}, {255, 236, 199}, {255, 255, 230}, {255, 255, 249}};
static const char ck_full[] =
    ".........................................................................."
    ".........................................................................."
    ".........................................................................."
    "...........................................HYeeYePP......................."
    ".........................................YyyfeQVQeesL....................."
    "........................................J21ZZQVLQLVewH...................."
    "........................................H31yleQVQeesjJ...................."
    ".........................................1yVllsllQQZs....................."
    ".........................................1y2276752ysc....................."
    "..................HLPC...................y8886867573j....................."
    "...............QfuuzuzocG................y6868665511Z....................."
    "..............sz0wwwzopoza...............s8996755231j....................."
    ".............fzzwwo53mbgbuU..............s6966552211V....................."
    "........PVfaQu0w37zoow5obooHVHJ..........f898675523yZ....................."
    "......Luz1qqYuuwozg31owbbuXsz0uoUH.......f6968552211Q....................."
    ".....V0yqqqqYczuzoozzbmgumaq6251zoP......e789675523yZ....................."
    "....Czuqq0qqTQaokuuumukoXWI12OO21ud......e596655221zL....................."
    "....Lz1qqqqfbRVdgdogjacWaIj151222uuI.....Y799675523yV....................."
    "....Duuqqq52ZfOQMaWgSWKQY21qsbs11udH.....Y598855221yL....................."
    "....JduuzqqfqfukoNHCHGju01fVsoujfUWF.....P789675523wQ....................."
    ".....QaodukudocaSQjwoVaoTfz0ucjzuudL.....J496755221wE....................."
    "......ZagdoaaScUVy5231ZUszzauWocVouoL....H789675513wJ....................."
    "....50nsYVKUIQPl1111131Yz0uaozuocukuM....J186855221sH....................."
    "...3rz7651ysy1113131313fzz0uzoQcuuukV....H389675523oP....................."
    "..6it761szyzy1z1z111131fauuzuudukpdcFy....186755221jE.E.E................."
    "..7ix68yzy1z1z1111313131UdoouuuooacSLs....189675513jEE.EEE.E.............."
    ".Es3i0661zyzy1y111111313sVXgcgSWSaILjZBEE.f1262511lZEEEEEEEEE.E..........."
    "..Js5zvz753111113131313351sQVUUIQLjjZE.E.E.JVPQLQJPE.EEE.EEE.E............"
    "...ELs11www0132313131313111yjcWjclQJAEEEEEEEE.EEEEEEEEEEEEEEE............."
    ".....CPVss1yzwwwzwzwwozowjojsjeQPEHEEE.EEE.E.E...E.E.E.E.E................"
    "........BEEPQeZlesejejZeVZLPFHBEEEEEEEEEE.E..............................."
    "..............HCHEHCHEHCHE.E.E.E.E.E.E...................................."
    "....................E.E.E.E.E.E.E........................................."
    "..........................................................................";
static const char ck_eaten[] =
    ".........................................................................."
    ".........................................................................."
    ".........................................................................."
    "...........................................HYeeYePP......................."
    ".........................................YyyfeQVQeesL....................."
    "........................................J21ZZQVLQLVewH...................."
    "........................................H31yleQVQeesjJ...................."
    ".........................................1yVlelZlQQZs....................."
    ".........................................1sZQVLQGPLZc....................."
    ".........................................y1ZZQVLQLVjj....................."
    ".........................................y3311syy113Z....................."
    ".........................................s18yyysslecj....................."
    ".........................................sz6eyLQGPLjV....................."
    ".........................................f16lyVLQLVjZ...........PPffqe...."
    ".........................................f16e1LPLQGjQ.....fyy227353531QH.."
    ".........................................e32yyVLVPQjZ.....278777755341sZ.."
    ".........................................e16syLQGPLoL....E571yssWWWy33ejH."
    ".........................................Y35ysVLQLVoV....P87y122534553sjQ."
    ".........................................Y12syLPLQGoL....f677767231115ejQ."
    ".........................................P4211VLVPQoQ....q72sccZsjss35sje."
    "............wwowwwwwowowjojw.............J32qVLQGPLwE....1772777653535sjV."
    ".......1zwzz327552523131311ywjojs........H42yQVLQLVoJ....287723yyc3553yjlC"
    "....50n057551311oy1113uj131311yyjccy.....J1jVVLPLQLoH...E76yass1133535yjeE"
    "...3rz76511y111caV31313scW13553ussoRy....H3yyssfseljP...Y7778777853hr31jsH"
    "..6it761szyzy1zyZu1zWzz3soSuo3puSQscKy....17252211yjE.E.Y777677767zhh31jZJ"
    "..7ix68yzy1z1z111kj1use33ascUcjWcUycRs....157251111jEE.Ey78777877743333jsJ"
    ".Es3i0661zyzy1y11upjW1133333UfessWWRjZBEE.f11211yyeZEEEE176777672232yyfVZQ"
    "..Js5zvz753111113saNWc135ooyjy1ywajjZE.E.E.JVPQLQJPE.EEEqqfYYPHE.EEE.EEE.."
    "...ELs11www01323131sVUs31jKscocjclQJAEEEEEEEE.EEEEEEEEEEEEEEEEEEEEEEEEE.E."
    ".....CPVss1yzwwwzwzwwozowjojsjeQPEHEEE.EEE.E.E...E.E.E.E.E................"
    "........BEEPQeZlesejejZeVZLPFHBEEEEEEEEEu0E..............................."
    "...z..........HCHEHCHEHCHE.E.E.E.E.E0E...................................."
    "....................E.E.E.E.E.E.E........................................."
    "..........................................................................";
static const char ck_front[4][CKF_W * CKF_H + 1] = {
    "......BLGE......."
    "...Lfu0zzuujV...."
    "..a0zuMouuuuuoF.."
    ".e0uuzouoGouuuo.."
    ".uzjMuuuTjujaukL."
    ".j0zzuojacuWakuF."
    ".auzuzTauukukoWH."
    ".MgouuzuuuuooWW.."
    "..IgagdoacSaSUD.."
    "...FQSjdcSWLL...."
    ".......EC........",
    "......BLGE......."
    "...Lfu0zzuzo....."
    "..a0zuMouuzj....."
    ".e0uuzouoGuu....."
    ".uzjMuuuTjuzcN..."
    ".j0zzuojacuWuuuo."
    ".auzuzTauukukoaQ."
    ".MgouuzuuuuooWW.."
    "..IgagdoacSaSUD.."
    "...FQSjdcSWLL...."
    ".......EC........",
    "......BLGE......."
    "...Lfu0zzuzo....."
    "..a0zuMouuzj....."
    ".e0uuzouoGzz....."
    ".uzjMuuuTzjU....."
    ".j0zzuojou......."
    ".auzuzTazj......."
    ".Mgouuzu0o......."
    "..IgagdoazW......"
    "...FQSjdcWzuc...."
    ".......EC........",
    "......u.........."
    "...Lfu0N........."
    "..a0zuuW........."
    ".e0uuzuzj........"
    ".uzjMuuzozuu....."
    ".j0zzuojou......."
    ".auzuzTazj......."
    ".Mgouuzu0o......."
    "..IgagdoazW......"
    "...FQSjdcWzuc...."
    ".......EC........"};
/* end of art */
static unsigned char ck_pix[2][CK_W * CK_H], ck_fpix[4][CKF_W * CKF_H];
static Asset ck_art[2], ck_fart[4];
static int ck_bites = 0, ck_eaten_up = -1, ck_read = 0, ck_again = 0;
static double ck_next = 0;

static void ck_unpack(Asset *a, unsigned char *p, const char *s, int w, int h, const unsigned char *map)
{
    int i;
    memset(a, 0, sizeof *a); strcpy(a->name, "cookies"); a->w = w; a->h = h; a->pix = p;
    for (i = 0; i < w * h; i++) {
        int c = s[i];
        p[i] = c == '.' ? 0 : map[c <= '9' ? c - '0' + 52 : c <= 'Z' ? c - 'A' : c - 'a' + 26];
    }
}
static Rect cookies_rect(void) { Rect r; r.x = CK_X; r.y = CK_Y; r.w = CK_W; r.h = CK_H; return r; }
static void cookies_init(void)
{
    unsigned char map[62];
    int i;
    for (i = 0; i < (int)sizeof ck_rgb / 3; i++) map[i] = (unsigned char)pal_nearest(ck_rgb[i][0], ck_rgb[i][1], ck_rgb[i][2]);
    ck_unpack(&ck_art[0], ck_pix[0], ck_full, CK_W, CK_H, map);
    ck_unpack(&ck_art[1], ck_pix[1], ck_eaten, CK_W, CK_H, map);
    for (i = 0; i < 4; i++) ck_unpack(&ck_fart[i], ck_fpix[i], ck_front[i], CKF_W, CKF_H, map);
}
static void cookies_update(double t)
{
    int d, e;
    if (t < ck_next) return;
    ck_next = t + 5;
    d = today_mmdd(); e = d >= 1225 || d == 101;
    if (e == ck_eaten_up) return;
    if (ck_eaten_up == 0 && e) {                        /* midnight, and somebody was watching */
        ck_again = ck_read = 0;
        audio_sfx(SFX_JINGLE); room_sparkle(cookies_rect()); room_toast(cookies_rect(), "Ho ho ho! Who ate the cookies?");
    }
    ck_eaten_up = e;
    { Rect r = cookies_rect(); dirty_addr(&r); }
}
static int cookies_gone(void) { return ck_eaten_up == 1 && !ck_again; }
static void cookies_draw(const Rect *clip)
{
    Rect r = cookies_rect();
    if (!rect_overlap(clip, &r)) return;
    gfx_blit(&ck_art[cookies_gone()], CK_X, CK_Y);
    if (!cookies_gone()) gfx_blit(&ck_fart[ck_bites], CK_X + CKF_X, CK_Y + CKF_Y);
}
static int cookies_click(int x, int y)
{
    static const char *const say[4] = {"A fresh one, still warm.", "Crunch. Just a little bite.", "Mmm. Chocolate chip.", "Save some for Santa!"};
    Rect r = cookies_rect();
    if (!rect_hit(&r, x, y)) return 0;
    dirty_addr(&r);
    if (cookies_gone()) {
        if (!ck_read) { ck_read = 1; audio_sfx(SFX_JINGLE); room_toast(r, "\"Thank you for the cookies! Love, Santa\""); }
        else { ck_again = 1; ck_bites = 0; audio_sfx(SFX_CHIME); room_sparkle(r); room_toast(r, "More cookies! It is Christmas."); }
        return 1;
    }
    ck_bites = (ck_bites + 1) & 3;
    audio_sfx(ck_bites ? SFX_CHOMP : SFX_CHIME);
    room_toast(r, say[ck_bites]);
    return 1;
}
