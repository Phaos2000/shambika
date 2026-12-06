import sys, json, numpy as np
sys.path.insert(0,'/tmp/an')
from ev import ev
from scipy.optimize import minimize
log=open('/tmp/an/opt.log','a')
def cost(p):
    M,i1,ks=p
    env={"AMBIKA_4PM_EXACT_M":round(M,4),"AMBIKA_4PM_EXACT_I1":i1*1e-6,"AMBIKA_4PM_EXACT_KSCALE":round(ks,5)}
    o=ev(env,verbose=False)
    c=np.sum(np.square(o['lev']))+np.sum(np.square(np.array(o['pit'])/5))+np.sum(np.square(o['cut']))+0.25*o['ws']**2
    log.write("%s %.4f %s\n"%(json.dumps(env),c,json.dumps({k:(np.round(v,2).tolist() if k!='h' else v) for k,v in o.items()}))); log.flush()
    return c
r=minimize(cost,[4.0,5.4,0.957],method='Nelder-Mead',options=dict(maxfev=45,initial_simplex=[[4.0,5.4,0.957],[3.6,5.4,0.957],[4.0,8.0,0.957],[4.0,5.4,0.952]]))
print(r.x,r.fun)
