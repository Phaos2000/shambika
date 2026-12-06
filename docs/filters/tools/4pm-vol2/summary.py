import sys, json, numpy as np, subprocess
sys.path.insert(0,'/tmp/an')
from ev2 import ev
O={"AMBIKA_4PM_EXACT_M":4.465,"AMBIKA_4PM_EXACT_I1":5.4e-6,"AMBIKA_4PM_EXACT_KSCALE":0.96,"AMBIKA_4PM_EXACT_VCA_DT":2.29,"AMBIKA_4PM_EXACT_VCA_DB":-1.336,"AMBIKA_4PM_EXACT_ASYM":1.30,"AMBIKA_4PM_EXACT_VOS":-0.35,"AMBIKA_4PM_EXACT_TB":11.5,"AMBIKA_4PM_EXACT_INFIT":0.931,"AMBIKA_4PM_EXACT_GLEAK":0}
P1=dict(O); P1.update({"AMBIKA_4PM_EXACT_M":3.47,"AMBIKA_4PM_EXACT_I1":2.31e-6,"AMBIKA_4PM_EXACT_KSCALE":0.9533,"AMBIKA_4PM_EXACT_VCA_DT":3.21,"AMBIKA_4PM_EXACT_VCA_DB":-0.623})
pct=lambda d: 100*10**(-abs(d)/20)
for name,e in (('first-session defaults',O),('pass 1 (1d5543d)',P1),('pass 2 (now)',{})):
    o=ev(e,verbose=False)
    out=subprocess.run(['python3','-I','/tmp/an/fitlaw.py',json.dumps(e)],capture_output=True,text=True).stdout
    m=np.load('/tmp/an/last_m.npy'); h=np.load('/tmp/an/hw4.npy')
    c=1200*np.log2(h[:,0]/m[:,0]); l=(h[:,1]-h[20,1])-(m[:,1]-m[20,1])
    lr=np.concatenate([o['lr'],o['ln']])
    print("%s | pitch vs cutoff worst %.1f c | level vs cutoff worst %.2f dB (%.1f%%) rms %.2f | level vs res 59-48 worst %.2f dB (%.1f%%) | pitch vs res worst %.1f c | whistle/saw %.2f dB | H2 worst %.1f dB | H3 worst %.1f dB"%(
      name, abs(c).max(), abs(l).max(), pct(abs(l).max()), np.sqrt((l**2).mean()), abs(lr).max(), pct(abs(lr).max()), max(abs(o['pr']).max(),abs(o['pn']).max()), o['ws'],
      abs(np.concatenate([o['h2c'],o['h2r']])).max(), abs(np.concatenate([o['h3c'],o['h3r']])).max()))
    print('   ln', np.round(o['ln'],2), 'lr', np.round(o['lr'],2))
