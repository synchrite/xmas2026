from gait import *
for g in (WALK,RUN):
    N=200;st=(g['hf']+g['hb'])/g['duty'];sf=(g['ff']+g['fb'])/g['dutyf'];print(g['name'],'px per cycle hind %.1f fore %.1f'%(st,sf))
    ps=[pose(g,i/N) for i in range(N)];fe=[]
    for leg in('nh','nf','fh','ff'):
        du=g['duty'] if leg[1]=='h' else g['dutyf'];xs=[];Ls=[]
        for i,p in enumerate(ps):
            J=p['J'][leg];w=J[3][0]+st*i/N;ph=J[5]
            if ph<du: xs.append((ph,(J[3][0]+st*ph)))
            Ls.append([np.hypot(*(J[k+1]-J[k])) for k in range(3)])
        L=np.array(Ls);x=np.array([q[1] for q in xs]);print(' ',leg,'slip while down %.2f px'%(x.max()-x.min()),'bone stretch',(L.max(0)-L.min(0)).round(2),'lowest toe over ground by %.1f'%(G-max(max(p['J'][leg][3][1],p['J'][leg][4][1]) for p in ps)))
    down=np.array([sum((p['J'][l][5]<(g['duty'] if l[1]=='h' else g['dutyf'])) for l in p['J']) for p in ps]);print('  feet down, share of cycle',{k:round((down==k).mean(),2) for k in range(5)})
    # direct register
    hp=49+g['hf'];nfl=110+g['ff'];dt=(g['ph']['nh']-g['ph']['nf'])%1;print('  hind print minus fore print %.1f px'%(hp-(nfl-st*dt)))
