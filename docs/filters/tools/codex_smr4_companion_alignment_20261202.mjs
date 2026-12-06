// Simultaneous recordings: compare note structure, NOT common calibrated DAC waveform.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';import {createRequire} from 'node:module';
const {fft}=createRequire(import.meta.url)('./dsp.js');
const out=process.argv[2],d=path.join(out,'decoded'),N=8192,hop=4096,rate=48000;
const meta=fs.readFileSync(path.join(d,'decoded.csv'),'utf8').trim().split(/\r?\n/).slice(1).map(l=>{const [file,rate,ch,frames]=l.split(',');return {file,rate:+rate,ch:+ch,frames:+frames}});
assert.equal(meta.length,3);assert(meta.every(x=>x.rate===rate));
const db=x=>20*Math.log10(Math.max(1e-15,x)),med=a=>a.length?a.slice().sort((a,b)=>a-b)[Math.floor(a.length/2)]:null;
const w=Float64Array.from({length:N},(_,i)=>.5-.5*Math.cos(2*Math.PI*i/N));
function spec(x,start){const a=new Float64Array(N),b=new Float64Array(N);for(let i=0;i<N;i++)a[i]=x[start+i]*w[i];fft(a,b);return Float64Array.from({length:N/2},(_,i)=>Math.hypot(a[i],b[i])*4/N);}
function peaks(m){const p=[];for(let k=6;k<Math.min(m.length-1,Math.floor(8000*N/rate));k++){if(m[k]<1e-6||m[k]<=m[k-1]||m[k]<m[k+1])continue;const l=db(m[k-1]),c=db(m[k]),r=db(m[k+1]),z=Math.max(-.5,Math.min(.5,.5*(l-r)/(l-2*c+r||1)));p.push({f:(k+z)*rate/N,d:c-.25*(l-r)*z});}return p.sort((a,b)=>b.d-a.d);}
function match(a,b){const x=a.p.filter(p=>p.f<2500).slice(0,8),y=b.p.filter(p=>p.f<2500).slice(0,8);let hits=0;const used=new Set();for(const p of x){let best=-1,e=Infinity;for(let i=0;i<y.length;i++){let z=Math.abs(y[i].f-p.f);if(!used.has(i)&&z<=Math.max(7,.009*p.f)&&z<e){best=i;e=z}}if(best>=0){hits++;used.add(best)}}return hits/Math.max(1,x.length,y.length);}
assert.equal(match({p:[{f:100},{f:200},{f:300}]},{p:[{f:100.1},{f:199.8},{f:300.2}]}),1);
assert.equal(match({p:[{f:100},{f:200}]},{p:[{f:150},{f:250}]}),0);
const data={};
for(const m of meta){const b=fs.readFileSync(path.join(d,m.file.replace('.mp3','.s16')));assert.equal(b.length,m.frames*m.ch*2);const x=Float32Array.from({length:m.frames},(_,i)=>b.readInt16LE(i*m.ch*2)/32768),rows=[];
for(let start=0;start+N<=x.length;start+=hop){const mag=spec(x,start),p=peaks(mag).slice(0,24);let power=0;for(let i=0;i<N;i++)power+=x[start+i]**2;rows.push({time:(start+N/2)/rate,rms:db(Math.sqrt(power/N)),p});}
data[m.file.replace('.mp3','')]=rows;console.log(m.file+' '+rows.length+' frames');}
const ref=data.smr4;const offsets={},align=[];
for(const name of ['polivoks','p4']){
 const other=data[name];let best=null;
 for(let lag=-24;lag<=24;lag++){let sum=0,n=0,good=0;for(let i=0;i<ref.length;i++){const j=i+lag;if(j<0||j>=other.length||ref[i].rms<-55||other[j].rms<-55)continue;const s=match(ref[i],other[j]);sum+=s;n++;good+=s>=.5;}
 const r={name,lag,offset_s:lag*hop/rate,mean_score:sum/n,matched_fraction:good/n,frames:n};align.push(r);if(!best||r.mean_score>best.mean_score)best=r;}
 offsets[name]=best.lag;console.log('ALIGN '+JSON.stringify(best));
}
function comb(r,f){const p=r.p.filter(z=>z.f<2500),hits=new Map();for(const z of p){let n=Math.round(z.f/f);if(n<1||n>12||Math.abs(z.f-n*f)>Math.max(7,.009*n*f))continue;if(!hits.has(n)||hits.get(n).d<z.d)hits.set(n,z);}
if(!hits.has(1))return null;return {f:hits.get(1).f,h:hits};}
const frames=[];
for(let i=0;i<ref.length;i++){
 const a=ref[i],b=data.polivoks[i+offsets.polivoks],c=data.p4[i+offsets.p4];if(!b||!c||Math.min(a.rms,b.rms,c.rms)<-55)continue;
 let best=null;for(const z of a.p.filter(z=>z.f>=45&&z.f<=300)){const ca=comb(a,z.f),cb=comb(b,z.f),cc=comb(c,z.f);if(!ca||!cb||!cc)continue;const ns=[...ca.h.keys()].filter(n=>cb.h.has(n)&&cc.h.has(n));if(ns.length<4||!ns.includes(2)||!ns.includes(4))continue;const score=ns.length;if(!best||score>best.score)best={ca,cb,cc,ns,score};}
 if(!best)continue;const {ca,cb,cc,ns}=best;const r={index:i,time:a.time,f0:ca.f,polivoks_f0:cb.f,p4_f0:cc.f,common_harmonics:ns.length,match_polivoks:match(a,b),match_p4:match(a,c)};
 for(const [name,x] of [['smr4',ca],['polivoks',cb],['p4',cc]])for(const n of [2,3,4,5,6,8])r[name+'_h'+n]=x.h.has(n)?x.h.get(n).d-x.h.get(1).d:null;
 frames.push(r);
}
let runs=[],run=[];
function finish(){if(run.length>=6){const f=run.map(r=>r.f0),span=Math.max(...f)-Math.min(...f);const h=[2,3,4,5,6,8].filter(n=>run.every(r=>r['smr4_h'+n]!==null));let maxVar=h.length?Math.max(...h.map(n=>Math.max(...run.map(r=>r['smr4_h'+n]))-Math.min(...run.map(r=>r['smr4_h'+n])))):null;runs.push({start:run[0].time,end:run.at(-1).time,center_span_s:run.at(-1).time-run[0].time,frames:run.length,median_f0:med(f),f0_span:span,common_smr_harmonics:h.length,max_smr_harmonic_variation_db:maxVar});}run=[];}
for(const r of frames){if(run.length&&(r.index!==run.at(-1).index+1||Math.abs(r.f0-med(run.map(x=>x.f0)))>Math.max(2,.009*r.f0)))finish();run.push(r)}finish();
const write=(n,a)=>{if(!a.length){fs.writeFileSync(path.join(out,n),'');return;}let k=Object.keys(a[0]);fs.writeFileSync(path.join(out,n),k.join(',')+'\n'+a.map(r=>k.map(x=>r[x]??'').join(',')).join('\n')+'\n')};
write('alignment.csv',align);write('common-combs.csv',frames);write('stable-runs.csv',runs);
console.log('COMMON '+JSON.stringify({frames:frames.length,runs:runs.length,strictRuns:runs.filter(r=>r.common_smr_harmonics>=3&&r.max_smr_harmonic_variation_db<=3).length,longest:runs.sort((a,b)=>b.frames-a.frames).slice(0,5)}));
console.log('PASS alignment and common-harmonic diagnostics; no raw DAC reference or calibrated transfer claim.');
