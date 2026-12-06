import numpy as np, soundfile as sf, sys
sys.path.insert(0,'/tmp/an')
from hw import frames
def plateaus(path, t0, t1, win=0.04, hop=0.01, tol=0.0015, minf=4):
    x,sr=sf.read(path); fr=frames(x,sr,win,hop)
    fr=fr[(fr[:,0]>t0)&(fr[:,0]<t1)]
    groups=[]; cur=[fr[0]]
    for r in fr[1:]:
        if abs(r[1]/cur[-1][1]-1)<tol: cur.append(r)
        else:
            groups.append(np.array(cur)); cur=[r]
    groups.append(np.array(cur))
    out=[]
    for g in groups:
        if len(g)>=minf:
            g2=g[1:-1] if len(g)>4 else g
            out.append((np.median(g2[:,1]), np.median(g2[:,2]), len(g)))
    # merge adjacent with same freq
    m=[]
    for o in out:
        if m and abs(o[0]/m[-1][0]-1)<tol: 
            m[-1]=((m[-1][0]*m[-1][2]+o[0]*o[2])/(m[-1][2]+o[2]),(m[-1][1]*m[-1][2]+o[1]*o[2])/(m[-1][2]+o[2]),m[-1][2]+o[2])
        else: m.append(o)
    return m
if __name__=='__main__':
    p='/tmp/vol/wav/4pm_lp4_liquid_take4_sweep1_reso63_cutoff_100to40-40to100_10sec_sweeps.wav'
    for (a,b) in ((0.5,14.6),(17.5,28.3)):
        m=plateaus(p,a,b); print(len(m))
        for o in m: print("%9.2f %7.2f %d"%o)
