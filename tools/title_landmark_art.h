/* Offline authored landmark geometry; exported to indexed title sprites. */
static const unsigned char needle_prof[51] = {
      5,  5,  5,  5,  5,  6,  44, 57, 48, 99,      /*  0-18%  spire, dome, saucer rising */
    157,153,139,130,130, 82,  79, 76, 72, 68,      /* 20-38%  the brim, then the legs begin */
     64, 59, 56, 52, 48,  46, 42, 40, 39, 37,      /* 40-58%  narrowing to the waist */
     38, 38, 40, 41, 43,  45, 47, 48, 51, 52,      /* 60-78%  and splaying out again */
     55, 57, 59, 62, 64,  67, 70, 73, 77, 82, 82   /* 80-100% to the feet */
};
static int needle_half(int h, float u)          /* u: 0 at the tip, 1 at the ground */
{
    float f = u * 50.0f;
    int i = (int)f;
    if (i < 0) i = 0;
    if (i > 49) i = 49;
    return (int)((needle_prof[i] + (needle_prof[i + 1] - needle_prof[i]) * (f - i)) * h / 1000.0f + 0.5f);
}
static void draw_needle(int x, int base, int c, int lit)
{
    /* Same dark wall palette and three-pixel window rhythm as the office towers.
       The saucer, narrow waist and splayed legs carry the silhouette, not white ink. */
    int h=88, top=base-h, k, hw;
    int body=c-2, edge=c-1, shade=c-3, dark=P_CITY;
    if(body<P_CITY)body=P_CITY;
    if(edge<P_CITY)edge=P_CITY;
    if(shade<P_CITY)shade=P_CITY;
    (void)lit;
    vfill(x,x+1,top+2,top+12,edge);
    vfill(x,x+1,top,top+1,P_BAUBLE+1);  /* one subdued obstruction lamp */
    for(k=0;k<5;k++) {                 /* faceted roof, not a glowing white disc */
        hw=3+k*2;
        vfill(x-hw,x+hw+1,top+10+k,top+11+k,k<2?edge:body);
        vfill(x+hw-2,x+hw+1,top+10+k,top+11+k,shade);
    }
    vfill(x-13,x+14,top+15,top+22,body);
    vfill(x+10,x+14,top+15,top+22,shade);
    for(k=-11;k<10;k+=3) {
        vfill(x+k,x+k+1,top+17,top+18,P_WIN+(k%2==0));
        vfill(x+k,x+k+1,top+20,top+21,dark);
    }
    vfill(x-16,x+17,top+22,top+23,edge);
    vfill(x-14,x+15,top+23,top+25,shade);
    vfill(x-8,x+9,top+25,top+27,dark);
    for(k=27;k<h;k++) {
        int y=top+k, pc=k*100/(h-1);
        hw=needle_half(h,k/(float)(h-1));
        vfill(x-hw,x-hw+1,y,y+1,edge);
        vfill(x-hw+1,x-hw+2,y,y+1,shade);
        vfill(x+hw-1,x+hw+1,y,y+1,body);
        if(pc<80) {
            vfill(x-1,x+1,y,y+1,dark);
            if(k%9==0)vfill(x,x+1,y,y+1,body);
        } else if((pc-80)%7<2) vfill(x-hw,x+hw+1,y,y+1,shade);
    }
    {
        int py=top+h*80/100, w=needle_half(h,.80f)+7;
        vfill(x-w,x+w+1,py,py+1,body);
        vfill(x-w+1,x+w,py+1,py+3,shade);
        for(k=-w+3;k<w-2;k+=4)vfill(x+k,x+k+1,py+1,py+2,dark);
    }
}

/* The Kingdome: a wide shallow concrete dome on a ring wall, ribbed. */
static void draw_dome(int x, int base, int c, int lit)
{
    /* The Kingdome, from the photograph.  Three things make it itself: the shell is broad
       wedge panels divided by ribs, not a smooth cap; the rim scallops, because each panel
       hangs lower in its middle than at the ribs either side; and the sides are open
       concourse decks on columns, with the ramps giving the deck lines a gentle undulation,
       rather than a solid wall. */
    const int r = 48, rise = 17, deck = 15, NP = 20;
    int px, k;
    int panel=c-3, ribcol=c-1, wall=c-2, shadow=P_CITY;
    if(panel<P_CITY)panel=P_CITY;
    if(ribcol<P_CITY)ribcol=P_CITY;
    if(wall<P_CITY)wall=P_CITY;
    (void)lit;
    int rim = base - deck;
    /* The shell is a shallow cap cut from a big sphere, not a half-ellipse.  An ellipse holds
       its height almost to the edge and then falls away vertically, which gave a bulging roof
       that dropped off a cliff at the sides; the real shell comes down steadily and meets the
       rim at about 37 degrees.  R is the radius of the sphere this cap comes off. */
    float R = (r * (float)r + rise * (float)rise) / (2.0f * rise);
    for (px = -r; px <= r; px++) {
        float u = px / (float)r, th, fp, f, top, dip, sq;
        int y0, y1, rib, yy;
        if (u > 0.999f || u < -0.999f) continue;
        sq = sqrtf(1.0f - u * u);
        th = asinf(u);
        fp = (th / 3.14159f + 0.5f) * NP;
        f = fp - (int)fp;
        top = sqrtf(R * R - (float)px * px) - (R - rise);
        dip = sinf(f * 3.14159f) * 3.0f * sqrtf(1.0f - u * u * 0.55f) * (sq > 0 ? 1.0f : 1.0f);
        y0 = (int)(rim - top); y1 = (int)(rim + dip);
        rib = f < 0.14f || f > 0.86f;
        for(yy=y0;yy<y1;yy++) {
            int material=rib?ribcol:panel;
            if(!rib && (yy-y0)%4==3) material=shadow;
            vfill(x+px,x+px+1,yy,yy+1,material);
        }
        if(!rib)vfill(x+px,x+px+1,y0,y0+1,wall);
    }
    for (k = 0; k < 3; k++) {
        /* The ramps spiral round the outside, so the deck lines swoop up and down rather than
           running level.  The phase goes by azimuth, not by screen x, so the waves crowd
           together towards the edges the way they really do on a round building. */
        int dy = rim + 2 + k * 5;
        for (px = -r + 2; px <= r - 2; px++) {
            float u = px / (float)r;
            int wob = (int)(sinf(asinf(u) * 6.0f + k * 0.5f) * 3.2f);
            vfill(x + px, x + px + 1, dy + wob, dy + wob + 2, wall);
            if (k < 2 && (px + r) % 9 < 2)
                vfill(x + px, x + px + 1, dy + wob + 2, dy + wob + 6, shadow);
        }
    }
    for (k = -4; k <= 4; k++)               /* lit inside, between the columns */
        if(k & 1) vfill(x + k * 10, x + k * 10 + 1, rim + 3, rim + 4, P_WIN);
    vfill(x - r - 4, x + r + 5, base - 2, base, shadow);          /* the apron it stands on */
}
