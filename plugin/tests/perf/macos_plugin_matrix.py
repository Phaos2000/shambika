"""Native macOS whole-VST3 A/B: Chat 3's ten Windows fixtures plus 96 kHz.

Hosted smoke is functionality only. Native real-machine qualification is a
separate invocation with fixed power conditions, no competing workload, and
matched executable and bundle hashes. The default scheduling differs from
Windows: no CPU affinity or priority elevation; see the host's CSV.
"""
import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess
import sys

PRIMARY = [
    ("mixed", 63, 1), ("mixed", 21, 0),
    ("smr4", 63, 0), ("smr2", 63, 0), ("4p", 63, 0), ("svf", 63, 0),
    ("smr4", 0, 0), ("smr2", 0, 0), ("4p", 0, 0), ("svf", 0, 0),
]
MOVING = [(patch, 63, 1) for patch in ("smr4", "smr2", "4p", "svf")]
TARGETS = {("mixed", 63, 1): 21.43, ("mixed", 21, 0): 31.73}

def sha(path):
    with path.open("rb") as f:
        h = hashlib.sha256()
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
        return h.hexdigest()

def system_info(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else None

def module(bundle):
    return (bundle / "Contents" / "MacOS" / "Shambika").resolve(strict=True)

def read_trial(path, raw, settings, expected_module, arch, paced, seconds):
    with path.open(newline="") as f:
        rows = list(csv.DictReader(f))
    if len(rows) != 1:
        raise ValueError("expected one summary row")
    r = rows[0]
    patch, rate, mask, moving = settings
    actual = (r["patch"], int(r["rate"]), int(r["block"]), int(r["os"]),
              int(r["direct_mask"]), int(r["moving"]), int(r["paced"]))
    if actual != (patch, rate, 64, 4, mask, moving, int(paced)):
        raise ValueError(f"wrong fixture: {actual}")
    if Path(r["loaded_module"]).resolve(strict=True) != expected_module or r["architecture"] != arch:
        raise ValueError("wrong loaded module or architecture")
    if r["scheduling"] != "default-qos-unpinned":
        raise ValueError("unexpected scheduling")
    n = int(r["blocks"])
    if n != rate * seconds // 64 or int(r["warm"]) != rate // 64:
        raise ValueError("wrong callback count")
    if not r["fixture_hash"] or not r["pcm_hash"] or int(r["latency"]) < 0:
        raise ValueError("missing audio identity")
    for k in ("thread_cpu_pct", "median_pct", "p99_pct", "max_pct", "worst_us"):
        r[k] = float(r[k])
        if not math.isfinite(r[k]) or r[k] < 0:
            raise ValueError(f"bad metric {k}")
    if not r["median_pct"] <= r["p99_pct"] <= r["max_pct"]:
        raise ValueError("unordered callback metrics")
    with raw.open(newline="") as f:
        trace = list(csv.DictReader(f))
    if len(trace) != n or any(int(row["frames"]) != 64 for row in trace):
        raise ValueError("raw callback trace incomplete")
    times = [int(row["host_ns"]) for row in trace]
    if any(t <= 0 for t in times):
        raise ValueError("invalid raw callback timing")
    # The host rounds nanoseconds when writing the trace. On these rates a
    # one-ns ambiguity at the boundary must not be misreported as a mismatch.
    lo = sum(t * rate > 64 * 10**9 + rate for t in times)
    hi = sum(t * rate > 64 * 10**9 - rate for t in times)
    if not lo <= int(r["overruns"]) <= hi:
        raise ValueError("raw trace deadline count mismatch")
    r["trace_sha256"] = sha(raw)
    return r

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", required=True, type=Path)
    ap.add_argument("--reference", required=True, type=Path)
    ap.add_argument("--candidate", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--seconds", type=int, default=8)
    ap.add_argument("--paced", action="store_true")
    ap.add_argument("--hosted", action="store_true", help="CI functionality only")
    ap.add_argument("--smoke", action="store_true", help="two mixed cells; no timing acceptance")
    args = ap.parse_args()
    if platform.system() != "Darwin" or platform.machine() not in ("arm64", "x86_64"):
        ap.error("run on native macOS")
    if system_info(["sysctl", "-n", "sysctl.proc_translated"]) == "1":
        ap.error("Rosetta is not native Intel qualification")
    if os.environ.get("GITHUB_ACTIONS") == "true" and not args.hosted:
        ap.error("CI must explicitly be labeled --hosted")
    if args.smoke and not args.hosted:
        ap.error("smoke is functional evidence, use --hosted")
    if not 1 <= args.reps <= 10 or not 1 <= args.seconds <= 120:
        ap.error("invalid repeats or duration")
    host = args.host.resolve(strict=True)
    bundles = {"ref": args.reference.resolve(strict=True), "opt": args.candidate.resolve(strict=True)}
    modules = {k: module(v) for k, v in bundles.items()}
    if modules["ref"] == modules["opt"]:
        ap.error("reference and candidate must be separate bundles")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    before = {k: sha(v) for k, v in modules.items()}
    arch = platform.machine()
    identity = {"architecture": arch, "hosted": args.hosted, "paced": args.paced,
                "seconds": args.seconds, "repeats": args.reps, "host": str(host),
                "host_sha256": sha(host), "modules": {k: str(v) for k, v in modules.items()},
                "module_sha256": before,
                "model": system_info(["sysctl", "-n", "hw.model"]),
                "cpu": system_info(["sysctl", "-n", "machdep.cpu.brand_string"]),
                "logical_cpus": system_info(["sysctl", "-n", "hw.logicalcpu"]),
                "os": system_info(["sw_vers"]), "power": system_info(["pmset", "-g", "batt"]),
                "scheduling": "default QoS, unpinned; paced uses 20 ms lead and 60 us final spin"}
    (out / "identity.json").write_text(json.dumps(identity, indent=2) + "\n")
    plan = [(p, rate, mask, moving) for rate in (48000, 96000)
            for p, mask, moving in PRIMARY + MOVING]
    if args.smoke:
        plan = plan[:2]
    summaries = []
    failures = []
    for i, cell in enumerate(plan):
        patch, rate, mask, moving = cell
        groups = {"ref": [], "opt": []}
        for rep in range(args.reps):
            order = ("ref", "opt") if (i + rep) % 2 == 0 else ("opt", "ref")
            for variant in order:
                name = f"{i:02d}-{rep:02d}-{variant}"
                summary, raw = out / f"{name}.csv", out / f"{name}-callbacks.csv"
                env = dict(os.environ, SHAMBIKA_HOST_CSV=str(raw))
                cmd = [str(host), str(bundles[variant]), patch, str(rate), "64", "4",
                       str(mask), str(moving), str(summary), str(args.seconds)]
                if args.paced:
                    cmd += ["paced"]
                proc = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=args.seconds + 180)
                (out / f"{name}.log").write_text(proc.stdout + proc.stderr)
                proc.check_returncode()
                groups[variant].append(read_trial(summary, raw, cell, modules[variant], arch,
                                                   args.paced, args.seconds))
        identity_fields = ("fixture_hash", "pcm_hash", "latency", "channels")
        exact = all(len({r[k] for rs in groups.values() for r in rs}) == 1 for k in identity_fields)
        stats = {v: {k: statistics.median(r[k] for r in rs) for k in
                     ("thread_cpu_pct", "median_pct", "p99_pct")} for v, rs in groups.items()}
        for v, rs in groups.items():
            stats[v].update(worst_us=max(r["worst_us"] for r in rs),
                            worst_p99_pct=max(r["p99_pct"] for r in rs),
                            overruns=sum(int(r["overruns"]) for r in rs),
                            callbacks=sum(int(r["blocks"]) for r in rs),
                            scheduled_misses=sum(int(r["scheduled_misses"]) for r in rs) if args.paced else None)
        ref_cpu = stats["ref"]["thread_cpu_pct"]
        saving = 100 * (1 - stats["opt"]["thread_cpu_pct"] / ref_cpu) if ref_cpu > 0 else None
        row = {"cell": cell, "exact_fixture_pcm_latency": exact, "stats": stats,
               "cpu_saving_pct": saving, "relative_target_pct": TARGETS.get((patch, mask, moving)),
               "real_machine_timing": not args.hosted}
        summaries.append(row)
        if not exact:
            failures.append(i)
        (out / "summary.json").write_text(json.dumps({"results": summaries, "failures": failures,
                                                       "complete": False}, indent=2) + "\n")
        print(json.dumps(row), flush=True)
    if before != {k: sha(v) for k, v in modules.items()} or identity["host_sha256"] != sha(host):
        raise RuntimeError("loaded binaries changed during the matrix")
    (out / "summary.json").write_text(json.dumps({"results": summaries, "failures": failures,
                                                   "complete": True}, indent=2) + "\n")
    return int(bool(failures))

if __name__ == "__main__":
    sys.exit(main())
