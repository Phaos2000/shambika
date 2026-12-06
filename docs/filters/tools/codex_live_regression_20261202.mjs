// Compare regenerated production measurements with the independently archived baseline.
// No hardware acceptance claim. SRC response targets reflect the revised digital converter.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const [archive,live]=process.argv.slice(2);if(!archive||!live)throw Error('Supply archive and fresh render directories');
function csv(d,n){
 const [h,...lines]=fs.readFileSync(path.join(d,n),'utf8').trim().split(/\r?\n/),keys=h.split(',');
 return lines.map(l=>Object.fromEntries(l.split(',').map((v,i)=>[keys[i],v===''?null:Number.isNaN(+v)?v:+v])));
}
const cards=['svf-lp','svf-bp','svf-hp','smr12','smr24'], modes=[2,4], hosts=[44100,48000,96000], native=20000000/510;
const group=rows=>{const m=new Map;for(const r of rows){const k=[r.card,r.input,r.cv,r.res,r.os,r.stage,r.rate].join('/');if(!m.has(k))m.set(k,[]);m.get(k).push(r)}return m};
const a=group(csv(archive,'spectra.csv')),b=group(csv(live,'spectra.csv'));
const close=(x,y,t)=>assert(Number.isFinite(x)&&Number.isFinite(y)&&Math.abs(x-y)<=t,x+' vs '+y+' +/- '+t);
const fold=(f,s)=>Math.abs(f-Math.round(f/s)*s);
const peak=(g,f,w=7)=>g?.filter(p=>Math.abs(p.hz-f)<=w).sort((x,y)=>y.dbfs-x.dbfs)[0];
const strongest=(g,l,h)=>g?.filter(p=>p.hz>=l&&p.hz<h).sort((x,y)=>y.dbfs-x.dbfs)[0];
const get=(m,c,input,cv,res,os,stage,rate)=>{
 const prefix=[c,input,cv,res,os,stage].join('/')+'/';
 for(const [k,v] of m)if(k.startsWith(prefix)&&(rate===undefined||Math.abs(v[0].rate-rate)<0.001))return v;
};
let n=0;
function test(name,fn){fn();console.log('PASS '+name);++n}
test('native source bytes bit-identical',()=>{
 for(const name of ['held.u8','saw.u8','fm.u8','silent.u8'])assert(fs.readFileSync(path.join(archive,name)).equals(fs.readFileSync(path.join(live,name))),name);
});
test('all archived pre-SRC spectra identical',()=>{
 let count=0;
 for(const [k,v] of a){if(!['stimulus','reference','raw','naive','internal'].includes(v[0].stage))continue;
  const w=b.get(k);assert(w,k);assert.deepEqual(w,v,k);++count;
 }console.log('Identical spectral groups: '+count);
});
test('70 production isolated cases retain exact instrumented equivalence',()=>{
 const x=csv(live,'core-check.csv');assert.equal(x.length,70);assert(x.every(r=>r.max_abs_difference===0));assert.deepEqual(x,csv(archive,'core-check.csv'));
});
test('90 live engine renders: same MIDI/CV/VCA bytes and voice ownership',()=>{
 const x=csv(live,'engine-controls.csv'),y=csv(archive,'engine-controls.csv');assert.equal(x.length,90);
 const clean=r=>{const {mono_engine_seconds,...z}=r;return z};assert.deepEqual(x.map(clean),y.map(clean));assert(x.every(r=>r.active_voices===1));
});
const old=csv(archive,'converter-tones.csv'),fresh=csv(live,'converter-tones.csv');
test('87 converter projections match frequency/mode matrix',()=>{
 assert.equal(fresh.length,87);assert.equal(old.length,fresh.length);
 for(let i=0;i<fresh.length;i++){const x=fresh[i],y=old[i];for(const k of ['os','internal_rate','host','input_hz','fold_hz'])close(x[k],y[k],0.001);
 close(x.fold_hz,fold(x.input_hz,x.host),0.001);assert(Number.isFinite(x.line_dbfs));}
});
for(const os of modes)for(const host of hosts)test('revised converter '+os+'x/'+host,()=>{
 const rows=fresh.filter(r=>r.os===os&&r.host===host);
 for(const r of rows){if(r.input_hz<=20000)assert(Math.abs(r.line_dbfs)<=0.1,JSON.stringify(r));
 if(r.input_hz>host/2)assert(r.line_dbfs<=-80,JSON.stringify(r));}
});
console.log('SRC frequency projections (old -> new dBFS)');
for(const r of fresh.filter(r=>[19500,22500,25000,31647,49000].includes(r.input_hz))){
 const p=old.find(x=>x.os===r.os&&x.host===r.host&&x.input_hz===r.input_hz);
 console.log(r.os+'x '+r.host+' '+r.input_hz+'Hz: '+p.line_dbfs.toFixed(2)+' -> '+r.line_dbfs.toFixed(2));
}
const spot=group(csv(live,'spot-spectra.csv')),checks=csv(live,'spot-check.csv');
test('800 exhaustive production cutoff cases, exact instrumented core',()=>{
 assert.equal(checks.length,800);
 const keys=new Set;
 for(const r of checks){assert.equal(r.max_abs_difference,0);close(r.core_rate,8*native,0.001);keys.add([r.card,r.input,r.cv,r.os].join('/'))}
 assert.equal(keys.size,800);
 for(const c of cards)for(const input of ['dc128','dc124'])for(let cv=216;cv<=255;cv++)for(const os of modes)assert(keys.has([c,input,cv,os].join('/')));
});
const sweep=[];
for(const c of cards)for(const os of modes)test('complete cutoff sweep '+c+' '+os+'x',()=>{
 for(const input of ['dc128','dc124'])for(let cv=216;cv<=255;cv++){
  const raw=get(spot,c,input,cv,252,os,'raw',8*native),internal=get(spot,c,input,cv,252,os,'internal',os*native);
  assert(raw?.length&&internal?.length);
  const carrier=strongest(raw,100,50000);assert(carrier);
  for(const host of hosts){
   const g=get(spot,c,input,cv,252,os,'host',host);
   assert(g?.length&&g.every(p=>Number.isFinite(p.dbfs)&&p.hz<=host/2+2));
   const h=fold(carrier.hz,host),p=peak(g,h),base=peak(internal,h),parent=peak(internal,carrier.hz);
   sweep.push({card:c,input,cv,os,host,carrier_hz:carrier.hz,carrier_raw_dbfs:carrier.dbfs,fold_hz:h,host_dbfs:p?.dbfs??null,pre_src_same_hz_dbfs:base?.dbfs??null,pre_src_carrier_dbfs:parent?.dbfs??null});
  }
 }
});
fs.writeFileSync(path.join(live,'sweep-carrier-summary.csv'),Object.keys(sweep[0]).join(',')+'\n'+sweep.map(x=>Object.values(x).join(',')).join('\n')+'\n');
console.log('Host output comparison at documented SMR4 stress examples (unmatched peak = not retained, NOT zero)');
for(const os of modes)for(const [c,input,cv,host,h] of [['smr12','held',255,44100,21394.12],['smr24','held',255,44100,21394.12],['smr12','engine-silent',254,48000,23861.49]]){
 const stage=input.startsWith('engine')?'engine':'host',x=get(a,c,input,cv,252,os,stage,host),y=get(b,c,input,cv,252,os,stage,host);
 console.log(c+' '+input+' '+os+'x/'+host+' '+h+'Hz '+JSON.stringify({old:peak(x,h)?.dbfs??null,new:peak(y,h)?.dbfs??null}));
}
for(const os of modes)test('SMR4 full-engine 48k reflection suppressed, 96k carrier preserved '+os+'x',()=>{
 const before=peak(get(a,'smr12','engine-silent',254,252,os,'engine',48000),23861.49);
 const after=peak(get(b,'smr12','engine-silent',254,252,os,'engine',48000),23861.49);
 assert(before&&after);assert(after.dbfs<=-100&&before.dbfs-after.dbfs>=40);
 const upstream=peak(get(a,'smr12','engine-silent',254,252,os,'engine',96000),24138.51);
 const current=peak(get(b,'smr12','engine-silent',254,252,os,'engine',96000),24138.51);
 assert(upstream&&current);close(current.hz,upstream.hz,5);close(current.dbfs,upstream.dbfs,0.5);
 console.log('96k carrier old/new: '+upstream.dbfs.toFixed(2)+' / '+current.dbfs.toFixed(2)+' dBFS');
});
console.log('RESULT '+n+' PASS; 800 production core cases and '+sweep.length+' host sweep spectra. No analog hardware certification.');
