## A. Schematic derivation against the constants in the code

Device figures are datasheet typical values at 25 C ambient: V2164 33 mV per dB
(1.515 decades per volt), LM13700 gm = 19.2 / V x bias current (2 VT = 52.08 mV; the code uses 52 mV).

| Card | Item | Derivation | Derived | Code | Code against derived |
|---|---|---|---|---|---|
| SVF | integrator at 0 V control | 1 / (2 pi 33k 220 pF) | 21922.2 Hz | n/a |  |
| SVF | control voltage at PWM 0 | 4.7 V x 15k / 33k | 2.136 V | n/a |  |
| SVF | cutoff at PWM 0 | cell x 10^(-1.515 x 2.136) | 12.70 Hz | 12.70 Hz | -0.7 cents |
| SVF | scale trimmer for 24 steps per octave | 15k / gain - 33k (range 0..5k) | 2528.6 ohm | n/a |  |
| SVF | cutoff smoothing | R9 15k, C19 68 nF (33 nF drawn: 321.5 Hz) | 156 Hz | 156 Hz | -0.02 % |
| SVF | resonance smoothing | 15k parallel 5k, 100 nF | 424.4 Hz | 424 Hz | -0.10 % |
| SVF | resonance feedback gain | R18 33k / R19 15k | 2.200 | 2.200 | 0.00 % |
| SVF | fixed band-pass feed | R18 33k / R22 330k | 0.1000 | 0.1000 | 0.00 % |
| SVF | resonance exponent | 5 V x 5k / 20k x 1.515 per V | 1.894 | 1.894 | 0.00 % |
| SVF | self-oscillation from PWM | 255 x log10(22) / exponent | 180.7 | 180.7 | -0.00 % |
| SVF | VCA exponent | 0.8333 V per decade x 5k / 5.47k x 1.515 | 1.154 | 1.154 | -0.01 % |
| SVF | VCA smoothing | 470R parallel 5k, 1 uF | 370.5 Hz | 370 Hz | -0.12 % |
| SVF | output clip referred to the filter | 6.5 V rail / (47k / 33k) | 4.564 V | 4.560 V | -0.08 % |
| SVF | wobble depth (4-Pole Mission mode) | octaves per volt: 1.515 x 0.213 x log2(10) | 1.072 | 1.070 | -0.19 % |
| 4P | stage at 0 V control | 1 / (2 pi 33k 220 pF) | 21922.2 Hz | n/a |  |
| 4P | cutoff at PWM 0 | 4.7 V x 10k / 22k into the cells | 12.70 Hz | 12.70 Hz | -0.7 cents |
| 4P | scale trimmer for 24 steps per octave | 10k / gain - 22k (range 0..5k) | 1685.8 ohm | n/a |  |
| 4P | cutoff smoothing | R17 10k, C17 100 nF | 159.2 Hz | 159 Hz | -0.10 % |
| 4P | resonance smoothing | R12 2.2k, C15 100 nF around the current source | 723.4 Hz | 723 Hz | -0.06 % |
| 4P | feedback divider | 470R / (10k + 470R) | 0.04489 | 0.04490 | 0.02 % |
| 4P | loop gain at full resonance | divider x 19.2 x 5 V / 22k x 33k | 6.464 | 6.470 | 0.09 % |
| 4P | self-oscillation from PWM | 255 x 4 / loop gain | 157.8 | 157.7 | -0.09 % |
| 4P | feedback saturation scale | 2 VT / divider | 1.160 V | 1.158 V | -0.18 % |
| 4P | loudness feedforward ratio | (220R / 22.22k) / feedback divider | 0.2206 | 0.2200 | -0.25 % |
| 4P | feedforward high-pass | C26 220 nF, 22k + 220R | 32.56 Hz | 32.60 Hz | 0.13 % |
| 4P | VCA gain at full level, over the SVF | 19.2 x 4.08 V / 22k x 470R / 33.47k x 33k, / 1.424 | 1.159 | 1.160 | 0.13 % |
| 4P | VCA input scale | 2 VT / (470R / 33.47k) | 3.709 V | 3.700 V | -0.24 % |
| 4P | VCA smoothing | R1 2.2k, C2 100 nF around the current source | 723.4 Hz | 723 Hz | -0.06 % |
| SMR4 | stage input divider | 10k in, 10k feedback, 220R to ground | 0.02107 | 0.02110 | 0.13 % |
| SMR4 | stage frequency per ampere | 19.2 x divider / (2 pi 1 nF) | 64393724.1 Hz/A | n/a |  |
| SMR4 | reference current | 4.7 V / R20 330k | 14.24 uA | n/a |  |
| SMR4 | converter base at PWM 0 | 4.7 V x R19 2.2k / R18 150k | 68.93 mV | n/a |  |
| SMR4 | cutoff at PWM 0 | reference x exp(-base / VT) / 4 stages x Hz per A | 16.25 Hz | 16.20 Hz | -5.0 cents |
| SMR4 | scale trimmer for 24 steps per octave | 2.2k / gain - 47k (range 0..20k) | 10354.8 ohm | n/a |  |
| SMR4 | cutoff smoothing | R19 2.2k, C14 220 nF | 328.8 Hz | 329 Hz | 0.05 % |
| SMR4 | resonance smoothing | R15 2.2k, C12 100 nF around the current source | 723.4 Hz | 723 Hz | -0.06 % |
| SMR4 | stage input scale | 2 VT / divider | 2.472 V | 2.464 V | -0.29 % |
| SMR4 | feedback divider | 1k / 11k | 0.09091 | 0.09090 | -0.01 % |
| SMR4 | loop gain at full resonance | divider x 19.2 x 5 V / 18k x 10k | 4.848 | 4.840 | -0.18 % |
| SMR4 | self-oscillation from PWM | 255 x 4 / loop gain | 210.4 | 210.7 | 0.18 % |
| SMR4 | feedback saturation scale | 2 VT / divider | 0.5729 V | 0.5721 V | -0.15 % |
| SMR4 | loudness feedforward ratio | (220R / 10.22k) / feedback divider | 0.2368 | 0.2370 | 0.09 % |
| SMR4 | feedforward high-pass | C22 220 nF, 10k + 220R | 70.79 Hz | 70.80 Hz | 0.02 % |
| SMR4 | VCA gain at full level, over the SVF | 19.2 x 4.08 V / 18k x 220R / 10.22k x 18k, / 1.424 | 1.184 | 1.185 | 0.09 % |
| SMR4 | VCA input scale | 2 VT / (220R / 10.22k) | 2.420 V | 2.415 V | -0.19 % |
| SMR4 | VCA smoothing | R2 2.2k, C10 100 nF around the current source | 723.4 Hz | 723 Hz | -0.06 % |

With the rounded constant the firmware author used for the V2164 (30 dB per volt, see
voicecard/resources/lookup_tables.py) the SVF and 4P anchor is 13.69 Hz, 8 cents from the note A (13.75 Hz).

## B. The built model against its own laws

Measured with "ambika_filter_bench audit": 2x oversampling, 2 solver steps, as shipped.
Filter gains are relative to the gain with the VCA fully open (SVF 0.9885, 4P 1.160, SMR4 1.185).

| Card | Measurement | At | Measured | Expected | Deviation | Verdict |
|---|---|---|---|---|---|---|
| SVF | law at PWM 0, Hz |  | 12.700 | 12.700 | 0.00 % | agrees |
| SVF | cutoff, Hz | value 72 | 101.60 | 101.60 | -0.0 cents | agrees |
| SVF | cutoff, Hz | value 120 | 406.40 | 406.40 | -0.0 cents | agrees |
| SVF | cutoff, Hz | value 168 | 1625.6 | 1625.6 | -0.0 cents | agrees |
| SVF | cutoff, Hz | value 216 | 6502.4 | 6502.4 | -0.0 cents | agrees |
| SVF | cutoff, Hz | value 240 | 13004.9 | 13004.8 | 0.0 cents | agrees |
| SVF | self-oscillation from PWM | cutoff 72 | 181 | 181 | +0 steps | agrees |
| SVF | self-oscillation from PWM | cutoff 120 | 181 | 181 | +0 steps | agrees |
| SVF | self-oscillation from PWM | cutoff 216 | 180 | 181 | -1 steps | numerical, near the top of the range |
| SVF | self-oscillation pitch, Hz | cutoff 72 | 100.99 | 101.60 | -10.4 cents | level-dependent pitch (limiter in the loop) |
| SVF | self-oscillation pitch, Hz | cutoff 120 | 404.38 | 406.40 | -8.6 cents | level-dependent pitch (limiter in the loop) |
| SVF | self-oscillation level, V rms | cutoff 120 | 2.818 | n/a |  | set by the limiter |
| SVF | self-oscillation level, V peak | cutoff 120 | 3.996 | n/a |  | set by the limiter |
| SVF | self-oscillation pitch, Hz | cutoff 168 | 1619.4 | 1625.6 | -6.7 cents | level-dependent pitch (limiter in the loop) |
| SVF | low-pass gain, resonance 0 | 0.125 x cutoff | 0.98157 | 0.98158 | -0.00 % | agrees |
| SVF | low-pass gain, resonance 0 | 1 x cutoff | 0.47618 | 0.47619 | -0.00 % | agrees |
| SVF | low-pass gain, resonance 0 | 2 x cutoff | 0.19367 | 0.19367 | -0.00 % | agrees |
| SVF | low-pass gain, resonance 0 | 4 x cutoff | 0.058024 | 0.058023 | 0.00 % | agrees |
| SVF | gain at the cutoff | resonance 64 | 1.5715 | 1.5715 | -0.00 % | agrees |
| SVF | gain at the cutoff | resonance 128 | 6.8287 | 6.8288 | -0.00 % | agrees |
| SVF | VCA gain | level 0 | 0 | 0 | 0.0e+0 | agrees |
| SVF | VCA gain | level 16 | 0.040553 | 0.040556 | -0.01 % | agrees |
| SVF | VCA gain | level 64 | 0.20056 | 0.20058 | -0.01 % | agrees |
| SVF | VCA gain | level 128 | 0.44622 | 0.44625 | -0.01 % | agrees |
| SVF | VCA gain | level 192 | 0.71241 | 0.71246 | -0.01 % | agrees |
| SVF | VCA gain | level 255 | 0.98840 | 0.98847 | -0.01 % | agrees |
| SVF | peak of a full-level sine, V |  | 2.0164 | 2.0165 | -0.00 % | agrees |
| SVF | cutoff smoothing, Hz |  | 156 | 156 | 0.00 % | agrees |
| SVF | VCA smoothing, Hz |  | 370.02 | 370 | 0.01 % | agrees |
| SVF | mode 0 is low-pass | 0.125 x cutoff | 0.98157 | 0.98158 | -0.00 % | agrees |
| SVF | mode 0 is low-pass | 1.000 x cutoff | 0.47618 | 0.47619 | -0.00 % | agrees |
| SVF | mode 0 is low-pass | 8.000 x cutoff | 0.015170 | 0.015170 | 0.00 % | agrees |
| SVF | mode 1 is band-pass | 0.125 x cutoff | 0.12269 | 0.12269 | 0.00 % | agrees |
| SVF | mode 1 is band-pass | 1.000 x cutoff | 0.47620 | 0.47619 | 0.00 % | agrees |
| SVF | mode 1 is band-pass | 8.000 x cutoff | 0.12204 | 0.12204 | -0.00 % | agrees |
| SVF | mode 2 is high-pass | 0.125 x cutoff | 0.015334 | 0.015334 | -0.00 % | agrees |
| SVF | mode 2 is high-pass | 1.000 x cutoff | 0.47618 | 0.47619 | -0.00 % | agrees |
| SVF | mode 2 is high-pass | 8.000 x cutoff | 0.98179 | 0.98177 | 0.00 % | agrees |
| SVF | mode 3 is low-pass | 0.125 x cutoff | 0.98157 | 0.98158 | -0.00 % | agrees |
| SVF | mode 3 is low-pass | 1.000 x cutoff | 0.47618 | 0.47619 | -0.00 % | agrees |
| SVF | mode 3 is low-pass | 8.000 x cutoff | 0.015170 | 0.015170 | 0.00 % | agrees |
| 4P | law at PWM 0, Hz |  | 12.700 | 12.700 | 0.00 % | agrees |
| 4P | cutoff, Hz | value 72 | 101.60 | 101.60 | 0.0 cents | agrees |
| 4P | cutoff, Hz | value 120 | 406.39 | 406.40 | -0.0 cents | agrees |
| 4P | cutoff, Hz | value 168 | 1625.1 | 1625.6 | -0.6 cents | agrees |
| 4P | cutoff, Hz | value 216 | 6480.6 | 6502.4 | -5.8 cents | solver bends the top octave |
| 4P | cutoff, Hz | value 240 | 12878.6 | 13004.8 | -16.9 cents | solver bends the top octave |
| 4P | self-oscillation from PWM | cutoff 72 | 158 | 158 | +0 steps | agrees |
| 4P | self-oscillation from PWM | cutoff 120 | 158 | 158 | +0 steps | agrees |
| 4P | self-oscillation from PWM | cutoff 216 | 157 | 158 | -1 steps | numerical, near the top of the range |
| 4P | self-oscillation pitch, Hz | cutoff 72 | 105.64 | 101.60 | 67.6 cents | level-dependent pitch (limiter in the loop) |
| 4P | self-oscillation pitch, Hz | cutoff 120 | 422.25 | 406.40 | 66.2 cents | level-dependent pitch (limiter in the loop) |
| 4P | self-oscillation level, V rms | cutoff 120 | 1.121 | n/a |  | set by the limiter |
| 4P | self-oscillation level, V peak | cutoff 120 | 1.572 | n/a |  | set by the limiter |
| 4P | self-oscillation pitch, Hz | cutoff 168 | 1686.6 | 1625.6 | 63.7 cents | level-dependent pitch (limiter in the loop) |
| 4P | low-pass gain, resonance 0 | 0.125 x cutoff | 0.96942 | 0.96947 | -0.00 % | agrees |
| 4P | low-pass gain, resonance 0 | 1 x cutoff | 0.24999 | 0.25000 | -0.00 % | agrees |
| 4P | low-pass gain, resonance 0 | 2 x cutoff | 0.040001 | 0.040000 | 0.00 % | agrees |
| 4P | low-pass gain, resonance 0 | 4 x cutoff | 0.0034620 | 0.0034602 | 0.05 % | agrees |
| 4P | gain at the cutoff | resonance 64 | 0.57019 | 0.57036 | -0.03 % | agrees |
| 4P | gain at the cutoff | resonance 128 | 2.2737 | 2.2741 | -0.02 % | agrees |
| 4P | VCA gain | level 0 | 0 | 0 | 0.0e+0 | agrees |
| 4P | VCA gain | level 16 | 0.072759 | 0.072784 | -0.03 % | agrees |
| 4P | VCA gain | level 64 | 0.29104 | 0.29114 | -0.03 % | agrees |
| 4P | VCA gain | level 128 | 0.58207 | 0.58227 | -0.03 % | agrees |
| 4P | VCA gain | level 192 | 0.87311 | 0.87341 | -0.03 % | agrees |
| 4P | VCA gain | level 255 | 1.1596 | 1.1600 | -0.03 % | agrees |
| 4P | peak of a full-level sine, V |  | 2.1524 | 2.1526 | -0.01 % | agrees |
| 4P | cutoff smoothing, Hz |  | 159 | 159 | 0.00 % | agrees |
| 4P | VCA smoothing, Hz |  | 723.01 | 723 | 0.00 % | agrees |
| 4P | gain with loop gain 3 | 8 Hz | 0.26252 | 0.26254 | -0.01 % | agrees |
| 4P | gain with loop gain 3 | 33 Hz | 0.34374 | 0.34388 | -0.04 % | agrees |
| 4P | gain with loop gain 3 | 71 Hz | 0.39143 | 0.39162 | -0.05 % | agrees |
| 4P | gain with loop gain 3 | 500 Hz | 0.41505 | 0.41535 | -0.07 % | agrees |
| SMR4 | law at PWM 0, Hz |  | 16.200 | 16.200 | 0.00 % | agrees |
| SMR4 | cutoff, Hz | value 72 | 129.60 | 129.60 | -0.0 cents | agrees |
| SMR4 | cutoff, Hz | value 120 | 518.37 | 518.40 | -0.1 cents | agrees |
| SMR4 | cutoff, Hz | value 168 | 2072.5 | 2073.6 | -0.9 cents | agrees |
| SMR4 | cutoff, Hz | value 216 | 8255.9 | 8294.4 | -8.0 cents | solver bends the top octave |
| SMR4 | cutoff, Hz | value 240 | 16212.7 | 16588.8 | -39.7 cents | solver bends the top octave |
| SMR4 | self-oscillation from PWM | cutoff 72 | 211 | 211 | +0 steps | agrees |
| SMR4 | self-oscillation from PWM | cutoff 120 | 211 | 211 | +0 steps | agrees |
| SMR4 | self-oscillation from PWM | cutoff 216 | 208 | 211 | -3 steps | numerical, near the top of the range |
| SMR4 | self-oscillation pitch, Hz | cutoff 72 | 124.08 | 129.60 | -75.3 cents | level-dependent pitch (limiter in the loop) |
| SMR4 | self-oscillation pitch, Hz | cutoff 120 | 496.36 | 518.40 | -75.2 cents | level-dependent pitch (limiter in the loop) |
| SMR4 | self-oscillation level, V rms | cutoff 120 | 0.4395 | n/a |  | set by the limiter |
| SMR4 | self-oscillation level, V peak | cutoff 120 | 0.6222 | n/a |  | set by the limiter |
| SMR4 | self-oscillation pitch, Hz | cutoff 168 | 1987.2 | 2073.6 | -73.7 cents | level-dependent pitch (limiter in the loop) |
| SMR4 | low-pass gain, resonance 0 | 0.125 x cutoff | 0.96936 | 0.96947 | -0.01 % | agrees |
| SMR4 | low-pass gain, resonance 0 | 1 x cutoff | 0.24996 | 0.25000 | -0.01 % | agrees |
| SMR4 | low-pass gain, resonance 0 | 2 x cutoff | 0.040000 | 0.040000 | -0.00 % | agrees |
| SMR4 | low-pass gain, resonance 0 | 4 x cutoff | 0.0034630 | 0.0034602 | 0.08 % | agrees |
| SMR4 | gain at the cutoff | resonance 64 | 0.46037 | 0.46071 | -0.07 % | agrees |
| SMR4 | gain at the cutoff | resonance 128 | 0.99688 | 0.99786 | -0.10 % | agrees |
| SMR4 | VCA gain | level 0 | 0 | 0 | 0.0e+0 | agrees |
| SMR4 | VCA gain | level 16 | 0.074323 | 0.074353 | -0.04 % | agrees |
| SMR4 | VCA gain | level 64 | 0.29729 | 0.29741 | -0.04 % | agrees |
| SMR4 | VCA gain | level 128 | 0.59458 | 0.59482 | -0.04 % | agrees |
| SMR4 | VCA gain | level 192 | 0.89187 | 0.89224 | -0.04 % | agrees |
| SMR4 | VCA gain | level 255 | 1.1845 | 1.1850 | -0.04 % | agrees |
| SMR4 | peak of a full-level sine, V |  | 1.9697 | 1.9698 | -0.00 % | agrees |
| SMR4 | cutoff smoothing, Hz |  | 329 | 329 | 0.00 % | agrees |
| SMR4 | VCA smoothing, Hz |  | 723.01 | 723 | 0.00 % | agrees |
| SMR4 | gain with loop gain 3 | 8 Hz | 0.25308 | 0.25309 | -0.00 % | agrees |
| SMR4 | gain with loop gain 3 | 33 Hz | 0.28976 | 0.28989 | -0.05 % | agrees |
| SMR4 | gain with loop gain 3 | 71 Hz | 0.35033 | 0.35064 | -0.09 % | agrees |
| SMR4 | gain with loop gain 3 | 500 Hz | 0.42485 | 0.42541 | -0.13 % | agrees |
| SMR4 | 2-pole tap gain | 1.000 x cutoff | 0.49990 | 0.50000 | -0.02 % | agrees |
| SMR4 | 2-pole tap gain | 4.000 x cutoff | 0.058742 | 0.058824 | -0.14 % | agrees |

No measurement disagrees with its law.

## C. Range of real cards (20000 random units)

Resistors 1 %, capacitors 5 %, 5 V rail 3 %, inside of the case 25 to 40 C, V2164 constant 2 % and
control pin 15 %, LM13700 gain 15 % (3 % inside one package), Zener 4.7 V 5 %. "Zener sag" adds the
extra drop at the small current the cards feed the reference: 0.2 to 0.5 V at 1.5 mA (SVF, 4P) and
0.5 to 0.9 V at 0.3 mA (SMR4). The sag figures are an estimate without a datasheet source.

| Card | Item | Varied | Nominal | Median | 5 % .. 95 % | Note |
|---|---|---|---|---|---|---|
| SVF | cutoff at PWM 0, Hz | Zener at its rated voltage | 12.7 | 15.4 | 9.97 .. 23.1 | +3.3 (-4.2 .. +10.3) semitones |
| 4P | cutoff at PWM 0, Hz | Zener at its rated voltage | 12.7 | 15.4 | 10 .. 23 | +3.3 (-4.1 .. +10.3) semitones |
| SMR4 | cutoff at PWM 0, Hz | Zener at its rated voltage | 16.2 | 16.3 | 14 .. 18.7 | +0.0 (-2.5 .. +2.4) semitones |
| SVF | self-oscillation from resonance (0..63) | all parts | 45.2 | 46.4 | 41.7 .. 52.2 |  |
| 4P | self-oscillation from resonance (0..63) | all parts | 39.4 | 40.5 | 35.4 .. 47.1 |  |
| SMR4 | self-oscillation from resonance (0..63) | all parts | 52.6 | 54.3 | 47.4 .. 63.2 | 3.6 % of units never oscillate |
| SVF | gain at the cutoff, resonance 0 | resistors | 0.476 | 0.476 | 0.469 .. 0.483 |  |
| SVF | VCA gain at half level | V2164 constant, control pin | 0.449 | 0.459 | 0.447 .. 0.470 |  |
| 4P | output level, dB against nominal | LM13700 gain | 0 | -0.2 | -1.5 .. +0.9 |  |
| SMR4 | output level, dB against nominal | LM13700 gain | 0 | -0.2 | -1.5 .. +0.9 |  |
| SVF | cutoff at PWM 0, Hz | with Zener sag (hypothesis) | 12.7 | 26.2 | 16.4 .. 41.3 | +12.5 (+4.4 .. +20.4) semitones |
| 4P | cutoff at PWM 0, Hz | with Zener sag (hypothesis) | 12.7 | 26.3 | 16.4 .. 41.7 | +12.6 (+4.4 .. +20.6) semitones |
| SMR4 | cutoff at PWM 0, Hz | with Zener sag (hypothesis) | 16.2 | 20.4 | 17.6 .. 23.6 | +4.0 (+1.4 .. +6.4) semitones |

