# Ambika voicecard filters: research for schematic-based models

Date: 2026-11-28. Scope: research only (phase 2, decision Q18 in `D:\000 software projects\eureka-vst\docs\PARITY_DECISIONS.md`). No code changed.

**Status update (2026-12-03):** The schematic-reading TODOs in this snapshot were later completed. Ambika 4P remains LP4-only; the optional Shruthi 4PM path now has a separate electrical reconstruction rather than sharing Ambika-specific resonance, limiter and input values. See [SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md](SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md). The original plan below is historical.

Evidence labels follow the TECH-WIKI taxonomy: **SOURCE** (firmware or schematic file in this repository), **DOC** (Mutable Instruments documentation), **DERIVED** (arithmetic on sourced values), **INFERENCE** (plausible, unconfirmed).

## 0. Summary

- All three cards are driven identically by the firmware: an 8-bit cutoff PWM, an 8-bit resonance PWM, a 3-bit mode port and a 12-bit DAC channel for the VCA. Only the analog card differs. One shared "CV front end" can serve all three models.
- **Cutoff scaling is the same on every card by design: 2 PWM steps per semitone, 24 per octave, about 10.6 octaves over the PWM range.** Our current mapping (`12.66 Hz * 2^(cv/24)`) already matches this law; the absolute anchor (lowest frequency) is set on the hardware by the V/Oct trimmer and differs a little per card.
- **SVF**: 2-pole state-variable filter built on an SSM2164 (four exponential gain cells), LP/BP/HP via half a 4052. Model: zero-delay-feedback SVF with exponential (dB-linear) gain cells.
- **4P**: the Shruthi 4-Pole Mission core (SSM2164 four-cell ladder, LM13700 for resonance and VCA) but **LP4 output only, no pole mixing and no mode switching** on Ambika. Model: Tyler Coy's Ripples model is the right base (same chip set, matching 33k cell resistor and 220p capacitor), retuned to Ambika's rails, CV front end and input level.
- **SMR4**: four LM13700 OTA-C cells (SSM2040-style), current-mode resonance feedback with loudness compensation, LP4 (2-pole by jumper). Model: per-stage tanh OTA ladder (Huovilainen-style), the most nonlinear of the three.
- The decisive missing inputs are the **schematic PDFs** (component values on the CV and resonance paths). They are published (links in section 6) but were not read in this pass; reading them is step 1 of the build order.

## 1. What the firmware sends (shared by all cards)

| Fact | Label | Source |
|---|---|---|
| Cutoff, resonance, VCA PWM pins 6, 5, 3; Timers 0/1/2 at prescaler 1, phase-correct PWM: 20 MHz / 510 = 39.2 kHz carrier | SOURCE | `D:\000 software projects\eureka-vst\voicecard\voicecard.cc` lines 35-41, 119-126 |
| Cutoff 8-bit value = `((patch_cutoff * 128) + pitch - 8192 + env/lfo mods) >> 6`. With pitch = note * 128 this is `2 * (patch_cutoff + note - 64)` plus modulation, clipped 0..255: **2 steps per semitone** | SOURCE + DERIVED | `D:\000 software projects\eureka-vst\voicecard\voice.cc` lines 253-255, 311-318 |
| Resonance 8-bit value = `(resonance << 8) >> 6` = `4 * resonance` (patch 0..63 gives 0..252) plus modulation | SOURCE + DERIVED | same, lines 255, 319-320 |
| Mode: `vcf_mode` = 3-bit parallel port on PortC low bits, written with codes 0..3 (LP, BP, HP, NOTCH); the UI exposes LP..HP only | SOURCE | `voicecard.cc` lines 43, 129, 143; `D:\000 software projects\eureka-vst\common\patch.h` line 230; `controller\parameter.cc` line 486 |
| VCA: 12-bit DAC channel; if `log_vca` (PB0, ATmega pin 14) is low, the value goes through `lut_res_vca_linearization`, else `vca * 16` | SOURCE | `voicecard.cc` lines 62-70 |
| **The SVF card ties pin 14 to ground** (its SSM2164 VCA is exponential, linearised in software); the other cards leave it open (LM13700 linear VCA) | DOC (resolves the earlier open question in the TECH-WIKI inbox note) | [Ambika voicecards](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards) |
| CV smoothing: SVF card C19, "68nF is recommended" (original 33nF gave "snappier, clickier" envelopes); resistor value not stated | DOC | same page |
| SMR4mkII (Shruthi) smoothing corner on the cutoff CV: 1/(2 pi R25 C20) = 329 Hz, carrier attenuated by 40 dB | DOC | [smr4mkII_analysis.tex](https://raw.githubusercontent.com/pichenettes/shruthi-1/ee91d0e6b95bb016776d8017f3cc95ad34ef69cc/shruthi/hardware_design/documentation/smr4mkII_analysis.tex) |
| Tracking design: `V_fin = Vcc (n + note - 64) / 128`, 5/128 V per semitone (0.46875 V/oct), 10.67 octaves, ratio 1625 | DOC | same |
| 4PM: with V/Oct set, cutoff spans "10.66 octaves", "12 Hz to 19.5kHz" | DOC | [Shruthi 4PM](https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm) |
| Calibration on all Ambika cards: one V/Oct trimmer, set so the self-oscillating tone (cutoff 63, resonance 63, oscillators off) is in tune C3 to C4; then "roughly 4 octaves" of playable range | DOC | Ambika voicecards page |

### How our code compares

`D:\000 software projects\eureka-vst\plugin\engine\analog.cc` (driven from `engine.cc` line 450 with the voicecard's 8-bit cutoff, resonance, mode and VCA):

| Item | Ours | Hardware | Change needed |
|---|---|---|---|
| Cutoff law | 12.66 Hz * 2^(cv/24), 12.7 Hz..20.2 kHz | 24 steps/octave; 12 Hz..19.5 kHz (4PM), 14.9 Hz..22.8 kHz ideal (SMR4mkII) | Law correct. Make the anchor per card (and an optional "trimmer" offset of a few semitones). |
| CV smoothing | 1-pole, 1.5 ms (about 106 Hz) | about 329 Hz (SMR4mkII); SVF 68 nF with unknown R | Per card, from the schematics. Faster than ours: our filter envelopes are slightly duller than hardware. |
| PWM ripple | none | 39.2 kHz carrier attenuated 35-40 dB | Optional: inject ripple only if it is audible in references; probably skip. |
| Resonance law | damping k = 1.41 - 1.39 * r, linear in the PWM value | SVF: Q set by an SSM2164 cell (exponential in CV, INFERENCE); 4P/SMR4: LM13700 OTA current (linear in CV after a V-to-I converter) | Per card. |
| VCA law | linear (vca / 255) | SVF: exponential cell * firmware LUT, net about linear; 4P/SMR4: linear OTA | Keep linear; optionally apply the LUT * exponential pair for the SVF to reproduce its residual curve. |
| Mode | LP/BP/HP/notch on one SVF | SVF: half-4052 switch of 3 outputs; 4P and SMR4: LP4 only (INFERENCE: mode lines unconnected) | 4P and SMR4 ignore mode. |
| Nonlinearity | rational tanh on the first integrator | per card (below) | Per card. |
| Rate | 2x oversampling of 39.2 kHz (78.4 kHz) | analog | Keep for SVF; 4P/SMR4 likely 2-4x more. |

## 2. SVF card (stock, 2-pole)

**Hardware.**
- "2-pole multimode SVF"; VCA is an "SSM2164 expo gain cell"; a "digitally controlled SPQT switch (half 4052)" commutes LP, HP and BP, driven through MOSFET level shifters from +/-8 V. (DOC, Ambika voicecards page.)
- Parts in the Eagle file: SSM2164 (V2164), 4052, TL072, TL084, 33k, 15k, 560p. No LM13700 (SOURCE: `D:\000 software projects\eureka-vst\voicecard\hardware_design\pcb\Voicecard-SVF-v05.sch`, part strings only). The task brief's "LM13700 + SSM2164" for this card is not supported by the parts list.
- INFERENCE: the 2164's four cells are used as two integrator gains, one resonance (damping) gain and the VCA. A 2164 cell with 33k / 560p gives 1/(2 pi 33k 560p) = 8.6 kHz at unity gain; the 2164's gain above unity extends this to the top of the range. To be confirmed in `svf_analysis.pdf`.
- The 4th switch position (firmware code 3, "notch") is not described; what it outputs on hardware is unknown.

**Recommended model.** Zero-delay-feedback (TPT) state-variable filter (Zavalishin, *The Art of VA Filter Design*, SVF chapter), which is what we have, re-parameterised from the schematic:
- integrator gain g from the 2164 law: gain (dB) = -k_2164 * V_ctl (about -33 mV/dB, DATASHEET), so cutoff is exponential in the cutoff CV with the card's scale;
- damping from the resonance 2164 cell: k = k_max * 10^(-V_res / (20 * 0.033 V)) clamped at the minimum the circuit allows (INFERENCE until the schematic gives the resistor network);
- saturation: soft clip at the op-amp rails (TL07x on +/-8 V, about +/-6.5 V) on the integrator outputs, and the 2164's mild input-level distortion; solve with one tanh in the loop (cheap semi-implicit form) or a 2-iteration Newton step;
- 2x oversampling at 39.2 kHz native (as now). CPU: about 15-25 flops per sample per voice; negligible.

**Parameter mapping.** cutoff 8-bit -> CV after the RC smoother -> 2164 gain -> g = tan(pi fc / fs); resonance 8-bit -> RC -> 2164 gain -> k; mode 0/1/2 -> LP/BP/HP.

**Verification.** (1) Self-oscillation tuning: with cutoff/resonance 63 and oscillators off, C3 to C4 must be one octave (the hardware calibration test). (2) Small-signal magnitude curves compared with the analysis PDF. (3) The official comparison recording [ambika_filters.mp3](https://pichenettes.github.io/mutable-instruments-diy-archive/static/audio/ambika_filters.mp3) (patch content unknown; useful for ear and spectral comparison only).

## 3. 4P card (4-pole, Shruthi 4PM core)

**Hardware.**
- "uses the same core as the 4-Pole Mission Shruthi-1 filter board, but only provides the LP4 output" (DOC, Ambika voicecards page). So Ambika's 4P has **no pole mixing, no 15 modes and no resonance "flavours"**; those exist only on the Shruthi 4PM, controlled by the Shruthi firmware 0.96+ over its extension port.
- 4PM core: "filter core is based on a SSM2164"; "A LM13700 is used as a global VCA and for resonance control, with loudness compensation" (DOC, [Shruthi 4PM](https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm)).
- Ambika 4P parts: SSM2164, LM13700, TL072, TL074, 33k, 220p, 560p (SOURCE: `Voicecard-4P-v01.sch` part strings). DERIVED: a 33k / 220p cell gives 1/(2 pi 33k 220p) = 21.9 kHz, consistent with a top cutoff near 20 kHz.
- INFERENCE: firmware mode codes reach no switch on this card, so mode does nothing.

**Ripples model vs 4P** (Tyler Coy's VCV Audible Instruments Ripples, ported in Milkman's fork, commit `6329a29`, 2026-11-24, `milkman/master:plugin/engine/ripples/ripples_core.h`):

| Aspect | Ripples model | Ambika 4P | Verdict |
|---|---|---|---|
| Cells | 4 SSM2164 VCA-integrator cells, `dv/dt = -A/RC (vin + vout)`, R = 33k, RC sized for 20 kHz | SSM2164 4-cell core, 33k + 220p | **Same** (strong match of values) |
| Resonance | LM13700 OTA (tanh) in the feedback, 22k/1k divider; feedforward of high-passed input for loudness compensation | LM13700 resonance "with loudness compensation" | Same principle; divider and feedforward values unconfirmed for 4P |
| Even harmonics | heuristic cell self-modulation 0.01 | not modelled in any source | Keep as a tuning parameter |
| Rails / clipping | op-amp saturation 10.6 V (Eurorack +/-12 V) | +/-8 V card rails (DOC for SVF switch supply; INFERENCE for 4P) | **Must change** to about +/-6.5 V |
| CV front end | Eurorack V/oct and 0..12 V knob into V-to-I converters | 0..5 V PWM through RC into Ambika's own converters | **Must replace** with Ambika's network |
| Input level | 100k into 33k (x0.33) on a 10 Vpp Eurorack signal; our port assumes +/-1 = 5 V | voicecard DAC level into the card's input resistor (unknown) | Determines how hard it saturates; get from schematic |
| Outputs | LP4, LP2, BP2 (and VCA) | LP4 only | Expose LP4 only for parity; LP2/BP2 would be extras |
| Integration | RK2 at oversampled rate (AA filter factor) | n/a | Fine |
| Build | `ext_vector_type` (Clang only) | n/a | Needs a portable float4 for MSVC |

**Judgement:** close in core and character; not yet a 4P model. Retuning the CV front end, rails, input level and resonance law from the 4P schematic turns it into one. Licence: GPL-3.0 (already accepted in the fork).

**Recommended model.** Coy's 4-cell model as the base, LP4 only, Ambika constants; RK2 as in Ripples at 4x the 39.2 kHz native rate (156.9 kHz), or a ZDF 4-pole ladder with the OTA tanh solved by one Newton step (D'Angelo and Valimaki 2013/2014 for the per-stage solution approach). CPU: roughly 4-8x the current SVF per voice; still small for 6 voices.

**Parameter mapping.** cutoff 8-bit -> RC -> exponential converter -> cell gain A = 2^(V/V_oct) (scale and anchor from schematic, 24 steps/octave by design); resonance 8-bit -> RC -> V-to-I -> OTA I_abc; VCA -> LM13700 linear.

**Verification.** Self-oscillation tuning test; LinearResponse curves (already in the port) against the circuit's small-signal transfer from the schematic; ambika_filters.mp3.

## 4. SMR4 card (4-pole OTA-C)

**Hardware.**
- "same topology as the SMR4mkII", with "OTA / op-amp integrator cells replaced by OTA-C-Darlington buffer cells. This saves a quad op-amp"; "The difference can be heard when increasing the resonance" (DOC, Ambika voicecards page). One 20k trimmer "used to adjust the response of the filter" (DOC, [Ambika SMR4 build](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/smr4)).
- Parts: LM13700 x2, TL072, TL074, TL084, 10k, 18k (SOURCE: `Voicecard-SMR-v04.sch` part strings). Two LM13700 = four OTAs for the four cells; resonance and VCA must therefore use other parts or cells (INFERENCE; the Shruthi mkII uses three LM13700).
- SMR4mkII analysis (DOC, analysis .tex, Shruthi version): four OTA-integrator one-pole cells taken "closely" from the SSM2040 datasheet; R_b = 10k, R_s = 220 ohm, C = 1 nF. Cell input `V+ = R_s/(R_b + 2R_s) (V_in + V_out)` = 0.0211 (V_in + V_out) (DERIVED); `f = 19.2 I_freq / (2 pi C (R_b + 2R_s)/R_s)` = 6.44e7 Hz/A * I_freq (DERIVED; 0.23 uA -> 14.5 Hz, 0.125 mA -> 8 kHz). Exponential converter: PNP pair, V_T not temperature compensated (about +/-10 % over +/-5 C). Resonance: current from a resonance VCA injected at the first cell's summing node; its input is the filter output plus some unfiltered input through an "undersized capacitor" to compensate the 4-pole loudness drop. Op-amps clip near +/-3.7 V on the Shruthi's +/-5 V rails. 2-pole output by jumper.

**Recommended model.** Nonlinear OTA ladder: each cell `dv/dt = (I_abc / C) * tanh(0.0211 (v_in + v_out) / (2 V_T))` scaled by the cell's transconductance law (Huovilainen 2004 structure, which is exactly an OTA cascade with per-stage tanh). Resonance as a current-mode OTA feedback with the high-passed input feedforward. Darlington-buffer cells (Ambika variant) add a small level-dependent offset/asymmetry: model as a slight even-order term per cell, tuned by ear. Solve per sample with a ZDF ladder plus one or two Newton iterations (Zavalishin ladder chapter; D'Angelo/Valimaki), or Huovilainen's explicit form at higher oversampling. 4x oversampling of native (156.9 kHz). CPU: about 8x the current SVF per voice, the costliest of the three.

**Parameter mapping.** cutoff 8-bit -> RC (329 Hz on mkII) -> inverting summer -> PNP expo -> I_freq -> f via 6.44e7 Hz/A (Shruthi values; Ambika values from `Ambika-SMR-v04.pdf`); resonance -> resonance OTA current; mode ignored (LP4 fixed; 2-pole is a hardware jumper, could be a plug-in option).

**Verification.** Self-oscillation tuning; the analysis document's validation numbers (14.5 Hz at 0 V, 8-48 kHz span of the trimmer) as unit tests of the CV path; ambika_filters.mp3.

## 5. Recommended build order

1. **Read the schematics** (section 6 links; PDFs are vector/scanned, a text pass did not extract them) and fill a per-card table: input resistor, CV summing network, RC smoother, expo scale, resonance network, rails. Also extract the 15-mode coefficient table from `pole_mixing.pdf` only if the user wants 4PM modes as an extra.
2. **Shared CV front end** in `analog.cc`: per-card RC smoothing, cutoff anchor and scale, resonance law, VCA law; unit tests for the firmware-value-to-Hz mapping and the self-oscillation tuning test.
3. **SVF** re-parameterised (default card, smallest change, keeps current CPU).
4. **4P** from the Ripples core with Ambika constants and a portable float4.
5. **SMR4** nonlinear OTA ladder.
6. **Card selector** per voice (the hardware allows mixed cards) and listening/spectral comparison against ambika_filters.mp3.

## 6. Sources

- Ambika voicecards (overview, SVF, SMR4, 4P, tuning): https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards
- Ambika technical notes (PWM CVs, DAC): https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/technotes
- Ambika SMR4 build: https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/smr4
- Schematics (not yet read): [Ambika-SVF-v05.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SVF-v05.pdf), [Ambika-4P-v01.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-4P-v01.pdf), [Ambika-SMR-v04.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SMR-v04.pdf), [Shruthi-Analog-PoleMixing-v02.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Shruthi-Analog-PoleMixing-v02.pdf), [Shruthi-Analog-SMR4-mkII-v02.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Shruthi-Analog-SMR4-mkII-v02.pdf)
- Analyses: [svf_analysis.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/svf_analysis.pdf) (not yet read), [pole_mixing.pdf](https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/pole_mixing.pdf) (text not extractable by the fetch), [smr4mkII_analysis.tex](https://raw.githubusercontent.com/pichenettes/shruthi-1/ee91d0e6b95bb016776d8017f3cc95ad34ef69cc/shruthi/hardware_design/documentation/smr4mkII_analysis.tex) (read)
- Shruthi 4PM: https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm ; SMR4 / mkII: https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/smr4 , https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/smr4mkii
- Reference audio: https://pichenettes.github.io/mutable-instruments-diy-archive/static/audio/ambika_filters.mp3
- BOMs (Google Sheets, one key, gid 1 = SMR4, 2 = SVF, 3 = 4P): https://docs.google.com/spreadsheet/pub?key=0Ai4xPbRS5YZjdHl4MG1PWkxONzg2ZFdRYXJrMzZvTWc&single=true&gid=2&output=html
- Papers: V. Zavalishin, *The Art of VA Filter Design* (Native Instruments, rev. 2.1.2, 2020): SVF and ladder chapters; A. Huovilainen, "Non-linear digital implementation of the Moog ladder filter", DAFx 2004; S. D'Angelo and V. Valimaki, "Generalized Moog ladder filter" (IEEE/ACM TASLP 2014) and "An improved virtual analog model of the Moog ladder filter" (ICASSP 2013); T. Stilson and J. Smith, "Analyzing the Moog VCF with considerations for digital implementation", ICMC 1996. (General background; not re-read in this pass.)
- Firmware: `D:\000 software projects\eureka-vst\voicecard\voicecard.cc`, `voicecard\voice.cc`, `common\patch.h`.

## 7. Open questions for the user

1. Do you own an Ambika (or any of these cards) for measurements? Even a few recordings (self-oscillation at several cutoff values, a saw through each mode at fixed cutoff/resonance) would turn this from "schematic-plausible" into "measured".
2. Card selection: one global card choice, or per voice as on hardware (mixed cards in one Ambika)?
3. 4P: strict parity (LP4 only), or also offer the Shruthi 4PM's 15 pole-mix modes and flavours as a clearly marked extra?
4. SMR4: expose the hardware 2-pole jumper as an option?
5. CPU budget: is 4x oversampling per voice for 4P and SMR4 acceptable (six voices)?
