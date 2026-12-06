# Ambika 4P / Shruthi 4PM: control circuitry and numerical accuracy
2026-12-03 — independent diagnostic, no production model change.

## Evidence and limits
Independent schematic/board net agreement from the corrected netlist
report was rechecked: 4PM CAP_IN contains V2164 A.OUT, TL072 A.-IN,
both capacitor first terminals and both selected diode branches.
The CD4053 X and Y common terminals connect to LP1, so the selected
cap and selected diode branch do indeed bridge the integrator's
feedback path; they are not across a different stage. The reduced
virtual-ground model in the component-model report is consistent
with this topology. Actual as-built diode/switch identities and
junction admittance remain unmeasured.

Primary sources in addition to the previous reports:
- https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/
- https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm/
  Both describe V/oct trimming; Mission additionally has range trim
  and specifies 12 Hz–19.5 kHz, and notes erratic high-cutoff/high-reso
  behavior involving PWM or alias components.
- Coolaudio V2164D/M datasheet copy:
  https://usermanual.wiki/m/42bfc2f84806b322fa3421526bb5822ef25eb78b291db1bf556eee3cdc481690.pdf
  Nominal -33 mV/dB gain constant, 500 kHz unity-gain bandwidth
  with 10 pF feedback; temperature coefficient magnitude 3300 ppm/C,
  gain matching 0.07 dB at unity, 0.24 dB at -40 dB (typical).
- https://www.ti.com/product/TL072 (3 MHz typical GBP and 13 V/us
  typical slew; current device information, not a measured vintage part).

## 1. Ambika 4P cutoff anchor and CV law independently derived
Verified R28 5k is a rheostat in series with R15 22k, feeding the
inverting TL074 cutoff summer; R17 10k/C17 100n feedback, R16 22k
from the nominal negative 4.7 V Zener reference. V2164 integrator
R=33k, C=220p. With nominal 5 V PWM high and ideal virtual ground:
- Unity-current-gain cutoff: 1/(2*pi*33k*220p)=21922.168 Hz.
- Required CV per octave = 20*log10(2)*0.033 = 0.1986798 V.
- Nominal zero-PWM CV = 4.7*10/22 = 2.136364 V.
- Zero-PWM cutoff = 21922.168*10^(-2.136364/(20*0.033))
  = **12.704832 Hz**. The existing 12.7 Hz anchor matches this nominal design-value
  calculation, independent of musical spectra. Section 6 qualifies
  this result for the actual loaded reference diode.
- Full 0-5k trimmer range gives 22.29–27.36 PWM bytes/octave.
  Exactly 24 bytes/oct requires R28 approximately 1.686k,
  within the physical trim range. 12.7*2^(255/24) gives 20.1 kHz.
  The 4PM adjustable range differs; retain 12 Hz anchor.
- A nominal gain-constant temperature coefficient magnitude
  of 0.33%/C corresponds to ~3.96 cents per octave per C,
  before compensation/retrim. It is a device sensitivity, not
  measured unit drift or a sign-specific claim.

The original source at voicecard/voicecard.cc lines 119–125
sets all PWM outputs to phase-correct mode, divider 1, at 20 MHz
clock (39.215686 kHz carrier). The cutoff and resonance outputs
are written from firmware voice.cutoff()/voice.resonance().
The cutoff 159 Hz corner follows the 1 ms passive feedback RC.

## 2. Resonance current-source dynamic correction
Verified Ambika Q2 2N3906 emitter through R12=2.2k to virtual
ground summing junction; R13=22k supplies PWM, C15=100n is
connected from op-amp base drive back to the summing node;
collector goes to LM13700 I_RESO. Mission uses R22=2.2k,
R23=18k, C18=100n, same topology. For nonzero emitter current
the incremental base voltage slope has both R_e and V_T/I_e,
so the local corner is:
`f = 1/(2*pi*C*(R_e+V_T/I_e))`, with (I_e=5*code/(255*R_in)).
The ideal fixed RC 723 Hz ignores the diode junction incremental
resistance. Collector current is approximately alpha*emitter current;
illustrative BF 100/200/300 gives finite collector loss.

42 ngspice AC cases, three BF settings, seven codes, two resistor
networks: predicted corner and simulated corner agree within 0.370 Hz.
Collector-current/ideal emitter ratio 0.99047–0.99699 across
illustrative models. This is too small alone to explain the 4P
musical prominence disparity. It is in addition to LM13700 gm spread
and actual PWM amplitude uncertainty, not a calibrated gain change.

| PWM byte | 4P servo Hz, nominal BF200 | Mission servo Hz |
|---:|---:|---:|
| 1 | 50.96 | 61.31 |
| 8 | 272.97 | 307.79 |
| 32 | 512.04 | 540.72 |
| 64 | 599.52 | 618.73 |
| 128 | 655.54 | 666.86 |
| 158 | 667.38 | 676.83 |
| 252 | 687.13 | 693.37 |

A mean-control nonlinear model in normalized emitter current r with
target u and b=V_T/(R_e*I_max) is:
`dr/dt=(u-r)*r/(0.00022*(r+b))`.
For 16 nonzero-to-nonzero control steps from representative bytes
8,32,128,252, the analytical ODE (constant final collector alpha
from reference, to isolate dynamics) vs explicit generic PNP
servo SPICE:
- Worst peak error 0.0493 equivalent PWM bytes, versus 16.1789
  bytes for fixed 723 Hz smoothing (same final alpha).
- Median time-domain RMS error 0.00483 bytes vs 1.12652.
- The estimate is not valid at exactly zero current without physical
  leakage/offset/rail-startup behavior. No arbitrary floor or
  production CV change. Actual 2N3906 vendor/lot, TL074 overload
  recovery and LM13700 bias-pin impedance require a better model.
- 8 settled pulse-train SPICE cases (3000 cycles) show half-duty
  collector ripple about 2.61% / 2.65% of full-scale current for
  4P / Mission, and mean ~0.995 of ideal for illustrative BF200.
  These are modeled, not measured.

## 3. Control PWM and audio-frequency sidebands
Exact steady-state 1 ms cutoff RC ripple at byte 128:
13.46 mVpp with 24-byte/oct calibration, instantaneous max/min
cutoff ratio 1.04807. At code 240 it falls to 2.98 mVpp,
ratio 1.01045. Real pin rise/fall, supply, coupling, and
cutoff VCA bandwidth not established. Resonance current PWM
uses the 0.22 ms linear approximation in the following audio probe;
the separate PNP result refines its actual small-signal response.
 
90 coherent time-domain ideal linear core tests, 64 steps/carrier,
0.005 V peak input, fixed PWM cutoff bytes 120/192/216/240/252,
resonance bytes 0/32, 4P LP4 and Mission 10/220p. Frequencies near
384/6144/19500 Hz, coherent 4096-cycle analysis. Comparing held
control vs periodic phase-aligned cutoff/resonance pulses:
- Maximum fundamental difference 0.00461 dB.
- In-band sideband at 39.215686kHz minus ~19.503kHz:
  strongest relative to carrier -47.71 dBc 4P, -39.32 dBc
  Mission 220p, -34.90 dBc Mission 10p. Held-control numerical
  baseline below -275 dBc in those coherent cases.
- Ideal control pulses and passive RCs, not actual MCU edge /
  V2164/control feedthrough/diode simulation. Do not confuse a
  real hardware modulation sideband with numerical aliasing.
  This is a high-frequency sensitivity, not a request to inject
  artificial alias products into production DSP.
 
## 4. Analog bandwidth vs numerical cancellation
Finite open-loop hypotheses: V2164 simple 500 kHz one pole and
TL072 100k DC gain, 3 MHz GBP one pole; not vendor macro-models.
Verified cap/limiter switch admittances, selected 180 ohm and
illustrative 4 pF off coupling (same previous assumptions).
The positive-cell transfer (minus sign for inversion) is
`H = -G(s)/(G(s)+Y(s)*(1+1/A(s)))`.
18 independent SPICE circuits x 121 AC points (384/6144/19500 Hz
cutoff, 10/220p, ideal/MS/Liquid), complex open-loop LP4 max
relative error 2.64e-6 vs analytical circuit. Finite bandwidth
is a hypothesis, not confirmation of an IC's full transfer.
 
| Cutoff Hz | Ideal LP4 critical gain | With finite poles | Ideal LP3 critical gain | With finite poles |
|---:|---:|---:|---:|---:|
| 192 | 4.000 | 3.993 | 7.079 | 7.054 |
| 384 | 4.000 | 3.986 | 7.079 | 7.029 |
| 12288 | 4.000 | 3.583 | 7.079 | 5.767 |
| 19500 | 4.000 | 3.372 | 7.079 | 5.194 |

Nominal finite analog delay can lower top-octave onset thresholds
and oscillation frequency. At 19.5kHz the LP4 frequency ratio
is 0.9584 and LP3 1.4818 vs 1.6371 ideal. At midband finite
poles alone cannot reconcile component-model candidate failures.
In the ideal-cell (no diode loading) loop-2 response sweep,
finite bandwidth shifts phaser nulls up to 13.81 dB at nominal
6144Hz cutoff where ideal magnitude exceeds 0.001 (absolute
complex discrepancy at most 0.01569 for this case). These
relative deltas near cancellation are not general passband errors.
No pole/bandwidth model has been integrated.

## 5. New first-order-hold exact cascade solver
Linearized actual midpoint/exponential-first-cell scheme modeled
as discrete state-space at 627.2 kHz core, held input, 2/4/8
substeps; exact ZOH closed-loop matrix exponential reference.
15 modes x 3 stable loop gains x 5 nominal cutoffs x 800 log
frequency points, no diode loading/SFM. Relative error evaluated
only when exact magnitude >0.001. Absolute complex errors also
retained. 
Rather than freezing the feedback at midpoint, predict the next
state from exact frozen forcing, evaluate feedback once at the
predicted endpoint, then add exact forcing-ramp contribution.
Matrices use closed-form four-cell triangular cascade coefficients,
not runtime matrix exponentials. Two feedback evaluations, as in
RK2. One correction is sufficient on this linear grid; second
correction has negligible incremental improvement.

| Nominal fc | Production 2 substeps worst dB | Production 8 substeps | FOH 2 substeps |
|---:|---:|---:|---:|
| 384 | 0.006384 | 0.000405 | 0.0000091 |
| 3072 | 0.741845 | 0.053283 | 0.000585 |
| 6144 | 2.308359 | 0.198762 | 0.002337 |
| 12288 | 5.661143 | 0.432139 | 0.009350 |
| 19500 | 5.931020 | 0.384194 | 0.023605 |

At top octave worst relative error falls >99.5%; these are
ideal-grid solver differences, not dB of hardware response accuracy.
Worst absolute complex error at 19500 Hz improves 0.013803 to
0.002306. Simply replacing first-cell midpoint by its average
or freezing exact cascade at midpoint was much less effective.

C++ standalone (double coefficients, float state, tanh feedback,
fixed existing clamps, frozen input), 90 conditions: fc
384/3072/6144/12288/19500, 10/220p, loop 0/2/3, 5mV/0.5V/2V,
tone at 0.7*fc capped 18kHz. 2 substeps vs 32 reference RK2:
86/90 improve; four tiny numerical differences at 384 Hz.
Median normalized waveform RMS error 0.0707% -> 0.00115%,
worst 2.1908% -> 0.0688%. No maximum resonance, physical
diode dynamics, CV modulation, or alias-fold proof in this
standalone test; do not conflate with hardware validation.

Isolated Windows candidate copied prior accepted parity snapshot:
FOH only for Mission Liquid, all other paths unchanged. Disables
Liquid Mission batch eligibility in the candidate only. The prior
MS/Whacky midpoint correction remains untouched. Release engine
and targeted note-level builds succeeded. Complete existing engine
test passed (exit 0); all 180 mode/flavor/frequency cases worst
0.11%; ringdown bytes 63/65 tail 3.34604e-6 V and 0.5764 V at
384Hz. Existing max resonance note-level gate:
- LP4 Liquid 0.4 dB PASS
- LP3 Liquid 2.4 dB PASS

Scalar cost check: standalone MSVC O2 application running actual
VoiceFilter::Process/Tick code, 15 liquid modes x OS2/4 x static or
40-native-sample swept cutoff, 1 s audio per trial, 3 trials, reported
median GetThreadTimes CPU time. Same source snapshot and flags;
no vector batches, not a production full-engine benchmark. Thread
timer is coarse; broad ratios are more useful than individual
mode ratios. Both variants built and rendered all 60 finite cells.

| Condition | Double FOH / baseline geo | Float-state FOH / baseline geo |
|---|---:|---:|
| OS2 static | 1.620 | 1.562 |
| OS2 sweep | 1.570 | 1.503 |
| OS4 static | 1.570 | 1.186 |
| OS4 sweep | 1.482 | 1.250 |

Float variant replaces slow pole exp with eighth-degree polynomial
for a<=0.125, derives fast-cell coefficient from exponential difference,
keeps coefficient construction double to avoid catastrophic cancellation,
casts coefficients and uses float state products. Standalone 90-case
grid still improves 73/90, max relative RMS 0.0688%, median 0.00282%.
The original double candidate improved 86/90 and passed engine/targeted
note gates. The float variant has not run those complete gates.
Neither is suitable for production due to cost and missing AVX2 parity.
No full 8-target CTest claimed for either variant. Preserve the
accepted production midpoint fix, no acceptance relaxation.
Future implementation requires vector/cached coefficients and a matched
full-engine benchmark plus nonlinear, alias, note-level and control
regression. No exact discrete response benefit is worth silently
discarding accepted CPU improvements.

## 6. Ambika 4P BOM discovery and limiter/reference sensitivity

The original published Google sheet identifies the project but
does not expose BOM rows through retrieval:
https://docs.google.com/spreadsheets/d/1tC9jVURUQHxTSavtSvxYkSZ3k8WrY8yL_LGcNvWxoA4/pub?gid=3&output=html&single=true
The preserved TubeOhm 4P BOM is accessible:
https://tubeohm.com/wa_files/p4-bom-komplett.pdf
It specifies D1/D2 BZX79-B3V6 (Mouser 771-BZX79-B3V6113),
D3 BZX79-B4V7 (771-BZX79-B4V7113), Q1/Q2 2N3906,
Coolaudio V2164, TI TL072/TL074/LM13700, 1% resistors, and
the four C7/C13/C19/C23 220 pF integrator capacitors as
2.5% polystyrene. This BOM is corroborating sourcing evidence,
not proof of a specific original assembled unit's fitted parts.

Nexperia/NXP datasheet:
https://assets.nexperia.com/documents/data-sheet/BZX79.pdf
B3V6: 3.53–3.67V at 5mA; typical differential resistance
375 ohm at 1mA, 85 ohm at 5mA; maximum reverse leakage 5uA
at 1V, maximum zero-bias capacitance 450pF at 1MHz.
B4V7: 4.61–4.79V at 5mA, typical differential resistance
425 ohm at 1mA, 50 ohm at 5mA.

### Loaded cutoff reference
The actual schematic at
https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-4P-v01.pdf
shows D3 cathode grounded, anode fed through R14=2.2k from
-8 V, loaded by R16=22k into virtual ground. At a hypothetical
4.7 V, diode current is (8-4.7)/2200 - 4.7/22000 = 1.286mA.
Since the diode is rated at 5mA, its 4.7V label does not
establish the actual reference. Three illustrative integrations of
the two typical dynamic-resistance points (power, loglinear,
linear) yield loaded Vz 4.00–4.32V at nominal 5mA 4.7V,
and f0 23–38Hz instead of 12.7Hz. Including nominal 5mA
voltage tolerance yields illustrative f0 20.3–43.4Hz. A
different generic 50C BZX79-4V7 SPICE-derived piecewise curve
in SIMPLIS documentation
(https://www.simplistechnologies.com/documentation/simplis/sp_semi/topics/zener_options.htm)
yields Vz about 4.591V/f0 about 15.1Hz. That model is not a
manufacturer-qualified fit and conflicts with the datasheet's
typical low-current slope; do not combine those approximations
into an asserted physical range. No named manufacturer SPICE
model was retrieved. The actual loaded reference requires
measurement. Nominal 12.7Hz remains unchanged pending that.
 
### First integrator limiter and pole mismatch
Two series-opposed B3V6 junctions have a nominal-report maximum
zero-bias series C up to 225pF if equal at the datasheet test
frequency, almost as large as the 220pF main cap. Do not
use maximum as nominal. With no leakage and otherwise ideal
cells, adding 50/100/150/225pF changes onset PWM 157.65 to
158.93/162.08/166.40/174.30 and fosc/fnom to
0.9502/0.9113/0.8800/0.8430. Stated resistor/cap tolerances
and illustrative independent V2164 matching +/-0.07 or +/-0.24dB
give 5th–95th-percentile frequency ratio 0.9864–1.0136 or
0.9817–1.0185 in a fixed-seed sample of 10000. Critical loop
gain varies very little (e.g. 4.0002–4.0036 for the latter).
Uniform independent distributions are sensitivity assumptions,
not actual device statistical distributions.
 
One *illustrative* 3V6 inverse-current law fitted solely to
nominal 3.6V at 5mA and typical small-signal 375/85 ohm at
1/5mA uses reverse-branch saturation current 0.289887uA,
N=14.0281, RS=12.479 ohm, generic forward branch IS=0.1nA,
N=1.5. Its single-junction reverse current at 1V is 4.279uA
(inside maximum 5uA, near upper limit); low-bias pair
conductance ~0.400uS. This is one admissible sensitivity
model, emphatically not a unique or typical manufacturer
I-V curve. Pair DC at 1/10/100uA: 0.891/1.741/2.658V
versus nominal 4.3V clamp. Including hypothetical 100/250/450pF
individual zero-bias capacitance, 48 independent reduced-core
SPICE impulse-ringdown cases, 3 cutoffs, 4 resonance bytes,
3 capacitance variants plus generic 3.6V avalanche model.
At byte 252 (near max), LP4 raw stage tail RMS:

| nominal cutoff | generic clamp reference | illustrative part models |
|---:|---:|---:|
| 192 Hz | 0.951 V | decayed below 1e-15 V |
| 768 Hz | 0.979 V | 0.152–0.178 V |
| 3072 Hz | 1.006 V | 0.332–0.378 V |

A datasheet-consistent but near-max-leakage model can therefore
dramatically weaken self-oscillation and change its amplitude
and cutoff dependency. It cannot be selected on this evidence:
the original build guide explicitly expects whistle tuning over
roughly four octaves, but puts no measured frequencies on
the low end. The actual low-current I-V and C(V) are decisive.
Do not fit musical prominence to this sensitivity model.
Retain nominal 4P and 4PM production limiter paths.

## Reproduction and coordination
All isolated Windows FOH builds, gate logs, matched scalar
benchmark logs and source variants:
`work/4pm-foh-candidate-20261203/`.
`research/` provides source scripts and compact grid summary;
full detailed grid logs can be regenerated from the scripts
(Python numpy scipy, local libngspice.so.0; C++17).
`additional-research/` contains BOM limiter/reference sensitivity
and float-solver standalone results. No original project file
was modified except adding this report and a coordination handoff.
Production filters verified unchanged at checkpoint:
header SHA256 5AC7AC4BB39B007BE4141ACC6E86CB25408A576BAC4BB4AA7F89435E2D314D7C,
AVX2 SHA256 906A16C739DFD2CEB18F3DE585EBC6D3FF2C7B9E77AE856ECF495996CEAA1ED7.
No staging, commit, push, install, test-gate changes or physical
hardware measurements.
