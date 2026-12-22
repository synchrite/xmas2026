from gait import *
OX,OY=30,16; CW,CH=214,96; SS=4
rng=np.random.default_rng(5); NOI=rng.random((64,128))
C31=np.load('walkC.npy')[:31].astype(float)
ip=lambda x,pts:np.interp(x,[p[0] for p in pts],[p[1] for p in pts])
BELLY=[(30,28),(33,38),(36,43),(40,47),(48,50),(55,50.5),(60,48),(64,45),(80,45.5),(90,44.5),(100,44.5),(113,45.5),(119,42),(125,37),(131,33),(140,40)]
yy,xx=np.mgrid[:h,:w]
TR=AL&(yy<ip(xx,BELLY))&(xx>=31)
def curve(pts,rad=5.):
    """polyline with rounded corners -> dense points and their arc length measured along the bones"""
    pts=[np.array(p,float) for p in pts]; out=[];S=[];s=0
    for i in range(len(pts)-1):
        a,b=pts[i],pts[i+1];L=np.hypot(*(b-a));n=max(2,int(L*2))
        for k in range(n): out.append(a+(b-a)*k/n);S.append(s+L*k/n)
        s+=L
    out.append(pts[-1]);S.append(s);q=np.array(out)
    k=int(rad)
    for _ in range(3):
        z=np.pad(q,((k,k),(0,0)),'edge');z=np.stack([np.convolve(z[:,c],np.ones(2*k+1)/(2*k+1),'valid') for c in(0,1)],1);e=np.minimum(np.arange(len(q)),np.arange(len(q))[::-1])[:,None]/k;q=q+(z-q)*np.clip(e,0,1)
    return q,np.array(S)
def project(q,S,X,Y):
    d2=(X[...,None]-q[:,0])**2+(Y[...,None]-q[:,1])**2;i=d2.argmin(-1)
    T=np.gradient(q,axis=0);T/=np.hypot(T[:,0],T[:,1])[:,None]+1e-9
    dx=X-q[i,0];dy=Y-q[i,1];return S[i],dx*T[i,1]-dy*T[i,0],np.sqrt(d2.min(-1))    # d>0 = the front (or upper) side
# Her own leg fur, read from the painting along a rest skeleton: distance down the limb, and -1 (back) to 1 (front).
def smooth(p): return curve(p,3)
R_F=smooth([(108,33),(97.5,47),(93,60),(92.8,68),(100.5,71.3)]);R_H=smooth([(47,24),(58.5,43.5),(43,55),(40,57)])
SF=[0,17,30.5,38.5,46.8];SH=[0,22.6,41.8,45]
NF=[0,17,37.5,46,52];NH=[0,20.5,42.5,60.5,67]          # the same joints on the walking skeleton
WF=[(0,8),(10,8),(16,6),(22,4.6),(30,3.9),(38,3.8),(42,3.4),(47,2.5)];WB=[(0,8),(10,8),(16,6),(22,4.6),(30,3.6),(38,3.8),(42,3.2),(47,2.5)]
def fur(R,s,u,wf,wb):
    q,S=R;T=np.gradient(q,axis=0);T/=np.hypot(T[:,0],T[:,1])[:,None]+1e-9
    i=np.clip(np.searchsorted(S,s),0,len(S)-1);d=np.where(u>0,u*wf,u*wb);out=np.zeros((len(s),3));todo=np.ones(len(s),bool)
    for f in (.92,.8,.65,.5,.35,.2,0):
        x=np.clip(np.floor(q[i,0]+d*f*T[i,1]).astype(int),0,w-1);y=np.clip(np.floor(q[i,1]-d*f*T[i,0]).astype(int),0,h-1)
        k=todo&AL[y,x];out[k]=RGB[y[k],x[k]];todo&=~k
    out[todo]=(90,44,28);return out
HF=[(0,9),(10,11),(17,10.5),(22,8.4),(28,6.4),(36,4.8),(42,3.9),(46,3.6),(54,3.6),(59,4.1),(63,4.1),(67,2.9)]
HB=[(0,10),(10,10),(18,9.5),(25,8.),(32,5.8),(38,4.4),(42.5,4.2),(46,3.5),(55,3.1),(60,2.9),(67,2.4)]
FF=[(0,8),(10,7.6),(17,6.4),(24,5.5),(33,4.5),(38,4.1),(43,3.8),(47,4.1),(52,2.9)]
FB=[(0,7),(8,6.4),(15,5.6),(18,5.2),(26,4.5),(34,3.9),(38,3.9),(43,3.2),(47,2.9),(52,2.4)]
sx,sy=np.meshgrid((np.arange(CW*SS)+.5)/SS-OX,(np.arange(CH*SS)+.5)/SS-OY)
def leg(J,hind,far,trunk):
    q,S=curve(J[:5],4);e=.0
    lo=q.min(0)-13;hi=q.max(0)+13
    m=(sx>lo[0])&(sx<hi[0])&(sy>lo[1])&(sy<hi[1]);X=sx[m];Y=sy[m];s,d,r=project(q,S,X,Y)
    LT=S[-1];nom=67 if hind else 52;s=s*nom/LT
    f=ip(s,HF if hind else FF);b_=ip(s,HB if hind else FB);tk=ip(s,[(0,.45),(13,1)]) if far or not hind else 1.;f=f*tk;b_=b_*tk;u=np.where(d>0,d/f,d/b_)     # -1 back .. 1 front
    ins=np.where(d>0,d<f,-d<b_)&((s<nom*.999)|(r<2.0))&((s>.01)|(r<8))
    lit=1.02+.10*u-.10*u*u;lit-=(.26 if hind else .04)*np.clip((-u-.6)/.4,0,1)
    if hind:                                      # haunch and shank from the painted hind leg; hock down from the foreleg's wrist down
        c=fur(R_H,ip(s,list(zip(NH[:3],SH[:3]))),u,ip(s,[(0,9),(18,9),(24,6.5),(42,4.5)]),ip(s,[(0,9),(18,9),(24,6),(42,4)]))
        s2=ip(s,[(40,29),(42.5,30.5),(60.5,38.5),(67,46.5)]);k=np.clip((s-39)/3+(NOI[(np.round(d)+9).astype(int)%64,np.round(s).astype(int)%128]-.5),0,1)[:,None]
        c=np.where(k>.5,fur(R_F,s2,u,ip(s2,WF),ip(s2,WB)),c)
    else: s2=ip(s,list(zip(NF,SF)));c=fur(R_F,s2,u,ip(s2,WF),ip(s2,WB))
    c=np.clip(c*lit[:,None],0,255)
    if far: c=c*np.array([.58,.54,.56])+np.array([4,1,2])
    a=ins.astype(float)
    if not far:                                   # the top of the limb melts into the flank's own fur
        px=np.clip(((X+OX)).astype(int),0,CW-1);py=np.clip((Y+OY).astype(int),0,CH-1);on=trunk[py,px]
        s0=(15 if hind else 14)+5*(NOI[py%64,px%128]-.5)
        dp=trunk[::-1].cumsum(0)[::-1][py,px]+3.5*(NOI[(py*3+7)%64,(px*5)%128]-.5);a*=np.where(on,(s>s0)&(dp<(6 if hind else 5)),1)
    im=np.zeros((CH*SS,CW*SS,4));im[m]=np.concatenate([c*a[:,None],a[:,None]],1)
    return im.reshape(CH,SS,CW,SS,4).mean((1,3))
def ring(k,n=1):
    d=k.copy()
    for _ in range(n): d=d|np.roll(d,1,0)|np.roll(d,-1,0)|np.roll(d,1,1)|np.roll(d,-1,1)
    return d&~k
def shade(cv,al,k,f=.72):                 # a soft contact shadow where something lies over what is behind it
    e=ring(k)&al;cv[e]*=f;e2=ring(k,2)&al&~e&~k;cv[e2]*=(1+f)/2
LEGS=np.zeros((CH,CW),bool)
def over(cv,al,L,sh=False):
    a=L[...,3];k=a>.5
    if sh:
        shade(cv,al,k,.8);e=ring(k)&LEGS;cv[e]*=.62      # a leg passing in front of another leg gets a clear dark edge
    LEGS[k]=True
    cv[k]=(L[...,:3][k]/a[k][:,None]);al|=k
ss=lambda x:np.clip(x,0,1)**2*(3-2*np.clip(x,0,1))
def seg(u,v,a,b):
    a=np.array(a,float);b=np.array(b,float);d=b-a;t=np.clip(((u-a[0])*d[0]+(v-a[1])*d[1])/(d@d),0,1);return np.hypot(u-a[0]-t*d[0],v-a[1]-t*d[1])
def turn(u,v,c,an):
    k,q=np.cos(an),np.sin(an);x=u-c[0];y=v-c[1];return c[0]+x*k-y*q,c[1]+x*q+y*k
def bend(J,rest):                     # how far the upper bone has turned from where the painting has it
    d=J[1]-J[0];a=math.atan2(d[1],d[0])-math.atan2(rest[1],rest[0]);return (a+math.pi)%(2*math.pi)-math.pi
soft=lambda a,m:m*math.tanh(a/m)
def carry(ps,u,v):
    """a point of the painted body -> where it is now, and how much it belongs to a limb"""
    run=ps['run'];J=ps['J'];t=ps['t']
    bh=bend(J['nh'],(11.5,19.5));dl=soft(bh,.62) if bh>0 else soft(bh,1.15);dl=min(dl,.45*math.tanh(dl/.45)) if dl>0 else dl
    wh=ss(1-(seg(u,v,(50,31),(57,45))-5)/np.where(u>54,27 if dl<0 else 19,17))*ss((v-15)/22);wf=ss(1-(seg(u,v,(106,37),(100,46))-3)/17)*ss((v-18)/22)
    x,y=turn(u,v,(47,24),wh*dl)
    x2,y2=turn(u,v,(110,33),wf*soft(bend(J['nf'],(-10.5,14)),.30));x=x+x2-u;y=y+y2-v
    x,y=turn(x,y,(47,24),ps['pel']*(1-ss((u-48)/34)))
    y=y-np.clip(v-31,0,30)*(.42*max(0,-dl)*ss((58-u)/14)+.42*max(0,dl)*np.exp(-((u-74)/13.)**2))     # rump tucks under when the thigh comes forward; the waist tucks up when it goes back
    x0,x1=ps['hip'][0],ps['sh'][0];k=(x1-x0)/65;f=ss((u-47)/65)
    dh=ps['hip'][1]-24;ds=ps['sh'][1]-35;hd=ss((u-106)/26)
    X=np.where(x<47,x0+x-47,np.where(x>112,x1+x-112,x0+(x-47)*k))
    Y=y+dh+(ds-dh)*f+ps['arch']*np.sin(np.pi*np.clip((u-40)/78,0,1))**2+hd*((5. if run else 1.5)+ps['head'])
    d=.62 if not run else .26;b=[0,0] if 'tail' in ps else [max(0,math.sin(math.pi*min(1,J[l][5]/d))) for l in('nf','ff')];xb=103-(J['nf'][3][0]-110)*.12
    Y=Y-(2.3*b[0]*np.exp(-((u-xb)/6.)**2)+1.2*b[1]*np.exp(-((u-xb-5)/5.)**2))*np.clip((24-v)/14,0,1)
    fl=G-7.;Y=np.where(Y>fl,fl+7*np.tanh((Y-fl)/7),Y)     # a body down on the floor flattens there
    return X,Y,np.maximum(wh,wf)
Q=5;_v,_u=np.nonzero(TR);_o=(np.arange(Q)+.5)/Q
_U=(_u[:,None,None]+_o[None,None]).repeat(Q,1).ravel();_V=(_v[:,None,None]+_o[None,:,None]).repeat(Q,2).ravel();_I=_u.repeat(Q*Q);_K=_v.repeat(Q*Q)
def skin(ps):
    X,Y,W=carry(ps,_U,_V);px=np.floor(X+OX).astype(int);py=np.floor(Y+OY).astype(int);k=(px>=0)&(px<CW)&(py>=0)&(py<CH)
    near=np.hypot(X+OX-px-.5,Y+OY-py-.5);z=W*40-near        # limb over flank; otherwise whatever lands nearest the middle
    o=np.argsort(z[k],kind='stable');ui=np.zeros((CH,CW),int);vi=ui.copy();tr=np.zeros((CH,CW),bool)
    a=py[k][o];b=px[k][o];ui[a,b]=_I[k][o];vi[a,b]=_K[k][o];tr[a,b]=True
    for _ in range(3):                    # close small tears where the skin pulled apart, from the nearest neighbour
        n=tr.copy()
        for dy,dx in ((0,1),(0,-1),(1,0),(-1,0)):
            a=np.roll(tr,(dy,dx),(0,1));b=np.roll(tr,(-dy,-dx),(0,1));a2=np.roll(tr,(2*dy,2*dx),(0,1))
            k=~n&a&(b|np.roll(tr,(-2*dy,-2*dx),(0,1)))&a2;ui[k]=np.roll(ui,(dy,dx),(0,1))[k];vi[k]=np.roll(vi,(dy,dx),(0,1))[k];n|=k
        tr=n
    has=tr.any(0);ys=np.arange(CH)[:,None]                     # the belly's lower edge, with narrow notches bridged
    bot=np.where(has,CH-1-np.argmax(tr[::-1],0),-1);top=np.where(has,np.argmax(tr,0),CH)
    W_=5;pb=np.pad(bot,W_,constant_values=-1);lm=np.array([pb[i:i+W_+1].max() for i in range(CW)]);rm=np.array([pb[i+W_:i+2*W_+1].max() for i in range(CW)])
    want=np.minimum(lm,rm)
    for _ in range(14):
        g=~tr&np.roll(tr,1,0)&(ys<=want[None])&(ys>top[None]);ui[g]=np.roll(ui,1,0)[g];vi[g]=np.roll(vi,1,0)[g];tr=tr|g
    return None,None,ui,vi,tr
def frame(ps):
    cv=np.zeros((CH,CW,3));al=np.zeros((CH,CW),bool);LEGS[:]=False
    t=ps['t'];run=ps['run'];c=lambda f,p:math.cos(2*math.pi*(f*t-p))
    Y,X=np.mgrid[:CH,:CW].astype(float);X+=.5-OX;Y+=.5-OY
    # trunk: every bit of the painted body is carried by the pelvis, spine, thigh and upper arm, then laid down
    MX,MY,ui,vi,tr=skin(ps); dh=ps['hip'][1]-24
    # tail
    rest=[(36,19),(30,23),(24,27),(18,30),(11,31.5),(1,30.5)];rq,rS=curve(rest,3)
    root=carry(ps,np.array([36.]),np.array([19.]))[:2];root=np.array([root[0][0],root[1][0]]);Ls=np.hypot(*np.diff(np.array(rest,float),axis=0).T);pts=[root]
    for i,l in enumerate(Ls):
        if 'tail' in ps: an=ps['tail'][i]
        elif run: an=183-3*i+[4,7,11,16,21][i]*math.sin(2*math.pi*(t-.02-.11*i))
        else: an=[150,150,158,172,186][i]+(i+1)*3.2*math.sin(2*math.pi*(t-.10*i))
        pts.append(pts[-1]+l*np.array([math.cos(math.radians(an)),math.sin(math.radians(an))]))
    tq,tS=curve(pts,3)
    m=(X<root[0]+2);s,d,r=project(tq,tS,X[m],Y[m]);T=np.gradient(rq,axis=0);T/=np.hypot(T[:,0],T[:,1])[:,None]
    i=np.abs(rS[None]-s[:,None]).argmin(1);px=rq[i,0]+d*T[i,1];py=rq[i,1]-d*T[i,0]
    pi=np.clip(np.floor(px).astype(int),0,w-1);qi=np.clip(np.floor(py).astype(int),0,h-1);g=(np.abs(d)<7)&(r<7)&AL[qi,pi]&(pi<37)&(np.abs(d)<4.6*np.sqrt(np.clip((tS[-1]-s)/4,.0,1))+.4*(s<tS[-1]-.2)+3*(s<tS[-1]-6))
    # order: far legs, tail, trunk, near legs
    for l,hi in (('ff',0),('fh',1)): over(cv,al,leg(ps['J'][l],hi,1,tr))
    a,bb=np.nonzero(m);cv[a[g],bb[g]]=RGB[qi[g],pi[g]];al[a[g],bb[g]]=True
    shade(cv,al,tr,.8);LEGS[tr]=False;cv[tr]=RGB[vi[tr],ui[tr]];al|=tr
    for l,hi in (('nf',0),('nh',1)): over(cv,al,leg(ps['J'][l],hi,0,tr),True)
    i=((cv[:,:,None]-C31)**2).sum(-1).argmin(-1);out=C31[i];out[~al]=0
    return out.astype('uint8'),al
def strip(g): return [frame(pose(g,i/g['n'])) for i in range(g['n'])]
def on(fr,bg=(120,66,42)):
    c,a=fr;p=np.empty_like(c);p[:]=bg;p[a]=c[a];return Image.fromarray(p)
if __name__=='__main__':
    for g in (WALK,RUN):
        F=strip(g);n=g['n'];s=Image.new('RGB',(CW*4,CH*((n+3)//4)))
        for i,f in enumerate(F): s.paste(on(f),(CW*(i%4),CH*(i//4)))
        s.resize((s.width*2,s.height*2),0).save(f"dress_{g['name']}.png")
        np.savez(f"{g['name']}.npz",c=np.stack([f[0] for f in F]),a=np.stack([f[1] for f in F]))
    z=Image.new('RGB',(CW*2,CH*3))
    for j,(nm,i) in enumerate([('walk',0),('walk',3),('walk',7),('walk',10),('run',3),('run',8)]):
        q=np.load(nm+'.npz');z.paste(on((q['c'][i],q['a'][i])),(CW*(j%2),CH*(j//2)))
    z.resize((z.width*4,z.height*4),0).save('zoom.png')
