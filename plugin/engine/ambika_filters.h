// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

// Models of the three Ambika voicecard filters: SVF, 4P and SMR4, behind one
// shared control front end (PWM smoothing, cutoff scale, resonance law, VCA).
//
// This is not Ambika firmware. The constants are worked out from the Mutable
// Instruments schematics (Ambika-SVF-v05, Ambika-4P-v01, Ambika-SMR-v04) and Emilie Gillet's published analysis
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

#include <bit>
#include <cmath>
#include <cstdint>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif
#if defined(AMBIKA_EXPERIMENTAL_ARM64_SMR4_NEON) && (defined(__aarch64__) || defined(__arm64__))
#include <arm_neon.h>
#if defined(__linux__) && defined(__aarch64__)
#include "dsp_cpu.h"
#endif
#endif

#include <algorithm>
#include <cstdlib>
#include "pair_inverse.h"
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
#include "svf_midpoint.h"
#endif
#include "ambika_whistle_table.h"
#include "voicecard/resources.h"

namespace ambika_filters {

enum Card { CARD_SVF = 0, CARD_4P = 1, CARD_SMR4 = 2, CARD_COUNT };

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
// 4P: exact nominal resistor ratios from the Ambika schematic.
constexpr float kFourPoleFeedbackDivider = 470.0f / 10470.0f;
constexpr float kFourPoleFeedforwardRatio = (220.0f / 22220.0f) / kFourPoleFeedbackDivider;
inline float FourPoleLoopGain(float r) {
  return kFourPoleFeedbackDivider * 19.2f * (5.0f / 22000.0f) * 33000.0f * r;
}
// SMR4: 1k / (10k + 1k) feedback divider, 18k resonance input, 10k load.
// Near oscillation, rounding this product changes the resonant peak.
inline float Smr4LoopGain(float r) {
  constexpr float fullScale = (1000.0f / 11000.0f) * 19.2f * (5.0f / 18000.0f) * 10000.0f;
  return fullScale * r;
}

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
// 2x and 4x production modes have the same core step, so one table serves
// both. The 4P clamp has explicit step-duration dependence at other rates.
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
    tuned_whistle_ = false;
    level_match_ = false;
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

  // Addition: self-oscillation in tune with the cutoff law on the 4P and
  // SMR4 (see WhistleCents). TunedWhistleEnabled() below is the one place
  // that decides whether it is heard.
  void SetTunedWhistle(bool on) {
    if (on == tuned_whistle_) return;
    tuned_whistle_ = on;
    UpdateCoefficients();
  }

  // Optional post-VCA level matching with bounded gains.
  // This empirical listening aid is not hardware calibration.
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
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT) && defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
  bool MidpointRowReadyForTest() const noexcept {
    return midpoint_table_ && midpoint_lookup_.combinedValid;
  }
#endif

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
          f[j]->core_rate_ != f[0]->core_rate_ ||
          !f[j]->SharedCoefficientsMatch(*f[0])) {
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
          f[j]->core_rate_ != f[0]->core_rate_ ||
          !f[j]->SharedCoefficientsMatch(*f[0]) ||
          f[j]->pair_inv_svf_.get() != f[0]->pair_inv_svf_.get()
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
          || f[j]->midpoint_table_.get() != f[0]->midpoint_table_.get()
#endif
          ) {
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
    const __m128 damping = pack([](auto& q) { return q.damping_; });
    const __m128 dg = _mm_add_ps(damping, g);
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
      __m128 hp, bp, lp;
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
      if (f[0]->midpoint_table_) {
        const __m128 hp0 = _mm_mul_ps(_mm_sub_ps(_mm_sub_ps(in, _mm_mul_ps(dg, s1)), s2), inv);
        const __m128 increment = _mm_mul_ps(g, hp0);
        const __m128 rhs = _mm_add_ps(s1, increment);
        float lane[4];
        _mm_storeu_ps(lane, rhs);
        for (int j = 0; j < count; ++j)
          lane[j] = f[j]->midpoint_lookup_.solve(f[j]->midpoint_table_.get(), lane[j]);
        bp = _mm_loadu_ps(lane);
        const __m128 gbp = _mm_mul_ps(g, bp);
        lp = _mm_add_ps(s2, gbp);
        hp = _mm_sub_ps(_mm_sub_ps(in, _mm_mul_ps(damping, bp)), lp);
        s1 = _mm_add_ps(bp, _mm_sub_ps(increment, _mm_sub_ps(rhs, bp)));
        s2 = clip(_mm_add_ps(lp, gbp), 6.5f);
      } else
#endif
      {
      hp = _mm_mul_ps(_mm_sub_ps(_mm_sub_ps(in, _mm_mul_ps(dg, s1)), s2), inv);
      const __m128 ghp = _mm_mul_ps(g, hp);
      bp = _mm_add_ps(ghp, s1);
      s1 = _mm_add_ps(ghp, bp);
      // The scalar Zener path is cheap and infrequent; preserve it exactly.
      if (f[0]->pair_law_) {
        float z[4];
        _mm_storeu_ps(z, s1);
        for (int j = 0; j < count; ++j) z[j] = PairLimit(f[0]->pair_inv_svf_->data(), z[j]);
        s1 = _mm_loadu_ps(z);
      } else if (_mm_movemask_ps(_mm_cmpgt_ps(_mm_andnot_ps(b(-0.0f), s1), b(3.6f)))) {
        float z[4];
        _mm_storeu_ps(z, s1);
        for (int j = 0; j < count; ++j) z[j] = ZenerClamp(z[j], 3.6f, 0.7f);
        s1 = _mm_loadu_ps(z);
      }
      const __m128 gbp = _mm_mul_ps(g, bp);
      lp = _mm_add_ps(gbp, s2);
      s2 = clip(_mm_add_ps(gbp, lp), 6.5f);
      }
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

  // The native 4P loop admits exact independent-voice SIMD.
  template<bool Moving = false>
  static bool ProcessMixedLadderPairs(VoiceFilter* const* filters, const float* input,
                                      float* output, int samples, int input_hold);
  bool Plain4PBatchEligible() const { return card_ == CARD_4P; }
  template<int Count = 6>
  static bool Process4PSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold);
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
  // The firmware control path produces a nonnegative finite loop gain. Use
  // the precise positive-zero representation to leave every other value on
  // the ordinary path, even when a host enables denormals-are-zero.
  template<int Count>
  static bool AllLoopGainsZero(VoiceFilter* const* filters) {
    for (int j = 0; j < Count; ++j)
      if (std::bit_cast<uint32_t>(filters[j]->k_) != 0u) return false;
    return true;
  }
  template<bool Moving, bool ZeroFeedback>
  static bool ProcessMixedLadderBatch(VoiceFilter* const* filters, const float* input,
                                      float* output, int samples, int input_hold);
  template<int Count, bool ZeroFeedback>
  static bool Process4PBatch(VoiceFilter* const* filters, const float* input,
                             float* output, int samples, int input_hold);
  template<int Count, bool ZeroFeedback>
  static bool ProcessSmrBatch(VoiceFilter* const* filters, const float* input,
                              float* output, int samples, int input_hold);
  template<int Count>
  static bool Process4PSixSettled(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold);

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
    const float out = OutputHighPass(card_ == CARD_4P ? ProcessAmbika4P(in, ff)
                                                      : ProcessSmr4(in, ff));
    // LM13700 VCA: tanh at its input divider, linear in its bias current.
    // Then the output op-amp's feedback capacitor.
    const float vca_x = out * vca_inv_scale_;
    const float vca_t = FastTanh(vca_x);
    const float vca_out = vca_scale_ * vca_t * vca_gain_;
    return OutputLowPass(vca_out);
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
  // SIMD broadcasts decimator and output coupling coefficients from lane 0.
  // Record the arithmetic modes at their preparation boundaries so voices
  // initialized under different modes can safely fall back to scalar code.
  struct PreparationMode {
    int rounding = 0;
    unsigned simd = 0;
    bool operator==(const PreparationMode&) const = default;
  };
  static PreparationMode CurrentPreparationMode() noexcept {
    return {std::fegetround(), PairSimdMode()};
  }
  bool SharedCoefficientsMatch(const VoiceFilter& other) const noexcept {
    return decimator_mode_ == other.decimator_mode_ &&
           smoothing_mode_ == other.smoothing_mode_ &&
           out_hp_coeff_ == other.out_hp_coeff_;
  }
  void ConfigureInternalRate() {
    decimator_mode_ = CurrentPreparationMode();
    inner_ = static_cast<int>(std::ceil(kCoreRate / sample_rate_ - 1e-9));
    if (inner_ < 1) inner_ = 1;
    core_rate_ = sample_rate_ * inner_;
    substeps_ = static_cast<int>(
        std::ceil(sample_rate_ * requested_substeps_ / core_rate_ - 1e-9));
    if (substeps_ < 1) substeps_ = 1;
    step_ = 1.0f / (static_cast<float>(core_rate_) * substeps_);
    DesignDecimator();
    BuildPairLaw();
  }

  // Only build the tables needed by the selected limiter policy. Owners
  // outlive every process call and no cache access occurs in the DSP path.
  void BuildPairLaw() {
    pair_law_ = PairLawEnabled();
    pair_law_4p_ = pair_law_ && PairLaw4PEnabled();
    pair_inv_svf_ = pair_law_ ? PairInverse((1.0 / core_rate_) / 220e-12) : PairInverseOwner{};
    pair_inv_4p_ = pair_law_4p_ ? PairInverse(static_cast<double>(step_) / 220e-12) : PairInverseOwner{};
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
    midpoint_table_ = pair_law_ ? SharedSvfMidpoint(core_rate_) : SvfMidpointOwner{};
#endif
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

  bool TunedWhistleEnabled() const { return tuned_whistle_; }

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
    smoothing_mode_ = CurrentPreparationMode();
    const CardConstants& c = ConstantsFor(card_);
    cutoff_coeff_ = OnePole(c.cutoff_corner_hz);
    reso_coeff_ = OnePole(c.reso_corner_hz);
    vca_coeff_ = OnePole(c.vca_corner_hz);
    const float ff_hz = c.feedforward_hz;
    const float input_hp_hz = c.input_hp_hz;
    const float output_hp_hz = c.output_hp_hz;
    const float output_vca_scale = c.vca_scale;
    ff_coeff_ = static_cast<float>(
        1.0 - std::exp(-2.0 * kPi * ff_hz / core_rate_));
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

  // Level match (see SetLevelMatch): dB at full strength for each card.
  // Empirical listening aid, not hardware calibration.
  float LevelMatchDb() const {
    switch (card_) {
      case CARD_4P: return 7.3f;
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
      const float f0 = ConstantsFor(card_).f0_hz;
      hz_ = f0 * std::exp2(cutoff_ * (1.0f / 24.0f));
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
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
        // Never rebuild a complete interpolation row on moving CV ticks.
        midpoint_lookup_.configure(denom, core_rate_,
            cutoff_ == cutoff_target_ && reso_ == reso_target_ ? midpoint_table_.get() : nullptr);
#else
        midpoint_lookup_.configure(denom, core_rate_);
#endif
#endif
        break;
      }
      case CARD_4P:
      case CARD_SMR4:
      default: {
        const bool tuned = TunedWhistleEnabled();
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
                   ? FourPoleLoopGain(reso_)
                   : Smr4LoopGain(reso_);
        }
        break;
      }
    }
  }

  // -- SVF: zero-delay-feedback state variable, exponential-cell damping ----
  float ProcessSvf(float in) {
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
    if (midpoint_table_) {
      // Preserve small damping increments near the oscillation threshold.
      const float hp0 = (in - (damping_ + g_) * s1_ - s2_) * inv_denom_;
      const float increment = g_ * hp0;
      const float rhs = s1_ + increment;
      const float bp = midpoint_lookup_.solve(midpoint_table_.get(), rhs);
      const float gbp = g_ * bp;
      const float lp = s2_ + gbp;
      const float hp = in - damping_ * bp - lp;
      s1_ = bp + (increment - (rhs - bp));
      s2_ = HardClip(lp + gbp, 6.5f);
      return mode_ == 1 ? -bp : mode_ == 2 ? hp : lp;
    }
#endif
    const float g = g_;
    const float hp = (in - (damping_ + g) * s1_ - s2_) * inv_denom_;
    const float bp = g * hp + s1_;
    s1_ = pair_law_ ? PairLimit(pair_inv_svf_->data(), g * hp + bp)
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
  // Time-continuous empirical paired-Zener limiter. For excess voltage
  // d = |v| - knee > 0, solve d' = -d^3/(3 * headroom^2 * h0) exactly.
  // h0 is the old limiter's nominal core step. Its leading cubic term
  // matches the original soft knee, while subdivision no longer changes
  // the modeled dissipation. This is not a measured diode current law.
  static float Continuous4PClamp(float x, float h) {
    const float a = std::fabs(x);
    if (a <= 4.3f) return x;
    const float d = a - 4.3f;
    const float q = d / 0.70f;
    const float attenuated = d / std::sqrt(1.0f + (2.0f/3.0f) *
        (h * static_cast<float>(kCoreRate)) * q*q);
    return std::copysign(4.3f + attenuated, x);
  }

  // Native Ambika 4P: fixed LP4 circuit, RK4 and per-step limiter.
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
      v_[0] = pair_law_4p_ ? PairLimit(pair_inv_4p_->data(), v_[0])
                          : Continuous4PClamp(v_[0], h);
      for (int i = 1; i < 4; ++i) v_[i] = HardClip(v_[i], 6.5f);
    }
    return v_[3];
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

#if defined(AMBIKA_EXPERIMENTAL_ARM64_SMR4_NEON) && (defined(__aarch64__) || defined(__arm64__))
  // Four stages of ONE voice, not four voices. This leaves the noise, input
  // coupling, control scheduling, output stages and decimator on the scalar
  // reference path. Use the same expression boundaries and compiler FP policy
  // as DerivativeSmr4; no reciprocal estimates, reassociation or explicit FMA.
  using SmrStages = float32x4_t;
  static SmrStages SmrStageTanh(SmrStages x) {
    const auto high = vcgtq_f32(x, vdupq_n_f32(4.97f));
    const auto low = vcltq_f32(x, vdupq_n_f32(-4.97f));
    // Scalar FastTanh returns immediately outside these limits. Do not
    // evaluate its polynomial with a saturated lane's original magnitude.
    x = vbslq_f32(vorrq_u32(high, low), vdupq_n_f32(0.0f), x);
    const auto x2 = x * x;
    const auto n = x * (vdupq_n_f32(135135.0f) + x2 *
        (vdupq_n_f32(17325.0f) + x2 * (vdupq_n_f32(378.0f) + x2)));
    const auto d = vdupq_n_f32(135135.0f) + x2 *
        (vdupq_n_f32(62370.0f) + x2 * (vdupq_n_f32(3150.0f) + x2 * vdupq_n_f32(28.0f)));
    const auto y = n / d;
    return vbslq_f32(high, vdupq_n_f32(1.0f),
                     vbslq_f32(low, vdupq_n_f32(-1.0f), y));
  }

  static SmrStages DerivativeSmr4Neon(SmrStages v, float in, float ff, float w, float k) {
    const float kS = kThermal2 / 0.0211f;
    const float kInvS = 0.0211f / kThermal2;
    const float kSfb = kThermal2 / 0.0909f;
    const float kFeedforward = 0.237f;
    const float kEven = 0.02f;
    const float x = in - k * kSfb *
        FastTanh((vgetq_lane_f32(v, 3) - kFeedforward * ff) / kSfb);
    const auto prev = vextq_f32(vdupq_n_f32(x), v, 3);
    const auto e = (prev - v) * vdupq_n_f32(kInvS);
    const auto e2 = e * e;
    return vdupq_n_f32(w * kS) *
        (SmrStageTanh(e) + vdupq_n_f32(kEven) * e2 / (vdupq_n_f32(1.0f) + e2));
  }

  float ProcessSmr4Neon(float in, float ff) {
    const float h = step_;
    const auto half = vdupq_n_f32(0.5f * h);
    const auto step = vdupq_n_f32(h);
    const auto sixth = vdupq_n_f32(h / 6.0f);
    const auto two = vdupq_n_f32(2.0f);
    const auto upper = vdupq_n_f32(6.5f);
    const auto lower = vdupq_n_f32(-6.5f);
    auto v = vld1q_f32(v_);
    for (int s = 0; s < substeps_; ++s) {
      auto d = DerivativeSmr4Neon(v, in, ff, w_, k_);
      auto sum = d;
      auto mid = v + half * d;
      d = DerivativeSmr4Neon(mid, in, ff, w_, k_);
      sum += two * d;
      mid = v + half * d;
      d = DerivativeSmr4Neon(mid, in, ff, w_, k_);
      sum += two * d;
      mid = v + step * d;
      d = DerivativeSmr4Neon(mid, in, ff, w_, k_);
      const auto next = v + sixth * (sum + d);
      // HardClip's comparisons preserve the original lane when neither
      // predicate is true (including signed zero and NaN).
      v = vbslq_f32(vcgtq_f32(next, upper), upper,
                    vbslq_f32(vcltq_f32(next, lower), lower, next));
    }
    vst1q_f32(v_, v);
    return two_pole_ ? v_[1] : v_[3];
  }
#endif

  // RK4 suppresses artificial high-frequency loop gain and phase error
  // from the midpoint solver when the ladder is near self-oscillation.
  float ProcessSmr4(float in, float ff) {
#if defined(AMBIKA_EXPERIMENTAL_ARM64_SMR4_NEON) && (defined(__aarch64__) || defined(__arm64__))
    #if defined(__linux__) && defined(__aarch64__)
    if (ambika::plugin::kArm64Smr4NeonEnabled)
      return ProcessSmr4Neon(in, ff);
    #else
    return ProcessSmr4Neon(in, ff);
    #endif
#endif
#if !defined(AMBIKA_EXPERIMENTAL_ARM64_SMR4_NEON) || !(defined(__aarch64__) || defined(__arm64__)) || (defined(__linux__) && defined(__aarch64__))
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
#endif
  }

  struct Biquad { float b0, b1, b2, a1, a2, z1, z2; };

  PreparationMode decimator_mode_, smoothing_mode_;
  double sample_rate_;
  double control_rate_;
  double core_rate_;
  int inner_;                        // core samples per Process() call
  int substeps_;
  int requested_substeps_;
  float step_;
  bool pair_law_ = false;
  bool pair_law_4p_ = false;
  PairInverseOwner pair_inv_svf_;
  PairInverseOwner pair_inv_4p_;
  Card card_;
  bool two_pole_;
  bool tuned_whistle_;
  bool level_match_;
  float level_gain_;                 // level match gain (1 when off)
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
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
  SvfMidpointOwner midpoint_table_;
  SvfMidpointLookup midpoint_lookup_;
#endif
  float v_[4];
  float s1_, s2_;
  Biquad dec_[kDecimatorSections];
  uint32_t noise_;
};

}  // namespace ambika_filters

#endif  // AMBIKA_PLUGIN_AMBIKA_FILTERS_H_
