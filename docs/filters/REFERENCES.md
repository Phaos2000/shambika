# Ambika filter cards: published reference material (Q33, no hardware)

Date: 2026-11-28. Read-only collection; nothing downloaded. Builds on `D:\000 software projects\eureka-vst\docs\filters\FILTER_MODELS_RESEARCH.md` (not repeated here).

Evidence labels: **READ** (page text read this pass), **LINK** (URL known from a page, content not read), **BLOCKED** (could not be read), **INFERENCE**.

## 1. Official audio

| Item | URL | What it is | Status |
|---|---|---|---|
| ambika_filters.mp3 | https://pichenettes.github.io/mutable-instruments-diy-archive/static/audio/ambika_filters.mp3 | Linked from the Ambika voicecards page. The page states the order: **SMR4, SVF LP, SVF BP, SVF HP, 4P**. No settings, note or patch given. | LINK (existence not fetched, to avoid downloading audio). Usable for ear/spectral comparison only. |
| Voicecards page | https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards | The only official audio on the page; no YouTube links, no plots. | READ |

No other official Mutable Instruments audio for the cards was found. The old mutable-instruments.net/archive link for the 4P board printout redirects to the DIY archive root; the printout is at https://pichenettes.github.io/mutable-instruments-diy-archive/static/images/ambika_4p_top.pdf (board layout at 2:1, not a plot or schematic).

## 2. Recordings and forum/blog posts

The blog reposts embed YouTube videos but the page text carries no video URL; open each page in a browser to get the video. No ModWiggler, Mutable forum archive or Gearspace post with settings or measurements was read (Gearspace pages found by search, not read; the Mutable forum archive and synth-diy.org list were not reachable, see section 7).

| Card | Post | What it is | Usable as reference? |
|---|---|---|---|
| SMR4 MkII | https://www.matrixsynth.com/2016/04/ambikademo.html | Chris962x demo (published 1 Mar 2015): Ambika with 5 SMR4 MkII cards, mono mix and per-voice outputs mentioned. | Ear only; patches unknown. Pads and leads, effects not stated. |
| SMR4 | https://www.matrixsynth.com/2019/05/mutable-instruments-ambika-shruthi-msr4.html | Panu Savolainen multitrack, 12 May 2019, mostly Ambika SMR4 plus Shruthi SMR4; reverb and delay on. | Ear only (effects on). |
| 4P + SMR4 mixed | https://www.matrixsynth.com/2019/08/mutable-instruments-ambika-4p-and-smr4.html | MIDERA video, 10 Aug 2019; unit has 3 x 4P and 3 x SMR4. | Possible A/B between cards if parts are played separately; unverified. |
| 4P | https://www.matrixsynth.com/2017/10/mutable-instruments-ambika-4p-filter.html | eBay listing repost, six 4P cards. | No audio. |
| All cards | https://www.matrixsynth.com/2017/12/ambika-6-voice-analog-synthesizer-smr4.html | Listing with photos captioned 4P / SVF / SMR4 / POLIVOKS. Notes fuzz and bitcrusher precede the analog filters. | No audio; photos only. |
| Polivoks (third-party card, out of scope) | https://www.matrixsynth.com/2026/04/mutable-instruments-ambika-polivoks-demo.html | Savolainen demo, 28 Apr 2026. | Not one of our three cards. |
| General | https://synthtopia.com/content/2012/06/26/mutable-instruments-ambika-a-translucent-polyphonic-diy-synthesizer-sneak-preview ; https://www.synthtopia.com/content/2016/12/22/mutable-instruments-ambika-synthesizer-hands-on-demo/ ; https://www.elektronauts.com/t/ambika/4911 ; https://gearspace.com/threads/mutable-instruments-ambika.862633/ | Overviews and opinion (Elektronauts: SMR4 "Roland-style", Juno-like with traditional waveforms; Gearspace poster guessed OTA cascaded integrators, which agrees with the official description). | LINK; opinion only. |

Assessment: all found recordings are full musical patches with effects, no isolated sweeps. They support listening checks (character of resonance, loudness drop with resonance, self-oscillation) but not numeric fitting. A better numeric reference does not exist online as far as this pass could find; see section 6.

## 3. Published plots and measurements

- Frequency-response plots exist inside Emilie Gillet's PDFs: `svf_analysis.pdf` (embeds `svf_schematics.pdf` and `svf_response.pdf`) and `pole_mixing.pdf` (plots for lp1 to lp4, hp1, hp2, hp3, bp2, notch, phaser and hp3_lp1). The original web fetch returned compressed bytes; local 4PM paper and schematic copies were later inspected from the rendered PDFs (§9). The SVF analysis paper remains outside this 4P/4PM pass. URLs:
  - https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/svf_analysis.pdf
  - https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/pole_mixing.pdf
  - https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/smr4mkII_analysis.pdf (the .tex source was already read; numbers are in FILTER_MODELS_RESEARCH.md section 4)
- Numbers on web pages (READ): 4PM cutoff spans 10.66 octaves, ratio 1625, 12 Hz to 19.5 kHz (https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm).
- Ripples blurb (READ, https://pichenette.readthedocs.io/en/latest/modules/ripples_original/original_blurb/): LP4 self-oscillates to a sine; no loudness drop; resonance compared to Roland SH/Jupiter filters; LP4 feeds an internal VCA. Qualitative only.
- No third-party measured resonance or sweep plots of Ambika cards were found.

## 4. 4P card vs Ripples (check of Tyler Coy's model)

Initial status below reflects the Nov 28 collection pass. The Ambika schematic was subsequently read from the local render in §8.1; the component and Ripples comparison is updated in §9.

| Source | URL | Use |
|---|---|---|
| Ambika 4P schematic | https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-4P-v01.pdf | READ from the local rendered copy; component paths summarized in §8.1 and compared to Ripples in §9. |
| Ambika 4P Eagle file (in repo) | `D:\000 software projects\eureka-vst\voicecard\hardware_design\pcb\Voicecard-4P-v01.sch` | SOURCE; the text file holds part strings and nets; the net list can be read without a PDF viewer. Best route to component values. |
| Shruthi 4PM / pole-mixing board schematic | https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Shruthi-Analog-PoleMixing-v02.pdf | READ from the local rendered copy; it shares the filter-cell family but has distinct resonance, input, limiter, switching and mixing circuits (§9). |
| Ripples (original) | https://mutable-instruments.net/modules/ripples1 ; https://pichenette.readthedocs.io/en/latest/modules/ripples_original/original_blurb/ | Product description (READ). Gillet's statement that Ripples shares the core with the 4P/4PM is in the synth-diy post https://synth-diy.org/pipermail/synth-diy/2013-November/103875.html (BLOCKED here, Anubis challenge page; recorded in PARITY_DECISIONS Q12 from an earlier read). |
| Ripples schematic | Mutable Instruments Ripples v1 schematic in the module's GitHub/archive (not located this pass) | To find: search "Ripples schematic pichenettes" in the archive. Needed to compare R, C and resonance divider with the 4P card. |
| Coy's model | VCV Audible Instruments `Ripples` source (GPL-3.0), ported in Milkman `plugin/engine/ripples/ripples_core.h` | Already read (FILTER_MODELS_RESEARCH.md section 3). |

The component comparison was completed for Ambika 4P and Shruthi 4PM in §9. It confirms the shared 33 kΩ / 220 pF cell family while identifying circuit-specific feedback/feedforward ratios, input levels, rails and clamps. The published Ripples constants describe a separate model; the historical source comparison in §9 is level-matched at the small-signal LP4 response only.

**SMR4 2-pole jumper:** documented on the Ambika SMR4 assembly page https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/smr4 (the 20k trimmer is also described there; read earlier) and for the Shruthi version in `smr4mkII_analysis` (2-pole output by jumper; read earlier). The exact jumper pads and which stage tap they select still need the schematic `Ambika-SMR-v04.pdf` (https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SMR-v04.pdf, LINK) or `Voicecard-SMR-v04.sch` in the repo.

## 5. Shruthi 4-Pole Mission (for the 4PM addition, Q35)

Initial status below reflects the Nov 28 collection pass. The local pole-mixing schematic and paper have since been read; see §9 for the component-derived model and validation status.

Source READ: https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm (official wording).

- 15 modes: lp4, lp3, lp2, lp1, hp1, hp2, hp3, bp2, bp4, notch, phaser, h2lp (2-pole high-pass + 1-pole low-pass, band-pass-like), h3lp (3-pole high-pass + 1-pole low-pass), n+lp (notch + 1-pole low-pass), p+lp (all-pass + 1-pole low-pass).
- 4 resonance flavours: **liquid** (standard, close to CEM/Roland, no loudness drop); **ms** (Korg-35 style soft limiting in the signal chain); **wobbly** (1-pole output fed back to cutoff, rubbery chaotic modulated resonance); **whacky** (ms + wobbly combined).
- Mix coefficients and response plots are in `pole_mixing.pdf`; the local document and board schematic were read and compared in §9. The 15 mode names and flavour descriptions above follow the official page. Generic background: Electric Druid, https://electricdruid.net/multimode-filters-part-2-pole-mixing-filters/ (LINK, not read in full); MatrixSynth launch posts https://www.matrixsynth.com/2012/04/shruthi-1-4-pole-mission-filter-board.html and Synthtopia https://synthtopia.com/content/2012/04/13/4-pole-mission-brings-mutating-aliens-to-the-shruthi-1-synthesizer-plus-a-secret-or-two (the latter describes modes slightly differently; prefer the official page).
- The Shruthi firmware (pichenettes/shruthi-1 on GitHub) holds the mode mixing table in code; Ambika's 4P card uses LP4 only. Reading that table from the firmware is the most reliable way to get the coefficients without the PDF (LINK; not read).

## 6. How to use each for verification

1. **ambika_filters.mp3**: render our three models with cutoff sweeps and resonance on a saw (the order SMR4, SVF LP, BP, HP, 4P tells which segment is which); compare spectrograms and, by ear, resonance character, loudness drop and self-oscillation onset. Patch settings are unknown, so match shape, not levels.
2. **svf_analysis.pdf / pole_mixing.pdf response plots**: compare our small-signal magnitude curves (LinearResponse) at the stated settings; the only quantitative reference for the SVF and for lp1 to lp4 shapes of the 4P core.
3. **Schematics and Eagle files**: derive constants (cell R/C, resonance network, input level, rails, CV scale); these are unit-testable and are the real ground truth. Start with the Eagle `.sch` nets in the repo, which are text.
4. **4PM page numbers**: cutoff range 12 Hz to 19.5 kHz, 10.66 octaves, 1625 ratio: tests for the CV-to-frequency map; tuning test (cutoff 63, resonance 63 sine from C3 to C4 over an octave) from the voicecards page.
5. **Demo videos (MatrixSynth reposts)**: sanity listening only (effects, unknown patches). Treat as not usable for numeric fitting.
6. **Ripples blurb and Elektronauts/Gearspace opinions**: character claims (no loudness drop on 4P, Roland-like resonance on SMR4); use as acceptance criteria wording, not data.

## 7. Gaps and next steps

- The original web-fetch pass could not read the PDFs because it returned compressed bytes. Local rendered copies later resolved the Ambika 4P and Shruthi 4PM circuit questions in §8–9. The SVF analysis paper and Shruthi SMR4-mkII schematic were not re-reviewed in this task.
- synth-diy.org pages are behind a bot challenge (Anubis); the Gillet statement on Ripples/4P is recorded in PARITY_DECISIONS Q12 from earlier work.
- Not searched (this pass was limited to two search rounds): YouTube search for isolated sweeps, ModWiggler, Mutable forum archive. A targeted search for "Ambika filter sweep resonance" on those would be the next try.
- Third-party card (Polivoks) is out of scope.

## 8. Update: files obtained and schematics read (user-authorised download, same day)

Downloaded into `D:\000 software projects\eureka-vst\docs\filters\refs\`: `audio\ambika_filters.mp3` (1,272,600 bytes, MPEG layer III, 48 kHz mono, VBR; fetched and confirmed to exist), `pdf\` (the five schematic PDFs, `svf_analysis.pdf`, `pole_mixing.pdf`, `smr4mkII_analysis.pdf`), `txt\` (pdftotext output for the three analysis documents; the schematic PDFs have no text layer), `png\` (4491x3173 renders of the five schematics made with the Windows PDF renderer) and `png\crops\` (legible crops: `Ambika-4P-v01_a.png`, `_b.png`, `Ambika-SVF-v05_full.png`, `Ambika-SMR-v04_low.png`). Not committed. The original Eagle files in `voicecard\hardware_design\pcb` are binary, not XML, so the PDFs are the readable source.

Component values below were read by eye from the renders (labels are clear; one or two pin numbers were not checked). Labels: **READ** = read from the schematic image.

### 8.1 4P card (Ambika-4P-v01, READ)

- Input: OSC, C27 4.7 uF, R23 33k into the first cell input node.
- Four identical cells: 33k feedback/input resistor (R22, R7, R11, R27) from the stage output (LP1..LP4) back to that stage's input node; a 470 ohm resistor from the node to ground in series with a 560 pF capacitor (R24/C21, R8/C9, R9/C10, R25/C22; a roughly 1.9 MHz zero-pole shelf, so a high-frequency roll-off on the cell input); a V2164 cell (gain set by F_CV, same control for all four); a TL072 integrator with 220 pF feedback (C19, C7, C13, C23). Cell time constant: 33k and 220 pF gives 21.9 kHz at unity gain (matches the earlier derivation).
- Stage 1 only: two 3.6 V zeners back to back (D1, D2) across its 220 pF capacitor: a clamp on the first integrator at about 3.6 V plus one diode drop (about 4.3 V), a hard nonlinearity the Ripples model does not have in that form.
- Resonance: LP4 through R21 10k to the LM13700 OTA1 inverting input, which has R20 470 ohm to ground; OTA1 non-inverting input is fed from OSC through C26 220 nF and R18 22k, with R19 220 ohm to ground (so the input injected through the OTA is about 1/100); OTA1 output (pin 5) drives the first-stage input node; I_RESO is its bias current. Diode-linearised inputs (OTA pins 2/15 style).
- Output: LP4, C1 4.7 uF, R4 33k with R5 470 ohm to ground (divider about 1:71), LM13700 OTA2 as VCA (I_GAIN), then TL074 buffer IC1C with R3 33k and C4 100 pF feedback (corner about 48 kHz).
- Check against Ripples: cell values (33k, 220 pF), four-cell chain and LM13700 resonance/VCA agree. Differences: first-stage zener clamp, 470 ohm/560 pF shunts at each cell input, the 10k/470 and 22k/220 resonance dividers (Coy's model uses 22k/1k), and the 4.7 uF AC coupling at the input and output.

### 8.2 SVF card (Ambika-SVF-v05, READ)

- Topology: summing amplifier IC3A (TL074) then two cascaded integrators (V2164 cell plus TL074 with 220 pF; IC2B/IC3B and IC2C/IC3C), with BP after the first and LP after the second. First integrator has the same pair of 3.6 V zeners (D1, D2) across its 220 pF. Each 2164 cell has 33k input with 470 ohm and 560 pF to ground (same cell front end as 4P).
- Summer IC3A inputs: OSC via C21 4.7 uF and R20 33k; HP feedback R18 33k; LP feedback R21 33k; BP damping R22 330k (fixed); resonance feedback R19 15k from IC3D, an inverter (R6 33k) fed from a fourth 2164 cell IC2D that takes BP through R2 33k (470 ohm/560 pF shunt), its gain set by RES_CONTROL. So Q is set by a V2164 cell in the BP feedback path (exponential in the control voltage), confirming the earlier inference.
- Mode: 4052 with X0..X3 = LP, HP, BP, LP; Y path unused. Firmware code 3 (notch) therefore outputs LP on hardware.
- Output: C20 4.7 uF, R14 33k, 470 ohm/560 pF, V2164 IC2A as the VCA (control VCA_CONTROL through R30 470 ohm and C28 1 uF to ground: corner 339 Hz), TL072 IC1B with R1 47k and C3 100 pF feedback.
- Control path: RES_PWM through R13 15k into C14 100 nF to ground (corner 106 Hz) gives RES_CONTROL. F_PWM goes through a 5k trimmer (R23, V/Oct) and R10 33k (and R11 33k from a reference built from R12 2.2k to VEE and D3 4.7 V zener) into IC1A with R9 15k and C19 33 nF feedback: gain about -0.45 per path and a corner of 1/(2 pi 15k 33n) = 321 Hz; the page recommends 68 nF (158 Hz). Note the earlier doc claim "SVF 68 nF with unknown R": R is 15k.

### 8.3 SMR4 card (Ambika-SMR-v04, READ)

- Four identical OTA integrator cells (LM13700 OTA with its buffer transistor in Darlington arrangement, 1 nF capacitor from the OTA output to ground, 4.7k from the buffer emitter to VEE). Each cell input: 10k series resistor, then a node with 10k to the cell's own output (feedback) and 220 ohm to ground; the OTA inputs are taken across the 220 ohm divider. Stage outputs: a tap labelled "2P" after stage 2 (the 2-pole jumper), LP4 after stage 4.
- Resonance: OTA IC4OTA1: inverting input from LP4 via R31 10k with R32 1.0k to ground; non-inverting from OSC through C22 220 nF, R29 10k, R30 220 ohm to ground; output (pin 5) injects into the first cell's input node; I_RESO is its bias. All four cells' bias is the common I_CUTOFF.
- Output: C1 4.7 uF, R12 10k, R13 220 ohm to ground, VCA IC4OTA2 (I_GAIN), TL072 IC5B with R11 18k, C10 100 pF.
- INFERENCE: the cell has a loop of 220/(10k+220+...) per stage, same structure as the SMR4mkII analysis (R_b 10k, R_s 220), so those analysis constants (0.0211 divider ratio) apply directly; here cell C is 1 nF, matching the analysis C = 1 nF.

### 8.4 What this changes for the build

- At the time of the initial collection, the unread-schematics blocker was cleared for Ambika 4P, SVF and SMR4. The Shruthi pole-mixing schematic and paper were subsequently read; see §9. Shruthi SMR4-mkII remains outside this pass.
- SVF mode 3 = LP, not notch. 4P and SMR4 mode lines are not drawn on those schematics.
- Ripples check: see 8.1.

## 9. Update: separate Ambika 4P and Shruthi 4PM electrical models (2026-12-03)

**PRIMARY_SPEC + SOURCE_CODE + MEASURED_SOFTWARE; physical parity remains provisional.** The 4PM mode/flavour path is no longer described as the Ambika 4P core plus a mixer. It has distinct input/feedforward levels, a 10 kΩ / 1 kΩ resonance divider, local ±5 V rails and limiter, post-input-mixer feedback tap, 4051 resistor summing network, and a switched first-stage capacitor. The 10 pF setting changes the first cell's time constant by about 22×; it is not an ideal stage bypass. The SFM path feeds LP1 back into the cutoff summer through its own RC. The Ambika path retains its LP4 output and Ambika resonance/limiter values. Exact ratios, implementation scope, measured software results, uncertainties and the Ripples comparison are in [the Dec 3 hardware-parity report](SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md).

All 15 pole mixes × 4 flavours × 3 test frequencies (180 cases) are compared with the published pole-mixing responses and schematic-derived resistor ratios; the worst magnitude error in that grid is 0.13%. Original Eureka Ripples source revision `6329a29` is compared through its source `LinearResponse` formula at matched cutoff and loop gain, with at most 0.02 dB normalized shape difference over 0.25–4× cutoff. This is a small-signal formula comparison, not a nonlinear historical renderer or hardware capture.

The physical `af-485316-4pm-band-rejection.mp3` was compared descriptively with one controlled 4PM liquid Notch render using the same one-third-octave method. Hardware: 4,975 active frames, median peak band 157 Hz, median fall −8.50 dB/octave (2,611 qualifying falls), prominence 15.58 dB (889 qualifying peaks). Controlled C4 saw, cutoff 96/resonance 48: 180 frames, median peak band 4 kHz, no qualifying fall fit, prominence 25.17 dB. The clip's note/input/control trajectories are unknown, so this difference is not a transfer-response result and was not used to retune. Prior Ambika/Rmmedia musical spectra carry the same input-matching limit. A calibrated fixed-control capture with known input/output voltage traces remains the main evidence gap; full details in the Dec 3 report.
