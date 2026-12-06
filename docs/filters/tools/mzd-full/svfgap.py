# Ambika SVF card vs MZD's Shruthi SVF board takes (levels relative to the 4PM LP4 open saw of the same session).
import sys; sys.path.insert(0,'/home/user/an'); from gap import *
D2='/home/user/rec/SHRUTHI VCF SVF/'; N=['LPF','BPF','HPF']
def hwf(m,t): return glob.glob(D2+'SHRUTHI VCF SVF %d %s/*take%d_*'%(m+1,N[m],t))[0]
def hws(m):
    o={}; x,sr=sf.read(hwf(m,3)); o['saw']=pk(x[int(.5*sr):int(4*sr)],sr); x,sr=sf.read(hwf(m,1))
    for c,(a,b) in W1.items(): o['c%d'%c]=pk(x[int(a*sr):int(b*sr)],sr)
    x,sr=sf.read(hwf(m,2))
    for r,(a,b) in W2.items(): o['r%d'%r]=pk(x[int(a*sr):int(b*sr)],sr)
    return o
def mods(m,env={}):
    J={'saw':dict(shape=1,cutoff=127,resonance=0)}
    for c in W1: J['c%d'%c]=dict(cutoff=c,resonance=63)
    for r in W2: J['r%d'%r]=dict(cutoff=80,resonance=r)
    with ThreadPoolExecutor(8) as ex: return dict(zip(J,ex.map(lambda k:render(env,4,card=0,**{'4pm':0},mode=m,**J[k]),J)))
H0=hw(0); M0=model(0)
for m in range(3):
    h=hws(m); mo=mods(m); ok=[]
    s=' '.join('%s:%.0fHz %+.0fc/%+.1f(hw%+.1f)'%(k,h[k][0],1200*np.log2(mo[k][0]/h[k][0]),(mo[k][1]-M0['saw'][1])-(h[k][1]-H0['saw'][1]),h[k][1]-H0['saw'][1]) for k in h)
    print(N[m],s,flush=True)
