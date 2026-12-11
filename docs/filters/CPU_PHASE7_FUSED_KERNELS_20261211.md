# CPU phase 7: fused multiply-add ladder kernels, core-rate study (2026-12-11)

Cloud session, Linux, gcc 13, 4-core Xeon VM. Six voices, 2x engine rate, 48 kHz host,
256-frame blocks, `tests/perf/cpu_check`, median block cost in % of the block deadline,
base and candidate runs interleaved (min of 4-5 medians).

## Profile (before)

| card | cost | share in the filter kernel (callgrind) |
|---|---|---|
| SMR4 (2 or 4 pole) | 4.2 % | 75 % (`ProcessSix`, RK4 with five tanh per derivative) |
| 4P | 2.0 % | 60 % (`Process4PSix`) |
| SVF | 1.1 % | 41 % (`ProcessSvfSix`) |

The ladder kernels are latency-bound: one serial RK4 chain per core sample (313.6 kHz),
six voices in one AVX2 register. Merging the tanh and even-term divisions was slower
(more operations on the chain), so divisions are not the limit.

## Shipped: fused multiply-adds in the SMR4 and 4P AVX2 kernels

`AMBIKA_FMA_KERNELS` (CMake option, default ON): the tanh polynomials, RK4 sums, output
low-pass and decimator use FMA, and the feedback divide by S becomes a multiply by 1/S
(feedforward pre-scaled once per core sample). The runtime dispatch already required FMA.

| card | before | after | saving |
|---|---|---|---|
| SMR4 | 4.15-4.22 % | 3.39-3.47 % | 16-19 % |
| 4P | 1.96 % | 1.63 % | 17 % |
| SVF | 1.10 % | 1.09 % | none (unchanged, bit-identical) |

Sound: rounding-level only. Whole-engine null test, six voices, cutoff 30/60/90/120 x
resonance 0/40/63 plus resonance sweeps, SMR4 2/4 pole and 4P: residual -80 to -127 dB
below the signal; where self-oscillation is chaotic (SMR4 cutoff 120 resonance 63) the phase
wanders, but level moves at most 0.002 dB and third-octave bands at most 0.3 dB (two runs of
the hardware differ more).

Exactness: each kernel is compiled fused and unfused; `ambika_filters::SetFusedKernels(false)`
selects the unfused copy, which stays bit-identical to the scalar path. The four exact
batch tests (analog_batch, pair_filter_mixed_env, settled_4p_span, partial_hp_transition)
call it and pass unchanged. New `ambika_fused_kernel` test: fused vs unfused, 2.75 M samples,
largest difference 1.0e-4 V (-86 dB re the 2 V DAC swing), limit 5e-4 V.
`-DAMBIKA_FMA_KERNELS=OFF` renders bit-identical to before. SVF, scalar-only and
non-AVX2 builds are unchanged. All 20 engine tests pass.

## Studied, not shipped: lower core rate (owner's choice)

`-DAMBIKA_CORE_RATE_STUDY` lets env `CORE_RATE` scale the core rate (study builds only).
Tools: `tests/perf/core_rate_render`, `docs/filters/tools/core_rate_sweep.py`.

Cost with fused kernels, vs today's build:

| core rate | SMR4 | 4P | SVF |
|---|---|---|---|
| 313.6 kHz (today) | -19 % | -17 % | 0 % |
| 235.2 kHz (3/4) | -36 % | -31 % | -15 % |
| 156.8 kHz (1/2) | -53 % | -44 % | -29 % |

Parity of 3/4 against today (all cards, 94 cases, model at 2x core rate as reference):
level at most 0.02 dB, loud bands at most 1.85 dB (one case, SMR4 cutoff 80 with resonance
63 on one voice, where today's rate already differs from the reference by 1.57 dB),
pitch at most 6 cents (SMR4 2-pole whistle at cutoff 127, where today's rate is 12 cents
off the reference). 1/2 measured about the same. Both move the model slightly further from
its own high-rate reference in a few resonant cases, and the 3/4 rate only applies at the
2x engine setting (4x keeps 313.6 kHz). Not applied: needs the owner's choice, and the
filter-accuracy work may want the higher rate.
