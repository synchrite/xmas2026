"""Head-on and tail-on walks: her two paintings, cut into body, legs and tail, each moved by the gait's own timing."""
import pickle,numpy as np,math
from PIL import Image, ImageDraw
D=pickle.load(open('cats.pkl','rb')); P=np.frombuffer(D['pal'],'uint8').reshape(256,3)
def src(n):
    w,h,b=D['A'][n]; return np.frombuffer(b,'uint8').reshape(h,w)
def poly(w,h,pts):
    m=Image.new('L',(w,h),0); ImageDraw.Draw(m).polygon(pts,fill=1); return np.array(m,bool)
F=src('cf_0'); B=src('cb_0')
fh,fw=F.shape; bh,bw=B.shape
# regions (painting coordinates): 1 = her right foreleg (left on screen), 2 = left foreleg, 3 = tail
RF=np.zeros(F.shape,int)
RF[poly(fw,fh,[(17,49),(35,49),(35,71),(43,73),(43,81),(17,81)])&(F>0)]=1
RF[(RF==0)&poly(fw,fh,[(35,47),(55,47),(55,81),(35,81)])&(F>0)]=2
RF[poly(fw,fh,[(0,50),(17,50),(19,62),(17,75),(0,75)])&(F>0)]=3
RB=np.zeros(B.shape,int)
RB[poly(bw,bh,[(39,49),(61,49),(61,81),(39,81)])&(B>0)]=1
RB[poly(bw,bh,[(61,47),(81,47),(81,81),(61,81)])&(B>0)]=2
RB[poly(bw,bh,[(0,52),(30,52),(48,54),(50,62),(30,70),(0,70)])&(B>0)]=3
DUTY=.62
def stepq(p):
    """fore-aft position -1..1 (1 = forward) and lift in px of one paw at phase p"""
    p%=1
    if p<DUTY: return 1-2*p/DUTY,0.
    t=(p-DUTY)/(1-DUTY); return -1+2*(3*t*t-2*t**3), math.sin(math.pi*t)**1.2
def render(S,R,t,back):
    h,w=S.shape; H,W=h+4,w+8; ox,oy=4,3
    out=np.zeros((H,W),np.uint8); z=np.full((H,W),-1)
    legs=[stepq(t),stepq(t+.5)]
    sway=math.sin(2*math.pi*(t-.1))           # toward the planted foreleg
    bob=math.cos(4*math.pi*(t-.05))
    for y in range(h):
        for x in range(w):
            c=S[y,x]
            if not c: continue
            r=R[y,x]; X=x+.5; Y=y+.5; pr=1
            top=49 if not back else 49
            if r in (1,2):
                q,l=legs[r-1]; k=np.clip((Y-top)/(h-top),0,1)**1.3
                per=(2.2 if not back else -2.2)*q             # nearer the viewer is lower on the screen
                dy=(per-(7 if not back else 6)*l)*k
                Y=Y+dy; X=X+.6*sway*(1-k); pr=2 if not back else 1
            elif r==3:
                if not back:
                    an=math.radians(10*math.sin(2*math.pi*t)); cx,cy=17,58; pr=0
                else:
                    d=max(0,48-X)/48; an=math.radians((9*math.sin(2*math.pi*(t-.15)))*d**.7); cx,cy=48,58; pr=3
                dx,dy=X-cx,Y-cy; X=cx+dx*math.cos(an)-dy*math.sin(an); Y=cy+dx*math.sin(an)+dy*math.cos(an)
            else:
                Y=Y+.7*bob; X=X+.6*sway
                if not back and y<36: Y=Y-.6*bob; X=X+.3*sway      # the head is steadier than the shoulders
                if back and y>14 and y<50: Y=Y+.8*(legs[0][1]-legs[1][1])*(1 if x<61 else -1)*.6
            for sx in (-.25,.25):
                for sy in (-.25,.25):
                    px=int(math.floor(X+sx+ox)); py=int(math.floor(Y+sy+oy))
                    if 0<=px<W and 0<=py<H and pr>=z[py,px]: out[py,px]=c; z[py,px]=pr
    if back:                                  # a hind paw lifting away from us shows its pads
        pk=np.argmin(((P.astype(int)-(222,140,132))**2).sum(1)); dk=np.argmin(((P.astype(int)-(120,62,58))**2).sum(1))
        for i,(q,l) in enumerate(legs):
            if l<.3: continue
            cx=(50 if i==0 else 70)+ox; by=h+oy-2+(-2.2*q-6*l)
            for yy in range(-3,1):
                for xx in range(-3,4):
                    if (xx/3.4)**2+((yy+1.5)/2.2)**2<=1: out[int(by+yy),cx+xx]=dk if (xx/3.4)**2+((yy+1.5)/2.2)**2>.55 else pk
            for xx in (-3,0,3): out[int(by-5),cx+xx]=pk; out[int(by-4),cx+xx]=dk
    return out
def show(fr,sc=3):
    W=sum(f.shape[1]+4 for f in fr); H=max(f.shape[0] for f in fr); s=np.zeros((H,W,3),np.uint8); s[:]=(120,66,42); x=0
    for f in fr:
        c=P[f]; m=f>0; s[:f.shape[0],x:x+f.shape[1]][m]=c[m]; x+=f.shape[1]+4
    return Image.fromarray(s).resize((W*sc,H*sc),0)
if __name__=='__main__':
    show([render(F,RF,i/8,0) for i in range(8)]).save('front.png')
    show([render(B,RB,i/8,1) for i in range(8)]).save('back.png')
