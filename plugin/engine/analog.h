// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Analog back end of one voicecard: DAC, VCF and VCA.
//
// This is not Ambika firmware. On the hardware these stages are analog
// circuits driven by the voicecard microcontroller:
// - the 8-bit sample goes to a 12-bit DAC, refreshed every `crush` samples;
// - cutoff and resonance are PWM outputs smoothed by RC filters into CVs;
// - the VCA level is written to the DAC's second channel once per block.
//
// The filter is one of the three Ambika voicecards (SVF, 4P, SMR4), modelled
// from the schematics in ambika_filters.h. The hardware is built with one
// card type per voice, so the card is a property of the voice, not the patch.

#ifndef AMBIKA_PLUGIN_ANALOG_H_
#define AMBIKA_PLUGIN_ANALOG_H_

#include <stdint.h>

#include "ambika_filters.h"

namespace ambika {
namespace plugin {

class AnalogVoice {
 public:
  // Solver steps per output sample for the 4P and SMR4 ladders.
  static constexpr int kSolverSteps = 2;

  // sample_rate is the rate at which Process() runs (oversample x native).
  void Init(double sample_rate, int oversampling);

  // Converts one control block of 8-bit voicecard samples into
  // num_samples * oversampling analog samples, added to out. Returns false
  // when the voice is silent and nothing was added (out is unchanged).
  bool Process(const uint8_t* samples, int num_samples,
               uint8_t cutoff, uint8_t resonance, uint8_t mode,
               uint8_t vca, uint8_t crush, float* out);

  // Batch independent voice cards at the same rate. Outputs retain original
  // voice order; SIMD groups sounding SMR4 and SVF cards separately.
  struct Block {
    const uint8_t* samples;
    uint8_t cutoff, resonance, mode, vca, crush;
    float* out;
  };
  static void ProcessBatch(AnalogVoice* voices, const Block* blocks,
                           int count, int num_samples, bool* sounding);

  // True only when the AVX2 implementation is built and supported by the CPU/OS.
  static bool Avx2BatchEnabled();

  void Reset();

  // Which voicecard this voice is: 0 = SVF, 1 = 4P, 2 = SMR4.
  void SetCard(int card);
  int card() const { return filter_.card(); }

  // SMR4 hardware jumper: 2-pole instead of 4-pole output.
  void SetTwoPole(bool on) { filter_.SetTwoPole(on); }
  bool two_pole() const { return filter_.two_pole(); }

  // Shruthi 4-Pole Mission modes and flavours on the 4P card (an addition).
  void SetFourPoleExtras(bool on, int pole_mix, int flavour);
  // Lets Liquid/Wobbly run the 4PM core at 1.5x (see VoiceFilter).
  void SetMissionRateCut(bool on) { filter_.SetMissionRateCut(on); }

  // Self-oscillation of the 4P and SMR4 in tune with the cutoff (an addition).
  void SetTunedWhistle(bool on) { filter_.SetTunedWhistle(on); }

  // Self-oscillation at the SVF card's level on every card (an addition).
  void SetLevelMatch(bool on) { filter_.SetLevelMatch(on); }

  // Cutoff frequency for an 8-bit cutoff CV. 2 steps per semitone, so the
  // firmware's note tracking (pitch added to cutoff) tracks the keyboard.
  // This is the SVF card's law (CV 120 is 406 Hz); see ambika_filters.h for
  // the other cards.
  static double CutoffToHz(double cutoff_cv);

 private:
  bool PrepareBlock(const Block& block, int num_samples);
  void UpdateDac(uint8_t sample, uint8_t crush);
  void AdvanceDac(uint8_t sample, uint8_t crush);
  void RenderPrepared(const Block& block, int num_samples);
  template<bool four_pole = false, bool mission = false, int Count = 6>
  static void RenderSix(AnalogVoice* const* voices, const Block* const* blocks, int num_samples);
  template<int Count = 6>
  static void RenderSvfSix(AnalogVoice* const* voices, const Block* const* blocks, int num_samples);
  template<int count, bool svf = false>
  static void RenderFour(AnalogVoice* const* voices, const Block* const* blocks,
                         int num_samples);

  double sample_rate_ = 78400.0;
  int oversampling_ = 2;

  // DAC state, volts.
  float dac_value_ = 0.0f;
  uint8_t crush_counter_ = 0;

  ambika_filters::VoiceFilter filter_;

  // Native samples the voice has been silent for (VCA shut, output gone).
  // After kSilentHold the filter model is no longer run until the VCA opens.
  static constexpr int kSilentHold = 7840;   // 0.2 s at 39.2 kHz
  int silent_samples_ = 0;

  // DC blocker on the output (the hardware is AC-coupled).
};

}  // namespace plugin
}  // namespace ambika

#endif  // AMBIKA_PLUGIN_ANALOG_H_
