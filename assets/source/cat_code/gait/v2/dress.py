from gait import *
OX,OY=30,16; CW,CH=205,96; SS=4
rng=np.random.default_rng(5); NOI=rng.random((64,128))
C31=np.load('walkC.npy')[:31].astype(float)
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
HF=[(0,9),(10,11),(17,10.5),(22,8.4),(28,6.4),(36,4.4),(42,3.4),(46,3.1),(54,3.),(59,3.7),(63,3.7),(67,2.3)]
HB=[(0,10),(10,10),(18,9.5),(25,8.),(32,5.8),(38,4.2),(42.5,4.),(46,3.2),(55,2.8),(60,2.7),(67,2.)]
FF=[(0,8),(10,7.6),(17,6.4),(24,5.2),(33,4.),(38,3.6),(43,3.3),(47,3.6),(52,2.3)]
FB=[(0,9),(8,8.5),(15,7.6),(18,6.4),(26,4.6),(34,3.5),(38,3.6),(43,3.),(47,2.6),(52,1.9)]
sx,sy=np.meshgrid((np.arange(CW*SS)+.5)/SS-OX,(np.arange(CH*SS)+.5)/SS-OY)
def leg(J,hind,far,trunk):
    q,S=curve(J[:5],4);e=.0
    lo=q.min(0)-13;hi=q.max(0)+13
    m=(sx>lo[0])&(sx<hi[0])&(sy>lo[1])&(sy<hi[1]);X=sx[m];Y=sy[m];s,d,r=project(q,S,X,Y)
    LT=S[-1];nom=67 if hind else 52;s=s*nom/LT
    f=ip(s,HF if hind else FF);b_=ip(s,HB if hind else FB);tk=ip(s,[(0,.45),(13,1)]) if far or not hind else 1.;f=f*tk;b_=b_*tk;u=np.where(d>0,d/f,d/b_)     # -1 back .. 1 front
    ins=np.where(d>0,d<f,-d<b_)&((s<nom*.999)|(r<2.0))&((s>.01)|(r<8))
    lit=1.02+.10*u-.10*u*u;lit-=.26*np.clip((-u-.6)/.4,0,1)
    if hind:                                      # haunch and shank from the painted hind leg; hock down from the foreleg's wrist down
        c=fur(R_H,ip(s,list(zip(NH[:3],SH[:3]))),u,ip(s,[(0,9),(18,9),(24,6.5),(42,4.5)]),ip(s,[(0,9),(18,9),(24,6),(42,4)]))
        s2=ip(s,[(40,29),(42.5,30.5),(60.5,38.5),(67,46.5)]);k=np.clip((s-39)/3+(NOI[(np.round(d)+9).astype(int)%64,np.round(s).astype(int)%128]-.5),0,1)[:,None]
        c=np.where(k>.5,fur(R_F,s2,u,ip(s2,WF),ip(s2,WB)),c)
    else: s2=ip(s,list(zip(NF,SF)));c=fur(R_F,s2,u,ip(s2,WF),ip(s2,WB))
    c=np.clip(c*lit[:,None],0,255)
    if far: c=c*np.array([.60,.56,.58])+np.array([4,0,2])
    a=ins.astype(float)
    if not far:                                   # the top of the limb melts into the flank's own fur
        px=np.clip(((X+OX)).astype(int),0,CW-1);py=np.clip((Y+OY).astype(int),0,CH-1);on=trunk[py,px]
        s0=(16 if hind else 14)+7*(NOI[py%64,px%128]-.5)
        dp=trunk[::-1].cumsum(0)[::-1][py,px]+3.5*(NOI[(py*3+7)%64,(px*5)%128]-.5);a*=np.where(on,(s>s0)&(dp<(6 if hind else 5)),1)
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
    vv=Y-off;kn=np.clip((ps['J']['nh'][1][0]-ps['hip'][0]-12)/(20 if not run else 11),-.9,.8 if not run else 1.0);kn*=1.35 if run and kn>0 else 1;w1=np.clip((92-u)/40,0,1);w1=w1*w1*(3-2*w1);w2=np.clip((u-86)/14,0,1)*np.clip((124-u)/14,0,1)
    fx=np.clip((ps['J']['nf'][1][0]-ps['sh'][0]+11)/12,-1,1)                 # the elbow carries the skin of the shoulder with it
    u=u-kn*.55*np.clip(vv-18,0,28)*w1-fx*.22*np.clip(vv-14,0,28)*w2
    nfp=ps['J']['nf'][5];ffp=ps['J']['ff'][5];bl=max(0,math.sin(math.pi*min(1,nfp/(.62 if not run else .26)))),max(0,math.sin(math.pi*min(1,ffp/(.62 if not run else .26))))
    xb=103-(ps['J']['nf'][3][0]-110)*.12                                      # the shoulder blade rides up over the standing foreleg
    vv=vv+np.where(vv<20,1,0)*(2.3*bl[0]*np.exp(-((u-xb)/6.)**2)+1.2*bl[1]*np.exp(-((u-xb-5)/5.)**2))*np.clip((24-vv)/14,0,1)
    ui=np.floor(u).astype(int);vi=np.floor(vv).astype(int);ok=(ui>=0)&(ui<w)&(vi>=0)&(vi<h);tr=np.zeros_like(al);tr[ok]=TR[vi[ok],ui[ok]]
    soft=run&(np.abs(kn)*.55*np.clip(vv-18,0,28)*w1>1.5)&(w1<.97)              # where the skin is really stretched, average instead of picking
    sc=np.zeros((CH,CW,3));sn=np.zeros((CH,CW))
    for ax,ay in ((-.35,-.2),(.35,.2),(0,-.45),(0,.45)):
        a1=np.clip(np.floor(u+ax).astype(int),0,w-1);b1=np.clip(np.floor(vv+ay).astype(int),0,h-1);g1=TR[b1,a1];sc+=RGB[b1,a1]*g1[...,None];sn+=g1
    soft&=tr&(sn>2)
    # tail
    rest=[(36,19),(30,23),(24,27),(18,30),(11,31.5),(1,30.5)];rq,rS=curve(rest,3)
    root=np.array([ps['hip'][0]-11,19+dh]);Ls=np.hypot(*np.diff(np.array(rest,float),axis=0).T);pts=[root]
    for i,l in enumerate(Ls):
        if run: an=183-3*i+[4,7,11,16,21][i]*math.sin(2*math.pi*(t-.02-.11*i))
        else: an=[150,150,158,172,186][i]+(i+1)*3.2*math.sin(2*math.pi*(t-.10*i))
        pts.append(pts[-1]+l*np.array([math.cos(math.radians(an)),math.sin(math.radians(an))]))
    tq,tS=curve(pts,3)
    m=(X<root[0]+2);s,d,r=project(tq,tS,X[m],Y[m]);T=np.gradient(rq,axis=0);T/=np.hypot(T[:,0],T[:,1])[:,None]
    i=np.abs(rS[None]-s[:,None]).argmin(1);px=rq[i,0]+d*T[i,1];py=rq[i,1]-d*T[i,0]
    pi=np.clip(np.floor(px).astype(int),0,w-1);qi=np.clip(np.floor(py).astype(int),0,h-1);g=(np.abs(d)<7)&(r<7)&AL[qi,pi]&(pi<37)&(np.abs(d)<4.6*np.sqrt(np.clip((tS[-1]-s)/4,.0,1))+.4*(s<tS[-1]-.2)+3*(s<tS[-1]-6))
    # order: far legs, tail, trunk, near legs
    for l,hi in (('ff',0),('fh',1)): over(cv,al,leg(ps['J'][l],hi,1,tr))
    a,bb=np.nonzero(m);cv[a[g],bb[g]]=RGB[qi[g],pi[g]];al[a[g],bb[g]]=True
    cv[tr]=RGB[vi[tr],ui[tr]];cv[soft]=(sc[soft]/sn[soft][:,None]-70)*1.22+70;al|=tr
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
