from dress import *
from PIL import ImageFont
N=32;Z=4;f=ImageFont.truetype('arial.ttf',20);sv=215
def panel(g,t,dist,sp):
    c,a=frame(pose(g,t%1));im=Image.new('RGB',(sv,CH+3),(120,66,42));gy=OY+int(G)-1;d=ImageDraw.Draw(im);d.rectangle((0,gy,im.width,im.height),fill=(96,40,28))
    x=-(dist%sp)
    while x<im.width: d.rectangle((x,gy+2,x+5,gy+4),fill=(214,150,70));x+=sp
    im.paste(Image.fromarray(c),(5,0),Image.fromarray((a*255).astype('uint8')));return im
sw=(WALK['hf']+WALK['hb'])/WALK['duty'];sr=(RUN['hf']+RUN['hb'])/RUN['duty'];out=[]
for i in range(N):
    q=Image.new('RGB',(sv*Z,2*((CH+3)*Z+30)),(20,16,16));d=ImageDraw.Draw(q)
    for j,(t,p) in enumerate((('Walk',panel(WALK,i/N,sw*i/N,sw/4)),('Run',panel(RUN,2*i/N,2*sr*i/N,2*sr/14)))):
        y=j*((CH+3)*Z+30);d.text((8,y+4),t,fill='white',font=f);q.paste(p.resize((sv*Z,(CH+3)*Z),0),(0,y+30))
    out.append(q)
pal=out[3].quantize(128);out=[o.quantize(palette=pal,dither=0) for o in out]
out[0].save('gaits.gif',save_all=True,append_images=out[1:],duration=30,loop=0)
