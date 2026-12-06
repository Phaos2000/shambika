// Order-tracked numerical fold candidates in the existing live production sweep.
// A frequency match alone is not proof of attribution. Rate-shift reference
// checks below separately reproduce the known isolated CV255 numerical fold.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const [dir,out]=process.argv.slice(2);if(!dir||!out)throw Error('live evidence and output directory required');
const n=20000000/510;
function load(name){const [h,...lines]=fs.readFileSync(path.join(dir,name),'utf8').trim().split(/\r?\n/),keys=h.split(',');return lines.map(l=>Object.fromEntries(l.split(',').map((v,i)=>[keys[i],Number.isNaN(+v)?v:+v])))}
const fold=(f,s)=>Math.abs(f-Math.round(f/s)*s);
function group(rows){const m=new Map;for(const r of rows){const k=[r.card,r.input,r.cv,r.res,r.os,r.stage,r.rate].join('/');if(!m.has(k))m.set(k,[]);m.get(k).push(r)}return m}
const strong=(g,lo,hi)=>g.filter(x=>x.hz>=lo&&x.hz<hi).sort((a,b)=>b.dbfs-a.dbfs)[0];
const peak=(g,h,w=7)=>strong(g,h-w,h+w);
const candidates=[],carriers=[];
for(const g of group(load('spot-spectra.csv').filter(r=>r.card.startsWith('svf-')&&r.stage==='raw')).values()){
 const {card,input,cv,os,rate}=g[0];const c=strong(g,100,32000);assert(c);
 carriers.push({card,input,cv,os,hz:c.hz,dbfs:c.dbfs});
 for(let order=3;order<=63;order+=2){
  if(order*c.hz<=rate/2)continue;
  const target=fold(order*c.hz,rate);if(target<100||target>=19000)continue;
  if(Math.abs(target-c.hz)<40)continue;
  // Exclude near coincidences with genuine in-band harmonics.
  if([2,3,4,5,6,7,8,9].some(h=>Math.abs(target-h*c.hz)<40))continue;
  const p=peak(g,target);if(!p||p.dbfs<-110)continue;
  candidates.push({card,input,cv,os,carrier_hz:c.hz,order,expected_hz:target,measured_hz:p.hz,dbfs:p.dbfs,dbc:p.dbfs-c.dbfs});
 }
}
assert.equal(carriers.length,480);
function write(name,rows){assert(rows.length);fs.writeFileSync(path.join(out,name),Object.keys(rows[0]).join(',')+'\n'+rows.map(x=>Object.values(x).join(',')).join('\n')+'\n')}
write('svf-fold-candidates.csv',candidates);write('svf-carriers.csv',carriers);
console.log('480 raw SVF spectra; frequency-coincident candidates, not independent attribution: '+candidates.length);
for(const card of ['svf-lp','svf-bp','svf-hp']){
 const rows=candidates.filter(r=>r.card===card&&r.os===2).sort((a,b)=>b.dbfs-a.dbfs);
 console.log(card+' strongest 5 '+JSON.stringify(rows.slice(0,5)));
}
const base=load('spectra.csv');
const rates=[];
for(const os of [8,16,32,64]){
 const g=base.filter(r=>r.card==='svf-lp'&&r.input==='silent'&&r.cv===255&&r.res===252&&r.os===os&&r.stage==='reference');
 const c=strong(g,19000,22000),p=strong(g,100,19000),old=peak(g,13551.588);
 assert(c&&p);rates.push({os,carrier_hz:c.hz,carrier_dbfs:c.dbfs,strongest_low_hz:p.hz,strongest_low_dbfs:p.dbfs,old_fold_dbfs:old?.dbfs??null});
}
write('svf-rate-convergence.csv',rates);
console.log('Fixed CV255/R252 reference rate convergence '+JSON.stringify(rates));
assert(rates[0].strongest_low_dbfs>-55&&rates[0].strongest_low_dbfs<-51);
assert(rates[1].strongest_low_dbfs<-78&&rates[2].strongest_low_dbfs<-99&&rates[3].strongest_low_dbfs<-115);
const cents=1200*Math.log2(rates[3].carrier_hz/rates[0].carrier_hz);
console.log('8x->64x carrier shift '+cents.toFixed(3)+' cents, '+(rates[3].carrier_dbfs-rates[0].carrier_dbfs).toFixed(3)+' dB, strongest low line change '+(rates[3].strongest_low_dbfs-rates[0].strongest_low_dbfs).toFixed(3)+' dB');
console.log('PASS order-tracked survey and known fold convergence; no production change');
