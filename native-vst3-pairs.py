import csv
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys

CASES = {
    "moving-lp2-direct": ("smr2", 96000, 64, 4, 63, 1),
    "moving-lp4-direct": ("smr4", 96000, 64, 4, 63, 1),
    "moving-lp2-main": ("smr2", 96000, 64, 4, 0, 1),
    "moving-lp4-main": ("smr4", 96000, 64, 4, 0, 1),
    "mixed-direct": ("mixed", 48000, 64, 4, 63, 1),
    "mixed-main": ("mixed", 48000, 64, 4, 0, 1),
    "steady-smr4-main": ("smr4", 48000, 64, 4, 0, 0),
    "steady-svf-main": ("svf", 48000, 64, 4, 0, 0),
}
METRICS = ("thread_cpu_pct", "cycle_cpu_pct", "median_pct", "p99_pct", "worst_us")


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


host, base, donor, evidence = (Path(x).resolve() for x in sys.argv[1:])
bundles = {"base": base, "donor": donor}
modules = {arm: bundle / "Contents/x86_64-win/Shambika.vst3" for arm, bundle in bundles.items()}
evidence.mkdir()
(evidence / "identity.json").write_text(json.dumps({
    "host_sha256": sha(host),
    "modules": {arm: {"path": str(path), "sha256": sha(path)} for arm, path in modules.items()},
    "scheduling": "Normal process, Highest render thread, logical CPU 2; unpaced",
}, indent=2))

reference = {}
rows = []


def run(case, args, arm, index, capture=False):
    name = f"{case}-{index}-{arm}"
    receipt = evidence / f"{name}.csv"
    pcm = evidence / f"{name}.f32"
    trace = evidence / f"{name}-callbacks.csv"
    env = dict(os.environ)
    env.pop("SHAMBIKA_HOST_PCM", None)
    env.pop("SHAMBIKA_HOST_CSV", None)
    if capture:
        env["SHAMBIKA_HOST_PCM"] = str(pcm)
    else:
        env["SHAMBIKA_HOST_CSV"] = str(trace)
    result = subprocess.run([str(host), str(bundles[arm]), *map(str, args),
                             str(receipt), "2" if capture else "6"],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, encoding="utf-8", errors="replace", timeout=90, env=env)
    (evidence / f"{name}.log").write_text(result.stdout)
    result.check_returncode()
    with receipt.open(newline="") as f:
        row, = list(csv.DictReader(f))
    fields = ("patch", "rate", "block", "os", "direct_mask", "moving")
    if tuple(row[k] for k in fields) != tuple(map(str, args)) or row["paced"] != "0":
        raise ValueError(f"Wrong workload: {name}")
    if not os.path.samefile(row["loaded_module"], modules[arm]):
        raise ValueError(f"Wrong mapped module: {name}")
    expected_frames = 2 + 2 * args[4].bit_count()
    if int(row["channels"]) != expected_frames:
        raise ValueError(f"Wrong output channel count: {name}")
    signature = tuple(row[k] for k in ("fixture_hash", "pcm_hash", "latency", "channels"))
    if reference.setdefault((case, capture), signature) != signature:
        raise ValueError(f"Patch, PCM fingerprint or latency mismatch: {name}")
    if capture:
        size = (int(row["warm"]) + int(row["blocks"])) * args[2] * expected_frames * 4
        if pcm.stat().st_size != size:
            raise ValueError(f"Incomplete all-output float capture: {name}")
        digest = sha(pcm)
        pcm.unlink()
        return digest, int(row["latency"])
    rows.append({"case": case, "pair": index, "arm": arm, **row})
    return row


summary = {}
for case, args in CASES.items():
    original, optimized = [run(case, args, arm, "capture", capture=True) for arm in bundles]
    if original != optimized:
        raise ValueError(f"Bit-exact float capture differed: {case}")
    summary[case] = {"exact_pcm_sha256": original[0], "latency": original[1], "workload": args}

for case_index, (case, args) in enumerate(CASES.items()):
    pairs = []
    for index in range(12):
        order = ("base", "donor") if (case_index + index) % 2 == 0 else ("donor", "base")
        pairs.append({arm: run(case, args, arm, index) for arm in order})
    data = {"timing_pairs": len(pairs),
            "wall_budget_exceedances": {
                arm: sum(int(pair[arm]["overruns"]) for pair in pairs) for arm in bundles}}
    for metric in METRICS:
        base = [float(pair["base"][metric]) for pair in pairs]
        candidate = [float(pair["donor"][metric]) for pair in pairs]
        ratios = [new / old for old, new in zip(base, candidate) if old > 0]
        data[metric] = {"base": statistics.median(base), "donor": statistics.median(candidate),
                        "paired_pct": 100 * (statistics.median(ratios) - 1) if ratios else None,
                        "slower_pairs": sum(new > old for old, new in zip(base,candidate))}
    summary[case].update(data)
    print(case, json.dumps(summary[case]), flush=True)
with (evidence / "all-trials.csv").open("w", newline="") as f:
    writer = csv.DictWriter(f, fieldnames=rows[0])
    writer.writeheader()
    writer.writerows(rows)
(evidence / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
