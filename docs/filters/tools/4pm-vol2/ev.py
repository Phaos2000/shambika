import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from model import render, meas
from concurrent.futures import ThreadPoolExecutor
hw4=np.load('/tmp/an/hw4.npy'); codes=list(range(100,39,-1))
HWR={63:(1235.92,-11.59),59:(1218.63,-12.18),55:(1203.56,-13.00),51:(1185.58,-15.20)}
SAW=-14.15
BASE={"AMBIKA_4PM_EXACT_VCA_DT":3.56,"AMBIKA_4PM_EXACT_VCA_DB":-0.669}
def ev(env, verbose=True, onset=False):
    e=dict(BASE); e.update(env)
    jobs={'saw':dict(shape=1,cutoff=127,resonance=0,sec=3)}
    for r in (63,59,55,51): jobs['r%d'%r]=dict(cutoff=80,resonance=r,sec=6)
    for c in (100,90,70,60,50,40): jobs['c%d'%c]=dict(cutoff=c,resonance=63,sec=4)
    if onset:
        for r in (50,49,48,47,46): jobs['r%d'%r]=dict(cutoff=80,resonance=r,sec=12)
    def go(k):
        kw=dict(jobs[k]); s=kw.pop('sec'); return k,meas(render(e,s,**kw),last=0.5)
    with ThreadPoolExecutor(4) as ex: R=dict(ex.map(go,jobs))
    out={}
    out['lev']=[ (R['r%d'%r][1]-R['r63'][1]) - (HWR[r][1]-HWR[63][1]) for r in (59,55,51)]
    out['pit']=[ 1200*np.log2(R['r%d'%r][0]/R['r63'][0]) - 1200*np.log2(HWR[r][0]/HWR[63][0]) for r in (59,55,51)]
    out['abs']=1200*np.log2(R['r63'][0]/HWR[63][0])
    out['ws']=(R['r63'][1]-R['saw'][1])-(HWR[63][1]-SAW)
    i80=codes.index(80)
    out['cut']=[ (R['c%d'%c][1]-R['r63'][1]) - (hw4[codes.index(c),1]-hw4[i80,1]) for c in (100,90,70,60,50,40)]
    out['h']=(R['r63'][2],R['r63'][3],R['c40'][2],R['c40'][3])
    if onset: out['on']={r:round(R['r%d'%r][1]-R['r63'][1],2) for r in (50,49,48,47,46)}
    if verbose:
        print(json.dumps(env), "lev59/55/51 %s pit %s abs %.1f w/s %.2f cut100..40 %s H2/H3@63 %.1f/%.1f @c40 %.1f/%.1f"%(
          np.round(out['lev'],2),np.round(out['pit'],1),out['abs'],out['ws'],np.round(out['cut'],2),*out['h']), out.get('on',''))
    return out
if __name__=='__main__':
    for a in sys.argv[1:]: ev(json.loads(a), onset=True)
