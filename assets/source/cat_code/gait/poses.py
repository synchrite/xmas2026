"""Still poses on the walking skeleton: standing, the sphinx, the waking stretch, and steps between."""
from dress import *
def P(hip,sh,arch=0.,pel=0.,head=0.,legs=None,tail=(150,150,158,172,186)):
    J={}
    for leg,(fx,lift,m,toe) in legs.items():
        far=leg[0]=='f'
        if leg[1]=='h':
            a=np.array(hip,float)+[far,0];L1,L2,L3=20.5,22,18
            foot=np.array([fx+far,G-3-lift]);hock=foot+L3*dirv(m);k,hk=ik(a,hock,L1,L2,-1)
            J[leg]=[a,k,hk,foot,foot+7.5*np.array([math.cos(math.radians(toe)),-math.sin(math.radians(toe))]),0.]
        else:
            a=np.array(sh,float)+[far,0];foot=np.array([fx+far,G-2.6-lift]);wr=foot+8.5*dirv(m);k,wk=ik(a,wr,17,20.5,1)
            J[leg]=[a,k,wk,foot,foot+7*np.array([math.cos(math.radians(toe)),-math.sin(math.radians(toe))]),0.]
    return dict(pel=pel,hip=np.array(hip,float),sh=np.array(sh,float),arch=arch,head=head,J=J,t=0.,run=False,tail=list(tail))
def lerp(a,b,u):
    if isinstance(a,dict): return {k:lerp(a[k],b[k],u) for k in a}
    if isinstance(a,(tuple,list)): return type(a)(lerp(x,y,u) for x,y in zip(a,b))
    return a+(b-a)*u
# key poses as plain numbers, so steps between are straight blends
STAND=dict(hip=(47,23.2),sh=(112,34.),arch=0.,pel=0.,head=0.,
  legs=dict(nh=(55,0,-14,0),fh=(46,0,-12,0),nf=(111,0,-6,0),ff=(104,0,-4,0)),tail=(150,150,158,172,186))
SPHINX=dict(hip=(50,49),sh=(110,58),arch=-1.,pel=0.,head=-7.,
  legs=dict(nh=(66,0,-90,0),fh=(64,0,-90,0),nf=(140,0,-90,0),ff=(134,0,-90,0)),tail=(165,178,190,200,195))
BOW=dict(hip=(47,24),sh=(118,58),arch=3.,pel=-.12,head=-4.,     # the waking stretch: rump up, front legs long on the floor
  legs=dict(nh=(54,0,-16,0),fh=(46,0,-14,0),nf=(150,0,-90,0),ff=(144,0,-90,0)),tail=(140,130,128,140,160))
def mk(k): return P(**k)
RISE=[SPHINX,lerp(SPHINX,BOW,.4),lerp(SPHINX,BOW,.8),BOW,lerp(BOW,STAND,.35),lerp(BOW,STAND,.7),STAND]
LIE=[STAND,lerp(STAND,SPHINX,.3),lerp(STAND,SPHINX,.6),lerp(STAND,SPHINX,.85),SPHINX]
if __name__=='__main__':
    for nm,seq in (('rise',RISE),('lie',LIE)):
        s=Image.new('RGB',(CW*4,CH*2))
        for i,k in enumerate(seq): s.paste(on(frame(mk(k))),(CW*(i%4),CH*(i//4)))
        s.resize((s.width*2,s.height*2),0).save(nm+'.png')
