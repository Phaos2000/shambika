#!/usr/bin/env python3
"""Core-rate parity sweep (CPU phase 7).

usage: core_rate_sweep.py <core_rate_render built with -DAMBIKA_CORE_RATE_STUDY> <factor> <outdir> <cards, e.g. 2,1,0>
Compares the candidate core-rate factor with the current rate (1) and a 2x reference.
"""
import sys, subprocess, itertools, numpy as np, os
from concurrent.futures import ThreadPoolExecutor
BIN=sys.argv[1]; X=sys.argv[2]; out=sys.argv[3]; cards=[int(c) for c in sys.argv[4].split(',')]
os.makedirs(out,exist_ok=True); R=48000
def render(f,args):
    p=f"{out}/{'_'.join(map(str,args))}_x{f}.f32"
    if not os.path.exists(p):
        subprocess.run([BIN,p]+[str(a) for a in args],check=True,env=dict(os.environ,CORE_RATE=f))
    return np.fromfile(p,dtype=np.float32).astype(np.float64)[-R:]
edges=[20*2**(k/3) for k in range(31)]
def bands(x):
    S=np.abs(np.fft.rfft(x*np.hanning(R)))**2; f=np.fft.rfftfreq(R,1/R)
    return 10*np.log10(np.array([S[(f>=lo)&(f<hi)].sum() for lo,hi in zip(edges[:-1],edges[1:])])+1e-30)
def pitch(x):
    S=np.abs(np.fft.rfft(x*np.hanning(R),4*R)); k=np.argmax(S[40:])+40
    a,b,c=np.log(S[k-1:k+2]+1e-30); d=0.5*(a-c)/(a-2*b+c); return (k+d)*R/(4*R)
def metr(a,b,self_osc):
    lvl=20*np.log10((np.sqrt(np.mean(b**2))+1e-20)/(np.sqrt(np.mean(a**2))+1e-20))
    ba,bb=bands(a),bands(b); loud=ba.max(); m=ba>loud-40; bd=np.max(np.abs(ba[m]-bb[m]))
    c=1200*np.log2(pitch(b)/pitch(a)) if self_osc else 0.0
    fm=(ba<=loud-40)&(ba>loud-60); fd=np.max(np.abs(ba[fm]-bb[fm])) if fm.any() else 0.0
    new=np.max(bb[ba<=loud-60]-(loud-60)) if (ba<=loud-60).any() else -99
    return lvl,bd,c,fd,new
cases=[]
for card in cards:
    for tp,mode in ((0,0),(1,0)) if card==2 else (((0,0),) if card==1 else ((0,0),(0,1),(0,2))):
        for cut in (20,40,60,80,100,110,120,127):
            cases.append(((card,tp,mode,2,2.5,cut,63,0,1,R,0),True))   # one voice self-osc at note 36 (scalar path!)
        cases.append(((card,tp,mode,2,4.0,0,63,0,6,R,1),False))
        for cut,res in itertools.product((30,60,90,120),(0,40,63)):
            cases.append(((card,tp,mode,2,2.0,cut,res,0,6,R,0),False))
def job(c):
    args,so=c; ref=render('2',args); cur=render('1',args); cand=render(X,args)
    return args,so,metr(cur,cand,so),metr(ref,cur,so),metr(ref,cand,so)
with ThreadPoolExecutor(4) as ex: res=list(ex.map(job,cases))
print("case | cand vs current: level dB, band dB, cents, faint dB, new-tone dB over -60 | current vs ref | cand vs ref")
W=[0]*3+[0,-99]
for args,so,a,b,c in res:
    tag=f"card{args[0]} tp{args[1]} m{args[2]} c{args[5]:3d} r{args[6]:2d} v{args[8]}"
    fmt=lambda m: f"{m[0]:+.2f} {m[1]:5.2f} {m[2]:+6.1f} {m[3]:5.2f} {m[4]:+6.1f}"
    print(f"{tag}: {fmt(a)} | {fmt(b)} | {fmt(c)}")
    for i in range(4): W[i]=max(W[i],abs(a[i]))
    W[4]=max(W[4],a[4])
print("WORST cand vs current: level %.2f dB band %.2f dB pitch %.1f cents faint %.2f dB new-tone %+.1f dB"%tuple(W))
