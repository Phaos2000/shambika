import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from ev2 import ev
from scipy.optimize import minimize
log=open('/tmp/an/opt3.log','a')
names=["AMBIKA_4PM_EXACT_M","AMBIKA_4PM_EXACT_I1","AMBIKA_4PM_EXACT_KSCALE","AMBIKA_4PM_EXACT_GLEAK","AMBIKA_4PM_EXACT_ASYM","AMBIKA_4PM_EXACT_VOS","AMBIKA_4PM_EXACT_TB"]
scale=np.array([0.3,0.5e-6,0.003,4,0.15,0.1,1.0])
x0=np.array([4.74,7.12e-6,0.9394,26.1,1.484,-0.054,10.7])
def cost(z):
    p=x0+z*scale
    if p[1]<=0 or p[3]<0 or p[4]<=0: return 1e9
    env={n:float('%.6g'%v) for n,v in zip(names,p)}
    try: env.update({'AMBIKA_4PM_EXACT_VCA_DT':3.36,'AMBIKA_4PM_EXACT_VCA_DB':-0.627}); o=ev(env,verbose=False)
    except Exception as ex: return 1e9
    log.write("%.4f %s\n"%(o['cost'],json.dumps(env))); log.flush(); return o['cost']
r=minimize(cost,np.zeros(7),method='Nelder-Mead',options=dict(maxfev=int(sys.argv[1]),xatol=0.02,fatol=0.01,initial_simplex=np.vstack([np.zeros(7),np.eye(7)])))
print(r.x*scale+x0, r.fun)
