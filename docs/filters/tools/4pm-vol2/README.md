# 4PM LP4 Liquid refit scripts (section 15 of SHAMBIKA_4PM_VOL_FIT_20261205.md)

Python 3 with numpy, scipy and soundfile. The recordings are VOL's and are not in this repository: put the five takes in `/tmp/vol/wav/` and the scripts in `/tmp/an/` (paths are hard-coded), and build `ambika_filter_render` into `/tmp/build-eng/`.

- `hw.py`: frame tracker (pitch, RMS) and harmonic measure. `hwref.py`: hardware plateau table for takes 1-3.
- `t4.py`: splits take 4 into its 61 cutoff-code plateaus. `fitlaw.py`: pitch/level against all 61 codes.
- `model.py`, `full.py`: renders and the side-by-side table. `ev.py` + `opt.py`: the joint fit. `h2.py`: harmonic scans. `t5.py`: take 5 onset timing.
- Model parameters are passed as `AMBIKA_4PM_EXACT_*` environment variables (JSON on the command line).
- Section 16: `ev2.py` (joint objective incl. H2/H3 per cutoff code and the resonance 50/49/48 fade), `opt2.py`/`opt3.py` (fits with the C22 leak), `opt4.py` (same fit without it), `t4h.py` (take 4 harmonics per code), `saw.py` (open saw spectrum H1-H12), `summary.py` (before/after table).
