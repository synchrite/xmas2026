from PIL import Image; import numpy as np
a=np.asarray(Image.open('../codex/target.png')).astype(int); m=a[...,3]>0
cols,inv=np.unique(a[m][:,:3],axis=0,return_inverse=True); n=len(cols); print(n)
idx=np.full(m.shape,31); idx[m]=inv.ravel()
with open('t.txt','w') as f:
    f.write(f"{n}\n"); [f.write("%d %d %d\n"%tuple(c)) for c in cols]
    f.write(' '.join(map(str,idx.ravel())))
