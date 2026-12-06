import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from model import render, meas
from concurrent.futures import ThreadPoolExecutor
B={"AMBIKA_4PM_EXACT_M":3.47,"AMBIKA_4PM_EXACT_I1":2.31e-6,"AMBIKA_4PM_EXACT_KSCALE":0.9533,"AMBIKA_4PM_EXACT_VCA_DT":3.56,"AMBIKA_4PM_EXACT_VCA_DB":-0.65}
HW={'r63':(-52.5,-56.9),'r55':(-58.9,-59.4),'r51':(-66.6,-62.8),'c100':(-55.5,-58.4),'c40':(-58.1,-57.3)}
J={'r63':(80,63),'r55':(80,55),'r51':(80,51),'c100':(100,63),'c40':(40,63)}
for a in sys.argv[1:]:
    e=dict(B); e.update(json.loads(a))
    def go(k): c,r=J[k]; return k,meas(render(e,6,cutoff=c,resonance=r),last=0.5)
    with ThreadPoolExecutor(4) as ex: R=dict(ex.map(go,J))
    print(a, " ".join("%s:H2 %+.1f H3 %+.1f"%(k,R[k][2]-HW[k][0],R[k][3]-HW[k][1]) for k in J), " lev63 %.2f"%R['r63'][1])
