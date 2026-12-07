// Same 7-pair, 1-second, 48 kHz/64-frame engine harness as matrix.py.
// Invoke under taskset on one allowed logical CPU. Both builds must use
// the same commit and compiler flags except the experimental solver flag.
'use strict';
const fs = require('node:fs');
const { spawnSync } = require('node:child_process');
const assert = require('node:assert/strict');
const names = ['path','os','voices','rate','block','stress','direct','avx2','blocks',
               'median_pct','p95_pct','p99_pct','max_pct','misses','hash'];
const median = xs => {
  const v = [...xs].sort((a,b)=>a-b), n=v.length;
  return n%2?v[(n-1)/2]:(v[n/2-1]+v[n/2])/2;
};
function parse(line, args) {
  const r=line.trim().split(',');
  assert.equal(r.length,names.length,'invalid engine result width');
  assert.deepEqual(r.slice(0,7).map(Number), args.slice(0,7),'unexpected benchmark settings');
  assert.equal(r[7],'1','AVX2 must be active in both builds');
  assert.equal(Number(r[8]),Math.ceil(args[3]*(args[7]/1000)/args[4]),'unexpected block count');
  const times=r.slice(9,13).map(Number);
  assert(times.every(x=>Number.isFinite(x)&&x>=0)&&times[0]>0,'invalid timing');
  assert(times.every((x,i)=>i===0||x>=times[i-1]),'unordered percentiles');
  assert(/^\d+$/.test(r[13])&&Number(r[13])<=Number(r[8]),'invalid miss count');
  assert(/^[0-9a-f]{16}$/.test(r[14]),'invalid hash');
  return r;
}
function summarize(groups,path,requireExact=false) {
  assert.equal(groups.base.length,7); assert.equal(groups.cand.length,7);
  for (const rs of [groups.base,groups.cand])
    assert.equal(new Set(rs.map(r=>r[14])).size,1,'nondeterministic audio within variant');
  const same=groups.base[0][14]===groups.cand[0][14];
  if(requireExact)assert(same,'exact optimization changed audio');
  if(path>=3)assert(same,'non-SVF audio changed');
  const metrics={};
  for(const [key,rs] of Object.entries(groups)) {
    metrics[key]=[9,10,11].map(i=>median(rs.map(r=>Number(r[i]))));
    metrics[key].push(Math.max(...rs.map(r=>Number(r[12]))),
                       rs.reduce((s,r)=>s+Number(r[13]),0));
  }
  return {same, metrics, ratio:metrics.cand[0]/metrics.base[0]};
}
function selfTest() {
  const args=[0,2,1,48000,64,0,0,1000];
  const r=parse('0,2,1,48000,64,0,0,1,750,10,12,13,14,0,0123456789abcdef',args);
  const q=[...r];q[14]='1123456789abcdef';q[9]='9';
  const group={base:Array(7).fill(r),cand:Array(7).fill(q)};
  assert.equal(summarize(group,0).ratio,.9);
  assert.throws(()=>summarize(group,4),/non-SVF/);
  assert.throws(()=>summarize(group,0,true),/exact optimization/);
  assert(summarize({base:Array(7).fill(r),cand:Array(7).fill(r)},0,true).same);
  assert.throws(()=>summarize({base:Array(7).fill(r),cand:[q,...Array(6).fill(r)]},0),/nondeterministic/);
  assert.throws(()=>parse(r.map((v,i)=>i===7?'0':v).join(','),args),/AVX2/);
  assert.throws(()=>parse(r.map((v,i)=>i===10?'1':v).join(','),args),/percentiles/);
  console.log('Parser and hash-policy self-tests passed');
}
function main() {
  if(process.argv[2]==='--self-test'){selfTest();return;}
  const requireExact=process.argv[5]==='--exact';
  assert(process.argv.length===5 || (process.argv.length===6 && requireExact),
    'usage: node svf_midpoint_compare.cjs BASE ON OUT.csv [--exact]');
  const [base,cand,out]=process.argv.slice(2);
  const bins={base:fs.realpathSync(base),cand:fs.realpathSync(cand)};
  const fd=fs.openSync(out,'wx');
  let conditions=0, changed=0, unchanged=0, misses=[0,0];
  const svf=[], others=[];
  try {
    fs.writeSync(fd,['condition','round','build',...names].join(',')+'\n');
    // Preserve the previous 12 conditions in order, then add the other SVF
    // taps and SMR4 LP2. No change to affinity, timing or trial duration.
    for(const path of [0,4,5,1,2,3])for(const voices of [1,6])for(const stress of [0,1]){
      const args=[path,stress?4:2,voices,48000,64,stress,stress,1000];
      const group={base:[],cand:[]};
      for(let rep=0;rep<7;rep++){
        const order=(conditions+rep)%2?['cand','base']:['base','cand'];
        for(const label of order){
          const p=spawnSync(bins[label],args.map(String),{encoding:'utf8'});
          if(p.error||p.status!==0)throw Error('engine trial failed: '+p.status+' '+p.stderr+' '+p.error);
          const r=parse(p.stdout,args); group[label].push(r);
          fs.writeSync(fd,[conditions,rep,label,...r].join(',')+'\n');
        }
      }
      const s=summarize(group,path,requireExact);
      if(s.same)unchanged++;else changed++;
      (path<=2?svf:others).push(s.ratio);
      misses[0]+=s.metrics.base[4];misses[1]+=s.metrics.cand[4];
      console.log('path='+path+' voices='+voices+' stress='+stress+' hash='+ (s.same?'same':'changed')+
        ' median ratio='+s.ratio.toFixed(6)+' deadline% base/candidate '+
        s.metrics.base.map(v=>v.toFixed(3)).join('/')+' '+s.metrics.cand.map(v=>v.toFixed(3)).join('/'));
      conditions++;
    }
  } finally {fs.closeSync(fd);}
  assert.equal(conditions,24);
  if(requireExact)assert.equal(changed,0);
  else assert(changed>0,'experimental SVF never changed audio');
  const geo=xs=>Math.exp(xs.reduce((a,b)=>a+Math.log(b),0)/xs.length);
  console.log('conditions='+conditions+' renders='+(conditions*14)+' same='+unchanged+' changed='+changed);
  console.log('SVF geometric mean median ratio='+geo(svf).toFixed(6)+' worst='+Math.max(...svf).toFixed(6));
  console.log('non-SVF geometric mean median ratio='+geo(others).toFixed(6)+' worst='+Math.max(...others).toFixed(6));
  console.log('deadline misses base/candidate='+misses.join('/'));
}
main();
