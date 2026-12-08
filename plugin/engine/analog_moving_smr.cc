// Six homogeneous SMR4 voices only. All other configurations continue
// through the frozen RenderSix implementation; never mutate on a declined span.
// Baseline ISA: AVX2 capability is checked by ProcessBatch before this call.
#include "analog.h"
#include <algorithm>

namespace ambika {
namespace plugin {

bool AnalogVoice::TryRenderMovingSmr6(AnalogVoice* const* voices,
                                      const Block* const* blocks,
                                      int num_samples) {
  const int os = voices[0]->oversampling_;
  if (os <= 0 || os > 4 || num_samples <= 0) return false;
  bool settled = true;
  bool nonzero_resonance = false;
  for (int k = 0; k < 6; ++k) {
    settled &= voices[k]->filter_.ControlsSettled();
    nonzero_resonance |= blocks[k]->resonance != 0;
  }
  if (settled || !nonzero_resonance) return false;
  ambika_filters::VoiceFilter* filters[6];
  uint8_t crush[6];
  float* out[6];
  for (int k = 0; k < 6; ++k) {
    filters[k] = &voices[k]->filter_;
    crush[k] = blocks[k]->crush ? blocks[k]->crush : 1;
    out[k] = blocks[k]->out;
  }
  for (int i = 0; i < num_samples; i += 16) {
    const int ticks = std::min(16, num_samples - i);
    float input[16 * 6] = {}, output[16 * 4 * 6];
    for (int t = 0; t < ticks; ++t)
      for (int k = 0; k < 6; ++k) {
        voices[k]->UpdateDac(blocks[k]->samples[i + t], crush[k]);
        input[t * 6 + k] = voices[k]->dac_value_;
      }
    const bool processed = ambika_filters::VoiceFilter::ProcessMovingSmr6(
        filters, input, output, ticks * os, os);
    if (!processed) {
      // Same scalar handoff as the rebase, including one Tick per native frame.
      for (int t = 0; t < ticks; ++t) {
        for (int k = 0; k < 6; ++k) filters[k]->Tick();
        for (int j = 0; j < os; ++j)
          for (int k = 0; k < 6; ++k)
            output[(t * os + j) * 6 + k] = filters[k]->Process(input[t * 6 + k]);
      }
    }
    for (int n = 0; n < ticks * os; ++n)
      for (int k = 0; k < 6; ++k)
        *out[k]++ += output[n * 6 + k] * (1.0f / ambika_filters::kDacVolts);
  }
  return true;
}

}  // namespace plugin
}  // namespace ambika
