// Isolated 8x vs 16x numerical acceptance: no measured physical reference.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';
const root=process.argv[2];if(!root)throw Error('integration directory required');
const csv=(v,n)=>{const [h,...ls]=fs.readFileSync(path.join(root,v,n),'utf8').trim().split(/\r?\n/),keys=h.split(',');return ls.map(l=>Object.fromEntries(l.split(',').map((x,i)=>[keys[i],+x])))};
const write=(n,rows)=>fs.writeFileSync(path.join(root,n),Object.keys(rows[0]).join(',')+'\n'+rows.map(r=>Object.values(r).join(',')).join('\n')+'\n');
const a=csv('baseline','onset.csv'),b=csv('candidate','onset.csv');assert.equal(a.length,98);assert.equal(b.length,98);
const onset=b.map((r,i)=>{const p=a[i];for(const k of ['os','cv','res','damping'])assert.equal(r[k],p[k]);assert.equal(Math.sign(r.measured_per_cycle),Math.sign(p.measured_per_cycle));assert.equal(r.clamp_count,0);return {...r,baseline_measured:p.measured_per_cycle,baseline_pitch:p.pitch_hz,measured_delta:r.measured_per_cycle-p.measured_per_cycle,pitch_cents:1200*Math.log2(r.pitch_hz/p.pitch_hz)}});
write('onset-comparison.csv',onset);
for(const cv of [48,120,192,216,250,254,255]){
 const g=onset.filter(r=>r.cv===cv);const max=k=>Math.max(...g.map(r=>Math.abs(r[k])));
 console.log('ONSET CV'+cv+' '+JSON.stringify({firstGrowingR:Math.min(...g.filter(r=>r.measured_per_cycle>0).map(r=>r.res)),maxGrowthDelta:max('measured_delta'),maxPitchCents:max('pitch_cents')}));
}
const x=csv('baseline','transient.csv'),y=csv('candidate','transient.csv');assert.equal(x.length,126);assert.equal(y.length,126);
const p=fs.readFileSync(path.join(root,'baseline','transient.bin')),q=fs.readFileSync(path.join(root,'candidate','transient.bin'));assert.equal(p.length,q.length);
let offset=0;
const tr=y.map((r,i)=>{
 const s=x[i];for(const k of ['os','mode','drive','stage','frames'])assert.equal(r[k],s[k]);
 let aa=0,bb=0,ab=0,ee=0,absmax=0;
 for(let j=0;j<r.frames;j++){const u=p.readFloatLE(offset),v=q.readFloatLE(offset);offset+=4;assert(Number.isFinite(u)&&Number.isFinite(v));aa+=u*u;bb+=v*v;ab+=u*v;ee+=(u-v)**2;absmax=Math.max(absmax,Math.abs(u-v));}
 return {...r,baseline_rms:s.rms,baseline_peak:s.peak,rms_delta_db:20*Math.log10(Math.max(1e-20,r.rms)/Math.max(1e-20,s.rms)),correlation:aa*bb>0?ab/Math.sqrt(aa*bb):0,relative_rms_error:Math.sqrt(ee/Math.max(aa,1e-30)),absolute_error_max:absmax};
});
assert.equal(offset,p.length);write('transient-comparison.csv',tr);
for(const stage of [0,1,2,3,4,5,6]){
 const g=tr.filter(r=>r.stage===stage&&r.drive!==0);console.log('DRIVEN TRANSIENT STAGE '+stage+' '+JSON.stringify({maxRmsDbDelta:Math.max(...g.map(r=>Math.abs(r.rms_delta_db))),minCorrelation:Math.min(...g.map(r=>r.correlation)),maxRelativeRmsError:Math.max(...g.map(r=>r.relative_rms_error)),maxAbsoluteError:Math.max(...g.map(r=>r.absolute_error_max))}));
}
console.log('PASS 98 matched onset signs and 126 transient comparisons; nonlinear phase drift reported rather than treated as an exact-waveform failure');
if(!fs.existsSync(path.join(root,'candidate','tail-cpu-2.csv')))process.exit(0);
let rows=[],details=[];
for(const v of ['baseline','candidate'])for(let rep=0;rep<3;rep++){
 for(const r of csv(v,'tail-cpu-'+rep+'.csv'))rows.push({variant:v,rep,...r});
 for(const r of csv(v,'tail-details-'+rep+'.csv'))details.push({variant:v,rep,...r});
}
assert.equal(rows.length,48);write('tail-comparison.csv',rows);
for(const v of ['baseline','candidate']){
 const g=rows.filter(r=>r.variant===v),d=details.filter(r=>r.variant===v);
 assert.equal(g.reduce((a,r)=>a+r.misses,0),d.length);
 console.log('TIMING '+v+' '+JSON.stringify({blocks:g.reduce((a,r)=>a+r.blocks,0),misses:d.length,maxMedian:Math.max(...g.map(r=>r.median_pct)),maxP99:Math.max(...g.map(r=>r.p99_pct)),maxWall:Math.max(...g.map(r=>r.max_pct)),overruns:d}));
}
if(details.length)write('tail-overrun-comparison.csv',details);
console.log('PASS paired targeted callback repetitions; wall-time and thread-cycle observations, not realtime guarantee');
