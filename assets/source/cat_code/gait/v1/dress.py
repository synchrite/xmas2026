from gait import *
OX,OY=30,16; CW,CH=205,96; SS=3
rng=np.random.default_rng(5); NOI=rng.random((64,128))
C31=np.load('../strokes/walkC.npy')[:31].astype(float)
ip=lambda x,pts:np.interp(x,[p[0] for p in pts],[p[1] for p in pts])
BELLY=[(30,28),(33,38),(37,43),(46,45),(62,45),(80,46),(92,47),(102,47),(112,46),(119,42),(125,37),(131,33),(140,40)]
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
RAMP=np.array([(22,9,8),(62,28,20),(106,50,32),(150,76,46),(188,104,62),(222,146,92),(252,200,146)],float)
def ramp(v): v=np.clip(v,0,1)*6;i=np.minimum(v.astype(int),5);f=(v-i)[...,None];return RAMP[i]*(1-f)+RAMP[i+1]*f
HF=[(0,9),(10,11),(18,10),(23,7.6),(30,5.4),(38,3.7),(46,3.),(55,2.9),(61,3.5),(66,3.6),(69.5,2.2)]
HB=[(0,10),(10,10),(20,9.),(28,7),(36,4.6),(42,3.6),(45,4.1),(49,3.1),(58,2.7),(63,2.5),(69.5,2.)]
FF=[(0,8),(10,7.4),(17,6.2),(24,5.),(33,3.9),(38,3.5),(44,3.2),(48,3.5),(53,2.2)]
FB=[(0,9),(8,8.5),(15,7.4),(18,6.2),(27,4.4),(35,3.4),(38,3.5),(43,2.9),(47,2.6),(53,1.9)]
sx,sy=np.meshgrid((np.arange(CW*SS)+.5)/SS-OX,(np.arange(CH*SS)+.5)/SS-OY)
def leg(J,hind,far,trunk):
    q,S=curve(J[:5],4);e=.0
    lo=q.min(0)-13;hi=q.max(0)+13
    m=(sx>lo[0])&(sx<hi[0])&(sy>lo[1])&(sy<hi[1]);X=sx[m];Y=sy[m];s,d,r=project(q,S,X,Y)
    LT=S[-1];nom=69 if hind else 52;s=s*nom/LT
    f=ip(s,HF if hind else FF);b_=ip(s,HB if hind else FB);u=np.where(d>0,d/f,d/b_)     # -1 back .. 1 front
    ins=np.where(d>0,d<f,-d<b_)&((s<nom*.999)|(r<2.0))&((s>.01)|(r<8))
    n=NOI[(np.round(d*1.3)+32).astype(int)%64,np.round(s*.8).astype(int)%128]; n2=NOI[(np.round(d)+9).astype(int)%64,(np.round(s*2)).astype(int)%128]
    v=.56+.24*u-.10*u*u+.20*(n-.5)+.05*(s/nom)
    per=6.3 if hind else 6.0
    wob=s+.9*np.sin(d*.8+s*.3)+1.1*np.abs(u)-(.35*d if hind else 0)
    st=np.cos(2*np.pi*wob/per)
    low=np.clip((s-(46 if hind else 36))/6,0,1)
    v-=np.clip((st-.05)*1.5,0,1)*.58*(1-.7*low)*np.clip(1.15-.35*(u>.55),0,1)
    ball_=62 if hind else 45.5;paw=np.clip((s-ball_+2.5)/2.5,0,1)
    v=v*(1-paw)+paw*(.93+.10*u-.10*(u<-.3))
    v-=paw*.42*((np.abs(s-ball_-3.2)<.45)&(u<.35))
    v-=.20*np.clip((np.abs(u)-.72)/.28,0,1)*(u<0)
    c=ramp(v)
    if far: c=c*(.60+.12*paw[:,None])+np.array([4,0,2])
    a=ins.astype(float)
    if not far:                                   # the top of the limb melts into the flank's own fur
        px=np.clip(((X+OX)).astype(int),0,CW-1);py=np.clip((Y+OY).astype(int),0,CH-1);on=trunk[py,px]
        s0=(15 if hind else 13)+7*(NOI[py%64,px%128]-.5)
        dp=trunk[::-1].cumsum(0)[::-1][py,px]+3.5*(NOI[(py*3+7)%64,(px*5)%128]-.5);a*=np.where(on,(s>s0)&(dp<(8 if hind else 10)),1)
    im=np.zeros((CH*SS,CW*SS,4));im[m]=np.concatenate([c*a[:,None],a[:,None]],1)
    return im.reshape(CH,SS,CW,SS,4).mean((1,3))
def over(cv,al,L):
    a=L[...,3];k=a>.5;cv[k]=(L[...,:3][k]/a[k][:,None]);al|=k
def frame(ps):
    cv=np.zeros((CH,CW,3));al=np.zeros((CH,CW),bool)
    t=ps['t'];run=ps['run'];c=lambda f,p:math.cos(2*math.pi*(f*t-p))
    Y,X=np.mgrid[:CH,:CW].astype(float);X+=.5-OX;Y+=.5-OY
    # trunk: columns slide with the spine
    x0,x1=ps['hip'][0],ps['sh'][0];k=65/(x1-x0);u=47+(X-x0)*k;u=np.where(u<47,47+(X-x0),np.where(u>112,112+(X-x1),u))
    dh=ps['hip'][1]-24;ds=ps['sh'][1]-35;f=np.clip((u-47)/65,0,1);f=f*f*(3-2*f)
    hd=np.clip((u-106)/26,0,1);hd=hd*hd*(3-2*hd);reach=(5. if run else 1.5)+ps['head']
    off=dh+(ds-dh)*f+ps['arch']*np.sin(np.pi*np.clip((u-40)/78,0,1))**2+hd*reach
    vv=Y-off;kn=np.clip((ps['J']['nh'][1][0]-ps['hip'][0]-12)/20,-1.1,.8);u=u-kn*.62*np.clip(vv-22,0,26)*np.clip((80-u)/22,0,1)
    ui=np.floor(u).astype(int);vi=np.floor(vv).astype(int);ok=(ui>=0)&(ui<w)&(vi>=0)&(vi<h);tr=np.zeros_like(al);tr[ok]=TR[vi[ok],ui[ok]]
    # tail
    rest=[(36,19),(30,23),(24,27),(18,30),(11,31.5),(1,30.5)];rq,rS=curve(rest,3)
    root=np.array([ps['hip'][0]-11,19+dh]);Ls=np.hypot(*np.diff(np.array(rest,float),axis=0).T);pts=[root]
    for i,l in enumerate(Ls):
        if run: an=188+ -4*i+ 9*math.sin(2*math.pi*(t-.12*i))*(i+1)/5-6
        else: an=[150,150,158,172,186][i]+(i+1)*2.6*math.sin(2*math.pi*(t-.10*i))
        pts.append(pts[-1]+l*np.array([math.cos(math.radians(an)),math.sin(math.radians(an))]))
    tq,tS=curve(pts,3)
    m=(X<root[0]+2);s,d,r=project(tq,tS,X[m],Y[m]);T=np.gradient(rq,axis=0);T/=np.hypot(T[:,0],T[:,1])[:,None]
    i=np.abs(rS[None]-s[:,None]).argmin(1);px=rq[i,0]+d*T[i,1];py=rq[i,1]-d*T[i,0]
    pi=np.clip(np.floor(px).astype(int),0,w-1);qi=np.clip(np.floor(py).astype(int),0,h-1);g=(np.abs(d)<7)&(r<7)&AL[qi,pi]&(pi<37)&((s<tS[-1]-.3)|(r<3.4))
    # order: far legs, tail, trunk, near legs
    for l,hi in (('ff',0),('fh',1)): over(cv,al,leg(ps['J'][l],hi,1,tr))
    a,bb=np.nonzero(m);cv[a[g],bb[g]]=RGB[qi[g],pi[g]];al[a[g],bb[g]]=True
    cv[tr]=RGB[vi[tr],ui[tr]];al|=tr
    for l,hi in (('nf',0),('nh',1)): over(cv,al,leg(ps['J'][l],hi,0,tr))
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
