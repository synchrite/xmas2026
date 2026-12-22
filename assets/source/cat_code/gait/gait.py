"""A jointed tabby: walk and gallop worked out from cat anatomy.  x forward (right), y down, ground at G."""
import numpy as np, pickle, sys, math
from PIL import Image, ImageDraw
D=pickle.load(open('cats.pkl','rb')); P=np.frombuffer(D['pal'],'uint8').reshape(256,3)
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
WALK=dict(name='walk',n=16,duty=.64,dutyf=.64,ph=dict(nh=0,nf=.25,fh=.5,ff=.75),hf=26,hb=20,ff=22,fb=24,hl=6.5,fl=9.5,
 mh=[(0,-42),(.3,-34),(.5,-18),(.64,10),(.73,26),(.85,-10),(.95,-40)], mf=[(0,-12),(.3,3),(.5,17),(.64,42),(.74,80),(.85,50),(.94,-2)],
 th=[(0,8),(.06,0),(.5,0),(.6,-16),(.66,-42),(.75,-58),(.9,4)], tf=[(0,8),(.06,0),(.5,0),(.6,-18),(.66,-55),(.75,-92),(.87,-40),(.95,8)])
RUN=dict(name='run',n=12,duty=.27,dutyf=.27*70/74,ph=dict(nh=0,fh=.91,nf=.43,ff=.53),hf=34.5,hb=39.5,ff=39,fb=31,hl=19,fl=19,
 mh=[(0,-48),(.13,-26),(.27,34),(.38,74),(.58,66),(.8,-18),(.93,-52)], mf=[(0,-20),(.12,6),(.226,46),(.38,108),(.6,95),(.8,30),(.93,-24)],
 th=[(0,10),(.05,0),(.17,0),(.24,-22),(.3,-58),(.42,-95),(.7,-40),(.9,8)], tf=[(0,10),(.05,0),(.15,0),(.2,-22),(.26,-62),(.4,-125),(.65,-95),(.88,2)])
def pose(g,t):
    run=g['name']=='run'; c=lambda f,p:math.cos(2*math.pi*(f*t-p))
    if not run:
        bob=.8*c(2,.12); hip=np.array([47,22.6+bob]); sh=np.array([112,33.8-bob*.6]); arch=0.; pel=.035*c(2,.62)
        head=.4*c(2,.3)
    else:
        e=c(1,.35)          # +1 stretched out, -1 gathered
        rise=1.8*c(2,.35)-1.2
        hip=np.array([47-4.5*e,24.5-rise-3.2*c(1,.55)]); sh=np.array([112+5*e,36.-rise+3.0*c(1,.55)]); arch=4.6*e-2.6; pel=.15*e-.03; head=-2.6*c(1,.55)
    J={}
    for leg in ('nh','nf','fh','ff'):
        p=(t-g['ph'][leg])%1
        if leg[1]=='h':
            x,l=ball(p,g['duty'],g['hf'],g['hb'],g['hl'],.42); a=hip+[0 if leg[0]=='n' else 1,0]; L1,L2,L3=20.5,22,18
            foot=np.array([49.+x,G-3-l]); m=key(p,g['mh']); toe=key(p,g['th']); foot[1]=min(foot[1],G-2.2-6.5*max(0,math.sin(math.radians(-toe)))); hock=foot+L3*dirv(m)
            k,hk=ik(a,hock,L1,L2,-1); J[leg]=[a,k,hk,foot,foot+7.5*np.array([math.cos(math.radians(toe)),-math.sin(math.radians(toe))]),p]
        else:
            x,l=ball(p,g['dutyf'],g['ff'],g['fb'],g['fl'],.45); a=sh+[x*(.2 if not run else .23)+(0 if leg[0]=='n' else 1),0]
            foot=np.array([110.+x,G-2.6-l]); m=key(p,g['mf']); toe=key(p,g['tf']); foot[1]=min(foot[1],G-2.2-6*max(0,math.sin(math.radians(-toe)))); wr=foot+8.5*dirv(m)
            k,wk=ik(a,wr,17,20.5,1); J[leg]=[a,k,wk,foot,foot+7*np.array([math.cos(math.radians(toe)),-math.sin(math.radians(toe))]),p]
    return dict(pel=pel,hip=hip,sh=sh,arch=arch,head=head,J=J,t=t,run=run)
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
