"""Pinned, paired realtime acceptance for shipping Shambika engine.

Reference and optimized builds use the same revision and Release settings,
except portable AVX2 and wide SRC tiles. This is not the historical Dec 2
baseline. All timings include scheduled control events and Render; hash and
raw-file I/O are outside the timed interval. No scheduling policy changes to
the established one-second benchmark. Python validates raw timings itself.
"""
import argparse
import array
import csv
import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tarfile

FIELDS = ("path", "os", "voices", "rate", "block", "stress", "direct", "ms",
          "avx2", "blocks", "allocs", "frees", "misses", "hash", "energy", "latency")
OUT = ("phase", "condition", "round", "variant", *FIELDS,
       "median_pct", "p95_pct", "p99_pct", "max_pct", "raw_sha256", "raw")
REPS = 3

def cells():
    # All six filter modes, including native 4P; mixed cards are an extra set.
    base = list(itertools.product(range(6), (2,4), (1,6), (44100,48000,96000), (64,256), (0,1)))
    base += [(6,os,6,rate,block,stress)
             for os,rate,block,stress in itertools.product((2,4),(44100,48000,96000),(64,256),(0,1))]
    assert len(base) == 312 and len(set(base)) == 312
    long = [i for i,c in enumerate(base) if c[2]==6 and c[5]]
    assert len(long) == 84
    return base, long

def parse(rawline, args, optimized, rawpath):
    parts = rawline.strip().split(",")
    if len(parts) != len(FIELDS):
        raise ValueError(f"invalid engine row: {rawline!r}")
    r = dict(zip(FIELDS, parts))
    for k in (*FIELDS[:13], "latency"):
        if not re.fullmatch(r"[0-9]+", r[k]):
            raise ValueError(f"invalid integer {k}: {r[k]}")
        r[k] = int(r[k])
    if tuple(r[k] for k in FIELDS[:8]) != args:
        raise ValueError("unexpected engine settings")
    if r["avx2"] != int(optimized):
        raise ValueError("reference/optimized AVX2 dispatch mismatch")
    expected = (args[3]*args[7]+1000*args[4]-1)//(1000*args[4])
    if r["blocks"] != expected or expected <= 0 or not 0 <= r["misses"] <= expected:
        raise ValueError("invalid block/miss count")
    if not re.fullmatch(r"[0-9a-f]{16}", r["hash"]):
        raise ValueError("invalid hash")
    r["energy"] = float(r["energy"])
    if not math.isfinite(r["energy"]) or r["energy"] <= 0:
        raise ValueError("invalid output energy")
    raw = rawpath.read_bytes()
    if len(raw) != expected*8:
        raise ValueError("raw timing size mismatch")
    ns = array.array("Q")
    ns.frombytes(raw)
    if sys.byteorder != "little":
        ns.byteswap()
    if ns.itemsize != 8 or any(x <= 0 for x in ns):
        raise ValueError("invalid raw timing value")
    deadline_num = r["block"]*1_000_000_000
    if sum(x*r["rate"] > deadline_num for x in ns) != r["misses"]:
        raise ValueError("raw deadline misses differ")
    times = sorted(ns)
    for name,p in (("median_pct",.5),("p95_pct",.95),("p99_pct",.99),("max_pct",1)):
        r[name] = 100*times[math.ceil(p*expected)-1]*r["rate"]/deadline_num
    r["raw_sha256"] = hashlib.sha256(raw).hexdigest()
    return r

def verify_group(group, reps=REPS, require_exact=True):
    if set(group) != {"ref","opt"} or any(len(v)!=reps for v in group.values()):
        raise ValueError("incomplete matched pairs")
    exact_audio = len({r["hash"] for rows in group.values() for r in rows}) == 1
    exact_latency = len({r["latency"] for rows in group.values() for r in rows}) == 1
    if require_exact and not exact_audio:
        raise ValueError("audio hash mismatch or nondeterministic render")
    if require_exact and not exact_latency:
        raise ValueError("latency mismatch")
    result = {"exact_audio":exact_audio, "exact_latency":exact_latency}
    for variant,rows in group.items():
        result[variant] = {k:statistics.median(r[k] for r in rows)
                           for k in ("median_pct","p95_pct","p99_pct")}
        result[variant].update(max_pct=max(r["max_pct"] for r in rows),
            worst_p99=max(r["p99_pct"] for r in rows),
            misses=sum(r["misses"] for r in rows),
            allocs=sum(r["allocs"] for r in rows), frees=sum(r["frees"] for r in rows))
    result["ratio"] = result["opt"]["median_pct"]/result["ref"]["median_pct"]
    return result

def self_test():
    import tempfile
    args=(0,2,1,48000,64,0,0,10)
    blocks=(48000*10+64000-1)//64000
    with tempfile.TemporaryDirectory() as temp:
        p=Path(temp)/"timing.bin"
        ns=array.array("Q",[10000]*blocks)
        if sys.byteorder!="little":ns.byteswap()
        p.write_bytes(ns.tobytes())
        text=",".join(map(str,(*args,0,blocks,0,0,0,"0123456789abcdef",1.0,55)))
        r=parse(text,args,False,p)
        assert abs(r["median_pct"]-.75)<1e-12
        o=dict(r,avx2=1)
        assert verify_group({"ref":[r]*3,"opt":[o]*3})["ratio"]==1
        for bad,why in [(dict(o,hash="1123456789abcdef"),"hash"),(dict(o,latency=56),"latency")]:
            try:verify_group({"ref":[r]*3,"opt":[bad]*3})
            except ValueError as e:assert why in str(e)
            else:raise AssertionError("accepted invalid group")
        try:parse(text,args,True,p)
        except ValueError:pass
        else:raise AssertionError("accepted invalid dispatch")
        p.write_bytes(b"bad")
        try:parse(text,args,False,p)
        except ValueError:pass
        else:raise AssertionError("accepted invalid raw data")
    assert len(cells()[0])==312 and len(cells()[1])==84
    print("Matrix, raw timing, audio hash, latency and dispatch self-tests passed")

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--self-test",action="store_true")
    ap.add_argument("--reference",type=Path)
    ap.add_argument("--optimized",type=Path)
    ap.add_argument("--out",type=Path)
    ap.add_argument("--cpu",type=int)
    ap.add_argument("--smoke",action="store_true",help="small correctness-only subset; not acceptance")
    ap.add_argument("--enforce",action="store_true",help="return failure if measured acceptance thresholds fail")
    a=ap.parse_args()
    if a.self_test:
        self_test();return 0
    if any(x is None for x in (a.reference,a.optimized,a.out,a.cpu)):
        ap.error("reference, optimized, out and cpu required")
    if a.cpu not in os.sched_getaffinity(0):
        ap.error("CPU outside allowed affinity")
    os.sched_setaffinity(0,{a.cpu})
    bins={"ref":a.reference.resolve(strict=True),"opt":a.optimized.resolve(strict=True)}
    out=a.out.resolve();out.mkdir(exist_ok=False,parents=True)
    rawdir=out/"raw";rawdir.mkdir()
    for executable in bins.values():
        subprocess.run([str(executable),"--self-test"],check=True)
    base,long=cells()
    short_ids=list(range(len(base)))
    if a.smoke:
        # Include a mixed-card note replacement (block >= 128), and routing
        # changes, before starting the full matrix.
        mixed=base.index((6,2,6,44100,64,1))
        short_ids=[0,mixed,len(base)-1]
        long=[mixed]
    plan=[("short",i,100 if a.smoke and i==0 else 1000) for i in short_ids]
    plan += [("sustained",i,1000 if a.smoke else 30000) for i in long]
    results=[]
    with (out/"trials.csv").open("x",newline="") as f, (out/"cells.jsonl").open("x") as jf:
        writer=csv.DictWriter(f,OUT);writer.writeheader();f.flush()
        for phase,i,duration in plan:
            cell=base[i];args=(*cell,cell[-1],duration)
            group={"ref":[],"opt":[]}
            for rep in range(REPS):
                order=("opt","ref") if (i+rep)%2 else ("ref","opt")
                for variant in order:
                    raw=rawdir/f"{phase}-{i:03d}-{rep}-{variant}.bin"
                    proc=subprocess.run([str(bins[variant]),*map(str,args),str(raw)],
                        check=True,text=True,stdout=subprocess.PIPE)
                    row=parse(proc.stdout,args,variant=="opt",raw)
                    group[variant].append(row)
                    writer.writerow(dict(phase=phase,condition=i,round=rep,variant=variant,
                                         raw=raw.name,**row));f.flush()
            # A complete evidence set is more useful than stopping at the first
            # changed hash. Smoke still rejects it before full qualification.
            result=verify_group(group,require_exact=a.smoke)
            result.update(phase=phase,condition=i,cell=cell)
            results.append(result)
            jf.write(json.dumps(result,sort_keys=True)+"\n");jf.flush()
            print(f"{phase} {i:03d} {cell} ratio={result['ratio']:.5f} "
                  f"p99={result['ref']['worst_p99']:.3f}/{result['opt']['worst_p99']:.3f}% "
                  f"misses={result['ref']['misses']}/{result['opt']['misses']} "
                  f"alloc/free opt={result['opt']['allocs']}/{result['opt']['frees']} "
                  f"exact_audio={result['exact_audio']} exact_latency={result['exact_latency']}",flush=True)
    # Compress raw blocks only after all timings. CSV contains every digest.
    with tarfile.open(out/"raw-timings.tar.gz","x:gz",compresslevel=5) as archive:
        for raw in sorted(rawdir.glob("*.bin")):archive.add(raw,arcname=raw.name)
    for raw in rawdir.glob("*.bin"):raw.unlink()
    rawdir.rmdir()
    short=[r for r in results if r["phase"]=="short"]
    sustained=[r for r in results if r["phase"]=="sustained"]
    six=[r for r in short if r["cell"][2]==6]
    ratio=statistics.geometric_mean(r["ratio"] for r in six)
    worst=max(r["ratio"] for r in short)
    ref_p99=max(r["ref"]["worst_p99"] for r in short)
    opt_p99=max(r["opt"]["worst_p99"] for r in short)
    miss_ref=sum(r["ref"]["misses"] for r in sustained)
    miss_opt=sum(r["opt"]["misses"] for r in sustained)
    alloc_opt=sum(r["opt"]["allocs"] for r in results)
    free_opt=sum(r["opt"]["frees"] for r in results)
    alloc_ref=sum(r["ref"]["allocs"] for r in results)
    free_ref=sum(r["ref"]["frees"] for r in results)
    short_misses={v:sum(r[v]["misses"] for r in short) for v in ("ref","opt")}
    mismatched=[{"phase":r["phase"],"condition":r["condition"],"cell":r["cell"],
                 "audio":r["exact_audio"],"latency":r["exact_latency"]}
                for r in results if not (r["exact_audio"] and r["exact_latency"])]
    # Goal-derived reference thresholds, not a claim about the older Dec 2 baseline.
    gates={"complete_matrix":not a.smoke and len(short)==312 and len(sustained)==84,
           "six_voice_median_ratio_le_half":ratio<=.5,
           "no_cell_median_regression_over_5pct":worst<=1.05,
           "worst_p99_reduced_30pct_and_below_50pct":opt_p99<=.7*ref_p99 and opt_p99<50,
           "sustained_zero_opt_misses":miss_opt==0,
           "zero_opt_cpp_allocations_and_frees":alloc_opt==0 and free_opt==0,
           "exact_audio_and_latency":not mismatched}
    summary={"comparison":"same-revision portable reference vs optimized; not frozen Dec 2 baseline",
             "short_cells":len(short),"sustained_cells":len(sustained),"trials":len(results)*REPS*2,
             "six_voice_geo_median_ratio":ratio,"worst_short_ratio":worst,
             "worst_short_p99_pct":{"ref":ref_p99,"opt":opt_p99},
             "sustained_misses":{"ref":miss_ref,"opt":miss_opt},
             "short_misses":short_misses,
             "reference_cpp_allocations":alloc_ref,"reference_cpp_frees":free_ref,
             "optimized_cpp_allocations":alloc_opt,"optimized_cpp_frees":free_opt,
             "mismatched_cells":mismatched,
             "gates":gates,"accepted":all(gates.values())}
    (out/"acceptance.json").write_text(json.dumps(summary,indent=2)+"\n")
    print(json.dumps(summary,indent=2),flush=True)
    if a.smoke and (mismatched or alloc_opt or free_opt):
        return 1
    return int(a.enforce and not summary["accepted"])

if __name__=="__main__":
    sys.exit(main())
