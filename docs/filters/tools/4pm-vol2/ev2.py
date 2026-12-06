import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from model import render, meas
from concurrent.futures import ThreadPoolExecutor
hw4=np.load('/tmp/an/hw4.npy'); hw4h=np.load('/tmp/an/hw4h.npy'); codes=list(range(100,39,-1))
HWR={50:(1180.00,-16.96,-69.4,-65.9),49:(1177.42,-18.53,-71.7,-69.0),48:(1175.06,-21.60,-72.6,-74.7),63:(1235.92,-11.59,-52.5,-56.9),59:(1218.63,-12.18,-55.3,-58.5),55:(1203.56,-13.00,-58.9,-59.4),51:(1185.58,-15.20,-66.6,-62.8)}
SAW=-14.15
BASE={}
CS=list(range(100,39,-5))
def ev(env, verbose=True):
    e=dict(BASE); e.update(env)
    jobs={'saw':dict(shape=1,cutoff=127,resonance=0,sec=3)}
    for r in (59,55,51): jobs['r%d'%r]=dict(cutoff=80,resonance=r,sec=6)
    for r in (50,49,48): jobs['r%d'%r]=dict(cutoff=80,resonance=r,sec=8)
    for c in CS: jobs['c%d'%c]=dict(cutoff=c,resonance=63,sec=4)
    def go(k):
        kw=dict(jobs[k]); s=kw.pop('sec'); return k,meas(render(e,s,**kw),last=0.5)
    with ThreadPoolExecutor(4) as ex: R=dict(ex.map(go,jobs))
    R['r63']=R['c80']
    i80=codes.index(80)
    o={}
    o['lc']=np.array([(R['c%d'%c][1]-R['c80'][1])-(hw4[codes.index(c),1]-hw4[i80,1]) for c in CS])
    o['h2c']=np.array([R['c%d'%c][2]-hw4h[codes.index(c),0] for c in CS])
    o['h3c']=np.array([R['c%d'%c][3]-hw4h[codes.index(c),1] if c<95 else 0 for c in CS])
    o['lr']=np.array([(R['r%d'%r][1]-R['r63'][1])-(HWR[r][1]-HWR[63][1]) for r in (59,55,51)])
    o['pr']=np.array([1200*np.log2(R['r%d'%r][0]/R['r63'][0])-1200*np.log2(HWR[r][0]/HWR[63][0]) for r in (59,55,51)])
    o['h2r']=np.array([R['r%d'%r][2]-HWR[r][2] for r in (63,59,55,51)])
    o['h3r']=np.array([R['r%d'%r][3]-HWR[r][3] for r in (63,59,55,51)])
    o['ln']=np.array([max(R['r%d'%r][1]-R['r63'][1],-40)-(HWR[r][1]-HWR[63][1]) for r in (50,49,48)])
    o['pn']=np.array([1200*np.log2(R['r%d'%r][0]/R['r63'][0])-1200*np.log2(HWR[r][0]/HWR[63][0]) if R['r%d'%r][1]-R['r63'][1]>-40 else 30 for r in (50,49,48)])
    o['ws']=(R['r63'][1]-R['saw'][1])-(HWR[63][1]-SAW)
    o['abs']=1200*np.log2(R['r63'][0]/HWR[63][0])
    c=0.5*np.sum(o['ln']**2)+np.sum((o['pn']/5)**2)+np.sum(o['lc']**2)+2*np.sum(o['lr']**2)+np.sum((o['pr']/3)**2)+np.sum((np.concatenate([o['h2c'],o['h3c'],o['h2r'],o['h3r']])/4)**2)
    o['cost']=c
    if verbose:
        for k,v in o.items(): print(k, np.round(v,2))
    return o
if __name__=='__main__':
    for a in sys.argv[1:]: print('==',a); ev(json.loads(a))
