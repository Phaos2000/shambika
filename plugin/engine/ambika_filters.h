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
// two-stage Runge-Kutta step. No code was copied; the component values are
// the Ambika's.
//
// Signals are in volts (the oscillator DAC swings +/-2.04 V).
// Real-time safe: no allocation, no locks, plain members.

#ifndef AMBIKA_PLUGIN_AMBIKA_FILTERS_H_
#define AMBIKA_PLUGIN_AMBIKA_FILTERS_H_

#include <cmath>
#include <cstdint>

#include "ambika_whistle_table.h"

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
// 4P: loop gain = 0.0449 * 19.2/A * (5 V * r / 22k) * 33k.
inline float FourPoleLoopGain(float r) { return 6.47f * r; }
// SMR4: loop gain = 0.0909 * 19.2/A * (5 V * r / 18k) * 10k.
inline float Smr4LoopGain(float r) { return 4.84f * r; }

// SVF VCA. The firmware sends the level through a table made for the V2164
// gain cell (lut_res_vca_linearization): V_dac = -0.8333 V * log10(g) with
// g = 9e-5 + 0.99 * level. The DAC reaches the control pin through 470R into
// the pin's 5k (x 0.914) and the cell gives 10^(-1.515 * V) (33 mV per dB),
// so the gain is g^1.154: a little under linear. Returned in decades of
// attenuation, because the 1 uF on the pin smooths the level in decibels.
inline float SvfVcaAttenuation(float level) {
  return -1.154f * std::log10(9e-5f + (0.99f - 9e-5f) * level);
}
const float kSvfVcaShut = 4.5f;       // decades; beyond this the cell is shut
const float kSvfOutputRail = 4.56f;   // output op-amp rail, 6.5 V / 1.42

// Back-to-back Zener pair across an integrator capacitor: transparent below
// the knee, then a soft ceiling.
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
    inner_ = static_cast<int>(std::ceil(kCoreRate / sample_rate - 1e-9));
    if (inner_ < 1) inner_ = 1;
    core_rate_ = sample_rate_ * inner_;
    // Solver steps per core sample: never fewer per second than asked for.
    substeps = substeps < 1 ? 1 : substeps;
    substeps_ = static_cast<int>(
        std::ceil(sample_rate_ * substeps / core_rate_ - 1e-9));
    if (substeps_ < 1) substeps_ = 1;
    step_ = 1.0f / (static_cast<float>(core_rate_) * substeps_);
    DesignDecimator();
    card_ = CARD_SVF;
    two_pole_ = false;
    extras_ = false;
    tuned_whistle_ = false;
    level_match_ = false;
    pole_mix_ = PM_LP4;
    flavour_ = FLAVOUR_LIQUID;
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
    card_ = card;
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
    extras_ = on;
    pole_mix_ = mix;
    flavour_ = flavour;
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

  // Addition: self-oscillation at one level on every card. The cards whistle
  // at very different levels (at resonance 63, notes 36..84 of a plain saw
  // patch: SVF -16.7 dB RMS, 4P liquid -24.1, wobbly -26.7, ms and whacky
  // -36.9, SMR4 -31.0, SMR4 2-pole -26.9). A gain after the VCA brings each
  // to the SVF's level, faded in from resonance 40 to 63 so the filter
  // sounds as the circuit below the whistle. The SVF is the reference and
  // keeps its own level. Pole mix and flavour have their own gains (below).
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
    mode_ = mode & 3;
    if (first_controls_) {
      // No sweep from the reset state on the first note; the VCA still opens
      // through its own RC.
      first_controls_ = false;
      cutoff_ = cutoff_target_;
      reso_ = reso_target_;
      UpdateCoefficients();
    }
  }

  // Advances the RC-smoothed control voltages by one control-rate sample.
  void Tick() {
    const bool moved = Slew(&cutoff_, cutoff_target_, cutoff_coeff_, 1e-3f) |
                       Slew(&reso_, reso_target_, reso_coeff_, 1e-5f);
    if (Slew(&vca_, vca_target_, vca_coeff_,
             card_ == CARD_SVF ? 1e-4f : 1e-6f)) {
      UpdateVcaGain();
    }
    if (moved) UpdateCoefficients();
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
    ff_low_ += ff_coeff_ * (raw - ff_low_);
    const float ff = raw - ff_low_;
    const float out = OutputHighPass(card_ == CARD_4P ? Process4P(in, ff)
                                                      : ProcessSmr4(in, ff));
    // LM13700 VCA: tanh at its input divider, linear in its bias current.
    // Then the output op-amp's feedback capacitor.
    return OutputLowPass(vca_scale_ * FastTanh(out * vca_inv_scale_) * vca_gain_);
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
    if (card_ != CARD_4P || !FourPoleExtrasEnabled()) return true;
    return flavour_ == FLAVOUR_LIQUID && FirstCellInLoop(pole_mix_);
  }

  void ClearState() {
    for (int i = 0; i < 4; ++i) v_[i] = 0.0f;
    s1_ = s2_ = 0.0f;
    ff_low_ = 0.0f;
    in_hp_low_ = out_hp_low_ = 0.0;
    out_lp_ = 0.0f;
    for (int i = 0; i < kDecimatorSections; ++i) dec_[i].z1 = dec_[i].z2 = 0.0f;
  }

  // The smoothed VCA quantity: decades of attenuation on the SVF card (its
  // RC sits on a decibel-linear control pin), plain level on the others.
  float VcaTarget(float level) const {
    return card_ == CARD_SVF ? SvfVcaAttenuation(level) : level;
  }
  void UpdateVcaGain() {
    if (card_ == CARD_SVF) {
      // Level 0 leaves a real cell at about -93 dB, under its own noise;
      // here it is shut, so a silent voice is exactly silent.
      vca_gain_ = vca_ >= kSvfVcaShut ? 0.0f : std::exp(-2.3025851f * vca_);
    } else {
      vca_gain_ = ConstantsFor(card_).vca_gain * vca_;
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
    ff_coeff_ = static_cast<float>(
        1.0 - std::exp(-2.0 * kPi * c.feedforward_hz / core_rate_));
    in_hp_coeff_ = 1.0 - std::exp(-2.0 * kPi * c.input_hp_hz / sample_rate_);
    out_hp_coeff_ = 1.0 - std::exp(-2.0 * kPi * c.output_hp_hz / core_rate_);
    out_lp_coeff_ = static_cast<float>(
        1.0 - std::exp(-2.0 * kPi * c.output_lp_hz / core_rate_));
    vca_scale_ = c.vca_scale;
    vca_inv_scale_ = c.vca_scale > 0.0f ? 1.0f / c.vca_scale : 0.0f;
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
        return FourPoleExtrasEnabled() ? k4P[pole_mix_][flavour_]
                                       : k4P[PM_LP4][FLAVOUR_LIQUID];
      case CARD_SMR4: return two_pole_ ? 10.1f : 14.0f;
      default: return 0.0f;
    }
  }

  void UpdateCoefficients() {
    const float rate = static_cast<float>(core_rate_);
    {
      // Resonance 40 to 63 of 63 (firmware bytes 160..252 of 255).
      float w = (reso_ - 160.0f / 255.0f) * (255.0f / 92.0f);
      w = w < 0.0f ? 0.0f : (w > 1.0f ? 1.0f : w);
      level_gain_ = level_match_ && w > 0.0f
                        ? std::exp2(LevelMatchDb() * w * (1.0f / 6.0206f))
                        : 1.0f;
    }
    hz_ = ConstantsFor(card_).f0_hz * std::exp2(cutoff_ * (1.0f / 24.0f));
    switch (card_) {
      case CARD_SVF: {
        const float hz = hz_ > 0.45f * rate ? 0.45f * rate : hz_;
        g_ = std::tan(static_cast<float>(kPi) * hz / rate);
        damping_ = SvfDamping(reso_);
        // Keep the implicit solve well-posed when the damping is negative.
        float denom = 1.0f + damping_ * g_ + g_ * g_;
        if (denom < 0.05f) denom = 0.05f;
        inv_denom_ = 1.0f / denom;
        break;
      }
      case CARD_4P:
      case CARD_SMR4:
      default: {
        w_ = 2.0f * static_cast<float>(kPi) * hz_;
        if (TunedWhistleEnabled() && PlainLoop()) {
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
        if (w_ * step_ > 0.7f) w_ = 0.7f / step_;   // solver stability ceiling
        k_ = card_ == CARD_4P ? FourPoleLoopGain(reso_) : Smr4LoopGain(reso_);
        break;
      }
    }
  }

  // -- SVF: zero-delay-feedback state variable, exponential-cell damping ----
  float ProcessSvf(float in) {
    const float g = g_;
    const float hp = (in - (damping_ + g) * s1_ - s2_) * inv_denom_;
    const float bp = g * hp + s1_;
    s1_ = ZenerClamp(g * hp + bp, 3.6f, 0.7f);   // 2 x 3.6 V across the BP cap
    const float lp = g * bp + s2_;
    s2_ = HardClip(g * bp + lp, 6.5f);           // op-amp rail on +/-8 V
    switch (mode_) {
      case 1: return bp;
      case 2: return hp;
      default: return lp;                        // code 3 also plays LP
    }
  }

  // -- 4P: four inverting 2164 cells, OTA feedback --------------------------
  // dv1/dt = -w (x + v1), dvi/dt = -w (v[i-1] + vi);
  // x = in - k S tanh((v4 - 0.22 ff) / S), S = 2VT / 0.0449; ff is the
  // input after the feedforward's coupling capacitor.
  struct FourPoleParams { float w; float w_max; float k; float wobble; bool first_off; };

  static void Derivative4P(const float* v, float in, float ff,
                           const FourPoleParams& p, float* d, float* x_out) {
    const float kS = kThermal2 / 0.0449f;    // 1.158 V
    const float kFeedforward = 0.22f;        // 0.0099 / 0.0449
    const float x = in - p.k * kS * FastTanh((v[3] - kFeedforward * ff) / kS);
    *x_out = x;
    float w = p.w;
    if (p.wobble != 0.0f) {
      // LP1 into the cutoff summer through 47k (10k feedback): INFERENCE
      // for the sign; 10^(1.515 * 0.213 * v1).
      w *= std::exp2(HardClip(1.07f * p.wobble * v[0], 3.0f));
      // The wobble can push the cutoff up to 8 x; keep it under the same
      // solver ceiling as the plain cutoff, or the loop blows up into
      // broadband grit on high notes (the cutoff tracks the keyboard).
      if (w > p.w_max) w = p.w_max;
    }
    d[0] = p.first_off ? -w * v[0] : -w * (x + v[0]);
    const float first = p.first_off ? -x : v[0];
    d[1] = -w * (first + v[1]);
    d[2] = -w * (v[1] + v[2]);
    d[3] = -w * (v[2] + v[3]);
  }

  float Process4P(float in, float ff) {
    // Output = -(a * first + b * v2 + c * v3 + d * v4); "first" is cell 1,
    // or the inverted input when the mode switches cell 1 out.
    static const float mix[PM_COUNT][4] = {
      {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 1, 0, 0}, {0, 1, 0, 0},   // lp4 lp3 lp2 lp1
      {1, 1, 0, 0}, {1, 2, 1, 0}, {1, 3, 3, 1},                 // hp1 hp2 hp3
      {1, 1, 0, 0}, {0, 1, 2, 1},                               // bp2 bp4
      {1, 2, 2, 0}, {1, 3, 6, 4},                               // notch phaser
      {1, 2, 1, 0}, {1, 3, 3, 1}, {1, 2, 2, 0}, {1, 3, 6, 4},   // ...+lp1
    };
    const bool extras = FourPoleExtrasEnabled();
    const PoleMixMode pm = extras ? pole_mix_ : PM_LP4;
    const Flavour fl = extras ? flavour_ : FLAVOUR_LIQUID;
    const bool soft = fl == FLAVOUR_MS || fl == FLAVOUR_WHACKY;

    FourPoleParams p;
    p.w = w_;
    p.w_max = 0.7f / step_;
    p.k = k_;
    p.wobble = (fl == FLAVOUR_WOBBLY || fl == FLAVOUR_WHACKY) ? 1.0f : 0.0f;
    p.first_off = !FirstCellInLoop(pm);

    const float h = step_;
    float x = 0.0f;
    for (int s = 0; s < substeps_; ++s) {
      float d1[4], d2[4], mid[4];
      Derivative4P(v_, in, ff, p, d1, &x);
      for (int i = 0; i < 4; ++i) mid[i] = v_[i] + 0.5f * h * d1[i];
      Derivative4P(mid, in, ff, p, d2, &x);
      for (int i = 0; i < 4; ++i) v_[i] += h * d2[i];
      // Limiter across the first cell's capacitor: 3.6 V Zener pair on the
      // Ambika; the "ms" flavour swaps in an ordinary diode pair (INFERENCE).
      v_[0] = soft ? ZenerClamp(v_[0], 0.45f, 0.2f)
                   : ZenerClamp(v_[0], 3.6f, 0.7f);
      for (int i = 1; i < 4; ++i) v_[i] = HardClip(v_[i], 6.5f);
    }
    if (pm == PM_LP4) return v_[3];
    const float first = p.first_off ? -x : v_[0];
    const float* m = mix[pm];
    // The mixing op-amp cannot swing past its rails.
    return HardClip(
        -(m[0] * first + m[1] * v_[1] + m[2] * v_[2] + m[3] * v_[3]), 6.5f);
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

  float ProcessSmr4(float in, float ff) {
    const float h = step_;
    for (int s = 0; s < substeps_; ++s) {
      float d1[4], d2[4], mid[4];
      DerivativeSmr4(v_, in, ff, w_, k_, d1);
      for (int i = 0; i < 4; ++i) mid[i] = v_[i] + 0.5f * h * d1[i];
      DerivativeSmr4(mid, in, ff, w_, k_, d2);
      for (int i = 0; i < 4; ++i) v_[i] = HardClip(v_[i] + h * d2[i], 6.5f);
    }
    return two_pole_ ? v_[1] : v_[3];
  }

  struct Biquad { float b0, b1, b2, a1, a2, z1, z2; };

  double sample_rate_;
  double control_rate_;
  double core_rate_;
  int inner_;                        // core samples per Process() call
  int substeps_;
  float step_;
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
  // Coupling capacitors (high-pass, state in double: corners near 1 Hz) and
  // the output op-amp's feedback capacitor (low-pass, core rate).
  double in_hp_coeff_, in_hp_low_, out_hp_coeff_, out_hp_low_;
  float out_lp_coeff_, out_lp_;
  // Coefficients for the current smoothed controls.
  float hz_, g_, damping_, inv_denom_, w_, k_;
  float v_[4];
  float s1_, s2_;
  Biquad dec_[kDecimatorSections];
  uint32_t noise_;
};

}  // namespace ambika_filters

#endif  // AMBIKA_PLUGIN_AMBIKA_FILTERS_H_
