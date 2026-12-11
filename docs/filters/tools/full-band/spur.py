import os
import sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from multiprocessing import Pool
from fullband import render, NAT, CASES
from scipy.signal import windows
REF=32
def spec(y,rate):
    n=int(rate); w=windows.blackmanharris(n); seg=y[-n:]*w
    F=np.abs(np.fft.rfft(seg))/w.sum()*2
    return F
def case(a):
    name,cut,res=a; card,mode,tp=CASES[name]
    yp=render('-',card,mode,tp,cut,res,2,2,2); yr=render('-',card,mode,tp,cut,res,REF,1,2,tag='r')
    P=spec(yp,NAT*2); R=spec(yr,NAT*REF)
    k0=np.argmax(P[16:36000])+16; car=P[k0]
    f0=k0; idx=np.arange(20001); mask=np.zeros(20001,bool)
    for h in range(1,40): mask|=np.abs(idx-h*f0)<=6+h*f0*0.0006
    mask|=idx<20
    P=P[:20001]; R=R[:20001]
    # extra lines: prod bins exceeding ref by >10 dB, relative to the prod peak (in band)
    pdb=20*np.log10(P/car+1e-15); rdb=20*np.log10(R/car+1e-15)
    extra=(pdb-rdb>10)&(pdb>-120)&~mask
    k=np.argmax(np.where(extra,pdb,-999))
    return name,cut,res,f0,(k,pdb[k] if extra.any() else -999,rdb[k])
if __name__=='__main__':
    names=sys.argv[1].split(','); cuts=[int(x) for x in sys.argv[2].split(',')]; ress=[int(x) for x in sys.argv[3].split(',')]
    jobs=[(n,c,r) for n in names for c in cuts for r in ress]
    with Pool(4) as p: rows=p.map(case,jobs)
    for n,c,r,f0,(k,a,b) in rows: print(f'{n} cut {c} res {r} f0 {f0}: worst extra line {k} Hz at {a:.1f} dBc (ref {b:.1f})')
