// Bounded patch reconstruction, not hardware calibration.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';
const [dir,targetPath]=process.argv.slice(2);if(!dir||!targetPath)throw Error('grid dir and target CSV required');
const read=p=>{let [h,...ls]=fs.readFileSync(p,'utf8').trim().split(/\r?\n/),k=h.split(',');return ls.map(l=>Object.fromEntries(l.split(',').map((s,i)=>[k[i],s===''?null:+s])))};
const grid=read(path.join(dir,'grid.csv')),targets=read(targetPath);assert.equal(grid.length,7920);assert.equal(targets.length,3);
assert(grid.every(r=>r.vca>0&&Number.isFinite(r.h1_dbfs)&&r.cv>=0&&r.cv<=255&&r.rbyte===r.resonance*4));
const H=n=>'h'+n+'_dbc',rmse=(a,b,ns)=>Math.sqrt(ns.reduce((s,n)=>s+(a[H(n)]-b[H(n)])**2,0)/ns.length);
const train=[2,4],hold=[3,5,6,7,8,12];const eligible=grid.filter(r=>Math.abs(r.f0-130.8)<=2&&r.h1_dbfs>-65);
assert(eligible.length>100);
function best(rows,t,ns=train){let b=null;for(const r of rows){let e=rmse(r,t,ns);if(!b||e<b.error)b={...r,error:e};}return b;}
const groups=new Map;for(const r of eligible){const k=[r.tap,r.mix,r.detune].join('/');if(!groups.has(k))groups.set(k,[]);groups.get(k).push(r);}
const fit=[];
for(const [key,rows] of groups){const a=best(rows,targets[0]),b=best(rows,targets[1]),c=best(rows,targets[2]);if(!a||!b||!c)continue;fit.push({key,train_rmse:Math.sqrt((a.error*a.error+b.error*b.error)/2),a,b,c});}
fit.sort((a,b)=>a.train_rmse-b.train_rmse);
const report=[];
for(const f of fit){
 const result={key:f.key,train_rmse:f.train_rmse};
 for(const [i,k] of ['a','b','c'].entries()){const r=f[k],t=targets[i],ns=hold.filter(n=>t[H(n)]!==null&&t[H(n)]!==undefined);result['window'+i+'_cutoff']=r.cutoff;result['window'+i+'_res']=r.resonance;result['window'+i+'_start']=r.window;result['window'+i+'_fit_rmse']=r.error;result['window'+i+'_holdout_rmse']=rmse(r,t,ns);}
 report.push(result);
}
const write=(n,a)=>{const k=Object.keys(a[0]);fs.writeFileSync(path.join(dir,n),k.join(',')+'\n'+a.map(r=>k.map(x=>r[x]??'').join(',')).join('\n')+'\n')};
write('shared-patch-ranking.csv',report);
const winner=fit[0],out=[];
for(const [i,k] of ['a','b','c'].entries()){const t=targets[i],r=winner[k];for(const n of [...train,...hold])if(t[H(n)]!==null&&t[H(n)]!==undefined)out.push({time:t.time,harmonic:n,role:train.includes(n)?'fit':'holdout',observed:t[H(n)],predicted:r[H(n)],error:r[H(n)]-t[H(n)]});}
write('winning-harmonics.csv',out);
console.log('GRID '+JSON.stringify({windows:grid.length,eligible:eligible.length,sharedGroups:groups.size,nearTies:fit.filter(r=>r.train_rmse<=winner.train_rmse+1).length}));
console.log('WINNER '+JSON.stringify(report[0]));
console.log('TOP TEN '+JSON.stringify(report.slice(0,10)));
for(let i=0;i<3;i++){const t=targets[i],ns=[...train,...hold].filter(n=>t[H(n)]!==null&&t[H(n)]!==undefined),r=best(eligible,t,ns);console.log('UNCONSTRAINED '+i+' '+JSON.stringify({tap:r.tap,mix:r.mix,detune:r.detune,cutoff:r.cutoff,res:r.resonance,rmse:r.error}));}
console.log('PASS grid integrity and constrained fit; held-out harmonics not used to choose shared patch or local cutoff/resonance. Third excerpt local cutoff/resonance fitted on H2/H4; not a fully blind recording prediction.');
