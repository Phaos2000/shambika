#!/usr/bin/env python3
"""Parity sweep for the Mission core rate cut.

Needs a render binary built with -DAMBIKA_MISSION_RATE_STUDY.
Renders every Liquid/MS/Wobbly non-phaser pole mix at core-rate factors
1.5 (candidate), 2 (current default) and 4 (high-rate reference), and
compares the candidate with the default.

usage: sweep.py <render-binary> <outdir> [jobs]
"""
import itertools, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from scipy.signal import get_window

RATE = 48000
FLAVOURS = {0: "Liquid", 1: "MS", 2: "Wobbly"}
MIXES = {0: "LP4", 1: "LP3", 2: "LP2", 3: "LP1", 4: "HP1", 5: "HP2", 6: "HP3",
         7: "BP2", 8: "BP4", 9: "NOTCH", 11: "HP2+LP1", 12: "HP3+LP1",
         13: "NOTCH+LP1"}
FACTORS = ["1.5", "2", "4"]


def cases():
    for c in (20, 40, 60, 80, 100, 110, 120, 127):
        yield f"self_c{c}", dict(shape=0, note=64, resonance=63, cutoff=c, seconds=2.5)
    for note, c, r in itertools.product((36, 60), (30, 60, 90, 120), (0, 40, 63)):
        yield f"saw_n{note}_c{c}_r{r}", dict(shape=1, note=note, resonance=r, cutoff=c, seconds=2.0)


def render(binary, out, flavour, mix, factor, args):
    path = os.path.join(out, f"f{flavour}_m{mix}_x{factor}_{args[0]}.f32")
    if not os.path.exists(path):
        kv = [f"{k}={v}" for k, v in args[1].items()]
        env = dict(os.environ, MISSION_RATE=factor)
        subprocess.run([binary, path, "card=1", "4pm=1", f"flavour={flavour}",
                        f"polemix={mix}"] + kv, env=env, check=True,
                       stdout=subprocess.DEVNULL)
    x = np.fromfile(path, dtype=np.float32).astype(np.float64)
    return x[-RATE:]          # last second


def spectrum(x):
    w = get_window("blackmanharris", len(x))
    s = np.abs(np.fft.rfft(x * w)) / np.sum(w) * 2
    return s


def peak_hz(s):
    k = int(np.argmax(s[5:])) + 5
    if 0 < k < len(s) - 1:
        a, b, c = np.log(s[k - 1] + 1e-30), np.log(s[k] + 1e-30), np.log(s[k + 1] + 1e-30)
        d = 0.5 * (a - c) / (a - 2 * b + c) if (a - 2 * b + c) != 0 else 0.0
    else:
        d = 0.0
    return (k + d) * RATE / (2 * (len(s) - 1))


EDGES = 20.0 * 2 ** (np.arange(0, 30) / 3.0)   # third octaves 20 Hz .. 20 kHz


def bands(s):
    f = np.arange(len(s)) * (RATE / 2) / (len(s) - 1)
    p = s ** 2
    out = []
    for lo, hi in zip(EDGES[:-1], EDGES[1:]):
        m = (f >= lo) & (f < hi)
        out.append(10 * np.log10(np.sum(p[m]) + 1e-30))
    return np.array(out)


def db(x):
    return 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-30)


def compare(a, b, self_osc):
    """a = candidate, b = default. Returns metrics and pass/fail reasons."""
    sa, sb = spectrum(a), spectrum(b)
    la, lb = db(a), db(b)
    m = {"level_db": round(la - lb, 3), "level": round(lb, 1)}
    fails = []
    if lb < -80 and la < -80:
        return m, fails          # both silent
    if abs(la - lb) > 0.3:
        fails.append("level")
    if self_osc:
        fa, fb = peak_hz(sa), peak_hz(sb)
        cents = 1200 * np.log2(fa / fb) if fa > 0 and fb > 0 else 0.0
        m["pitch_hz"] = round(fb, 2)
        m["cents"] = round(float(cents), 2)
        if abs(cents) > 2.0:
            fails.append("pitch")
    ba, bb = bands(sa), bands(sb)
    ref = max(bb.max(), ba.max())
    loud = bb > ref - 40
    quiet = (bb > ref - 60) & ~loud
    d = np.abs(ba - bb)
    m["band_loud_db"] = round(float(d[loud].max()) if loud.any() else 0.0, 2)
    m["band_quiet_db"] = round(float(d[quiet].max()) if quiet.any() else 0.0, 2)
    if m["band_loud_db"] > 1.0:
        fails.append("bands")
    if m["band_quiet_db"] > 3.0:
        fails.append("quiet-bands")
    # New tones: candidate bands that rise above -60 dB re the loudest band
    # where the default stays below it.
    new = (ba > ref - 60) & (bb < ref - 66)
    if new.any():
        fails.append("new-tones")
        m["new_tone_bands_hz"] = [round(float(EDGES[i])) for i in np.where(new)[0]]
    return m, fails


def main():
    binary, out = sys.argv[1], sys.argv[2]
    jobs = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    os.makedirs(out, exist_ok=True)
    work = [(f, mx, x, c) for f in FLAVOURS for mx in MIXES for x in FACTORS for c in cases()]
    with ThreadPoolExecutor(jobs) as ex:
        list(ex.map(lambda w: render(binary, out, *w), work))
    results = []
    for f in FLAVOURS:
        for mx in MIXES:
            for c in cases():
                cut = render(binary, out, f, mx, "1.5", c)
                base = render(binary, out, f, mx, "2", c)
                ref = render(binary, out, f, mx, "4", c)
                self_osc = c[0].startswith("self")
                m, fails = compare(cut, base, self_osc)
                mr, fails_ref = compare(base, ref, self_osc)   # default vs reference
                results.append(dict(flavour=FLAVOURS[f], mix=MIXES[mx], case=c[0],
                                    cut_vs_default=m, fails=fails,
                                    default_vs_ref=mr, default_ref_fails=fails_ref))
    json.dump(results, open(os.path.join(out, "sweep.json"), "w"), indent=1)
    # Summary per flavour/mix.
    print(f"{'flavour':8} {'mix':10} {'fail':>5} {'maxc':>6} {'maxdB':>6} {'band':>6}  reasons | default-vs-4x fails")
    for f in FLAVOURS.values():
        for mx in MIXES.values():
            rs = [r for r in results if r["flavour"] == f and r["mix"] == mx]
            nf = sum(1 for r in rs if r["fails"])
            nr = sum(1 for r in rs if r["default_ref_fails"])
            maxc = max(abs(r["cut_vs_default"].get("cents", 0)) for r in rs)
            maxl = max(abs(r["cut_vs_default"]["level_db"]) for r in rs)
            maxb = max(r["cut_vs_default"].get("band_loud_db", 0) for r in rs)
            reasons = sorted({x for r in rs for x in r["fails"]})
            print(f"{f:8} {mx:10} {nf:5d} {maxc:6.2f} {maxl:6.2f} {maxb:6.2f}  {','.join(reasons)} | {nr}")


if __name__ == "__main__":
    main()
