// Matched measurement operator and local window-sensitivity diagnostic.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';import {createRequire} from 'node:module';
const {fft}=createRequire(import.meta.url)('./dsp.js');
const [out,analysis]=process.argv.slice(2),N=8192,rate=48000,db=x=>20*Math.log10(Math.max(1e-15,x));
const read=p=>{let [h,...ls]=fs.readFileSync(p,'utf8').trim().split(/\r?\n/),k=h.split(',');return ls.map(l=>Object.fromEntries(l.split(',').map((s,i)=>[k[i],s===''?null:+s])))};
const targets=read(path.join(analysis,'original_smr4_stable_comb_windows.csv')),grid=read(path.join(out,'grid.csv')).filter(r=>Math.abs(r.f0-130.8)<=2&&r.h1_dbfs>-65);
const raw=fs.readFileSync(path.join(analysis,'decoded','rmmedia-smr4.s16'));assert.equal(raw.length,7151088*4);
const H=n=>'h'+n+'_dbc',outrows=[];
function measure(time){
 const start=Math.round(time*rate-N/2),a=new Float64Array(N),b=new Float64Array(N);
 for(let i=0;i<N;i++)a[i]=raw.readInt16LE((start+i)*4)/32768*(.5-.5*Math.cos(2*Math.PI*i/N));
 fft(a,b);const m=Float64Array.from({length:N/2},(_,i)=>Math.hypot(a[i],b[i]));
 const peak=(f,width)=>{let k=Math.max(1,Math.ceil((f-width)*N/rate)),k1=Math.min(N/2-2,Math.floor((f+width)*N/rate));for(let j=k+1;j<=k1;j++)if(m[j]>m[k])k=j;let l=db(m[k-1]),p=db(m[k]),r=db(m[k+1]),z=Math.max(-.5,Math.min(.5,.5*(l-r)/(l-2*p+r+1e-20)));return {f:(k+z)*rate/N,db:p-.25*(l-r)*z+db(4/N)}};
 const f=peak(130.8,10),r={time,f0:f.f,h1_dbfs:f.db};for(let n=2;n<=12;n++)r[H(n)]=peak(f.f*n,Math.max(12,n*f.f*.012)).db-f.db;return r;
}
for(const t of targets){
 const windows=[-2048,0,2048].map(k=>measure(t.time+k/rate));
 for(let j=0;j<windows.length;j++)outrows.push({target:t.time,shift_samples:(j-1)*2048,...windows[j]});
 const central=windows[1],ns=[2,3,4,5,6,7,8,12].filter(n=>t[H(n)]!==null&&t[H(n)]!==undefined);
 const rmse=(r)=>Math.sqrt(ns.reduce((a,n)=>a+(r[H(n)]-central[H(n)])**2,0)/ns.length);
 let best=grid[0];for(const r of grid)if(rmse(r)<rmse(best))best=r;
 console.log('EXCERPT '+t.time+' '+JSON.stringify({sameOperatorDelta:Math.sqrt(ns.reduce((a,n)=>a+(central[H(n)]-t[H(n)])**2,0)/ns.length),f0Range:[Math.min(...windows.map(r=>r.f0)),Math.max(...windows.map(r=>r.f0))],maxHarmonicWindowVariation:Math.max(...ns.map(n=>Math.max(...windows.map(r=>r[H(n)]))-Math.min(...windows.map(r=>r[H(n)])))),bestAllHarmonicFit:{tap:best.tap,mix:best.mix,detune:best.detune,cutoff:best.cutoff,resonance:best.resonance,rmse:rmse(best)}}));
}
const keys=Object.keys(outrows[0]);fs.writeFileSync(path.join(out,'recording-window-sensitivity.csv'),keys.join(',')+'\n'+outrows.map(r=>keys.map(k=>r[k]).join(',')).join('\n')+'\n');
console.log('PASS 9 matched-operator recording windows; exploratory all-harmonic fit, no holdout claim.');
