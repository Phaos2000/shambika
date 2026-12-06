// Full-engine candidate comparison, no physical accuracy claim.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';
const root=process.argv[2];if(!root)throw Error('integration evidence directory required');
const read=(variant,name)=>fs.readFileSync(path.join(root,variant,name));
const a=read('baseline','integration-audio.bin'),b=read('candidate','integration-audio.bin');
const N=4096,channels=14,stages=7,cases=18,frames=N*stages*cases;
assert.equal(a.length,frames*channels*4);assert.equal(b.length,a.length);
assert(read('baseline','integration-controls.csv').equals(read('candidate','integration-controls.csv')),'digital controls or latency changed');
const idx=(caseId,stage,i,c)=>(((caseId*stages+stage)*N+i)*channels+c)*4;
let caseId=0,exact=0,nonexact=0,compared=0;const wave=[];
for(const host of [44100,48000,96000])for(const os of [2,4])for(const layout of [0,1,2]){
 for(let stage=0;stage<stages;stage++)for(let v=0;v<6;v++){
  // Unchanged SMR voices, including the post-switch newly assigned SMR after
  // reinit in stage 4. The switched SVF->SMR voice's old SRC history can
  // survive briefly at stage 3; do not assert it there.
  const orig=layout===0?0:layout===1?2:v%2?2:0;
  const current=stage>=3&&v===0?2:stage>=3&&v===1?0:orig;
  const expect=current===2&&(orig===2||stage>=4);
  let same=true;
  for(let j=0;j<N;j++)for(let c=2+2*v;c<4+2*v;c++){
   const k=idx(caseId,stage,j,c);if(a.readUInt32LE(k)!==b.readUInt32LE(k))same=false;
   if(expect){assert.equal(a.readUInt32LE(k),b.readUInt32LE(k),JSON.stringify({host,os,layout,stage,v,j,c}));compared++;}
  }
  if(same)exact++;else nonexact++;
  if(stage===0&&current===0){
   const c=2+2*v;let best=null;
   // Compare steady tail with small integer lag, do not fit gain.
   for(let lag=-16;lag<=16;lag++){
    let aa=0,bb=0,ab=0,err=0;
    for(let j=2048+16;j<N-16;j++){
     const x=a.readFloatLE(idx(caseId,stage,j,c)),y=b.readFloatLE(idx(caseId,stage,j+lag,c));
     aa+=x*x;bb+=y*y;ab+=x*y;err+=(x-y)**2;
    }
    const r={host,os,layout,voice:v,lag,correlation:ab/Math.sqrt(aa*bb),relative_rms_error:Math.sqrt(err/aa),rms_db_delta:10*Math.log10(bb/aa)};
    if(!best||r.relative_rms_error<best.relative_rms_error)best=r;
   }
   wave.push(best);
  }
 }
 caseId++;
}
assert.equal(caseId,18);assert(nonexact>0);
const write=(n,rows)=>fs.writeFileSync(path.join(root,n),Object.keys(rows[0]).join(',')+'\n'+rows.map(r=>Object.values(r).join(',')).join('\n')+'\n');
write('steady-wave-comparison.csv',wave);
console.log('PASS exact engine controls/latency; '+compared+' expected SMR4 direct-output sample comparisons; '+exact+' identical voice/stages, '+nonexact+' changed');
console.log('SVF steady-state waveform comparison '+JSON.stringify({cases:wave.length,minCorrelation:Math.min(...wave.map(x=>x.correlation)),maxRelativeRmsError:Math.max(...wave.map(x=>x.relative_rms_error)),maxRmsDbDelta:Math.max(...wave.map(x=>Math.abs(x.rms_db_delta))),lags:[...new Set(wave.map(x=>x.lag))]}));
const csv=(v,n)=>{const [h,...ls]=read(v,n).toString().trim().split(/\r?\n/),keys=h.split(',');return ls.map(l=>Object.fromEntries(l.split(',').map((x,i)=>[keys[i],+x])))};
const cpuA=csv('baseline','integration-cpu.csv'),cpuB=csv('candidate','integration-cpu.csv');
assert.equal(cpuA.length,72);assert.equal(cpuB.length,72);
const cpu=cpuB.map((r,i)=>{const p=cpuA[i];for(const k of ['host','os','layout','direct','stress','blocks'])assert.equal(r[k],p[k]);return {...r,baseline_median:p.median_pct,baseline_p99:p.p99_pct,baseline_misses:p.misses,ratio:r.median_pct/p.median_pct}});
write('cpu-comparison.csv',cpu);
for(const layout of [0,1,2]){
 const g=cpu.filter(x=>x.layout===layout);
 console.log('CPU layout '+layout+' '+JSON.stringify({cases:g.length,baselineMaxMedian:Math.max(...g.map(x=>x.baseline_median)),candidateMaxMedian:Math.max(...g.map(x=>x.median_pct)),medianRatio: g.map(x=>x.ratio).sort((a,b)=>a-b)[12],maxP99:Math.max(...g.map(x=>x.p99_pct)),misses:g.reduce((a,x)=>a+x.misses,0),baselineMisses:g.reduce((a,x)=>a+x.baseline_misses,0)}));
}
console.log('PASS full engine numerical and routing comparison; timing descriptive only');
