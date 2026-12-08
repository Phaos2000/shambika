"""Hosted functional A/B of the actual frozen and candidate universal engines.

Only engine renders, not the ten whole-VST3 host workloads. Native dispatch,
PCM fingerprint and latency are hard gates; CI callback times are diagnostic.
No Linux-only CPU affinity call or hosted timing acceptance threshold.
"""
import csv
import itertools
import json
from pathlib import Path
import subprocess
import sys
from realtime_matrix import OUT, parse, verify_group

def main():
    if len(sys.argv) != 5:
        raise SystemExit("usage: macos_engine_pair.py REF OPT EVIDENCE EXPECT_AVX2")
    ref, opt = (Path(x).resolve(strict=True) for x in sys.argv[1:3])
    out = Path(sys.argv[3]).resolve()
    enabled = int(sys.argv[4])
    if enabled not in (0, 1):
        raise ValueError("invalid expected dispatch")
    out.mkdir(parents=True, exist_ok=False)
    plan = [(p, 4, 6, r, b, s, s, 1000)
            for p, r, b, s in itertools.product(range(7), (48000, 96000), (64, 256), (0, 1))]
    failures = []
    with (out / "trials.csv").open("x", newline="") as f:
        w = csv.DictWriter(f, OUT)
        w.writeheader()
        for i, args in enumerate(plan):
            group = {"ref": [], "opt": []}
            for variant, binary, dispatch in (("ref", ref, 0), ("opt", opt, enabled)):
                raw = out / f"{i:03d}-{variant}.bin"
                proc = subprocess.run([str(binary), *map(str, args), str(raw)],
                                      check=True, text=True, stdout=subprocess.PIPE, timeout=120)
                row = parse(proc.stdout, args, dispatch, raw)
                group[variant].append(row)
                w.writerow(dict(phase="hosted-functional", condition=i, round=0,
                                variant=variant, raw=raw.name, **row))
                f.flush()
            result = verify_group(group, reps=1, require_exact=False)
            ok = (result["exact_audio"] and result["exact_latency"]
                  and not any(result[v][k] for v in group for k in ("allocs", "frees")))
            if not ok:
                failures.append({"condition": i, "args": args, "result": result})
            print(i, args, "PASS" if ok else "FAIL", flush=True)
    summary = {"scope": "hosted engine functionality only", "conditions": len(plan),
               "passed": len(plan) - len(failures), "expected_candidate_avx2": enabled,
               "failures": failures}
    (out / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary, indent=2))
    return int(bool(failures))

if __name__ == "__main__":
    sys.exit(main())
