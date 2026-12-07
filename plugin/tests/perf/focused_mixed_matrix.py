"""Compare two AVX2 engines under matched mixed-card and homogeneous control workloads."""
import csv
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tarfile
from matrix import pin_cpu
from realtime_matrix import cells, parse, verify_group, self_test, OUT

REPS = 7

def main():
    self_test()
    if len(sys.argv) not in (4, 5):
        raise SystemExit("usage: focused_mixed_matrix.py BASE CANDIDATE EVIDENCE [CPU]")
    if os.name == "nt" and len(sys.argv) != 5:
        raise SystemExit("Pass the index of an allowed logical CPU on Windows.")
    bins = dict(zip(("ref","opt"), (Path(x).resolve(strict=True) for x in sys.argv[1:3])))
    out = Path(sys.argv[3]).resolve()
    out.mkdir(parents=True, exist_ok=False)
    rawdir = out/"raw"
    rawdir.mkdir()
    cpu = int(sys.argv[4]) if len(sys.argv) == 5 else min(os.sched_getaffinity(0))
    pin_cpu(cpu)
    (out/"affinity.json").write_text(json.dumps({"cpu":cpu}))
    all_cells, _ = cells()
    plan = [(i,c) for i,c in enumerate(all_cells)
            if c[0]==6 or
            (c[0]<6 and c[2]==6 and c[3]==48000 and c[4]==64 and c[1]==(4 if c[5] else 2))]
    assert len(plan) == 36
    results = []
    with (out/"trials.csv").open("x",newline="") as f, (out/"cells.jsonl").open("x") as jf:
        writer = csv.DictWriter(f,OUT)
        writer.writeheader()
        for i,cell in plan:
            args = (*cell,cell[-1],1000)
            group = {"ref":[],"opt":[]}
            for rep in range(REPS):
                order = ("opt","ref") if (i+rep)%2 else ("ref","opt")
                for variant in order:
                    raw = rawdir/f"{i:03d}-{rep}-{variant}.bin"
                    proc = subprocess.run([str(bins[variant]),*map(str,args),str(raw)],
                                          check=True,text=True,stdout=subprocess.PIPE,timeout=120)
                    row = parse(proc.stdout,args,True,raw)
                    group[variant].append(row)
                    writer.writerow(dict(phase="short",condition=i,round=rep,variant=variant,
                                         raw=raw.name,**row))
                    f.flush()
            r = verify_group(group,reps=REPS,require_exact=False)
            pairs = list(zip(group["ref"], group["opt"]))
            r["paired_median_ratio"] = statistics.median(right["median_pct"] / left["median_pct"] for left, right in pairs)
            r["slower_median_pairs"] = sum(right["median_pct"] > left["median_pct"] for left, right in pairs)
            r.update(condition=i,cell=cell)
            results.append(r)
            jf.write(json.dumps(r,sort_keys=True)+"\n")
            jf.flush()
            print(f"{i:03d} {cell} ratio={r['ratio']:.6f} exact={r['exact_audio']} "
                  f"latency={r['exact_latency']} misses={r['ref']['misses']}/{r['opt']['misses']} "
                  f"alloc/free opt={r['opt']['allocs']}/{r['opt']['frees']}",flush=True)
    with tarfile.open(out/"raw-timings.tar.gz","x:gz",compresslevel=5) as ar:
        for raw in sorted(rawdir.glob("*.bin")):
            ar.add(raw,arcname=raw.name)
    for raw in rawdir.glob("*.bin"):
        raw.unlink()
    rawdir.rmdir()
    groups = {
        "mixed_stress": [r for r in results if r["cell"][0]==6 and r["cell"][5]],
        "mixed_regular": [r for r in results if r["cell"][0]==6 and not r["cell"][5]],
        "homogeneous_control": [r for r in results if r["cell"][0]<6],
    }
    summary = {k:{"conditions":len(v),"geo_median_ratio":statistics.geometric_mean(r["ratio"] for r in v),
                  "worst_ratio":max(r["ratio"] for r in v),
                  "worst_p99_pct":{a:max(r[a]["worst_p99"] for r in v) for a in ("ref","opt")},
                  "misses":{a:sum(r[a]["misses"] for r in v) for a in ("ref","opt")}}
               for k,v in groups.items()}
    worst = next(r for r in results if r["condition"] == 309)
    summary["target_309"] = worst
    summary.update(conditions=len(results),trials=len(results)*2*REPS,
                   exact_cells=sum(r["exact_audio"] and r["exact_latency"] for r in results),
                   candidate_cpp_allocs=sum(r["opt"]["allocs"] for r in results),
                   candidate_cpp_frees=sum(r["opt"]["frees"] for r in results))
    (out/"summary.json").write_text(json.dumps(summary,indent=2)+"\n")
    print(json.dumps(summary,indent=2),flush=True)
    if summary["exact_cells"]!=len(plan) or summary["candidate_cpp_allocs"] or summary["candidate_cpp_frees"]:
        return 1
    # Shared CI timing is diagnostic. Do not turn scheduler outliers into
    # an automatic correctness failure or a claim of release acceptance.
    return 0

if __name__ == "__main__":
    sys.exit(main())
