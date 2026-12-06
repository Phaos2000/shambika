// Fixed-rate solver candidate comparison: numerical convergence, not physical calibration.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';
const d=process.argv[2];if(!d)throw Error('candidate evidence directory required');
const read=n=>{const [h,...ls]=fs.readFileSync(path.join(d,n),'utf8').trim().split(/\r?\n/),keys=h.split(',');return ls.map(l=>Object.fromEntries(l.split(',').map((v,i)=>[keys[i],Number.isNaN(+v)?v:+v])))};
const a=read('candidate-spectra.csv'),checks=read('candidate-checks.csv'),cpu=read('candidate-cpu.csv'),n=20000000/510;
assert.equal(checks.length,216);assert.equal(cpu.length,24);assert(checks.every(r=>r.max_abs_difference===0));assert(cpu.every(r=>r.modulated_batch_error===0&&r.energy>0));
const map=new Map;
for(const r of a){const k=[r.card,r.input,r.cv,r.res,r.os,r.stage,r.rate].join('/');if(!map.has(k))map.set(k,[]);map.get(k).push(r)}
const get=(c,input,cv,res,os,core,stage,rate)=>{const prefix=[c,input,cv,res,os,core+'-'+stage].join('/')+'/';for(const [k,v] of map)if(k.startsWith(prefix)&&(rate===undefined||Math.abs(v[0].rate-rate)<.001))return v;throw Error('missing '+prefix+' '+rate)};
const strongest=(g,lo,hi)=>g.filter(x=>x.hz>=lo&&x.hz<hi).sort((a,b)=>b.dbfs-a.dbfs)[0];
const peak=(g,h,w=7)=>strongest(g,h-w,h+w);
const cents=(a,b)=>1200*Math.log2(a/b),fold=(f,s)=>Math.abs(f-Math.round(f/s)*s);
const result=[],driven=[];
for(const c of ['svf-lp','svf-bp','svf-hp'])for(const os of [2,4]){
 for(const [cv,order] of [[250,19],[254,17],[255,15]]){
  const ref=strongest(get(c,'silent',cv,252,os,64,'raw'),15000,22000);
  const base=strongest(get(c,'silent',cv,252,os,8,'raw'),15000,22000);
  const target=fold(base.hz*order,8*n);
  for(const core of [8,16,32,64]){
   const raw=get(c,'silent',cv,252,os,core,'raw'),p=strongest(raw,15000,22000);
   // Exclude the carrier and its immediate skirt from low-band comparison.
   const low=raw.filter(x=>x.hz>=100&&x.hz<19000&&Math.abs(x.hz-p.hz)>100).sort((a,b)=>b.dbfs-a.dbfs)[0];
   const old=peak(raw,target);
   const row={card:c,os,cv,core,carrier_hz:p.hz,carrier_dbfs:p.dbfs,cents_vs_64:cents(p.hz,ref.hz),db_vs_64:p.dbfs-ref.dbfs,cents_vs_8:cents(p.hz,base.hz),db_vs_8:p.dbfs-base.dbfs,old_fold_hz:target,old_fold_dbfs:old?.dbfs??null,other_low_peak_hz:low?.hz??null,other_low_peak_dbfs:low?.dbfs??null};
   result.push(row);
  }
 }
 for(const input of ['weakTone','held','saw'])for(const [cv,res] of [[168,128],[254,252]])for(const host of [44100,48000,96000]){
  const base=get(c,input,cv,res,os,8,'host',host),ref=get(c,input,cv,res,os,64,'host',host),freq=base[0].target;
  const bp=peak(base,freq,15),rp=peak(ref,freq,15);assert(bp&&rp);
  for(const core of [8,16,32,64]){
   const g=get(c,input,cv,res,os,core,'host',host),p=peak(g,freq,15);assert(p);
   driven.push({card:c,input,cv,res,os,host,core,carrier_hz:p.hz,carrier_dbfs:p.dbfs,carrier_db_vs_8:p.dbfs-bp.dbfs,carrier_db_vs_64:p.dbfs-rp.dbfs,rms_db_vs_8:20*Math.log10(g[0].rms/base[0].rms),rms_db_vs_64:20*Math.log10(g[0].rms/ref[0].rms)});
  }
 }
}
const write=(name,rows)=>fs.writeFileSync(path.join(d,name),Object.keys(rows[0]).join(',')+'\n'+rows.map(r=>Object.values(r).join(',')).join('\n')+'\n');
write('candidate-free-summary.csv',result);write('candidate-driven-summary.csv',driven);
const max=(arr,k)=>Math.max(...arr.map(r=>Math.abs(r[k])));
for(const core of [8,16,32,64]){
 const r=result.filter(x=>x.core===core),normal=driven.filter(x=>x.core===core&&x.cv===168),stress=driven.filter(x=>x.core===core&&x.cv===254);
 console.log('CORE '+core+' '+JSON.stringify({free_max_cents_vs_8:max(r,'cents_vs_8'),free_max_db_vs_8:max(r,'db_vs_8'),free_max_cents_vs_64:max(r,'cents_vs_64'),free_max_db_vs_64:max(r,'db_vs_64'),old_fold_retained:r.filter(x=>x.old_fold_dbfs!==null).length,old_fold_max_dbfs:Math.max(-300,...r.filter(x=>x.old_fold_dbfs!==null).map(x=>x.old_fold_dbfs)),normal_max_carrier_db_vs_8:max(normal,'carrier_db_vs_8'),normal_max_rms_db_vs_8:max(normal,'rms_db_vs_8'),stress_max_carrier_db_vs_8:max(stress,'carrier_db_vs_8'),stress_max_rms_db_vs_8:max(stress,'rms_db_vs_8')}));
}
for(const os of [2,4])for(const stress of [0,1])for(const voices of [1,6]){
 const g=cpu.filter(r=>r.os===os&&r.stress===stress&&r.voices===voices);
 const base=g.find(r=>r.core===8);console.log('CPU '+os+'x stress='+stress+' voices='+voices+' '+JSON.stringify(g.map(r=>({core:r.core,median_pct:r.median_pct,relative:r.median_pct/base.median_pct}))));
}
console.log('PASS candidate matrix and exact scalar/batch modulation checks; report measured tradeoffs, not production acceptance');
