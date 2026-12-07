// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

// Models of the three Ambika voicecard filters: SVF, 4P and SMR4, behind one
// shared control front end (PWM smoothing, cutoff scale, resonance law, VCA).
//
// This is not Ambika firmware. The constants are worked out from the Mutable
// Instruments schematics (Ambika-SVF-v05, Ambika-4P-v01, Ambika-SMR-v04,
// Shruthi-Analog-PoleMixing-v02) and Emilie Gillet's published analysis
// notes. No hardware was measured.
//
// The 4P core follows the structure of Tyler Coy's model of the Mutable
// Instruments Ripples filter (GPL-3.0): four inverting gain-cell integrators,
// transconductance feedback with a loudness-compensating feedforward, and a
// Runge-Kutta integration (fourth-order for Ambika 4P and SMR4). No code
// was copied; the component values are
// the Ambika's.
//
// Signals are in volts (the oscillator DAC swings +/-2.04 V).
// Real-time safe: no allocation, no locks, plain members.

#ifndef AMBIKA_PLUGIN_AMBIKA_FILTERS_H_
#define AMBIKA_PLUGIN_AMBIKA_FILTERS_H_

#include <cmath>
#include <cstdint>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <vector>
#include "ambika_whistle_table.h"
#include "pair_law_iv.h"
#include "ambika_exp.h"
#include "voicecard/resources.h"

namespace ambika_filters {

enum Card { CARD_SVF = 0, CARD_4P = 1, CARD_SMR4 = 2, CARD_COUNT };

// Shruthi 4-Pole Mission additions (only heard when extras are enabled).
enum PoleMixMode {
  PM_LP4 = 0, PM_LP3, PM_LP2, PM_LP1, PM_HP1, PM_HP2, PM_HP3, PM_BP2, PM_BP4,
  PM_NOTCH, PM_PHASER, PM_HP2_LP1, PM_HP3_LP1, PM_NOTCH_LP1, PM_PHASER_LP1,
  PM_COUNT
};
enum Flavour { FLAVOUR_LIQUID = 0, FLAVOUR_MS, FLAVOUR_WOBBLY, FLAVOUR_WHACKY,
               FLAVOUR_COUNT };

const double kPi = 3.14159265358979323846;
const float kDacVolts = 2.04f;        // oscillator peak, volts
const float kThermal2 = 0.052f;       // 2 * VT, OTA tanh scale, volts

// tanh as a 7/6 Pade approximant; error below 2e-4 everywhere.
inline float FastTanh(float x) {
  if (x > 4.97f) return 1.0f;
  if (x < -4.97f) return -1.0f;
  const float x2 = x * x;
  const float n = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
  const float d = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
  return n / d;
}

// 1/8-octave table with linear interpolation. Maximum relative error is
// below 0.1%, sufficient for the 4PM cutoff self-modulation path and cheaper
// than calling the general-purpose exp2 routine at every nonlinear substep.
inline constexpr float kFastCutoffExp2Table[50] = {
      0.12500000f,0.13631347f,0.14865089f,0.16210494f,0.17677670f,
      0.19277635f,0.21022410f,0.22925101f,0.25000000f,0.27262693f,
      0.29730178f,0.32420989f,0.35355339f,0.38555271f,0.42044821f,
      0.45850202f,0.50000000f,0.54525387f,0.59460356f,0.64841978f,
      0.70710678f,0.77110541f,0.84089642f,0.91700404f,1.00000000f,
      1.09050773f,1.18920712f,1.29683955f,1.41421356f,1.54221083f,
      1.68179283f,1.83400809f,2.00000000f,2.18101547f,2.37841423f,
      2.59367911f,2.82842712f,3.08442165f,3.36358566f,3.66801617f,
      4.00000000f,4.36203093f,4.75682846f,5.18735822f,5.65685425f,
      6.16884330f,6.72717132f,7.33603235f,8.00000000f,
      8.00000000f};  // Pad the rounded upper endpoint (position == 48).
inline float FastCutoffExp2(float x) {
  const float* table = kFastCutoffExp2Table;
  if (x <= -3.0f) return table[0];
  if (x >= 3.0f) return table[48];
  const float position = (x + 3.0f) * 8.0f;
  const int index = static_cast<int>(position);
  const float fraction = position - index;
  return table[index] + fraction * (table[index + 1] - table[index]);
}

// ---- Per-card control front end -------------------------------------------

struct CardConstants {
  float cutoff_corner_hz;   // RC smoothing of the cutoff PWM
  float reso_corner_hz;     // RC smoothing of the resonance PWM
  float vca_corner_hz;      // RC smoothing of the VCA control
  float f0_hz;              // cutoff at PWM 0 with nominal parts and the
                            // trimmer set to one octave per 24 steps
  float feedforward_hz;     // high-pass corner of the loudness feedforward
  float vca_scale;          // input scale of the VCA's tanh, volts (0: none)
  float vca_gain;           // gain at full level, relative to the SVF card
  float input_hp_hz;        // input coupling capacitor (4.7 uF into the input R)
  float output_hp_hz;       // coupling capacitor between the filter and the VCA
  float output_lp_hz;       // 100 pF across the output op-amp's feedback R
};

// Cutoff at PWM 0. SVF and 4P: 4.7 V reference times 15k / 33k (10k / 22k)
// into the 2164 cells (33 mV per dB, the datasheet figure; 21.9 kHz at 0 V):
// 12.7 Hz, so cutoff value 120 is 406 Hz. SMR4: 4.7 V / 330k through a
// transistor pair, shared by four LM13700 stages (220R / 10k / 1 nF):
// 16.2 Hz, so value 120 is 518 Hz. No card has a trimmer for this figure,
// only for the scale; real cards sit wherever their Zener puts them.
//
// VCA of the 4P and SMR4: an LM13700 behind a divider (33k / 470R and
// 10k / 220R), so its input follows S tanh(v / S) with S = 2VT / divider.
// Gain at the DAC's 4.08 V maximum: SVF 1.42, 4P 1.65, SMR4 1.69.
inline const CardConstants& ConstantsFor(Card card) {
  static const CardConstants table[CARD_COUNT] = {
    // SVF: R9 15k / C19 68 nF; 15k||5k / 100 nF; 470R||5k / 1 uF
    // coupling C21 / C20 4.7 uF into 33k; output op-amp R1 47k / C3 100 pF
    { 156.0f, 424.0f, 370.0f, 12.7f, 0.0f, 0.0f, 1.0f, 1.026f, 1.026f, 33863.0f },
    // 4P: R17 10k / C17 100 nF; R12 2.2k / C15 100 nF; R1 2.2k / C2 100 nF;
    // feedforward C26 220 nF into R18 22k + R19 220R
    // coupling C27 / C1 4.7 uF into 33k; output op-amp R3 33k / C4 100 pF
    { 159.0f, 723.0f, 723.0f, 12.7f, 32.6f, 3.70f, 1.16f, 1.026f, 1.026f, 48229.0f },
    // SMR4: R19 2.2k / C14 220 nF; R15 2.2k / C12 100 nF; same for the VCA;
    // feedforward C22 220 nF into R29 10k + R30 220R
    // coupling C21 / C1 4.7 uF into 10k; output op-amp R11 18k / C10 100 pF
    { 329.0f, 723.0f, 723.0f, 16.2f, 70.8f, 2.415f, 1.185f, 3.386f, 3.386f, 88419.0f },
  };
  return table[card];
}

// Firmware cutoff value (0..255, 2 steps per semitone) to hertz.
inline double CutoffToHz(Card card, double cutoff_pwm) {
  return ConstantsFor(card).f0_hz * std::pow(2.0, cutoff_pwm / 24.0);
}

// Resonance laws; r = smoothed resonance PWM / 255.
// SVF: damping 1/Q = 2.2 * 10^(-1.515 * vq) - 0.1, vq = 1.25 V * r (33 mV
// per dB). Negative above PWM 181: the filter oscillates and the Zener pair
// sets the level.
inline float SvfDamping(float r) {
  return 2.2f * std::pow(10.0f, -1.894f * r) - 0.1f;
}
// 4P: exact nominal resistor ratios from the Ambika schematic.
constexpr float kFourPoleFeedbackDivider = 470.0f / 10470.0f;
constexpr float kFourPoleFeedforwardRatio = (220.0f / 22220.0f) / kFourPoleFeedbackDivider;
inline float FourPoleLoopGain(float r) {
  return kFourPoleFeedbackDivider * 19.2f * (5.0f / 22000.0f) * 33000.0f * r;
}
// Shruthi 4-Pole Mission: R30=10k/R31=1k in the feedback divider,
// R23=18k in the resonance current source. This is the small-signal loop
// gain derived from those parts, not a fit to an audio recording.
inline float FourPoleMissionLoopGain(float r) { return 16.0f * r; }
inline double FourPoleMissionCutoffToHz(double cutoff_pwm) {
  return 12.0 * std::pow(2.0, cutoff_pwm / 24.0);
}
// SMR4: loop gain = 0.0909 * 19.2/A * (5 V * r / 18k) * 10k.
inline float Smr4LoopGain(float r) { return 4.84f * r; }

// SVF VCA: use the actual 256-entry firmware DAC conversion, including
// its 12-bit rounding. MCP4822 in double-gain mode: 1 mV/code. R30 = 470R,
// nominal V2164 control impedance = 5k, attenuation = 33 mV/dB.
// 20 dB = one decade of amplitude; the RC smooths this log-domain target.
inline float SvfVcaAttenuation(float level) {
  const float bounded = level < 0.0f ? 0.0f : level > 1.0f ? 1.0f : level;
  const auto code = static_cast<uint8_t>(bounded * 255.0f + 0.5f);
  constexpr float decades_per_code = (0.001f / 0.660f) * (5000.0f / 5470.0f);
  return ambika::lut_res_vca_linearization[code] * decades_per_code;
}
const float kSvfVcaShut = 4.5f;       // decades; beyond this the cell is shut
const float kSvfOutputRail = 4.56f;   // output op-amp rail, 6.5 V / 1.42

// Back-to-back Zener pair across an integrator capacitor: transparent below
// the knee, then a soft ceiling.
// CANDIDATE filter-parity-fable-20261204: current-law Zener pair on the SVF
// BP capacitor and the plain-4P first capacitor. AMBIKA_PAIR_LAW=0 selects
// the production ZenerClamp instead.
inline bool PairLawEnabled() {
  static const bool enabled = [] {
#if defined(_MSC_VER)
#pragma warning(suppress: 4996)
#endif
    const char* v = std::getenv("AMBIKA_PAIR_LAW");
    return !(v && v[0] == '0');
  }();
  return enabled;
}
// 4P opt-in (study only): AMBIKA_PAIR_LAW_4P=1.
inline bool PairLaw4PEnabled() {
  static const bool enabled = [] {
#if defined(_MSC_VER)
#pragma warning(suppress: 4996)
#endif
    const char* v = std::getenv("AMBIKA_PAIR_LAW_4P");
    return v && v[0] == '1';
  }();
  return enabled;
}
constexpr int kPairInvSize = 12 * 256 + 1;   // implicit-step inverse, 0..12 V
// CANDIDATE filter-4pm-fit-20261205 (study only, default off): AMBIKA_4PM_FIT=1.
// 1) Shruthi firmware: 4PM Liquid/Wobbly scale the resonance byte by 92/256
//    before the PWM (U8U8MulShift8(resonance, 92)).
// 2) 1N5221B pair across C22 as a band-to-band tunnelling law
//    I = A Vr exp(-B/Vr), anchored at VZ 2.4 V / 20 mA, plus the forward
//    junction of the partner zener and RS, solved implicitly per step.
//    Fitted inside part tolerances: B, Vj, loop-gain scale (7805/R23/R30/R31),
//    and a VZ mismatch between the two zeners (asymmetry, H2).
inline bool FourPmFitEnabled() {
  static const bool enabled = [] {
#if defined(_MSC_VER)
#pragma warning(suppress: 4996)
#endif
    const char* v = std::getenv("AMBIKA_4PM_FIT");
    return v && v[0] == '1';
  }();
  return enabled;
}
constexpr double kFit4pmTb = 4.0;       // tunnelling exponent B, volts
constexpr double kFit4pmTvj = 2.2;      // junction voltage at IZT = 20 mA
constexpr double kFit4pmDv = 0.02;      // VZ mismatch, negative side, volts
constexpr float kFit4pmKScale = 0.955f;  // loop gain tolerance (-4.5 %), set by the resonance-47 cessation edge (section 11)

// PROMOTED 2026-12-06 (default ON; AMBIKA_4PM_EXACT=0 restores the old model):
// exact 4PM, from filter-4pm-exact-20261205. Builds on the fit candidate (firmware 92/256 scale,
// tunnelling pair law) and adds:
// 1) the junction capacitance of the 1N5221B pair, which sits across C22
//    (220 pF) through the 4053: reverse junction in series with the forward
//    one (depletion Cj0, Vj 0.75 V, M 0.33, FC 0.5, plus TT 50 ns diffusion
//    charge). It slows cell 1 and, being amplitude-dependent, sets how the
//    whistle level falls towards the onset. Cj0 is an effective fitted value
//    (section 12 reports it against the datasheet).
// 2) the Shruthi oscillator level: the Shruthi digital board drives OSC with
//    a 0/5 V PWM (about +-2.5 V after coupling), the Ambika with the
//    MCP4822 at +-2.048 V, so the hardware saw enters 2.5/2.048 hotter.
//    AMBIKA_4PM_EXACT_OSC=0 keeps the Ambika level.
// Study overrides: AMBIKA_4PM_EXACT_TB (V), _CJ (pF), _KSCALE.
//
// CANDIDATE filter-4pm-exact2-20261205 (section 13) replaces the fitted
// 1500 pF / kscale 1.5079 with a current law fitted to VOL's recordings:
// - each 1N5221B conducts, besides the breakdown tunnelling term, a soft
//   sub-breakdown current I1 (Vr / 1 V)^m (I1 5.4 uA, m 4.465; about 22 uA
//   in total at 1 V, inside the datasheet IR limit of 100 uA at 1 V). The
//   negative-going half leaks ASYM = 1.30 times more (part spread),
//   replacing the 20 mV VZ offset of the fit candidate (_DV, default 0).
//   (Section 13 used 1.537 with no VCA offset; exact3 moves part of the even
//   distortion to the output OTA offset, _VOS, see FourPmExactVcaOfs.)
// - no added capacitance: Cj default 0 (the 388 pF datasheet Cj fits worse,
//   section 13). With Cj 0 cell 1 is plain C22 and no capacitance bins run.
// - loop gain 0.960 x 16 code/255 (analytic threshold k = 4 gives 0.9586;
//   0.960 sets the resonance-47 whistle level): onset between Liquid
//   codes 66 and 67 (resonance 46/47).
// - input level: Shruthi PWM +-2.5 V, init-patch oscillator balance 0.5
//   (mix 32 of 63), and a fitted residual _INFIT 0.931 (-0.62 dB, section 13).
// - cutoff map from the card's V2164 law (filter-4pm-exact3, section 14):
//   each cell runs at f = g / (2 pi 33k 220p), unity gain at f_u = 21.92 kHz
//   (cutoff byte 260 on the shipping map). The V2164 control law is
//   -33 mV/dB at 25 C and proportional to absolute temperature, so a warmer
//   die makes every cutoff byte move fewer dB, pivoting on f_u. _VCA_DT
//   (K above the 25 C calibration, default 2.29) sets that slope (take 1:
//   0.3815 cents/byte shallower); _VCA_DB (dB, default -1.336, about
//   -44 mV at the control pins: the card's offset trimmer R3 / IC2B summer)
//   sets the remaining offset, anchored to take 2. _VCA=0 restores the
//   shipping map. Moves the 384 Hz anchor.
// Overrides: _I1 (A), _M, _ASYM, _DV (V), _INFIT, _VCA, _VCA_DT, _VCA_DB.
//
// REFIT 2026-12-06 to VOL's second LP4 Liquid session (takes 1-5, one
// session, docs/filters/SHAMBIKA_4PM_VOL_FIT_20261205.md sections 15-16).
// Section 16 values (joint fit of level, pitch and H2/H3 against cutoff and
// resonance, and the resonance 50/49/48 fade): _VCA_DT 3.36 K, _VCA_DB
// -0.638 dB, _I1 6.16 uA, _M 4.52, _TB 10.58 V, _ASYM 1.50, _VOS +0.033 mV,
// _KSCALE 0.9451, _INFIT 0.792, plus a linear leak across C22, _GLEAK
// 25.4 nS (about 39 Mohm; see FourPmExactGLeak). Older figures in the
// comments above refer to the first session.
inline double FourPmEnvDouble(const char* name, double fallback) {
#if defined(_MSC_VER)
#pragma warning(suppress: 4996)
#endif
  const char* v = std::getenv(name);
  if (!v || !v[0]) return fallback;
  char* end = nullptr;
  const double d = std::strtod(v, &end);
  return end != v ? d : fallback;
}
// SLP pole ratio: C22 (220 pF) over C21 (10 pF) plus stray capacitance.
// 22 is the bare ratio. With 22 the 3-cell-loop modes (LP3, LP1, HP1-3,
// notch, phaser) never whistled, while MZD's 4PM card whistles in all of
// them at resonance 63 (1668 Hz at cutoff 80, silent at 59). Fitted with
// FourPmFastGain to those takes (2026-12-06): pitch within about 20 cents.
inline float FourPmFastRatio() {
  static const float v = static_cast<float>(FourPmEnvDouble("AMBIKA_4PM_FAST_RATIO", 5.0));
  return v;
}
// DC gain of the switched first cell in the SLP modes (1 = ideal unity
// cell). Fitted, with FourPmFastRatio; 1.03 brings the loop just over onset.
inline float FourPmFastGain() {
  static const float v = static_cast<float>(FourPmEnvDouble("AMBIKA_4PM_FAST_GAIN", 1.03));
  return v;
}
inline bool FourPmExactEnabled() {
  static const bool enabled = FourPmEnvDouble("AMBIKA_4PM_EXACT", 1.0) == 1.0;
  return enabled;
}
inline bool FourPmExactOsc() {
  static const bool on = FourPmEnvDouble("AMBIKA_4PM_EXACT_OSC", 1.0) != 0.0;
  return on;
}
inline double FourPmExactTb() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_TB", 10.58);
  return v;
}
inline double FourPmExactCj() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_CJ", 0.0) * 1e-12;
  return v;
}
inline float FourPmExactKScale() {
  static const float v = static_cast<float>(FourPmEnvDouble("AMBIKA_4PM_EXACT_KSCALE", 0.9451));
  return v;
}
inline double FourPmExactI1() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_I1", 6.16e-6);
  return v;
}
inline double FourPmExactM() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_M", 4.52);
  return v;
}
// Soft-branch exponent of the negative half (default: same as positive).
inline double FourPmExactMNeg() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_MNEG", FourPmExactM());
  return v;
}
inline double FourPmExactAsym() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_ASYM", 1.50);
  return v;
}
// Linear leak across C22 (S), e.g. 4053 off-channel and integrator leakage:
// a loss that grows as the cell frequency falls, with no added distortion.
inline double FourPmExactGLeak() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_GLEAK", 25.4) * 1e-9;
  return v;
}
inline double FourPmExactDv() {
  static const double v = FourPmEnvDouble("AMBIKA_4PM_EXACT_DV", 0.0);
  return v;
}
inline float FourPmExactInFit() {
  static const float v = static_cast<float>(FourPmEnvDouble("AMBIKA_4PM_EXACT_INFIT", 0.792));
  return v;
}
inline bool FourPmExactVca() {
  static const bool on = FourPmEnvDouble("AMBIKA_4PM_EXACT_VCA", 1.0) != 0.0;
  return on;
}
// V2164 cutoff law for exact mode: cutoff byte c -> cell Hz.
inline float FourPmExactCellHz(float cutoff) {
  constexpr double kT0 = 298.15;                                  // 25 C calibration
  constexpr double kUnityHz = 1.0 / (2.0 * 3.14159265358979 * 33e3 * 220e-12);
  static const double unity_byte = 24.0 * std::log2(kUnityHz / 12.0);
  static const double slope = kT0 / (kT0 + FourPmEnvDouble("AMBIKA_4PM_EXACT_VCA_DT", 3.36));
  static const double offset_oct =
      FourPmEnvDouble("AMBIKA_4PM_EXACT_VCA_DB", -0.638) / (20.0 * std::log10(2.0));
  return static_cast<float>(kUnityHz *
      std::exp2(slope * (cutoff - unity_byte) / 24.0 + offset_oct));
}
// Output VCA (LM13700 OTA2) input offset voltage, mV at the OTA pins (after
// the 10k/1k divider). The VCA is tanh(v / 2VT): an offset makes it even,
// giving H2 proportional to the level, the only even source that does not
// vanish near the oscillation threshold. Returned as the tanh-argument
// offset (offset / 2VT); the DC it adds is removed (FastTanh(offset)).
// Default -0.35 mV (LM13700 Vos 0.4 mV typical): with ASYM 1.30 it gives
// resonance 63..47 H2 within 2 dB of take 2 (exact3 report section 14).
inline float FourPmExactVcaOfs() {
  static const float v =
      static_cast<float>(FourPmEnvDouble("AMBIKA_4PM_EXACT_VOS", 0.033) * 1e-3 / 0.052);
  return v;
}
constexpr float kShruthiOscScale = 2.5f / 2.048f;
constexpr float kShruthiInitMix = 0.5f;   // init patch: oscillator balance 32 of 63
// Exact-mode input gain (scalar and AVX2 batch use this same expression).
inline float FourPmExactInputGain() {
  return kShruthiOscScale * kShruthiInitMix * FourPmExactInFit();
}
constexpr int kExactBins = 16;

// CANDIDATE filter-4pm-fit2 (default off): AMBIKA_4PM_FIRMWARE=1. Only what
// the Shruthi firmware does for the 4-Pole Mission board (shruthi.cc,
// commit 56bfe78, lines 179-195), nothing fitted:
// - filter_2_mode_ bit 0 clear (Liquid, Wobbly): resonance =
//   U8U8MulShift8(resonance, 92) before the resonance PWM;
// - bit 0 set (MS, Whacky, "resonance overdrive"): resonance unscaled, and
//   the VCA byte reshaped: gain = ~gain; gain = U8U8MulShift8(gain, gain);
//   gain = ~gain.
inline bool FourPmFirmwareEnabled() {
  static const bool enabled = [] {
#if defined(_MSC_VER)
#pragma warning(suppress: 4996)
#endif
    const char* v = std::getenv("AMBIKA_4PM_FIRMWARE");
    return v && v[0] == '1';
  }();
  return enabled;
}
inline int FourPmFirmwareResonanceCode(float r) {
  const int byte = static_cast<int>(r * 255.0f + 0.5f);
  return (byte * 92) >> 8;
}
inline float FourPmOverdriveVca(float level) {
  int g = static_cast<int>(level * 255.0f + 0.5f);
  g = g < 0 ? 0 : (g > 255 ? 255 : g);
  g = 255 - g;
  g = (g * g) >> 8;
  g = 255 - g;
  return static_cast<float>(g) * (1.0f / 255.0f);
}

inline float ZenerClamp(float x, float knee, float headroom) {
  const float a = std::fabs(x);
  if (a <= knee) return x;
  const float y = knee + headroom * FastTanh((a - knee) / headroom);
  return x < 0.0f ? -y : y;
}

inline float HardClip(float x, float limit) {
  return x > limit ? limit : (x < -limit ? -limit : x);
}

// ---- In-tune whistle (addition) -------------------------------------------
// Past the onset of self-oscillation the two ladders whistle off the cutoff
// law, as the circuits do: the 4P sharp (the Zener pair across its first
// stage shortens that stage while it clips), the SMR4 flat (every OTA stage
// slows down at large swings). On top of that the solver runs sharp at high
// cutoffs. ambika_whistle_table.h holds that offset as this model produces
// it, measured by "ambika_filter_bench whistle-table"; with the switch on,
// the cutoff is moved by the opposite amount so the whistle follows the
// cutoff law. The correction fades out over kWhistleFadeBytes resonance
// values below the table's first column (the onset), so lower resonance
// settings are untouched.
//
// r: resonance 0..1. x: cutoff in radians per solver step (w * step). The
// offset depends on the internal rate only through x, so one table serves
// 2x and 4x.
const float kWhistleFadeBytes = 16.0f;

inline float WhistleCents(Card card, float r, float x) {
  const bool four = card == CARD_4P;
  const float* table = four ? &kWhistle4P[0][0] : &kWhistleSmr4[0][0];
  const int columns = four ? kWhistle4PColumns : kWhistleSmr4Columns;
  const float first = four ? kWhistle4PFirstByte : kWhistleSmr4FirstByte;
  const float byte_step = four ? kWhistle4PByteStep : kWhistleSmr4ByteStep;
  const float log2_x0 = four ? kWhistle4PLog2X0 : kWhistleSmr4Log2X0;

  float column = (r * 255.0f - first) / byte_step;
  float fade = 1.0f;
  if (column < 0.0f) {
    fade = 1.0f + column * byte_step / kWhistleFadeBytes;
    if (fade <= 0.0f) return 0.0f;
    column = 0.0f;
  }
  if (column > columns - 1.0f) column = columns - 1.0f;
  float row = (std::log2(x) - log2_x0) * kWhistleRowsPerOctave;
  if (!(row > 0.0f)) row = 0.0f;
  if (row > kWhistleRows - 1.0f) row = kWhistleRows - 1.0f;

  int c0 = static_cast<int>(column);
  if (c0 > columns - 2) c0 = columns - 2;
  int r0 = static_cast<int>(row);
  if (r0 > kWhistleRows - 2) r0 = kWhistleRows - 2;
  const float cf = column - c0;
  const float rf = row - r0;
  const float* a = table + r0 * columns + c0;
  const float* b = a + columns;
  const float low = a[0] + cf * (a[1] - a[0]);
  const float high = b[0] + cf * (b[1] - b[0]);
  return fade * (low + rf * (high - low));
}

// ---- One voice ------------------------------------------------------------

class VoiceFilter {
 public:
  VoiceFilter() { Init(78400.0, 39200.0, 2); }

  // sample_rate: rate at which Process() is called.
  // control_rate: rate at which Tick() is called.
  // substeps: solver steps per sample for the 4P and SMR4 ladders.
  //
  // The nonlinear cores (Zener clamps, rail clips, tanh stages) run at
  // kCoreRate or faster, whatever the caller's rate (the same core rate at 2x
  // and 4x, so the two settings sound alike): a whistle near 20 kHz,
  // squared off by a clamp, has odd harmonics at 60, 100, 140 kHz, which at
  // 78.4 kHz fold back into the audible band as a ladder of tones the analog
  // card does not make. A low-pass at the core rate (DecimatorLowPass) takes
  // them out before the result is handed back at the caller's rate.
  void Init(double sample_rate, double control_rate, int substeps) {
    sample_rate_ = sample_rate;
    control_rate_ = control_rate;
    requested_substeps_ = substeps < 1 ? 1 : substeps;
    card_ = CARD_SVF;
    two_pole_ = false;
    extras_ = false;
    tuned_whistle_ = false;
    level_match_ = false;
    pole_mix_ = PM_LP4;
    flavour_ = FLAVOUR_LIQUID;
    ConfigureInternalRate();
    UpdateSmoothing();
    Reset();
  }

  void Reset() {
    cutoff_ = 0.0f; reso_ = 0.0f;
    cutoff_target_ = 0.0f; reso_target_ = 0.0f;
    vca_level_ = 0.0f;
    vca_ = vca_target_ = VcaTarget(0.0f);
    mode_ = 0;
    first_controls_ = true;
    ClearState();
    noise_ = 0x12345678u;
    UpdateVcaGain();
    UpdateCoefficients();
  }

  void SetCard(Card card) {
    if (card == card_ || card < 0 || card >= CARD_COUNT) return;
    const bool mission_was_enabled = Mission4PM();
    card_ = card;
    if (Mission4PM() != mission_was_enabled) ConfigureInternalRate();
    UpdateSmoothing();
    ClearState();
    // The VCA state is in the card's own unit: start shut, open through the
    // new card's RC.
    vca_ = VcaTarget(0.0f);
    vca_target_ = VcaTarget(vca_level_);
    UpdateVcaGain();
    UpdateCoefficients();
  }
  Card card() const { return card_; }

  // SMR4 hardware jumper: take the output after stage 2.
  void SetTwoPole(bool on) {
    if (on == two_pole_) return;
    two_pole_ = on;
    UpdateCoefficients();
  }
  bool two_pole() const { return two_pole_; }

  // The 4-Pole Mission additions. FourPoleExtrasEnabled() below is the one
  // place that decides whether they are heard.
  void SetExtras(bool on, PoleMixMode mix, Flavour flavour) {
    if (mix < 0 || mix >= PM_COUNT) mix = PM_LP4;
    if (flavour < 0 || flavour >= FLAVOUR_COUNT) flavour = FLAVOUR_LIQUID;
    if (on == extras_ && mix == pole_mix_ && flavour == flavour_) return;
    const bool mission_was_enabled = Mission4PM();
    extras_ = on;
    pole_mix_ = mix;
    flavour_ = flavour;
    if (firmware_4pm_) vca_target_ = VcaTarget(vca_level_);  // overdrive VCA
    if (Mission4PM() != mission_was_enabled || CurrentRateFactor() != rate_factor_)
      ConfigureInternalRate();
    UpdateSmoothing();
    UpdateVcaGain();
    UpdateCoefficients();   // the in-tune whistle depends on the loop
  }

  // Addition: self-oscillation in tune with the cutoff law on the 4P and
  // SMR4 (see WhistleCents). TunedWhistleEnabled() below is the one place
  // that decides whether it is heard. It acts on the plain loop only: the
  // 4-Pole Mission flavours other than "liquid" and the pole mixes that
  // switch cell 1 out whistle elsewhere and stay as they are.
  void SetTunedWhistle(bool on) {
    if (on == tuned_whistle_) return;
    tuned_whistle_ = on;
    UpdateCoefficients();
  }

  // Optional post-VCA level matching with bounded gains. The legacy Ambika
  // 4P and SMR4 settings use their existing empirical listening aid; 4PM is
  // left at its circuit-derived level until matched hardware measurements
  // support a separate correction. This addition is not hardware calibration.
  void SetLevelMatch(bool on) {
    if (on == level_match_) return;
    level_match_ = on;
    UpdateCoefficients();
  }

  // Firmware values, once per control block. vca is the firmware's level
  // byte / 255; each card applies its own VCA law to it.
  void SetControls(uint8_t cutoff, uint8_t resonance, uint8_t mode, float vca) {
    cutoff_target_ = cutoff;
    reso_target_ = resonance * (1.0f / 255.0f);
    vca_level_ = vca < 0.0f ? 0.0f : (vca > 1.0f ? 1.0f : vca);
    vca_target_ = VcaTarget(vca_level_);
    const bool mode_changed = mode_ != (mode & 3);
    mode_ = mode & 3;
    if (first_controls_) {
      // No sweep from the reset state on the first note; the VCA still opens
      // through its own RC.
      first_controls_ = false;
      cutoff_ = cutoff_target_;
      reso_ = reso_target_;
      UpdateCoefficients();
    } else if (mode_changed && level_match_ && card_ == CARD_SVF) {
      UpdateCoefficients();
    }
  }

  // Advances the RC-smoothed control voltages by one control-rate sample.
  bool ControlsSettled() const { return cutoff_ == cutoff_target_ && reso_ == reso_target_ && vca_ == vca_target_; }

  void Tick() {
    const bool cutoff_moved = Slew(&cutoff_, cutoff_target_, cutoff_coeff_, 1e-3f);
    const bool reso_moved = Slew(&reso_, reso_target_, reso_coeff_, 1e-5f);
    if (Slew(&vca_, vca_target_, vca_coeff_,
             card_ == CARD_SVF ? 1e-4f : 1e-6f)) {
      UpdateVcaGain();
    }
    if (cutoff_moved || reso_moved) UpdateCoefficients(cutoff_moved, reso_moved);
  }

  // One sample, volts in, volts out (after the VCA).
  float Process(float in) {
    // A trace of noise so self-oscillation can start from silence.
    noise_ = noise_ * 1664525u + 1013904223u;
    in += static_cast<float>(static_cast<int32_t>(noise_)) *
          (1e-5f / 2147483648.0f);
    // Input coupling capacitor; the 4P and SMR4 feedforward has its own
    // (220 nF straight from the DAC), so it takes the raw input.
    in_hp_low_ += in_hp_coeff_ * (in - in_hp_low_);
    const float coupled = in - static_cast<float>(in_hp_low_);
    if (inner_ == 1) return ProcessCore(coupled, in) * level_gain_;
    // The input is the held DAC level, constant over the core samples.
    float y = 0.0f;
    for (int i = 0; i < inner_; ++i) y = Decimate(ProcessCore(coupled, in));
    return y * level_gain_;
  }

  // Two to four independent SMR4 voices, including output stages. Unused lanes never advance state.
  template<int count>
  static void ProcessFour(VoiceFilter* const* f, const float* input, float* output) {
#if defined(_M_X64) || defined(__SSE2__)
    for (int j=0; j<count; ++j) {
      if (f[j]->card_ != CARD_SMR4 || f[j]->inner_ != f[0]->inner_ ||
          f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
          f[j]->core_rate_ != f[0]->core_rate_) {
        for (int k=0; k<count; ++k) output[k]=f[k]->Process(input[k]);
        return;
      }
    }
    auto pack = [&](auto get) {
      return _mm_set_ps(get(*f[count > 3 ? 3 : 0]),get(*f[count > 2 ? 2 : 0]),get(*f[1]),get(*f[0]));
    };
    auto b = [](float x){return _mm_set1_ps(x);};
    auto add = [](__m128 x,__m128 y){return _mm_add_ps(x,y);};
    auto sub = [](__m128 x,__m128 y){return _mm_sub_ps(x,y);};
    auto mul = [](__m128 x,__m128 y){return _mm_mul_ps(x,y);};
    auto div = [](__m128 x,__m128 y){return _mm_div_ps(x,y);};
    auto select = [](__m128 mask,__m128 yes,__m128 no){
      return _mm_or_ps(_mm_and_ps(mask,yes),_mm_andnot_ps(mask,no));
    };
    auto tanh = [&](__m128 x){
      __m128 x2=mul(x,x);
      __m128 n=mul(x,add(b(135135.f),mul(x2,add(b(17325.f),mul(x2,add(b(378.f),x2))))));
      __m128 d=add(b(135135.f),mul(x2,add(b(62370.f),mul(x2,add(b(3150.f),mul(x2,b(28.f)))))));
      __m128 y=div(n,d);
      y=select(_mm_cmpgt_ps(x,b(4.97f)),b(1.f),y);
      return select(_mm_cmplt_ps(x,b(-4.97f)),b(-1.f),y);
    };
    const float S=kThermal2/0.0211f, invS=0.0211f/kThermal2;
    const float Sfb=kThermal2/0.0909f;
    const __m128 wS=mul(pack([](auto& q){return q.w_;}),b(S));
    const __m128 kSfb=mul(pack([](auto& q){return q.k_;}),b(Sfb));
    const __m128 step=b(f[0]->step_), half=b(0.5f*f[0]->step_);
    float raw[4] = {}, coupled[4] = {};
    for(int j=0;j<count;++j) {
      auto& q=*f[j];
      q.noise_=q.noise_*1664525u+1013904223u;
      raw[j]=input[j]+static_cast<float>(static_cast<int32_t>(q.noise_))*(1e-5f/2147483648.0f);
      q.in_hp_low_+=q.in_hp_coeff_*(raw[j]-q.in_hp_low_);
      coupled[j]=raw[j]-static_cast<float>(q.in_hp_low_);
    }
    const __m128 in=_mm_loadu_ps(coupled);
    const __m128 rawInput=_mm_loadu_ps(raw);
    const __m128 ffCoeff=pack([](auto& q){return q.ff_coeff_;});
    __m128 ffLow=pack([](auto& q){return q.ff_low_;});
    const __m128 vcaScale=pack([](auto& q){return q.vca_scale_;});
    const __m128 vcaInv=pack([](auto& q){return q.vca_inv_scale_;});
    const __m128 vcaGain=pack([](auto& q){return q.vca_gain_;});
    const __m128 lpCoeff=pack([](auto& q){return q.out_lp_coeff_;});
    __m128 outLp=pack([](auto& q){return q.out_lp_;});
    const __m128 poleMask=_mm_castsi128_ps(_mm_set_epi32(
        count>3 && f[3]->two_pole_?-1:0,count>2 && f[2]->two_pole_?-1:0,
        f[1]->two_pole_?-1:0,f[0]->two_pole_?-1:0));
    __m128d hpLo=_mm_set_pd(f[1]->out_hp_low_,f[0]->out_hp_low_);
    __m128d hpHi=_mm_set_pd(f[count>3?3:0]->out_hp_low_,f[count>2?2:0]->out_hp_low_);
    const __m128d hpCoeff=_mm_set1_pd(f[0]->out_hp_coeff_);
    __m128 z1[kDecimatorSections],z2[kDecimatorSections];
    if(f[0]->inner_!=1){
      for(int k=0;k<kDecimatorSections;++k){
        z1[k]=pack([&](auto& q){return q.dec_[k].z1;});
        z2[k]=pack([&](auto& q){return q.dec_[k].z2;});
      }
    }
    __m128 y=_mm_setzero_ps();
    __m128 v[4];
    for(int i=0;i<4;++i) v[i]=pack([&](auto& q){return q.v_[i];});
    auto derivative = [&](const __m128* state,__m128 ff,__m128* d){
      __m128 prev=sub(in,mul(kSfb,tanh(div(sub(state[3],mul(b(0.237f),ff)),b(Sfb)))));
      for(int i=0;i<4;++i){
        const __m128 e=mul(sub(prev,state[i]),b(invS)), e2=mul(e,e);
        d[i]=mul(wS,add(tanh(e),div(mul(b(0.02f),e2),add(b(1.f),e2))));
        prev=state[i];
      }
    };
    for(int c=0;c<f[0]->inner_;++c){
      ffLow=add(ffLow,mul(ffCoeff,sub(rawInput,ffLow)));
      const __m128 ff=sub(rawInput,ffLow);
      for(int s=0;s<f[0]->substeps_;++s){
        __m128 sum[4], d[4], mid[4];
        derivative(v, ff, d);
        for (int i = 0; i < 4; ++i) {
          sum[i] = d[i];
          mid[i] = add(v[i], mul(half, d[i]));
        }
        derivative(mid, ff, d);
        for (int i = 0; i < 4; ++i) {
          sum[i] = add(sum[i], mul(b(2.f), d[i]));
          mid[i] = add(v[i], mul(half, d[i]));
        }
        derivative(mid, ff, d);
        for (int i = 0; i < 4; ++i) {
          sum[i] = add(sum[i], mul(b(2.f), d[i]));
          mid[i] = add(v[i], mul(step, d[i]));
        }
        derivative(mid, ff, d);
        for(int i=0;i<4;++i) {
          const auto total = add(sum[i], d[i]);
          v[i]=_mm_min_ps(b(6.5f),_mm_max_ps(b(-6.5f),add(v[i],mul(b(f[0]->step_/6.f),total))));
        }
      }
      const __m128 filtered=select(poleMask,v[1],v[3]);
      const __m128d lo=_mm_cvtps_pd(filtered);
      hpLo=_mm_add_pd(hpLo,_mm_mul_pd(hpCoeff,_mm_sub_pd(lo,hpLo)));
      __m128 hpFloat=_mm_cvtpd_ps(hpLo);
      if constexpr(count>2){
        const __m128d hi=_mm_cvtps_pd(_mm_movehl_ps(filtered,filtered));
        hpHi=_mm_add_pd(hpHi,_mm_mul_pd(hpCoeff,_mm_sub_pd(hi,hpHi)));
        hpFloat=_mm_movelh_ps(hpFloat,_mm_cvtpd_ps(hpHi));
      }
      const __m128 out=sub(filtered,hpFloat);
      const __m128 x=mul(mul(vcaScale,tanh(mul(out,vcaInv))),vcaGain);
      outLp=add(outLp,mul(lpCoeff,sub(x,outLp)));
      y=outLp;
      if(f[0]->inner_!=1){
        for(int k=0;k<kDecimatorSections;++k){
          const auto& d=f[0]->dec_[k];
          const __m128 bx=mul(b(d.b0),y);
          const __m128 next=add(bx,z1[k]);
          z1[k]=add(sub(mul(b(d.b1),y),mul(b(d.a1),next)),z2[k]);
          z2[k]=sub(bx,mul(b(d.a2),next));
          y=next;
        }
      }
    }
    for(int i=0;i<4;++i){
      float lane[4]; _mm_storeu_ps(lane,v[i]);
      for(int j=0;j<count;++j) f[j]->v_[i]=lane[j];
    }
    auto save=[&](auto put,__m128 x){
      float lane[4]; _mm_storeu_ps(lane,x);
      for(int j=0;j<count;++j) put(*f[j],lane[j]);
    };
    save([](auto& q,float x){q.ff_low_=x;},ffLow);
    save([](auto& q,float x){q.out_lp_=x;},outLp);
    double hp[4]={};
    _mm_storeu_pd(hp,hpLo);
    if constexpr(count>2) _mm_storeu_pd(hp+2,hpHi);
    for(int j=0;j<count;++j) f[j]->out_hp_low_=hp[j];
    if(f[0]->inner_!=1){
      for(int k=0;k<kDecimatorSections;++k){
        save([&](auto& q,float x){q.dec_[k].z1=x;},z1[k]);
        save([&](auto& q,float x){q.dec_[k].z2=x;},z2[k]);
      }
    }
    float lane[4]; _mm_storeu_ps(lane,y);
    for(int j=0;j<count;++j) output[j]=lane[j]*f[j]->level_gain_;
#else
    for(int j=0;j<count;++j) output[j]=f[j]->Process(input[j]);
#endif
  }

  // Independent SVF voices, including the decimator and double-precision output coupling.
  template<int count>
  static void ProcessSvfBatch(VoiceFilter* const* f, const float* input, float* output) {
#if defined(_M_X64) || defined(__SSE2__)
    static_assert(count >= 2 && count <= 4);
    for (int j = 0; j < count; ++j) {
      if (f[j]->card_ != CARD_SVF || f[j]->inner_ != f[0]->inner_ ||
          f[j]->core_rate_ != f[0]->core_rate_) {
        for (int k = 0; k < count; ++k) output[k] = f[k]->Process(input[k]);
        return;
      }
    }
    auto pack = [&](auto get) {
      return _mm_set_ps(get(*f[count > 3 ? 3 : 0]), get(*f[count > 2 ? 2 : 0]),
                        get(*f[1]), get(*f[0]));
    };
    auto save = [&](auto put, __m128 value) {
      float a[4];
      _mm_storeu_ps(a, value);
      for (int j = 0; j < count; ++j) put(*f[j], a[j]);
    };
    auto b = [](float x) { return _mm_set1_ps(x); };
    auto select = [](__m128 mask, __m128 yes, __m128 no) {
      return _mm_or_ps(_mm_and_ps(mask, yes), _mm_andnot_ps(mask, no));
    };
    auto clip = [&](auto x, float limit) {
      return select(_mm_cmpgt_ps(x, b(limit)), b(limit),
                    select(_mm_cmplt_ps(x, b(-limit)), b(-limit), x));
    };
    float coupled[4] = {};
    for (int j = 0; j < count; ++j) {
      auto& q = *f[j];
      q.noise_ = q.noise_ * 1664525u + 1013904223u;
      float x = input[j] + static_cast<float>(static_cast<int32_t>(q.noise_)) *
                             (1e-5f / 2147483648.0f);
      q.in_hp_low_ += q.in_hp_coeff_ * (x - q.in_hp_low_);
      coupled[j] = x - static_cast<float>(q.in_hp_low_);
    }
    const __m128 in = _mm_loadu_ps(coupled);
    const __m128 g = pack([](auto& q) { return q.g_; });
    const __m128 dg = _mm_add_ps(pack([](auto& q) { return q.damping_; }), g);
    const __m128 inv = pack([](auto& q) { return q.inv_denom_; });
    const __m128 vca = pack([](auto& q) { return q.vca_gain_; });
    const __m128 lpcoeff = pack([](auto& q) { return q.out_lp_coeff_; });
    const __m128 bpMask = _mm_castsi128_ps(_mm_set_epi32(
        count > 3 && f[3]->mode_ == 1 ? -1 : 0, count > 2 && f[2]->mode_ == 1 ? -1 : 0,
        f[1]->mode_ == 1 ? -1 : 0, f[0]->mode_ == 1 ? -1 : 0));
    const __m128 hpMask = _mm_castsi128_ps(_mm_set_epi32(
        count > 3 && f[3]->mode_ == 2 ? -1 : 0, count > 2 && f[2]->mode_ == 2 ? -1 : 0,
        f[1]->mode_ == 2 ? -1 : 0, f[0]->mode_ == 2 ? -1 : 0));
    __m128 s1 = pack([](auto& q) { return q.s1_; });
    __m128 s2 = pack([](auto& q) { return q.s2_; });
    __m128 outlp = pack([](auto& q) { return q.out_lp_; });
    __m128d hpLo = _mm_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_);
    __m128d hpHi = _mm_set_pd(f[count > 3 ? 3 : 0]->out_hp_low_,
                              f[count > 2 ? 2 : 0]->out_hp_low_);
    const __m128d hpCoeff = _mm_set1_pd(f[0]->out_hp_coeff_);
    __m128 z1[kDecimatorSections], z2[kDecimatorSections];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        z1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
        z2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
      }
    }
    __m128 y = _mm_setzero_ps();
    for (int c = 0; c < f[0]->inner_; ++c) {
      const __m128 hp = _mm_mul_ps(_mm_sub_ps(_mm_sub_ps(in, _mm_mul_ps(dg, s1)), s2), inv);
      const __m128 ghp = _mm_mul_ps(g, hp);
      const __m128 bp = _mm_add_ps(ghp, s1);
      s1 = _mm_add_ps(ghp, bp);
      // The scalar Zener path is cheap and infrequent; preserve it exactly.
      if (f[0]->pair_law_) {
        float z[4];
        _mm_storeu_ps(z, s1);
        for (int j = 0; j < count; ++j) z[j] = PairLimit(f[0]->pair_inv_svf_, z[j]);
        s1 = _mm_loadu_ps(z);
      } else if (_mm_movemask_ps(_mm_cmpgt_ps(_mm_andnot_ps(b(-0.0f), s1), b(3.6f)))) {
        float z[4];
        _mm_storeu_ps(z, s1);
        for (int j = 0; j < count; ++j) z[j] = ZenerClamp(z[j], 3.6f, 0.7f);
        s1 = _mm_loadu_ps(z);
      }
      const __m128 gbp = _mm_mul_ps(g, bp);
      const __m128 lp = _mm_add_ps(gbp, s2);
      s2 = clip(_mm_add_ps(gbp, lp), 6.5f);
      // Inverting integrators and final inverting VCA: BP is reversed
      // relative to the mathematical state-variable BP. LP/HP are unchanged.
      const __m128 filtered = select(hpMask, hp, select(bpMask, _mm_xor_ps(bp, b(-0.0f)), lp));
      const __m128d lo = _mm_cvtps_pd(filtered);
      hpLo = _mm_add_pd(hpLo, _mm_mul_pd(hpCoeff, _mm_sub_pd(lo, hpLo)));
      __m128 hpFloat = _mm_cvtpd_ps(hpLo);
      if constexpr (count > 2) {
        const __m128d hi = _mm_cvtps_pd(_mm_movehl_ps(filtered, filtered));
        hpHi = _mm_add_pd(hpHi, _mm_mul_pd(hpCoeff, _mm_sub_pd(hi, hpHi)));
        hpFloat = _mm_movelh_ps(hpFloat, _mm_cvtpd_ps(hpHi));
      }
      const __m128 x = _mm_mul_ps(_mm_sub_ps(filtered, hpFloat), vca);
      outlp = _mm_add_ps(outlp, _mm_mul_ps(lpcoeff, _mm_sub_ps(x, outlp)));
      y = clip(outlp, kSvfOutputRail);
      if (f[0]->inner_ != 1) {
        for (int k = 0; k < kDecimatorSections; ++k) {
          const auto& d = f[0]->dec_[k];
          const __m128 bx = _mm_mul_ps(b(d.b0), y);
          const __m128 next = _mm_add_ps(bx, z1[k]);
          z1[k] = _mm_add_ps(_mm_sub_ps(_mm_mul_ps(b(d.b1), y),
                                        _mm_mul_ps(b(d.a1), next)), z2[k]);
          z2[k] = _mm_sub_ps(bx, _mm_mul_ps(b(d.a2), next));
          y = next;
        }
      }
    }
    save([](auto& q, float x) { q.s1_ = x; }, s1);
    save([](auto& q, float x) { q.s2_ = x; }, s2);
    save([](auto& q, float x) { q.out_lp_ = x; }, outlp);
    double hp[4] = {};
    _mm_storeu_pd(hp, hpLo);
    if constexpr (count > 2) _mm_storeu_pd(hp + 2, hpHi);
    for (int j = 0; j < count; ++j) f[j]->out_hp_low_ = hp[j];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        save([&](auto& q, float x) { q.dec_[k].z1 = x; }, z1[k]);
        save([&](auto& q, float x) { q.dec_[k].z2 = x; }, z2[k]);
      }
    }
    float lane[4];
    _mm_storeu_ps(lane, y);
    for (int j = 0; j < count; ++j) output[j] = lane[j] * f[j]->level_gain_;
#else
    for (int j = 0; j < count; ++j) output[j] = f[j]->Process(input[j]);
#endif
  }

  // The plain 4P loop admits exact independent-voice SIMD. Other flavours
  // and routing modes keep their original scalar circuitry.
  bool Plain4PBatchEligible() const {
    // Extras select the distinct Shruthi 4PM circuit (input mixer, feedback,
    // switched first-cell capacitor and pole-mix resistors), so it must stay
    // on the scalar path. The Ambika 4P AVX2 path remains sample-exact.
    return card_ == CARD_4P && !extras_;
  }
  bool MissionBatchEligible() const {
    // CANDIDATE filter-4pm-exact: only the capacitance-weighted cell 1
    // (AMBIKA_4PM_EXACT_CJ > 0, study) stays on the scalar path; the section
    // 13 exact law runs in the AVX2 batch (filter-4pm-exact3).
    return Mission4PM() && !exact_cap_;
  }
  int MissionFlavour() const { return flavour_; }
  // Batched voices must share one core rate (Liquid/Wobbly may run at 1.5x).
  double MissionCoreRate() const { return core_rate_; }
  int MissionPoleMixMode() const { return pole_mix_; }
  template<int Count = 6>
  static bool Process4PSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                           float (*zener)(float, float, float));
  template<int Count = 6>
  static bool ProcessMissionSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                                   float (*zener)(float, float, float));
  template<int Count = 6>
  static bool ProcessSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold);
  template<int Count = 6>
  static bool ProcessSvfSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                            float (*zener)(float, float, float));
  // True when the VCA is shut and settled and the output has died away:
  // Process() would hand back (next to) exact silence. The caller may then
  // skip Process() and keep the state as it is (see AnalogVoice::Process).
  bool Silent() const {
    const float kQuiet = 1e-9f;
    if (vca_level_ != 0.0f || vca_gain_ != 0.0f) return false;
    if (std::fabs(out_lp_) > kQuiet) return false;
    for (int i = 0; i < kDecimatorSections; ++i) {
      if (std::fabs(dec_[i].z1) > kQuiet || std::fabs(dec_[i].z2) > kQuiet) return false;
    }
    return true;
  }

  // Cutoff after smoothing, hertz (before the solver ceiling).
  float cutoff_hz() const { return hz_; }

  // Rate at which the nonlinear cores run, hertz.
  double core_rate() const { return core_rate_; }

  static constexpr double kCoreRate = 313600.0;   // 8 x 39.2 kHz

 private:
  // exact: CANDIDATE filter-4pm-exact3 section 13 law (AMBIKA_4PM_EXACT);
  // a separate instantiation so the default path compiles as before.
  template<bool fast_first, bool wobble, int Count, bool fast_decay = false, bool exact = false>
  static bool ProcessMissionSixImpl(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold, float (*zener)(float, float, float));
#if defined(AMBIKA_MIXED_MISSION_BATCH)
  // One batch whose lanes may differ in pole mix and flavour (same time
  // step). Each lane performs exactly the operations of its own specialised
  // ProcessMissionSixImpl form. ZenerClamp only.
  template<int Count, bool exact = false>
  static bool ProcessMissionMixedImpl(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold);
#endif

  // One core sample, volts in, volts out (after the VCA).
  float ProcessCore(float in, float raw) {
    if (card_ == CARD_SVF) {
      // V2164 cell (linear in the signal), then the output op-amp's rail.
      // Output coupling capacitor, then the V2164 cell (linear in the
      // signal), the op-amp's feedback capacitor and its rail.
      return HardClip(OutputLowPass(OutputHighPass(ProcessSvf(in)) * vca_gain_),
                      kSvfOutputRail);
    }
    // The loudness feedforward is AC coupled (220 nF), so it fades out below
    // its corner (its own 220 nF, from the DAC before the input coupling).
    if (exact_4pm_ && Mission4PM() && FourPmExactOsc()) {
      // Shruthi OSC: 0/5 V PWM, not the Ambika DAC; init-patch balance and
      // the fitted residual (section 13).
      const float g = FourPmExactInputGain();
      in *= g;
      raw *= g;
    }
    const float mission_input = Mission4PM() ? MissionMixer(in) : in;
    // On the Ambika the compensation branch is fed from OSC before its input
    // amplifier. The 4PM schematic takes its branch from MIX, after IC1A.
    const float ff_source = Mission4PM() ? mission_input : raw;
    ff_low_ += ff_coeff_ * (ff_source - ff_low_);
    const float ff = ff_source - ff_low_;
    const float out = OutputHighPass(card_ == CARD_4P ? Process4P(mission_input, ff)
                                                      : ProcessSmr4(in, ff));
    // LM13700 VCA: tanh at its input divider, linear in its bias current.
    // Then the output op-amp's feedback capacitor.
    float vca_x = out * vca_inv_scale_;
    float vca_t;
    if (exact_4pm_ && Mission4PM() && FourPmExactVcaOfs() != 0.0f) {
      const float d = FourPmExactVcaOfs();
      vca_t = FastTanh(vca_x + d) - FastTanh(d);
    } else {
      vca_t = FastTanh(vca_x);
    }
    const float vca_out = vca_scale_ * vca_t * vca_gain_;
    return OutputLowPass(Mission4PM() ? HardClip(vca_out, 3.5f) : vca_out);
  }

  // J4.1 OSC -> C28/R20 100k -> IC1A R19 33k // C16 100p.
  float MissionMixer(float in) {
    const float target = -0.33f * in;
    mission_mix_low_ += out_lp_coeff_ * (target - mission_mix_low_);
    return HardClip(mission_mix_low_, 3.5f);
  }
  float OutputHighPass(float x) {
    out_hp_low_ += out_hp_coeff_ * (x - out_hp_low_);
    return x - static_cast<float>(out_hp_low_);
  }
  float OutputLowPass(float x) {
    out_lp_ += out_lp_coeff_ * (x - out_lp_);
    return out_lp_;
  }

  // 8th-order Butterworth low-pass at 24 kHz on the core rate: -0.2 dB at
  // 20 kHz, -62 dB at 58.4 kHz (the lowest frequency that folds below 20 kHz
  // at 78.4 kHz). Four direct-form II transposed biquads.
  static constexpr int kDecimatorSections = 4;
  void ConfigureInternalRate() {
    // The 4PM limiter and its low-threshold diode flavour need 1.5x to 2x
    // the Ambika core rate (MissionRateFactor) to keep the nonlinear
    // spectrum within the measured 16x reference. This affects only the
    // optional 4PM path.
    rate_factor_ = CurrentRateFactor();
    const double target_rate = kCoreRate * rate_factor_;
    inner_ = static_cast<int>(std::ceil(target_rate / sample_rate_ - 1e-9));
    if (inner_ < 1) inner_ = 1;
    core_rate_ = sample_rate_ * inner_;
    substeps_ = static_cast<int>(
        std::ceil(sample_rate_ * requested_substeps_ / core_rate_ - 1e-9));
    if (substeps_ < 1) substeps_ = 1;
    if (Mission4PM() && substeps_ < 2) substeps_ = 2;
    step_ = 1.0f / (static_cast<float>(core_rate_) * substeps_);
    DesignDecimator();
    BuildPairLaw();
  }

  double CurrentRateFactor() const { return Mission4PM() ? MissionRateFactor() : 1.0; }
 public:
  // Core rate of the 4PM path, in units of kCoreRate. Liquid and Wobbly may
  // run at 1.5x (cpu-phase6, 2026-12-06, docs/filters/CPU_PHASE6_MISSION_RATE_20261206.md):
  // against the 2x default the parity sweep (self-oscillation at cutoff
  // 20-127, saws at notes 36/60, cutoff 30-120, resonance 0/40/63) moves
  // pitch by at most 1.4 cents and level by at most 0.27 dB, for a quarter
  // less Mission work per sample. MS and Whacky (overdriven loop: up to 316
  // cents and new tones at 1.5x), the phaser mixes, and the pure HP2/HP3
  // mixes (up to 4 dB more fundamental leak at cutoff 120) stay at 2x.
  // SetMissionRateCut(false) keeps 2x everywhere: the engine does that while
  // any 4PM card needs 2x, so all Mission voices share one rate and one AVX2
  // batch. Build with AMBIKA_MISSION_RATE_CUT=0 to never cut.
  static bool MissionCutEligible(int flavour, int pole_mix) {
#if defined(AMBIKA_MISSION_RATE_CUT) && AMBIKA_MISSION_RATE_CUT == 0
    (void)flavour; (void)pole_mix;
    return false;
#else
    if (flavour != FLAVOUR_LIQUID && flavour != FLAVOUR_WOBBLY) return false;
    return pole_mix != PM_PHASER && pole_mix != PM_PHASER_LP1 &&
           pole_mix != PM_HP2 && pole_mix != PM_HP3;
#endif
  }
  void SetMissionRateCut(bool on) {
    if (on == rate_cut_allowed_) return;
    rate_cut_allowed_ = on;
    if (CurrentRateFactor() != rate_factor_) ConfigureInternalRate();
  }

 private:
  double MissionRateFactor() const {
#if defined(AMBIKA_MISSION_RATE_STUDY)
    // Study builds only (docs/filters/tools/mission_rate_sweep.py): env
    // MISSION_RATE sets the factor of every Liquid/MS/Wobbly non-phaser mix.
    static const char* env = std::getenv("MISSION_RATE");
    if (flavour_ == FLAVOUR_WHACKY || pole_mix_ == PM_PHASER || pole_mix_ == PM_PHASER_LP1) return 2.0;
    return env ? std::atof(env) : 2.0;
#else
    return rate_cut_allowed_ && MissionCutEligible(flavour_, pole_mix_) ? 1.5 : 2.0;
#endif
  }

  // Backward-Euler step of the pair current on a 220 pF capacitor:
  // y + kappa * I(y) = x, tabulated on x = m / 256 V.
  static void BuildPairInverse(float* t, double kappa) {
    int k = 0;
    auto big_x = [&](int j) { return j / 256.0 + kappa * kPairLawIv[j]; };
    for (int m = 0; m < kPairInvSize; ++m) {
      const double x = m / 256.0;
      while (k + 1 < kPairLawIvSize - 1 && big_x(k + 1) < x) ++k;
      const double x0 = big_x(k), x1 = big_x(k + 1);
      double y;
      if (x >= x1) y = (k + 1) / 256.0;
      else y = (k + (x - x0) / (x1 - x0)) / 256.0;
      t[m] = static_cast<float>(y);
    }
  }
  // Shared by every filter; built once per kappa (core rate / substeps).
  static const float* PairInverse(double kappa) {
    struct Slot { double kappa; float t[kPairInvSize]; };
    static Slot slots[32];
    static int used = 0;
    static std::mutex lock;
    std::lock_guard<std::mutex> guard(lock);
    for (int i = 0; i < used; ++i) {
      if (slots[i].kappa == kappa) return slots[i].t;
    }
    if (used == 32) return nullptr;   // never expected; falls back to the clamp
    Slot& s = slots[used];
    s.kappa = kappa;
    BuildPairInverse(s.t, kappa);
    ++used;
    return s.t;
  }
  // Implicit step of the fitted pair current on C22: y + kappa I(y) = x,
  // x = m / 256 V. Built by sweeping the reverse junction voltage.
  static void BuildFitInverse(float* t, double kappa, double vz_shift, double tb = kFit4pmTb,
                              double i1 = 0.0, double m_soft = 4.0, double g_leak = 0.0) {
    const double vt = 0.02585, nf = 1.10, isf = 85.8e-12;
    const double kFit4pmTb = tb;  // shadows the fit constant (exact candidate)
    const double a = 0.02 / (kFit4pmTvj * std::exp(-kFit4pmTb / kFit4pmTvj));
    const double rs = (2.4 - kFit4pmTvj) / 0.02;
    const int n = 65536;
    std::vector<double> xs(n + 1), ys(n + 1);
    for (int j = 0; j <= n; ++j) {
      const double vr = 4.0 * j / n;
      const double i = (vr > 1e-3 ? a * vr * std::exp(-kFit4pmTb / vr) : 0.0) +
                       (i1 > 0.0 && vr > 0.0 ? i1 * std::pow(vr, m_soft) : 0.0);
      // As loop4pm.cc: the VZ shift adds to the terminal voltage at any
      // current; below it the pair carries no current (y = x).
      const double y = vr + (j > 0 ? vz_shift : 0.0) +
                       rs * i + nf * vt * std::log1p(i / isf);
      // g_leak: linear conductance in parallel with C22 (exact mode, _GLEAK).
      ys[j] = y; xs[j] = y + kappa * (i + g_leak * y);
    }
    int k = 0;
    for (int m = 0; m < kPairInvSize; ++m) {
      const double x = m / 256.0;
      while (k + 1 < n && xs[k + 1] < x) ++k;
      double y;
      if (x <= xs[0]) y = x / (1.0 + kappa * g_leak);
      else if (x >= xs[k + 1]) y = ys[k + 1];
      else y = ys[k] + (x - xs[k]) / (xs[k + 1] - xs[k]) * (ys[k + 1] - ys[k]);
      t[m] = static_cast<float>(y);
    }
  }
  static const float* FitInverse(double kappa, double vz_shift, double tb = kFit4pmTb,
                                 double i1 = 0.0, double m_soft = 4.0, double g_leak = 0.0) {
    struct Slot { double kappa, shift, tb, i1, m, g; float t[kPairInvSize]; };
    static Slot slots[160];
    static int used = 0;
    static std::mutex lock;
    std::lock_guard<std::mutex> guard(lock);
    for (int i = 0; i < used; ++i)
      if (slots[i].kappa == kappa && slots[i].shift == vz_shift && slots[i].tb == tb &&
          slots[i].i1 == i1 && slots[i].m == m_soft && slots[i].g == g_leak) return slots[i].t;
    if (used == 160) return nullptr;
    Slot& s = slots[used];
    s.kappa = kappa; s.shift = vz_shift; s.tb = tb; s.i1 = i1; s.m = m_soft; s.g = g_leak;
    BuildFitInverse(s.t, kappa, vz_shift, tb, i1, m_soft, g_leak);
    ++used;
    return s.t;
  }
  // Fitted pair: separate tables for the two polarities (VZ mismatch).
  // Exact candidate: pair capacitance (F) against the voltage across the
  // pair, 1/256 V steps over 0..12 V, one table per polarity (VZ mismatch).
  struct ExactCap { float c[kPairInvSize]; float cmin, cmax; };
  static ExactCap BuildExactCap(double vz_shift, double i1) {
    const double vt = 0.02585, nf = 1.10, isf = 85.8e-12, tt = 50.1e-9;
    const double tb = FourPmExactTb(), cj = FourPmExactCj();
    const double a = 0.02 / (kFit4pmTvj * std::exp(-tb / kFit4pmTvj));
    const double rs = (2.4 - kFit4pmTvj) / 0.02;
    auto jc = [cj](double v) {  // v > 0 reverse, v < 0 forward (SPICE FC 0.5)
      const double vj = 0.75, m = 0.33;
      if (v >= 0) return cj * std::pow(1 + v / vj, -m);
      const double vf = -v, fc = 0.5;
      if (vf < fc * vj) return cj * std::pow(1 - vf / vj, -m);
      return cj / std::pow(1 - fc, 1 + m) * (1 - fc * (1 + m) + m * vf / vj);
    };
    const int n = 65536;
    std::vector<double> ys(n + 1), cs(n + 1);
    for (int j = 0; j <= n; ++j) {
      const double vr = 4.0 * j / n;
      const double i = (vr > 1e-3 ? a * vr * std::exp(-tb / vr) : 0.0) +
                       (i1 > 0.0 ? i1 * std::pow(vr, FourPmExactM()) : 0.0);
      const double vf = nf * vt * std::log1p(i / isf);
      ys[j] = vr + (j > 0 ? vz_shift : 0.0) + rs * i + vf;
      const double cr = jc(vr), cf = jc(-vf) + tt * (i + isf) / (nf * vt);
      cs[j] = cr * cf / (cr + cf);
    }
    ExactCap e; e.cmin = 1e9f; e.cmax = 0.0f;
    int k = 0;
    for (int m = 0; m < kPairInvSize; ++m) {
      const double y = m / 256.0;
      while (k + 1 < n && ys[k + 1] < y) ++k;
      double c;
      if (y <= ys[0]) c = cs[0];
      else if (y >= ys[k + 1]) c = cs[k + 1];
      else c = cs[k] + (y - ys[k]) / (ys[k + 1] - ys[k]) * (cs[k + 1] - cs[k]);
      e.c[m] = static_cast<float>(c);
      if (y <= 3.5) { e.cmin = std::min(e.cmin, e.c[m]); e.cmax = std::max(e.cmax, e.c[m]); }
    }
    return e;
  }
  static const ExactCap& ExactCapTable(bool negative) {
    static const ExactCap pos = BuildExactCap(0.0, FourPmExactI1()),
                          neg = BuildExactCap(FourPmExactDv(), FourPmExactI1() * FourPmExactAsym());
    return negative ? neg : pos;
  }
  // Total cell-1 capacitance (C22 + pair) at voltage v.
  static float ExactCTotal(float v) {
    const ExactCap& e = ExactCapTable(v < 0.0f);
    float pos = std::fabs(v) * 256.0f;
    if (pos >= kPairInvSize - 1) return 220e-12f + e.c[kPairInvSize - 1];
    const int i = static_cast<int>(pos);
    const float f = pos - static_cast<float>(i);
    return 220e-12f + e.c[i] + f * (e.c[i + 1] - e.c[i]);
  }
  // Implicit pair step with the leakage taken against C22 + Cpair (bins in
  // total capacitance, linear interpolation between neighbouring tables).
  float ExactLimit(float x, float c_total) const {
    float pos = (c_total - exact_c_lo_) * exact_c_inv_step_;
    pos = pos < 0.0f ? 0.0f : (pos > kExactBins - 1.001f ? kExactBins - 1.001f : pos);
    const int i = static_cast<int>(pos);
    const float f = pos - static_cast<float>(i);
    const float* const* t = x >= 0.0f ? exact_inv_pos_ : exact_inv_neg_;
    const float y0 = PairLimit(t[i], x), y1 = PairLimit(t[i + 1], x);
    return y0 + f * (y1 - y0);
  }
  float FitLimit(float x) const {
    return x >= 0.0f ? PairLimit(fit_inv_pos_, x) : PairLimit(fit_inv_neg_, x);
  }
  // Loop gain as the Shruthi 4PM firmware drives it (fit candidate only).
  float LoopGain4P() const {
    if (!Mission4PM()) return k_;
    if (exact_4pm_) {
      const float ks = FourPmExactKScale();
      if (Overdrive4PM()) return ks * FourPoleMissionLoopGain(reso_);
      return ks * 16.0f * static_cast<float>(FourPmFirmwareResonanceCode(reso_)) / 255.0f;
    }
    if (fit_4pm_) {
      if (Overdrive4PM()) return kFit4pmKScale * FourPoleMissionLoopGain(reso_);
      return kFit4pmKScale * 16.0f *
             static_cast<float>(FourPmFirmwareResonanceCode(reso_)) / 255.0f;
    }
    if (firmware_4pm_ && !Overdrive4PM())
      return 16.0f * static_cast<float>(FourPmFirmwareResonanceCode(reso_)) / 255.0f;
    return k_;
  }
  bool Overdrive4PM() const {
    return flavour_ == FLAVOUR_MS || flavour_ == FLAVOUR_WHACKY;
  }
  void BuildPairLaw() {
    exact_4pm_ = false;
    exact_cap_ = false;
    fit_4pm_ = false;
    // Only direct research callers can select Mission. Ordinary Ambika
    // voice construction must not build any Shruthi calibration tables.
    if (Mission4PM()) {
      if (FourPmExactEnabled() && !(FourPmExactCj() > 0.0)) {
        // Section 13 default: no pair capacitance, one table per polarity.
        const double kappa = static_cast<double>(step_) / 220e-12;
        exact_inv_pos_[0] = FitInverse(kappa, 0.0, FourPmExactTb(), FourPmExactI1(), FourPmExactM(),
                                       FourPmExactGLeak());
        exact_inv_neg_[0] = FitInverse(kappa, FourPmExactDv(), FourPmExactTb(),
                                       FourPmExactI1() * FourPmExactAsym(), FourPmExactMNeg(),
                                       FourPmExactGLeak());
        exact_4pm_ = exact_inv_pos_[0] && exact_inv_neg_[0];
      } else if (FourPmExactEnabled()) {
        exact_cap_ = true;
        const ExactCap& p = ExactCapTable(false);
        const ExactCap& n = ExactCapTable(true);
        const float lo = 220e-12f + std::min(p.cmin, n.cmin);
        const float hi = 220e-12f + std::max(p.cmax, n.cmax);
        exact_c_lo_ = lo;
        exact_c_inv_step_ = (kExactBins - 1) / std::max(hi - lo, 1e-15f);
        bool ok = true;
        for (int b = 0; b < kExactBins; ++b) {
          const double c = lo + (hi - lo) * b / (kExactBins - 1);
          const double kappa = static_cast<double>(step_) / c;
          exact_inv_pos_[b] = FitInverse(kappa, 0.0, FourPmExactTb(), FourPmExactI1(), FourPmExactM(),
                                         FourPmExactGLeak());
          exact_inv_neg_[b] = FitInverse(kappa, FourPmExactDv(), FourPmExactTb(),
                                         FourPmExactI1() * FourPmExactAsym(), FourPmExactM(),
                                         FourPmExactGLeak());
          ok = ok && exact_inv_pos_[b] && exact_inv_neg_[b];
        }
        exact_4pm_ = ok;
      }
      fit_inv_pos_ = FitInverse(static_cast<double>(step_) / 220e-12, 0.0);
      fit_inv_neg_ = FitInverse(static_cast<double>(step_) / 220e-12, kFit4pmDv);
      fit_4pm_ = FourPmFitEnabled() && fit_inv_pos_ && fit_inv_neg_;
    }
    pair_inv_svf_ = PairInverse((1.0 / core_rate_) / 220e-12);
    pair_inv_4p_ = PairInverse(static_cast<double>(step_) / 220e-12);
    pair_law_ = PairLawEnabled() && pair_inv_svf_ && pair_inv_4p_;
    pair_law_4p_ = pair_law_ && PairLaw4PEnabled();
  }
  static float PairLimit(const float* t, float x) {
    const float a = std::fabs(x) * 256.0f;
    float y;
    if (!(a < static_cast<float>(kPairInvSize - 1))) {
      y = a == a ? t[kPairInvSize - 1] : 0.0f;
    } else {
      const int i = static_cast<int>(a);
      y = t[i] + (a - static_cast<float>(i)) * (t[i + 1] - t[i]);
    }
    return std::copysign(y, x);
  }

  void DesignDecimator() {
    static const double kQ[kDecimatorSections] = {
      0.50979558, 0.60134489, 0.89997622, 2.56291545 };
    const double w = 2.0 * kPi * 24000.0 / core_rate_;
    const double c = std::cos(w), s = std::sin(w);
    for (int i = 0; i < kDecimatorSections; ++i) {
      const double alpha = s / (2.0 * kQ[i]);
      const double a0 = 1.0 + alpha;
      Biquad& b = dec_[i];
      b.b0 = static_cast<float>((1.0 - c) * 0.5 / a0);
      b.b1 = static_cast<float>((1.0 - c) / a0);
      b.b2 = b.b0;
      b.a1 = static_cast<float>(-2.0 * c / a0);
      b.a2 = static_cast<float>((1.0 - alpha) / a0);
      b.z1 = b.z2 = 0.0f;
    }
  }
  float Decimate(float x) {
    for (int i = 0; i < kDecimatorSections; ++i) {
      Biquad& b = dec_[i];
      const float y = b.b0 * x + b.z1;
      b.z1 = b.b1 * x - b.a1 * y + b.z2;
      b.z2 = b.b2 * x - b.a2 * y;
      x = y;
    }
    return x;
  }

  bool FourPoleExtrasEnabled() const { return extras_; }
  bool Mission4PM() const { return card_ == CARD_4P && extras_; }
  bool TunedWhistleEnabled() const { return tuned_whistle_; }

  // 4-Pole Mission: whether cell 1 is in the loop for a pole mix.
  static bool FirstCellInLoop(PoleMixMode pm) {
    static const bool first_on[PM_COUNT] = {
      true, false, true, false, false, false, false, true, true,
      false, false, true, true, true, true };
    return first_on[pm];
  }
  // The loop the whistle table was measured on: every stage in it, and on
  // the 4P the Zener limiter with no cutoff modulation.
  bool PlainLoop() const {
    // The tuning table was measured on the Ambika 4P path. No corresponding
    // 4PM calibration exists, and its switched cell changes the loop poles.
    return !Mission4PM();
  }

  void ClearState() {
    for (int i = 0; i < 4; ++i) v_[i] = 0.0f;
    s1_ = s2_ = 0.0f;
    ff_low_ = sfm_low_ = 0.0f;
    in_hp_low_ = out_hp_low_ = 0.0;
    out_lp_ = mission_mix_low_ = 0.0f;
    for (int i = 0; i < kDecimatorSections; ++i) dec_[i].z1 = dec_[i].z2 = 0.0f;
  }

  // The smoothed VCA quantity: decades of attenuation on the SVF card (its
  // RC sits on a decibel-linear control pin), plain level on the others.
  float VcaTarget(float level) const {
    if (firmware_4pm_ && Mission4PM() && Overdrive4PM()) return FourPmOverdriveVca(level);
    return card_ == CARD_SVF ? SvfVcaAttenuation(level) : level;
  }
  void UpdateVcaGain() {
    if (card_ == CARD_SVF) {
      // Level 0 leaves a real cell at about -93 dB, under its own noise;
      // here it is shut, so a silent voice is exactly silent.
      vca_gain_ = vca_ >= kSvfVcaShut ? 0.0f : std::exp(-2.3025851f * vca_);
    } else {
      // 4PM: R11/R12 = 10k/1k, Iabc = 5V*r/18k - 5V/1M (R9).
      const float full_gain = Mission4PM() ? 16.0f : ConstantsFor(card_).vca_gain;
      vca_gain_ = full_gain * (Mission4PM() ? (vca_ > 0.018f ? vca_ - 0.018f : 0.0f) : vca_);
    }
  }

  // One-pole step towards the target; lands exactly on it when close, so a
  // settled control costs nothing and never decays into denormals.
  static bool Slew(float* value, float target, float coeff, float snap) {
    if (*value == target) return false;
    const float error = target - *value;
    *value = std::fabs(error) < snap ? target : *value + coeff * error;
    return true;
  }

  void UpdateSmoothing() {
    const CardConstants& c = ConstantsFor(card_);
    cutoff_coeff_ = OnePole(c.cutoff_corner_hz);
    reso_coeff_ = OnePole(c.reso_corner_hz);
    vca_coeff_ = OnePole(c.vca_corner_hz);
    const float ff_hz = Mission4PM() ? 7.1627f : c.feedforward_hz;
    const float input_hp_hz = Mission4PM() ? 0.33863f : c.input_hp_hz;
    const float output_hp_hz = Mission4PM() ? 3.078f : c.output_hp_hz;
    const float output_vca_scale = Mission4PM() ? 0.572f : c.vca_scale;
    ff_coeff_ = static_cast<float>(
        1.0 - std::exp(-2.0 * kPi * ff_hz / core_rate_));
    sfm_step_coeff_ = static_cast<float>(
        1.0 - std::exp(-2.0 * kPi * 159.0 * step_));
    in_hp_coeff_ = 1.0 - std::exp(-2.0 * kPi * input_hp_hz / sample_rate_);
    out_hp_coeff_ = 1.0 - std::exp(-2.0 * kPi * output_hp_hz / core_rate_);
    out_lp_coeff_ = static_cast<float>(
        1.0 - std::exp(-2.0 * kPi * c.output_lp_hz / core_rate_));
    vca_scale_ = output_vca_scale;
    vca_inv_scale_ = output_vca_scale > 0.0f ? 1.0f / output_vca_scale : 0.0f;
  }
  float OnePole(float hz) const {
    return static_cast<float>(1.0 - std::exp(-2.0 * kPi * hz / control_rate_));
  }

  // Level match (see SetLevelMatch): dB at full strength for each card,
  // pole mix and flavour. Each brings the self-oscillation (mean RMS of notes
  // 36 to 84, resonance 63) to the SVF's, capped so no note's peak passes
  // 0.45 of full scale. Where the cap bites (the high-pass, notch and phaser
  // mixes, several ms and whacky ones) the whistle stays below the SVF.
  float LevelMatchDb() const {
    static const float k4P[PM_COUNT][FLAVOUR_COUNT] = {
      // liquid, ms, wobbly, whacky
      { 7.3f, 20.2f, 9.8f, 20.2f },   // 0
      { 17.5f, 17.5f, 17.5f, 17.5f },   // 1
      { 2.1f, 16.9f, 4.6f, 17.0f },   // 2
      { 11.5f, 11.5f, 11.5f, 11.5f },   // 3
      { 8.5f, 8.5f, 8.5f, 8.5f },   // 4
      { 9.0f, 9.0f, 9.0f, 9.0f },   // 5
      { 10.1f, 10.1f, 10.1f, 10.1f },   // 6
      { 2.0f, 18.3f, 4.8f, 18.4f },   // 7
      { 7.0f, 24.1f, 9.6f, 23.5f },   // 8
      { 9.5f, 9.5f, 9.5f, 9.5f },   // 9
      { 10.8f, 10.8f, 10.8f, 10.8f },   // 10
      { 4.2f, 19.1f, 5.4f, 17.5f },   // 11
      { 6.4f, 19.1f, 8.5f, 16.2f },   // 12
      { 16.2f, 19.1f, 17.2f, 19.1f },   // 13
      { 2.5f, 18.9f, 4.2f, 16.2f },   // 14
    };
    switch (card_) {
      case CARD_4P:
        return Mission4PM() ? 0.0f
                            : (FourPoleExtrasEnabled() ? k4P[pole_mix_][flavour_]
                                                       : k4P[PM_LP4][FLAVOUR_LIQUID]);
      case CARD_SMR4: return two_pole_ ? 10.1f : 14.0f;
      default: return 0.0f;
    }
  }

  // Bounded signed SMR4 gain, fitted to a common low-pass level target.
  float Smr4LevelCorrectionDb() const {
    // Empirical bounded gain fit to matched notes, not hardware calibration.
    // Interpolate actual smoothed control CVs; independent of UI parameter values.
    constexpr float c[] = {0.f,40.f,88.f,136.f,184.f,232.f,255.f};
    constexpr float r[] = {0.f,64.f,128.f,160.f,192.f,224.f,252.f};
    constexpr float db[2][7][7] = {
{
  { 0.00f, 2.02f, 1.52f, -0.36f, -1.29f, -1.34f, -1.37f },
  { 0.00f, 4.00f, 4.00f, 3.04f, 2.12f, 1.70f, 1.54f },
  { 0.00f, 4.00f, 4.00f, 4.00f, 4.00f, 3.05f, 2.62f },
  { 0.00f, 3.02f, 2.35f, 3.36f, 4.00f, 2.04f, 1.33f },
  { 0.00f, 1.72f, 4.00f, 4.00f, 4.00f, 4.00f, 4.00f },
  { 0.00f, 3.17f, 4.00f, 4.00f, 4.00f, 4.00f, 4.00f },
  { 0.00f, 2.63f, 4.00f, 4.00f, 4.00f, 4.00f, 4.00f },
},
{
  { 0.00f, -4.07f, -4.30f, -3.43f, -1.58f, -1.48f, -1.41f },
  { 0.00f, -0.98f, -1.61f, -0.31f, 1.57f, 1.44f, 1.45f },
  { 0.00f, -1.86f, -2.69f, -0.11f, 2.50f, 2.50f, 2.50f },
  { 0.00f, -4.14f, -5.09f, -1.42f, 2.50f, 1.52f, 1.18f },
  { 0.00f, -5.54f, -2.53f, -0.14f, 2.50f, 2.50f, 2.50f },
  { 0.00f, -3.48f, -1.69f, 0.29f, 2.50f, 2.50f, 2.50f },
  { 0.00f, -3.66f, -1.94f, -0.30f, 1.48f, 2.14f, 2.50f },
},
    };
    const float x = cutoff_ < 0.f ? 0.f : cutoff_ > 255.f ? 255.f : cutoff_;
    const float y0 = reso_ * 255.f;
    const float y = y0 < 0.f ? 0.f : y0 > 252.f ? 252.f : y0;
    int i = 0, j = 0;
    while (i < 5 && x > c[i+1]) ++i;
    while (j < 5 && y > r[j+1]) ++j;
    const float u = (x-c[i])/(c[i+1]-c[i]);
    const float v = (y-r[j])/(r[j+1]-r[j]);
    const auto& a = db[two_pole_ ? 1 : 0];
    const float lo = a[j][i] + u*(a[j][i+1]-a[j][i]);
    const float hi = a[j+1][i] + u*(a[j+1][i+1]-a[j+1][i]);
    return lo + v*(hi-lo);
  }

  // Optional common target. Only the SVF low-pass output participates.
  // The rising resonance remains audible; the largest excess is reduced.
  float SvfLevelCorrectionDb() const {
    constexpr float r[] = {0.f,64.f,128.f,160.f,192.f,224.f,252.f};
    constexpr float db_clamp[] = {0.f,-0.75f,-2.f,-4.5f,-9.f,-9.f,-9.f};
    // Pair-law SVF: same matched level, measured offsets (filter-parity-fable
    // 2026-12-04, level-sweep.txt): +0.86, +6.60, +6.51, +6.40 dB at 160..252.
    constexpr float db_pair[] = {0.f,-0.75f,-2.f,-3.65f,-2.4f,-2.5f,-2.6f};
    const float* db = PairLawEnabled() ? db_pair : db_clamp;
    const float y0 = reso_ * 255.f;
    const float y = y0 < 0.f ? 0.f : y0 > 252.f ? 252.f : y0;
    int j = 0;
    while (j < 5 && y > r[j+1]) ++j;
    return db[j] + (y-r[j])/(r[j+1]-r[j])*(db[j+1]-db[j]);
  }

  void UpdateCoefficients(bool cutoff_changed = true, bool reso_changed = true) {
    const float rate = static_cast<float>(core_rate_);
    // Full refreshes (card, rate, mode, extras) use the default arguments.
    // On a CV tick, reuse coefficients whose inputs did not change.
    if (reso_changed || (level_match_ && card_ == CARD_SMR4 && cutoff_changed)) {
      // Resonance 40 to 63 of 63 (firmware bytes 160..252 of 255).
      float w = (reso_ - 160.0f / 255.0f) * (255.0f / 92.0f);
      w = w < 0.0f ? 0.0f : (w > 1.0f ? 1.0f : w);
      if (level_match_ && card_ == CARD_SVF && (mode_ == 0 || mode_ == 3)) {
        level_gain_ = std::exp2(SvfLevelCorrectionDb() * (1.0f / 6.0206f));
      } else if (level_match_ && card_ == CARD_SMR4) {
        const float db = Smr4LevelCorrectionDb();
        level_gain_ = std::exp2(db * (1.0f / 6.0206f));
      } else {
        level_gain_ = level_match_ && w > 0.0f
                          ? std::exp2(LevelMatchDb() * w * (1.0f / 6.0206f))
                          : 1.0f;
      }
    }
    if (cutoff_changed) {
      const float f0 = Mission4PM() ? 12.0f : ConstantsFor(card_).f0_hz;
      hz_ = f0 * std::exp2(cutoff_ * (1.0f / 24.0f));
      if (exact_4pm_ && Mission4PM() && FourPmExactVca()) hz_ = FourPmExactCellHz(cutoff_);
    }
    switch (card_) {
      case CARD_SVF: {
        if (cutoff_changed) {
          const float hz = hz_ > 0.45f * rate ? 0.45f * rate : hz_;
          g_ = std::tan(static_cast<float>(kPi) * hz / rate);
        }
        if (reso_changed) damping_ = SvfDamping(reso_);
        // Keep the implicit solve well-posed when the damping is negative.
        float denom = 1.0f + damping_ * g_ + g_ * g_;
        if (denom < 0.05f) denom = 0.05f;
        inv_denom_ = 1.0f / denom;
        break;
      }
      case CARD_4P:
      case CARD_SMR4:
      default: {
        const bool tuned = TunedWhistleEnabled() && PlainLoop();
        if (cutoff_changed || (reso_changed && tuned)) {
          w_ = 2.0f * static_cast<float>(kPi) * hz_;
          if (tuned) {
            // Find the cutoff whose whistle lands on the law: the offset
            // depends on the corrected cutoff, two rounds settle it.
            const float x = w_ * step_;
            float corrected = x;
            for (int i = 0; i < 2; ++i) {
              corrected = x * std::exp2(WhistleCents(card_, reso_, corrected) *
                                        (-1.0f / 1200.0f));
            }
            w_ = corrected / step_;
          }
          if (w_ * step_ > 0.7f) w_ = 0.7f / step_;  // solver stability ceiling
        }
        if (reso_changed) {
          k_ = card_ == CARD_4P
                   ? (Mission4PM() ? FourPoleMissionLoopGain(reso_)
                                   : FourPoleLoopGain(reso_))
                   : Smr4LoopGain(reso_);
        }
        break;
      }
    }
  }

  // -- SVF: zero-delay-feedback state variable, exponential-cell damping ----
  float ProcessSvf(float in) {
    const float g = g_;
    const float hp = (in - (damping_ + g) * s1_ - s2_) * inv_denom_;
    const float bp = g * hp + s1_;
    s1_ = pair_law_ ? PairLimit(pair_inv_svf_, g * hp + bp)
                    : ZenerClamp(g * hp + bp, 3.6f, 0.7f);   // 2 x 3.6 V across the BP cap
    const float lp = g * bp + s2_;
    s2_ = HardClip(g * bp + lp, 6.5f);           // op-amp rail on +/-8 V
    switch (mode_) {
      case 1: return -bp;  // Ambika-SVF-v05: opposite polarity after VCA
      case 2: return hp;
      default: return lp;                        // code 3 also plays LP
    }
  }

  // -- 4P: four inverting 2164 cells, OTA feedback --------------------------
  // dv1/dt = -w (x + v1), dvi/dt = -w (v[i-1] + vi);
  // x = in - k S tanh((v4 - 0.22 ff) / S), S = 2VT / 0.0449; ff is the
  // input after the feedforward's coupling capacitor.
  struct FourPoleParams {
    float w;
    float w_max;
    float k;
    float wobble;
    float feedback_scale;
    float feedforward_ratio;
    float first_knee;
    bool fast_first;
    float wobble_state;
    float effective_w;
    bool rate_locked;
  };

  static float FourPoleCellRate(const float* v, const FourPoleParams& p) {
    float w = p.w;
    if (p.wobble != 0.0f) {
      w *= FastCutoffExp2(HardClip(1.07f * p.wobble * p.wobble_state, 3.0f));
      if (w > p.w_max) w = p.w_max;
    }
    return w;
  }

  static float FastFirstCellStep(float state, float x, float w, float dt) {
    // SLP does not disconnect the first integrator. It switches C22=220pF
    // to C21=10pF, a fast inverting low-pass (pole ratio FourPmFastRatio).
    const float decay = ambika_exp::DecayExp(-FourPmFastRatio() * w * dt);
    x *= FourPmFastGain();
    return -x + (state + x) * decay;
  }

  static void Derivative4P(const float* v, float in, float ff,
                           const FourPoleParams& p, float* d, float* x_out) {
    const float x = in - p.k * p.feedback_scale *
        FastTanh((v[3] - p.feedforward_ratio * ff) / p.feedback_scale);
    *x_out = x;
    const float w = p.rate_locked ? p.effective_w : FourPoleCellRate(v, p);
    d[0] = p.fast_first ? 0.0f : -w * (x + v[0]);
    d[1] = -w * (v[0] + v[1]);
    d[2] = -w * (v[1] + v[2]);
    d[3] = -w * (v[2] + v[3]);
  }

  static const float* MissionPoleMix(PoleMixMode pm) {
    // The 4PM summing op-amp uses R10=22k and the mode-selected resistor
    // networks. These are the actual resistor gains (22k/R), including the
    // lower LP4/LP2 levels; the integer table in the paper is normalized.
    // LP2, BP2, HP2+LP1 and PHASER+LP1 are trimmed by -4.73 / -5.06 / -1.90 /
    // -2.71 dB to MZD's 4PM card (2026-12-06; whistle and open saw agree).
    static const float mix[PM_COUNT][4] = {
      {0, 0, 0, 0.3235294f}, {0, 0, 0, 0.3235294f},
      {0, 0.1556356f, 0, 0}, {0, 0.2682927f, 0, 0},
      {0.2200000f, 0.2200000f, 0, 0},
      {0.2200000f, 0.4408818f, 0.2200000f, 0},
      {0.2200000f, 0.6626506f, 0.6626506f, 0.2200000f},
      {0.1228634f, 0.1228634f, 0, 0},
      {0, 0.2200000f, 0.4408818f, 0.2200000f},
      {0.2200000f, 0.4408818f, 0.4408818f, 0},
      {0.2200000f, 0.6626506f, 1.3333333f, 0.8835341f},
      {0.1767757f, 0.3542600f, 0.1767757f, 0},
      {0.2200000f, 0.6626506f, 0.6626506f, 0.2200000f},
      {0.2200000f, 0.4408818f, 0.4408818f, 0},
      {0.1610359f, 0.4850479f, 0.9759751f, 0.6467305f},
    };
    return mix[pm];
  }

  // The Ambika card has no switchable pole network or SFM. Keep the
  // fixed circuit out of the experimental Mission integrator, while
  // preserving the RK4 operation order and the per-step limiter.
  float ProcessAmbika4P(float in, float ff) {
    const float h = step_;
    const float scale = kThermal2 / kFourPoleFeedbackDivider;
    const float gain = k_ * scale;
    const float feedforward = kFourPoleFeedforwardRatio * ff;
    auto derivative = [&](const float* v, float* d) {
      const float x = in - gain * FastTanh((v[3] - feedforward) / scale);
      d[0] = -w_ * (x + v[0]);
      for (int i = 1; i < 4; ++i) d[i] = -w_ * (v[i-1] + v[i]);
    };
    for (int s = 0; s < substeps_; ++s) {
      float sum[4], d[4], mid[4];
      derivative(v_, d);
      for (int i = 0; i < 4; ++i) {
        sum[i] = d[i];
        mid[i] = v_[i] + 0.5f * h * d[i];
      }
      derivative(mid, d);
      for (int i = 0; i < 4; ++i) {
        sum[i] += 2.0f * d[i];
        mid[i] = v_[i] + 0.5f * h * d[i];
      }
      derivative(mid, d);
      for (int i = 0; i < 4; ++i) {
        sum[i] += 2.0f * d[i];
        mid[i] = v_[i] + h * d[i];
      }
      derivative(mid, d);
      for (int i = 0; i < 4; ++i)
        v_[i] += (h / 6.0f) * (sum[i] + d[i]);
      v_[0] = pair_law_4p_ ? PairLimit(pair_inv_4p_, v_[0])
                          : ZenerClamp(v_[0], 4.3f, 0.70f);
      for (int i = 1; i < 4; ++i) v_[i] = HardClip(v_[i], 6.5f);
    }
    return v_[3];
  }

  float Process4P(float in, float ff) {
    if (!Mission4PM()) return ProcessAmbika4P(in, ff);
    const bool extras = FourPoleExtrasEnabled();
    const PoleMixMode pm = extras ? pole_mix_ : PM_LP4;
    const Flavour fl = extras ? flavour_ : FLAVOUR_LIQUID;
    const bool soft = fl == FLAVOUR_MS || fl == FLAVOUR_WHACKY;

    FourPoleParams p;
    p.w = w_;
    const float h = step_;
    const float sfm_step = sfm_step_coeff_;
    p.w_max = 0.7f / h;
    p.k = LoopGain4P();
    p.wobble = (fl == FLAVOUR_WOBBLY || fl == FLAVOUR_WHACKY) ? 1.0f : 0.0f;
    p.fast_first = Mission4PM() && !FirstCellInLoop(pm);
    p.feedback_scale = kThermal2 / (Mission4PM() ? 0.0909091f : kFourPoleFeedbackDivider);
    p.feedforward_ratio = Mission4PM() ? (0.00990099f / 0.0909091f) : kFourPoleFeedforwardRatio;
    p.first_knee = Mission4PM() ? 3.1f : 4.3f;
    p.wobble_state = sfm_low_;
    p.effective_w = p.w;
    p.rate_locked = false;

    float x = 0.0f;
    for (int s = 0; s < substeps_; ++s) {
      p.rate_locked = false;
      p.wobble_state = sfm_low_;
      p.effective_w = FourPoleCellRate(v_, p);
      p.rate_locked = true;
      float d1[4], d2[4], mid[4];
      Derivative4P(v_, in, ff, p, d1, &x);
      const bool exact = exact_4pm_ && exact_cap_ && Mission4PM() && !soft && !p.fast_first;
      if (exact) d1[0] *= 220e-12f / ExactCTotal(v_[0]);
      for (int i = 0; i < 4; ++i) mid[i] = v_[i] + 0.5f * h * d1[i];
      if (p.fast_first) {
        mid[0] = FastFirstCellStep(v_[0], x, p.effective_w, 0.5f * h); if (soft) mid[0] = ZenerClamp(mid[0], 0.65f, 0.20f);
      }
      FourPoleParams p_mid = p;
      p_mid.wobble_state = sfm_low_ +
          0.5f * sfm_step * (mid[0] - sfm_low_);
      Derivative4P(mid, in, ff, p_mid, d2, &x);
      const float c_mid = exact ? ExactCTotal(mid[0]) : 220e-12f;
      if (exact) d2[0] *= 220e-12f / c_mid;
      for (int i = 1; i < 4; ++i) v_[i] += h * d2[i];
      if (p.fast_first) {
        v_[0] = FastFirstCellStep(v_[0], x, p.effective_w, h);
      } else {
        v_[0] += h * d2[0];
      }
      // The Ambika uses a back-to-back 3.6V Zener pair (about 4.3V including
      // one forward junction); 4PM uses 2.4V Zeners (about 3.1V). MS/whacky
      // replace that limiter with ordinary silicon diodes (about 0.65V).
      const float first_knee = soft ? 0.65f : p.first_knee;
      if (exact) v_[0] = ExactLimit(v_[0], c_mid);
      else if (exact_4pm_ && !exact_cap_ && Mission4PM() && !soft)
        v_[0] = PairLimit(v_[0] >= 0.0f ? exact_inv_pos_[0] : exact_inv_neg_[0], v_[0]);
      else if (exact_4pm_ && Mission4PM() && !soft) v_[0] = ExactLimit(v_[0], ExactCTotal(v_[0]));
      else if (fit_4pm_ && Mission4PM() && !soft) v_[0] = FitLimit(v_[0]);
      else v_[0] = (pair_law_4p_ && !soft && !Mission4PM())
          ? PairLimit(pair_inv_4p_, v_[0])
          : ZenerClamp(v_[0], first_knee, soft ? 0.20f : 0.70f);
      const float rail = Mission4PM() ? 3.5f : 6.5f;
      for (int i = 1; i < 4; ++i) v_[i] = HardClip(v_[i], rail);
      if (Mission4PM()) sfm_low_ += sfm_step * (v_[0] - sfm_low_);
    }
    const float* m = MissionPoleMix(pm);
    if (!extras) return v_[3];
    // The 4051 pole mux feeds the inverting IC2C summing amplifier. Even LP4
    // passes through this resistor network on the 4PM board.
    return HardClip(
        -(m[0] * v_[0] + m[1] * v_[1] + m[2] * v_[2] + m[3] * v_[3]), 3.5f);
  }

  // -- SMR4: four LM13700 stages, each with its own tanh --------------------
  // dvi/dt = w S tanh((v[i-1] - vi) / S), S = 2VT / 0.0211 = 2.46 V.
  static void DerivativeSmr4(const float* v, float in, float ff, float w,
                             float k, float* d) {
    const float kS = kThermal2 / 0.0211f;
    const float kInvS = 0.0211f / kThermal2;
    const float kSfb = kThermal2 / 0.0909f;  // 0.572 V
    const float kFeedforward = 0.237f;       // 0.0215 / 0.0909
    const float kEven = 0.02f;               // buffer asymmetry (INFERENCE)
    const float x =
        in - k * kSfb * FastTanh((v[3] - kFeedforward * ff) / kSfb);
    float prev = x;
    for (int i = 0; i < 4; ++i) {
      const float e = (prev - v[i]) * kInvS;
      const float e2 = e * e;
      d[i] = w * kS * (FastTanh(e) + kEven * e2 / (1.0f + e2));
      prev = v[i];
    }
  }

  // RK4 suppresses artificial high-frequency loop gain and phase error
  // from the midpoint solver when the ladder is near self-oscillation.
  float ProcessSmr4(float in, float ff) {
    const float h = step_;
    for (int s = 0; s < substeps_; ++s) {
      float sum[4], d[4], mid[4];
      DerivativeSmr4(v_, in, ff, w_, k_, d);
      for (int i = 0; i < 4; ++i) {
        sum[i] = d[i];
        mid[i] = v_[i] + 0.5f * h * d[i];
      }
      DerivativeSmr4(mid, in, ff, w_, k_, d);
      for (int i = 0; i < 4; ++i) {
        sum[i] += 2.0f * d[i];
        mid[i] = v_[i] + 0.5f * h * d[i];
      }
      DerivativeSmr4(mid, in, ff, w_, k_, d);
      for (int i = 0; i < 4; ++i) {
        sum[i] += 2.0f * d[i];
        mid[i] = v_[i] + h * d[i];
      }
      DerivativeSmr4(mid, in, ff, w_, k_, d);
      for (int i = 0; i < 4; ++i)
        v_[i] = HardClip(v_[i] + (h / 6.0f) * (sum[i] + d[i]), 6.5f);
    }
    return two_pole_ ? v_[1] : v_[3];
  }

  struct Biquad { float b0, b1, b2, a1, a2, z1, z2; };

  double sample_rate_;
  double control_rate_;
  double core_rate_;
  int inner_;                        // core samples per Process() call
  int substeps_;
  int requested_substeps_;
  double rate_factor_ = 1.0;   // core rate / kCoreRate, set by ConfigureInternalRate
  bool rate_cut_allowed_ = true;   // SetMissionRateCut
  float step_;
  bool pair_law_ = false;
  bool pair_law_4p_ = false;
  const float* pair_inv_svf_ = nullptr;
  const float* pair_inv_4p_ = nullptr;
  bool fit_4pm_ = false;
  bool firmware_4pm_ = FourPmFirmwareEnabled();
  const float* fit_inv_pos_ = nullptr;
  const float* fit_inv_neg_ = nullptr;
  bool exact_4pm_ = false;
  bool exact_cap_ = false;   // exact candidate with pair capacitance (Cj > 0)
  float exact_c_lo_ = 0.0f, exact_c_inv_step_ = 0.0f;
  const float* exact_inv_pos_[kExactBins] = {};
  const float* exact_inv_neg_[kExactBins] = {};
  Card card_;
  bool two_pole_;
  bool extras_;
  bool tuned_whistle_;
  bool level_match_;
  float level_gain_;                 // level match gain (1 when off)
  PoleMixMode pole_mix_;
  Flavour flavour_;
  uint8_t mode_;
  bool first_controls_;
  float cutoff_, reso_, vca_;
  float cutoff_target_, reso_target_, vca_target_;
  float cutoff_coeff_, reso_coeff_, vca_coeff_;
  float vca_level_;                  // firmware level, 0..1
  float vca_gain_;                   // gain applied to the signal
  float vca_scale_, vca_inv_scale_;  // LM13700 input scale (4P, SMR4)
  float ff_coeff_, ff_low_;          // feedforward coupling capacitor
  float sfm_step_coeff_, sfm_low_;   // 4PM cutoff self-modulation RC (159 Hz)
  // Coupling capacitors (high-pass, state in double: corners near 1 Hz) and
  // the output op-amp's feedback capacitor (low-pass, core rate).
  double in_hp_coeff_, in_hp_low_, out_hp_coeff_, out_hp_low_;
  float out_lp_coeff_, out_lp_, mission_mix_low_;
  // Coefficients for the current smoothed controls.
  float hz_, g_, damping_, inv_denom_, w_, k_;
  float v_[4];
  float s1_, s2_;
  Biquad dec_[kDecimatorSections];
  uint32_t noise_;
};

}  // namespace ambika_filters

#endif  // AMBIKA_PLUGIN_AMBIKA_FILTERS_H_
