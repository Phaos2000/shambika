# Ambika ladder numerical accuracy — 2026-12-06

## Scope

This is a solver-accuracy candidate, not measured hardware certification.
Only the Ambika 4P LP4 and SMR4 ladder integrators change to classical RK4.
SVF remains unchanged. The 4P resistor ratios use the nominal schematic
values without rounding the feedback and feedforward dividers. The optional
resonance tuning tables for both ladders were regenerated using the existing
whistle-table protocol, keeping the stock circuit tuning when the option is off.
Scalar, SSE and AVX2 ladder paths use the same arithmetic order.

The legacy Shruthi extra is retired at the engine boundary. A legacy project
may still contain compatibility parameter identifiers; these cannot turn a
4P card into a different circuit. Removing the legacy host parameters and
the research-only source and helpers is a separate migration step.

## Controlled software tests

| Check | Result |
|---|---|
| SVF signed BP/LP, HP/LP and DAC table; SMR4 signed tap ratios | 304 points passed; SMR4 worst relative tap error 0.000051 (previous 0.007267) |
| SVF/SMR4 nominal small-signal magnitude | 153 points; worst SVF 0.112 dB, SMR4 0.044 dB |
| Ambika 4P nominal magnitude | 115 points; 0.123 dB worst below 8 kHz, 0.422 dB worst through 16 kHz |
| 4P integration convergence, identical input/output processing, 8x finer ladder step | 9 complex-response points; worst relative 0.002844 |
| SMR4 self-oscillation convergence, same rate and 8x finer ladder step | 36 points across both taps; worst 0.313 cents and 0.0561 dB |
| Scalar vs AVX2 full and partial batches | 82,320,000 sample-exact comparisons using a Linux test-only CPUID adapter |
| Engine and note-level suites | Passed |
| Alias fold-back | Passed existing -50 dB gate; 4P worst -63.9 dB, SMR4 -132 dB class |

Before the 4P change a small-signal resonance probe at CV 240, resonance
152 overshot the nominal response by 4.59 dB. The changed solver reduces
integration error before the converter and coupling response are considered.
The high-frequency SMR4 self-oscillation discrepancy at CV 240/resonance
252 fell from about 15 cents (8x vs 32x core) to about 0.071 cents.

## Remaining gates

* Physical hardware: calibrated Ambika SVF, Ambika 4P and both SMR4 tap
  recordings with known cutoff/resonance/VCA/input conditions are required
  before claiming board-level accuracy. Shruthi 4PM takes do not qualify.
* Maximum-resonance 4P nonlinear clamp remains empirical. At resonance 252
  the same model at eight times finer step can differ by up to 12.5 cents
  and 0.48 dB. Earlier nominal diode-law experiments were not accepted;
  their much quieter and sharper oscillator is not a demonstrated
  hardware match. Do not change this limiter based only on convergence.
* CPU: a small cloud analog-only, three-round interleaved CPU-time probe
  found median RK4/control ratios 1.42–1.62 for 4P and 1.55–1.75 for SMR4
  (one or six voices, settled or moving controls). This is not the frozen
  whole-plugin CPU acceptance matrix. The candidate needs that gate and
  further cost optimization before a release. A cheaper two-derivative
  trial failed a strict convergence case and was not adopted.
* Windows/macOS/Linux CI and real host checks remain required. Do not
  treat the cloud tests or this candidate as a released build.
