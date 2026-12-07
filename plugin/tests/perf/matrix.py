"""Run alternating matched whole-engine A/B renders with a single pinned worker."""
import csv
import itertools
import math
import os
import statistics
import subprocess
import sys
from pathlib import Path

def pin_cpu(cpu):
    if cpu < 0:
        raise ValueError("CPU index must be nonnegative")
    if os.name != "nt":
        if cpu not in os.sched_getaffinity(0):
            raise ValueError("CPU outside allowed affinity")
        os.sched_setaffinity(0, {cpu})
        return
    import ctypes
    api = ctypes.WinDLL("kernel32", use_last_error=True)
    api.GetCurrentProcess.restype = ctypes.c_void_p
    api.SetProcessAffinityMask.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
    if cpu >= ctypes.sizeof(ctypes.c_size_t) * 8:
        raise ValueError("CPU outside current processor group")
    if not api.SetProcessAffinityMask(api.GetCurrentProcess(), 1 << cpu):
        raise ctypes.WinError(ctypes.get_last_error())

def main():
    if len(sys.argv) not in (7,9,10):
        raise SystemExit("usage: matrix.py BASE CANDIDATE RESULTS.csv REPEATS MILLISECONDS CPU [RATE BLOCK [CONDITION]]")
    base, candidate, out = map(Path, sys.argv[1:4])
    repeats, duration, cpu = map(int, sys.argv[4:7])
    rate, block = map(int, sys.argv[7:9]) if len(sys.argv) >= 9 else (48000,64)
    condition = int(sys.argv[9]) if len(sys.argv) == 10 else None
    if condition is not None and condition not in range(12):
        raise SystemExit("condition must be in 0..11")
    if repeats < 1 or not 10 <= duration <= 120000:
        raise SystemExit("invalid repeats or duration")
    pin_cpu(cpu)
    builds = {"base":base.resolve(strict=True), "cand":candidate.resolve(strict=True)}
    cells = itertools.product((0, 4, 5), (1, 6), (0, 1))
    ratios = []
    columns = "path os voices rate block stress direct avx2 blocks median_pct p95_pct p99_pct max_pct misses hash".split()
    bad = []
    with out.open("x", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(["condition", "round", "build", *columns])
        for cell, (path, voices, stress) in enumerate(cells):
            if condition is not None and cell != condition:
                continue
            params = (path, 4 if stress else 2, voices, rate, block, stress, stress, duration)
            hashes = set()
            times = {key:[] for key in builds}
            for rep in range(repeats):
                order = ("cand","base") if (cell+rep) % 2 else ("base","cand")
                for label in order:
                    result = subprocess.run([str(builds[label]), *map(str, params)],
                        stdout=subprocess.PIPE, text=True, check=True)
                    row = result.stdout.strip().split(",")
                    if len(row) != len(columns):
                        raise ValueError(result.stdout)
                    writer.writerow([cell,rep,label,*row])
                    file.flush()
                    hashes.add(row[-1])
                    times[label].append(float(row[9]))
            if len(hashes) != 1:
                bad.append(cell)
            ratios.append(statistics.median(times["cand"])/statistics.median(times["base"]))
    print(f"{len(ratios)-len(bad)}/{len(ratios)} condition hashes match, bad={bad}; "
          f"geomean median ratio={statistics.geometric_mean(ratios):.6f}, worst={max(ratios):.6f}")
    return bool(bad)

if __name__ == "__main__":
    sys.exit(main())
