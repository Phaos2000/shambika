import csv
import hashlib
import json
import math
import os
from pathlib import Path
import statistics
import struct
import subprocess
import sys

DONOR_HASH = "aa14576f63511d635abb43409a1a17753902a0b60f446e88dfd25e3621b57ee6"
CASES = {
    "mixed-32-44100": (6, 2, 6, 44100, 32, 1, 1),
    "mixed-32-48000": (6, 4, 6, 48000, 32, 1, 1),
    "mixed-32-96000": (6, 4, 6, 96000, 32, 1, 0),
    "mixed-32-192000": (6, 4, 6, 192000, 32, 1, 1),
    "cutoff-32-44100": (3, 2, 6, 44100, 32, 1, 0),
    "cutoff-32-48000": (4, 4, 6, 48000, 32, 1, 1),
    "cutoff-32-96000": (4, 4, 6, 96000, 32, 1, 1),
    "cutoff-32-192000": (4, 4, 6, 192000, 32, 1, 0),
    "cutoff-2x": (3,2,6,44100,64,1,0),
    "cutoff-4x": (4,4,6,48000,64,1,1),
    "cutoff-192": (4,4,6,192000,64,1,0),
    "release-feedback": (4,4,6,48000,64,1,0),
    "moving-lp2-direct": (3, 4, 6, 96000, 64, 2, 1),
    "moving-lp4-direct": (4, 4, 6, 96000, 64, 2, 1),
    "steady-192": (4, 4, 6, 192000, 64, 0, 1),
    "steady-32": (4, 4, 6, 48000, 32, 0, 0),
    "steady-128": (4, 4, 6, 48000, 128, 0, 0),
    "moving-lp4-main": (4, 4, 6, 96000, 64, 2, 0),
    "mixed-direct": (6, 4, 6, 48000, 64, 1, 1),
    "mixed-main": (6, 4, 6, 48000, 64, 1, 0),
    "steady-smr4-main": (4, 4, 6, 48000, 64, 0, 0),
    "steady-smr4-direct": (4, 4, 6, 48000, 64, 0, 1),
    "steady-lp2-2x": (3, 2, 6, 44100, 64, 0, 0),
    "mixed-direct-2x": (6, 2, 6, 44100, 64, 1, 1),
    "mixed-main-96": (6, 4, 6, 96000, 64, 1, 0),
    "four-lp4-main": (5, 4, 6, 96000, 64, 1, 0),
    "four-lp4-direct": (5, 4, 6, 96000, 64, 1, 1),
    "four-lp4-2x": (5, 2, 6, 48000, 64, 0, 0),
    "steady-svf-main": (0, 4, 6, 48000, 64, 0, 0),
}


PAIRS = int(os.getenv("PAIRS","6"))
if os.getenv("FOCUS"):
    CASES = {name: CASES[name] for name in os.getenv("FOCUS").split(",")}


def sha(path):
    with path.open("rb") as source:
        return hashlib.sha256(source.read()).hexdigest()


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"Expected one match: {old}")
    return source.replace(old, new)


def prepare(baseline, candidate, patch):
    if sha(patch) != DONOR_HASH:
        raise ValueError("Unexpected donor patch hash")
    for root in (baseline, candidate):
        subprocess.run(["git", "apply", "--include=plugin/tests/perf/*", str(patch)], cwd=root, check=True)
        test = root / "plugin/tests/perf/realtime_check.cc"
        src = test.read_text()
        src = replace_once(src, '#include <vector>', '#include <vector>\n#include <time.h>')
        src = replace_once(src, 'using Clock = std::chrono::steady_clock;', '''using Clock = std::chrono::steady_clock;
static uint64_t wall_ns() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
      Clock::now().time_since_epoch()).count();
}
static uint64_t thread_ns() {
  timespec t{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) != 0) std::abort();
  return uint64_t(t.tv_sec) * 1000000000 + t.tv_nsec;
}''')
        src = replace_once(src, 'voices!=6 || block!=64 || direct!=1 || ms<500',
                           'voices!=6 || block!=64 || ms<500')
        src = replace_once(src, 'savePcm && (!sweeping || ms>10000)', 'savePcm && ms>10000')
        src = replace_once(src, 'direct>1 || direct!=int(stress!=0)', 'direct>1')
        src = replace_once(src, 'if(b%64==0)', 'if(direct && b%64==0)')
        src = replace_once(src, '  for(int b=0;b<count;++b) {',
                           '  const auto now = std::getenv("SHAMBIKA_AB_THREAD_CLOCK") ? thread_ns : wall_ns;\n'
                           '  for(int b=0;b<count;++b) {')
        src = replace_once(src, 'const auto start=Clock::now();', 'const auto start=now();')
        src = replace_once(src, 'std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count()',
                           'now()-start')
        src = replace_once(src, 'rate!=48000 && rate!=96000', 'rate!=48000 && rate!=96000 && rate!=192000')
        src = replace_once(src, 'block!=64 && block!=256', 'block!=32 && block!=64 && block!=128 && block!=256')
        if os.name == 'nt':
            # Wall samples only on Windows. Do not label coarse thread
            # accounting or raw cycle counts as nanosecond durations.
            a = src.index('static uint64_t thread_ns() {')
            b = src.index('}',src.index('return uint64_t(t.tv_sec)',a))
            src = src[:a] + 'static uint64_t thread_ns() { std::abort(); }' + src[b+1:]
        src=replace_once(src, '  std::array<int,6> notes=', """  const bool release_feedback = std::getenv("RELEASE_FEEDBACK") != nullptr;
  if (std::getenv("CUTOFF_ONLY"))
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,0);
  std::array<int,6> notes=""")
        src=replace_once(src,'      render();',
                         """      if (release_feedback && b%32==0)
        part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,(b/32)%2?60:0);
      render();""")
        test.write_text(src)
        cmake = test.parent / "CMakeLists.txt"
        cmake.write_text(cmake.read_text()+"""
add_executable(switches "${CMAKE_CURRENT_SOURCE_DIR}/../../../../switches.cc")
target_compile_features(switches PRIVATE cxx_std_20)
target_link_libraries(switches PRIVATE ambika_engine)
""")
    # Keep the independent SMR4 and 4P kernels between the mixed and SVF code identical.
    def other_kernels(root):
        data=(root / "plugin/engine/ambika_filters_avx2.cc").read_bytes()
        return data[data.index(b"template bool VoiceFilter::ProcessMixedLadderPairs<false>"):data.index(b"bool VoiceFilter::ProcessSvfSix(")].rsplit(b"template<int Count",1)[0]
    assert other_kernels(baseline)==other_kernels(candidate)
    for path in ("plugin/tests/perf/realtime_check.cc",
                 "plugin/tests/perf/smr_resonance_release.cc"):
        if sha(baseline / path) != sha(candidate / path):
            raise ValueError(f"Arms must have identical frozen source or harness: {path}")


def bench(baseline, candidate, root):
    cpu = "native scheduler, no affinity override"
    root.mkdir()
    runners = {"base": baseline, "donor": candidate}
    (root / "runners.json").write_text(json.dumps({
        "cpu": cpu, "hashes": {name: sha(path) for name, path in runners.items()}
    }))
    reference = {}
    trials = []
    environment = {k: v for k, v in os.environ.items() if k != "SHAMBIKA_AB_THREAD_CLOCK"}

    def run(case, fixture, arm, kind, index, duration):
        label = f"{case}-{kind}-{index}-{arm}"
        raw = root / (label + ".ns")
        pcm = root / (label + ".f32")
        args = (*fixture, duration)
        env = environment if kind != "thread" else {**environment, "SHAMBIKA_AB_THREAD_CLOCK": "1"}
        if case.startswith("cutoff-"): env={**env,"CUTOFF_ONLY":"1"}
        if case=="release-feedback": env={**env,"RELEASE_FEEDBACK":"1"}
        process = subprocess.run([str(runners[arm]), *map(str, args), str(raw),
                                  *([str(pcm)] if kind == "pcm" else [])],
                                 capture_output=True, text=True, env=env, timeout=60)
        (root / (label + ".log")).write_text(process.stdout + process.stderr)
        process.check_returncode()
        row = process.stdout.strip().split(",")
        count = math.ceil(fixture[3] * duration / (1000 * fixture[4]))
        if (len(row) != 16 or tuple(map(int, row[:8])) != args or row[8] not in ("0","1")
                or int(row[9]) != count or row[10:12] != ["0", "0"]
                or not math.isfinite(float(row[14])) or float(row[14]) <= 0):
            raise ValueError((label, row))
        trace = tuple(line for line in process.stderr.splitlines() if line.startswith("RESONANCE,"))
        # Both sides render identical native spans. All internal timing
        # witnesses must match, including the floating resonance hash.
        if reference.setdefault((case,duration,arm),trace) != trace:
            raise ValueError(f"Non-repeatable resonance: {label}")
        expected = (row[8], row[13], row[14], row[15], trace)
        if fixture[5] == 2 and len(trace) != 6:
            raise ValueError(f"Missing active six-voice resonance witness: {label}")
        if reference.setdefault((case, duration), expected) != expected:
            raise ValueError(f"PCM, latency or resonance trace mismatch: {label}")
        if kind == "pcm":
            if pcm.stat().st_size != count * 14 * fixture[4] * 4:
                raise ValueError(f"Incomplete PCM: {label}")
            digest = sha(pcm)
            pcm.unlink()
            return {"sha256": digest, "latency": int(row[15])}
        times = sorted(t[0] for t in struct.iter_unpack("<Q", raw.read_bytes()))
        over = sum(t * fixture[3] > fixture[4] * 10**9 for t in times)
        if len(times) != count or times[0] <= 0 or over != int(row[12]):
            raise ValueError(f"Invalid callback timing data: {label}")
        return {"mean_us": statistics.mean(times) / 1000,
                "p50_us": times[math.ceil(len(times) * .50) - 1] / 1000,
                "p99_us": times[math.ceil(len(times) * .99) - 1] / 1000,
                "max_us": times[-1] / 1000, "budget_exceedances": over}

    summary = {}
    for case, fixture in CASES.items():
        captures = [run(case, fixture, arm, "pcm", 0, 1500) for arm in runners]
        base_pcm = captures[0]
        if any(pcm != base_pcm for pcm in captures[1:]):
            raise ValueError(f"All-bus float capture mismatch: {case}")
        summary[case] = {"pcm": base_pcm, "workload": fixture}
    print("PASS all-bus renders, latency and resonance witnesses", flush=True)
    (root / "identity.json").write_text(json.dumps(summary, indent=2))
    if os.environ.get("CHECK_ONLY"): return
    for kind in (("wall",) if os.name=="nt" else ("wall", "thread")):
        for case_index, (case, fixture) in enumerate(CASES.items()):
            pairs = []
            for index in range(PAIRS):
                order = list(runners)
                if (index+case_index+int(os.getenv("REVERSE","0")))%2: order.reverse()
                pair = {}
                for arm in order:
                    row = run(case, fixture, arm, kind, index, 1500)
                    trials.append({"case": case, "clock": kind, "pair": index, "arm": arm, **row})
                    pair[arm] = row
                pairs.append(pair)
            def delta(a,b,metric):
                ratios = [p[b][metric]/p[a][metric] for p in pairs]
                return [round((statistics.median(ratios)-1)*100,3),sum(r>1 for r in ratios)]
            result = {"effects": {
                f"{a}-to-{b}": {m:delta(a,b,m) for m in ("mean_us","p99_us")}
                for a,b in (("base","donor"),)}}
            for metric in ("mean_us", "p50_us", "p99_us", "max_us"):
                result[metric] = {
                    **{arm: statistics.median(p[arm][metric] for p in pairs) for arm in runners},
                    "paired_pct": 100 * (statistics.median(
                        p["donor"][metric] / p["base"][metric] for p in pairs) - 1),
                    "slower_pairs": sum(p["donor"][metric] > p["base"][metric] for p in pairs),
                }
            result["budget_exceedances"] = {
                arm: sum(p[arm]["budget_exceedances"] for p in pairs) for arm in runners}
            summary[case][kind] = result
            print(case, kind, json.dumps(result["effects"]), flush=True)
    with (root / "trials.csv").open("w", newline="") as out:
        writer = csv.DictWriter(out, fieldnames=trials[0])
        writer.writeheader()
        writer.writerows(trials)
    (root / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")


if sys.argv[1] == "prepare":
    prepare(*(Path(arg).resolve(strict=True) for arg in sys.argv[2:]))
elif sys.argv[1] == "bench":
    bench(*(Path(arg).resolve() for arg in sys.argv[2:]))
else:
    raise SystemExit("Expected prepare or bench")
