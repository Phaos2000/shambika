import sys,json; sys.path.insert(0,'/home/user/an'); from gap import *
m=int(sys.argv[1]); var=sys.argv[2]; H=hw(m); H0=hw(0); M0=model(0)
for v in sys.argv[3:]:
    mo=model(m,{var:v})
    print(v,' '.join('%s:%+.0fc/%+.1fdB'%(k,1200*np.log2(mo[k][0]/H[k][0]),(mo[k][1]-M0['saw'][1])-(H[k][1]-H0['saw'][1])) for k in H),flush=True)
