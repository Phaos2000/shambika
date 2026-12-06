import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from model import render, meas
from t4 import plateaus
from concurrent.futures import ThreadPoolExecutor
p='/tmp/vol/wav/4pm_lp4_liquid_take4_sweep1_reso63_cutoff_100to40-40to100_10sec_sweeps.wav'
d=plateaus(p,0.5,14.6); u=plateaus(p,17.5,28.3)[::-1]
hw=np.array([[(a[0]+b[0])/2,(a[1]+b[1])/2] for a,b in zip(d,u)])  # cutoff 100..40
codes=np.arange(100,39,-1)
def model(env):
    def go(c): f,r,_,_=meas(render(env,4,cutoff=int(c),resonance=63),last=0.5); return f,r
    with ThreadPoolExecutor(4) as ex: return np.array(list(ex.map(go,codes)))
if __name__=='__main__':
    env=json.loads(sys.argv[1]) if len(sys.argv)>1 else {}
    m=model(env)
    cents=1200*np.log2(hw[:,0]/m[:,0]); i80=list(codes).index(80)
    lev=(hw[:,1]-hw[i80,1])-(m[:,1]-m[i80,1])
    print("pitch hw-model cents: mean %.1f  at100 %.1f at80 %.1f at60 %.1f at40 %.1f  slope %.3f c/code"%(cents.mean(),cents[0],cents[i80],cents[40],cents[60],np.polyfit(codes,cents,1)[0]))
    print("level err (hw-model, rel 80) at 100/90/70/60/50/40: "+" ".join("%.2f"%lev[list(codes).index(c)] for c in (100,90,70,60,50,40)), " rms %.2f"%np.sqrt(np.mean(lev**2)))
    np.save('/tmp/an/last_m.npy',m); np.save('/tmp/an/hw4.npy',hw)
