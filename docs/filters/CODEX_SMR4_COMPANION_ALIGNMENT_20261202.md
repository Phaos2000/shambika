# SMR4 simultaneous companion recording analysis — 2026-12-02

## Provenance and recovered files
Source: https://rmmedia.ru/threads/141585/page-2 post #51, superfake, 2021-10-11. The author explicitly identifies three simultaneously recorded voiceboards, common patch/control changes, two slightly detuned saws two octaves apart, original SMR4 (not Plus), and resonance-peak-based tuning of SMR4 and P4 against Polivoks. He notes P4 peak pitch shifts with resonance and some card-to-card differences. These are distinct independently generated card signals, not measurements of one shared DAC output. No calibrated gain, exact patch, automation, rail or tap data. P4 and Polivoks are comparison signals only, no development/retuning of either.

Verified attachment names/IDs in forum HTML: Polivoks https://rmmedia.ru/attachments/208114/ ; SMR4 https://rmmedia.ru/attachments/208116/ ; P4 https://rmmedia.ru/attachments/208117/. Companion downloads HTTP 200 audio/mpeg; all files 5,959,710 bytes, distinct SHA-256 (input-hashes.txt), original SMR4 copied from prior reference and hash matches. Native Windows MF decode: 48kHz stereo, 320kbps MP3, 7,151,088 frames (148.981s) per track, 16-bit PCM derivative. No normalization/resampling; original source files unmodified.

## Alignment
8192-sample Hann windows, 4096-hop, 1744 frames per track. Left channel, retain spectral peaks to 8kHz, compare up to eight prominent peaks below 2.5kHz, tolerance max(7Hz,0.9% frequency), one-to-one matching. Scan ±24 hops, activity floor -55dBFS both tracks. Both optimum offset 0 hops (85.33ms resolution, not proof of sample-level phase alignment). 1721 jointly active frames per pair:
- Polivoks vs SMR4 mean peak-match score 0.64425; 75.07% frames score >=0.5. Adjacent shifts -1/+1 mean 0.38983/0.45250.
- P4 vs SMR4 mean 0.74804; 92.39% frames score >=0.5. Adjacent shifts -1/+1 mean 0.41543/0.42347.
Synthetic frequency-match positive and negative controls pass. This corroborates synchronized musical content; not a transfer-function estimate.

## Common spectral comb and stability
843 windows have an observable candidate fundamental 45–300Hz plus at least four common harmonic orders (including H2/H4) across all three cards, using same frequency tolerance and greedily selecting most common harmonics. No six-consecutive-window run with consistent selected fundamental (max(2Hz,0.9%) tolerance; six windows cover 0.597s from first start to last end). This is a bounded failure of this detector, not proof that no held note exists; fundamental octave ambiguity and mode-dependent attenuation may interrupt runs.

Earlier reconstruction windows:
- 16.7253s: selected SMR4/Polivoks/P4 fundamentals 130.582/130.911/130.568Hz, seven shared harmonic orders. Next hop also ~130.7Hz but subsequent hop ~174Hz.
- 17.3227s: common-comb heuristic selects 259.788/261.920/260.177Hz (seven shared orders), while the previous SMR-only method selected ~131Hz. The two adjacent preceding windows also favor ~260Hz, and next window ~131Hz. Octave ambiguity or overlapping/changing notes are now a demonstrated alternative interpretation of the largest previous reconstruction error; do not assert true MIDI note from this heuristic.
- 89.7707s: 130.790/130.718/130.836Hz, eleven common orders; preceding frame favors ~261Hz. 
This supports treating previous fits as approximate local spectra and not fixed-note calibration targets. The shared control timeline does not identify source phase, exact oscillator mix, or nonlinear transfer.

## Verification and files
Isolated evidence: plugin/build/cpu-10-four-voice/smr4-companion-analysis-20261202, input/*.mp3, input-hashes.txt, decoded/decoded.csv and decoded/*.s16, alignment.csv, common-combs.csv, stable-runs.csv, alignment.log, alignment-repeat.log. All three derived CSV SHA-256 hashes identical on full rerun (stable-runs.csv empty by design). Forum HTML saved at docs/filters/refs/online-20261202/rmmedia-page2.html. Reproduction: node docs/filters/tools/codex_smr4_companion_alignment_20261202.mjs <isolated evidence directory>. No production code or presets changed, no installation, no new physical calibration claim. Retain MP3 originals in evidence; do not redistribute without permission.

## Decision
No SMR4 tuning change supported. Prior large withheld harmonic errors may include an octave/musical-transition confound. Further blind grid searches on these same short windows have diminishing returns. A next investigation, if warranted, should explicitly disambiguate octave candidates with longer-window multi-track pitch trajectories and test stable portions against a constrained model; otherwise prioritize recordings with exact patch settings or unprocessed isolated sustained notes. The SVF numerical correction remains isolated.
