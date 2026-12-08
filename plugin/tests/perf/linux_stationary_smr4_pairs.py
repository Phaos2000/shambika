#!/usr/bin/env python3
"""Matched stationary six-voice SMR4 control for post-freeze qualification."""
import csv, math, os, pathlib, statistics, struct, subprocess, sys
ref, cand, folder, cpu = sys.argv[1:]
os.sched_setaffinity(0,{int(cpu)})
d=pathlib.Path(folder)
d.mkdir(parents=True,exist_ok=False)
results=[]
for mode in (3,4):
    for i in range(14):
        order=(("reference",ref),("candidate",cand))
        if i%2: order=order[::-1]
        for arm,exe in order:
            stem=f"tap{mode}-{i}-{arm}"
            raw=d/(stem+".bin")
            proc=subprocess.run([exe,str(mode),"4","6","96000","64","0","0","6000",str(raw)],capture_output=True,text=True,check=True,timeout=90)
            (d/(stem+".log")).write_text(proc.stdout+proc.stderr)
            vals=proc.stdout.strip().split(",")
            assert len(vals)==16 and vals[8]=="1" and vals[10:12]==["0","0"],vals
            ts=sorted(x[0] for x in struct.iter_unpack("<Q",raw.read_bytes()))
            assert len(ts)==int(vals[9])
            misses=sum(t*96000>64*10**9 for t in ts)
            assert misses==int(vals[12])
            results.append(dict(mode=mode,trial=i,arm=arm,blocks=len(ts),median_us=statistics.median(ts)/1000,p99_us=ts[math.ceil(.99*len(ts))-1]/1000,worst_us=ts[-1]/1000,mean_us=statistics.mean(ts)/1000,misses=misses,pcm=vals[13],latency=vals[15]))
    for field in ("pcm","latency"):
        assert len({r[field] for r in results if r["mode"]==mode})==1,field
    a=[r for r in results if r["mode"]==mode and r["arm"]=="reference"]
    b=[r for r in results if r["mode"]==mode and r["arm"]=="candidate"]
    print("stationary",mode,"pairs",len(a),"paired median change %",100*(statistics.median(y["median_us"]/x["median_us"] for x,y in zip(a,b))-1),"paired p99 change %",100*(statistics.median(y["p99_us"]/x["p99_us"] for x,y in zip(a,b))-1),"misses",sum(r["misses"] for r in a),sum(r["misses"] for r in b),flush=True)
    with (d/"summary.csv").open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=results[0].keys())
        w.writeheader()
        w.writerows(results)
