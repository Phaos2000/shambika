import numpy as np, soundfile as sf, sys
sys.path.insert(0,'/tmp/an')
from hw import frames, harm
p='/tmp/vol/wav/4pm_lp4_liquid_take4_sweep1_reso63_cutoff_100to40-40to100_10sec_sweeps.wav'
x,sr=sf.read(p); fr=frames(x,sr,0.04,0.01)
hw4=np.load('/tmp/an/hw4.npy')
out=[]
for f0,_ in hw4:
    ok=np.abs(fr[:,1]/f0-1)<0.0015
    # contiguous runs
    runs=[];s=None
    for i,o in enumerate(ok):
        if o and s is None: s=i
        if not o and s is not None: runs.append((s,i));s=None
    if s is not None: runs.append((s,len(ok)))
    hs=[]
    for a,b in runs:
        if b-a<6: continue
        t0=fr[a+1,0]-0.02; t1=fr[b-2,0]+0.02
        seg=x[int(t0*sr):int(t1*sr)]
        _,h2,h3=harm(seg,sr,f0); hs.append((h2,h3,len(seg)))
    hs=np.array(hs); w=hs[:,2]
    out.append((np.average(hs[:,0],weights=w),np.average(hs[:,1],weights=w)))
np.save('/tmp/an/hw4h.npy',np.array(out))
for c,(a,b) in zip(range(100,39,-1),out):
    if c%5==0: print(c,round(a,1),round(b,1))
