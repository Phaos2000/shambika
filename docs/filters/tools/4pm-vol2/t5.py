import sys, json, numpy as np, soundfile as sf
sys.path.insert(0,'/tmp/an')
from hw import frames
from model import render
x,sr=sf.read('/tmp/vol/wav/4pm_lp4_liquid_take5_sweep2_cut80_reso0to63_10sec_sweep.wav')
fh=frames(x,sr,0.04,0.02); ref=np.median(fh[(fh[:,0]>14.5)&(fh[:,0]<17),2])
def cross(fr,ref,th): 
    i=np.where((fr[:,2]-ref>th)&(fr[:,0]>8))[0]; return fr[i[0],0] if len(i) else None
B={"AMBIKA_4PM_EXACT_M":3.47,"AMBIKA_4PM_EXACT_I1":2.31e-6,"AMBIKA_4PM_EXACT_KSCALE":0.9533,"AMBIKA_4PM_EXACT_VCA_DT":3.21,"AMBIKA_4PM_EXACT_VCA_DB":-0.623}
cands={'new fit':B,'old default':{}}
for a in sys.argv[1:]: e=dict(B); e.update(json.loads(a)); cands[a]=e
print("HW   cross -30/-20/-10/-3 dB:", [cross(fh,ref,t) for t in (-30,-20,-10,-3)])
for name,e in cands.items():
    y=render(e,14.1,cutoff=80,resonance=0,resonance_to=63,sweep_start=4.1,hold=14.1)
    fm=frames(y,48000,0.04,0.02); r=np.median(fm[(fm[:,0]>13.7)&(fm[:,0]<14.05),2])
    print("%-12s"%name[:12], [None if cross(fm,r,t) is None else round(cross(fm,r,t),2) for t in (-30,-20,-10,-3)])
