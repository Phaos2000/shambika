#include "ambika_filters.h"

#if defined(_M_AVX2) || defined(__AVX2__)
#include <immintrin.h>
#include "pair_limit_avx2.h"
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
#include "svf_midpoint_avx2.h"
#endif
#include <limits>
#endif

namespace ambika_filters {

// Isolated AVX2 implementations. Only entered after runtime CPU/OS checks.
// All active lanes keep the original scalar/SSE arithmetic order.
// Each ladder has two voices. Pack the four stages of each pair as
// [stage0A, stage0B, stage1A, stage1B, stage2A, stage2B, stage3A, stage3B].
// The feedback saturator and VCA use the same rational curve on both cards,
// so evaluate them once for the four voices, with the card-specific scales.
template<bool Moving>
bool VoiceFilter::ProcessMixedLadderPairs(VoiceFilter* const* f, const float* input,
                                         float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
  if constexpr (!Moving) if (AllLoopGainsZero<4>(f))
    return ProcessMixedLadderBatch<false, true>(f, input, output, samples, input_hold);
#endif
  return ProcessMixedLadderBatch<Moving, false>(f, input, output, samples, input_hold);
}

template<bool Moving, bool ZeroFeedback>
bool VoiceFilter::ProcessMixedLadderBatch(VoiceFilter* const* f, const float* input,
                                         float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
  if (f[0]->card_ != CARD_SMR4 || f[1]->card_ != CARD_SMR4 ||
      f[2]->card_ != CARD_4P || f[3]->card_ != CARD_4P ||
      f[2]->pair_inv_4p_.get() != f[3]->pair_inv_4p_.get()) return false;
  for (int j = 1; j < 4; ++j) {
    if (f[j]->core_rate_ != f[0]->core_rate_ || f[j]->inner_ != f[0]->inner_ ||
        f[j]->step_ != f[0]->step_ || f[j]->substeps_ != f[0]->substeps_ ||
        !(f[j]->decimator_mode_ == f[0]->decimator_mode_)) return false;
  }
  struct alignas(16) Controls { float w[4], k[4], vca[4], level[4]; };
  Controls frames[Moving ? 16 : 1];
  if constexpr (Moving) {
    if (input_hold <= 0 || samples <= 0 || (samples - 1) / input_hold >= 16) return false;
    const int count = 1 + (samples - 1) / input_hold;
    for (int t = 0; t < count; ++t) {
      for (int j = 0; j < 4; ++j) {
        auto& q = *f[j];
#if defined(__linux__) && defined(__x86_64__) && defined(__GNUC__) && !defined(__clang__)
        q.TickMixedInline();
#else
        q.Tick();
#endif
        frames[t].w[j] = q.w_;
        frames[t].k[j] = q.k_;
        frames[t].vca[j] = q.vca_gain_;
        frames[t].level[j] = q.level_gain_;
      }
    }
  }
  const auto pack = [&](auto get) {
    return _mm_setr_ps(get(*f[0]), get(*f[1]), get(*f[2]), get(*f[3]));
  };
  const auto load_stages = [&](int j) {
    return _mm256_setr_ps(f[j]->v_[0], f[j+1]->v_[0], f[j]->v_[1], f[j+1]->v_[1],
                          f[j]->v_[2], f[j+1]->v_[2], f[j]->v_[3], f[j+1]->v_[3]);
  };
  const auto broadcast_pair = [](__m128 pair) {
    const __m128 lanes = _mm_movelh_ps(pair, pair);
    return _mm256_insertf128_ps(_mm256_castps128_ps256(lanes), lanes, 1);
  };
  const auto b = [](float x) { return _mm_set1_ps(x); };
  const auto B = [](float x) { return _mm256_set1_ps(x); };
  const auto tanh4 = [&](__m128 x) {
    const __m128 x2 = _mm_mul_ps(x, x);
    const __m128 n = _mm_mul_ps(x, _mm_add_ps(b(135135.f), _mm_mul_ps(x2, _mm_add_ps(b(17325.f), _mm_mul_ps(x2, _mm_add_ps(b(378.f), x2))))));
    const __m128 d = _mm_add_ps(b(135135.f), _mm_mul_ps(x2, _mm_add_ps(b(62370.f), _mm_mul_ps(x2, _mm_add_ps(b(3150.f), _mm_mul_ps(x2, b(28.f)))))));
    return _mm_blendv_ps(_mm_div_ps(n, d), _mm_or_ps(_mm_and_ps(x, b(-0.f)), b(1.f)),
                         _mm_cmpgt_ps(_mm_andnot_ps(b(-0.f), x), b(4.97f)));
  };
  const auto tanh8 = [&](__m256 x, __m256 x2) {
    const __m256 n = _mm256_mul_ps(x, _mm256_add_ps(B(135135.f), _mm256_mul_ps(x2, _mm256_add_ps(B(17325.f), _mm256_mul_ps(x2, _mm256_add_ps(B(378.f), x2))))));
    const __m256 d = _mm256_add_ps(B(135135.f), _mm256_mul_ps(x2, _mm256_add_ps(B(62370.f), _mm256_mul_ps(x2, _mm256_add_ps(B(3150.f), _mm256_mul_ps(x2, B(28.f)))))));
    return _mm256_blendv_ps(_mm256_div_ps(n, d), _mm256_or_ps(_mm256_and_ps(x, B(-0.f)), B(1.f)),
                            _mm256_cmp_ps(_mm256_andnot_ps(B(-0.f), x), B(4.97f), _CMP_GT_OQ));
  };
  const float smr_feedback = kThermal2 / 0.0909f;
  const float four_feedback = kThermal2 / kFourPoleFeedbackDivider;
  const __m128 feedback_scale = _mm_setr_ps(smr_feedback, smr_feedback, four_feedback, four_feedback);
  const __m128 feedforward_ratio = _mm_setr_ps(0.237f, 0.237f, kFourPoleFeedforwardRatio, kFourPoleFeedforwardRatio);
  __m128 feedback_gain = _mm_mul_ps(pack([](const auto& q){return q.k_;}), feedback_scale);
  const __m128 w = pack([](const auto& q){return q.w_;});
  __m256 smr_w = broadcast_pair(_mm_mul_ps(w, b(kThermal2 / 0.0211f)));
  __m256 four_w = broadcast_pair(_mm_xor_ps(_mm_movehl_ps(w, w), b(-0.f)));
  const __m256 step = B(f[0]->step_);
  const __m256 half = B(0.5f * f[0]->step_);
  const __m256 sixth = B(f[0]->step_ / 6.f);
  const __m128 ff_coeff = pack([](const auto& q){return q.ff_coeff_;});
  const __m128 vca_scale = pack([](const auto& q){return q.vca_scale_;});
  const __m128 vca_inv = pack([](const auto& q){return q.vca_inv_scale_;});
  __m128 vca_gain = pack([](const auto& q){return q.vca_gain_;});
  __m128 level_gain = pack([](const auto& q){return q.level_gain_;});
  const __m128 lp_coeff = pack([](const auto& q){return q.out_lp_coeff_;});
  const __m256d hp_coeff = _mm256_setr_pd(f[0]->out_hp_coeff_, f[1]->out_hp_coeff_, f[2]->out_hp_coeff_, f[3]->out_hp_coeff_);
  const __m128 tap_mask = _mm_castsi128_ps(_mm_setr_epi32(f[0]->two_pole_ ? -1 : 0,
                                                              f[1]->two_pole_ ? -1 : 0, 0, 0));
  __m128 ff_low = pack([](const auto& q){return q.ff_low_;});
  __m128 out_lp = pack([](const auto& q){return q.out_lp_;});
  __m256d out_hp = _mm256_setr_pd(f[0]->out_hp_low_, f[1]->out_hp_low_, f[2]->out_hp_low_, f[3]->out_hp_low_);
  __m128 z1[kDecimatorSections], z2[kDecimatorSections];
  if (f[0]->inner_ != 1) for (int k = 0; k < kDecimatorSections; ++k) {
    z1[k] = pack([&](const auto& q){return q.dec_[k].z1;});
    z2[k] = pack([&](const auto& q){return q.dec_[k].z2;});
  }
  struct Ladders { __m256 smr, four; };
  Ladders v{load_stages(0), load_stages(2)};
  const __m256i predecessors = _mm256_setr_epi32(0, 1, 0, 1, 2, 3, 4, 5);
  const auto last_stages = [] (Ladders y) {
    return _mm_shuffle_ps(_mm256_extractf128_ps(y.smr, 1), _mm256_extractf128_ps(y.four, 1), _MM_SHUFFLE(3, 2, 3, 2));
  };
  const auto advance = [](Ladders base, __m256 scale, Ladders increment) -> Ladders {
    return {_mm256_add_ps(base.smr, _mm256_mul_ps(scale, increment.smr)),
            _mm256_add_ps(base.four, _mm256_mul_ps(scale, increment.four))};
  };
  const auto rail = [&](__m256 x) { return _mm256_min_ps(B(6.5f), _mm256_max_ps(B(-6.5f), x)); };
  int tick = 0;
  for (int sample = 0, held = 0; sample < samples; ++sample) {
    if constexpr (Moving) {
      if (held == 0) {
        const auto& frame = frames[tick++];
        const __m128 cutoff = _mm_load_ps(frame.w);
        smr_w = broadcast_pair(_mm_mul_ps(cutoff, b(kThermal2 / 0.0211f)));
        four_w = broadcast_pair(_mm_xor_ps(_mm_movehl_ps(cutoff, cutoff), b(-0.f)));
        feedback_gain = _mm_mul_ps(_mm_load_ps(frame.k), feedback_scale);
        vca_gain = _mm_load_ps(frame.vca);
        level_gain = _mm_load_ps(frame.level);
      }
    }
    float coupled[4], raw[4];
    for (int j = 0; j < 4; ++j) {
      auto& q = *f[j];
      q.noise_ = q.noise_ * 1664525u + 1013904223u;
      raw[j] = input[j] + static_cast<float>(static_cast<int32_t>(q.noise_)) * (1e-5f / 2147483648.f);
      q.in_hp_low_ += q.in_hp_coeff_ * (raw[j] - q.in_hp_low_);
      coupled[j] = raw[j] - static_cast<float>(q.in_hp_low_);
    }
    const __m128 audio = _mm_loadu_ps(coupled);
    const __m128 raw_input = _mm_loadu_ps(raw);
    __m128 y = _mm_setzero_ps();
    for (int c = 0; c < f[0]->inner_; ++c) {
      ff_low = _mm_add_ps(ff_low, _mm_mul_ps(ff_coeff, _mm_sub_ps(raw_input, ff_low)));
      const __m128 feedforward = _mm_mul_ps(feedforward_ratio, _mm_sub_ps(raw_input, ff_low));
      const auto derivative = [&](Ladders state) -> Ladders {
        const __m128 feedback = _mm_sub_ps(last_stages(state), feedforward);
        __m128 returned;
        if constexpr (ZeroFeedback)
          returned = _mm_and_ps(feedback, b(-0.f));  // +0 times the signed saturator
        else
          returned = _mm_mul_ps(feedback_gain, tanh4(_mm_div_ps(feedback, feedback_scale)));
        const __m128 first = _mm_sub_ps(audio, returned);
        const __m256 before_smr = _mm256_blend_ps(_mm256_permutevar8x32_ps(state.smr, predecessors),
                                                  _mm256_castps128_ps256(first), 3);
        const __m256 before_four = _mm256_blend_ps(_mm256_permutevar8x32_ps(state.four, predecessors),
                                                   _mm256_castps128_ps256(_mm_movehl_ps(first, first)), 3);
        const __m256 e = _mm256_mul_ps(_mm256_sub_ps(before_smr, state.smr), B(0.0211f / kThermal2));
        const __m256 e2 = _mm256_mul_ps(e, e);
        const __m256 asym = _mm256_div_ps(_mm256_mul_ps(B(0.02f), e2), _mm256_add_ps(B(1.f), e2));
        return {_mm256_mul_ps(smr_w, _mm256_add_ps(tanh8(e, e2), asym)),
                _mm256_mul_ps(four_w, _mm256_add_ps(before_four, state.four))};
      };
      for (int s = 0; s < f[0]->substeps_; ++s) {
        const Ladders a = derivative(v);
        const Ladders b2 = derivative(advance(v, half, a));
        const Ladders c3 = derivative(advance(v, half, b2));
        const Ladders d = derivative(advance(v, step, c3));
        const Ladders sum = advance(advance(a, B(2.f), b2), B(2.f), c3);
        v = advance(v, sixth, {_mm256_add_ps(sum.smr, d.smr), _mm256_add_ps(sum.four, d.four)});
        v.smr = rail(v.smr);
        __m256 first_stage = v.four;
        if (f[2]->pair_law_4p_) {
          first_stage = PairLimitAvx2(f[2]->pair_inv_4p_->data(), first_stage);
        } else {
          const __m256 magnitude = _mm256_andnot_ps(B(-0.f), first_stage);
          if (_mm256_movemask_ps(_mm256_cmp_ps(magnitude, B(4.3f), _CMP_GT_OQ)) & 3) {
            float pair[4];
            _mm_storeu_ps(pair, _mm256_castps256_ps128(first_stage));
            pair[0] = Continuous4PClamp(pair[0], f[2]->step_);
            pair[1] = Continuous4PClamp(pair[1], f[3]->step_);
            first_stage = _mm256_castps128_ps256(_mm_loadu_ps(pair));
          }
        }
        v.four = _mm256_blend_ps(rail(v.four), first_stage, 3);
      }
      const __m128 tap2 = _mm_movehl_ps(_mm256_castps256_ps128(v.smr), _mm256_castps256_ps128(v.smr));
      const __m128 filtered = _mm_blendv_ps(last_stages(v), tap2, tap_mask);
      out_hp = _mm256_add_pd(out_hp, _mm256_mul_pd(hp_coeff, _mm256_sub_pd(_mm256_cvtps_pd(filtered), out_hp)));
      const __m128 out = _mm_sub_ps(filtered, _mm256_cvtpd_ps(out_hp));
      const __m128 shaped = _mm_mul_ps(_mm_mul_ps(vca_scale, tanh4(_mm_mul_ps(out, vca_inv))), vca_gain);
      out_lp = _mm_add_ps(out_lp, _mm_mul_ps(lp_coeff, _mm_sub_ps(shaped, out_lp)));
      y = out_lp;
      if (f[0]->inner_ != 1) for (int k = 0; k < kDecimatorSections; ++k) {
        const auto& d = f[0]->dec_[k];
        const __m128 bx = _mm_mul_ps(b(d.b0), y);
        const __m128 next = _mm_add_ps(bx, z1[k]);
        z1[k] = _mm_add_ps(_mm_sub_ps(_mm_mul_ps(b(d.b1), y), _mm_mul_ps(b(d.a1), next)), z2[k]);
        z2[k] = _mm_sub_ps(bx, _mm_mul_ps(b(d.a2), next));
        y = next;
      }
    }
    _mm_storeu_ps(output, _mm_mul_ps(y, level_gain));
    output += 6;
    if (++held == input_hold) { input += 6; held = 0; }
  }
  float smr[8], four[8];
  _mm256_storeu_ps(smr, v.smr);
  _mm256_storeu_ps(four, v.four);
  for (int k = 0; k < 4; ++k) for (int j = 0; j < 2; ++j) {
    f[j]->v_[k] = smr[2*k + j];
    f[2+j]->v_[k] = four[2*k + j];
  }
  const auto save = [&](auto put, __m128 value) {
    float lanes[4];
    _mm_storeu_ps(lanes, value);
    for (int j = 0; j < 4; ++j) put(*f[j], lanes[j]);
  };
  double hp[4]; _mm256_storeu_pd(hp, out_hp);
  for (int j = 0; j < 4; ++j) f[j]->out_hp_low_ = hp[j];
  save([](auto& q, float x){q.ff_low_ = x;}, ff_low);
  save([](auto& q, float x){q.out_lp_ = x;}, out_lp);
  if (f[0]->inner_ != 1) for (int k = 0; k < kDecimatorSections; ++k) {
    save([&](auto& q, float x){q.dec_[k].z1 = x;}, z1[k]);
    save([&](auto& q, float x){q.dec_[k].z2 = x;}, z2[k]);
  }
  return true;
#else
  return false;
#endif
}

template bool VoiceFilter::ProcessMixedLadderPairs<false>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessMixedLadderPairs<true>(VoiceFilter* const*, const float*, float*, int, int);

template<int Count>
bool VoiceFilter::ProcessSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
    if constexpr (Count == 6) {
      // Tick() runs outside each supplied span. Use the smoothed loop gains,
      // so a change of resonance keeps the ordinary RK4 path until fully settled.
      if (AllLoopGainsZero<Count>(f))
        return ProcessSmrBatch<Count, true>(f, input, output, samples, input_hold);
    }
#endif
    return ProcessSmrBatch<Count, false>(f, input, output, samples, input_hold);
}

bool VoiceFilter::ProcessMovingSmr6(VoiceFilter* const* filters, const float* input,
                                    float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
  if (filters[0]->substeps_ == 1) {
    if (input_hold == 4 && filters[0]->inner_ == 2)
      return ProcessSmrBatch<6, false, true, 2>(filters, input, output, samples, input_hold);
    if (input_hold == 2 && filters[0]->inner_ == 4)
      return ProcessSmrBatch<6, false, true, 4>(filters, input, output, samples, input_hold);
  }
#endif
  return ProcessSmrBatch<6, false, true>(filters, input, output, samples, input_hold);
}

template<int Count, bool ZeroFeedback, bool Moving, int FixedInner>
bool VoiceFilter::ProcessSmrBatch(VoiceFilter* const* f, const float* input,
                                  float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if (f[j]->card_ != CARD_SMR4 || f[j]->inner_ != f[0]->inner_ ||
          f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
          f[j]->core_rate_ != f[0]->core_rate_ ||
          !f[j]->SharedCoefficientsMatch(*f[0])) {
        return false;
      }
    }
    // Tick(), the DAC noise generator and input coupling are independent of
    // the RK4 state. Snapshot one short native span once, before the solver,
    // and keep each voice's audio state packed across control transitions.
    struct alignas(32) Controls { float w[8], k[8], vca[8], level[8]; };
    struct Inputs { __m256 raw, coupled; };
    Controls frames[Moving ? 16 : 1];
    Inputs source[Moving ? 64 : 1];
    if constexpr (Moving) {
      static_assert(Count == 6 && !ZeroFeedback);
      if (input_hold <= 0 || input_hold > 4 || samples <= 0 ||
          samples % input_hold != 0 || samples / input_hold > 16) return false;
      const int ticks = samples / input_hold;
      for (int t = 0; t < ticks; ++t) {
        auto& frame = frames[t];
        for (int j = 0; j < 6; ++j) {
          auto& filter = *f[j];
          filter.Tick();
          frame.w[j] = filter.w_;
          frame.k[j] = filter.k_;
          frame.vca[j] = filter.vca_gain_;
          frame.level[j] = filter.level_gain_;
        }
        // Inactive lanes need defined input for complete vector loads.
        frame.w[6] = frame.w[7] = frame.k[6] = frame.k[7] = 0.f;
        frame.vca[6] = frame.vca[7] = frame.level[6] = frame.level[7] = 0.f;
      }
      __m256i noise = _mm256_setr_epi32(f[0]->noise_, f[1]->noise_, f[2]->noise_, f[3]->noise_,
                                        f[4]->noise_, f[5]->noise_, 0, 0);
      const auto coeff_lo = _mm256_setr_pd(f[0]->in_hp_coeff_, f[1]->in_hp_coeff_,
                                           f[2]->in_hp_coeff_, f[3]->in_hp_coeff_);
      const auto coeff_hi = _mm_setr_pd(f[4]->in_hp_coeff_, f[5]->in_hp_coeff_);
      __m256d hp_lo = _mm256_setr_pd(f[0]->in_hp_low_, f[1]->in_hp_low_, f[2]->in_hp_low_, f[3]->in_hp_low_);
      __m128d hp_hi = _mm_setr_pd(f[4]->in_hp_low_, f[5]->in_hp_low_);
      const auto live = _mm256_setr_epi32(-1, -1, -1, -1, -1, -1, 0, 0);
      int write = 0;
      for (int t = 0; t < ticks; ++t) {
        const auto in = _mm256_maskload_ps(input + 6*t, live);
        for (int j = 0; j < input_hold; ++j) {
          noise = _mm256_add_epi32(_mm256_mullo_epi32(noise, _mm256_set1_epi32(1664525)),
                                   _mm256_set1_epi32(1013904223));
          const auto dither = _mm256_mul_ps(_mm256_cvtepi32_ps(noise), _mm256_set1_ps(1e-5f / 2147483648.f));
          const auto raw = _mm256_add_ps(in, dither);
          const auto raw_lo = _mm256_cvtps_pd(_mm256_castps256_ps128(raw));
          const auto raw_hi = _mm_cvtps_pd(_mm256_extractf128_ps(raw, 1));
          hp_lo = _mm256_add_pd(hp_lo, _mm256_mul_pd(coeff_lo, _mm256_sub_pd(raw_lo, hp_lo)));
          hp_hi = _mm_add_pd(hp_hi, _mm_mul_pd(coeff_hi, _mm_sub_pd(raw_hi, hp_hi)));
          const auto hp = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm256_cvtpd_ps(hp_lo)), _mm_cvtpd_ps(hp_hi), 1);
          source[write++] = {raw, _mm256_sub_ps(raw, hp)};
        }
      }
      alignas(32) uint32_t rng[8];
      _mm256_store_si256(reinterpret_cast<__m256i*>(rng), noise);
      double hp[6];
      _mm256_storeu_pd(hp, hp_lo);
      _mm_storeu_pd(hp+4, hp_hi);
      for (int j = 0; j < 6; ++j) {
        f[j]->noise_ = rng[j];
        f[j]->in_hp_low_ = hp[j];
      }
    }
    auto pack = [&](auto get) {
      return _mm256_set_ps(get(*f[1]), get(*f[0]), get(*f[5]), get(*f[4]),
                           get(*f[3]), get(*f[2]), get(*f[1]), get(*f[0]));
    };
    auto b = [] (float x) { return _mm256_set1_ps(x); };
    auto add = [] (__m256 x, __m256 y) { return _mm256_add_ps(x, y); };
    auto sub = [] (__m256 x, __m256 y) { return _mm256_sub_ps(x, y); };
    auto mul = [] (__m256 x, __m256 y) { return _mm256_mul_ps(x, y); };
    auto div = [] (__m256 x, __m256 y) { return _mm256_div_ps(x, y); };
    auto tanhWithSquare = [&]<bool Bounded = false> (__m256 x, __m256 x2) {
      const __m256 n = mul(x, add(b(135135.f), mul(x2, add(b(17325.f), mul(x2, add(b(378.f), x2))))));
      const __m256 d = add(b(135135.f), mul(x2, add(b(62370.f), mul(x2, add(b(3150.f), mul(x2, b(28.f)))))));
      if constexpr (Bounded) return div(n, d);
      const __m256 absX = _mm256_andnot_ps(b(-0.0f), x);
      const __m256 signedOne = _mm256_or_ps(_mm256_and_ps(b(-0.0f), x), b(1.f));
      return _mm256_blendv_ps(div(n, d), signedOne,
                             _mm256_cmp_ps(absX, b(4.97f), _CMP_GT_OQ));
    };
    auto tanh = [&] (__m256 x) { return tanhWithSquare(x, mul(x, x)); };
    const float S = kThermal2 / 0.0211f, invS = 0.0211f / kThermal2;
    const float Sfb = kThermal2 / 0.0909f;
    __m256 wS = mul(pack([](auto& q) { return q.w_; }), b(S));
    __m256 kSfb = mul(pack([](auto& q) { return q.k_; }), b(Sfb));
    const __m256 step = b(f[0]->step_), half = b(0.5f * f[0]->step_);
    const __m256 ffCoeff = pack([](auto& q) { return q.ff_coeff_; });
    __m256 ffLow = pack([](auto& q) { return q.ff_low_; });
    const __m256 vcaScale = pack([](auto& q) { return q.vca_scale_; });
    const __m256 vcaInv = pack([](auto& q) { return q.vca_inv_scale_; });
    __m256 vcaGain = pack([](auto& q) { return q.vca_gain_; });
    __m256 levelGain = pack([](auto& q) { return q.level_gain_; });
    const __m256 lpCoeff = pack([](auto& q) { return q.out_lp_coeff_; });
    __m256 outLp = pack([](auto& q) { return q.out_lp_; });
    const __m256 poleMask = _mm256_castsi256_ps(_mm256_set_epi32(
        f[1]->two_pole_ ? -1 : 0, f[0]->two_pole_ ? -1 : 0,
        f[5]->two_pole_ ? -1 : 0, f[4]->two_pole_ ? -1 : 0,
        f[3]->two_pole_ ? -1 : 0, f[2]->two_pole_ ? -1 : 0,
        f[1]->two_pole_ ? -1 : 0, f[0]->two_pole_ ? -1 : 0));
    __m256d hpLo = _mm256_set_pd(f[3]->out_hp_low_, f[2]->out_hp_low_,
                                  f[1]->out_hp_low_, f[0]->out_hp_low_);
    __m256d hpHi = _mm256_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_,
                                  f[5]->out_hp_low_, f[4]->out_hp_low_);
    const __m256d hpCoeff = _mm256_set1_pd(f[0]->out_hp_coeff_);
    __m256 z1[kDecimatorSections], z2[kDecimatorSections];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        z1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
        z2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
      }
    }
    __m256 v[4];
    for (int i = 0; i < 4; ++i) v[i] = pack([&](auto& q) { return q.v_[i]; });
    // Output taps do not feed back into the ladder. A shipping native
    // frame has 8 core observations at both 2x and 4x.
    __m256 taps[FixedInner ? 16 * 8 : 1];
    const auto couple = [&](__m256 filtered) {
#if defined(AMBIKA_EXPERIMENTAL_PARTIAL_HP)
      const __m128 filteredLo = _mm256_castps256_ps128(filtered);
      __m128 hpFloatLo;
      if constexpr (Count == 2) {
        // Only two live lanes: preserve their exact double recurrence.
        __m128d low = _mm256_castpd256_pd128(hpLo);
        low = _mm_add_pd(low, _mm_mul_pd(_mm256_castpd256_pd128(hpCoeff),
                       _mm_sub_pd(_mm_cvtps_pd(filteredLo), low)));
        hpLo = _mm256_insertf128_pd(_mm256_setzero_pd(), low, 0);
        hpFloatLo = _mm_cvtpd_ps(low);
      } else {
        hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                    _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
        hpFloatLo = _mm256_cvtpd_ps(hpLo);
      }
      __m128 hpFloatHi = _mm_setzero_ps();
      if constexpr (Count > 4) {
        const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
        hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                    _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
        hpFloatHi = _mm256_cvtpd_ps(hpHi);
      }
      const __m256 hpFloat = _mm256_insertf128_ps(
          _mm256_castps128_ps256(hpFloatLo), hpFloatHi, 1);
#else
      const __m128 filteredLo = _mm256_castps256_ps128(filtered);
      const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
      hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                  _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
      hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                  _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
      const __m256 hpFloat = _mm256_insertf128_ps(
          _mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
#endif
      return mul(sub(filtered, hpFloat), vcaInv);
    };
    const auto postFilter = [&](__m256 shaped) {
      const __m256 x = mul(mul(vcaScale, shaped), vcaGain);
      outLp = add(outLp, mul(lpCoeff, sub(x, outLp)));
      __m256 y = outLp;
      if (FixedInner || f[0]->inner_ != 1) {
        for (int k = 0; k < kDecimatorSections; ++k) {
          const auto& d = f[0]->dec_[k];
          const __m256 bx = mul(b(d.b0), y);
          const __m256 next = add(bx, z1[k]);
          z1[k] = add(sub(mul(b(d.b1), y), mul(b(d.a1), next)), z2[k]);
          z2[k] = sub(bx, mul(b(d.a2), next));
          y = next;
        }
      }
      return y;
    };
    int tick = 0;
    for (int sample = 0, held = 0; sample < samples; ++sample) {
      __m256 in, rawInput;
      if constexpr (Moving) {
        if (held == 0) {
          const auto& frame = frames[tick++];
          wS = mul(_mm256_load_ps(frame.w), b(S));
          kSfb = mul(_mm256_load_ps(frame.k), b(Sfb));
          if constexpr (FixedInner == 0) {
            vcaGain = _mm256_load_ps(frame.vca);
            levelGain = _mm256_load_ps(frame.level);
          }
        }
        rawInput = source[sample].raw;
        in = source[sample].coupled;
      } else {
        float raw[8] = {}, coupled[8] = {};
        for (int j = 0; j < Count; ++j) {
          auto& q = *f[j];
          q.noise_ = q.noise_ * 1664525u + 1013904223u;
          raw[j] = input[j] + static_cast<float>(static_cast<int32_t>(q.noise_)) * (1e-5f / 2147483648.0f);
          q.in_hp_low_ += q.in_hp_coeff_ * (raw[j] - q.in_hp_low_);
          coupled[j] = raw[j] - static_cast<float>(q.in_hp_low_);
        }
        raw[6] = raw[0]; raw[7] = raw[1];
        coupled[6] = coupled[0]; coupled[7] = coupled[1];
        in = _mm256_loadu_ps(coupled);
        rawInput = _mm256_loadu_ps(raw);
      }
      __m256 y = _mm256_setzero_ps();
      auto derivative = [&]<bool Bounded> (const __m256* state, __m256 ff, __m256* d) {
        const __m256 feedback = sub(state[3], mul(b(0.237f), ff));
        __m256 prev;
        if constexpr (ZeroFeedback) {
          // For finite filter state, 0 * tanh(feedback / Sfb) is signed zero.
          // Preserve the sign for the subtraction even when in is itself zero.
          prev = sub(in, _mm256_and_ps(feedback, b(-0.0f)));
        } else {
          const __m256 drive = div(feedback, b(Sfb));
          prev = sub(in, mul(kSfb, tanhWithSquare.template operator()<Bounded>(drive, mul(drive, drive))));
        }
        for (int i = 0; i < 4; ++i) {
          const __m256 e = mul(sub(prev, state[i]), b(invS)), e2 = mul(e, e);
          d[i] = mul(wS, add(tanhWithSquare.template operator()<Bounded>(e, e2), div(mul(b(0.02f), e2), add(b(1.f), e2))));
          prev = state[i];
        }
      };
      for (int c = 0; c < (FixedInner ? FixedInner : f[0]->inner_); ++c) {
        ffLow = add(ffLow, mul(ffCoeff, sub(rawInput, ffLow)));
        const __m256 ff = sub(rawInput, ffLow);
        for (int s = 0; s < (FixedInner ? 1 : f[0]->substeps_); ++s) {
          auto advance = [&]<bool Bounded>() {
            __m256 sum[4], d[4], mid[4];
            derivative.template operator()<Bounded>(v, ff, d);
            for (int i = 0; i < 4; ++i) {
              sum[i] = d[i];
              mid[i] = add(v[i], mul(half, d[i]));
            }
            derivative.template operator()<Bounded>(mid, ff, d);
            for (int i = 0; i < 4; ++i) {
              sum[i] = add(sum[i], mul(b(2.f), d[i]));
              mid[i] = add(v[i], mul(half, d[i]));
            }
            derivative.template operator()<Bounded>(mid, ff, d);
            for (int i = 0; i < 4; ++i) {
              sum[i] = add(sum[i], mul(b(2.f), d[i]));
              mid[i] = add(v[i], mul(step, d[i]));
            }
            derivative.template operator()<Bounded>(mid, ff, d);
            for (int i = 0; i < 4; ++i) {
              const auto total = add(sum[i], d[i]);
              v[i] = _mm256_min_ps(b(6.5f), _mm256_max_ps(b(-6.5f), add(v[i], mul(b(f[0]->step_/6.f), total))));
            }
          };
          if constexpr (FixedInner != 0) {
            // For the duration of this RK step, each slope is bounded by
            // 2.02*wS. With step*wS <= .30 the largest intermediate
            // state is <= 2.11 volts. This leaves every feedback and pole
            // argument inside the unclamped part of the production curve.
            auto abs = [&](__m256 a) { return _mm256_andnot_ps(b(-0.f), a); };
            auto le = [](__m256 a, __m256 limit) { return _mm256_cmp_ps(a, limit, _CMP_LE_OQ); };
            __m256 ok = _mm256_and_ps(le(abs(mul(step, wS)), b(.30f)), le(abs(kSfb), b(3.f)));
            ok = _mm256_and_ps(ok, _mm256_and_ps(le(abs(in), b(3.f)), le(abs(ff), b(2.f))));
            for (int i = 0; i < 4; ++i) ok = _mm256_and_ps(ok, le(abs(v[i]), b(1.5f)));
            if (_mm256_movemask_ps(ok) == 255) advance.template operator()<true>();
            else advance.template operator()<false>();
          } else {
            advance.template operator()<false>();
          }
        }
        const __m256 filtered = _mm256_blendv_ps(v[3], v[1], poleMask);
        if constexpr (FixedInner != 0) taps[sample * FixedInner + c] = filtered;
        else y = postFilter(tanh(couple(filtered)));
      }
      if constexpr (FixedInner == 0) {
        float lane[8]; _mm256_storeu_ps(lane, mul(y, levelGain));
        for (int j = 0; j < Count; ++j) output[j] = lane[j];
        output += 6;
      }
    if (++held == input_hold) {
      if constexpr (!Moving) input += 6;
      held = 0;
    }
    }
    if constexpr (FixedInner != 0) {
      const int ticks = samples / input_hold;
      // Eight consecutive core taps belong to each native input/control tick.
      // Coupling feeds the VCA, but the VCA and decimator never feed back into
      // coupling. Keep stored tap order while exposing independent transfers.
      const auto magnitude = [](__m256d x) { return _mm256_andnot_pd(_mm256_set1_pd(-0.), x); };
      const auto hp_bound = _mm256_set1_pd(6.51);
      const bool bounded =
          _mm256_movemask_pd(_mm256_cmp_pd(magnitude(hpLo), hp_bound, _CMP_LE_OQ)) == 15 &&
          _mm256_movemask_pd(_mm256_cmp_pd(magnitude(hpHi), hp_bound, _CMP_LE_OQ)) == 15 &&
          f[0]->out_hp_coeff_ >= 0. && f[0]->out_hp_coeff_ <= 1. &&
          _mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(b(-0.f), vcaInv), b(.35f), _CMP_LE_OQ)) == 255;
      // Rail-limited input (6.5 V) and convex coupling keep this argument
      // below 4.56. Both bounds leave margin to the production 4.97 knee.
      for (int t = 0; t < ticks; ++t) {
        auto* group = taps + t * 8;
        for (int i = 0; i < 8; ++i) group[i] = couple(group[i]);
        if (bounded) {
          for (int i = 0; i < 8; ++i)
            group[i] = tanhWithSquare.template operator()<true>(group[i], mul(group[i], group[i]));
        } else {
          for (int i = 0; i < 8; ++i) group[i] = tanh(group[i]);
        }
      }
      int sample = 0;
      for (int t = 0; t < ticks; ++t) {
        vcaGain = _mm256_load_ps(frames[t].vca);
        levelGain = _mm256_load_ps(frames[t].level);
        for (int h = 0; h < input_hold; ++h, ++sample) {
          __m256 y;
          for (int c = 0; c < FixedInner; ++c) y = postFilter(taps[sample * FixedInner + c]);
          float lane[8];
          _mm256_storeu_ps(lane, mul(y, levelGain));
          for (int j = 0; j < Count; ++j) output[j] = lane[j];
          output += 6;
        }
      }
    }
    for (int i = 0; i < 4; ++i) {
      float lane[8]; _mm256_storeu_ps(lane, v[i]);
      for (int j = 0; j < Count; ++j) f[j]->v_[i] = lane[j];
    }
    auto save = [&] (auto put, __m256 x) {
      float lane[8]; _mm256_storeu_ps(lane, x);
      for (int j = 0; j < Count; ++j) put(*f[j], lane[j]);
    };
    save([](auto& q, float x) { q.ff_low_ = x; }, ffLow);
    save([](auto& q, float x) { q.out_lp_ = x; }, outLp);
    double hp[8] = {};
    _mm256_storeu_pd(hp, hpLo);
#if defined(AMBIKA_EXPERIMENTAL_PARTIAL_HP)
    if constexpr (Count > 4) _mm256_storeu_pd(hp + 4, hpHi);
#else
    _mm256_storeu_pd(hp + 4, hpHi);
#endif
    for (int j = 0; j < Count; ++j) f[j]->out_hp_low_ = hp[j];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        save([&](auto& q, float x) { q.dec_[k].z1 = x; }, z1[k]);
        save([&](auto& q, float x) { q.dec_[k].z2 = x; }, z2[k]);
      }
    }
    return true;
#else
    return false;
#endif
  }


#if defined(AMBIKA_EXPERIMENTAL_4P_SETTLED_INPUT)
template<int Count>
bool VoiceFilter::Process4PSixSettled(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if (f[j]->card_ != CARD_4P || f[j]->inner_ != f[0]->inner_ ||
          f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
          f[j]->core_rate_ != f[0]->core_rate_ || f[j]->in_hp_coeff_ != f[0]->in_hp_coeff_ ||
          !f[j]->SharedCoefficientsMatch(*f[0]) ||
          f[j]->pair_inv_4p_.get() != f[0]->pair_inv_4p_.get()) {
        return false;
      }
    }
    auto pack = [&](auto get) {
      return _mm256_set_ps(get(*f[1]), get(*f[0]), get(*f[5]), get(*f[4]),
                           get(*f[3]), get(*f[2]), get(*f[1]), get(*f[0]));
    };
    auto b = [] (float x) { return _mm256_set1_ps(x); };
    auto add = [] (__m256 x, __m256 y) { return _mm256_add_ps(x, y); };
    auto sub = [] (__m256 x, __m256 y) { return _mm256_sub_ps(x, y); };
    auto mul = [] (__m256 x, __m256 y) { return _mm256_mul_ps(x, y); };
    auto div = [] (__m256 x, __m256 y) { return _mm256_div_ps(x, y); };
    auto select = [] (__m256 mask, __m256 yes, __m256 no) {
      return _mm256_or_ps(_mm256_and_ps(mask, yes), _mm256_andnot_ps(mask, no));
    };
    auto tanh = [&] (__m256 x) {
      __m256 x2 = mul(x, x);
      __m256 n = mul(x, add(b(135135.f), mul(x2, add(b(17325.f), mul(x2, add(b(378.f), x2))))));
      __m256 d = add(b(135135.f), mul(x2, add(b(62370.f), mul(x2, add(b(3150.f), mul(x2, b(28.f)))))));
      __m256 y = div(n, d);
      y = select(_mm256_cmp_ps(x, b(4.97f), _CMP_GT_OQ), b(1.f), y);
      return select(_mm256_cmp_ps(x, b(-4.97f), _CMP_LT_OQ), b(-1.f), y);
    };
    const float Sfb = kThermal2 / kFourPoleFeedbackDivider;
    const __m256 negW = _mm256_xor_ps(pack([](auto& q) { return q.w_; }), b(-0.0f));
    const __m256 kSfb = mul(pack([](auto& q) { return q.k_; }), b(Sfb));
    const __m256 step = b(f[0]->step_), half = b(0.5f * f[0]->step_);
    const __m256 sixth = b(f[0]->step_ / 6.0f);
    const __m256 ffCoeff = pack([](auto& q) { return q.ff_coeff_; });
    __m256 ffLow = pack([](auto& q) { return q.ff_low_; });
    const __m256 vcaScale = pack([](auto& q) { return q.vca_scale_; });
    const __m256 vcaInv = pack([](auto& q) { return q.vca_inv_scale_; });
    const __m256 vcaGain = pack([](auto& q) { return q.vca_gain_; });
    const __m256 lpCoeff = pack([](auto& q) { return q.out_lp_coeff_; });
    __m256 outLp = pack([](auto& q) { return q.out_lp_; });
    __m256d hpLo = _mm256_set_pd(f[3]->out_hp_low_, f[2]->out_hp_low_,
                                  f[1]->out_hp_low_, f[0]->out_hp_low_);
    __m256d hpHi = _mm256_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_,
                                  f[5]->out_hp_low_, f[4]->out_hp_low_);
    const __m256d hpCoeff = _mm256_set1_pd(f[0]->out_hp_coeff_);
    __m256 z1[kDecimatorSections], z2[kDecimatorSections];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        z1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
        z2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
      }
    }
    __m256 v[4];
    for (int i = 0; i < 4; ++i) v[i] = pack([&](auto& q) { return q.v_[i]; });
    // Keep the LCG and double-precision input coupling in SIMD lanes, as
    // in the SVF kernel. Inactive lanes never read past the active inputs.
    __m256i noise = _mm256_set_epi32(f[1]->noise_, f[0]->noise_, f[5]->noise_, f[4]->noise_,
                                     f[3]->noise_, f[2]->noise_, f[1]->noise_, f[0]->noise_);
    __m256d inHpLo = _mm256_set_pd(f[3]->in_hp_low_, f[2]->in_hp_low_, f[1]->in_hp_low_, f[0]->in_hp_low_);
    __m256d inHpHi = _mm256_set_pd(f[1]->in_hp_low_, f[0]->in_hp_low_, f[5]->in_hp_low_, f[4]->in_hp_low_);
    const __m256d inCoeff = _mm256_set1_pd(f[0]->in_hp_coeff_);
    for (int sample = 0, held = 0; sample < samples; ++sample) {
      noise = _mm256_add_epi32(_mm256_mullo_epi32(noise, _mm256_set1_epi32(1664525)), _mm256_set1_epi32(1013904223));
      const __m256 rawInput = _mm256_add_ps(_mm256_set_ps(
          input[1], input[0], input[Count > 5 ? 5 : 0], input[Count > 4 ? 4 : 0],
          input[Count > 3 ? 3 : 0], input[Count > 2 ? 2 : 0], input[1], input[0]),
          _mm256_mul_ps(_mm256_cvtepi32_ps(noise), b(1e-5f / 2147483648.0f)));
      const __m256d inLo = _mm256_cvtps_pd(_mm256_castps256_ps128(rawInput));
      const __m256d inHi = _mm256_cvtps_pd(_mm256_extractf128_ps(rawInput, 1));
      inHpLo = _mm256_add_pd(inHpLo, _mm256_mul_pd(inCoeff, _mm256_sub_pd(inLo, inHpLo)));
      inHpHi = _mm256_add_pd(inHpHi, _mm256_mul_pd(inCoeff, _mm256_sub_pd(inHi, inHpHi)));
      const __m256 in = _mm256_sub_ps(rawInput, _mm256_insertf128_ps(
          _mm256_castps128_ps256(_mm256_cvtpd_ps(inHpLo)), _mm256_cvtpd_ps(inHpHi), 1));
      __m256 y = _mm256_setzero_ps();
      auto derivative = [&](const __m256* state, __m256 ff, __m256* d) {
        const __m256 x = sub(in, mul(kSfb, tanh(div(sub(state[3], mul(b(kFourPoleFeedforwardRatio), ff)), b(Sfb)))));
        d[0] = mul(negW, add(x, state[0]));
        for (int i = 1; i < 4; ++i) d[i] = mul(negW, add(state[i-1], state[i]));
      };
      for (int c = 0; c < f[0]->inner_; ++c) {
        ffLow = add(ffLow, mul(ffCoeff, sub(rawInput, ffLow)));
        const __m256 ff = sub(rawInput, ffLow);
        for (int s = 0; s < f[0]->substeps_; ++s) {
          __m256 sum[4], d[4], mid[4];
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
          for (int i = 0; i < 4; ++i)
            v[i] = add(v[i], mul(sixth, add(sum[i], d[i])));
          // Plain Ambika 4P's paired Zener knee includes one forward junction
          // (4.3 V); the SVF retains its separate 3.6 V capacitor clamp.
          if (f[0]->pair_law_4p_) {
            v[0] = PairLimitAvx2(f[0]->pair_inv_4p_->data(), v[0]);
          } else if (_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(b(-0.0f), v[0]), b(4.3f), _CMP_GT_OQ))) {
            const auto absV = _mm256_andnot_ps(b(-0.0f), v[0]);
            // Preserve the old scalar handling of nonfinite state.
            if (_mm256_movemask_ps(_mm256_cmp_ps(absV, b(std::numeric_limits<float>::max()), _CMP_LE_OQ)) == 0xff) {
              const float factor = (2.0f / 3.0f) * (f[0]->step_ * static_cast<float>(kCoreRate));
              v[0] = Continuous4PClampAvx2(v[0], factor);
            } else {
              float lane[8];
              _mm256_storeu_ps(lane, v[0]);
              for (int j = 0; j < Count; ++j) lane[j] = Continuous4PClamp(lane[j], f[0]->step_);
              v[0] = _mm256_loadu_ps(lane);
            }
          }
          for (int i = 1; i < 4; ++i)
            v[i] = _mm256_min_ps(b(6.5f), _mm256_max_ps(b(-6.5f), v[i]));
        }
        const __m256 filtered = v[3];
        const __m128 filteredLo = _mm256_castps256_ps128(filtered);
        const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
        hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                    _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
        hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                    _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
        const __m256 hpFloat = _mm256_insertf128_ps(
            _mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
        const __m256 out = sub(filtered, hpFloat);
        const __m256 x = mul(mul(vcaScale, tanh(mul(out, vcaInv))), vcaGain);
        outLp = add(outLp, mul(lpCoeff, sub(x, outLp)));
        y = outLp;
        if (f[0]->inner_ != 1) {
          for (int k = 0; k < kDecimatorSections; ++k) {
            const auto& d = f[0]->dec_[k];
            const __m256 bx = mul(b(d.b0), y);
            const __m256 next = add(bx, z1[k]);
            z1[k] = add(sub(mul(b(d.b1), y), mul(b(d.a1), next)), z2[k]);
            z2[k] = sub(bx, mul(b(d.a2), next));
            y = next;
          }
        }
      }
      float lane[8]; _mm256_storeu_ps(lane, y);
      for (int j = 0; j < Count; ++j) output[j] = lane[j] * f[j]->level_gain_;
    output += 6;
    if (++held == input_hold) { input += 6; held = 0; }
    }
    uint32_t noiseLane[8];
    double inHpLane[8];
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(noiseLane), noise);
    _mm256_storeu_pd(inHpLane, inHpLo);
    _mm256_storeu_pd(inHpLane + 4, inHpHi);
    for (int j = 0; j < Count; ++j) {
      f[j]->noise_ = noiseLane[j];
      f[j]->in_hp_low_ = inHpLane[j];
    }
    for (int i = 0; i < 4; ++i) {
      float lane[8]; _mm256_storeu_ps(lane, v[i]);
      for (int j = 0; j < Count; ++j) f[j]->v_[i] = lane[j];
    }
    auto save = [&] (auto put, __m256 x) {
      float lane[8]; _mm256_storeu_ps(lane, x);
      for (int j = 0; j < Count; ++j) put(*f[j], lane[j]);
    };
    save([](auto& q, float x) { q.ff_low_ = x; }, ffLow);
    save([](auto& q, float x) { q.out_lp_ = x; }, outLp);
    double hp[8] = {};
    _mm256_storeu_pd(hp, hpLo);
    _mm256_storeu_pd(hp + 4, hpHi);
    for (int j = 0; j < Count; ++j) f[j]->out_hp_low_ = hp[j];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        save([&](auto& q, float x) { q.dec_[k].z1 = x; }, z1[k]);
        save([&](auto& q, float x) { q.dec_[k].z2 = x; }, z2[k]);
      }
    }
    return true;
#else
    return false;
#endif
  }

#endif
template<int Count>
bool VoiceFilter::Process4PSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
#if defined(AMBIKA_EXPERIMENTAL_4P_SETTLED_INPUT)
    // Only use the measured fast path for full settled 16-tick groups.
    if constexpr (Count >= 4) {
      if (input_hold > 0 && samples / input_hold == 16 && samples % input_hold == 0)
        return Process4PSixSettled<Count>(f, input, output, samples, input_hold);
    }
#endif
    if constexpr (Count == 6) {
      if (AllLoopGainsZero<Count>(f))
        return Process4PBatch<Count, true>(f, input, output, samples, input_hold);
    }
#endif
    return Process4PBatch<Count, false>(f, input, output, samples, input_hold);
}

template<int Count, bool ZeroFeedback>
bool VoiceFilter::Process4PBatch(VoiceFilter* const* f, const float* input,
                                 float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if (f[j]->card_ != CARD_4P || f[j]->inner_ != f[0]->inner_ ||
          f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
          f[j]->core_rate_ != f[0]->core_rate_ ||
          !f[j]->SharedCoefficientsMatch(*f[0]) ||
          f[j]->pair_inv_4p_.get() != f[0]->pair_inv_4p_.get()) {
        return false;
      }
    }
    auto pack = [&](auto get) {
      return _mm256_set_ps(get(*f[1]), get(*f[0]), get(*f[5]), get(*f[4]),
                           get(*f[3]), get(*f[2]), get(*f[1]), get(*f[0]));
    };
    auto b = [] (float x) { return _mm256_set1_ps(x); };
    auto add = [] (__m256 x, __m256 y) { return _mm256_add_ps(x, y); };
    auto sub = [] (__m256 x, __m256 y) { return _mm256_sub_ps(x, y); };
    auto mul = [] (__m256 x, __m256 y) { return _mm256_mul_ps(x, y); };
    auto div = [] (__m256 x, __m256 y) { return _mm256_div_ps(x, y); };
    auto select = [] (__m256 mask, __m256 yes, __m256 no) {
      return _mm256_or_ps(_mm256_and_ps(mask, yes), _mm256_andnot_ps(mask, no));
    };
    auto tanh = [&] (__m256 x) {
      __m256 x2 = mul(x, x);
      __m256 n = mul(x, add(b(135135.f), mul(x2, add(b(17325.f), mul(x2, add(b(378.f), x2))))));
      __m256 d = add(b(135135.f), mul(x2, add(b(62370.f), mul(x2, add(b(3150.f), mul(x2, b(28.f)))))));
      __m256 y = div(n, d);
      y = select(_mm256_cmp_ps(x, b(4.97f), _CMP_GT_OQ), b(1.f), y);
      return select(_mm256_cmp_ps(x, b(-4.97f), _CMP_LT_OQ), b(-1.f), y);
    };
    const float Sfb = kThermal2 / kFourPoleFeedbackDivider;
    const __m256 negW = _mm256_xor_ps(pack([](auto& q) { return q.w_; }), b(-0.0f));
    const __m256 kSfb = mul(pack([](auto& q) { return q.k_; }), b(Sfb));
    const __m256 step = b(f[0]->step_), half = b(0.5f * f[0]->step_);
    const __m256 sixth = b(f[0]->step_ / 6.0f);
    const __m256 ffCoeff = pack([](auto& q) { return q.ff_coeff_; });
    __m256 ffLow = pack([](auto& q) { return q.ff_low_; });
    const __m256 vcaScale = pack([](auto& q) { return q.vca_scale_; });
    const __m256 vcaInv = pack([](auto& q) { return q.vca_inv_scale_; });
    const __m256 vcaGain = pack([](auto& q) { return q.vca_gain_; });
    const __m256 lpCoeff = pack([](auto& q) { return q.out_lp_coeff_; });
    __m256 outLp = pack([](auto& q) { return q.out_lp_; });
    __m256d hpLo = _mm256_set_pd(f[3]->out_hp_low_, f[2]->out_hp_low_,
                                  f[1]->out_hp_low_, f[0]->out_hp_low_);
    __m256d hpHi = _mm256_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_,
                                  f[5]->out_hp_low_, f[4]->out_hp_low_);
    const __m256d hpCoeff = _mm256_set1_pd(f[0]->out_hp_coeff_);
    __m256 z1[kDecimatorSections], z2[kDecimatorSections];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        z1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
        z2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
      }
    }
    __m256 v[4];
    for (int i = 0; i < 4; ++i) v[i] = pack([&](auto& q) { return q.v_[i]; });
    for (int sample = 0, held = 0; sample < samples; ++sample) {
      float raw[8] = {}, coupled[8] = {};
      for (int j = 0; j < Count; ++j) {
        auto& q = *f[j];
        q.noise_ = q.noise_ * 1664525u + 1013904223u;
        raw[j] = input[j] + static_cast<float>(static_cast<int32_t>(q.noise_)) * (1e-5f / 2147483648.0f);
        q.in_hp_low_ += q.in_hp_coeff_ * (raw[j] - q.in_hp_low_);
        coupled[j] = raw[j] - static_cast<float>(q.in_hp_low_);
      }
      raw[6] = raw[0]; raw[7] = raw[1];
      coupled[6] = coupled[0]; coupled[7] = coupled[1];
      const __m256 in = _mm256_loadu_ps(coupled);
      const __m256 rawInput = _mm256_loadu_ps(raw);
      __m256 y = _mm256_setzero_ps();
      auto derivative = [&](const __m256* state, __m256 ff, __m256* d) {
        const __m256 feedback = sub(state[3], mul(b(kFourPoleFeedforwardRatio), ff));
        __m256 returned;
        if constexpr (ZeroFeedback)
          returned = _mm256_and_ps(feedback, b(-0.f));
        else
          returned = mul(kSfb, tanh(div(feedback, b(Sfb))));
        const __m256 x = sub(in, returned);
        d[0] = mul(negW, add(x, state[0]));
        for (int i = 1; i < 4; ++i) d[i] = mul(negW, add(state[i-1], state[i]));
      };
      for (int c = 0; c < f[0]->inner_; ++c) {
        ffLow = add(ffLow, mul(ffCoeff, sub(rawInput, ffLow)));
        const __m256 ff = sub(rawInput, ffLow);
        for (int s = 0; s < f[0]->substeps_; ++s) {
          __m256 sum[4], d[4], mid[4];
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
          for (int i = 0; i < 4; ++i)
            v[i] = add(v[i], mul(sixth, add(sum[i], d[i])));
          // Plain Ambika 4P's paired Zener knee includes one forward junction
          // (4.3 V); the SVF retains its separate 3.6 V capacitor clamp.
          if (f[0]->pair_law_4p_) {
            v[0] = PairLimitAvx2(f[0]->pair_inv_4p_->data(), v[0]);
          } else if (_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(b(-0.0f), v[0]), b(4.3f), _CMP_GT_OQ))) {
            const auto absV = _mm256_andnot_ps(b(-0.0f), v[0]);
            // Preserve the old scalar handling of nonfinite state.
            if (_mm256_movemask_ps(_mm256_cmp_ps(absV, b(std::numeric_limits<float>::max()), _CMP_LE_OQ)) == 0xff) {
              const float factor = (2.0f / 3.0f) * (f[0]->step_ * static_cast<float>(kCoreRate));
              v[0] = Continuous4PClampAvx2(v[0], factor);
            } else {
              float lane[8];
              _mm256_storeu_ps(lane, v[0]);
              for (int j = 0; j < Count; ++j) lane[j] = Continuous4PClamp(lane[j], f[0]->step_);
              v[0] = _mm256_loadu_ps(lane);
            }
          }
          for (int i = 1; i < 4; ++i)
            v[i] = _mm256_min_ps(b(6.5f), _mm256_max_ps(b(-6.5f), v[i]));
        }
        const __m256 filtered = v[3];
#if defined(AMBIKA_EXPERIMENTAL_PARTIAL_HP)
        const __m128 filteredLo = _mm256_castps256_ps128(filtered);
        __m128 hpFloatLo;
        if constexpr (Count == 2) {
          // Only two live lanes: preserve their exact double recurrence.
          __m128d low = _mm256_castpd256_pd128(hpLo);
          low = _mm_add_pd(low, _mm_mul_pd(_mm256_castpd256_pd128(hpCoeff),
                         _mm_sub_pd(_mm_cvtps_pd(filteredLo), low)));
          hpLo = _mm256_insertf128_pd(_mm256_setzero_pd(), low, 0);
          hpFloatLo = _mm_cvtpd_ps(low);
        } else {
          hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                      _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
          hpFloatLo = _mm256_cvtpd_ps(hpLo);
        }
        __m128 hpFloatHi = _mm_setzero_ps();
        if constexpr (Count > 4) {
          const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
          hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                      _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
          hpFloatHi = _mm256_cvtpd_ps(hpHi);
        }
        const __m256 hpFloat = _mm256_insertf128_ps(
            _mm256_castps128_ps256(hpFloatLo), hpFloatHi, 1);
#else
        const __m128 filteredLo = _mm256_castps256_ps128(filtered);
        const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
        hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                    _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
        hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                    _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
        const __m256 hpFloat = _mm256_insertf128_ps(
            _mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
#endif
        const __m256 out = sub(filtered, hpFloat);
        const __m256 x = mul(mul(vcaScale, tanh(mul(out, vcaInv))), vcaGain);
        outLp = add(outLp, mul(lpCoeff, sub(x, outLp)));
        y = outLp;
        if (f[0]->inner_ != 1) {
          for (int k = 0; k < kDecimatorSections; ++k) {
            const auto& d = f[0]->dec_[k];
            const __m256 bx = mul(b(d.b0), y);
            const __m256 next = add(bx, z1[k]);
            z1[k] = add(sub(mul(b(d.b1), y), mul(b(d.a1), next)), z2[k]);
            z2[k] = sub(bx, mul(b(d.a2), next));
            y = next;
          }
        }
      }
      float lane[8]; _mm256_storeu_ps(lane, y);
      for (int j = 0; j < Count; ++j) output[j] = lane[j] * f[j]->level_gain_;
    output += 6;
    if (++held == input_hold) { input += 6; held = 0; }
    }
    for (int i = 0; i < 4; ++i) {
      float lane[8]; _mm256_storeu_ps(lane, v[i]);
      for (int j = 0; j < Count; ++j) f[j]->v_[i] = lane[j];
    }
    auto save = [&] (auto put, __m256 x) {
      float lane[8]; _mm256_storeu_ps(lane, x);
      for (int j = 0; j < Count; ++j) put(*f[j], lane[j]);
    };
    save([](auto& q, float x) { q.ff_low_ = x; }, ffLow);
    save([](auto& q, float x) { q.out_lp_ = x; }, outLp);
    double hp[8] = {};
    _mm256_storeu_pd(hp, hpLo);
#if defined(AMBIKA_EXPERIMENTAL_PARTIAL_HP)
    if constexpr (Count > 4) _mm256_storeu_pd(hp + 4, hpHi);
#else
    _mm256_storeu_pd(hp + 4, hpHi);
#endif
    for (int j = 0; j < Count; ++j) f[j]->out_hp_low_ = hp[j];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        save([&](auto& q, float x) { q.dec_[k].z1 = x; }, z1[k]);
        save([&](auto& q, float x) { q.dec_[k].z2 = x; }, z2[k]);
      }
    }
    return true;
#else
    return false;
#endif
  }

template<int Count>
bool VoiceFilter::ProcessSvfSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                                float (*zener)(float, float, float)) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if (f[j]->card_ != CARD_SVF || f[j]->inner_ != f[0]->inner_ ||
          f[j]->core_rate_ != f[0]->core_rate_ || f[j]->in_hp_coeff_ != f[0]->in_hp_coeff_ ||
          !f[j]->SharedCoefficientsMatch(*f[0]) ||
          f[j]->pair_inv_svf_.get() != f[0]->pair_inv_svf_.get()
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
          || f[j]->midpoint_table_.get() != f[0]->midpoint_table_.get()
#endif
          ) {
        return false;
      }
    }
    auto pack = [&](auto get) {
      return _mm256_set_ps(get(*f[1]), get(*f[0]), get(*f[5]), get(*f[4]),
                           get(*f[3]), get(*f[2]), get(*f[1]), get(*f[0]));
    };
    auto save = [&](auto put, __m256 value) {
      float lane[8]; _mm256_storeu_ps(lane, value);
      for (int j = 0; j < Count; ++j) put(*f[j], lane[j]);
    };
    auto b = [] (float x) { return _mm256_set1_ps(x); };
    auto select = [] (__m256 mask, __m256 yes, __m256 no) {
      return _mm256_or_ps(_mm256_and_ps(mask, yes), _mm256_andnot_ps(mask, no));
    };
    auto clip = [&](const __m256 x, float limit) {
      return _mm256_min_ps(_mm256_max_ps(x, b(-limit)), b(limit));
    };
    const __m256 g = pack([](auto& q) { return q.g_; });
    const __m256 damping = pack([](auto& q) { return q.damping_; });
    const __m256 dg = _mm256_add_ps(damping, g);
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
    const __m256i midRows = _mm256_cvttps_epi32(pack([](auto& q) {
      return static_cast<float>(q.midpoint_lookup_.rowOffset); }));
    const __m256 midMix = pack([](auto& q) { return q.midpoint_lookup_.mix; });
    const bool midRowsValid = _mm256_movemask_ps(_mm256_castsi256_ps(
        _mm256_cmpgt_epi32(midRows, _mm256_set1_epi32(-1)))) == 0xff;
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
    const float* midLower[8]{};
    const float* midUpper[8]{};
    int combinedLanes = 0;
    if (f[0]->midpoint_table_ && midRowsValid) {
      for (int j = 0; j < 8; ++j) {
        const auto& q = f[j < 6 ? j : j - 6]->midpoint_lookup_;
        if (q.combinedValid) {
          midLower[j] = midUpper[j] = q.combined.data();
          ++combinedLanes;
        } else {
          midLower[j] = f[0]->midpoint_table_->loss.data() + q.rowOffset;
          midUpper[j] = midLower[j] + kSvfMidColumns;
        }
      }
    }
    const __m256 pointerMix = pack([](auto& q) {
      return q.midpoint_lookup_.combinedValid ? 0.f : q.midpoint_lookup_.mix; });
#endif
#endif
    const __m256 inv = pack([](auto& q) { return q.inv_denom_; });
    const __m256 vca = pack([](auto& q) { return q.vca_gain_; });
    const __m256 lpcoeff = pack([](auto& q) { return q.out_lp_coeff_; });
    const __m256 bpMask = _mm256_castsi256_ps(_mm256_set_epi32(
        f[1]->mode_ == 1 ? -1 : 0, f[0]->mode_ == 1 ? -1 : 0,
        f[5]->mode_ == 1 ? -1 : 0, f[4]->mode_ == 1 ? -1 : 0,
        f[3]->mode_ == 1 ? -1 : 0, f[2]->mode_ == 1 ? -1 : 0,
        f[1]->mode_ == 1 ? -1 : 0, f[0]->mode_ == 1 ? -1 : 0));
    const __m256 hpMask = _mm256_castsi256_ps(_mm256_set_epi32(
        f[1]->mode_ == 2 ? -1 : 0, f[0]->mode_ == 2 ? -1 : 0,
        f[5]->mode_ == 2 ? -1 : 0, f[4]->mode_ == 2 ? -1 : 0,
        f[3]->mode_ == 2 ? -1 : 0, f[2]->mode_ == 2 ? -1 : 0,
        f[1]->mode_ == 2 ? -1 : 0, f[0]->mode_ == 2 ? -1 : 0));
    __m256 s1 = pack([](auto& q) { return q.s1_; });
    __m256 s2 = pack([](auto& q) { return q.s2_; });
    __m256 outlp = pack([](auto& q) { return q.out_lp_; });
    __m256d hpLo = _mm256_set_pd(f[3]->out_hp_low_, f[2]->out_hp_low_,
                                  f[1]->out_hp_low_, f[0]->out_hp_low_);
    __m256d hpHi = _mm256_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_,
                                  f[5]->out_hp_low_, f[4]->out_hp_low_);
    const __m256d hpCoeff = _mm256_set1_pd(f[0]->out_hp_coeff_);
    __m256 z1[kDecimatorSections], z2[kDecimatorSections];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        z1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
        z2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
      }
    }
    __m256i noise = _mm256_set_epi32(f[1]->noise_, f[0]->noise_, f[5]->noise_, f[4]->noise_,
                                      f[3]->noise_, f[2]->noise_, f[1]->noise_, f[0]->noise_);
    __m256d inHpLo = _mm256_set_pd(f[3]->in_hp_low_, f[2]->in_hp_low_, f[1]->in_hp_low_, f[0]->in_hp_low_);
    __m256d inHpHi = _mm256_set_pd(f[1]->in_hp_low_, f[0]->in_hp_low_, f[5]->in_hp_low_, f[4]->in_hp_low_);
    const __m256d inCoeff = _mm256_set1_pd(f[0]->in_hp_coeff_);
    const __m256 levelGain = pack([](auto& q) { return q.level_gain_; });
    for (int sample = 0, held = 0; sample < samples; ++sample) {
      noise = _mm256_add_epi32(_mm256_mullo_epi32(noise, _mm256_set1_epi32(1664525)), _mm256_set1_epi32(1013904223));
      const __m256 raw = _mm256_add_ps(_mm256_set_ps(input[1],input[0],input[5],input[4],input[3],input[2],input[1],input[0]),
              _mm256_mul_ps(_mm256_cvtepi32_ps(noise), b(1e-5f / 2147483648.0f)));
      const __m256d lo = _mm256_cvtps_pd(_mm256_castps256_ps128(raw));
      const __m256d hi = _mm256_cvtps_pd(_mm256_extractf128_ps(raw, 1));
      inHpLo = _mm256_add_pd(inHpLo, _mm256_mul_pd(inCoeff, _mm256_sub_pd(lo, inHpLo)));
      inHpHi = _mm256_add_pd(inHpHi, _mm256_mul_pd(inCoeff, _mm256_sub_pd(hi, inHpHi)));
      const __m256 in = _mm256_sub_ps(raw, _mm256_insertf128_ps(
          _mm256_castps128_ps256(_mm256_cvtpd_ps(inHpLo)), _mm256_cvtpd_ps(inHpHi), 1));
      __m256 y = _mm256_setzero_ps();
      for (int c = 0; c < f[0]->inner_; ++c) {
        __m256 hp, bp, lp;
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
        if (f[0]->midpoint_table_) {
          const __m256 hp0 = _mm256_mul_ps(
              _mm256_sub_ps(_mm256_sub_ps(in, _mm256_mul_ps(dg, s1)), s2), inv);
          const __m256 increment = _mm256_mul_ps(g, hp0);
          const __m256 rhs = _mm256_add_ps(s1, increment);
          const auto magnitude = _mm256_andnot_ps(b(-0.f), rhs);
          if (midRowsValid && _mm256_movemask_ps(_mm256_cmp_ps(magnitude, b(12.f), _CMP_LE_OQ)) == 0xff) {
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
            if (combinedLanes != 0)
              bp = SvfMidpointPointerAvx2(midLower, midUpper, rhs, pointerMix, combinedLanes == 8);
            else
#endif
              bp = SvfMidpointAvx2(*f[0]->midpoint_table_, rhs, midRows, midMix);
          } else {
            float lane[8];
            _mm256_storeu_ps(lane, rhs);
            for (int j = 0; j < Count; ++j)
              lane[j] = f[j]->midpoint_lookup_.solve(f[j]->midpoint_table_.get(), lane[j]);
            bp = _mm256_loadu_ps(lane);
          }
          const __m256 gbp = _mm256_mul_ps(g, bp);
          lp = _mm256_add_ps(s2, gbp);
          hp = _mm256_sub_ps(_mm256_sub_ps(in, _mm256_mul_ps(damping, bp)), lp);
          s1 = _mm256_add_ps(bp, _mm256_sub_ps(increment, _mm256_sub_ps(rhs, bp)));
          s2 = clip(_mm256_add_ps(lp, gbp), 6.5f);
        } else
#endif
        {
        hp = _mm256_mul_ps(
            _mm256_sub_ps(_mm256_sub_ps(in, _mm256_mul_ps(dg, s1)), s2), inv);
        const __m256 ghp = _mm256_mul_ps(g, hp);
        bp = _mm256_add_ps(ghp, s1);
        s1 = _mm256_add_ps(ghp, bp);
        if (f[0]->pair_law_) {
          s1 = PairLimitAvx2(f[0]->pair_inv_svf_->data(), s1);
        } else if (_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(b(-0.0f), s1),
                                               b(3.6f), _CMP_GT_OQ))) {
          if (zener == ZenerClamp) {
            const __m256 absS1 = _mm256_andnot_ps(b(-0.0f), s1);
            const __m256 overKnee = _mm256_cmp_ps(absS1, b(3.6f), _CMP_GT_OQ);
            const __m256 x = _mm256_div_ps(_mm256_sub_ps(absS1, b(3.6f)), b(0.7f));
            const __m256 x2 = _mm256_mul_ps(x, x);
            const __m256 n = _mm256_mul_ps(x, _mm256_add_ps(b(135135.0f),
                _mm256_mul_ps(x2, _mm256_add_ps(b(17325.0f),
                _mm256_mul_ps(x2, _mm256_add_ps(b(378.0f), x2))))));
            const __m256 d = _mm256_add_ps(b(135135.0f), _mm256_mul_ps(x2,
                _mm256_add_ps(b(62370.0f), _mm256_mul_ps(x2,
                _mm256_add_ps(b(3150.0f), _mm256_mul_ps(x2, b(28.0f)))))));
            __m256 tanhX = _mm256_div_ps(n, d);
            tanhX = select(_mm256_cmp_ps(x, b(4.97f), _CMP_GT_OQ), b(1.0f), tanhX);
            const __m256 y = _mm256_add_ps(b(3.6f), _mm256_mul_ps(b(0.7f), tanhX));
            const __m256 signedY = _mm256_xor_ps(y, _mm256_and_ps(s1, b(-0.0f)));
            s1 = select(overKnee, signedY, s1);
          } else {
            float lane[8]; _mm256_storeu_ps(lane, s1);
            for (int j = 0; j < Count; ++j) lane[j] = zener(lane[j], 3.6f, 0.7f);
            lane[6] = lane[0]; lane[7] = lane[1];
            s1 = _mm256_loadu_ps(lane);
          }
        }
        const __m256 gbp = _mm256_mul_ps(g, bp);
        lp = _mm256_add_ps(gbp, s2);
        s2 = clip(_mm256_add_ps(gbp, lp), 6.5f);
        }
        const __m256 filtered = select(hpMask, hp,
            select(bpMask, _mm256_xor_ps(bp, b(-0.0f)), lp));
#if defined(AMBIKA_EXPERIMENTAL_PARTIAL_HP)
        const __m128 filteredLo = _mm256_castps256_ps128(filtered);
        __m128 hpFloatLo;
        if constexpr (Count == 2) {
          // Only two live lanes: preserve their exact double recurrence.
          __m128d low = _mm256_castpd256_pd128(hpLo);
          low = _mm_add_pd(low, _mm_mul_pd(_mm256_castpd256_pd128(hpCoeff),
                         _mm_sub_pd(_mm_cvtps_pd(filteredLo), low)));
          hpLo = _mm256_insertf128_pd(_mm256_setzero_pd(), low, 0);
          hpFloatLo = _mm_cvtpd_ps(low);
        } else {
          hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                      _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
          hpFloatLo = _mm256_cvtpd_ps(hpLo);
        }
        __m128 hpFloatHi = _mm_setzero_ps();
        if constexpr (Count > 4) {
          const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
          hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                      _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
          hpFloatHi = _mm256_cvtpd_ps(hpHi);
        }
        const __m256 hpFloat = _mm256_insertf128_ps(
            _mm256_castps128_ps256(hpFloatLo), hpFloatHi, 1);
#else
        const __m128 filteredLo = _mm256_castps256_ps128(filtered);
        const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
        hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                     _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
        hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                     _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
        const __m256 hpFloat = _mm256_insertf128_ps(
            _mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
#endif
        const __m256 x = _mm256_mul_ps(_mm256_sub_ps(filtered, hpFloat), vca);
        outlp = _mm256_add_ps(outlp, _mm256_mul_ps(lpcoeff, _mm256_sub_ps(x, outlp)));
        y = clip(outlp, kSvfOutputRail);
        if (f[0]->inner_ != 1) {
          for (int k = 0; k < kDecimatorSections; ++k) {
            const auto& d = f[0]->dec_[k];
            const __m256 bx = _mm256_mul_ps(b(d.b0), y);
            const __m256 next = _mm256_add_ps(bx, z1[k]);
            z1[k] = _mm256_add_ps(_mm256_sub_ps(_mm256_mul_ps(b(d.b1), y),
                                                 _mm256_mul_ps(b(d.a1), next)), z2[k]);
            z2[k] = _mm256_sub_ps(bx, _mm256_mul_ps(b(d.a2), next));
            y = next;
          }
        }
      }
      float lane[8]; _mm256_storeu_ps(lane, _mm256_mul_ps(y, levelGain));
      for (int j = 0; j < Count; ++j) output[j] = lane[j];
    output += 6;
    if (++held == input_hold) { input += 6; held = 0; }
    }
    uint32_t noiseLane[8];
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(noiseLane), noise);
    double inHpLane[8];
    _mm256_storeu_pd(inHpLane, inHpLo);
    _mm256_storeu_pd(inHpLane + 4, inHpHi);
    for (int j = 0; j < Count; ++j) {
      f[j]->noise_ = noiseLane[j];
      f[j]->in_hp_low_ = inHpLane[j];
    }
    save([](auto& q, float x) { q.s1_ = x; }, s1);
    save([](auto& q, float x) { q.s2_ = x; }, s2);
    save([](auto& q, float x) { q.out_lp_ = x; }, outlp);
    double hp[8] = {};
    _mm256_storeu_pd(hp, hpLo);
#if defined(AMBIKA_EXPERIMENTAL_PARTIAL_HP)
    if constexpr (Count > 4) _mm256_storeu_pd(hp + 4, hpHi);
#else
    _mm256_storeu_pd(hp + 4, hpHi);
#endif
    for (int j = 0; j < Count; ++j) f[j]->out_hp_low_ = hp[j];
    if (f[0]->inner_ != 1) {
      for (int k = 0; k < kDecimatorSections; ++k) {
        save([&](auto& q, float x) { q.dec_[k].z1 = x; }, z1[k]);
        save([&](auto& q, float x) { q.dec_[k].z2 = x; }, z2[k]);
      }
    }
    return true;
#else
    return false;
#endif
  }


template bool VoiceFilter::ProcessSix<2>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<3>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<4>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<5>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<6>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::Process4PSix<2>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::Process4PSix<3>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::Process4PSix<4>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::Process4PSix<5>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::Process4PSix<6>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSvfSix<2>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<3>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<4>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<5>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<6>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));

}  // namespace ambika_filters
