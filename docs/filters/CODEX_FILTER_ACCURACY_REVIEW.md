# Independent hardware-accuracy review of the Shambika SVF and SMR4

**December 2, 2026 · ambika-parity · base commit 93637d3aa4ef651adbd2c6ce1c554dee4ffbda24**

## Decision

**Keep the production audio models for this release.** The schematics support their basic transfer functions, control laws, and SMR4 tap selection. The review found a distinct digital fold in the SVF under extreme self-oscillation and separate, measurable host sample-rate converter (SRC) leakage. It also found two analog mechanisms that need physical measurements before changing the audio models.

- The SVF state clamp changes the limiter's effective current when the solver rate changes. A diode-current model converges more consistently, but a representative junction-capacitance model shifts the same oscillator by about 323–327 cents before calibration. Identifying the diodes and measuring capacitance and cutoff take priority over matching a clip level.
- SMR4 Darlington base current can suppress low-cutoff oscillation using the actual schematic loads. At CV48, the corrected model decays at effective current gain 13,617 and grows at 24,000. The mechanism is credible and the crossover remains unmeasured.
- A stock high-note saw contains reflected lines in the native digital stream. The held DAC produces additional above-baseband images, and the nonlinear models can mix those images into baseband. The CV255 SVF independently produces a 13.552 kHz solver fold at −53.1 dBFS in the isolated card path. Final-rate leakage is separate.
- First add stage-specific regression measurements and capture the physical card signals below. LEVEL MATCH and RESO TUNE were off for the hardware tests. The review did not treat loudness equality or listening preference as hardware evidence.

## 1. Evidence and scope

Scope is SVF LP, BP and HP and the 12 and 24 dB/octave SMR4 taps. Circuit claims come from the original drawings and firmware. Vendor models give conditional predictions. No calibrated Ambika, known component lots, or synchronous DAC and analog captures were available. The published voicecard comparison and the local music recordings lack the patch, control and level metadata needed to infer a nonlinear device curve or stability threshold.

| Evidence | Revision or identity | Source |
|---|---|---|
| Ambika SVF schematic | Voicecard-SVF-v05, drawing timestamp 02/04/2019 22:27 | [Official PDF](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SVF-v05.pdf), local `refs/pdf/Ambika-SVF-v05.pdf` |
| Ambika SMR schematic | Voicecard-SMR-v04, same drawing timestamp | [Official PDF](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SMR-v04.pdf), local `refs/pdf/Ambika-SMR-v04.pdf` |
| Assembly and operation | SVF C19 recommendation, SMR4 cutoff tuning, nominal rails | [Voicecards](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/), [SMR4 assembly](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/smr4/), [technical notes](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/technotes/) |
| Stock voicecard firmware | Local oscillator blob `efd4e2899adba505ecf4d4c1290eb6411851c817`, resources blob `2684085d129e825b41f59dc981f78d8fbc712b84`, ISR blob `fb67055e21b00e4d7be654441545e588866d5357` | [Archived original repository](https://github.com/pichenettes/ambika), `voicecard/` |
| V2164 and TL07x | Coolaudio V2164D/M and TI TL07x application and electrical data | [V2164 data sheet](https://www.coolaudio.com/docs/COOLAUDIO_V2164MD_DATASHEET.pdf#page=3), [TL074](https://www.ti.com/product/TL074), [TL072](https://www.ti.com/product/TL072) |
| DAC | MCP4822, 2.048 V reference and 4.5 µs nominal settling | [Microchip data](https://www.microchip.com/en-us/product/MCP4822) |
| Representative diode | Vishay BZX55C3V6 PSpice model dated 12.11.1996, BZX55 series data sheet rev. 2.0, 07-Nov-2024 | [Macromodel](https://www.vishay.com/docs/85284/bzx55c3v6.txt), [data sheet](https://www.vishay.com/docs/85604/bzx55.pdf), [SPICE temperature equation](https://nmg.gitlab.io/ngspice-manual/introduction/analysisatdifferenttemperatures.html) |
| OTA and Darlington | TI LM13700 SNOSBW2F, revised November 2015. National Semiconductor one-half model distributed by TI | [Data sheet](https://www.ti.com/lit/ds/symlink/lm13700.pdf), [SNOM267](https://www.ti.com/lit/zip/SNOM267), local `nonlinear-accuracy-20261201/ti-lm13700/LM13700.MOD` |

The starting evidence was reconciled with `ambika_filters.h`, `analog.cc`, `engine.cc`, `resampler.cc`, and `filter_bench.cc`. The previous 304 signed-response/DAC checks, 153 nominal response checks, and release suite are cited as prior work.

## 2. Schematic derivations

### Clock, DAC and supplies

The digital section uses nominal +5 V and the analog section nominal ±8 V. The stock ISR writes channel B as `0x9000 | byte*16` and channel A as `0x1000 | code`. Timer2 runs phase-correct at `F=20 MHz/510=39,215.6862745 Hz`. One sample takes 25.500 µs and a 40-sample control block takes 1.020 ms. Crush greater than one repeats the held level. Averaged PWM voltage is nominally `5*byte/255`. PWM ripple, reference voltage, DAC settling and glitch energy remain physical quantities to measure.

The nominal oscillator DAC slope is 16 mV per byte. Codes 0, 128 and 255 are 0, 2.048 and 4.080 V. Relative to code 128 this is −2.048, 0 and +2.032 V. The production slope `2.04/128` is 0.034 dB lower than the nominal DAC arithmetic. DAC reference and loading tolerances apply. This is separate from the corrected SVF VCA table.

### SVF v05

Let `u` be the AC-coupled DAC signal after C21 and `H, B, L, Q` the physical outputs of IC3A/B/C/D. Op-amp inverting inputs are approximately at ground while the amps operate linearly. Use `G(V)=10^(-V/0.660 V)` for the nominal 33 mV/dB V2164 slope.

- IC3A's R18 (33 kΩ feedback), R20 (33 kΩ input), R21 (33 kΩ LP return), R22 (330 kΩ BP return) and R19 (15 kΩ Q return) give `H=-u-L-0.1B-2.2Q`. R2/R6=33 kΩ through IC2D/IC3D gives `Q=-G(Vq)B`. Hence `H=-u-L+dB`, `d=2.2G(Vq)-0.1`.
- IC2B/IC3B and IC2C/IC3C are inverting integrators. R17 and R5 are 33 kΩ and C12 and C10 are 220 pF. The ideal equations are `dB/dt=-ωH`, `dL/dt=-ωB`, `ω=G(Vf)/(33 kΩ*220 pF)`. For BP, add `-I_pair(B-v_s)/C12`, with `v_s` the IC3B inverting input. R16/C16, R4/C6, R3/C5 and R15/C15 are 470 Ω / 560 pF compensation branches at the four current inputs. Their effect depends on current input impedance and internal loop dynamics.
- For `z=s/ω`, `L/u=-1/(z²+dz+1)`, `B/L=-z`, `H/L=z²`. The two FETs invert the firmware mux bits, so mode bytes 0/1/2/3 select LP/BP/HP/LP. The final VCA stage inverts all modes. LP has positive DC gain, and the signed BP and HP ratios are unchanged by the common inversion.
- IC1A uses the negative D3 reference, nominal −4.7 V, fed from VEE through R12=2.2 kΩ. R11=33 kΩ, R10=33 kΩ plus R23, and R9=15 kΩ give `Vf≈15k*(4.7/33k - 5·CV/255/(33k+R23))`. `Vf(0)=+2.136 V`. Unity-cell corner is 21.922 kHz, giving about 12.7 Hz at byte zero. A span of about 2.111 V gives 24 bytes/octave, requiring about 2.5 kΩ on the nominal 5 kΩ trimmer. C19=33 nF on the drawing gives 321.5 Hz. The official 68 nF assembly recommendation gives 156.0 Hz, as used in production.
- R13=15 kΩ and C14=100 nF feed the nominal 5 kΩ resonance control. `Vq≈1.25·R/255 V` and `τ=(15k∥5k)*100 nF`, or 424.4 Hz. Ideal damping crosses zero near byte 181. Control-pin resistance, V2164 gain slope and resistor ratios move that crossing.
- C21/R20 at the input and C20/R14 at the mux output give nominal 1.026 Hz coupling. IC2A and IC1B give `-G(Va)*47k/33k` at midband, and R1/C3 give 33.863 kHz. R30=470 Ω, C28=1 µF and a nominal 5 kΩ pin give 370.46 Hz. `Va=code_mV*(5000/5470)` uses the actual firmware LUT. Code normalizes the nominal 47k/33k gain to unity. The normalized 4.56 V clamp represents a **hypothesized** physical TL072 swing near 6.5 V.

### SMR4 v04

Use `y_j` for the four physical Darlington emitter voltages, `z_j` for their OTA output / buffer input nodes and `n_j` for the OTA inverting nodes. The other signal inputs are grounded and diode-linearization pins open. Let `a` be the audio-side plate of C21, `b` the audio-side plate of C22, and `o` the VCA-side plate of C1. Define `r=10 kΩ`, `q=220 Ω`, `RΣ=(2/r+1/q)^−1=210.728 Ω`, `α=RΣ/r=0.0210728`, `γ=q/(r+q)=0.0215264`.

\[
n_1=R_\Sigma[(a+y_1)/r+I_\mathrm{res}],\qquad n_j=\alpha(y_{j-1}+y_j)\quad (j=2,3,4)
\]

The in/feedback/shunt triplets are R26/R27/R25, R22/R23/R21, R4/R5/R3, and R8/R9/R7. Resonance OTA IC4A sees `v+=γb` via R29/R30 and `v−=y4/11` via R31/R32. OTA current into `n1` is approximately `Ires=η IABC,Q tanh((γb-y4/11+Vos,Q)/(2VT))`, with η near one. Referring the injection to volts at the 10 kΩ signal input gives feedback scale `K=(1/11)*gm,Q*10k` and feedforward `11γ=0.23679` inside the nonlinearity. C22 sees 10.22 kΩ for a nominal 70.79 Hz corner. In the ideal equal-pole transfer, `P=1/(1+s/ω)`, `Y_t/U=P^t (H_in+K*0.23679*H_ff)/(1+K P^4)`. Exact C21 KCL couples its capacitor state to the first summing node and gives a small departure from separate one-pole coupling.

Each OTA is inverting in physical coordinates. `C_j dz_j/dt≈η IABC,j tanh((-n_j+Vos,j)/(2VT))−Ibase,j−Ileak,j`. C17/C15/C5/C7 are 1 nF. With an ideal buffer, `y_j=z_j−constant` and `ω≈α·19.2 IABC,j/(1 nF)`. Both even taps are positive at low frequencies. The `2P` label is at stage two while C1 is drawn at stage four. For the 12 dB/octave calculation the signal-side C1 connection moves to stage two, and resonance feedback stays on stage four. JP1/JP3 A/B concern stacking/audio routing and chip select. Verify how the actual board implements the tap selection before the physical test.

| Control | Schematic result | Production comparison |
|---|---|---|
| Cutoff | D1/R40 generate nominal −4.7 V. IC1C holds the Q4 collector close to 0 V, so R20=330 kΩ sets about 14.24 µA. Matched PNPs give `I_CUTOFF≈Iref exp(−V_B3/VT)`. `V_B3=−2200(Vref/150k+5·CV/255/(47k+R33))` and starts at +68.93 mV. | Equal sharing gives about 0.243 µA/stage at CV0 and 25 °C. The 16.2 Hz production anchor is close to the usual 26 mV thermal-voltage derivation. Actual D1 voltage, transistor mismatch and bias sharing are unmeasured. |
| Cutoff scaling | R19/C14=2.2 kΩ/220 nF, 328.83 Hz. About 11.13 kΩ of R33 sets 24 bytes/octave at 25 °C with nominal parts. | Nominal production cutoff RC and slope agree. Temperature moves both slope and anchor. |
| Resonance | IC1A/Q2 with R16=18 kΩ, R15=2.2 kΩ and C12=100 nF gives `IABC,Q≈5(R/255)/18k` and 723.43 Hz. Ideal gm gives `K_max≈4.848`. Four lossless equal poles first oscillate at `K=4`. | Production 4.84 is nominal. Buffer loss and offsets change the actual threshold. Q2 collector current is slightly lower than its emitter current. |
| VCA | IC1D/Q1 with R2=18 kΩ, R1=2.2 kΩ and C2=100 nF gives `I_GAIN≈V_DAC/18k`. C1/R12/R13 give the `γ` divider. IC5B uses R11=18 kΩ, C10=100 pF. OTA and transimpedance stages give positive combined polarity. At 4.08 V DAC, nominal midband gain is 1.686, tanh input scale about 2.39 V at 25 °C. | Production gain 1.185 is normalized by the SVF's 47/33. Output capacitor pole 88.419 kHz. Stiff tap with 4.7 µF into 10.22 kΩ gives 3.313 Hz versus code's simplified 3.386 Hz. |

Both negative reference Zeners operate at low current. With nominal supplies and summing nodes, D3 is near 1.4 mA on SVF and D1 near 0.3 mA on SMR4. Their nameplate 4.7 V values do not establish the effective reference on a particular card.

## 3. SVF Zener limiter

### Connection, signs and model provenance

D1 and D2 have their cathodes joined, with the two anodes at the BP output and the IC3B summing node. They are a series-opposed pair in parallel with C12. For positive BP, D2 is forward biased and D1 reverse biased. The reverse is true for negative BP. Let `v` be the anode-to-cathode voltage of one diode. From the Vishay subcircuit, the two-terminal DC current into its anode is

\[
I_D(v)=I_{DF}(v)-I_{DR}(-v)-I_{DB}(-v-E_B).
\]

DF is anode-to-cathode, DR is cathode-to-anode, and DB is from node b to the anode. `V(c)-V(b)=2.35+V(d)=3.35 V` at nominal temperature. Thus the DB drive is `V(b)-V(a)=-v-3.35 V`. DF uses `IS=9 pA, N=1.5`, DR uses `100 fA, N=10`, and DB uses `10 fA, N=1, RS=10 Ω`. DB requires solving `V=nVT ln(1+I/IS)+RS*I` on its conducting branch. For current magnitude `i`, the pair voltage is `V_forward(i)−V_reverse(−i)` using the appropriate two devices. An identical pair is an odd, dissipative characteristic. Its capacitor current subtracts from the BP state update for positive BP and adds for negative BP.

That establishes the signs and explains the previous study's I/V calculation. Its 25 °C fixed-VT calculation and simplified temperature handling are small differences from the nominal-deck reconstruction. The review uses a 27 °C model nominal, the diode saturation-current temperature law and the `RB` temperature coefficient. This is an independent evaluation of the vendor equations, without a PSpice runtime. The vendor sheet's 3.4–3.8 V at 5 mA specifies one diode in reverse. It does not specify the two-terminal pair at 0.2–42 µA in this circuit. An installed diode with the same 3.6 V label could have different leakage, knee and capacitance.

### Current and capacitance measurements in the model

Representative calculated pair values at 27 °C round to about 2.55 V at 1 nA, 3.25 V at 10 nA, 3.93 V at 100 nA, 4.27 V at 1 µA, 4.43 V at 10 µA and 4.88 V at 5 mA. See `zener-iv.csv` for the individual junction voltages and signed values.

The vendor's nominal PSpice deck and its present data sheet disagree at the named test condition. The reconstructed deck predicts 4.0967 V of reverse drop for the single diode at 5 mA, above the data sheet's 3.80 V upper value, before the forward diode is added. This discrepancy is in the published model inputs and equations as evaluated here. It does not establish the knee of the physical pair. Treat the vendor deck and the separate reverse leakage sweeps as hypotheses to check with a measured device.

The Vishay DF model has `CJO=252 pF, VJ=0.5 V, M=0.345, FC=0.7`. The depletion model below the forward continuation point is `C=CJO/(1-v/VJ)^M`, with the continuous SPICE extension above `FC*VJ`. Two identical unbiased junctions give 126 pF in series before board and probe capacitance. The experiment evaluates a local series differential capacitance from both junctions at their DC operating voltages and re-solves the midpoint with that total capacitance. The model lacks an independent charge state for the floating common-cathode node. At audio frequencies its true dynamic voltage split can differ from its DC split. The 126 pF constant case and bias-dependent case are sensitivity estimates. They do not measure the actual assembly or provide a valid fixed correction to the cutoff anchor.

| Case at R252 | DC diode model at 64× | Junction-cap sensitivity at 64× | Production-shaped clamp at 64× |
|---|---:|---:|---:|
| CV96 | 202.841 Hz, 2.924 V RMS BP, 0.210 µA peak | 167.930 Hz, 2.897 V RMS | 201.722 Hz, 2.695 V RMS |
| CV168 | 1,618.028 Hz, 3.118 V RMS, 3.00 µA | 1,341.584 Hz, 3.090 V RMS | 1,615.683 Hz, 2.736 V RMS |
| CV240 | 12,932.950 Hz, 3.229 V RMS, 26.61 µA | 10,729.398 Hz, 3.201 V RMS | 12,945.163 Hz, 2.839 V RMS |
| CV255 | 19,942.046 Hz, 3.250 V RMS, 41.85 µA | 16,545.978 Hz, 3.222 V RMS | 19,970.864 Hz, 2.871 V RMS |

These are voltages at BP from the reduced circuit, before mode selection and VCA. At CV168 a ±0.2 V matched shift in the avalanche source changes RMS by about −0.41 to +0.36 dB. Putting opposite shifts on the two diodes changes the waveform asymmetry and raises peak current from 3.00 to 4.64 µA with only −0.09 dB RMS change. Cold 10 °C and warm 45 °C changes are −0.15 to +0.12 dB across CV168/240/255, with the diode physics varied in isolation. At CV96 cold instead gives −0.20 dB, showing sensitivity to which part of the I/V knee is active. ±5% C12 moves the oscillator roughly −42 to +44 cents. The constant additional 126 pF case moves it ~−388 to −391 cents with the other pole and trimmer fixed. Changing the vendor deck's reverse leakage branch by 0.1× and 10× at CV168 changes BP RMS by +0.033 and −0.484 dB respectively, and max pair current from 3.00 µA to 3.19 and 1.59 µA. These sweeps are engineering perturbations. The 5 mA data sheet tolerance is not a guaranteed ±0.2 V bound on the microamp curve.

### Midpoint and limiter rate dependence

In sign-transformed SVF coordinates let `x_B,x_L` be start-of-step states and `b,l` midpoint states. With `g_i=hω_i/2`, `l=x_L+g_2 b`. The midpoint condition is

\[
[1+g_1(d+g_2)]b+(h/2C)I_\mathrm{pair}(b)=x_B+g_1(u-x_L).
\]

The residual is monotone for the tested constant-C model. A table of pair voltage/current and linear interpolation allow an implicit solve after eliminating the other state. Recover `x_B(next)=2b−x_B` and `x_L(next)=2l−x_L`. In this comparison the nominal pole frequencies used the unwarped continuous equations. The production-shaped comparison uses the tanh clamp and prewarp. The earlier component bench prewarps its candidate too and varies `scale=h/(2C)` while keeping the gain law fixed. Its 346 pF result is therefore a current-term sensitivity at fixed cutoff. It does not test the cutoff shift caused by capacitance changing the integration of both OTA and diode current.

At CV255, constant-C midpoint moves from 19,930.640 Hz/3.24892 V at 32× to 19,942.046 Hz/3.25020 V at 64×, about +0.99 cents and +0.0034 dB. At 8× the same unwarped model yields 19,736.476 Hz, so the top of the range still merits solver-resolution checks. The clamp model moves from 3.04969 to 2.87134 V RMS at 8× to 64×, a −0.52 dB change. Its fraction of modified states changes from 39.13% to 31.07%. It applies `Vnew=sgn(Vtrial)[3.6+0.7 tanh((|Vtrial|−3.6)/0.7)]` for each above-knee update. The equivalent loss current is `C*(Vtrial−Vnew)/h`. It depends explicitly on the integration step, and the sampled midpoint can exceed the clamped state ceiling. In the compiled CV255 SVF, silent production yields a BP midpoint of about 4.323 V while the state reaches about 4.219 V. A held driven sine produces a midpoint up to 4.737 V. Nominal CV168 driven cases did not activate this clamp. The discrepancy matters mostly for strong drive and self-oscillation.

The BP limiter is physically driven by currents in the tens of microamps or less in these runs. TL074/TL072 swing under the actual loads, current-cell compliance, mux on-resistance, op-amp offsets and finite loop gain, and differential diode charge determine when the simple model breaks down. A 4.52 V 20 kHz sine requires ~0.57 V/µs, below the TL074 nominal 13 V/µs. That calculation does not bound high-harmonic slew, rail recovery or IC3A/C saturation. The ±8 V buses establish supply voltage, and the production ±6.5 V internal rail is a modeling assumption. No low-drive retuning follows from this comparison.

## 4. SMR4 loaded Darlington and low-cutoff stability

### Stage-specific loads and state

For selected tap `t`, the VCA input current drawn through C1, R12 and R13 is `Io=o/(r+q)`. Its DC value is zero once C1 settles. Current drawn at the physical buffer emitters is

\[
L_j=(y_j-V_{EE})/4.7\mathrm{k}
  +(y_j-n_j)/10\mathrm{k}
  + \begin{cases}(y_j-n_{j+1})/10\mathrm{k} & j<4\\ y_4/11\mathrm{k} & j=4\end{cases}
  +\mathbf{1}_{j=t}I_o .
\]

The load resistors to VEE are R28, R24, R6, R10. Stages one through three see the downstream summing node as well as their own feedback resistor. Stage four sees the R31+R32 resonance divider. Only the selected tap sees C1. The capacitor charges on C21/C22/C1 are part of the state and their KCL uses `(n1-a)/(R26*C21)`, `-b/((R29+R30)*C22)`, and `-o/((R12+R13)*C1)` for the respective signed capacitor-state derivatives. This gives cross-derivatives and a selectable VCA load. The previous illustrative model used the same two grounded 10 kΩ loads on every stage and omitted those cross-derivatives. It additionally clipped emitter states at a symmetric rail.

SNOM267 Q3 is QZ with BF=266 and IS=5e−16 A and Q4 is QY with BF=50 and IS=6e−15 A. Those are the first and second buffer transistors, distinct from the board Q3 and Q4 PNPs in the cutoff converter. If both model transistors are forward-active, `I_E/I_B=(266+1)(50+1)=13,617`. The offset is `z_j−y_j≈VT ln(I_C,QZ/IS,QZ)+VT ln(I_C,QY/IS,QY)`. With the default 4.7 kΩ and −8 V rail, an emitter at 0 V draws ~1.70 mA before signal loading. At that current the ideal input current is ~125 nA and the two Vbe drops total about 1.32 V. For a matched ideal model, `d(z−y)/dL≈2VT/L`, so the loading affects integration dynamically as well as moving the DC operating point.

The numbers are model-derived. The TI specification of ~0.5 µA typical and 2 µA maximum buffer input current uses ±15 V, 5 kΩ to the negative rail, 500 µA OTA bias and a connected buffer. The actual card uses ±8 V with different loads and cutoff currents below 1 µA at low settings. Treat the 1,500 / 6,000 / 13,617 / 24,000 effective ratios as sensitivity cases. SNOM267 puts no high-current beta rolloff parameter on QZ/QY and does not establish the real current- and temperature-dependent gain. The TI part's OTA `gm≈IABC/(2VT)` is a first-order relation, with real part spread, offsets, leakage and finite output resistance. SNOM267 explicitly warns that its single-pole response overestimates bandwidth and phase margin. This review translates its buffer DC relation, OTA scale factor and one finite-output-resistance sensitivity. It does not treat the whole SPICE macro as a board reference. The thermal sweep changes thermal voltage, expo CV response and Vbe slope, with model saturation currents held fixed in this SMR submodel.

### Independent stability result

The model finds the DC state and the eigenvalues of the seven-state linearization, including the load-dependent mapping from emitter voltages to the OTA capacitor states. The maximum absolute equilibrium derivative was below `1.1e−7 V/s` across 528 parameter cases. An independent time-domain check perturbs a capacitor by 1 mV and integrates with explicit midpoint at 1×/2×/4× native in the low-frequency range. Both taps have their own small-signal VCA load, while the R31 feedback remains attached to stage four.

| CV at R252, 25 °C | Ideal buffer real part (s⁻¹) | Correct load, gain 13,617 (s⁻¹) | Correct load, gain 24,000 (s⁻¹) | IABC per stage (µA) |
|---:|---:|---:|---:|---:|
| 0 | +5.71 | −28.94 | −12.67 | 0.243 |
| 24 | +11.30 | −20.96 | −6.78 | 0.487 |
| 48 | +22.47 | −9.35 | +4.50 | 0.974 |
| 72 | +44.81 | +13.17 | +26.90 | 1.947 |
| 96 | +89.50 | +57.94 | +71.61 | 3.894 |

Shown for the stage-two tap. Negative real part predicts decay of that mode. The stage-four tap agrees in sign and is within 0.055 s⁻¹ for these five gain-13,617 cases. At CV48 the generic load gives −7.84 s⁻¹, the corrected one −9.35 s⁻¹ and the finite-output-resistance sensitivity −9.89 s⁻¹. The suppression in the earlier model therefore survives replacing its most important schematic simplification. At CV24 the corrected gain-13,617 equilibrium puts the first emitter around −0.685 V and stage four around −0.036 V. At CV48 they are roughly −0.322 V and −0.009 V. Offset feeds back through `n1` and changes local transconductance, while load modulation supplies incremental damping.

In the 4× perturbation runs the actual-load model at gain 13,617 gives about 0.26 µV RMS at CV48 on the stage-two tap after 0.65 s, versus 0.81 V for the ideal buffer. At CV72 it settles near 0.425/0.200 V RMS on the two/four-pole taps, versus 0.805/0.417 V for the ideal buffer. Extending CV48 to a 2.5 s settle and 0.5 s capture confirms the growth reversal. At gain 24,000, the taps reach 0.356/0.165 V RMS with a 65.84 Hz carrier. At 13,617 both decay to the simulation's numerical floor. Varying effective buffer gain and device offset can change the crossover. The official tuning procedure confirms audible SMR4 self-oscillation at its recommended calibration settings, but those settings do not constrain CV24 and CV48 at full resonance. There is no sound basis here to remove the production low-cutoff whistle or to calibrate its amplitude by taste.

## 5. End-to-end spectral attribution

### Measurement and reference design

The isolated review target links the current production `ambika_engine` and the original oscillator source and tables. A separate namespace copy of the filter header exposes stage values. It preserves the code used for each output sample and was bit-exact against compiled `AnalogVoice` in 70 main and 72 focused cases, covering 12.78 million internal stream samples. It records raw post-VCA core samples, a counterfactual unfiltered stride to the analog output rate, the production decimated stream, and actual `Resampler` output. It also exercises the normal production `Engine::Render` host-rate path through voice allocation, control blocks, patch oscillator bytes, mix and stereo conversion. That path was rendered in 256-frame blocks at 44.1, 48 and 96 kHz with 2× and 4×. Source review of `PluginProcessor.cpp` confirmed that the VST3 wrapper calls this path and then applies gain and channel routing. The review did not instantiate the installed wrapper, which can initialize user settings and preset paths.

- Card conditions were CV168/R128, CV255/R252, and a focused sweep of CV216/240/248/252/254/255 at R252. The normal engine patch settles at CV176/R100 with MIDI 84. Stress cases use MIDI 107 at CV255/R252 and a no-oscillator patch at CV254/R252. All hardware extras are off. One VCA is open in each engine trace, verified from the actual engine. An initial diagnostic patch that zeroed every modulation amount inadvertently opened idle VCAs. Its low-frequency resonant lines vanished when normal envelope-to-VCA routing was restored and one open VCA was verified. The corrected captures and stats are the delivered evidence.
- Stimuli were 1.8 V peak continuous sine, the same sine held exactly at 39,215.686 Hz without quantization, 8-bit quantized held sine, stock oscillator byte streams for saw and FM at MIDI 107, and silent input. The saw/FM streams are direct calls to `voicecard/oscillator.cc` with the stock increment and wavetable resources, using the project's portable AVR arithmetic shims. The `.u8` files are those actual generated bytes. The review did not read a physical AVR SPI bus or verify stock AVR machine code against the host shim byte by byte. The full engine uses its normal digital mixer, so its DAC stream differs from the direct oscillator test.
- Controlled captures use 20,000 settling and 10,000 measurement native periods (0.510 s and 0.255 s). The 7,568.62745 Hz sine has exactly 1,930 cycles per analysis window. Free oscillator, FM and engine captures use a calibrated four-term Blackman–Harris window, at least 2× zero padding, and interpolated local peaks. References use 8×, 16×, 32× and 64× native with one solver step per recorded core sample. The 96 kHz host still uses the production internal rates. High-resolution renders are **numerical references to the same model**. The component estimates in sections 3–4 are a separate reference.
- dBFS is peak spectral amplitude relative to 1.0. For the isolated card path 1.0 equals 2.04 V in the model's normalized units. Engine dBFS uses its actual mix scaling. A float in that path can exceed nominal full scale. dBc is relative to the driven carrier or, for silence, the dominant measured line in that stream. When the intended oscillator is above host Nyquist, the host's locally strongest line is an unsuitable carrier for comparing alias rejection. In that case use the upstream carrier explicitly. Lines near the window floor or zero-padding sidelobes are not presented as attributed signals. The logs retain up to 36 peaks per band, so an absent entry means below the retained ranks unless a dedicated projection is given.
- The two production settings are 78,431.3725 Hz (2×) and 156,862.7451 Hz (4×) after their common 313,725.4902 Hz core. They run one ladder update per core step at these rates. The four-biquad decimator is upstream of the production Kaiser SRC. The 2×/4× control and input conditioning cadence differs slightly, even though both use the same core clock.

### A. Stock oscillator aliases and DAC images

At MIDI 107 the stock increment yields a saw fundamental of 3,950.83 Hz. Its native-stream spectrum has harmonics at 7,901.63 Hz and 11,852.51 Hz, plus reflected lines at 19,461.49 Hz (−48.65 dBFS, −48.06 dBc), 15,510.67 Hz (−48.14 dBFS, −47.56 dBc) and 11,559.82 Hz (−47.36 dBFS, −46.77 dBc). These match the folds of the fifth, sixth and seventh harmonic about native Nyquist to within spectral resolution. The oscillator uses note-dependent bandlimited tables, with residual reflected lines. These lines are present before any virtual analog filter or host resampling and should be preserved. The FM byte stream supplies additional baseband lines, for example 8,926.10 Hz at −58.19 dBFS. It uses a different set of sidebands. Its lines need an FM sideband model for individual order labels.

The ideal 7,568.63 Hz held signal has an image at 31,647.06 Hz, or 39,215.69 − 7,568.63 Hz. The ratio is −12.42 dBc in the 64× reference, as predicted by the zero-order-hold sinc envelope. This is a real analog-frequency component at the output of an ideal hold, above native Nyquist. The continuous sine control has no corresponding image. At the same carrier frequency the unquantized held baseband is −1.63 dBFS versus −1.09 dBFS for the original continuous sine. Quantization additionally puts small discrete lines directly into the baseband. One example is 1,372.55 Hz at −71.05 dBFS, or −69.43 dBc relative to the quantized carrier. The hardware MCP4822 has finite settling, and this review's perfect hold estimates its images without modeling the exact electrical glitch or output impedance.

### B. Nonlinear analog image mixing

A continuous-time nonlinear system can generate `|3f-F|=16,509.80 Hz` by mixing the DAC image at `F−f` and two fundamentals. `|5f−F|=1,372.55 Hz` is also allowed. These combinations differ from direct sampling of an already continuous sine. The unquantized hold control starts with neither baseband line and still generates both in the nonlinear model.

| Card and setting | Held-input product at 16,509.80 Hz, 64× | Held-input product at 1,372.55 Hz, 64× |
|---|---:|---:|
| SVF LP, CV255/R252 | −34.00 dBFS / −33.11 dBc | −42.34 dBFS / −41.45 dBc |
| SVF HP, CV255/R252 | −32.45 / −16.05 dBc | −42.97 / −26.57 dBc |
| SMR4 12 dB, CV168/R128 | −59.16 / −37.37 dBc | −34.10 / −12.32 dBc |
| SMR4 24 dB, CV168/R128 | −95.22 / −50.31 dBc | −37.25 / +7.66 dBc |

The output levels in the table use the **unquantized** held sine. For the 24 dB tap the 7.569 kHz carrier is strongly attenuated, so a lower-frequency product can exceed it. The continuous-sine controls showed no comparable lines. For the 16.510 kHz product, 32× to 64× changed SVF LP by 0.77 dB at stress and the reported SMR examples by 0.02 dB or less. Analog mixing at those frequencies is plausible on real hardware. The levels depend on the nonlinear transfer and band limits, so they remain model predictions. This is why replacing the DAC hold with a bandlimited interpolation ahead of the nonlinear circuit would alter a physical input to the card.

### C. Core solver fold and decimator

At R252 and CV255 with DAC code 128, the 8× SVF LP carrier is 20,011.594 Hz. Its 15th harmonic at about 300.174 kHz exceeds the 8× core Nyquist. Its sampled fold is `313,725.490−15*20,011.594=13,551.584 Hz`. Raw output measures 13,551.588 Hz at −53.12 dBFS, −58.28 dBc. The 31st and 47th also match at about 7,091.59 and 631.62 Hz, at −80.54 and −97.59 dBFS. The stock input is constant and these lines precede the card decimator. The higher-rate references remove the lines at these specific fold frequencies or move the surviving folds with the changed core sample rate. The strongest sub-19 kHz line changes from −53.12 dBFS at 8× to −82.04 at 16×, −103.09 at 32× and −119.77 at 64× for this case. Frequency and amplitude of the real carrier also move with rate, because the state clamp and discretization change. The improvements are numerical predictions and provide a focused regression probe, not a hardware verdict.

For SMR4 with code 128, CV255/R252, the raw 8× carrier is 24,851.66 Hz. It drops to 24,508.45 Hz by 64×, a change of about −24.1 cents. The 12 dB tap's amplitude changes −4.37 to −5.14 dBFS and the 24 dB tap's −9.58 to −10.64 dBFS. A plausible 13th harmonic fold at 9,346.05 Hz is measured near −118.46 dBFS on the isolated 12 dB tap. SMR4's upper carrier can exceed the host Nyquist at 44.1 or 48 kHz. A baseband-only plot does not establish disappearance of the filter oscillation.

The 24 kHz Butterworth stage blocks a different class of alias. In the stress SVF LP/held sine, the raw 74,909.53 Hz component is −35.87 dBFS. A bare stride to the 2× output rate reflects it to 3,521.84 Hz, producing −34.37 dBFS at that location. Production at 3,521.85 Hz is −51.94 dBFS, matching the existing low-band raw line. The surviving signal at that frequency is already in the core. In the SVF LP/saw stress case, the 59,910.83 Hz parent at −29.51 dBFS would produce a strong 18,520.56 Hz line: naive stride −30.38 dBFS, production −47.43 dBFS, raw low-band −47.38 dBFS. Phase can add or subtract the two paths. These comparisons establish that the decimator suppresses the newly folded component while retaining the distinct core signal. They do not use a total-output RMS as an alias estimator.

### D. Final host SRC

A unit sine injected at the real production SRC input independently measures its response. Example measurements at 4× are shown below. With a 0 dBFS source the line value is also the gain relative to that source.

| Injected frequency | 44.1 kHz host | 48 kHz host | 96 kHz host |
|---:|---:|---:|---:|
| 18,000 Hz | 18,000 Hz, −0.48 dBFS | 18,000 Hz, −0.003 dBFS | 18,000 Hz, ~0 dBFS |
| 19,500 Hz | 19,500 Hz, −4.23 dBFS | 19,500 Hz, −0.40 dBFS | 19,500 Hz, ~0 dBFS |
| 22,500 Hz | 21,600 Hz fold, −43.02 dBFS | 22,500 Hz, −12.36 dBFS | 22,500 Hz, ~0 dBFS |
| 25,000 Hz | 19,100 Hz fold, −93.26 dBFS | 23,000 Hz fold, −59.98 dBFS | 25,000 Hz, ~0 dBFS |
| 31,647 Hz | 12,453 Hz fold, −99.85 dBFS | 16,353 Hz fold, −96.76 dBFS | 31,647 Hz, ~0 dBFS |
| 49,000 Hz | 4,900 Hz fold, −133.17 dBFS | 1,000 Hz fold, −110.30 dBFS | 47,000 Hz fold, −44.86 dBFS |

The source of the passband loss is the intentional 0.9 × lower-Nyquist cutoff combined with a finite Kaiser kernel. The 19.5 kHz loss is measurable on a pre-existing line. It is distinct from adding a mirrored line. The decimator greatly attenuates inputs as high as 49 kHz before they reach the production SRC, even though an isolated SRC applied to a unit 49 kHz tone can leak.

In running card traces at 44.1 kHz, the stress 12 dB SMR4 held case shows a 22,705.88 Hz pre-SRC line at −19.01 dBFS and a 21,394.12 Hz host mirror at −68.34 dBFS (−61.28 dBc relative to the driven carrier) at both 2× and 4×. The 24 dB tap gives −72.78 dBFS in the same test. At 48 kHz a 27,363 Hz line in the stress 12 dB saw case has a plausible ~20.632 kHz image at −59.13 dBFS (−51.86 dBc) at 4×. This is marked as a candidate because multiple close parent lines complicate exact attribution. In the fully MIDI-driven, no-oscillator patch at CV254/R252 the SMR4 12 dB whistle at 24,138.51 Hz is −24.33 dBFS at 96 kHz, and its 23,861.49 Hz mirror is −60.34 dBFS at 48 kHz/2× or −59.44 dBFS at 48 kHz/4×. The two frequencies sum to 48 kHz and the upstream 24.139 kHz carrier is above the 48 kHz host Nyquist. The scan of retained peaks found no comparably attributable SRC line below 19 kHz above its −106 dBFS search floor in these card cases. That is a bounded negative result, not a proof over all patches and frequencies.

The cited high-end listening observation used different stimuli and a separate audition decimator. The prior ≤−91.73 dBc at CV144/168 and ≤−64.09 dBc high-stress audition FIR study remains valid for that last offline FIR only. This review establishes plausible and measurable contributions elsewhere. The available listening report cannot identify which mechanism was audible in those files.

### E. Existing fold gate

`FoldSpectrum` takes `Process()` output at the analog internal rate, uses windowed 10 Hz band powers, compares against a 16× same-model path, and declares suspect any 100 Hz–19 kHz bin more than 6 dB above the maximum reference bin within ±150 Hz. It then fails only if the suspect is ≥−50 dBFS. It is useful for one severe isolated line. It cannot cover downstream host SRC or classify digital aliases in the input and products due to analog nonlinearity. Its fixed CV255 inputs miss adjacent stress points. Its baseline has its own numerical folds.

| Independent legacy-score injection | Observed gate result | Consequence |
|---|---|---|
| Actual −35 dBFS spur 100 Hz from a −4 dBFS reference line | No suspect | A nearby unrelated carrier can mask a real fold. |
| Genuine oscillator at −10 dBFS moves by 160 Hz | Failure at −10 dBFS | A solver pitch change can be mislabeled as an aliased line. |
| Isolated −61 dBFS spur | Detected, pass | The absolute threshold intentionally passes some folds. |
| −18 dBFS spurs at 75 Hz and 20.105 kHz | No suspect | The searched band omits both. |
| Isolated −40 dBFS spur at 10.105 kHz | Correct failure | Positive control for the calculation. |

The CV255 SVF's −53.12 dBFS numerical fold is a concrete example below the legacy limit. The SRC's SMR4 48 kHz example is a separate omission by stage and band. Use frequency-matched complex residuals for driven cases and order-tracked frequency bands for free oscillators. Calibrate detection against known injected lines and compare absolute level and dBc separately.

## 6. Production decisions and regression plan

| Priority | Decision | Evidence required to move forward |
|---|---|---|
| 1 | Add end-to-end regression coverage using isolated measurement stages. Record stock-byte peak frequencies and levels, a known ZOH image, the two nonlinear interaction controls, the CV255 SVF fold, and host SRC tone/image tests. | Include controlled injected aliases and a frequency-shift negative control. Retain spectral evidence and source identifiers. Sweep CV216–255 by byte around affected boundaries, plus normal presets, both SMR4 taps, all SVF modes and host 44.1/48/96 kHz. Keep 2× and 4× separate in the report. |
| 2 | Measure physical DAC and analog nodes with the capture plan below. Start with low-current SMR4 equilibrium and SVF diode/capacitor identification. | Compare each candidate with the measured card at the same measured CV, DAC level, rails and temperature. Evaluate error in Hz/cents, voltage/RMS, signed transfer, harmonic and intermodulation levels, and onset or decay rate. Use a second unit or repeatable assembly when claiming a population-level default. |
| 3 | Evaluate a localized high-resonance SVF solver/limiter alternative once voltage and component data are available. Use an implicit current solve as the candidate, with dynamic differential capacitance if measurements support it. | The current high-rate retest reduces one numerical fold by 28.9 dB at 16×, but 8×–64× also changes the carrier and saturation waveform. Require independent analog waveform error to improve, with the solver's own convergence checked at 16×/32×/64×. With the same cap and source assumptions, the 32×–64× midpoint result is stable to about 1 cent and 0.004 dB at CV255. |
| 4 | Test SMR4 bias and buffer corrections using measured operating points before replacing the production asymmetry. Treat the two output taps as shared feedback with separate output loading. | Verify low-cutoff ring-up and decay, test limit-cycle amplitude and pitch under strong drive, estimate stage variation, and compare nominal and fitted parameters against held-out CV/R/temperature points. Explicitly exercise 12/24 dB settings after preset restore. |
| 5 | Consider host SRC transition tuning if calibrated 44.1/48/96 kHz comparisons show a meaningful difference. | Compare in-band attenuation and leakage with a properly bandlimited reference from the same 313.7 kHz stream. Include synthetic stopband injections and actual high-CV card traces. Preserve existing source-domain alias lines and measure latency at each rate. |

The median one-note render time per second of output was about 3.6–4.9% for SVF at 2× and 5.6–5.9% at 4× on this machine, and about 10.7–13.4% for SMR4 at 2× and 10.2–16.7% at 4×. These are wall-clock timings over heterogeneous cases on a shared workstation. A long scheduling outlier is present in the raw table. They do not characterize saturated six-voice realtime CPU. Both production settings use the same nonlinear core rate. Doubling that rate doubles the calls to the core and internal filter, independent of total host CPU. A nonlinear midpoint lookup and solve adds per-step work. If considered for production, benchmark one and six voices on SVF and both SMR4 taps, 2×/4× at all three host rates, with warmed state, realtime-sized audio blocks, median and tail timings, and stable processor affinity or equivalent controlled load. SRC cost scales with the taps per host output sample, and its group delay must remain correctly reported to the host.

The current compiled scalar/SIMD regression passed **21,168,000 sample-exact comparisons**, including silent-hold reactivation. This is a baseline for future review. A proposed change needs a separate scalar/SIMD test and deterministic block-size/reset/denormal tests before integration. If region-specific solver switching is proposed, test boundary modulation, click-free state continuity and CPU cliffs. Keep preset schemas and IDs stable. Test legacy and current presets with both optional additions off and on, reload and compare controls and expected audio. A hardware-backed nonlinear correction would need targeted regression measurements and a documented effect on high-resonance presets. This review contains no calibrated gain or EQ change and requires no preset migration.

## 7. Practical hardware capture

1. **Inventory and calibrate.** Photograph IC and diode markings, PCB revisions, C19, C10/C12 and SMR4 tap wiring. Record ±8 V and +5 V rails, temperature near the card, cutoff trimmer setting and firmware build or SPI capture identifier. Use one card at a time. Calibrate the capture chain in volts per sample with a measured sine. Use the card output and motherboard/individual output separately where available. Run interface loopback for bandwidth, phase, noise and anti-alias characterization. Keep headroom rather than normalizing captures.
2. **Take a paired digital and analog record.** Observe OSC and the card output on the same calibrated clock at 192 kHz or higher. Use the card's sample clock or DAC select/SCK for timing when possible. To see images beyond the audio interface bandwidth, use a digitizer or scope above 500 ksample/s with stated analog bandwidth and input capacitance. Decode DAC command/data words for source-code provenance. For BP, VCA control and SMR4 OTA capacitor nodes use a low-capacitance high-impedance probe, document its input capacitance, and repeat a no-probe output trace. Probe capacitance can materially change a 220 pF integrator.
3. **Measure the linear baseline and actual drives.** Use low-level sine sweeps and a known DAC-code waveform. Hold cutoff/resonance constant, disable unrelated modulation, and log actual control bytes and smoothed DC voltages. Record cutoff CV values 24/48/72/96/144/168/216/240/252/254/255 and resonance from a stable midrange value through onset. Record SVF signed LP/BP/HP ratios and both SMR4 tap responses, including DC with a scope and AC with the interface. Track the CV value on the physical card independently of patch number and note tracking.
4. **Measure SVF limiting.** Record BP and the card output during silence with the VCA open and a short seed, and again with calibrated drives of 10 mV, 0.3 V and 1.8 V peak. Capture at a few temperatures, such as 15, 25 and 40 °C, and both signs of BP. Estimate slope and current from measured OTA input, gain, capacitance and BP derivative. A spare fitted pair or a removed pair can be measured independently with a current-limited fixture at ±0.1/0.3/1/3/10/30/100 µA, plus its data-sheet test point and small-signal capacitance versus bias/frequency. Measure the assembled response with the Zeners in circuit to check the effective capacitance and account for board parasitics. Monitor HP and LP for rail clipping.
5. **Measure SMR4 onset and DC operating points.** Use CV0/24/48/72/96/120, R212/224/252/255 and both tap positions. Record ≥10 s at each near-threshold condition, with an initial small calibrated broadband or sine perturbation and a record after it is removed. Measure all four OTA capacitor and emitter DC voltages, the resonance summing input, the resistor-derived 4.7 kΩ emitter currents, and `I_CUTOFF` or the inferred current through a measured, verified sense point. Stage-one displacement in the model is several hundred millivolts at CV24–48, comfortably measurable without relying on audio alone. Fit the early growing or decaying envelope in s⁻¹, then report carrier, level and harmonics of the settled waveform if present. Repeat with an additional part or board if feasible.
6. **Separate digital from analog high-frequency behavior.** Capture stock high-note saw and FM, a generated known held 8-bit sine, a continuous sine and open-VCA silence at matching CV and voltages. Use a separate high-impedance observation or suitable test input for the continuous sine so the generator and DAC never drive the same node. Compare prominent lines at the measured DAC input and analog output. Reprocess the 192 kHz capture to 44.1/48/96 kHz with a documented reference low-pass and compare the VST3 path at the same format. Preserve raw samples, traces, patch bytes and calibration metadata. Input-origin peaks and repeatable analog mixing products are part of the reference.

The highest-value missing measurements are the fitted SVF pair's I/V and capacitance at operating current, its BP/HP/LP waveforms on ±8 V, and the SMR4 stage-one/stage-four DC offsets plus the sign and size of the low-cutoff ring-up slope. A calibrated instrument on the DAC and analog output in the same take would settle the relevant image-mixing levels more directly than further listening samples.

## 8. Reproduction and verification

Run from the Eureka project root in PowerShell. The wrapper build uses stock production source from the audited tree, with all new files under the review directory. It builds only the console analysis and baseline batch test.

```powershell
Set-Location 'D:\000 software projects\eureka-vst'
$evidence = '.\plugin\build\cpu-10-four-voice\codex-filter-accuracy-review-20261202'
& "$evidence\reproduce.ps1"
```

Equivalent steps inside that directory:

```powershell
cmake -S . -B build -G 'Visual Studio 18 2026' -A x64
cmake --build build --config Release --target review_render ambika_analog_batch_test
.\build\Release\review_render.exe
.\build\Release\review_render.exe spot
node .\circuit.mjs
node .\spectra-summary.mjs
node .\review-summary.mjs
.\build\production\Release\ambika_analog_batch_test.exe
```

| Evidence file | Contents |
|---|---|
| `review_render.cc`, `CMakeLists.txt` | Production linking, bit-exact instrumentation, controlled stimuli, engine path, converter injections and focused stress cases |
| `saw.u8`, `fm.u8`, `held.u8`, `silent.u8` | 30,000 native bytes per stimulus, including the 20,000-byte pre-roll |
| `spectra.csv`, `spot-spectra.csv`, `converter-tones.csv` | Windowed peaks with absolute rate, frequency, dBFS, dBc, band/rank and RMS, plus dedicated converter projections |
| `core-check.csv`, `spot-check.csv`, `engine-controls.csv` | Solver settings, bit-exact comparison, clamp activity, true MIDI/CV/byte data and one-note timings |
| `circuit.mjs`, `svf-circuit.csv`, `zener-iv.csv` | Independent circuit code, component sweeps, numerical convergence and signed I/V data |
| `smr-stability.csv`, `smr-transient.csv`, `smr-long-ringup.csv` | Darlington load approximation, DC equilibrium/residual, stability, and direct time-domain verification of growth and decay |
| `spectra-summary.mjs`, `review-summary.mjs`, `alias-events.json`, corresponding logs | Reproducible interpretation, candidate list, adversarial gate checks, and numerical assertions |
| `scalar-simd.log`, `verification.log`, `input-sha256.txt`, `evidence-sha256.txt` | Existing batch validation, preservation checks and source/output fingerprinting |

Release build used MSVC 19.51.36260.0, Windows SDK 10.0.26100.0, and Node 24.20.0. The production filter header SHA-256 was `E67A616910DB59BE222A62FADC5BC1B3B85855218288D81EA5674036E3B66020` throughout. The audited engine and test inputs matched their starting hashes. This review built only its isolated console targets and did not install, restore, or open a VST3 bundle.

A separate preset/theme task changed six unrelated tracked files and added `docs/PRESET_AND_THEME_PARITY_20261202.md`, which records its installation during this review. The installed binary SHA-256 changed from `F62234EEE675FCC829AD9890A85EC915A692C5A26468ACF8FCA98C909925FF3E` at the start to `EF9EAA374F8675E2783F5272B66AB9AAF9AB8709F454C4ABAFD144E90CE8D703` at the final check, matching that task's record. The module descriptor hash stayed the same. The review preserved those concurrent changes. Both manifests and the tracked-file differences are recorded in the evidence.
