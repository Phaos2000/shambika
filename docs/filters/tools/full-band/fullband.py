import numpy as np, subprocess, sys, os, json, itertools
from multiprocessing import Pool
BIN=os.environ.get('FULL_BAND_RENDER','ambika_full_band_render')
NAT=20e6/510
D=os.environ.get('FULL_BAND_TMP','/tmp')
def render(inp, card, mode, tp, cut, res, os_, steps, secs, tuned=0, tag=''):
    out=f'{D}/o_{card}{mode}{tp}_{cut}_{res}_{os_}_{steps}_{tuned}{tag}.f32'
    subprocess.run([BIN, inp, out, str(card), str(mode), str(tp), str(cut), str(res), str(os_), str(steps), str(secs), str(tuned)], check=True)
    y=np.fromfile(out, dtype=np.float32).astype(np.float64); os.remove(out); return y
# multisine, integer Hz tones over 1 s periods
rng=np.random.default_rng(1)
TONES=np.unique(np.round(np.geomspace(20,19500,64)).astype(int))
def make_input(amp):
    n=int(NAT*3)
    t=np.arange(n)/NAT
    ph=rng.uniform(0,2*np.pi,len(TONES))
    x=sum(amp*np.cos(2*np.pi*f*t+p) for f,p in zip(TONES,ph))
    fn=f'{D}/ms_{amp}.f32'; x.astype(np.float32).tofile(fn); return fn
def spectrum_at(y, rate, freqs):
    n=int(round(rate)); seg=y[-n:]   # last second (integer-Hz tones are periodic)
    F=np.fft.rfft(seg)/n*2
    return F[freqs]
REF_OS=32
CASES={'SVF-LP':(0,0,0),'SVF-BP':(0,1,0),'SVF-HP':(0,2,0),'4P':(1,0,0),'SMR4':(2,0,0),'SMR4-2P':(2,0,1)}
RESO={'SVF':[0,96,150,172],'4P':[0,80,130,150],'SMR4':[0,120,180,200]}
def lin_case(args):
    name,cut,res,inp=args
    card,mode,tp=CASES[name]
    yp=render(inp,card,mode,tp,cut,res,2,2,3)
    yr=render(inp,card,mode,tp,cut,res,REF_OS,1,3)
    hp=spectrum_at(yp,NAT*2,TONES); hr=spectrum_at(yr,NAT*REF_OS,TONES)
    return name,cut,res,hp,hr
if __name__=='__main__':
    what=sys.argv[1]
    if what=='linear':
        inp=make_input(0.004)
        jobs=[]
        for name in CASES:
            fam=name.split('-')[0]
            for cut in range(0,256,16) if len(sys.argv)<3 else [int(c) for c in sys.argv[2].split(',')]:
                for res in RESO[fam]: jobs.append((name,min(cut,255),res,inp))
        jobs=[(n,c if c<255 else 255,r,i) for n,c,r,i in jobs]
        with Pool(4) as p: rows=p.map(lin_case, jobs)
        np.save(f'{D}/linear.npy', np.array([(n,c,r,hp,hr) for n,c,r,hp,hr in rows],dtype=object), allow_pickle=True)
        # report: worst magnitude error (dB) of prod vs ref, only where ref is within 60 dB of its peak
        print('case cut res worst_dB@Hz  worst_dB<=16k  ')
        summ={}
        for n,c,r,hp,hr in rows:
            mag=20*np.log10(np.abs(hp)/np.abs(hr))
            ok=20*np.log10(np.abs(hr))>20*np.log10(np.abs(hr).max())-60
            e=np.where(ok,np.abs(mag),0)
            i=int(np.argmax(e)); e16=np.where(TONES<=16000,e,0).max()
            summ.setdefault(n,[]).append((e[i],TONES[i],c,r,e16))
            if e[i]>0.1: print(f'{n} {c} {r} {mag[i]:+.3f}@{TONES[i]}  {e16:.3f}')
        for n,v in summ.items():
            w=max(v); w16=max(x[4] for x in v)
            print(f'SUMMARY {n}: worst {w[0]:.3f} dB at {w[1]} Hz (cut {w[2]}, res {w[3]}); worst to 16 kHz {w16:.3f} dB')
