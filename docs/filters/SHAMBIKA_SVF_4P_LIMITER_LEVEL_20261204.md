# SVF and 4P self-oscillation limiter level (2026-12-04)

Work session: `filter-parity-fable` (child of `cpu-opt-qualify`). Isolated candidate only; nothing in `D:\000 software projects\eureka-vst\plugin\` was edited, nothing installed or committed.
Work folder: `D:\000 software projects\eureka-vst\work\filter-parity-fable-20261204\` (candidate tree `cand\`, logs, scripts).

**Result in one paragraph.** The SVF and plain-4P whistle level is set by a voltage clamp that does not behave like the real back-to-back 3.6 V Zener pair. A datasheet-anchored current law for that pair makes the **SVF** whistle 5.7–12.5 dB quieter (louder at high cutoff, quieter at low cutoff) and moves its pitch from −4…−14 cents to −1…−2.5 cents; this SVF-only candidate is gate-tested below. The same law on the **4P** fails three engine checks (pitch +114…+158 cents, in-tune table, passband sine level) and puts the 4P whistle at or below the SMR4 at low cutoff, which contradicts owner reports; it is rejected, and the evidence points at the 4P resonance loop rather than its limiter. **No hardware recording in the project can confirm or refute either change**: none contains an identified SVF or 4P self-oscillation with known settings and level. All law parameters therefore stay at their datasheet nominal values and are **unverified against hardware**. A volunteer recording procedure for a Shruthi Dual SVF (same limiter parts) is the route to verification.

## 1. Settled before choosing this gap

1. **Why the 4PM component candidate fails the gates.** The nominal-part 4PM model (SPICE-matched within 0.133 dB) fails the LP4 MS spread, response and onset gates because those gates encode the current idealised model's behaviour, not a hardware measurement. With no calibrated board data the conflict cannot be resolved either way; `SHAMBIKA_4P_4PM_CALIBRATION_BLOCKER_20261203.md` stands. Not reworked here.
2. **"Acquired recordings" versus "missing measurements".** The project holds acquired hardware audio (`D:\000 software projects\eureka-vst\docs\filters\HARDWARE_RECORDINGS_SEARCH.md`): musical clips with unknown input, note, cutoff, resonance and gain. Section 6 tests what they can constrain. "Missing" refers only to controlled electrical measurements. The project owner has no Ambika or other hardware; no measurement is requested from them.
3. **Gap chosen.** The SVF and plain-4P whistle level is set entirely by the limiter model. Production uses a hard voltage clamp (`ZenerClamp`) that is not a current law, and the two cards use inconsistent knees for the same part pair (SVF 3.6 V, 4P 4.3 V).

## 2. Reference target

Back-to-back 3.6 V Zener pair across the 220 pF capacitor (SVF band-pass integrator; 4P first cell).

- **Law family.** Reverse Zener exponential with fixed series resistance plus one forward junction (Vbi 0.7–1.3 V, Vz 3.53–3.67 V, Rs 0–12.5 Ω, generic or 1N4148-like forward junction), each anchored to the Nexperia BZX79-B3V6 datasheet point (3.60 V at 5 mA; differential resistance 375 Ω at 1 mA). Fit table: `pair_law_fit.txt`. Central law: Vbi 1.0 V, Vz 3.60 V, Rs 6 Ω, generic forward, B = 36.47.
- **Whistle operating point.** At equilibrium the pair absorbs only the loop's excess gain: at 483 Hz about G = |D|·2πfC ≈ 4.7e-8 S, i.e. about 0.1 µA near 2 V. The whistle level is set by the sub-µA tail of the law, far below the 1 mA datasheet point; the family brackets that extrapolation.
- **Hard bound (law-independent).** Any 3.6 V pair at nA currents sits at or below about 4.0 V peak. Production SVF stage-1 peaks are 3.73–4.26 V (inside the bound at low cutoff, outside it above cutoff ~190); production 4P peaks are 4.44–4.87 V, outside it everywhere.
- **Designer statement.** The Shruthi SVF design note (§2.4) says head-to-head Zeners across the BP integrator soft-limit the oscillation, and that 4.7 V parts kept TL07x op-amps (clipping near ±3.6 V on ±5 V rails) off their rails. A pair that limits well below its nominal voltage is what a current law predicts and a voltage clamp does not.

Reference method: time-domain solution of the card loop with the law at the 2x core rate (313.6 kHz) plus a describing-function bracket over the law family (`limiter_reference.py` → `limiter_reference.csv`, `limiter_reference.png`). Resonance 252/255 (63 of 63).

| Card | Cutoff | Production clamp (dBV) | Law, central (dBV) | Law family min…max (dBV) | Production stage-1 peak (V) | Law stage-1 peak (V) |
|---|---|---|---|---|---|---|
| SVF | 48 | 8.68 | −2.68 | −9.92 … −1.47 | 3.73 | 1.04 |
| SVF | 96 | 8.81 | −0.87 | −6.07 … +0.08 | 3.80 | 1.28 |
| SVF | 144 | 8.98 | +0.83 | −3.03 … +1.53 | 3.90 | 1.56 |
| SVF | 192 | 9.26 | +2.42 | −0.56 … +2.91 | 4.05 | 1.86 |
| SVF | 240 | 9.63 | +3.92 | +1.56 … +4.25 | 4.26 | 2.22 |
| 4P | 48 | 1.14 | −10.04 | −15.06 … −9.71 | 4.44 | 1.37 |
| 4P | 96 | 1.25 | −8.35 | −12.33 … −8.29 | 4.51 | 1.64 |
| 4P | 144 | 1.42 | −6.86 | −10.05 … −6.92 | 4.62 | 1.94 |
| 4P | 192 | 1.67 | −5.30 | −8.04 … −5.57 | 4.74 | 2.27 |
| 4P | 240 | 2.09 | −3.33 | −6.23 … −4.22 | 4.87 | 2.64 |

Production SVF is 6.8–8.7 dB above the loudest law in the family at every cutoff; production 4P is 6.3–10.9 dB above it. The Python 4P loop is a simplified copy of the C++ 4P (about 1 dB difference in absolute level); the Python SVF matches the C++ SVF to within 0.12 dB up to cutoff 192.

**Whistle shape (calibration-free, `whistle_shape.py` → `whistle_shape.csv`).** Both limiters give a near-pure sine, because the whistle needs only a tiny amount of limiting. SVF LP third harmonic: −41.4…−42.0 dB (production) versus −44.8…−45.7 dB (law); BP −31.9…−32.5 versus −35.2…−36.2 dB; second harmonic below −100 dB for both. 4P output third harmonic: −47…−48 dB (production) versus −44 dB (law). Both match the owner fact "cutoff 64, resonance 63 gives a sine-like tone"; the 3.5–4.5 dB third-harmonic difference is too small to separate the laws in an uncontrolled recording. **Level relative to a known passband signal is the only strong discriminator.**

## 3. Candidate

Patch scripts (applied only to the copy `cand\plugin\`):

- `apply_pair_law_candidate.py`: exports the central law's inverse table (`cand\plugin\engine\pair_law_iv.h`, 0–12 V, 1/256 V steps, built per core rate); `PairLimit` solves the backward-Euler step y + κ·I(y) = x on the 220 pF node (κ = step / 220 pF). Applied in the scalar SVF and 4P, the SSE SVF and the AVX2 SVF/4P lane loops. Mission 4PM and the soft (MS / whacky) diode paths are untouched.
- `fix_pair_law_storage.py`: tables held in a static 32-slot cache (the first build overflowed the stack with per-instance 24 KB tables).
- `apply_svf_only.py`: after the 4P results (section 4), the 4P path is back on the production clamp; `AMBIKA_PAIR_LAW_4P=1` re-enables it for study.
- `apply_level_match.py`: the "level match" addition (on by default in the legacy additions; trims each card so all self-oscillate at one level) trimmed the SVF low-pass by −9 dB from resonance 48 of 63 up, which offset the over-loud clamp whistle. With the pair law that trim double-counts. Native SVF low-pass levels (mean of notes 36–84, `ambika_note_level_test level-sweep` with `NLT_NO_LEVEL_MATCH=1`, `level-sweep-before-retrim.txt`), production minus pair law: resonance 32: +0.05 dB, 40: +0.86, 48: +6.60, 56: +6.51, 63: +6.40. The pair-law trim adds these offsets (−2, −3.65, −2.4, −2.5, −2.6 dB) so the matched level, which the other cards' trims were built against, is unchanged. The production table stays under `AMBIKA_PAIR_LAW=0`. With level match off (the hardware-faithful setting) the full change is heard: the SVF whistle goes from 13.9 dB above the SMR4 to 7.9 dB above it at resonance 63.
- Switches: `AMBIKA_PAIR_LAW=0` selects production for both cards in the same binary, so before/after numbers come from one build.
- `apply_bench_mode.py`: adds `ambika_filter_bench pair-law-levels` (settled whistle, card output, in-tune whistle off).

## 4. Before/after numbers (C++, one binary, `AMBIKA_PAIR_LAW=0` versus pair law on SVF and 4P)

Source: `levels-production.txt`, `levels-candidate.txt`. Resonance 255; resonance 236 differs by under 0.3 dB and 3 cents.

| Card | Cutoff | Production | Candidate | Change |
|---|---|---|---|---|
| SVF | 24 | 8.55 dBV, −13.7 c | −3.79 dBV, −1.8 c | −12.3 dB |
| SVF | 72 | 8.63 dBV, −12.4 c | −1.81 dBV, −2.1 c | −10.4 dB |
| SVF | 120 | 8.78 dBV, −10.8 c | −0.06 dBV, −2.3 c | −8.8 dB |
| SVF | 168 | 8.99 dBV, −8.9 c | +1.55 dBV, −2.5 c | −7.5 dB |
| SVF | 216 | 9.20 dBV, −6.9 c | +2.95 dBV, −2.5 c | −6.3 dB |
| SVF | 240 | 8.96 dBV, −5.5 c | +3.26 dBV, −2.2 c | −5.7 dB |
| 4P | 24 | 2.00 dBV, +47.5 c | −9.62 dBV, +157.7 c | −11.6 dB |
| 4P | 72 | 2.09 dBV, +46.7 c | −7.93 dBV, +152.6 c | −10.0 dB |
| 4P | 120 | 2.21 dBV, +45.0 c | −6.37 dBV, +147.1 c | −8.6 dB |
| 4P | 168 | 2.40 dBV, +41.8 c | −4.87 dBV, +141.1 c | −7.3 dB |
| 4P | 216 | 2.62 dBV, +39.1 c | −3.31 dBV, +137.5 c | −5.9 dB |
| SMR4 | 24…216 | −6.85 … −6.81 dBV | identical | 0 |

SVF ordering against SMR4 holds everywhere (candidate SVF ≥ −4.04 dBV; SMR4 ≤ −6.66 dBV). Candidate 4P falls below SMR4 at resonance 255 for cutoff ≤ 96 (−9.62 … −7.14 dBV versus −6.8 dBV), contradicting owner reports that the 4P resonance is louder than the SMR4.

## 5. Gates

All runs: Release build of the isolated copy `D:\000 software projects\eureka-vst\work\filter-parity-fable-20261204\cand\`, full `ctest` (8 suites). `ambika_analog_batch_test` compares the scalar and AVX2 voice paths sample for sample, so a pass means they are identical.

| Run | Log | Result |
|---|---|---|
| Production (`AMBIKA_PAIR_LAW=0`) | `ctest-production.log` | 8/8 passed |
| Pair law on SVF and 4P | `ctest-candidate.log` | 6/8. `ambika_engine_test`: 3 failures, all 4P (self-oscillation pitch within 100 cents; in-tune whistle within 2 cents; full-level sine 2.094 V against 2.15 V). `ambika_note_level_test`: card spread at resonance 63 was 6.5 dB, over the 3 dB limit (SVF −32.1, SMR4 2-pole −25.7), caused by the level-match trim counting twice (section 3). Scalar/AVX2 identical (analog batch passed, 680 s). |
| **SVF only, level-match retrimmed (recommended)** | `ctest-svf-only.log` | **8/8 passed** (666 s). Scalar/AVX2 identical. |
| Same binary, `AMBIKA_PAIR_LAW=0` | `ctest-svf-only-prodswitch.log` | engine and note-level 2/2 passed: production behaviour is preserved behind the switch |

Bench check of the SVF-only build (`levels-svf-only.txt`): the SVF rows equal the full candidate's, and the 4P and SMR4 rows equal production's exactly.

Level match after the retrim (`level-sweep-svf-only-matched.txt`, mean RMS over notes 36–84, level match on), SVF low-pass:

| Resonance | Production | SVF-only candidate |
|---|---|---|
| 32 | −30.12 dB | −30.17 dB |
| 40 | −30.31 dB | −30.32 dB |
| 48 | −26.68 dB | −26.68 dB |
| 56 | −25.91 dB | −25.92 dB |
| 63 | −25.75 dB | −25.75 dB |

Card spread at resonance 63 with level match on is back to 1.4 dB (SVF −25.75, SMR4 −27.05, SMR4 2-pole −25.69).

## 6. What the existing hardware recordings can constrain

Inventory: all decoded clips in `D:\000 software projects\eureka-vst\plugin\build\cpu-10-four-voice\online-hardware-analysis-20261202\decoded\` (read only; sources and licences in `D:\000 software projects\eureka-vst\docs\filters\refs\mutable-filter-audio-20261202\manifest.csv`). The 4PM band-reject and rmmedia P4/Polivoks clips are not decoded and have no documented settings either.

| Clip | Board | Known settings | Gain chain | Self-oscillation found |
|---|---|---|---|---|
| af-486023/24/25 svf-hp/lp/bp | SVF | mode only; cutoff/resonance moved by hand | normalised after recording | none |
| af-486026/27/28 smr24/6/12 | SMR4 | mode only | normalised | none |
| af-478049 svf-poly | SVF, polyphonic patch | none | unknown | 8 tonal stretches, all played notes (purity 0.67–0.83, strong harmonics) |
| af-478053 mono | unknown card | none | unknown | 6 tonal stretches, played notes; one 16.5 kHz line (artefact) |
| official ambika_filters | all cards, sequenced demo | none | unknown | none |
| rmmedia smr4 | SMR4 | none | unknown | 42 Hz near-pure tone (purity 0.99), SMR4 only |

Scanner: `scan_whistle_segments.py` → `rec\whistle_segments.csv` (8192-point frames; a stretch counts when one spectral line holds ≥ 60 % of the energy for ≥ 0.4 s at a steady pitch).

**Identifiability.**

| Parameter | Constrained by recordings? | Value kept |
|---|---|---|
| Absolute whistle level (sets Vz, Is, emission factor at sub-µA) | No: no SVF or 4P whistle with a known gain chain or a same-take reference | Datasheet-anchored central law, **unverified** |
| Whistle level relative to the passband | No: no clip has both a known whistle and a known passband signal | as above |
| Whistle waveform shape (H3/H1) | No: no identified whistle; laws differ by only 3.5–4.5 dB | as above |
| Whistle pitch offset | No: cutoff values unknown in every clip | as above |
| Forward junction, Rs | No (and they barely affect sub-µA operation) | nominal |

No fit was possible, so there is no held-out validation to report: the identifiable set is empty. Qualitative owner statements used as checks: (a) SVF and 4P resonance louder than SMR4: SVF candidate passes, 4P candidate fails at low cutoff; (b) sine-like whistle at cutoff 64, resonance 63: both limiters pass; (c) SMR4 self-oscillation quieter at low cutoff: the model's SMR4 is flat with cutoff (−6.85 … −6.66 dBV); open, outside this gap.

## 7. Verification route: volunteer Shruthi boards (no Ambika needed)

Request sent to the volunteer: `D:\000 software projects\eureka-vst\work\filter-parity-fable-20261204\RECORDING_REQUEST_short.md` (Dual SVF and 4PM, three takes each: resonance 63 at cutoff 100/80/60/40; resonance stepped down by 4 at cutoff 80 until the whistle stops; a saw reference at resonance 0, cutoff 127). The earlier long guide `RECORDING_PROCEDURE_volunteer.md` is superseded and contains page-name and test-note errors; do not use it.

Analysis plan for the returned takes (no settings beyond those three takes are assumed):
- **Whistle-to-saw ratio** (take 1 against take 3, same input gain): the calibration-free number that separates the laws by about 10 dB. Compare per cutoff step with the model rendered at the same Shruthi values.
- **Level slope across cutoff 100→40** (take 1): over the matching Ambika span (cutoff byte about 192→72) the law predicts the SVF whistle falling about 4 dB and the clamp under 0.5 dB (section 4). The Shruthi cutoff-to-frequency scale must be checked against the measured whistle pitch before this comparison is used.
- **Onset resonance** (take 2): the last step that still whistles bounds the loop gain independently of the limiter.
- The Jam-mode note is not stated in the manual; the whistle frequency is read from the audio, and the saw level does not depend on the note. Shruthi cutoff values above about 110 at full resonance glitch on the SVF, so the request stays at or below 100.

| Board | Transfer to Ambika | Use |
|---|---|---|
| Shruthi Dual SVF | Same back-to-back 3.6 V Zener pair, 220 pF styroflex integrator capacitors, V2164 cutoff cells, ±5 V rails as the Ambika SVF. Differs: TL07x op-amps, Shruthi CV scaling (cutoff 0–127, resonance 0–63 from AVR PWM). | Direct test of the SVF law: whistle level against the same-take saw, slope against cutoff, onset resonance. |
| Shruthi 4PM | Stage-1 limiter switched by a 4053: 2.4 V Zeners D4/D5 ("liquid") or 1N4148 D2/D3 ("ms"); 220 pF or 10 pF; resonance divider 1k/11k (Ambika 4P: 10k/470); feedforward 1k/101k; LM13700 VCA. | Different parts: checks the method and the Mission 4PM model, not the 4P law. |
| Shruthi Polyvoks | No Ambika counterpart in scope. | Context only. |
| Ripples V2 | V2164 + LM13700 core on ±12 V; resonance CV self-oscillates at about 4 V and compresses above 5 V; input-diode overdrive. Related to the 4P/4PM core, not the SVF limiter. | Optional 4P-loop context. |
| Blades, Shelves | Unrelated topologies. | Not used. |

## 8. Conclusion and next step

**Adopt the pair law for the SVF only (candidate, not yet in the canonical plugin).** It replaces a voltage clamp that has no physical counterpart with the current law of the actual back-to-back 3.6 V Zener pair on the 220 pF integrator. As a result:
- the natural SVF whistle drops by 5.7–12.3 dB to a level set by the diode physics;
- the whistle is nearly in tune: −1.8…−2.5 cents, against −5.5…−13.7 cents before;
- the whistle stays louder than the SMR4 at every cutoff (owner fact);
- the jump in level as resonance crosses the oscillation point shrinks from about 8 dB to about 2.4 dB.

All 8 regression suites pass, scalar and AVX2 are identical, the level-match addition gives the same matched level as before, and `AMBIKA_PAIR_LAW=0` restores production exactly. Moving it into `D:\000 software projects\eureka-vst\plugin\` needs the user's typed approval. The patches to carry over are `apply_pair_law_candidate.py`, `fix_pair_law_storage.py`, `apply_svf_only.py` and `apply_level_match.py`, applied in that order.

**Rejected: the same law on the 4P.** It detunes the whistle by +114…+158 cents, misses the passband level (2.094 against 2.15 V), and makes the 4P quieter than the SMR4 at low cutoff, which contradicts the owner. The production 4P whistle is already +39…+48 cents sharp, so the 4P resonance loop gain or feedback scaling is the next gap to work, not its limiter.

**Unverified against hardware.** The existing recordings constrain none of the parameters (section 6), so the central datasheet values are kept. The decisive check is the whistle-to-saw ratio and the level slope from the volunteer's Shruthi Dual SVF takes (section 7, `RECORDING_REQUEST_short.md`). The three requested takes are sufficient for that analysis; no extra take is needed.

**Still open, outside this gap:** the SMR4 whistle is flat across cutoff in the model, while the owner reports it quieter at low cutoff.

## Sources

- Nexperia BZX79 series data sheet: https://assets.nexperia.com/documents/data-sheet/BZX79.pdf
- Mutable Instruments, SVF filter analysis (Shruthi SVF design note, §2.4 Soft clipping): https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/svf_analysis.pdf
- Shruthi Dual SVF board page (3.6 V soft-limiting Zeners; cutoff 64 / resonance 63 sine-like calibration): https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/svf2/
- Shruthi SVF board page: https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/svf/
- Shruthi 4PM board page and schematic: https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm/
- Shruthi-1 manual (init patch, test note, page names, parameter ranges): https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/shruthi1_manual.pdf
- Ripples (2020) module page: https://pichenettes.github.io/mutable-instruments-documentation/modules/ripples_2020/
- VCV Rack community thread on Ripples circuit values: https://community.vcvrack.com/t/mutable-instruments-ripples-analysis/
- Recording inventory: `D:\000 software projects\eureka-vst\docs\filters\HARDWARE_RECORDINGS_SEARCH.md` (owner statements, sources and licences per clip).
- Maker SPICE model pages (Nexperia, Vishay, onsemi) refused automated download (HTTP 403/404) on 2026-12-04; no maker macro-model was used.
