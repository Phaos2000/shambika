// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "analog.h"

#include <algorithm>
#include <cmath>

namespace ambika {
namespace plugin {

namespace {

const double kPi = 3.14159265358979323846;
const float kDacVolts = ambika_filters::kDacVolts;

}  // namespace

void AnalogVoice::Init(double sample_rate, int oversampling) {
  sample_rate_ = sample_rate;
  oversampling_ = std::max(1, oversampling);
  const ambika_filters::Card card = filter_.card();
  const bool two_pole = filter_.two_pole();
  filter_.Init(sample_rate_, sample_rate_ / oversampling_, kSolverSteps);
  filter_.SetCard(card);
  filter_.SetTwoPole(two_pole);
  dc_coefficient_ = static_cast<float>(std::exp(-2.0 * kPi * 8.0 / sample_rate_));
  Reset();
}

void AnalogVoice::Reset() {
  dac_value_ = 0.0f;
  crush_counter_ = 0;
  filter_.Reset();
  dc_x_ = dc_y_ = 0.0f;
}

void AnalogVoice::SetCard(int card) {
  if (card < 0 || card >= ambika_filters::CARD_COUNT) {
    card = ambika_filters::CARD_SVF;
  }
  filter_.SetCard(static_cast<ambika_filters::Card>(card));
}

void AnalogVoice::SetFourPoleExtras(bool on, int pole_mix, int flavour) {
  filter_.SetExtras(on, static_cast<ambika_filters::PoleMixMode>(pole_mix),
                    static_cast<ambika_filters::Flavour>(flavour));
}

double AnalogVoice::CutoffToHz(double cutoff_cv) {
  return ambika_filters::CutoffToHz(ambika_filters::CARD_SVF, cutoff_cv);
}

void AnalogVoice::Process(const uint8_t* samples, int num_samples,
                          uint8_t cutoff, uint8_t resonance, uint8_t mode,
                          uint8_t vca, uint8_t crush, float* out) {
  if (crush == 0) {
    crush = 1;
  }
  filter_.SetControls(cutoff, resonance, mode, vca * (1.0f / 255.0f));

  for (int i = 0; i < num_samples; ++i) {
    // DAC: the voicecard only refreshes the DAC every `crush` samples.
    if (++crush_counter_ >= crush) {
      crush_counter_ = 0;
      dac_value_ = (static_cast<float>(samples[i]) - 128.0f) *
                   (kDacVolts / 128.0f);
    }

    // The RC-smoothed control voltages move once per native sample.
    filter_.Tick();

    for (int j = 0; j < oversampling_; ++j) {
      const float y = filter_.Process(dac_value_) * (1.0f / kDacVolts);

      // DC blocker.
      const float dc = y - dc_x_ + dc_coefficient_ * dc_y_;
      dc_x_ = y;
      dc_y_ = dc;
      *out++ += dc;
    }
  }
}

}  // namespace plugin
}  // namespace ambika
