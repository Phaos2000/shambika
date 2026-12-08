"""Exact same-host engine pairs; timings on shared runners are diagnostic."""
import csv
import itertools
import json
from pathlib import Path
import statistics
import subprocess
import sys
from realtime_matrix import OUT, parse, verify_group

def main():
    if len(sys.argv) not in (5, 6):
        raise SystemExit("usage: macos_engine_pair.py REF OPT EVIDENCE EXPECT_AVX2 [REPS=1]")
    ref, opt = (Path(x).resolve(strict=True) for x in sys.argv[1:3])
    out = Path(sys.argv[3]).resolve()
    enabled = int(sys.argv[4])
    reps = int(sys.argv[5]) if len(sys.argv) == 6 else 1
    if enabled not in (0, 1) or not 1 <= reps <= 7:
        raise ValueError("invalid dispatch or repeat count")
    out.mkdir(parents=True, exist_ok=False)
    plan = [(p, 4, 6, r, b, s, s, 1000)
            for p, r, b, s in itertools.product(range(7), (48000, 96000), (64, 256), (0, 1))]
    failures, results = [], []
    bins, dispatch = {"ref": ref, "opt": opt}, {"ref": 0, "opt": enabled}
    with (out / "trials.csv").open("x", newline="") as f:
        w = csv.DictWriter(f, OUT)
        w.writeheader()
        for i, args in enumerate(plan):
            group = {"ref": [], "opt": []}
            for rep in range(reps):
                order = ("ref", "opt") if (i + rep) % 2 == 0 else ("opt", "ref")
                for variant in order:
                    raw = out / f"{i:03d}-{rep}-{variant}.bin"
                    proc = subprocess.run([str(bins[variant]), *map(str, args), str(raw)],
                                          check=True, text=True, stdout=subprocess.PIPE, timeout=120)
                    row = parse(proc.stdout, args, dispatch[variant], raw)
                    group[variant].append(row)
                    w.writerow(dict(phase="hosted-diagnostic", condition=i, round=rep,
                                    variant=variant, raw=raw.name, **row))
                    f.flush()
            result = verify_group(group, reps=reps, require_exact=False)
            ok = (result["exact_audio"] and result["exact_latency"]
                  and not any(result[v][k] for v in group for k in ("allocs", "frees")))
            result.update(condition=i, args=args, passed=ok,
                          paired_median_ratio=statistics.median(
                              right["median_pct"] / left["median_pct"]
                              for left, right in zip(group["ref"], group["opt"])),
                          slower_pairs=sum(right["median_pct"] > left["median_pct"]
                                           for left, right in zip(group["ref"], group["opt"])),
                          callbacks={v: sum(x["blocks"] for x in group[v]) for v in group})
            results.append(result)
            if not ok:
                failures.append(i)
            print(i, args, "PASS" if ok else "FAIL", result["paired_median_ratio"], flush=True)
            (out / "cells.json").write_text(json.dumps(results, indent=2) + "\n")
    summary = {"scope": "hosted engine diagnostic timing; exactness is a hard gate",
               "conditions": len(plan), "repeats": reps, "passed": len(plan)-len(failures),
               "expected_candidate_avx2": enabled, "failures": failures}
    for label, paths in (("smr4", (3,4)), ("mixed", (6,)), ("control", (0,1,2,5)), ("all", tuple(range(7)))):
        cells = [r for r in results if r["args"][0] in paths]
        summary[label] = {
            "cells": len(cells),
            "median_of_paired_ratios": statistics.median(r["paired_median_ratio"] for r in cells),
            "geomean_of_paired_ratios": statistics.geometric_mean(r["paired_median_ratio"] for r in cells),
            "slower_pairs": sum(r["slower_pairs"] for r in cells),
            "overruns": {v: sum(r[v]["misses"] for r in cells) for v in ("ref","opt")},
            "callbacks": {v: sum(r["callbacks"][v] for r in cells) for v in ("ref","opt")}}
    (out / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary, indent=2))
    return int(bool(failures))

if __name__ == "__main__":
    sys.exit(main())
