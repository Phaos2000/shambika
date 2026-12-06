// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "analog.h"
#include "dsp_cpu.h"

#include <algorithm>
#include <cmath>


namespace ambika {
namespace plugin {

namespace {

const double kPi = 3.14159265358979323846;
const float kDacVolts = ambika_filters::kDacVolts;



}  // namespace

bool AnalogVoice::Avx2BatchEnabled() { return DspAvx2Enabled(); }

void AnalogVoice::Init(double sample_rate, int oversampling) {
  sample_rate_ = sample_rate;
  oversampling_ = std::max(1, oversampling);
  const ambika_filters::Card card = filter_.card();
  const bool two_pole = filter_.two_pole();
  filter_.Init(sample_rate_, sample_rate_ / oversampling_, kSolverSteps);
  filter_.SetCard(card);
  filter_.SetTwoPole(two_pole);
  Reset();
}

void AnalogVoice::Reset() {
  dac_value_ = 0.0f;
  crush_counter_ = 0;
  silent_samples_ = 0;
  filter_.Reset();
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

void AnalogVoice::UpdateDac(uint8_t sample, uint8_t crush) {
  if (++crush_counter_ >= crush) {
    crush_counter_ = 0;
    dac_value_ = (static_cast<float>(sample) - 128.0f) * (kDacVolts / 128.0f);
  }
}

void AnalogVoice::AdvanceDac(uint8_t sample, uint8_t crush) {
  UpdateDac(sample, crush);
  filter_.Tick();
}

bool AnalogVoice::PrepareBlock(const Block& block, int num_samples) {
  filter_.SetControls(block.cutoff, block.resonance, block.mode,
                      block.vca * (1.0f / 255.0f));
  // Preserve the scalar silent hold, including DAC and control progression.
  if (block.vca == 0 && filter_.Silent()) {
    if (silent_samples_ >= kSilentHold) {
      const uint8_t crush = block.crush ? block.crush : 1;
      if (filter_.ControlsSettled() && num_samples > 0) {
        // With all RC controls settled Tick is a no-op. Only the last
        // DAC write and the residual crush counter survive this silent span.
        const int first = std::max(1, int(crush) - int(crush_counter_));
        if (num_samples < first) {
          crush_counter_ += num_samples;
        } else {
          const int tail = crush == 1 ? 0 : (num_samples - first) % crush;
          dac_value_ = (static_cast<float>(block.samples[num_samples - tail - 1]) -
                        128.0f) * (kDacVolts / 128.0f);
          crush_counter_ = static_cast<uint8_t>(tail);
        }
      } else {
        for (int i = 0; i < num_samples; ++i) AdvanceDac(block.samples[i], crush);
      }
      return false;
    }
    silent_samples_ += num_samples;
  } else {
    silent_samples_ = 0;
  }
  return true;
}

void AnalogVoice::RenderPrepared(const Block& block, int num_samples) {
  const uint8_t crush = block.crush ? block.crush : 1;
  float* out = block.out;
  for (int i = 0; i < num_samples; ++i) {
    AdvanceDac(block.samples[i], crush);
    for (int j = 0; j < oversampling_; ++j) {
      *out++ += filter_.Process(dac_value_) * (1.0f / kDacVolts);
    }
  }
}

bool AnalogVoice::Process(const uint8_t* samples, int num_samples,
                          uint8_t cutoff, uint8_t resonance, uint8_t mode,
                          uint8_t vca, uint8_t crush, float* out) {
  const Block block{samples, cutoff, resonance, mode, vca, crush, out};
  if (!PrepareBlock(block, num_samples)) return false;
  RenderPrepared(block, num_samples);
  return true;
}

template<int count, bool svf>
void AnalogVoice::RenderFour(AnalogVoice* const* voices,
                             const Block* const* blocks, int num_samples) {
  ambika_filters::VoiceFilter* filters[4];
  uint8_t crush[4];
  float* out[4];
  for (int k = 0; k < count; ++k) {
    filters[k] = &voices[k]->filter_;
    crush[k] = blocks[k]->crush ? blocks[k]->crush : 1;
    out[k] = blocks[k]->out;
  }
  for (int i = 0; i < num_samples; ++i) {
    float input[4] = {}, output[4];
    for (int k = 0; k < count; ++k) {
      voices[k]->AdvanceDac(blocks[k]->samples[i], crush[k]);
      input[k] = voices[k]->dac_value_;
    }
    for (int j = 0; j < voices[0]->oversampling_; ++j) {
      if constexpr (svf)
        ambika_filters::VoiceFilter::ProcessSvfBatch<count>(filters, input, output);
      else
        ambika_filters::VoiceFilter::ProcessFour<count>(filters, input, output);
      for (int k = 0; k < count; ++k) *out[k]++ += output[k] * (1.0f / kDacVolts);
    }
  }
}

template<bool four_pole, bool mission, int Count>
void AnalogVoice::RenderSix(AnalogVoice* const* voices, const Block* const* blocks, int num_samples) {
  ambika_filters::VoiceFilter* filters[6];
  uint8_t crush[6];
  float* out[6];
  for (int k = 0; k < Count; ++k) {
    filters[k] = &voices[k]->filter_;
    crush[k] = blocks[k]->crush ? blocks[k]->crush : 1;
    out[k] = blocks[k]->out;
  }
  // Unused SIMD lanes may read a valid state, but kernels only update Count lanes.
  for (int k = Count; k < 6; ++k) filters[k] = filters[0]; 
  const int os = voices[0]->oversampling_;
  bool settled = os > 0 && os <= 4;
  for (int k = 0; k < Count; ++k) settled &= filters[k]->ControlsSettled();
  if (settled) {
    for (int i = 0; i < num_samples; i += 16) {
      const int ticks = std::min(16, num_samples - i);
      float input[16 * 6] = {}, output[16 * 4 * 6];
      for (int t = 0; t < ticks; ++t)
        for (int k = 0; k < Count; ++k) {
          voices[k]->UpdateDac(blocks[k]->samples[i + t], crush[k]);
          input[t * 6 + k] = voices[k]->dac_value_;
        }
      bool processed;
      if constexpr (mission)
        processed = ambika_filters::VoiceFilter::ProcessMissionSix<Count>(filters, input, output, ticks * os, os, ambika_filters::ZenerClamp);
      else if constexpr (four_pole)
        processed = ambika_filters::VoiceFilter::Process4PSix<Count>(filters, input, output, ticks * os, os, ambika_filters::ZenerClamp);
      else
        processed = ambika_filters::VoiceFilter::ProcessSix<Count>(filters, input, output, ticks * os, os);
      if (!processed)
        for (int n = 0; n < ticks * os; ++n)
          for (int k = 0; k < Count; ++k) output[n * 6 + k] = filters[k]->Process(input[(n / os) * 6 + k]);
      for (int n = 0; n < ticks * os; ++n)
        for (int k = 0; k < Count; ++k) *out[k]++ += output[n * 6 + k] * (1.0f / kDacVolts);
    }
    return;
  }
  for (int i = 0; i < num_samples; ++i) {
    float input[6] = {}, output[6 * 4];
    for (int k = 0; k < Count; ++k) {
      voices[k]->AdvanceDac(blocks[k]->samples[i], crush[k]);
      input[k] = voices[k]->dac_value_;
    }
    for (int j = 0; j < voices[0]->oversampling_;) {
      const int span = std::min(4, voices[0]->oversampling_ - j);
      bool processed;
      if constexpr (mission)
        processed = ambika_filters::VoiceFilter::ProcessMissionSix<Count>(filters, input, output, span, span, ambika_filters::ZenerClamp);
      else if constexpr (four_pole)
        processed = ambika_filters::VoiceFilter::Process4PSix<Count>(filters, input, output, span, span, ambika_filters::ZenerClamp);
      else
        processed = ambika_filters::VoiceFilter::ProcessSix<Count>(filters, input, output, span, span);
      if (!processed)
        for (int n = 0; n < span; ++n)
          for (int k = 0; k < Count; ++k) output[n * 6 + k] = filters[k]->Process(input[k]);
      for (int n = 0; n < span; ++n)
        for (int k = 0; k < Count; ++k) *out[k]++ += output[n * 6 + k] * (1.0f / kDacVolts);
      j += span;
    }
  }
}
template<int Count>
void AnalogVoice::RenderSvfSix(AnalogVoice* const* voices, const Block* const* blocks, int num_samples) {
  ambika_filters::VoiceFilter* filters[6];
  uint8_t crush[6];
  float* out[6];
  for (int k = 0; k < Count; ++k) {
    filters[k] = &voices[k]->filter_;
    crush[k] = blocks[k]->crush ? blocks[k]->crush : 1;
    out[k] = blocks[k]->out;
  }
  // Unused SIMD lanes may read a valid state, but kernels only update Count lanes.
  for (int k = Count; k < 6; ++k) filters[k] = filters[0]; 
  const int os = voices[0]->oversampling_;
  bool settled = os > 0 && os <= 4;
  for (int k = 0; k < Count; ++k) settled &= filters[k]->ControlsSettled();
  if (settled) {
    for (int i = 0; i < num_samples; i += 16) {
      const int ticks = std::min(16, num_samples - i);
      float input[16 * 6] = {}, output[16 * 4 * 6];
      for (int t = 0; t < ticks; ++t)
        for (int k = 0; k < Count; ++k) {
          voices[k]->UpdateDac(blocks[k]->samples[i + t], crush[k]);
          input[t * 6 + k] = voices[k]->dac_value_;
        }
      bool processed;
      processed = ambika_filters::VoiceFilter::ProcessSvfSix<Count>(filters, input, output, ticks * os, os, ambika_filters::ZenerClamp);
      if (!processed)
        for (int n = 0; n < ticks * os; ++n)
          for (int k = 0; k < Count; ++k) output[n * 6 + k] = filters[k]->Process(input[(n / os) * 6 + k]);
      for (int n = 0; n < ticks * os; ++n)
        for (int k = 0; k < Count; ++k) *out[k]++ += output[n * 6 + k] * (1.0f / kDacVolts);
    }
    return;
  }
  for (int i = 0; i < num_samples; ++i) {
    float input[6] = {}, output[6 * 4];
    for (int k = 0; k < Count; ++k) {
      voices[k]->AdvanceDac(blocks[k]->samples[i], crush[k]);
      input[k] = voices[k]->dac_value_;
    }
    for (int j = 0; j < voices[0]->oversampling_;) {
      const int span = std::min(4, voices[0]->oversampling_ - j);
      if (!ambika_filters::VoiceFilter::ProcessSvfSix<Count>(filters, input, output, span, span, ambika_filters::ZenerClamp))
        for (int n = 0; n < span; ++n)
          for (int k = 0; k < Count; ++k) output[n * 6 + k] = filters[k]->Process(input[k]);
      for (int n = 0; n < span; ++n)
        for (int k = 0; k < Count; ++k) *out[k]++ += output[n * 6 + k] * (1.0f / kDacVolts);
      j += span;
    }
  }
}
void AnalogVoice::ProcessBatch(AnalogVoice* voices, const Block* blocks,
                               int count, int num_samples, bool* sounding) {
  const int group_limit = DspAvx2Enabled() ? 6 : 4;
  AnalogVoice* group[6];
  const Block* inputs[6];
  int size = 0;
  AnalogVoice* svf_group[6];
  const Block* svf_inputs[6];
  int svf_size = 0;
  AnalogVoice* fourp_group[6];
  const Block* fourp_inputs[6];
  int fourp_size = 0;
  AnalogVoice* mission_group[6][6];
  const Block* mission_inputs[6][6];
  int mission_size[6] = {};
  int mission_group_count = 0;
  for (int i = 0; i < count; ++i) {
    AnalogVoice& voice = voices[i];
    const Block& block = blocks[i];
    sounding[i] = voice.PrepareBlock(block, num_samples);
    if (!sounding[i]) continue;
#if defined(_M_X64) || defined(__SSE2__)
    if (group_limit == 6 && voice.filter_.MissionBatchEligible()) {
      int mode = 0;
      for (; mode < mission_group_count; ++mode) {
        if (!mission_size[mode]) break;
        const auto* first = mission_group[mode][0];
#if defined(AMBIKA_MIXED_MISSION_BATCH)
        // One batch for all Mission settings at this oversampling: the kernel
        // takes pole mix and flavour per lane (ProcessMissionMixedImpl), but
        // one core rate, so 1.5x and 2x voices go to separate batches.
        if (voice.oversampling_ == first->oversampling_ &&
            voice.filter_.MissionCoreRate() == first->filter_.MissionCoreRate()) break;
#else
        if (voice.oversampling_ == first->oversampling_ &&
            voice.filter_.MissionPoleMixMode() == first->filter_.MissionPoleMixMode() &&
            voice.filter_.MissionFlavour() == first->filter_.MissionFlavour()) break;
#endif
      }
      if (mode < 6) {
        if (mode == mission_group_count) ++mission_group_count;
        int& n = mission_size[mode];
        mission_group[mode][n] = &voice;
        mission_inputs[mode][n++] = &block;
        if (n == 6) {
          RenderSix<false, true>(mission_group[mode], mission_inputs[mode], num_samples);
          n = 0;
        }
        continue;
      }
    }
    if (group_limit == 6 && voice.filter_.Plain4PBatchEligible() &&
        (fourp_size == 0 || voice.oversampling_ == fourp_group[0]->oversampling_)) {
      fourp_group[fourp_size] = &voice;
      fourp_inputs[fourp_size++] = &block;
      if (fourp_size == 6) {
        RenderSix<true>(fourp_group, fourp_inputs, num_samples);
        fourp_size = 0;
      }
      continue;
    }
    if (voice.card() == ambika_filters::CARD_SMR4 &&
        (size == 0 || voice.oversampling_ == group[0]->oversampling_)) {
      group[size] = &voice;
      inputs[size++] = &block;
      if (size == group_limit) {
        if (DspAvx2Enabled()) RenderSix(group, inputs, num_samples);
        else RenderFour<4>(group, inputs, num_samples);
        size = 0;
      }
      continue;
    }
    if (voice.card() == ambika_filters::CARD_SVF &&
        (svf_size == 0 || voice.oversampling_ == svf_group[0]->oversampling_)) {
      svf_group[svf_size] = &voice;
      svf_inputs[svf_size++] = &block;
      if (svf_size == group_limit) {
        if (DspAvx2Enabled()) RenderSvfSix(svf_group, svf_inputs, num_samples);
        else RenderFour<4, true>(svf_group, svf_inputs, num_samples);
        svf_size = 0;
      }
      continue;
    }
#endif
    voice.RenderPrepared(block, num_samples);
  }
  switch (fourp_size) {
    case 2: RenderSix<true, false, 2>(fourp_group, fourp_inputs, num_samples); break;
    case 3: RenderSix<true, false, 3>(fourp_group, fourp_inputs, num_samples); break;
    case 4: RenderSix<true, false, 4>(fourp_group, fourp_inputs, num_samples); break;
    case 5: RenderSix<true, false, 5>(fourp_group, fourp_inputs, num_samples); break;
    case 1: fourp_group[0]->RenderPrepared(*fourp_inputs[0], num_samples); break;
    default: break;
  }
  for (int mode = 0; mode < mission_group_count; ++mode) {
  switch (mission_size[mode]) {
    case 2: RenderSix<false, true, 2>(mission_group[mode], mission_inputs[mode], num_samples); break;
    case 3: RenderSix<false, true, 3>(mission_group[mode], mission_inputs[mode], num_samples); break;
    case 4: RenderSix<false, true, 4>(mission_group[mode], mission_inputs[mode], num_samples); break;
    case 5: RenderSix<false, true, 5>(mission_group[mode], mission_inputs[mode], num_samples); break;
    case 1: if (mission_group[mode][0]->filter_.MissionFlavour() <= ambika_filters::FLAVOUR_MS) RenderSix<false, true, 1>(mission_group[mode], mission_inputs[mode], num_samples); else mission_group[mode][0]->RenderPrepared(*mission_inputs[mode][0], num_samples); break;
    default: break;
  }

  }
  if (group_limit == 6 && size >= 2) {
    switch (size) {
      case 2: RenderSix<false, false, 2>(group, inputs, num_samples); break;
      case 3: RenderSix<false, false, 3>(group, inputs, num_samples); break;
      case 4: RenderSix<false, false, 4>(group, inputs, num_samples); break;
      case 5: RenderSix<false, false, 5>(group, inputs, num_samples); break;
    }
  } else if (size >= 4) {
    RenderFour<4>(group, inputs, num_samples);
    if (size == 5) group[4]->RenderPrepared(*inputs[4], num_samples);
  } else if (size == 3) RenderFour<3>(group, inputs, num_samples);
  else if (size == 2) RenderFour<2>(group, inputs, num_samples);
  else if (size == 1) group[0]->RenderPrepared(*inputs[0], num_samples);

  // SSE fallback retains the original rate-dependent grouping.
  if (group_limit == 6 && svf_size >= 2) {
    switch (svf_size) {
      case 2: RenderSvfSix<2>(svf_group, svf_inputs, num_samples); break;
      case 3: RenderSvfSix<3>(svf_group, svf_inputs, num_samples); break;
      case 4: RenderSvfSix<4>(svf_group, svf_inputs, num_samples); break;
      case 5: RenderSvfSix<5>(svf_group, svf_inputs, num_samples); break;
    }
  } else if (svf_size >= 4) {
    RenderFour<4, true>(svf_group, svf_inputs, num_samples);
    for (int k = 4; k < svf_size; ++k) svf_group[k]->RenderPrepared(*svf_inputs[k], num_samples);
  } else if (svf_size == 3 && svf_group[0]->oversampling_ == 2)
    RenderFour<3, true>(svf_group, svf_inputs, num_samples);
  else
    for (int k = 0; k < svf_size; ++k) svf_group[k]->RenderPrepared(*svf_inputs[k], num_samples);
}

}  // namespace plugin
}  // namespace ambika
