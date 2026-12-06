import sys; sys.path.insert(0,'/home/user/an'); from gap import *
m=int(sys.argv[1]); H=hw(m); H0=hw(0); M0=model(0)
for r in sys.argv[2].split(','):
  for g in sys.argv[3].split(','):
    mo=model(m,{'AMBIKA_4PM_FAST_RATIO':r,'AMBIKA_4PM_FAST_GAIN':g})
    print(r,g,' '.join('%s:%+.0fc/%+.1f'%(k,1200*np.log2(mo[k][0]/H[k][0]),(mo[k][1]-M0['saw'][1])-(H[k][1]-H0['saw'][1])) for k in ['c100','c80','c60','c40','r59']),flush=True)
