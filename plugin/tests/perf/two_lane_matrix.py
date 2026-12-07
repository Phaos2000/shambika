#!/usr/bin/env python3
"""Controlled, exact-output two-voice dispatch comparison."""
import csv
import json
import math
import os
from pathlib import Path
import statistics
import subprocess
import sys
from session_capacity_matrix import parse, require, selftest

def main():
    selftest()
    require(len(sys.argv)==4,"usage: two_lane_matrix.py shipping diagnostic evidence")
    shipping, diagnostic = [Path(p).resolve(strict=True) for p in sys.argv[1:3]]
    out=Path(sys.argv[3]).resolve()
    out.mkdir(parents=True,exist_ok=True)
    cpus=sorted(os.sched_getaffinity(0))
    require(len(cpus)>=2,"Need two available logical CPUs")
    def core(c):
        p=Path(f"/sys/devices/system/cpu/cpu{c}/topology")
        return ((p/"physical_package_id").read_text().strip(),(p/"core_id").read_text().strip())
    pair=[cpus[0],next((c for c in cpus[1:] if core(c)!=core(cpus[0])),cpus[1])]
    os.sched_setaffinity(0,set(pair))
    (out/"affinity.json").write_text(json.dumps({"cpus":pair,"topology":[core(c) for c in pair]},indent=2))
    print("Affinity",pair,[core(c) for c in pair],flush=True)
    # Same 1-second signal, affinity, normal priority and timing region as
    # session-capacity; five alternating pairs for each diagnostic policy.
    # Include a homogeneous 4P control which must not change output.
    conditions=[(4,48000,64,2,0),(8,48000,64,2,0),
                (4,96000,64,2,0),(4,48000,64,4,0),
                (4,48000,128,2,1)]
    repeats=5
    results=[]
    summaries=[]
    samples=0
    refs={}
    for policy in range(8):
        for condition in conditions:
            group=[]
            for trial in range(repeats):
                pair_rows={}
                # Alternate which binary runs first; keep render-worker
                # ordering identical within each pair.
                order=trial%2
                for kind in (("shipping","diagnostic") if order==0 else ("diagnostic","shipping")):
                    env=os.environ.copy()
                    env.pop("AMBIKA_TEST_TWO_LANE_POLICY",None)
                    if kind=="diagnostic":
                        env["AMBIKA_TEST_TWO_LANE_POLICY"]=str(policy)
                    exe=shipping if kind=="shipping" else diagnostic
                    args=(*condition,1000,order)
                    p=subprocess.run([str(exe),*map(str,args)],env=env,text=True,capture_output=True,timeout=120)
                    key=f"{policy}-{'-'.join(map(str,condition))}-{trial}-{kind}"
                    (out/f"{key}.log").write_text(p.stdout+p.stderr)
                    require(p.returncode==0,f"failed {key}: {p.returncode}")
                    rows,hashes=parse(p.stdout,*args)
                    require(condition not in refs or hashes==refs[condition],f"audio hash mismatch: {key}")
                    refs[condition]=hashes
                    for row in rows:
                        row.update(policy=policy,condition="-".join(map(str,condition)),trial=trial,
                                   kind=kind,hashes=";".join(hashes))
                        require(row["p50"]>0 and row["p99"]>0,"invalid timing")
                        samples+=row["samples"]
                        results.append(row)
                        pair_rows[(kind,row["workers"])]=row
                for workers in (1,2):
                    a,b=(pair_rows[(k,workers)] for k in ("shipping","diagnostic"))
                    require(a["min_energy"]==b["min_energy"] and a["max_peak"]==b["max_peak"],"paired energy/peak mismatch")
                    group.append(dict(workers=workers,p50_ratio=b["p50"]/a["p50"],p99_ratio=b["p99"]/a["p99"],
                                      baseline_misses=a["misses"],candidate_misses=b["misses"]))
            for workers in (1,2):
                rows=[r for r in group if r["workers"]==workers]
                rec=dict(policy=policy,condition="-".join(map(str,condition)),workers=workers,
                         p50_ratio=statistics.median(r["p50_ratio"] for r in rows),
                         p99_ratio=statistics.median(r["p99_ratio"] for r in rows),
                         baseline_misses=sum(r["baseline_misses"] for r in rows),
                         candidate_misses=sum(r["candidate_misses"] for r in rows))
                summaries.append(rec)
                print("POLICY",json.dumps(rec,sort_keys=True),flush=True)
    require(len(results)==8*len(conditions)*repeats*4,"incomplete matrix")
    for filename,rows in (("paired.csv",results),("summary.csv",summaries)):
        with (out/filename).open("w",newline="") as f:
            writer=csv.DictWriter(f,fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
    for policy in range(8):
        rows=[r for r in summaries if r["policy"]==policy and r["condition"].endswith("-0")]
        geo=math.exp(statistics.mean(math.log(r["p50_ratio"]) for r in rows))
        print(f"SUMMARY policy={policy} mixed median ratio={geo:.6f} worst p99 ratio={max(r['p99_ratio'] for r in rows):.6f} misses={sum(r['baseline_misses'] for r in rows)}/{sum(r['candidate_misses'] for r in rows)}",flush=True)
    print(f"PASS {8*len(conditions)*repeats} paired trials, {samples} finite sample values; all hashes exact; no automatic timing acceptance on shared CI.",flush=True)

if __name__=="__main__":
    main()
