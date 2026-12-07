#!/usr/bin/env python3
"""Validate per-instance hashes and summarize aggregate session timing.
Run on an isolated Linux CI runner, two assigned logical CPUs.
Timing is observational, not a hard realtime or DAW acceptance gate.
"""
import csv
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def parse(text, n, rate, block, os_factor, profile, ms, order):
    lines = text.strip().splitlines()
    require(len(lines) == 3, f"Unexpected output: {text}")
    prefix = [n, rate, block, os_factor, profile, ms]
    blocks = (rate * ms // 1000 + block - 1) // block
    expected = blocks * block * (2 * ((n + 1) // 2) + 14 * (n // 2))
    rows = []
    for line, workers in zip(lines[:2], [1, 2]):
        fields = line.split(",")
        require(len(fields) == 16 and fields[0] == "RESULT", line)
        require(list(map(int, fields[1:7])) == prefix, line)
        require(int(fields[7]) == workers and int(fields[8]) == expected, line)
        p50, p95, p99, worst = map(float, fields[9:13])
        misses = int(fields[13])
        energy, peak = map(float, fields[14:16])
        require(all(math.isfinite(v) for v in (p50,p95,p99,worst,energy,peak)), line)
        require(0 <= p50 <= p95 <= p99 <= worst and 0 <= misses <= blocks, line)
        require(energy > 0 and 0 < peak <= 8, line)
        require((worst > 100) == (misses > 0), line)
        rows.append(dict(workers=workers, samples=expected,p50=p50,p95=p95,p99=p99,
                         worst=worst,misses=misses,min_energy=energy,max_peak=peak))
    fields = lines[2].split(",")
    require(len(fields) == 9+n and fields[0] == "PASS", lines[2])
    require(list(map(int, fields[1:7])) == prefix and int(fields[7]) == order
            and int(fields[8]) == expected, lines[2])
    hashes = fields[9:]
    require(all(re.fullmatch(r"[0-9a-f]{16}",h) for h in hashes), "Bad hash")
    require(rows[0]["min_energy"] == rows[1]["min_energy"]
            and rows[0]["max_peak"] == rows[1]["max_peak"],"Energy/peak mismatch")
    return rows, hashes

def selftest():
    # Exactly the shape of a one-instance 100ms trial (75 blocks).
    prefix="1,48000,64,2,0,100"
    valid=f"RESULT,{prefix},1,9600,1,2,3,4,0,0.1,0.2\nRESULT,{prefix},2,9600,1,2,3,4,0,0.1,0.2\nPASS,{prefix},0,9600,0123456789abcdef"
    args=(1,48000,64,2,0,100,0)
    parse(valid,*args)
    bad=[valid.replace("9600","9601",1),
         valid.replace(",1,2,3,4,",",1,3,2,4,",1),
         valid.replace(",1,2,3,4,",",1,2,3,nan,",1),
         valid.replace(",4,0,0.1,",",104,0,0.1,",1),
         valid.replace("0123456789abcdef","BAD"),
         valid.replace("PASS,","FAIL,"),
         valid.replace(",0.1,0.2",",0,0.2",1)]
    for text in bad:
        try: parse(text,*args)
        except (RuntimeError,ValueError): continue
        raise RuntimeError("Negative fixture accepted")
    print(f"Parser self-test: one positive, {len(bad)} negative passed")

def main():
    selftest()
    if len(sys.argv)==2 and sys.argv[1]=="--self-test": return
    require(len(sys.argv)==4, "Usage: session_capacity_matrix.py executable output_dir repeats")
    exe=Path(sys.argv[1]).resolve(strict=True)
    out=Path(sys.argv[2]).resolve()
    repeats=int(sys.argv[3])
    require(1<=repeats<=7,"Bad repeat count")
    out.mkdir(parents=True,exist_ok=True)
    # Distinct physical cores when possible; record actual topology rather
    # than implying two physical cores if the hosted runner exposes siblings.
    cpus=sorted(os.sched_getaffinity(0))
    require(len(cpus)>=2,"Need at least two available logical CPUs")
    def core(cpu):
        top=Path(f"/sys/devices/system/cpu/cpu{cpu}/topology")
        try: return ((top/"physical_package_id").read_text().strip(),
                     (top/"core_id").read_text().strip())
        except OSError: return ("unknown",str(cpu))
    pair=[cpus[0],next((c for c in cpus[1:] if core(c)!=core(cpus[0])),cpus[1])]
    os.sched_setaffinity(0,set(pair))
    print("Affinity:",pair,"topology:",[core(c) for c in pair],flush=True)
    (out/"affinity.json").write_text(json.dumps({"cpus":pair,"topology":[core(c) for c in pair]},indent=2))
    profiles=[(48000,64,2,0),(48000,64,2,1),(48000,64,4,1),
              (96000,64,2,0),(96000,64,4,1),(48000,128,2,1)]
    conditions=[(n,*p) for p in profiles for n in (1,4,8,16)]
    result=[]
    total_samples=0
    for n,rate,block,os_factor,profile in conditions:
        ref=None
        records=[]
        for trial in range(repeats):
            order=trial%2
            ms=1000
            key=f"{n}-{rate}-{block}-{os_factor}-{profile}-{trial}"
            rss_file=out/f"{key}.rss"
            cmd=["/usr/bin/time","-f","%M","-o",str(rss_file),str(exe),
                 *map(str,(n,rate,block,os_factor,profile,ms,order))]
            p=subprocess.run(cmd,text=True,capture_output=True,timeout=120)
            (out/f"{key}.log").write_text(p.stdout+p.stderr)
            require(p.returncode==0,f"Session capacity test failed: {key}, exit {p.returncode}")
            rows,hashes=parse(p.stdout,n,rate,block,os_factor,profile,ms,order)
            require(ref is None or ref==hashes,f"Repeated trial nondeterminism: {key}")
            ref=hashes
            rss=int(rss_file.read_text().strip())
            require(rss>0,"Missing max RSS")
            for row in rows:
                row.update(instances=n,rate=rate,block=block,oversampling=os_factor,profile=profile,
                           trial=trial,order=order,max_rss_kib=rss,hashes=";".join(hashes))
                total_samples+=row["samples"]
                records.append(row)
                result.append(row)
        for workers in [1,2]:
            group=[r for r in records if r["workers"]==workers]
            med=lambda field:statistics.median(r[field] for r in group)
            print(f"{n:2d} {rate}Hz {block} samples {os_factor}x profile={profile} workers={workers}: "
                  f"P50/P95/P99={med('p50'):.2f}/{med('p95'):.2f}/{med('p99'):.2f}% "
                  f"worst={max(r['worst'] for r in group):.2f}% "
                  f"misses={sum(r['misses'] for r in group)} RSSmax={max(r['max_rss_kib'] for r in group)/1024:.2f} MiB",flush=True)
    require(len(result)==len(conditions)*repeats*2,"Incomplete matrix")
    with (out/"session-capacity.csv").open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(result[0]))
        w.writeheader();w.writerows(result)
    print(f"PASS {len(conditions)} conditions, {len(conditions)*repeats} paired trials, "
          f"{total_samples} verified finite sample values; per-instance hashes match across worker counts and repeats.",flush=True)
    print("Timings include worker dispatch and automation; RSS is peak for both passes in each process. "
          "No timing pass threshold on shared hosted hardware. This is an offline engine session model, not DAW playback.",flush=True)

if __name__=="__main__": main()
