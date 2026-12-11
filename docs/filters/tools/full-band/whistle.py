import os
import sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from multiprocessing import Pool
from fullband import render, NAT, CASES
REF=int(sys.argv[2]) if len(sys.argv)>2 else 32
def analyse(y, rate):
    n=int(rate); seg=y[-n:]*np.hanning(n)
    F=np.abs(np.fft.rfft(seg)); P=F**2
    band=np.arange(len(F))<=20000
    k=np.argmax(np.where((np.arange(len(F))<=36000)&(np.arange(len(F))>15),F,0))
    # parabolic interpolation on log magnitude
    a,b,c=np.log(F[k-1:k+2]+1e-30); d=0.5*(a-c)/(a-2*b+c); f0=k+d
    rms=np.sqrt(np.mean(y[-n:]**2))
    # harmonic mask
    idx=np.arange(len(F)); mask=np.zeros(len(F),bool)
    for h in range(1,int(20000/f0)+2): mask|=np.abs(idx-h*f0)<=4
    mask|=idx<=15
    spur=P[band&~mask]
    carrier=P[max(k-3,0):k+4].sum()
    spur_db=10*np.log10(spur.max()/P[k]) if len(spur) else -999
    total_db=10*np.log10(spur.sum()/carrier+1e-30)
    return f0,rms,spur_db,total_db
def case(a):
    name,cut,res,tuned=a
    card,mode,tp=CASES[name]
    yp=render('-',card,mode,tp,cut,res,2,2,2,tuned); yr=render('-',card,mode,tp,cut,res,REF,1,2,tuned,tag='r')
    return name,cut,res,analyse(yp,NAT*2),analyse(yr,NAT*REF)
if __name__=='__main__':
    names=sys.argv[1].split(',')
    jobs=[(n,c,r,0) for n in names for c in [int(x) for x in sys.argv[3].split(',')] for r in ([200,252] if not n.startswith('SMR4') else [230,252])]
    with Pool(4) as p: rows=p.map(case,jobs)
    print('case cut res | prod Hz, ref Hz, cents | level dB | spur peak dBc prod/ref | spur total dB prod/ref')
    for n,c,r,p,q in rows:
        if q[1]<1e-3: print(n,c,r,'ref silent', f'{p[1]:.4f}'); continue
        cents=1200*np.log2(p[0]/q[0]); lv=20*np.log10(p[1]/q[1])
        print(f'{n} {c} {r} | {p[0]:.1f} {q[0]:.1f} {cents:+.2f} | {lv:+.3f} | {p[2]:.1f}/{q[2]:.1f} | {p[3]:.1f}/{q[3]:.1f}')
