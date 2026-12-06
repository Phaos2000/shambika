import numpy as np, soundfile as sf, sys, json
sys.path.insert(0,'/tmp/an')
from model import render
def hspec(x,sr,f0,N=12):
    n=len(x); w=np.hanning(n); X=np.abs(np.fft.rfft(x*w,4*n)); fr=np.fft.rfftfreq(4*n,1/sr)
    a=[]
    for k in range(1,N+1):
        i=np.searchsorted(fr,f0*k); a.append(np.max(X[i-30:i+30]))
    a=np.array(a); return 20*np.log10(a/a[0])
x,sr=sf.read('/tmp/vol/wav/4pm_lp4_liquid_take3_saw_mix32_with_openvcf_E3_velo127.wav')
H=hspec(x[int(0.6*sr):int(3.5*sr)],sr,329.63)
B={"AMBIKA_4PM_EXACT_VCA_DT":3.21,"AMBIKA_4PM_EXACT_VCA_DB":-0.623}
e=dict(B); 
for a in sys.argv[1:]: e.update(json.loads(a))
y=render(e,3,shape=1,cutoff=127,resonance=0)
M=hspec(y[-96000:],48000,329.62)
saw=20*np.log10(1/np.arange(1,13))
print("k  hw   model  err  (ideal saw)"); 
for k in range(12): print(k+1, round(H[k],2), round(M[k],2), round(M[k]-H[k],2), round(saw[k],2))
