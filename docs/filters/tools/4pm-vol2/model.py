import sys, os, subprocess, numpy as np, tempfile, json
sys.path.insert(0,'/tmp/an')
from hw import harm
from concurrent.futures import ThreadPoolExecutor
R='/tmp/build-eng/ambika_filter_render'
def render(env, sec=6, **kw):
    a=dict(card=1,**{'4pm':1},polemix=0,flavour=0,note=64,velocity=127,shape=0,shape2=0,seconds=sec)
    a.update(kw)
    fd,p=tempfile.mkstemp(suffix='.f32'); os.close(fd)
    e=dict(os.environ); e.update({k:str(v) for k,v in env.items()})
    subprocess.run([R,p]+['%s=%s'%(k,v) for k,v in a.items()],env=e,check=True,capture_output=True)
    x=np.fromfile(p,dtype=np.float32).astype(float); os.remove(p); return x
def meas(x, sr=48000, last=1.0):
    seg=x[-int(last*sr):]; rms=20*np.log10(np.sqrt(np.mean(seg**2))+1e-15)
    n=len(seg); w=np.hanning(n); X=np.abs(np.fft.rfft(seg*w,8*n)); fr=np.fft.rfftfreq(8*n,1/sr)
    lo=np.searchsorted(fr,40); k=lo+np.argmax(X[lo:]); a,b,c=np.log(X[k-1:k+2]+1e-30); p=0.5*(a-c)/(a-2*b+c)
    f=fr[k]+p*fr[1]; _,h2,h3=harm(seg,sr,f); return f,rms,h2,h3
HW_T1={100:3846.7,80:1236.3,60:396.63,40:126.96}
def run(env, extra=False):
    jobs={}
    jobs['saw']=dict(shape=1,cutoff=127,resonance=0,sec=3)
    for c in (100,80,60,40): jobs['c%d'%c]=dict(cutoff=c,resonance=63)
    for r in ([59,55,51,50,49,48,47,46] if extra else [59,55,51,50,49,48]): jobs['r%d'%r]=dict(cutoff=80,resonance=r,sec=10 if r<=48 else 6)
    def go(k):
        kw=dict(jobs[k]); sec=kw.pop('sec',6); return k, meas(render(env,sec,**kw))
    with ThreadPoolExecutor(4) as ex: res=dict(ex.map(go, jobs))
    return res
if __name__=='__main__':
    env=json.loads(sys.argv[1]) if len(sys.argv)>1 else {}
    res=run(env, extra=True)
    for k,v in res.items(): print("%-5s f=%9.2f rms=%7.2f h2=%7.1f h3=%7.1f"%((k,)+tuple(v)))
