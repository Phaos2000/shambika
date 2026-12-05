# Hardware-model accuracy — December 2026 development update

Shambika's defining objective is fidelity to the original Mutable Instruments Ambika: original digital voicecard firmware together with circuit-derived analogue filter and VCA models. Shambika builds upon Milkman's original Eureka work. This report records development checkpoints; it does not imply that all changes are available in the current released binary.

## Circuit-response validation

The reconstructed SVF and SMR4 models use the original Ambika SVF v05 and SMR v04 circuit topology, component values, signal coupling and firmware control laws. Corrections include the SVF band-pass polarity and the actual 256-entry VCA DAC control table. References are the [original voicecard documentation](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/) and [technical notes](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/technotes/), alongside the original firmware in this repository.

The original small-signal magnitude regression tested 153 frequency/setting points at 2x processing, up to 8 kHz and at low/mid resonance. All points passed the 0.5 dB test tolerance. The following are the measured worst absolute magnitude errors:

| Mode | Original regression maximum |
| --- | ---: |
| SVF low-pass | 0.11129 dB |
| SVF band-pass | 0.10206 dB |
| SVF high-pass | 0.09284 dB |
| SMR4 two-pole | 0.04994 dB |
| SMR4 four-pole | 0.03805 dB |

A separate schematic and signed-response test passed 304/304 cases, including firmware DAC codes, relative output polarity and tap-response checks. These are not 304 individual physical-unit frequency-response measurements.

A subsequent dense frequency sweep measured the actual Shambika filter core against continuous-time circuit-derived transfer functions at cutoff CV byte 144, resonance byte 64, a 10 mV sinusoidal stimulus, a native control rate of 39.2 kHz and 2x processing. There are 243 points across five modes; the maximum difference is 0.131649 dB (SMR4 two-pole). No gain fitting or curve adjustment was applied. The larger maximum than the original regression is due to the different set of frequencies and settings covered by the two tests.

![Original Ambika circuit reference and Shambika response](circuit-response.webp)

Evidence: [original magnitude regression output](evidence/original-magnitude-regression.txt), [schematic and signed response output](evidence/original-schematic-regression.txt), [dense sweep CSV](evidence/circuit-response.csv), [measurement probe source](evidence/circuit-response-probe.cc). In the CSV, kind 0/1/2 denotes SVF LP/BP/HP and kind 3/4 denotes SMR4 two/four-pole. The probe is an archived development measurement, rather than a guarantee that this repository's currently released source or binary reproduces the same numbers. It uses the model's nominal cutoff and coupling constants; this validates the numerical response against the intended circuit equations, not physical tolerances or an independently measured hardware transfer function.

## SVF resonance behaviour

A controlled direct-core test compares the historical Eureka SVF equations (revision 6329a29, reproduced in the test harness) with Shambika. Both models are given the same nominal cutoff (406.4 Hz), maximum resonance (byte 255), a 20 mV excitation for 100 ms, and the same amplitude scaling. The historical SVF decays after the excitation ends; the reconstructed Shambika SVF sustains self-oscillation near 404 Hz. The comparison is between these filter-core implementations, not a measurement of entire DAW plug-ins or a physical SVF recording.

![Controlled SVF resonance and FFT comparison](svf-self-oscillation.png)

The right-hand spectra use a Hann-windowed 32,768-point FFT of the final 0.683 s of the 48 kHz two-second renders. The Eureka spectrum is below the plotted -120 dBFS floor; Shambika retains a strong tone. [FFT data](evidence/svf-post-excitation-spectrum.csv).

## Performance without changed audio

In a frozen, controlled six-voice SVF/SMR4 render benchmark, the combined optimisations reduced the geometric mean of per-configuration median render-thread CPU-cycle ratios to 0.451459 relative to the pre-optimisation baseline: **54.85% lower**. All 720 paired audio hashes matched bit-for-bit (240 configurations, three repeats).

| Card/mode | Render-thread CPU-cycle reduction |
| --- | ---: |
| SVF low-pass | 56.32% |
| SVF band-pass | 56.24% |
| SVF high-pass | 55.72% |
| SMR4 two-pole | 52.89% |
| SMR4 four-pole | 52.97% |
| Overall geometric-mean reduction | **54.85%** |

The benchmark describes engine-render-thread work for the tested configurations, not total DAW process CPU usage or universal real-time deadline performance. [Paired raw comparison results](evidence/cpu-pairs.csv) and [240-cell summary](evidence/cpu-summary.csv) are included. The baseline is an earlier Shambika optimisation checkpoint, not the Eureka plug-in.

## Physical hardware and remaining work

Small-signal agreement with nominal circuit equations is not the same as measured physical hardware parity. The remaining work is to refine voltage-dependent nonlinear behaviour, resonance onset, amplitude and pitch against controlled recordings from physical units, while retaining the existing reproducible numerical tests.

Thanks to MZD for the purpose-made Shruthi 4PM recordings. Initial analysis of the Liquid LP4 recordings at maximum resonance found a roughly 6.42 dB change in oscillation level between cutoff 40 and 100, and a roughly 7.49 dB level change over the recorded descending-resonance test. Those recordings inform 4PM calibration; they are not an SVF hardware reference. The 659 Hz saw reference needs confirmation of MIDI note and oscillator transposition before absolute cutoff calibration. The exact resonance threshold was not yet reached in the provided recording. No contributor audio is redistributed here.

The development priorities are further physical validation of SVF/SMR4 nonlinear behaviour, incorporating 4P and 4PM modeling work into a release, and eventually developing the Polivoks filter model. Hardware references must correspond to the circuit being tested; uncontrolled musical demos are not used to claim matched-input hardware transfer accuracy.