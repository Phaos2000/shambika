# Gap of the plug-in's 4PM Liquid modes against MZD's takes 1-3 (fixed windows of the LP4 session).
import sys, os, glob, json, subprocess, tempfile, numpy as np, soundfile as sf
from concurrent.futures import ThreadPoolExecutor
R='/home/user/be/ambika_filter_render'; D='/home/user/rec/SHRUTHI VCF 4PM/'
NAMES=['LP4','LP3','LP2','LP1','HP1','HP2','HP3','BP2','BP4','NOT','PHA','H2L','H3L','N+L','P+L']
W1={100:(1.0,3.8),80:(5.3,8.1),60:(9.4,12.2),40:(13.6,16.2)}
W2={63:(1.0,3.6),59:(5.0,7.8),55:(9.1,12.0),51:(13.3,16.3)}
def pk(x,sr):
    n=len(x); w=np.hanning(n); X=np.abs(np.fft.rfft(x*w,8*n)); fr=np.fft.rfftfreq(8*n,1/sr)
    lo=np.searchsorted(fr,40); k=lo+np.argmax(X[lo:]); a,b,c=np.log(X[k-1:k+2]+1e-30); p=0.5*(a-c)/(a-2*b+c)
    return fr[k]+p*fr[1], 20*np.log10(np.sqrt(np.mean(x**2))+1e-15)
def hwfile(m,t):
    return glob.glob(D+'SHRUTHI VCF 4PM LIQUID %d %s/*take%d_*'%(m+1,NAMES[m],t))[0]
def hw(m):
    o={}
    x,sr=sf.read(hwfile(m,3)); o['saw']=pk(x[int(.5*sr):int(4*sr)],sr)
    x,sr=sf.read(hwfile(m,1))
    for c,(a,b) in W1.items(): o['c%d'%c]=pk(x[int(a*sr):int(b*sr)],sr)
    x,sr=sf.read(hwfile(m,2))
    for r,(a,b) in W2.items(): o['r%d'%r]=pk(x[int(a*sr):int(b*sr)],sr)
    return o
def render(env,sec,**kw):
    a=dict(card=1,**{'4pm':1},flavour=0,note=64,velocity=127,shape=0,shape2=0,seconds=sec); a.update(kw)
    fd,p=tempfile.mkstemp(suffix='.f32'); os.close(fd); e=dict(os.environ); e.update({k:str(v) for k,v in env.items()})
    subprocess.run([R,p]+['%s=%s'%(k,v) for k,v in a.items()],env=e,check=True,capture_output=True)
    x=np.fromfile(p,dtype=np.float32).astype(float); os.remove(p); return pk(x[-48000:],48000)
def model(m,env={}):
    J={'saw':dict(shape=1,cutoff=127,resonance=0)}
    for c in W1: J['c%d'%c]=dict(cutoff=c,resonance=63)
    for r in W2: J['r%d'%r]=dict(cutoff=80,resonance=r)
    with ThreadPoolExecutor(8) as ex: return dict(zip(J,ex.map(lambda k:render(env,4,polemix=m,**J[k]),J)))
if __name__=='__main__':
    modes=[int(a) for a in sys.argv[1:]] or range(15)
    H0=hw(0); M0=model(0); out={}
    for m in modes:
        h=hw(m); mo=model(m); row={}
        for k in h:
            dl=(mo[k][1]-M0['saw'][1])-(h[k][1]-H0['saw'][1]); dc=1200*np.log2(mo[k][0]/h[k][0])
            row[k]=(round(h[k][0],1),round(mo[k][0],1),round(dc,1),round(h[k][1]-H0['saw'][1],2),round(dl,2))
        out[NAMES[m]]=row
        ok={k:v for k,v in row.items() if not (v[3]<-35 and v[3]+v[4]<-35)}
        if not all(k in ok for k in ('c100',)): pass
        worst=max([abs(v[4]) for v in ok.values()]+[0]); wc=max([abs(v[2]) for k,v in ok.items() if k!='saw']+[0])
        off=np.mean([v[4] for v in ok.values()]); print('  n=%d meanoff %+.2f'%(len(ok),off),end=' ')
        print('%-4s worstlevel %5.2f dB (%4.1f%%) worstpitch(whistle) %6.1f c | '%(NAMES[m],worst,100*10**(-worst/20),wc)+' '.join('%s:%+.1fc/%+.2fdB'%(k,v[2],v[4]) for k,v in row.items()),flush=True)
    json.dump(out,open('/home/user/an/gap_%s.json'%('_'.join(map(str,modes)) if len(modes)<15 else 'all'),'w'),indent=1)
