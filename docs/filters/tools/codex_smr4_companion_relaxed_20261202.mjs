// Synchronized card comparison. Other cards are context only, not calibration targets.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';import {createRequire} from 'node:module';
const {fft}=createRequire(import.meta.url)('./dsp.js');
const root=process.argv[2],N=8192,hop=4096,rate=48000,db=x=>20*Math.log10(Math.max(1e-15,x));
const names=['rmmedia-smr4','rmmedia-208114','rmmedia-208117'];
const meta=fs.readFileSync(path.join(root,'decoded','decoded.csv'),'utf8').trim().split(/\r?\n/).slice(1).map(l=>l.split(','));
const all=names.map(n=>{const m=meta.find(r=>r[0]===n+'.mp3');assert(m&&+m[1]===rate&&+m[2]===2);const b=fs.readFileSync(path.join(root,'decoded',n+'.s16'));assert.equal(b.length,+m[3]*4);return Float32Array.from({length:+m[3]},(_,i)=>b.readInt16LE(i*4)/32768)});
const count=Math.floor((Math.min(...all.map(x=>x.length))-N)/hop)+1;
const win=Float64Array.from({length:N},(_,i)=>.5-.5*Math.cos(2*Math.PI*i/N));
function spec(x,at){const a=new Float64Array(N),b=new Float64Array(N);for(let j=0;j<N;j++)a[j]=x[at+j]*win[j];fft(a,b);return Float64Array.from({length:N/2},(_,i)=>4*Math.hypot(a[i],b[i])/N)}
function peaks(a){const p=[];for(let k=5;k<Math.min(a.length-1,Math.floor(3000*N/rate));k++)if(a[k]>a[k-1]&&a[k]>=a[k+1]){const l=db(a[k-1]),m=db(a[k]),r=db(a[k+1]),z=.5*(l-r)/(l-2*m+r||1);p.push({f:(k+z)*rate/N,db:m-.25*(l-r)*z})}return p.sort((a,b)=>b.db-a.db).slice(0,12)}
const rows=all.map(x=>Array.from({length:count},(_,i)=>{const a=spec(x,i*hop);return {p:peaks(a),a:a.slice(0,Math.ceil(3000*N/rate))}}));
function match(a,b){let c=0;for(const p of a.p.slice(0,6))if(b.p.slice(0,8).some(q=>Math.abs(q.f-p.f)<Math.max(7,p.f*.009)))c++;return c/6}
const align=[];
for(let track=1;track<3;track++){let scores=[];for(let lag=-12;lag<=12;lag++){let s=0,n=0;for(let i=12;i<count-12;i++){if(rows[0][i].p[0]?.db<-45||rows[track][i+lag].p[0]?.db<-45)continue;s+=match(rows[0][i],rows[track][i+lag]);n++}scores.push({track,lag,score:s/n,windows:n})}scores.sort((a,b)=>b.score-a.score);align.push(scores[0]);console.log('ALIGN '+JSON.stringify(scores.slice(0,3)))}
const lag=[0,...align.map(x=>x.lag)];
function harmonics(r,f){let a=[];for(let n=1;n<=8;n++){let k=Math.round(n*f*N/rate);if(k+2>=r.a.length)return null;let m=0;for(let j=k-1;j<=k+1;j++)m=Math.max(m,r.a[j]);a.push(db(m))}return a}
function fundamental(r){let best=null;for(let p of r.p){if(p.f<45||p.f>300||p.db<-45)continue;let h=harmonics(r,p.f);if(!h)continue;let matches=r.p.filter(q=>{let n=Math.round(q.f/p.f);return n>=1&&n<=12&&Math.abs(q.f-n*p.f)<Math.max(7,n*p.f*.009)});let power=matches.reduce((s,q)=>s+10**(q.db/10),0)/r.p.reduce((s,q)=>s+10**(q.db/10),0);if(matches.length<4||power<.9||h[1]<h[0]-35||h[3]<h[0]-45)continue;if(!best||power>best.power)best={f:p.f,h,power}}return best}
const fs0=rows[0].map(fundamental),candidates=[];
for(let i=4;i<count-4;i++){
 const mid=fs0[i];if(!mid)continue;const f=mid.f;let g=[];for(let j=-2;j<=2;j++){const r=rows[0][i+j],p=r.p.find(q=>Math.abs(q.f-f)<=Math.max(1.5,f*.006));if(!p||p.db<-45)break;const h=harmonics(r,p.f);if(!h||h[1]<h[0]-35||h[3]<h[0]-45)break;g.push({f:p.f,h});}if(g.length!==5)continue;
 if(g.some(x=>Math.abs(x.f-f)>Math.max(1.5,f*.006)))continue;
 if(lag.some(l=>i-2+l<0||i+2+l>=count))continue;
 let shared=0;for(let t=1;t<3;t++)for(let j=-2;j<=2;j++)if(rows[t][i+j+lag[t]].p.some(q=>Math.abs(q.f-f)<Math.max(7,f*.009)))shared++;
 if(shared<8)continue;
 let variations=[2,3,4].map(n=>{const a=g.map(r=>r.h[n-1]-r.h[0]);return Math.max(...a)-Math.min(...a)});
 const r={time:(i*hop+N/2)/rate,f0:f,sharedFundamentalWindows:shared,maxH2H3H4Variation:Math.max(...variations),h2Variation:variations[0],h3Variation:variations[1],h4Variation:variations[2]};
 for(let t=0;t<3;t++){let h=harmonics(rows[t][i+lag[t]],f);for(let n=1;n<=8;n++)r['track'+t+'_h'+n+'_dbc']=h[n-1]-h[0]}
 candidates.push(r);
}
candidates.sort((a,b)=>a.maxH2H3H4Variation-b.maxH2H3H4Variation);
function write(n,a){if(!a.length){fs.writeFileSync(path.join(root,n),'no_candidates\n');return}const k=Object.keys(a[0]);fs.writeFileSync(path.join(root,n),k.join(',')+'\n'+a.map(r=>k.map(x=>r[x]).join(',')).join('\n')+'\n')}
write('alignment-relaxed.csv',align);write('stable-windows-relaxed.csv',candidates);
console.log('STABILITY '+JSON.stringify({frames:count,candidates:candidates.length,within3dB:candidates.filter(r=>r.maxH2H3H4Variation<=3).length,within6dB:candidates.filter(r=>r.maxH2H3H4Variation<=6).length,top:candidates.slice(0,5)}));
console.log('PASS three native decoded recordings and cross-track spectral fingerprint analysis; alignment resolution 85.33ms, not sample-exact.');
