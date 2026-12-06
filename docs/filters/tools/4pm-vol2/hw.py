import sys, numpy as np, soundfile as sf
def frames(x, sr, win=0.1, hop=0.05):
    n=int(win*sr); h=int(hop*sr); w=np.hanning(n); out=[]
    for s in range(0, len(x)-n, h):
        seg=x[s:s+n]; rms=20*np.log10(np.sqrt(np.mean(seg**2))+1e-12)
        X=np.abs(np.fft.rfft(seg*w, 8*n)); fr=np.fft.rfftfreq(8*n,1/sr)
        lo=np.searchsorted(fr,40); k=lo+np.argmax(X[lo:])
        a,b,c=np.log(X[k-1:k+2]+1e-20); p=0.5*(a-c)/(a-2*b+c); f=fr[k]+p*(fr[1])
        out.append(((s+n/2)/sr, f, rms, 20*np.log10(X[k]+1e-20)))
    return np.array(out)
def harm(x, sr, f0):
    n=len(x); w=np.hanning(n); X=np.abs(np.fft.rfft(x*w, 4*n)); fr=np.fft.rfftfreq(4*n,1/sr)
    def pk(f):
        i=np.searchsorted(fr,f); j=slice(max(i-40,0),i+40); return np.max(X[j])
    a=[pk(f0*k) if f0*k<sr/2-200 else np.nan for k in (1,2,3)]
    return 20*np.log10(a[0]/ (n*0.25)), 20*np.log10(a[1]/a[0]), 20*np.log10(a[2]/a[0])
if __name__=='__main__':
    x,sr=sf.read(sys.argv[1]); fr=frames(x,sr)
    step=int(sys.argv[2]) if len(sys.argv)>2 else 4
    for r in fr[::step]: print("%6.2f %9.2f %7.2f"%(r[0],r[1],r[2]))
