// Match low-frequency spectral fingerprints in the same-sequence recordings.
// This is not a measurement of filter transfer: CV automation is unknown.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';
const out=process.argv[2];if(!out)throw Error('analysis directory required');
const lines=fs.readFileSync(path.join(out,'active-frames.csv'),'utf8').trim().split(/\r?\n/),keys=lines.shift().split(',');
const rows=lines.map(l=>Object.fromEntries(l.split(',').map((s,i)=>[keys[i],i===0?s:s===''?null:+s])));
const all=fs.readFileSync(path.join(out,'spectral-peaks.jsonl'),'utf8').trim().split(/\r?\n/).map(JSON.parse);
const map=new Map(rows.map(r=>[r.file+'/'+r.time,r]));
function fingerprint(x){return x.peaks.filter(p=>p[0]>=60&&p[0]<=2500).slice(0,9);}
function match(a,b){
 const x=fingerprint(a),y=fingerprint(b),used=new Set();let matches=0,err=0;
 for(const [f] of x){let best=-1,d=Infinity;for(let i=0;i<y.length;i++)if(!used.has(i)){let e=Math.abs(y[i][0]-f);if(e<=Math.max(7,f*.009)&&e<d){best=i;d=e}}if(best>=0){used.add(best);matches++;err+=d/f}}
 return {matches,score:matches/Math.max(1,Math.max(x.length,y.length)),meanError:err/Math.max(1,matches)};
}
assert.equal(match({peaks:[[110,-20],[220,-24],[440,-30]]},{peaks:[[110.3,-30],[220.2,-20],[440.5,-18]]}).matches,3);
assert.equal(match({peaks:[[110,-20],[220,-24],[440,-30]]},{peaks:[[150,-30],[300,-20],[600,-18]]}).matches,0);
const ref='af-486026-smr24.mp3',g=all.filter(x=>x.file===ref);
const result=[];
const median=a=>{const b=a.slice().sort((x,y)=>x-y);return b[Math.floor(b.length/2)]};
for(const file of [...new Set(all.filter(r=>r.file.match(/af-48602[34578]-/)).map(r=>r.file))]){
 const b=all.filter(x=>x.file===file);let pairs=[];
 for(const a of g){
  let best=null;
  for(const z of b){if(Math.abs(a.time-z.time)>.30)continue;const m=match(a,z);if(m.matches<3||m.score<.40)continue;const score=m.score-.18*Math.abs(a.time-z.time)-m.meanError;
   if(!best||score>best.score)best={z,m,score};}
  if(!best)continue;
  // Keep the highest-scoring pair per target frame (not a full mutual-best or global alignment).
  const prev=pairs.findIndex(r=>r.b.time===best.z.time);const row={a,b:best.z,m:best.m,score:best.score};
  if(prev>=0){if(pairs[prev].score<best.score)pairs[prev]=row;}else pairs.push(row);
 }
 for(const pair of pairs){
  const a=map.get(ref+'/'+pair.a.time),b=map.get(file+'/'+pair.b.time);assert(a&&b);
  // compare octave-band ratios relative to 100-500 Hz energy, independent of overall normalization
  const pwr=(r,k)=>10**(r['b'+k]/10);
  const low=r=>pwr(r,100)+pwr(r,250);
  const ratio=(r,k)=>10*Math.log10(Math.max(1e-30,pwr(r,k)/low(r)));
  const r={file,reference:ref,reference_s:a.time,target_s:b.time,frequency_matches:pair.m.matches,score:pair.m.score,centroid_ref:a.centroid,centroid_target:b.centroid};
  for(const k of [500,1000,2000,4000,8000])r['relative_band_'+k+'_delta_db']=ratio(b,k)-ratio(a,k);
  result.push(r);
 }
 const p=result.filter(x=>x.file===file);
 console.log(file+' '+JSON.stringify({pairs:p.length,medianSharedPeaks:median(p.map(r=>r.frequency_matches)),medianAbsTimeShift:median(p.map(r=>Math.abs(r.reference_s-r.target_s))),medianCentroidRatio:median(p.map(r=>r.centroid_target/r.centroid_ref)),medianRelativeBandDeltaDb:Object.fromEntries([500,1000,2000,4000,8000].map(k=>[k,median(p.map(r=>r['relative_band_'+k+'_delta_db']))]))}));
}
const rm=all.filter(x=>x.file==='rmmedia-smr4.mp3'),stable=[];
function comb(x){
 const p=x.peaks.filter(z=>z[0]>=30&&z[0]<5000),q=p.filter(z=>z[0]>=45&&z[0]<300),pow=z=>10**(z[1]/10);
 let best=null;for(const [f,level] of q){
  const hits=[];let power=0;for(const z of p){let n=Math.round(z[0]/f);if(n>=1&&n<=20&&Math.abs(z[0]-f*n)<=Math.max(7,.009*f*n)){hits.push({n,hz:z[0],db:z[1]});power+=pow(z)}}
  const unique=new Set(hits.map(h=>h.n)),total=p.reduce((a,z)=>a+pow(z),0),score=power/total;
  if(unique.size<4||!unique.has(1)||!unique.has(2)||!unique.has(4)||score<.90)continue;
  if(!best||score>best.score)best={f,score,level,hits};
 }
 return best;
}
for(let i=1;i<rm.length-1;i++){
 const p=comb(rm[i]),a=comb(rm[i-1]),b=comb(rm[i+1]);if(!p||!a||!b)continue;
 if(rm[i+1].time-rm[i-1].time>.18||Math.abs(a.f-p.f)>Math.max(2,p.f*.009)||Math.abs(b.f-p.f)>Math.max(2,p.f*.009))continue;
 const byN=new Map();for(const h of p.hits)if(!byN.has(h.n)||byN.get(h.n).db<h.db)byN.set(h.n,h);
 const r={time:rm[i].time,f0:p.f,combPower:p.score,matchedHarmonics:byN.size,centroid:map.get(rm[i].file+'/'+rm[i].time).centroid};
 for(const n of [1,2,3,4,5,6,7,8,12])r['h'+n+'_dbc']=byN.has(n)?byN.get(n).db-p.level:null;
 stable.push(r);
}
function write(name,a){if(!a.length)return;const k=Object.keys(a[0]);fs.writeFileSync(path.join(out,name),k.join(',')+'\n'+a.map(x=>k.map(y=>x[y]??'').join(',')).join('\n')+'\n')}
write('same_sequence_matched_windows.csv',result);write('original_smr4_stable_comb_windows.csv',stable);
console.log('PASS fingerprint synthetic controls; '+result.length+' matched windows across filter comparisons; '+stable.length+' conservative original SMR4 stationary comb windows');
if(stable.length)console.log('ORIGINAL SMR4 '+JSON.stringify({f0Min:Math.min(...stable.map(x=>x.f0)),f0Max:Math.max(...stable.map(x=>x.f0)),medianCombPower:median(stable.map(x=>x.combPower)),medianH4dBc:median(stable.map(x=>x.h4_dbc)),medianH2dBc:median(stable.map(x=>x.h2_dbc)),medianH8dBc:median(stable.filter(x=>x.h8_dbc!==null).map(x=>x.h8_dbc))}));
