"""A hand-built painted tabby. No image inputs; numpy and Pillow only.
Run: python draw_cat.py  (writes codex_cat.png).
All coordinates describe anatomy, never sampled reference pixels.
"""
import math
import numpy as np
from PIL import Image, ImageDraw

S=4
W,H=137,72
rng=np.random.default_rng(731)
y,x=np.mgrid[:H*S,:W*S].astype(float)/S
canvas=Image.new('RGBA',(W*S,H*S))

def path(points):
    """Smooth Catmull-Rom outline through a short list of landmarks."""
    p=np.array(points,float); out=[]
    for i in range(len(p)-1):
        a=p[max(0,i-1)]; b=p[i]; c=p[i+1]; d=p[min(len(p)-1,i+2)]
        for t in np.linspace(0,1,16,endpoint=False):
            out.append(tuple(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t)))
    return out+[tuple(p[-1])]

def mask(points):
    im=Image.new('L',canvas.size); ImageDraw.Draw(im).polygon([(int(a*S),int(b*S)) for a,b in path(points)],fill=255)
    return np.asarray(im)/255.

def ellipse(cx,cy,rx,ry,angle=0):
    a=math.radians(angle); u=(x-cx)*math.cos(a)+(y-cy)*math.sin(a); v=-(x-cx)*math.sin(a)+(y-cy)*math.cos(a)
    return np.clip((1-(u/rx)**2-(v/ry)**2)*S*min(rx,ry)/2,0,1),u,v

# Continuous multiscale pigment grain; the fine grain is brushed along the fur.
fine=rng.normal(0,1,x.shape)
coarse=np.asarray(Image.fromarray(np.uint8(rng.random((H,W))*255)).resize(canvas.size,Image.Resampling.BICUBIC))/255-.5

def paint(m,base,shade,stripes=None,flow=None,hairs=0,heat=0):
    global canvas
    light=np.clip(shade,0,1)
    c=np.array(base)[None,None,:]*(.22+1.23*light[:,:,None])
    c+=np.stack((13*light,3*light,-7*light),-1)
    c+=np.asarray(heat)[...,None]*np.array([26,-2,-13])
    if stripes is not None:
        q=np.clip(stripes,0,1)[:,:,None]
        dark=np.stack((12+16*light,4+8*light,6+7*light),-1)
        c=c*(1-q)+dark*q
    c+=(fine*3.0+coarse*23)[:,:,None]*np.array([1,.78,.55])
    rgba=np.dstack((np.clip(c,0,255),m*255)).astype('uint8')
    layer=Image.fromarray(rgba,'RGBA')
    if hairs and flow is not None:
        dr=ImageDraw.Draw(layer)
        for k in range(hairs):
            px=rng.uniform(3,132); py=rng.uniform(9,66); ix=int(px*S); iy=int(py*S)
            if m[iy,ix]<.8: continue
            angle=flow(px,py)+rng.normal(0,.24)
            length=rng.uniform(.35,1.75)
            dx=math.cos(angle)*length; dy=math.sin(angle)*length
            # Thin pigment strokes take their local colour from the procedural coat.
            col=c[iy,ix]+rng.uniform(-22,40)*np.array([1,.76,.54])
            dr.line([(px*S,py*S),((px+dx)*S,(py+dy)*S)],fill=tuple(np.clip(col,0,255).astype(int))+(int(rng.uniform(80,190)),),width=1)
        # Strokes are clipped to the anatomical silhouette.
        layer.putalpha(Image.fromarray(np.uint8(m*255)))
    canvas=Image.alpha_composite(canvas,layer)

def line(points,colour,width):
    global canvas
    # Blend pigment over existing fur; never punch transparent holes in it.
    layer=Image.new('RGBA',canvas.size)
    ImageDraw.Draw(layer).line([(a*S,b*S) for a,b in path(points)],fill=colour,width=max(1,int(width*S)),joint='curve')
    canvas=Image.alpha_composite(canvas,layer)

def band(phase,thickness=.4):
    return np.clip((np.cos(phase)-thickness)*5+.5,0,1)

# A soft contact shadow is built from concentric translucent ellipses.
for rx,ry,alpha in [(58,8,16),(55,6,24),(51,4,42)]:
    m,_,_=ellipse(58,62,rx,ry)
    layer=Image.fromarray(np.dstack((x*0+25,x*0+17,x*0+12,m*alpha)).astype('uint8'),'RGBA')
    canvas=Image.alpha_composite(canvas,layer)

# The back slopes into a shadowed shoulder behind the tucked face.
body=mask([(3,48),(5,40),(15,30),(28,21),(43,13),(55,9),(62,10),(71,14),(77,22),(80,32),(81,44),(78,55),(61,60),(34,60),(14,56),(3,48)])
r=np.sqrt((x-43)**2+((y-51)*1.22)**2)
a=np.arctan2((y-51)*1.22,x-43)
phase=r*.98+1.2*np.sin(a*4+r*.038)+.52*np.sin(a*19+r*.17)+.25*np.sin(a*61+r*.51)
flank=band(phase+.23*np.sin(x*2+y*3)+coarse*2.7,.32+.13*np.sin(a*9+r*.25))
flank*=.65+.35*np.clip(np.sin(a*19+r*.61)*3+.8,0,1)
ang=np.arctan2(y-57,x-72)
fan=band(ang*24+.10*r+1.1*np.sin(ang*5)+.4*np.sin(x*2-y*3)+coarse*2,-.10)
blend=np.clip((x-43)/23,0,1)*np.clip((51-y)/22,0,1)
stripes=flank*(1-blend)+fan*blend
light=.35+.18*np.exp(-((x-60)/12)**2-((y-40)/12)**2)+.55*np.exp(-((x-53)/31)**2-((y-19)/19)**2)-.15*np.exp(-((x-29)/24)**2-((y-48)/12)**2)-.18*np.exp(-((x-74)/6)**2-((y-35)/18)**2)
heat=np.exp(-((x-56)/27)**2-((y-18)/17)**2)
paint(body,[172,88,56],light,np.clip(stripes*1.25,0,1),lambda px,py: math.atan2(py-51,(px-43)*.8)+math.pi/2,17000,heat*.55)
# Short agouti locks interrupt the stripes and follow the compressed flank.
for i in range(2400):
    px=rng.uniform(5,79); py=rng.uniform(10,57); ix=int(px*S); iy=int(py*S)
    if body[iy,ix]<.9: continue
    theta=math.atan2((py-51)*1.22,px-43)+math.pi/2
    length=rng.uniform(.4,1.65)
    dx=math.cos(theta)*length; dy=math.sin(theta)*length
    local=.3+.7*math.exp(-((px-53)/30)**2-((py-19)/23)**2)
    c=np.array([99,48,35])+local*np.array([112,57,25])+rng.uniform(-30,25)
    line([(px-dx*.3,py-dy*.3),(px+dx,py+dy)],tuple(np.clip(c,0,255).astype(int))+(int(rng.uniform(35,110)*(1-.7*stripes[iy,ix])),),.18)
# The fold at the shoulder turns toward the tail, with a broken copper rim.
line([(65,26),(68,35),(69,44),(70,51)],(26,10,11,190),1.6)
for i in range(90):
    py=rng.uniform(28,52); spread=.25+.05*(py-28)
    px=65.8+1.3*math.sin((py-30)*.1)+rng.normal(0,spread)
    line([(px-.6,py-.8),(px,py),(px+.35,py+.5)],(236,133,71,145),.22)

# Broken mackerel accents turn tightly around the shadowed haunch.
for p,w in [([(8,43),(14,36),(23,31),(31,29)],1.15), ([(12,46),(18,39),(29,34),(38,33)],1.4), ([(22,49),(28,42),(39,39),(49,40)],1.7), ([(34,50),(39,45),(49,45),(56,48)],1.2)]:
    line(p,(25,10,13,220),w)
# Agouti highlights are short and offset, avoiding continuous drawn contours.
for i in range(160):
    px=rng.uniform(18,62); py=rng.uniform(20,48)
    if body[int(py*S),int(px*S)]<.9: continue
    if stripes[int(py*S),int(px*S)]>.35: continue
    theta=math.atan2((py-51)*1.22,px-43)+math.pi/2
    line([(px,py),(px+math.cos(theta)*.7,py+math.sin(theta)*.7)],(203,137,78,135),.2)

# Sparse guard hairs break the back into a warm, furry silhouette.
for i in range(100):
    px=rng.uniform(9,76); ix=int(px*S)
    iy=int(np.argmax(body[:,ix]>.5)); py=iy/S
    if iy==0: continue
    lit=math.exp(-((px-54)/24)**2)
    col=np.array([109,48,32])+lit*np.array([112,67,34])
    col*=1-.55*stripes[min(iy+3,H*S-1),ix]
    line([(px-.45,py+.9),(px,py),(px+.25,py-rng.uniform(.25,.8))],tuple(col.astype(int))+(150,),.25)
for i in range(130):
    px=rng.uniform(12,74)
    py=10+((px-58)/9.3)**2 if px<58 else 10+((px-58)/6.7)**2
    ix=int(px*S); iy=int(py*S)
    if body[iy,ix]<.5: continue
    col=(210,128,66,int(rng.uniform(85,170)))
    line([(px-.5,py+1),(px,py),(px+.15,py-rng.uniform(.25,.85))],col,.17)
# Firelight grazes the fur where the haunch turns into the tucked shoulder.
for i in range(170):
    py=rng.uniform(27,51); spread=.2+.055*(py-27)
    px=65.7+1.4*math.sin((py-30)*.1)+rng.normal(0,spread)
    line([(px-.9,py-.55),(px,py),(px+.3,py+.7)],(252,int(150+2.0*(py-27)),int(78+2.4*(py-27)),int(rng.uniform(90,210))),.30)
# A few short tapering marks fan from the spine toward the shoulder.
for p,w in [([(57,12),(61,17),(63,22)],1.5), ([(65,15),(68,21),(69,27)],1.6), ([(70,20),(74,27),(74,34)],1.7), ([(75,28),(77,35),(76,41)],1.3)]:
    line(p,(27,10,11,225),w)

# Longer, tapered shoulder marks fan down into the curled flank.
for points,width in [([(48,15),(52,21),(55,29),(55,36)],1.6),
                     ([(54,13),(58,20),(61,28),(62,36)],1.8),
                     ([(62,14),(65,21),(67,29),(68,36)],2.1),
                     ([(71,20),(74,28),(74,37),(72,44)],2.0)]:
    curve=path(points)
    for j in range(len(curve)-1):
        taper=math.sin(math.pi*(j+.5)/len(curve))**.45
        line(curve[j:j+2],(22,7,10,210),max(.22,width*taper))

# Copper guard hairs catch the fire along the curl, longest beside the fold.
for i in range(420):
    px=65-abs(rng.normal(0,13)); py=rng.uniform(22,51); ix=int(px*S); iy=int(py*S)
    if px<8 or body[iy,ix]<.9 or stripes[iy,ix]>.3: continue
    th=math.atan2((py-51)*1.22,px-43)+math.pi/2; d=rng.uniform(.5,1.5); g=math.exp(-((px-65)/12)**2)
    line([(px,py),(px+math.cos(th)*d,py+math.sin(th)*d)],(int(170+75*g),int(88+52*g),int(54+24*g),150),.26)
# Shadowed chest closes the gap between the chin and the wrapped tail.
chest=mask([(74,38),(83,39),(91,44),(100,52),(99,59),(88,60),
            (77,55),(73,47),(74,38)])
paint(chest,[115,57,39],.31+.19*np.exp(-((x-82)/9)**2),
      band((x+y*.35)*.75,.4)*.6,lambda a,b:1.05,2600)

# The far ear folds into the right temple.
m=mask([(107,35),(114,30),(120,29),(118,39),(113,42),(107,35)])
paint(m,[120,58,40],np.full(x.shape,.5))
m=mask([(112,35),(117,31),(117,36),(114,38),(112,35)])
paint(m,[167,105,77],np.full(x.shape,.65))
# A single broad skull overlaps the shoulder; the forehead faces upper-left.
head=mask([(77,34),(80,28),(88,26),(98,27),(109,30),(119,36),
           (124,44),(123,51),(119,57),(113,60),(105,58),(95,53),
           (85,49),(78,42),(77,34)])
_,u,v=ellipse(101,42,24,19,20)
st=band(np.sqrt((u+1)**2+((v-2)*1.15)**2)*.69+.22*np.sin(y*1.8)+coarse*1.5,.72)*.35
light=.34+.49*np.exp(-((u+9)/18)**2-((v+7)/12)**2)-.23*np.clip(u/24,0,1)
light+=.31*np.exp(-((u-12)/10)**2-((v-1)/8)**2)
paint(head,[155,76,42],light,st,lambda px,py:math.atan2(py-43,px-101),8500)
for q in range(9):
    bx=91+q*3.1; by=36.5+q*.85; tx=bx-2.6+q*.75; ty=27.2+max(0,q-4)*1.35
    pts=[(bx,by),((bx+tx)/2-.7,(by+ty)/2),(tx,ty)]
    line(pts[:2] if q%3==1 else pts,(24,8,10,150+30*(q%3)),.7+.3*((q*5)%3)/2)
for i in range(260):
    px=rng.uniform(86,121); py=rng.uniform(41,56)
    if head[int(py*S),int(px*S)]<.9: continue
    th=math.atan2(py-47,px-101)*.8; d=rng.uniform(.6,1.8); g=math.exp(-((px-106)/9)**2-((py-48)/5)**2)
    line([(px,py),(px+math.cos(th)*d,py+math.sin(th)*d)],(int(150+95*g),int(72+66*g),int(38+22*g),int(rng.uniform(70,170))),.3)
# Near ear overlaps both the shoulder and forehead.
m=mask([(78,33),(80,24),(82,18),(85,18),(90,27),(91,35),(84,38),(78,33)])
paint(m,[140,66,42],np.clip((36-y)/20,.3,.9),None,lambda a,b:1.4,600)
m=mask([(82,29),(83,21),(84.5,23),(87,29),(86,31),(82,29)])
paint(m,[246,166,110],np.clip(.42+(31-y)/22,.3,.75))
line([(82,19),(81,25),(81,30)],(240,182,121,240),.65)
line([(87,25),(90,33),(87,36)],(39,28,22,245),1)
# Sparse tapered tabby marks follow the forehead, then the cheek.
for p,w in [([(89,27),(89,32),(92,36)],1), ([(95,27),(93,32),(96,36)],.9), ([(101,29),(97,34),(99,38)],1.1), ([(108,31),(103,36),(102,41)],.85), ([(81,38),(85,39),(89,42)],1.2), ([(80,43),(86,45),(90,45)],1), ([(114,40),(117,43),(122,45)],1.2), ([(112,44),(116,47),(123,49)],1.1), ([(115,50),(119,53),(121,53)],.9)]:
    line(p,(28,10,12,235),w)
# Warm orbital planes ensure the eyelids read against the mottled coat.
for p in [[(88,33),(90,36),(94,38)],[(94,31),(94,35),(97,37)],[(100,32),(98,36),(100,39)],[(106,34),(102,38),(102,42)]]:
    line(p,(29,10,11,245),.9)
# Fine forehead fur streams back between the ears; cheek stripe leaves the eye.
for points in [[(91,28),(94,31),(97,36)],[(96,28),(99,31),(101,36)],
               [(102,29),(105,32),(105,37)],[(108,31),(111,34),(110,39)],
               [(111,45),(116,48),(121,49)]]:
    line(points,(29,9,12,225),.65)
for i in range(110):
    px=rng.uniform(87,121); ix=int(px*S)
    iy=int(np.argmax(head[:,ix]>.5)); py=iy/S
    if iy==0: continue
    line([(px-.4,py+.8),(px+.2,py-rng.uniform(.15,.65))],
         (145,72,42,int(rng.uniform(80,160))),.18)
m,mu,mv=ellipse(100,44,2.4,5.0,28)
paint(m*.9,[232,118,44],np.full(x.shape,.83))
for cx,cy,rx,ry in [(94,39.6,5,2),(107,44,4,2)]:
    m,mu,mv=ellipse(cx,cy,rx,ry,20)
    paint(m*.85,[218,118,52],np.full(x.shape,.74))
# Small cream muzzle pads feather into the warm cheek.
for cx,cy,rx,ry in [(97.6,50.6,4.1,3.0),(103.8,52.0,3.9,2.6)]:
    m,mu,mv=ellipse(cx,cy,rx,ry,20)
    feather=np.clip((1-(mu/rx)**2-(mv/ry)**2)*1.8,0,1)
    paint(m*feather,[240,166,112],.70-.24*mv/ry,None,lambda a,b:.8,400)
line([(101.8,50),(102,51.5),(104,52)],(101,48,30,180),.35)
m=mask([(99.5,47.7),(104,48.8),(102.7,51),(100.6,49.8),(99.5,47.7)])
paint(m,[152,83,64],np.clip((51-y)/4,.2,.9))
line([(100,47.9),(103.3,48.6)],(221,144,108,230),.4)
for p in [[(91.6,39.9),(94,41.3),(96.2,41.8),(98.3,41.3)],[(106,44.5),(108,45.5),(110.7,45.6)]]:
    line([(a,b-1.15) for a,b in p],(250,150,70,255),.9)
    line(p,(20,6,8,255),1.35)
line([(98.2,41.3),(99.2,43.4)],(51,30,18,245),.65)
# A handful of whiskers, softened by partial coverage.
for p in [[(99,50),(91,48),(84,48)],[(99,51),(90,51),(83,53)],[(105,53),(115,54),(123,57)]]:
    line(p,(218,185,142,120),.18)

# Haunch flows down into the tail: a sagging tube rising to a tucked tip.
# Its soft contact shade is inside the tube rather than a drawn outline.
tail=mask([(5,40),(4,46),(10,50),(23,52),(38,53),(56,52),
           (73,51),(86,52),(96,54),(101,56),(99,59),(91,61),
           (75,63),(56,65),(36,66),(21,64),(10,60),(5,55),
           (3,49),(5,40)])
center=57+2*np.exp(-((x-37)/25)**2)-6*np.exp(-((x-4)/10)**2)-.14*np.maximum(x-68,0)
t=(y-center)/6.5
ph=x*.535-.75*t*t+.35*t+.3*np.sin(x*.21)+coarse*2.6+.35*np.sin(y*2.6+x*1.7)
rings=np.clip((np.cos(ph)-.22)*1.5+.5,0,1)*np.clip(1.02-.25*np.exp(-((t+.8)/.3)**2),0,1)
light=.30+.52*np.exp(-((t+.62)/.50)**2)-.30*np.clip(t,0,1)
light*=np.clip((x+3)/19,.35,1)
paint(tail,[172,98,64],light,rings,lambda px,py:1.3+.20*math.sin(px*.13),10000)
for i in range(900):
    px=rng.uniform(5,99); py=rng.uniform(48,64)
    ix=int(px*S); iy=int(py*S)
    if tail[iy,ix]<.9: continue
    bright=1-rings[iy,ix]
    edge=math.exp(-(((py-float(center[iy,ix]))/6.5+.72)/.34)**2)
    col=np.array([29,10,13])+bright*np.array([83,42,25])+edge*bright*np.array([135,92,58])
    col+=rng.uniform(-15,24)
    line([(px,py),(px+.35,py+rng.uniform(.45,1.1))],tuple(np.clip(col,0,255).astype(int))+(110,),.2)

# Tabby foreleg folds in from the right under the chin.
leg=mask([(121,50),(123,54),(119,58),(112,60),(105,60),(104,56),(112,54),(121,50)])
paint(leg,[150,72,42],.62-.4*np.clip((y-53)/8,0,1),band((x-y*.4)*.95,.45)*.8,lambda a,b:2.7,2500)
# Two paws, the nearer in front: round toes at the left, dark creases, soft lower edge.
for cx,cy,rx,ry,w in [(108.5,56.6,5.2,2.1,.86),(100.5,58.9,7.2,2.7,1)]:
    m,pu,pv=ellipse(cx,cy,rx,ry,7)
    m0,_,_=ellipse(cx,cy+.9,rx+.6,ry+.4,7)
    paint(m0*.75,[40,16,14],np.full(x.shape,.4))
    paint(m,[238,166,112],w*(.62-.30*np.clip(pv/ry,-.7,1)-.30*np.clip(pu/rx,-.2,1)),None,lambda a,b:.15,500)
    for d in (-4.3,-2.2,-.2):
        line([(cx+d,cy+.1),(cx+d-.35,cy+1.1),(cx+d+.1,cy+2.1)],(96,40,28,235),.55)

canvas=canvas.resize((W,H),Image.Resampling.LANCZOS)
canvas.save('codex_cat.png')
print('Wrote codex_cat.png (137 x 72 RGBA); no image inputs used.')
