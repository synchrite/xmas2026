import numpy as np,lzma
from PIL import Image,ImageDraw,ImageFont
T=np.load('walkT.npy');C=np.load('walkC.npy').astype('uint8')
g=lambda f:np.fromfile(f,'uint8').reshape(75,159)
def pic(t,k=1):
    p=C[t].copy();p[t==31]=(120,66,42);im=Image.fromarray(p);return im.resize((159*k,75*k),0)
B=[g('a1000')]+[g(f'b{i}') for i in range(1,8)]
s=Image.new('RGB',(159*8,75*2));
for i in range(8): s.paste(pic(T[i]),(159*i,0)); s.paste(pic(B[i]),(159*i,75))
s=s.resize((159*8*3//2,225),0);s.save('w1.png')
big=Image.new('RGB',(159*8,75*4*2+8))
for j,(t,) in enumerate([(T[0],),(g('a400'),),(B[0],),(B[3],)]): big.paste(pic(t,4),(636*(j%2),304*(j//2)))
big.save('w2.png')
fr=[];
for i in range(8): fr+= [pic(T[i],4),pic(B[i],4)]
out=[]
f=ImageFont.truetype('arial.ttf',18)
for i in range(8):
    q=Image.new('RGB',(636,660),(20,16,16));d=ImageDraw.Draw(q);d.text((8,5),'Now: eight separate paintings',fill='white',font=f);d.text((8,335),'Test: one stroke-drawn body, legs repainted each step',fill='white',font=f)
    q.paste(fr[2*i],(0,28));q.paste(fr[2*i+1],(0,358));out.append(q)
out[0].save('walk_test.gif',save_all=True,append_images=out[1:],duration=110,loop=0)
st=lambda fs:len(lzma.compress(b''.join(open(x+'.st','rb').read() for x in fs),lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'preset':9,'lc':0,'lp':2,'pb':2}]))
print('a400',st(['a400']),'a700',st(['a700']),'a1000',st(['a1000']),'walk total',st(['a1000']+[f'b{i}' for i in range(1,8)]))
