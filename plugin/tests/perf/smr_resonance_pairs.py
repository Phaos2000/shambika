"""Alternate two whole-engine builds on six moving-resonance SMR4s, then compare PCM."""
import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import statistics
import struct
import subprocess

p = argparse.ArgumentParser()
p.add_argument("production", type=Path); p.add_argument("candidate", type=Path)
p.add_argument("output", type=Path)
p.add_argument("--cpu", type=int, default=2)
p.add_argument("--repeats", type=int, default=7)
p.add_argument("--ms", type=int, default=2000)
p.add_argument("--allow-audio-differences", action="store_true",
               help="For unqualified approximations; still require exact controls, timing protocol and latency")
args = p.parse_args()
if not (500 <= args.ms <= 10000 and args.repeats >= 1):
    p.error("duration must be 500..10000 ms; repeats must be positive")
os.sched_setaffinity(0,{args.cpu})
out = args.output.resolve()
out.mkdir(parents=True,exist_ok=False)
variants = {"production": args.production.resolve(strict=True), "candidate": args.candidate.resolve(strict=True)}
def sha(path):
    with path.open('rb') as f: return hashlib.file_digest(f,"sha256").hexdigest()
(out/"identities.json").write_text(json.dumps({k:{"path":str(v),"sha256":sha(v)} for k,v in variants.items()},indent=2))
measurements=[]
summaries=[]
for mode in (3,4):
    args8 = (mode,4,6,96000,64,2,1,args.ms)
    signatures={}
    trace_ref=None
    for trial in range(args.repeats+1):
        capture=trial==args.repeats
        order=("production","candidate") if (trial + mode)%2==0 else ("candidate","production")
        for name in order:
            label=f"smr{2 if mode==3 else 4}-{name}-"+("capture" if capture else f"trial{trial}")
            raw=out/(label+".ns.bin"); pcm=out/(label+".f32")
            process=subprocess.run([str(variants[name]),*map(str,args8),str(raw),*([str(pcm)] if capture else [])],
                                   capture_output=True,text=True,timeout=90)
            (out/(label+".log")).write_text(process.stdout+process.stderr)
            process.check_returncode()
            line=process.stdout.strip().split(",")
            if (len(line)!=16 or tuple(map(int,line[:8]))!=args8 or line[8]!="1" or
                    int(line[9])!=math.ceil(96*args.ms/64) or line[10:12]!=["0","0"] or
                    not (math.isfinite(float(line[14])) and float(line[14])>0)):
                raise ValueError((label,line))
            trace=tuple(row for row in process.stderr.splitlines() if row.startswith("RESONANCE,"))
            if len(trace)!=6 or (trace_ref is not None and trace!=trace_ref): raise ValueError((label,trace_ref,trace))
            trace_ref=trace
            signature=(line[13],line[14],line[15])
            if name in signatures and signatures[name]!=signature: raise ValueError((label,signature))
            signatures[name]=signature
            data=raw.read_bytes()
            if len(data)!=int(line[9])*8: raise ValueError(label+" bad raw length")
            times=sorted(t[0] for t in struct.iter_unpack("<Q",data))
            misses=sum(ns*96000>64*10**9 for ns in times)
            if times[0]<=0 or misses!=int(line[12]): raise ValueError(label+" bad timing data")
            if capture:
                if pcm.stat().st_size!=len(times)*14*64*4: raise ValueError(label+" incomplete PCM")
                continue
            us=lambda q:times[math.ceil(q*len(times))-1]/1000
            measurements.append(dict(tap=2 if mode==3 else 4,trial=trial,variant=name,
                                     mean_us=statistics.mean(times)/1000,p50_us=us(.5),p95_us=us(.95),
                                     p99_us=us(.99),max_us=times[-1]/1000,misses=misses,
                                     pcm_hash=line[13],latency=int(line[15])))
    if signatures['production'][2]!=signatures['candidate'][2]: raise ValueError('latency differs')
    tap = 2 if mode==3 else 4
    raw_pcm_files=[out/f"smr{tap}-{name}-capture.f32" for name in variants]
    hashes=[sha(f) for f in raw_pcm_files]
    identical=(hashes[0]==hashes[1] and signatures['production']==signatures['candidate'])
    if not identical and not args.allow_audio_differences: raise ValueError(f'LP{tap} PCM mismatch')
    rows={k:[r for r in measurements if r['tap']==tap and r['variant']==k] for k in variants}
    stats={}
    for stat in ('mean_us','p50_us','p95_us','p99_us','max_us'):
        a,b=(statistics.median(r[stat] for r in rows[k]) for k in variants)
        ratios=[c[stat]/a_[stat] for a_,c in zip(rows['production'],rows['candidate'])]
        stats[stat]={'production':a,'candidate':b,'paired_change_pct':100*(statistics.median(ratios)-1)}
    summaries.append(dict(tap=tap,latency=int(signatures['production'][2]),identical_pcm=identical,
                          sha256=hashes,voice_traces=trace_ref,statistics=stats,
                          misses={k:sum(r['misses'] for r in rows[k]) for k in variants}))
    (out/'summary.json').write_text(json.dumps(summaries,indent=2))
with (out/'measurements.csv').open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=measurements[0].keys());w.writeheader();w.writerows(measurements)
