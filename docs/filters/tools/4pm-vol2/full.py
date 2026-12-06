import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from model import run
from hwref import REF
env=json.loads(sys.argv[1]); env.setdefault("AMBIKA_4PM_EXACT_VCA_DT",3.56); env.setdefault("AMBIKA_4PM_EXACT_VCA_DB",-0.669)
R=run(env, extra=True)
REF=dict(REF); REF['saw']=(329.63,-14.15,-6.1,-9.8)
print("key    hw_f     mod_f   cents | hw_rms mod_rms | hwH2 modH2 | hwH3 modH3")
for k in R:
    m=R[k]; h=REF.get(k, REF['r63'] if k=='r63' else None)
    if k=='c80': h=REF['c80']
    if h is None: print("%-4s %9s %9.2f %7s | %6s %7.2f | %5s %5.1f | %5s %5.1f"%(k,'',m[0],'','',m[1],'',m[2],'',m[3])); continue
    print("%-4s %9.2f %9.2f %7.1f | %6.2f %7.2f | %5.1f %5.1f | %5.1f %5.1f"%(k,h[0],m[0],1200*np.log2(m[0]/h[0]),h[1],m[1],h[2],m[2],h[3],m[3]))
