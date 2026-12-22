import sys
from dress import *
def sheet(g,n,fn,cols=3,z=3):
    R=(n+cols-1)//cols;s=Image.new('RGB',(CW*cols,CH*R),(120,66,42));d=ImageDraw.Draw(s)
    for i in range(n):
        s.paste(on(frame(pose(g,i/n))),(CW*(i%cols),CH*(i//cols)));y=CH*(i//cols)+OY+int(G);d.line((CW*(i%cols),y,CW*(i%cols)+CW-4,y),fill=(70,30,22));d.text((CW*(i%cols)+3,CH*(i//cols)+2),'%.2f'%(i/n),fill=(255,220,160))
    s.resize((s.width*z,s.height*z),0).save(fn)
if __name__=='__main__': sheet(WALK,12,'sw.png');sheet(RUN,12,'sr.png')
