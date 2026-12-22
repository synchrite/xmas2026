import pickle,numpy as np
from PIL import Image
D=pickle.load(open('cats.pkl','rb'));P=np.frombuffer(D['pal'],'uint8').reshape(256,3)
A=[np.frombuffer(D['A'][f'cw_{i}'][2],'uint8').reshape(75,159) for i in range(8)]
al=np.stack(A);px=P[al[al!=0]].astype('uint8')
q=Image.fromarray(px[None]).quantize(31,kmeans=4);C=np.array(q.getpalette()[:93]).reshape(31,3)
# keep to colours really in the room's palette
use=np.unique(al)[1:];C=P[use[((P[use][None].astype(int)-C[:,None])**2).sum(-1).argmin(1)]].astype(int)
C=np.unique(C,axis=0);n=len(C);print(n)
def ix(a):
    t=((P[a].astype(int)[...,None,:]-C)**2).sum(-1).argmin(-1);t[a==0]=31;return t
T=[ix(a) for a in A]
u=T[0][:44]
for i in range(8):
    b=min(((T[i][8:44,30:130]!=np.roll(T[0],(d,e),(0,1))[8:44,30:130]).mean(),d,e) for d in(-2,-1,0,1,2) for e in (-4,-2,-1,0,1,2,4));print(i,b)
def w(fn,t): open(fn,'w').write(f'{n}\n'+'\n'.join('%d %d %d'%tuple(c) for c in C)+'\n'+' '.join(map(str,t.ravel())))
for i in range(8):
    w(f'f{i}.txt',T[i]); s=T[i].copy(); s[:47]=T[0][:47]; w(f's{i}.txt',s)
np.save('walkT.npy',np.stack(T));np.save('walkC.npy',np.vstack([C,np.zeros((32-n,3),int)]))
