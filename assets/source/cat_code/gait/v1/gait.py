"""A jointed tabby: walk and gallop worked out from cat anatomy.  x forward (right), y down, ground at G."""
import numpy as np, pickle, sys, math
from PIL import Image, ImageDraw
D=pickle.load(open('../strokes/cats.pkl','rb')); P=np.frombuffer(D['pal'],'uint8').reshape(256,3)
w,h,b=D['A']['cw_0']; SRC=np.frombuffer(b,'uint8').reshape(h,w); RGB=P[SRC].astype(float); AL=(SRC!=0)
G=73.0
def key(ph,ks):
    """periodic smooth keyframes [(phase,value)...]"""
    ks=sorted(ks); n=len(ks); ph%=1
    p=[k[0] for k in ks]; v=[k[1] for k in ks]
    i=max([j for j in range(n) if p[j]<=ph],default=n-1)
    def at(j): return p[j%n]+(j//n), v[j%n]
    j=i if p[i]<=ph else i-n
    (p0,v0),(p1,v1),(p2,v2),(p3,v3)=[at(j+q) for q in(-1,0,1,2)]
    t=(ph-p1)/(p2-p1); m1=(v2-v0)/(p2-p0)*(p2-p1); m2=(v3-v1)/(p3-p1)*(p2-p1)
    if (v2-v1)*(v1-v0)<=0: m1=0
    if (v3-v2)*(v2-v1)<=0: m2=0
    return (2*t**3-3*t*t+1)*v1+(t**3-2*t*t+t)*m1+(-2*t**3+3*t*t)*v2+(t**3-t*t)*m2
def ball(ph,duty,fwd,back,lift,peak):
    """the ball of the foot relative to the joint above it: still on the ground, then swung forward"""
    ph%=1; A=fwd+back
    if ph<duty: return fwd-A*ph/duty, 0.
    t=(ph-duty)/(1-duty); m=-A/duty*(1-duty)
    x=(2*t**3-3*t*t+1)*-back+(t**3-2*t*t+t)*m+(-2*t**3+3*t*t)*fwd+(t**3-t*t)*m
    u=t**(math.log(.5)/math.log(peak)); return x, lift*math.sin(math.pi*u)**1.3
def ik(a,c,l1,l2,side):
    d=c-a; r=np.hypot(*d); r2=min(r,(l1+l2)*.995)
    k=math.acos(np.clip((l1*l1+r2*r2-l2*l2)/(2*l1*r2),-1,1)); th=math.atan2(d[1],d[0])+side*k
    e=a+l1*np.array([math.cos(th),math.sin(th)]); f=c-e; return e, e+f/np.hypot(*f)*l2
dirv=lambda deg:np.array([math.sin(math.radians(deg)),-math.cos(math.radians(deg))])   # 0 = up, + = forward
WALK=dict(name='walk',n=12,duty=.64,dutyf=.64,ph=dict(nh=0,nf=.25,fh=.5,ff=.75),hf=26,hb=20,ff=22,fb=24,hl=6,fl=9,
 mh=[(0,-40),(.3,-33),(.5,-16),(.64,14),(.74,34),(.86,-4),(.95,-38)], mf=[(0,-10),(.3,4),(.5,20),(.64,44),(.74,82),(.85,52),(.94,0)],
 th=[(0,4),(.1,0),(.45,0),(.64,-52),(.75,-78),(.9,0)], tf=[(0,4),(.1,0),(.45,0),(.64,-58),(.75,-105),(.87,-50),(.95,6)])
RUN=dict(name='run',n=10,duty=.28,dutyf=.28*62/69,ph=dict(nh=0,fh=.9,nf=.42,ff=.52),hf=35,hb=34,ff=31,fb=31,hl=17,fl=17,
 mh=[(0,-46),(.14,-24),(.28,30),(.43,72),(.6,50),(.82,-30),(.93,-50)], mf=[(0,-16),(.13,8),(.25,48),(.41,105),(.62,88),(.82,20),(.93,-22)],
 th=[(0,8),(.08,0),(.17,-8),(.28,-60),(.44,-90),(.7,-35),(.9,8)], tf=[(0,8),(.08,0),(.16,-8),(.25,-62),(.42,-120),(.65,-90),(.88,4)])
def pose(g,t):
    run=g['name']=='run'; c=lambda f,p:math.cos(2*math.pi*(f*t-p))
    if not run:
        bob=.7*c(2,.12); hip=np.array([47,24.+bob]); sh=np.array([112,35.-bob*.6]); arch=0.; pitch=0
        head=.4*c(2,.3)
    else:
        e=c(1,.37)          # +1 stretched out, -1 gathered
        rise=2.2*c(2,.42)
        hip=np.array([47-3.5*e,24.5-rise-1.8*c(1,.55)]); sh=np.array([112+3.5*e,36.-rise+2.0*c(1,.55)]); arch=4.2*e-2.6; head=-1.5*c(1,.55)
    J={}
    for leg in ('nh','nf','fh','ff'):
        p=(t-g['ph'][leg])%1
        if leg[1]=='h':
            x,l=ball(p,g['duty'],g['hf'],g['hb'],g['hl'],.42); a=hip+[0 if leg[0]=='n' else 1,0]; L1,L2,L3=22,22.5,17.5
            foot=np.array([49.+x,G-3-l]); m=key(p,g['mh']); toe=key(p,g['th']); foot[1]=min(foot[1],G-2.2-6.5*max(0,math.sin(math.radians(-toe)))); hock=foot+L3*dirv(m)
            k,hk=ik(a,hock,L1,L2,-1); J[leg]=[a,k,hk,foot,foot+6.5*np.array([math.cos(math.radians(toe)),-math.sin(math.radians(toe))]),p]
        else:
            x,l=ball(p,g['dutyf'],g['ff'],g['fb'],g['fl'],.45); a=sh+[x*(.16 if not run else .2)+(0 if leg[0]=='n' else 1),0]
            foot=np.array([110.+x,G-2.6-l]); m=key(p,g['mf']); toe=key(p,g['tf']); foot[1]=min(foot[1],G-2.2-6*max(0,math.sin(math.radians(-toe)))); wr=foot+8.5*dirv(m)
            k,wk=ik(a,wr,17,20.5,1); J[leg]=[a,k,wk,foot,foot+6*np.array([math.cos(math.radians(toe)),-math.sin(math.radians(toe))]),p]
    return dict(hip=hip,sh=sh,arch=arch,head=head,J=J,t=t,run=run)
def stick(ps,s=3):
    im=Image.new('RGB',(200*s,90*s),(60,50,60)); d=ImageDraw.Draw(im); o=np.array([22,10])
    d.line((0,(G+10)*s,200*s,(G+10)*s),fill=(130,110,90))
    for leg,c in (('fh',(110,110,190)),('ff',(110,110,190)),('nh',(255,200,120)),('nf',(255,200,120))):
        q=[tuple((np.array(v)+o)*s) for v in ps['J'][leg][:5]]; d.line(q,fill=c,width=s+1)
        for z in q: d.ellipse((z[0]-3,z[1]-3,z[0]+3,z[1]+3),fill=c)
    a=ps['hip']+o; b=ps['sh']+o; m=(a+b)/2+[0,-14+ps['arch']]; d.line([tuple(a*s),tuple(m*s),tuple(b*s)],fill=(255,255,255),width=2)
    return im
if __name__=='__main__':
    for g in (WALK,RUN):
        n=g['n']; s=Image.new('RGB',(400*4,180*((n+3)//4)))
        for i in range(n): s.paste(stick(pose(g,i/n),2),(400*(i%4),180*(i//4)))
        s.save(f"stick_{g['name']}.png")
