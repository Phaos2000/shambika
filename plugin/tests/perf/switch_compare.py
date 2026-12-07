"""Measure paired engine switch setup, commit and retirement on a single CPU."""
import argparse
import csv
import io
import re
import statistics
import subprocess
from pathlib import Path

from matrix import pin_cpu

STAGES = ("initial", "up", "down")
COLUMNS = "api rate stage factor frames active latency_samples audio_hash prepare_ns critical_ns retire_ns total_ns".split()


def run(executable, rate):
    result = subprocess.run([str(executable), str(rate)], capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(f"{executable} failed at {rate} Hz: {result.stderr}")
    reader = csv.DictReader(io.StringIO(result.stdout))
    rows = list(reader)
    if reader.fieldnames != COLUMNS or tuple(row["stage"] for row in rows) != STAGES:
        raise ValueError(f"Unexpected switch output: {result.stdout}")
    for row, factor in zip(rows, (2, 4, 2)):
        if row["api"] not in {"synchronous", "prepared"} or int(row["rate"]) != rate or int(row["factor"]) != factor:
            raise ValueError(f"Wrong run configuration: {row}")
        if int(row["active"]) != 6 or int(row["frames"]) <= 0 or not re.fullmatch(r"[0-9a-f]{16}", row["audio_hash"]):
            raise ValueError(f"Incomplete audio comparison: {row}")
        parts = [int(row[k]) for k in ("prepare_ns", "critical_ns", "retire_ns", "total_ns")]
        if min(parts) < 0 or (row["stage"] != "initial" and (parts[1] == 0 or parts[3] < max(parts[:3]))):
            raise ValueError(f"Invalid timing measurements: {row}")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("repeats", type=int)
    parser.add_argument("cpu", type=int)
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("repeats must be positive")
    pin_cpu(args.cpu)
    builds = {"baseline": args.baseline.resolve(strict=True), "candidate": args.candidate.resolve(strict=True)}
    apis = {}
    with args.output.open("x", newline="") as dest:
        writer = csv.DictWriter(dest, fieldnames=["round", "build", *COLUMNS])
        writer.writeheader()
        for index, rate in enumerate((44100, 48000, 96000)):
            expected = {}
            samples = {(name, stage): [] for name in builds for stage in STAGES}
            for repeat in range(args.repeats):
                order = ("baseline", "candidate") if (repeat + index) % 2 == 0 else ("candidate", "baseline")
                for name in order:
                    for row in run(builds[name], rate):
                        if apis.setdefault(name, row["api"]) != row["api"]:
                            raise ValueError(f"Switch API changed within {name} measurements")
                        writer.writerow({"round": repeat, "build": name, **row})
                        stage = row["stage"]
                        audio = tuple(row[k] for k in ("frames", "active", "factor", "latency_samples", "audio_hash"))
                        if expected.setdefault(stage, audio) != audio:
                            raise ValueError(f"Output or latency mismatch at {rate} Hz, {stage}, {name}, round {repeat}")
                        samples[name, stage].append((int(row["critical_ns"]), int(row["total_ns"])))
                    dest.flush()
            print(f"{rate} Hz: {apis['baseline']} -> {apis['candidate']}, matched audio and latency in {args.repeats} pairs", flush=True)
            for stage in ("up", "down"):
                lock_base, total_base = map(statistics.median, zip(*samples["baseline", stage]))
                lock_new, total_new = map(statistics.median, zip(*samples["candidate", stage]))
                print(f"{rate} Hz {stage}: engine commit {lock_base / 1000:.1f} -> {lock_new / 1000:.1f} us; "
                      f"total {total_base / 1000:.1f} -> {total_new / 1000:.1f} us", flush=True)


if __name__ == "__main__":
    main()
