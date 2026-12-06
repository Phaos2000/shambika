import numpy as np, soundfile as sf, sys
sys.path.insert(0,'/tmp/an')
from hw import harm
W='/tmp/vol/wav/'
def seg(f,a,b):
    x,sr=sf.read(W+f); return x[int(a*sr):int(b*sr)],sr
def m(f,a,b):
    x,sr=seg(f,a,b); n=len(x); w=np.hanning(n); X=np.abs(np.fft.rfft(x*w,8*n)); fr=np.fft.rfftfreq(8*n,1/sr)
    lo=np.searchsorted(fr,40); k=lo+np.argmax(X[lo:]); A,B,C=np.log(X[k-1:k+2]); p=0.5*(A-C)/(A-2*B+C); f0=fr[k]+p*fr[1]
    _,h2,h3=harm(x,sr,f0); return f0,20*np.log10(np.sqrt(np.mean(x**2))),h2,h3
T1='4pm_lp4_liquid_take1_reso63_cutoff_100-80-60-40.wav'
T2='4pm_lp4_liquid_take2_cutoff80_reso_63to_no_res_by_4inc.wav'
T3='4pm_lp4_liquid_take3_saw_mix32_with_openvcf_E3_velo127.wav'
REF={'saw':m(T3,0.5,4.0),'c100':m(T1,1.0,3.8),'c80':m(T1,5.3,8.1),'c60':m(T1,9.4,12.2),'c40':m(T1,13.6,16.2),
 'r63':m(T2,1.0,3.6),'r59':m(T2,5.0,7.8),'r55':m(T2,9.1,12.0),'r51':m(T2,13.3,16.3),'r50':m(T2,16.47,16.61),'r49':m(T2,16.67,16.81),'r48':m(T2,16.89,17.02)}
if __name__=='__main__':
    for k,v in REF.items(): print("%-5s f=%9.2f rms=%7.2f h2=%7.1f h3=%7.1f"%((k,)+tuple(v)))
