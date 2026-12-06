# Shambika 4PM: component-identified diode and capacitance audit
2026-12-03 — experimental, not a production change.

## Component identity and provenance

The preserved 2015 TubeOhm 4-Pole Mission BOM
(https://www.tubeohm.com/wa_files/4pm-bom.pdf) identifies D2/D3 as
1N4148 (Mouser 78-1N4148-TAP), D4/D5 as 2.4 V 1N5221B
(Mouser 78-1N5221B), IC10 as CD4053BE (an alternative supplier entry
lists 74HC4053). This supports the previously connectivity-verified
antiparallel silicon and series-opposed Zener configuration. It does
not identify the actual manufacturer/lot fitted to any particular board.

Sources for alternative nominal models:
- Vishay 1N4148 SPICE technical parameters, document 85547 (2003):
  https://datasheet.datasheetarchive.com/originals/library/Datasheet-028/DSA00500384.pdf
  (IS 5.94633 nA, N 1.90777, CJO 3.92 pF; explicit series and thermal model).
- Diodes Incorporated 1N5221B model preserved in the KiCad spice library:
  separate forward and reverse diode primitives; forward IS 85.8 pA,
  N 1.10, CJO 388 pF, reverse IS 17.2 fA, N 3.00, RS 26.1 ohm.
  This is not a confirmed Vishay model or fitted-part measurement.
- Microsemi/Microchip 1N5221B-family datasheet capacitance graph: typical
  low-voltage devices have roughly 400 pF per junction near zero reverse
  bias, corroborating the order of magnitude, not an exact tolerance.
  The nominal Zener rating is specified at 20 mA, not the microampere
  integrator operating current.

## Independent component reference

Reconstructed reduced-order buffered core and corrected input/resonance/
output/VCA network from the preceding netlist correction. The two actual
diode connections, selected 10/220 pF capacitor, nominal assumed 180 ohm
on switch and 4 pF off feedthrough appear explicitly. No behavioral
clamp stands in for the selected diode pair. Buffer/OTA and switching
models remain idealized; this is component-model simulation, not
bench capture. No claims about exact CD4053 parasitics are made.

| DC pair current | MS/Whacky voltage | Liquid/Wobbly voltage |
|---:|---:|---:|
| 0.01 uA | 0.03750 V | 1.16487 V |
| 0.1 uA | 0.13939 V | 1.40947 V |
| 1 uA | 0.25355 V | 1.65387 V |
| 10 uA | 0.37036 V | 1.89995 V |
| 100 uA | 0.50114 V | 2.16266 V |
| 1000 uA | 0.77740 V | 2.59231 V |

Zero-bias 1 kHz pair admittance: silicon 0.242833 uS, 7.84145 pF;
Zener 0.001776 uS, 193.99996 pF. Zener 100 Hz conductance
0.001512 uS (resistive loss increases with frequency).
At 384 Hz nominal cutoff, G=2*pi*f*220 pF=0.531 uS: the silicon
conductance is already a material fraction of the integrator G. Conversely
the modeled Zener pair capacitance is nearly the main 220 pF capacitor
and vastly exceeds 10 pF. A fixed 0.65/3.1 V limiting threshold omits
both effects. A 2.4 V nameplate does not establish a 3.1 V clamp
at integrator currents.

## Small-signal loop implication

Using linearized first-cell transfer G/(G+g+sC), with selected and
off-coupled capacitance, and three identical unit-rate later cells,
solve the phase equation atan(x*b/a)+3*atan(x)=pi, where
a=1+g/G, b=C/220 pF, x=fosc/fnom. Critical loop gain is
hypot(a,x*b)*(1+x^2)^(3/2).

| Nominal cutoff Hz | MS 10 pF critical gain | MS 220 pF | Liquid 10 pF | Liquid 220 pF |
|---:|---:|---:|---:|---:|
| 48 | 34.733 | 24.320 | 4.094 | 4.424 |
| 192 | 13.075 | 8.106 | 4.025 | 4.369 |
| 768 | 7.816 | 4.933 | 4.007 | 4.355 |
| 3072 | 6.534 | 4.229 | 4.003 | 4.352 |
| 6144 | 6.322 | 4.115 | 4.002 | 4.351 |

With nominal maximum loop gain 16, an MS low-cutoff threshold
can be unreachable in this model. The ideal fast-cell (10 pF only)
predicts roughly 7.079 critical gain and x=1.637 independent of
cutoff. In the component model Liquid 10 pF x is about 1.01,
not 1.64. These are linearized predictions, independent of musical
spectra, not observed self-oscillation thresholds on physical hardware.
A published ideal pole-mixing equation can be correct as an ideal
approximation without predicting real diode-loaded responses.

## Nonlinear solver experiment

I(V) and local C(V) derived from DC and AC SPICE at 10 mV spacing,
selected switch included. Approximate each segment with a linear
current law and midpoint capacitance; analytically integrate it to
the next voltage breakpoint or the end of the step. Silicon C uses
constant zero-bias capacitance rather than treating thermal admittance
as static capacitance. Other branch off feedthrough approximated as
a constant equivalent series capacitance. A midpoint update couples
first-cell state to the remaining three stages and feedback.
The independent double-precision test uses 1.2544 MHz integration,
not the production plug-in sample rate.

0.5 V sinusoidal drive at fc/4; loop gain 16; corrected output level
including VCA, RMS dBV over the last eight steady-state cycles.
Nominal cap10 represents LP3, cap220 LP4; no SFM/wobble in this
independent comparison. All comparisons use the same nominal
component model; they are not independent physical measurements.

| Branch/cap pF | Cutoff Hz | Detailed SPICE dBV | Reduced dBV | Delta dB |
|---|---:|---:|---:|---:|
| ms/10 | 192 | -20.2143 | -20.2279 | -0.0136 |
| ms/10 | 768 | -16.5711 | -16.6018 | -0.0308 |
| ms/10 | 3072 | -13.8305 | -13.9059 | -0.0754 |
| ms/10 | 6144 | -12.7086 | -12.8413 | -0.1328 |
| ms/220 | 192 | -16.5676 | -16.5793 | -0.0117 |
| ms/220 | 768 | -12.2113 | -12.2089 | +0.0025 |
| ms/220 | 3072 | -9.3963 | -9.4195 | -0.0232 |
| ms/220 | 6144 | -8.2664 | -8.3619 | -0.0955 |
| liq/10 | 192 | 4.7777 | 4.8967 | +0.1190 |
| liq/10 | 768 | 5.5881 | 5.6731 | +0.0850 |
| liq/10 | 3072 | 6.2981 | 6.3985 | +0.1004 |
| liq/10 | 6144 | 6.6545 | 6.6634 | +0.0089 |
| liq/220 | 192 | 6.5204 | 6.5491 | +0.0286 |
| liq/220 | 768 | 7.2899 | 7.3237 | +0.0338 |
| liq/220 | 3072 | 7.9764 | 7.9958 | +0.0194 |
| liq/220 | 6144 | 8.2114 | 8.1808 | -0.0306 |

Median absolute error 0.03070 dB; RMS error across the sixteen
RMS-level comparisons 0.06570 dB; maximum absolute error 0.13277 dB.
First cell SPICE peak silicon 0.096 to 0.381 V, Zener 1.681 to
2.082 V. This supports the current-dependent simplification for
these particular model conditions; not a THD, alias, noise, full
pole-mix grid or measured hardware validation.

Switch sensitivity: jointly varied assumed on resistance/off capacitance
(60 ohm/0.1 pF; 180 ohm/4 pF; 400 ohm/10 pF), 24 runs.
At 192/3072 Hz, peak-to-peak output changes by 0.455/0.977 dB for
MS 10 pF, 0.159/0.181 dB for MS 220 pF; 0.242/0.212 dB for
Liquid 10 pF, 0.078/0.087 dB for Liquid 220 pF. This does not
eliminate the much larger modeled diode conductance/capacitance
effects. These are intentionally broad joint illustrative variations,
not independent parameter identification or device specifications.

## Isolated Windows engine gate

Built a candidate copied from the prior parity snapshot, with a
quantized I/C lookup and segment solver in a new header. Replaced
the Mission first-cell update only; disabled Mission AVX2 eligibility
in the **isolated candidate** because it has no vector counterpart.
No production scalar or vector file, existing acceptance gate, or
CPU optimization source was edited. No gain compensation/fitting.

Release build succeeded for note-level and engine targets.
Unchanged note-level table command at max resonance gives:

| Mode | Spread | Existing result |
|---|---:|---|
| LP3 MS | 3.1 dB | PASS |
| LP3 Whacky | 3.1 dB | PASS |
| LP3 Liquid | 1.6 dB | PASS |
| LP4 MS | 5.4 dB | FAIL |

The fixed production midpoint correction had LP3 MS/Whacky
0.6/0.7 dB under the same 4.5 dB gate; retain that correction.
A physical nominal nonlinear result is not a license to bypass the
gate. The candidate is diagnostic only. Do not integrate it or
normalize per note merely to satisfy a musical spread constraint.

The complete existing engine test also returned exit 1 (two failures):
- 180 4PM mode/flavour/frequency cases: worst response error 67.34%,
  failing published linear response and switched-cell gate.
- 4PM ringdown test: byte 63 tail 1.43358e-06 V; byte 65 tail
  0.0000 V at 317.0 Hz (nominal cutoff 384 Hz), failing the existing
  bytes 63–65 onset gate.
Other engine checks passed, including level-matched 4PM/Ripples
LP4 small-signal shape and the cutoff-modulation lookup accuracy.
These are evidence of a real conflict with the expected idealized
behavior, not proof that a physical board necessarily fails the
same tests.

Production source hashes verified after the experiment:
- ambika_filters.h: 5AC7AC4BB39B007BE4141ACC6E86CB25408A576BAC4BB4AA7F89435E2D314D7C
- ambika_filters_avx2.cc: 906A16C739DFD2CEB18F3DE585EBC6D3FF2C7B9E77AE856ECF495996CEAA1ED7

## Reproduction / next differentiating evidence

The isolated source, Windows build and gate logs are in
`work/4pm-component-candidate-20261203/`; research includes
`shambika_component_reference.py`, `shambika_component_tables.py`,
`shambika_component_solver.cpp`, quantized candidate header,
anchored candidate patch, detailed and reduced results, plus switch
sensitivity and raw tables. Local Python scripts require numpy and
libngspice.so.0; the reduced C++ source uses the generated /tmp tables.
The scripts intentionally do not modify production.

Before integration, distinguish which of the existing expectations
and nominal circuit models describe the actual hardware:
1. Obtain actual assembled diode manufacturer/lot and switch type.
   Measure isolated pair I(V) at 0.01–1000 uA and biased complex
   admittance (especially low-voltage Zener) with fixture capacitance
   removed. Include temperature and part tolerance.
2. Verify the actual first-cell capacitance and switch routing by
   small-signal first-pole measurements under each flavor/cap
   selection. Test 10 pF with Zeners selected: it is the most
   discriminating operating point.
3. Measure cutoff versus control code and self-oscillation onset
   and steady level for selected low/mid/high cutoffs, in both
   LP3 and LP4, before claiming that the ideal response or the
   nominal models are exact.
4. Reconstruct any missing OTA output impedance, board buffer
   behavior, source impedances, SFM dynamics, temperature and
   switching parasitics in the reference. Expand transient
   validation to harmonics, intermodulation, aliasing and convergence
   across rates and all flavors. Do not fit unrelated musical spectra.
5. Only integrate an evidence-backed production model when the
   unchanged gates pass (or a genuine circuit/test-definition
   conflict is explicitly reviewed by the project owner).
   Keep scalar/AVX2 consistent; consult the CPU session before
   editing shared DSP. No test gate was weakened here.

This complements, not supersedes, the corrected netlist and accepted
midpoint regression fix. There are no new physical bench measurements.
