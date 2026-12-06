# SVF hardware-authored program corpus, original provenance and solver comparison — 2026-12-02

## Decision
The original ludotex download has been recovered and authenticated against the third-party mirror. The 16x experimental SVF solver improves numerical convergence on two genuine hardware-authored high-resonance programs; the source demonstration has not been obtained as a local audio stream, so physical accuracy remains unproven. No production filter change or installation. Keep the 16x candidate isolated until realtime deadline-tail and physical-reference evidence are addressed. SMR4 unchanged.

## Original reference and authentication
YouTube https://www.youtube.com/watch?v=lwXCkbB3eJk, creator ludotex, titled MI Ambika custom patches (SVF), published 2017-10-01 per contemporaneous Matrixsynth mirror https://www.matrixsynth.com/2018_04_08_archive.html. Phaos HTTP fetch of video page status 200, 1,331,726 bytes. Embedded player metadata has matching ID, creator, duration 2010 seconds, playability OK, original author description, audio formats AAC itag140 and Opus itag251, no captions or directly accessible media URLs/signatureCipher in returned metadata. No audio download or decoded recording; no frame/patch-name/timeline matching performed. The old author website redirected to an unrelated domain; do not treat it as authoritative or revisit it. The actual YouTube description has updated creator-provided public folder https://drive.google.com/drive/folders/1ObjVSHu03Y0KBM-HbZc-UFgyoZlzi_CH?usp=sharing. It describes six SVF cards, TubeOhm motherboard, added Immerse reverb and three voices panned to each side. Thus even a recovered consumer stream would not be a calibrated single-card response.
 
The shared folder contains C subfolder https://drive.google.com/drive/folders/1VmGpieRNFiAlck7myivxaLhS1vbjfhEH. Initial HTML renders 50 entries (45 PRO and 5 ~RO). Public embedded listing https://drive.google.com/embeddedfolderview?id=1VmGpieRNFiAlck7myivxaLhS1vbjfhEH#list lists all 156 entries: 125 PRO (000–124) and 31 ~RO backups. Downloaded every PRO from the public creator-linked folder using its listed file ID, plus first five backup files. 125/125 files are 256 bytes with RIFF/MBKS headers; zero failed. All 86 mirrored programs 000–085 contain ltx name prefix; 82 match current creator PRO exactly. The other four differ by exactly one byte; each mirror version exactly equals corresponding creator ~RO backup. All 86 mirror programs authenticated to creator folder versions. Fifth downloaded backup 028.~RO also matches 028.PRO mirror. No claim which revision was used during actual 2017 performance.
 
| Program | Absolute byte | Current creator | Mirror/backup | Interpretation |
|---|---:|---:|---:|---|
|001.PRO|187|1|2|PartData polyphony POLY vs UNISON_2X|
|016.PRO|187|1|2|PartData polyphony POLY vs UNISON_2X|
|023.PRO|172|127|120|PartData volume|
|044.PRO|65|7|3|Patch filter1 resonance|
 
Remaining 39 files 086–124 are separately preserved. Two have ltx prefixes (Orijin and Orijin X2); others have different names. No byte-identical or 112-byte patch-identical match found against 128 local stock firmware programs using common program layout offsets; classification not evidence of authorship. All 39 have Drive displayed date 4/14/11; first 86 include 81 dated 10/18/17 and five dated 4/14/11. These metadata dates do not establish creation date. No demo correspondence asserted. No files imported into personal preset library, no redistribution.
 
## Method and scope
E=plugin/build/cpu-10-four-voice/svf-ludotex-20261202. Phaos connected, D: only, branch ambika-parity, existing dirty tree and concurrent development not edited. Isolated MSVC 19.51.36260.0 CMake build of probe_baseline and probe_candidate links existing prior independent static libraries (8x and 16x SVF-only fixed core, same stock firmware oscillator implementation). The snapshots predate the later per-MCU RNG correction and other concurrent production changes, so not a full current production equivalence claim. Baseline filter and SRC hashes match known production; existing candidate differs in core configuration and corresponding decimator design, not physical circuit tuning. No production compile/install or presets access. 
   
C++ probe validates RIFF length, chunk sizes, name, unique 112-byte Patch and 84-byte PartData objects; copies Patch and maps PartSettings including volume, tuning, spread, raga, legato, portamento, arp, polyphony, step sequences and gated/tied note pattern. CHAIN mapped to poly per importer (not used to assert hardware equivalence). Original multi, physical card trim, part-to-card routing, performance MIDI, automation, tempo, pan, reverb and firmware revision not known. Test performance chosen explicitly: one C3 (MIDI48), one C5 (MIDI72), or six notes MIDI48/55/60/64/67/72, velocity100, 120 BPM, all six SVF cards, 48k host, engine OS2/4, 256-sample blocks, note-on frame0 and note-off frame36864, total49152 frames (1.024s), no extras, deterministic nominal seed 0x21. All archived PartData settings retained subject to engine mapping/clamp. This is not exact hardware demo reconstruction; sparse samples of a much larger performance space. 
   
86 mirrored authenticated programs x3 performances x2 output oversampling settings = 516 cases per variant, 1032 total renders. 50,724,864 stereo frames across both variants, 202,899,456 bytes interleaved float32 per variant. 594,432 block-end voice records per variant (516*192*6), record cutoff CV/resonance/VCA for all voices; control data sample only block ends (5.333ms), may miss brief between-block extremes. Per-case active voice counts and max CV/R are derived from positive VCA at block end. Mode inventory LP70/BP11/HP5, arp mode0=74/1=6/2=6. All 516 cases each finite and non-silent (RMS>1e-5); zero patch bytes clamped. Baseline/candidate control trace and inventory SHA-256 identical; no test of raw DAC byte identity in this corpus. Note that 2x/4x are host oversampling settings, distinct from core 8x/16x. 
   
## Full corpus results
Per OS setting 258 cases, 6 with active resonance byte >=181 (two programs 012 ltx Bel R240 LP and 013 ltx Bel2 R200 BP), 42 with max active CV >=240, zero observed simultaneously active CV>=240 and R>=181 at block ends. Max CV255 and R240 individually. Thus these ordinary test performances do not excite the specific prior high-cutoff self-oscillation fold region; does not rule out that hardware demo, other notes, modulation, MIDI controls, time or different performances do. 
   
Full-length stereo normalized difference = 10log10(sum((candidate-baseline)^2)/sum(baseline^2)); includes phase drift, release, modulation, possible source state and numerical differences. It is not alias level or hardware error. Coarse spectral comparison left channel, three 8192-sample Hann windows at starts8192/20480/32768, 48k, normalize summed spectral power across bands 0–100,100–500,500–2000,2000–5000,5000–10000,10000–16000,16000–20000,20000–24001 Hz (excluding DC/Nyquist); compare bands >=-60dB of total on both sides. Max normalized band delta is not absolute gain or physical error. 
   
| Metric | OS2 | OS4 |
|---|---:|---:|
|Paired cases|258|258|
|Median waveform difference dBc|-53.620|-53.620|
|95th percentile waveform difference dBc|-40.210|-40.209|
|Difference > -40dBc|12|12|
|Difference > -20dBc|9|9|
|Max normalized band delta >1dB|4|4|
|Largest waveform difference dBc|+0.100|+0.099|
   
The nine large-difference cases per OS are three performances of each of 012 Bel, 013 Bel2, and 070 Wavy1. Bell differences reflect strongly resonant nonlinear phase/frequency evolution and small spectral changes; do not infer physical alias. In original corpus Wavy1 showed 3.26–5.48dB maximum normalized band differences despite R64; subsequent control revealed source/order confound (below). 
   
## Source revision rerender and reproducibility control
Re-render current creator versions of 001,016,023,044 and identical controls 012,013,070 in a fixed seven-program subset, six cases each, 42 per solver. Both builds/renders pass. Four revised programs (24 paired cases) never reached R181 or simultaneous CV240/R181, largest normalized 16x/8x waveform difference -47.00dBc. All 42 paired control trace hashes match. Bell controls 24/24 exact audio segment matches across full corpus vs reordered subset (2 patches*6 cases*2 variants). Wavy1 0/12 exact across those orders: same-variant differences -20.07 to -16.04dBc depending performance, despite exact input patch and nominal seed. Initial assertion requiring 36/36 cross-order equality failed and was preserved; analysis corrected to report per-case differences rather than discard failed test. Repeated same seven-program order yields eight matching SHA-256 files (audio, case summary, control trace, inventory per variant). Thus fixed-order deterministic, but Wavy1 history/order dependent in prior snapshot. Cause not isolated; prior per-MCU RNG defect known, no assertion that it explains this particular failure. No physical or solver accuracy inference from Wavy1 raw differences. Exclude it from quantitative acceptance. 
   
## Independent finer numerical reference on genuine resonant programs
Copied candidate engine into E/reference64; isolated change only core multiplier in ConfigureCoreRate from SVF 2.0*kCoreRate to 8.0*kCoreRate (64x native core); candidate filter file SHA256 differs only intended text change plus encoding; no production changes. Build/reference render exit 0, 18 scenarios (012,013,070 x3x2). All 20,736 block-end per-voice control rows exactly equal matching 8x/16x subset. Reference is existing clamp model at finer rate, not real analog truth; step-dependent clamp and decimator still affect convergence, 64x is not infinite-rate ground truth. 
   
Compare 8x/16x to 64x using full stereo normalized waveform error, and RMS normalized coarse-band dB distance on left 8192 Hann windows at starts8192/20480/28672 (all within held interval), common eligible bands >= -60dB of each total. Also retain strongest-peak frequency per window (may select different peaks in chords). For two reproducible high-resonance bell programs, 12 cases (6 distinct performances across 2 OS settings):
- 16x closer to 64x spectral band signature in 12/12 cases; mean RMS band difference 0.6692dB (8x) -> 0.4060dB (16x).
- 16x closer in full waveform metric in 10/12; exceptions Bel2 high note OS2/4 (8x +2.546dBc, 16x +2.911dBc relative reference). Phase-sensitive error can exceed 0dBc with divergent oscillation and is not gain error.
- Example Bel high note OS2 strongest peak windows: 8x 809.100/808.936/809.363 Hz; 16x 808.746/808.613/809.016 Hz; 64x 808.092/808.086/808.378 Hz. Bel2 also shows frequency shift; uncalibrated self-oscillation/drive cannot establish actual hardware frequency. 
- Wavy1 diagnostic rows favor 16x in this reference run, but reference uses different program ordering and cross-order repeat failed, so excluded from acceptance. No assertion that its specific discrepancy is due to the filter.
 
## Verification and evidence
Original creator program/backup files, public HTML/video metadata and fetch logs, source/mirror SHA manifests, original and revised C++ probe source, CMake files, raw stereo render data, all block control traces, comparison and reference CSV/JSON, repeat outputs and initial failed cross-order assertion preserved in E. Production filter/engine/SRC and both prior snapshot libraries SHA256 matched before/after; no installed VST3 accessed or changed by task. Build 8x/16x exit0; initial 516+516 cases exit0; revision 42+42 exit0; fixed-order repeat 42+42 exit0 and 8/8 hash matches; 64x 18 exit0. Total 1218 successful render cases including repeat and reference. No realtime timing claims (concurrent tasks and file IO); prior deadline-tail acceptance unchanged.
 
Key hashes:
- Baseline raw 3B697460B1DFE1F679EB79441D7B52369C21DA71F6846A7CABE42A4E28456BC7
- Candidate raw 258FF94801647F35EA9D2DD159D59C91DAA1CA7C5D8EB4EE1540684C7FDA7C7D
- Shared control trace 20CBBE95DD2ACBD115BA064807714BB5228C6113C5FEE6860F252AB15C3A9059
- 64x raw 3686AFE1042095754A8E72D45A44BB02EFB9CEDC2CC8768106E4DA161873BEE4
- Paired comparison CSV 0AECCFD5632AE6D11F4353D0AFABC98E4622C29805A2479E80F9C9B4BAA14D6C
- 64x comparison JSON 7814F8DC773F5015C10F7ADCDEDA7988EA8BCACD9D552292BE0A517408A54E35
- Creator compare JSON 533A5E44F63C9264F340570D764CC5388D93D4E0C09BFD8899EE6B177515A8E2
 
Reproduce from E: cmake -S . -B build -G "Visual Studio 18 2026" -A x64; cmake --build build --config Release. Run probe_baseline.exe and probe_candidate.exe with mirror directory (previous octave tracking evidence patch-archive/ambika/ludotex) and baseline/candidate output prefixes; node compare.cjs "<repo root>". revision_baseline and revision_candidate accept revision-input directory and revision-baseline/revision-candidate output prefixes; node revision-compare.cjs. Configure reference64 with separate build and AMBIKA_BUILD_PLUGIN=OFF; build probe64, run against reference-input and prefix reference64-results; node reference64-compare.cjs "<repo root>". Source retrieval scripts creator-verify.cjs, creator-diff.cjs, creator-all.cjs, classify.cjs document source URLs and verification; avoid overwriting evidence on rerun. Creator-program hashes manifest and evidence manifest retained. 
   
## Highest-value next action
Seek original raw recordings/MIDI/patch-to-time map from creator (no outreach sent), especially the two identified resonant bell programs or isolated sustained tones with exact patch and known voicecard trim. The public video metadata and source programs are now available; no audio available in local evidence, no exact matching and no physical transfer estimate. In parallel, if a new numerical candidate evaluation is requested, rebase only isolated 8x/16x variants on the current independently corrected per-MCU RNG engine and test Wavy1 order independence and prior realtime deadline tails. Do not retune physical coefficients or remove authentic oscillator/DAC artifacts from these results. 

