// Stage-separated regression gate for CODEX_FILTER_ACCURACY_REVIEW.md.
// Numerical/model baseline only, NOT calibrated hardware acceptance.
// Usage: node this-file.mjs <directory containing freshly generated review CSVs>
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const dir=process.argv[2]; if(!dir) throw Error('Supply review evidence directory');
const csv=name=>{
  const [header,...lines]=fs.readFileSync(path.join(dir,name),'utf8').trim().split(/\r?\n/);
  const keys=header.split(',');
  return lines.map(line=>Object.fromEntries(line.split(',').map((v,i)=>[keys[i],v===''?null:Number.isNaN(Number(v))?v:Number(v)])));
};
const native=20000000/510, hosts=[44100,48000,96000], modes=[2,4];
const cards=['svf-lp','svf-bp','svf-hp','smr12','smr24'];
let passed=0, failed=0;
function test(name,fn){try{fn();passed++;console.log('PASS '+name)}catch(e){failed++;console.error('FAIL '+name+': '+e.message)}}
function close(a,b,t){assert(Number.isFinite(a)&&Math.abs(a-b)<=t, a+' versus '+b+' +/- '+t)}
function group(rows){
  const m=new Map();
  for(const r of rows){
    const k=[r.card,r.input,r.cv,r.res,r.os,r.stage,['host','engine'].includes(r.stage)?r.rate:0].join('/');
    if(!m.has(k))m.set(k,[]);m.get(k).push(r);
  }
  return (...args)=>m.get((args.length===6?[...args,0]:args).join('/'))??[];
}
const main=group(csv('spectra.csv')),spot=group(csv('spot-spectra.csv'));
const peak=(r,h,w=7)=>r.filter(x=>Math.abs(x.hz-h)<=w).sort((a,b)=>b.dbfs-a.dbfs)[0];
const strongest=(r,lo,hi)=>r.filter(x=>x.hz>=lo&&x.hz<hi).sort((a,b)=>b.dbfs-a.dbfs)[0];
const fold=(f,s)=>Math.abs(f-Math.round(f/s)*s);
function line(rows,h,db,t=2,w=7){const p=peak(rows,h,w);assert(p,'missing '+h+' Hz');close(p.dbfs,db,t);return p}
function weaker(rows,h,ceiling,w=7){const p=peak(rows,h,w);assert(!p||p.dbfs<=ceiling,'unexpected retained line '+JSON.stringify(p))}
function coverage(rows,rate){assert(rows.length>0,'missing stage');assert(rows.every(p=>Number.isFinite(p.dbfs)&&p.hz>0&&p.hz<=rate/2+2&&Number.isFinite(p.rms)),'invalid spectrum')}
test('stock saw reflected harmonic and carrier (not a filter defect)',()=>{
  const s=main('input','saw',0,0,64,'stimulus');
  const c=line(s,3950.83,-0.58,0.5);line(s,fold(c.hz*7,native),-47.36,2);line(s,fold(c.hz*5,native),-48.65,2);
});
test('stock FM carrier and DAC hold image',()=>{
  const s=main('input','fm',0,0,64,'stimulus');
  const c=line(s,3950.83,-0.31,0.5);line(s,native-c.hz,-19.32,1);
});
test('continuous vs zero-order hold input image',()=>{
  const f=1930*native/10000,h=native-f;
  line(main('input','zoh',0,0,64,'stimulus'),h,-14.05,1);
  weaker(main('input','sine',0,0,64,'stimulus'),h,-70);
});
for(const [c,cv,res,a,b] of [['svf-lp',255,252,-34,-42.34],['svf-hp',255,252,-32.45,-42.97],['smr12',168,128,-59.16,-34.10],['smr24',168,128,-95.22,-37.25]]){
  test(c+' unquantized held-drive nonlinear products vs continuous control',()=>{
    const z=main(c,'zoh',cv,res,64,'reference'),s=main(c,'sine',cv,res,64,'reference');
    line(z,16509.8,a,2);line(z,1372.55,b,2);
    weaker(s,16509.8,a-20);weaker(s,1372.55,b-20);
  });
}
for(const os of modes){
  test('SVF 8x solver alias, production '+os+'x output',()=>{
    const r=main('svf-lp','silent',255,252,os,'raw');
    const c=strongest(r,19000,22000);assert(c);close(c.hz,20011.594,10);
    const p=line(r,fold(15*c.hz,8*native),-53.12,2);
    close(p.hz,13551.588,10);close(p.dbfs-c.dbfs,-58.28,2);
  });
  if(os===2)test('2x decimator suppresses new fold without removing existing core line',()=>{
    const raw=main('svf-lp','held',255,252,os,'raw'),naive=main('svf-lp','held',255,252,os,'naive'),real=main('svf-lp','held',255,252,os,'internal');
    const parent=line(raw,74909.53,-35.87,2),f=fold(parent.hz,os*native);
    const before=line(naive,f,-34.37,2),after=line(real,f,-51.94,2);
    assert(before.dbfs-after.dbfs>12);close(after.dbfs,line(raw,f,-51.94,3).dbfs,3);
  });
}
test('SVF higher-rate numerical convergence lowers strongest sub-19k line',()=>{
  for(const [os,ceiling] of [[16,-78],[32,-99],[64,-115]]){
    const s=main('svf-lp','silent',255,252,os,'reference');assert(s.length);
    const p=strongest(s,100,19000);assert(!p||p.dbfs<=ceiling,JSON.stringify(p));
  }
});
const converter=csv('converter-tones.csv');
for(const os of modes)for(const rate of hosts){
  test('host SRC injected-tone response '+os+'x/'+rate,()=>{
    const rows=converter.filter(r=>r.os===os&&r.host===rate);
    const expected=[18000,19500,21000,22050,22500,24000,25000,27000,31647,37000,39100,41000,43000,46000,49000,52000,60000,70000].filter(f=>f<os*native/2);
    assert.deepEqual(rows.map(r=>r.input_hz).sort((a,b)=>a-b),expected);
    for(const r of rows){close(r.fold_hz,fold(r.input_hz,rate),0.001);assert(Number.isFinite(r.line_dbfs));}
    const get=f=>{const r=rows.find(x=>x.input_hz===f);assert(r);return r.line_dbfs};
    close(get(18000),rate===44100?-0.48:0,0.7);
    close(get(19500),rate===44100?-4.23:rate===48000?-0.40:0,0.8);
    close(get(22500),rate===44100?-43.02:rate===48000?-12.36:0,2);
    if(rate===44100)assert(get(25000)<-85);
    if(rate===48000)assert(get(25000)<-53);
    if(rate===96000)close(get(25000),0,0.5);
  });
  for(const c of cards)test('production stages '+c+' '+os+'x/'+rate,()=>{
    for(const [cv,res] of [[168,128],[255,252]])for(const input of ['held','saw','fm','silent']){
      if(cv===168&&input==='silent')continue;
      for(const [stage,fs] of [['raw',8*native],['naive',os*native],['internal',os*native],['host',rate]])
        coverage(main(c,input,cv,res,os,stage,...(stage==='host'?[rate]:[])),fs);
    }
    for(const [input,cv,res] of [['engine-saw',176,100],['engine-saw',255,252],['engine-silent',254,252]])
      coverage(main(c,input,cv,res,os,'engine',rate),rate);
  });
}
for(const c of ['svf-lp','smr12','smr24'])for(const os of modes)test('existing adjacent-CV spot matrix '+c+'/'+os,()=>{
  for(const cv of [216,240,248,252,254,255])for(const input of ['dc128','dc124']){
    for(const host of hosts)coverage(spot(c,input,cv,252,os,'host',host),host);
    coverage(spot(c,input,cv,252,os,'raw'),8*native);
  }
});
test('instrumented core equals production at every recorded setting',()=>{
  for(const [name,count] of [['core-check.csv',70],['spot-check.csv',72]]){
    const r=csv(name);assert.equal(r.length,count);assert(r.every(x=>x.max_abs_difference===0));r.forEach(x=>close(x.core_rate,8*native,0.001));
  }
});
test('90 single-active-voice engine controls and expected native bytes',()=>{
  const r=csv('engine-controls.csv');assert.equal(r.length,90);
  const keys=new Set();for(const x of r){
    assert.equal(x.active_voices,1);assert.equal(x.vca,233);
    assert(cards.includes(x.card)&&modes.includes(x.os)&&hosts.includes(x.host));
    const silent=x.input==='engine-silent';
    assert(silent?x.min_byte===124&&x.max_byte===124:x.max_byte>x.min_byte);
    assert(silent?x.cv===254&&x.res===252:x.cv===176&&x.res===100||x.cv===255&&x.res===252);
    keys.add([x.card,x.input,x.cv,x.res,x.os,x.host].join('/'));
  }assert.equal(keys.size,90);
});
const ring=csv('smr-long-ringup.csv'),stability=csv('smr-stability.csv');
for(const tap of [2,4])test('conditional SMR4 loaded model CV48/R252 tap '+tap,()=>{
  for(const beta of [13617,24000]){
    const r=ring.find(x=>x.cv===48&&x.tap===tap&&x.beta===beta);
    const s=stability.find(x=>x.cv===48&&x.res===252&&x.tap===tap&&x.beta===beta&&x.scenario==='actual-load');
    assert(r&&s);assert(Number.isFinite(s.complex_real_s));
    assert(beta===13617?s.complex_real_s<0:s.complex_real_s>0);
    assert(beta===13617?r.late<r.early:r.late>r.early);
    assert(beta===13617?r.tap_rms<1e-6:r.tap_rms>0.01);
  }
});
test('injected known line and nearby-carrier negative control for peak matcher',()=>{
  const synthetic=[{hz:10000,dbfs:-40},{hz:10100,dbfs:-4}];
  line(synthetic,10000,-40,0.01);
  assert.throws(()=>line(synthetic,10000,-70,1));
  const moved=[{hz:20160,dbfs:-10}];
  const carrier=strongest(moved,19000,22000);
  weaker(moved,fold(carrier.hz*15,8*native),-50);
});
console.log('RESULT '+passed+' PASS / '+failed+' FAIL; model baseline, not hardware certification');
if(failed)process.exitCode=1;
