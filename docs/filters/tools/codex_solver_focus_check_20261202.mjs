// Focused rate-convergence check for the SVF stress bytes. Independent of SRC.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const dir=process.argv[2];if(!dir)throw Error('evidence directory required');
const [h,...lines]=fs.readFileSync(path.join(dir,'spot-spectra.csv'),'utf8').trim().split(/\r?\n/),keys=h.split(',');
const rows=lines.map(l=>Object.fromEntries(l.split(',').map((v,i)=>[keys[i],Number.isNaN(+v)?v:+v])));
const n=20000000/510,fold=(f,s)=>Math.abs(f-Math.round(f/s)*s);
const strongest=(g,l,h)=>g.filter(x=>x.hz>=l&&x.hz<h).sort((a,b)=>b.dbfs-a.dbfs)[0];
const peak=(g,h,w=7)=>strongest(g,h-w,h+w);
const result=[];
for(const c of ['svf-lp','svf-bp','svf-hp'])for(const [cv,order] of [[250,19],[254,17],[255,15]]){
 const g=os=>rows.filter(r=>r.card===c&&r.input==='dc128'&&r.cv===cv&&r.res===252&&r.os===os&&r.stage==='reference');
 const base=g(8),carrier=strongest(base,15000,22000),f=fold(order*carrier.hz,8*n),p=peak(base,f);
 assert(p&&p.dbfs>-65&&Math.abs(p.hz-f)<1);
 const entries=[];
 for(const os of [8,16,32,64]){
  const s=g(os),cc=strongest(s,15000,22000),old=peak(s,f);
  assert(cc);
  const newTarget=fold(order*cc.hz,os*n);
  // Only call it a fold if the parent harmonic exceeds this rate's Nyquist.
  const folded=order*cc.hz>os*n/2,at=folded?peak(s,newTarget):null;
  const row={card:c,cv,order,os,carrier_hz:cc.hz,carrier_dbfs:cc.dbfs,old_fold_hz:f,old_fold_dbfs:old?.dbfs??null,order_is_folded:folded?1:0,current_order_frequency:newTarget,current_fold_dbfs:at?.dbfs??null};
  result.push(row);entries.push(row);
 }
 for(const e of entries.slice(1))assert(e.old_fold_dbfs===null||e.old_fold_dbfs<p.dbfs-20,JSON.stringify(e));
 console.log(c+' CV'+cv+' H'+order+' '+JSON.stringify(entries));
}
assert.equal(result.length,36);
fs.writeFileSync(path.join(dir,'solver-focus-summary.csv'),Object.keys(result[0]).join(',')+'\n'+result.map(r=>Object.values(r).join(',')).join('\n')+'\n');
console.log('PASS 9 targeted cases, 36 rate/card/cutoff reference groups; old fold absent or at least 20 dB lower in retained peaks');
