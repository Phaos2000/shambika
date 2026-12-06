# SVF and SMR4 nonlinear component study

Scope: experimental reference models and listening comparisons only. The separate 4P voicecard is excluded. No production DSP or plugin settings changed.

## Reference sources
- Original Ambika SVF v05 and SMR v04 schematics and prior schematic audit.
- Vishay BZX55C3V6 representative nominal diode macromodel: https://www.vishay.com/docs/85284/bzx55c3v6.txt
- Texas Instruments LM13700 datasheet: https://www.ti.com/lit/ds/symlink/lm13700.pdf
- TI-distributed National Semiconductor LM13700 macromodel SNOM267: https://www.ti.com/lit/zip/SNOM267 (download verified; buffer transistor forward current gains 266 and 50).
- Original Ambika BOM did not establish the exact installed 3.6V Zener manufacturer. No measured hardware unit or calibrated reference recordings available.

## SVF
Implemented an offline series-opposed diode current/voltage reference from the nominal macromodel. A monotone implicit midpoint solve incorporates conduction current in the BP integrator equation, rather than clipping the state after integration. Nominal cutoff and damping law held fixed; no claim of modeling voltage-dependent junction capacitance or op-amp nonidealities exactly. A constant effective capacitance sensitivity comparison uses 220pF and 346pF, not a calibrated estimate of an assembled card.

16 self-oscillation cases: CV72 through 240, R224 and 252, 8x versus 32x. No numerical failures; maximum convergence error 1.599 cents and 0.031 dB. Predicted resonance RMS change relative to the current model: -0.091 to +0.800 dB. Capacitance sensitivity up to +0.341 dB.
36 stable driven-signal cases: CV96/144/192/216, all three modes, R128, 0.01/0.3/1.8V sine peaks. RMS difference -0.021 to +0.694 dB; maximum small-signal difference 0.0208 dB. THD here uses harmonics 2 through 8 in a coherent window. The current and candidate share the nominal filter law and output gain; this is not an independent physical calibration.

## SMR4
Offline approximate loaded Darlington model: each physically inverting stage has alternating sign in the transformed coordinates; OTA transfer is odd; emitter load estimates include the 4.7k resistor to -8V and two illustrative 10k signal loads. Buffer input current is load divided by effective current gain; voltage-dependent Vbe slope included. Actual summing-node voltages, cross-derivatives, transistor saturation and detailed OTA nonidealities are not fully modeled.
112 cases: CV24/48/72/96/120/168/216; R128 driven and R252 self-oscillating; both jumper settings; four effective current gains 1500, 6000, 13617, 24000. The 13617 point is the ideal combined emitter/base current ratio derived from TI macromodel gains (266+1)*(50+1). At CV <=96 and R252 allow 3s settling. No numerical failures. In the 13617 candidate, CV24 and 48 R252 lose oscillation; at CV72/96 oscillation returns at lower amplitude. The results are sensitive to assumed beta and loading. No proof that a real Ambika suppresses these notes, and no basis for claiming exact hardware fidelity.

## Audition and decision
Five matched pairs, 10 WAVs, in plugin/build/cpu-10-four-voice/nonlinear-accuracy-20261201/audition. For each mode, current production DSP versus experimental component reference, with equal input, fixed output scale 0.16, no per-file normalization, common 129-tap windowed-sinc decimation from 8x core rate. 39.2kHz mono signed 16-bit PCM; 376320 frames (9.6 s) each. Twelve 0.65s clips with 0.15s gaps, CV48/72/96/120/144/168 at R128 followed by R252. First six use driven sine, latter six self-oscillation. SVF input 1.8V peak; SMR4 input 0.3V peak. Identical quantized held input and fade. All ten WAV headers/lengths validated, sampled nonzero/no clipping, all hashes distinct. Renderer checked every output sample for nonfinite values and clipping; zero render/write errors.
Keep both reference models isolated in tests/filter_bench.cc (nonlinear-component-study and nonlinear-audition modes). Do not install either candidate without calibrated hardware evidence and full production validation; preserving established level matching and low-cutoff self-oscillation is preferable to speculative regression.
The three existing filter regression tests passed (fold, schematic, reference; 6.43s). No full plugin rebuild necessary: production engine and installed VST3 SHA256 unchanged from the prior verified installation.
Engine header E67A616910DB59BE222A62FADC5BC1B3B85855218288D81EA5674036E3B66020.
Installed VST3 F62234EEE675FCC829AD9890A85EC915A692C5A26468ACF8FCA98C909925FF3E.
Evidence: final-study.txt, regression.txt, audition.txt and audition-sha256.csv in the study directory. Prior benchmark source backup recorded in backup.txt. No commit or push.
