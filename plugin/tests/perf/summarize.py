"""Summarize matched whole-engine timing without a noisy speed threshold."""
import csv
import math
import re
import statistics
import sys
from collections import defaultdict

def main():
    with open(sys.argv[1], newline="") as source:
        rows = list(csv.DictReader(source))
    grouped = defaultdict(list)
    for row in rows:
        grouped[int(row["condition"])].append(row)
    if set(grouped) != set(range(12)):
        raise SystemExit("Expected all twelve paired conditions")
    ratios = []
    print("condition path voices stress | median base/new | P95 base/new | P99 base/new | worst base/new | misses base/new")
    for condition, group in sorted(grouped.items()):
        base = [r for r in group if r["build"] == "base"]
        cand = [r for r in group if r["build"] == "cand"]
        if len(group) != 14 or len(base) != 7 or len(cand) != 7:
            raise SystemExit(f"Missing paired trials: {condition}")
        if {int(r["round"]) for r in base} != set(range(7)) or {int(r["round"]) for r in cand} != set(range(7)):
            raise SystemExit(f"Duplicate or missing pair: {condition}")
        if len({r["hash"] for r in group}) != 1:
            raise SystemExit(f"Audio hash mismatch: {condition}")
        if not all(re.fullmatch(r"[0-9a-f]{16}", r["hash"]) for r in group):
            raise SystemExit(f"Malformed audio hash: {condition}")
        if any(r["avx2"] != "1" for r in group):
            raise SystemExit("Runner does not exercise AVX2 on both variants")
        settings = ("path", "os", "voices", "rate", "block", "stress", "direct", "blocks")
        if len({tuple(r[k] for k in settings) for r in group}) != 1:
            raise SystemExit(f"Nonmatching settings: {condition}")
        stress = condition % 2
        expected = ((0, 4, 5)[condition // 4], 4 if stress else 2,
                    1 if condition % 4 < 2 else 6, 48000, 64, stress, stress, 750)
        if tuple(int(group[0][k]) for k in settings) != expected:
            raise SystemExit(f"Unexpected benchmark settings: {condition}")
        for row in group:
            times = [float(row[k]) for k in ("median_pct", "p95_pct", "p99_pct", "max_pct")]
            if not all(math.isfinite(t) and t >= 0 for t in times) or times != sorted(times):
                raise SystemExit(f"Invalid trial timing: {condition}")
            if not 0 <= int(row["misses"]) <= int(row["blocks"]):
                raise SystemExit(f"Invalid deadline miss count: {condition}")
        def metric(key, fn=statistics.median):
            vals = [fn(float(r[key]) for r in subset) for subset in (base, cand)]
            if not all(math.isfinite(v) and v >= 0 for v in vals):
                raise SystemExit(f"Invalid timing: {condition}")
            return vals
        median = metric("median_pct")
        p95 = metric("p95_pct")
        p99 = metric("p99_pct")
        worst = metric("max_pct", max)
        misses = [sum(int(r["misses"]) for r in subset) for subset in (base, cand)]
        if min(median) <= 0:
            raise SystemExit(f"Invalid median: {condition}")
        ratios.append(median[1] / median[0])
        def pair(v): return f"{v[0]:.3f}/{v[1]:.3f}"
        r = base[0]
        print(f'{condition:2d} {r["path"]} {r["voices"]} {r["stress"]} | '
              f'{pair(median)} | {pair(p95)} | {pair(p99)} | {pair(worst)} | {misses[0]}/{misses[1]}')
    print(f"Exact hashes across {len(rows)} renders; timing values are percent of block deadline.")
    print(f"Geometric mean median ratio={statistics.geometric_mean(ratios):.6f}, worst ratio={max(ratios):.6f}")

if __name__ == "__main__":
    main()
