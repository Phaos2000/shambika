// Offline forensic analysis; no source MP3 modifications or gain normalization.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const [dir,out]=process.argv.slice(2);if(!dir||!out)throw Error('decoded input and evidence output directories required');
const rows=fs.readFileSync(path.join(dir,'decoded.csv'),'utf8').trim().split(/\r?\n/).slice(1).map(l=>{const [file,rate,channels,frames,bitrate,bits]=l.split(',');return {file,rate:+rate,channels:+channels,frames:+frames,bitrate:+bitrate,bits:+bits}});
const N=8192,pi=Math.PI,db=a=>20*Math.log10(Math.max(1e-15,a)),pd=a=>10*Math.log10(Math.max(1e-30,a));
const bands=[0,40,100,250,500,1000,2000,4000,8000,12000,15000,18000,19500,21000,24000];
const median=a=>{if(!a.length)return null;let b=a.slice().sort((x,y)=>x-y);return b[Math.floor(b.length/2)]};
const w=Float64Array.from({length:N},(_,i)=>0.5-0.5*Math.cos(2*pi*i/N)),re=new Float64Array(N),im=new Float64Array(N);
const br=new Int32Array(N);for(let i=0,j=0;i<N;i++){br[i]=j;let bit=N>>1;for(;bit&&(j&bit);bit>>=1)j^=bit;j^=bit}
const cos=Float64Array.from({length:N/2},(_,i)=>Math.cos(-2*pi*i/N)),sin=Float64Array.from({length:N/2},(_,i)=>Math.sin(-2*pi*i/N));
function fft(){for(let i=0;i<N;i++)if(br[i]>i){const t=re[i];re[i]=re[br[i]];re[br[i]]=t}im.fill(0);for(let l=2;l<=N;l*=2){let stride=N/l;for(let i=0;i<N;i+=l)for(let k=0;k<l/2;k++){const a=i+k,b=a+l/2,h=k*stride,x=re[b]*cos[h]-im[b]*sin[h],y=re[b]*sin[h]+im[b]*cos[h];re[b]=re[a]-x;im[b]=im[a]-y;re[a]+=x;im[a]+=y}}}
function spectrum(x,start){for(let i=0;i<N;i++)re[i]=x[start+i]*w[i];fft();return Float64Array.from({length:N/2},(_,k)=>Math.hypot(re[k],im[k])*4/N)}
function peaks(m,rate){const a=[];for(let k=2;k<m.length-1;k++){if(m[k]<=m[k-1]||m[k]<m[k+1]||m[k]<1e-6)continue;const y=[db(m[k-1]),db(m[k]),db(m[k+1])],d=0.5*(y[0]-y[2])/(y[0]-2*y[1]+y[2]||1);a.push({hz:(k+d)*rate/N,db:y[1]-.25*(y[0]-y[2])*d,amp:m[k]})}return a.sort((a,b)=>b.db-a.db)}
function harmonics(m,rate,f){const h=[];for(let n=1;n<=20;n++){const k=Math.round(n*f*N/rate);if(k<2||k>=m.length-3){h.push(null);continue}let a=0;for(let j=k-1;j<=k+1;j++)a=Math.max(a,m[j]);h.push(db(a))}return h}
function pitch(p,rate){const top=p.filter(a=>a.hz>=40&&a.hz<7000).slice(0,20);if(!top.length)return null;
 let best=null;
 for(const t of top.slice(0,12))for(let div=1;div<=5;div++){
  const f=t.hz/div;if(f<45||f>1800)continue;let score=0,total=0,matches=0,fund=false;
  for(const q of top){const n=Math.round(q.hz/f);if(n<1||n>18)continue;const a=q.amp*q.amp;total+=a;if(Math.abs(q.hz-n*f)<=Math.max(rate/N*1.2,n*f*.002)){score+=a/Math.sqrt(n);matches++;if(n===1)fund=true}}
  if(!fund||matches<2)continue;
  let ratio=score/Math.max(total,1e-20);
  if(!best||ratio>best.score)best={hz:f,score:ratio,matches};
 }
 return best;
}
// Positive control: off-bin sine plus second harmonic; validate FFT amplitude/frequency.
const fixture=Float32Array.from({length:N},(_,i)=>.25*Math.sin(2*pi*1234.5*i/44100)+.025*Math.sin(2*pi*2469*i/44100));
const fixturePeaks=peaks(spectrum(fixture,0),44100);
assert(Math.abs(fixturePeaks[0].hz-1234.5)<1);assert(Math.abs(fixturePeaks[0].db-db(.25))<.3);
assert(Math.abs(fixturePeaks[1].hz-2469)<1);assert(Math.abs(fixturePeaks[1].db-fixturePeaks[0].db+20)<.4);
console.log('PASS off-bin FFT and relative harmonic amplitude control');
const files=[],frames=[],selected=[];
for(const m of rows){
 const b=fs.readFileSync(path.join(dir,m.file.replace(/\.mp3$/i,'.s16')));assert.equal(b.length,m.frames*m.channels*2);
 const samples=new Float32Array(m.frames);let ss=0,ssr=0,cross=0,peak=0,clip=0;
 for(let i=0;i<m.frames;i++){const l=b.readInt16LE(i*m.channels*2)/32768,r=m.channels===2?b.readInt16LE(i*4+2)/32768:l;samples[i]=l;ss+=l*l;ssr+=r*r;cross+=l*r;peak=Math.max(peak,Math.abs(l),Math.abs(r));clip+=(Math.abs(l)>=32767/32768)+(m.channels===2&&Math.abs(r)>=32767/32768)}
 const bandSum=new Float64Array(bands.length-1),hop=4096,ff=[],activePeaks=[],cutoffs=[],allRms=[];
 const binWidth=m.rate/N;
 for(let at=0;at+N<=samples.length;at+=hop){
  let power=0;for(let i=0;i<N;i++)power+=samples[at+i]**2;const rms=db(Math.sqrt(power/N));allRms.push(rms);
  const mag=spectrum(samples,at),p=peaks(mag,m.rate);let tot=0,weighted=0;const bp=new Float64Array(bands.length-1);
  for(let k=1,bi=0;k<mag.length;k++){const hz=k*binWidth;while(bi+1<bp.length&&hz>=bands[bi+1])bi++;let e=mag[k]**2;bp[bi]+=e;tot+=e;weighted+=hz*e}
  let cum=0,f99=0;for(let k=1;k<mag.length;k++){cum+=mag[k]**2;if(cum>=tot*.99){f99=k*binWidth;break}}
  const f=pitch(p,m.rate),top=p[0],r={file:m.file,time:(at+N/2)/m.rate,rms_dbfs:rms,centroid:weighted/Math.max(tot,1e-30),f99,dominant_hz:top?.hz??null,dominant_dbfs:top?.db??null,pitch_hz:f?.hz??null,pitch_score:f?.score??null,harmonic_matches:f?.matches??0};
  const h=f?harmonics(mag,m.rate,f.hz):[];
  r.h1=h[0]??null;r.h2=h[1]??null;r.h3=h[2]??null;r.h4=h[3]??null;r.h5=h[4]??null;r.h6=h[5]??null;r.h8=h[7]??null;
  for(let j=0;j<bp.length;j++)r['b'+bands[j]]=pd(bp[j]/Math.max(tot,1e-30));
  ff.push({r,top:p.slice(0,20),bp,tot});
 }
 const threshold=Math.max(-65,Math.max(...allRms)-45);
 for(const f of ff){if(f.r.rms_dbfs<threshold)continue;frames.push(f.r);activePeaks.push(f.r.dominant_hz);cutoffs.push(f.r.f99);for(let j=0;j<bandSum.length;j++)bandSum[j]+=f.bp[j];selected.push({file:m.file,time:f.r.time,peaks:f.top.slice(0,12).map(p=>[+p.hz.toFixed(3),+p.db.toFixed(3)])})}
 const sum=bandSum.reduce((a,b)=>a+b,0),active=ff.filter(f=>f.r.rms_dbfs>=threshold);
 const stats={...m,duration:m.frames/m.rate,left_rms_dbfs:db(Math.sqrt(ss/m.frames)),right_rms_dbfs:db(Math.sqrt(ssr/m.frames)),lr_correlation:cross/Math.sqrt(ss*ssr),peak_dbfs:db(peak),clipped_samples:clip,active_frames:active.length,first_active_s:active[0]?.r.time??null,last_active_s:active.at(-1)?.r.time??null,median_f99_hz:median(cutoffs),max_f99_hz:Math.max(...cutoffs),median_dominant_hz:median(activePeaks),high_band_db:pd(bandSum.slice(11).reduce((a,b)=>a+b,0)/sum)};
 for(let i=0;i<bandSum.length;i++)stats['band_'+bands[i]+'_db']=pd(bandSum[i]/sum);
 files.push(stats);console.log(m.file+' '+JSON.stringify({duration:stats.duration,rate:m.rate,channels:m.channels,peak:stats.peak_dbfs,clipped:clip,lr:stats.lr_correlation,active:active.length,median_f99:stats.median_f99_hz,above18k_db:stats.high_band_db}));
}
function write(name,data){const keys=Object.keys(data[0]);fs.writeFileSync(path.join(out,name),keys.join(',')+'\n'+data.map(r=>keys.map(k=>r[k]??'').join(',')).join('\n')+'\n')}
write('file-summary.csv',files);write('active-frames.csv',frames);fs.writeFileSync(path.join(out,'spectral-peaks.jsonl'),selected.map(JSON.stringify).join('\n')+'\n');
assert.equal(files.length,10);console.log('PASS '+files.length+' files, '+frames.length+' active spectra');
