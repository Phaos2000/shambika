"""Linux native ARM64 paired whole-engine wall and executing-thread timing."""
import csv, json, math, os, pathlib, statistics as st, struct, subprocess, sys
ref, opt, folder, cpu, clock = sys.argv[1:]
os.sched_setaffinity(0,{int(cpu)})
out=pathlib.Path(folder); out.mkdir(parents=True,exist_ok=False)
assert clock in ("wall","thread")
cases=[(p,96000,stress,5,4000) for p in (3,4) for stress in (0,1)]
cases += [(p,48000,stress,3,2000) for p in (0,5,6) for stress in (0,1)]
rows=[]; summaries=[]
for index,(path,rate,stress,repeats,ms) in enumerate(cases):
    identity=set(); pair=[]
    for n in range(repeats):
        order=(("ref",ref),("opt",opt))
        if (n+index)%2: order=order[::-1]
        for arm,exe in order:
            stem=f"{index:02d}-{n}-{arm}"
            raw=out/(stem+".bin")
            args=[path,4,6,rate,64,stress,stress,ms]
            proc=subprocess.run([exe,*map(str,args),str(raw)],capture_output=True,text=True,check=True,timeout=120)
            (out/(stem+".log")).write_text(proc.stdout+proc.stderr)
            values=proc.stdout.strip().split(",")
            assert len(values)==16 and tuple(map(int,values[:8]))==tuple(args),values
            assert values[8]=="0" and values[10:12]==["0","0"],values
            identity.add(tuple(values[13:16]))
            times=sorted(x[0] for x in struct.iter_unpack("<Q",raw.read_bytes()))
            assert len(times)==int(values[9]) and times[0]>0
            exceed=sum(t*rate>64*10**9 for t in times)
            assert exceed==int(values[12]),values
            duration=64*len(times)/rate
            row=dict(scene=index,path=path,rate=rate,stress=stress,trial=n,arm=arm,clock=clock,blocks=len(times),mean_budget_pct=sum(times)/1e7/duration,median_us=times[math.ceil(len(times)*.5)-1]/1e3,p99_us=times[math.ceil(len(times)*.99)-1]/1e3,worst_us=times[-1]/1e3,budget_exceeds=exceed,pcm=values[13],latency=values[15])
            rows.append(row);pair.append(row)
    assert len(identity)==1,(index,identity)
    a=sorted((r for r in pair if r["arm"]=="ref"),key=lambda x:x["trial"])
    b=sorted((r for r in pair if r["arm"]=="opt"),key=lambda x:x["trial"])
    stats={"scene":index,"path":path,"rate":rate,"stress":stress,"pairs":repeats,"clock":clock,"pcm":a[0]["pcm"],"latency":a[0]["latency"],"exceeds":[sum(r["budget_exceeds"] for r in rs) for rs in (a,b)],"worst_us":[max(r["worst_us"] for r in rs) for rs in (a,b)]}
    for k in ("mean_budget_pct","median_us","p99_us"):
        stats[k]={"ref":st.median(r[k] for r in a),"opt":st.median(r[k] for r in b),"paired_change_pct":100*(st.median(y[k]/x[k] for x,y in zip(a,b))-1)}
    summaries.append(stats)
    print(json.dumps(stats),flush=True)
    (out/"summary.json").write_text(json.dumps(summaries,indent=2)+"\n")
    with (out/"trials.csv").open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
