// Counterfactual observability test, not identification of physical aliases.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';import {createRequire} from 'node:module';
const require=createRequire(import.meta.url);const {fft}=require('./dsp.js');
const [d,out]=process.argv.slice(2),N=8192,core=8*20000000/510,db=a=>20*Math.log10(Math.max(1e-15,a));
const meta=fs.readFileSync(path.join(d,'decoded.csv'),'utf8').trim().split(/\r?\n/).slice(1).map(l=>{let [file,rate,ch,frames]=l.split(',');return {file,rate:+rate,ch:+ch,frames:+frames}});
const peaks=fs.readFileSync(path.join(out,'spectral-peaks.jsonl'),'utf8').trim().split(/\r?\n/).map(JSON.parse);
const spec=(x,start,n,rate,amp=0,f=0,phase=0)=>{
 const re=new Float64Array(n),im=new Float64Array(n);
 for(let i=0;i<n;i++)re[i]=(x[start+i]+amp*Math.sin(2*Math.PI*f*i/rate+phase))*(.5-.5*Math.cos(2*Math.PI*i/n));
 fft(re,im);return Float64Array.from({length:n/2},(_,k)=>4*Math.hypot(re[k],im[k])/n);
};
function peak(a,rate,n,lo,hi){let best=0,kbest=0;for(let k=Math.max(1,Math.ceil(lo*n/rate));k<=Math.min(a.length-2,Math.floor(hi*n/rate));k++)if(a[k]>best){best=a[k];kbest=k}
 if(!kbest)return {f:0,db:-300};let l=db(a[kbest-1]),m=db(a[kbest]),r=db(a[kbest+1]),z=.5*(l-r)/(l-2*m+r||1);
 z=Math.max(-.5,Math.min(.5,z));return {f:(kbest+z)*rate/n,db:m-.25*(l-r)*z};
}
const fixture=Float32Array.from({length:N},(_,i)=>.25*Math.sin(2*Math.PI*1234.5*i/44100));let pk=peak(spec(fixture,0,N,44100),44100,N,1200,1250);assert(Math.abs(pk.f-1234.5)<1);assert(Math.abs(pk.db-db(.25))<.3);
const output=[];
for(const m of meta.filter(r=>/af-48602[345]-svf/.test(r.file))){
 const raw=fs.readFileSync(path.join(d,m.file.replace('.mp3','.s16'))),x=Float32Array.from({length:m.frames},(_,i)=>raw.readInt16LE(i*m.ch*2)/32768);
 const fr=peaks.filter(r=>r.file===m.file&&r.peaks[0][0]>=19000&&r.peaks[0][0]<=19500&&r.peaks[0][1]>=-45);
 for(const r of fr){
  const start=Math.round(r.time*m.rate-N/2),a=spec(x,start,N,m.rate);
  const c=peak(a,m.rate,N,19000,19500);
  const c1=peak(spec(x,start,N/2,m.rate),m.rate,N/2,19000,19500),c2=peak(spec(x,start+N/2,N/2,m.rate),m.rate,N/2,19000,19500);
  const target=Math.abs(17*c.f-core),bw=Math.max(30,17*(Math.abs(c1.f-c2.f)/2+m.rate/N));
  if(target-bw<1000||target+bw>18000)continue;
  const bg=peak(a,m.rate,N,target-bw,target+bw),fixed=peak(a,m.rate,N,16769.12-15,16769.12+15);
  const spurDb=c.db-54.7,amp=10**(spurDb/20);
  const injections=[0,Math.PI/2,Math.PI,3*Math.PI/2].map(phase=>peak(spec(x,start,N,m.rate,amp,target,phase),m.rate,N,target-bw,target+bw).db-bg.db);
  output.push({file:m.file,time:r.time,carrier_hz:c.f,carrier_dbfs:c.db,half_drift_hz:Math.abs(c1.f-c2.f),predicted_h17_hz:target,search_halfwidth_hz:bw,background_peak_hz:bg.f,background_peak_dbfs:bg.db,background_dbc:bg.db-c.db,hypothetical_spur_dbfs:spurDb,spur_minus_background_db:spurDb-bg.db,worst_injection_peak_change_db:Math.min(...injections),all_phases_visible:Math.min(...injections)>=6?1:0,fixed_16769_peak_dbfs:fixed.db});
 }
}
assert(output.length>10);const keys=Object.keys(output[0]);fs.writeFileSync(path.join(out,'svf-h17-observability.csv'),keys.join(',')+'\n'+output.map(r=>keys.map(k=>r[k]).join(',')).join('\n')+'\n');
for(const file of [...new Set(output.map(r=>r.file))]){
 const g=output.filter(r=>r.file===file),med=k=>g.map(r=>r[k]).sort((a,b)=>a-b)[Math.floor(g.length/2)];
 console.log(file+' '+JSON.stringify({frames:g.length,carrierMin:Math.min(...g.map(r=>r.carrier_hz)),carrierMax:Math.max(...g.map(r=>r.carrier_hz)),medianBackgroundDbc:med('background_dbc'),medianSpurMinusBackground:med('spur_minus_background_db'),allPhaseVisible:g.reduce((a,r)=>a+r.all_phases_visible,0),medianSearchHalfwidthHz:med('search_halfwidth_hz')}));
}
console.log('PASS synthetic tone control; '+output.length+' observed high-ridge windows, '+output.length*4+' phase-varied injection comparisons');
