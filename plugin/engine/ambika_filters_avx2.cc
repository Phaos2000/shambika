#include "ambika_filters.h"

#if defined(_M_AVX2) || defined(__AVX2__)
#include <immintrin.h>
#include "dsp_cpu.h"
#include "mission_decay_pair.h"
#include "mission_periodic_lut.h"
#endif

namespace ambika_filters {

// Isolated AVX2 implementations. Only entered after runtime CPU/OS checks.
// All active lanes keep the original scalar/SSE arithmetic order.
template<int Count>
bool VoiceFilter::ProcessSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if (f[j]->card_ != CARD_SMR4 || f[j]->inner_ != f[0]->inner_ ||
          f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
          f[j]->core_rate_ != f[0]->core_rate_) {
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
    auto tanhWithSquare = [&] (__m256 x, __m256 x2) {
      const __m256 n = mul(x, add(b(135135.f), mul(x2, add(b(17325.f), mul(x2, add(b(378.f), x2))))));
      const __m256 d = add(b(135135.f), mul(x2, add(b(62370.f), mul(x2, add(b(3150.f), mul(x2, b(28.f)))))));
      const __m256 absX = _mm256_andnot_ps(b(-0.0f), x);
      const __m256 signedOne = _mm256_or_ps(_mm256_and_ps(b(-0.0f), x), b(1.f));
      return _mm256_blendv_ps(div(n, d), signedOne,
                             _mm256_cmp_ps(absX, b(4.97f), _CMP_GT_OQ));
    };
    auto tanh = [&] (__m256 x) { return tanhWithSquare(x, mul(x, x)); };
    const float S = kThermal2 / 0.0211f, invS = 0.0211f / kThermal2;
    const float Sfb = kThermal2 / 0.0909f;
    const __m256 wS = mul(pack([](auto& q) { return q.w_; }), b(S));
    const __m256 kSfb = mul(pack([](auto& q) { return q.k_; }), b(Sfb));
    const __m256 step = b(f[0]->step_), half = b(0.5f * f[0]->step_);
    const __m256 ffCoeff = pack([](auto& q) { return q.ff_coeff_; });
    __m256 ffLow = pack([](auto& q) { return q.ff_low_; });
    const __m256 vcaScale = pack([](auto& q) { return q.vca_scale_; });
    const __m256 vcaInv = pack([](auto& q) { return q.vca_inv_scale_; });
    const __m256 vcaGain = pack([](auto& q) { return q.vca_gain_; });
    const __m256 levelGain = pack([](auto& q) { return q.level_gain_; });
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
      auto derivative = [&] (const __m256* state, __m256 ff, __m256* d) {
        __m256 prev = sub(in, mul(kSfb, tanh(div(sub(state[3], mul(b(0.237f), ff)), b(Sfb)))));
        for (int i = 0; i < 4; ++i) {
          const __m256 e = mul(sub(prev, state[i]), b(invS)), e2 = mul(e, e);
          d[i] = mul(wS, add(tanhWithSquare(e, e2), div(mul(b(0.02f), e2), add(b(1.f), e2))));
          prev = state[i];
        }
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
          for (int i = 0; i < 4; ++i) {
            const auto total = add(sum[i], d[i]);
            v[i] = _mm256_min_ps(b(6.5f), _mm256_max_ps(b(-6.5f), add(v[i], mul(b(f[0]->step_/6.f), total))));
          }
        }
        const __m256 filtered = _mm256_blendv_ps(v[3], v[1], poleMask);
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
      float lane[8]; _mm256_storeu_ps(lane, mul(y, levelGain));
      for (int j = 0; j < Count; ++j) output[j] = lane[j];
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


template<int Count>
bool VoiceFilter::Process4PSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                                float (*zener)(float, float, float)) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if ((f[j]->card_ != CARD_4P || f[j]->extras_) || f[j]->inner_ != f[0]->inner_ ||
          f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
          f[j]->core_rate_ != f[0]->core_rate_) {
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
            float lane[8];
            _mm256_storeu_ps(lane, v[0]);
            for (int j = 0; j < Count; ++j) lane[j] = PairLimit(f[0]->pair_inv_4p_, lane[j]);
            v[0] = _mm256_loadu_ps(lane);
          } else if (_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(b(-0.0f), v[0]), b(4.3f), _CMP_GT_OQ))) {
            float lane[8];
            _mm256_storeu_ps(lane, v[0]);
            for (int j = 0; j < Count; ++j) lane[j] = zener(lane[j], 4.3f, 0.7f);
            v[0] = _mm256_loadu_ps(lane);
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

template<int Count>
bool VoiceFilter::ProcessMissionSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                                   float (*zener)(float, float, float)) {
#if defined(_M_AVX2) || defined(__AVX2__)
#if defined(AMBIKA_MIXED_MISSION_BATCH)
  // Lanes may differ in pole mix and flavour; everything that sets the time
  // step (oversampling, sample rate) must still be shared.
  bool uniform = true;
  for (int j = 0; j < Count; ++j) {
    if (!f[j]->MissionBatchEligible() ||
        f[j]->inner_ != f[0]->inner_ ||
        f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
        f[j]->core_rate_ != f[0]->core_rate_) return false;
    if (f[j]->exact_4pm_ != f[0]->exact_4pm_) return false;
    uniform &= f[j]->pole_mix_ == f[0]->pole_mix_ && f[j]->flavour_ == f[0]->flavour_;
  }
  if (!uniform) {
    if (zener != ZenerClamp || f[0]->fit_4pm_) return false;
    return f[0]->exact_4pm_ ? ProcessMissionMixedImpl<Count, true>(f, input, output, samples, input_hold)
                            : ProcessMissionMixedImpl<Count>(f, input, output, samples, input_hold);
  }
#else
  for (int j = 0; j < Count; ++j) {
    if (!f[j]->MissionBatchEligible() || f[j]->pole_mix_ != f[0]->pole_mix_ || f[j]->flavour_ != f[0]->flavour_ ||
        f[j]->inner_ != f[0]->inner_ || f[j]->exact_4pm_ != f[0]->exact_4pm_ ||
        f[j]->substeps_ != f[0]->substeps_ || f[j]->step_ != f[0]->step_ ||
        f[j]->core_rate_ != f[0]->core_rate_) return false;
  }
#endif
  if (f[0]->exact_4pm_) {
    const bool wobble = f[0]->flavour_ == FLAVOUR_WOBBLY || f[0]->flavour_ == FLAVOUR_WHACKY;
    if (wobble) {
      if (FirstCellInLoop(f[0]->pole_mix_)) return ProcessMissionSixImpl<false, true, Count, false, true>(f, input, output, samples, input_hold, zener);
      if (ambika::plugin::DspMissionDecayEnabled() && (_mm_getcsr() & 0x6000u) == 0) {
#if defined(AMBIKA_DECAY_COUNT_HOOK)
        ambika::plugin::DspMissionDecayCountBlock();
#endif
        return ProcessMissionSixImpl<true, true, Count, true, true>(f, input, output, samples, input_hold, zener);
      }
      return ProcessMissionSixImpl<true, true, Count, false, true>(f, input, output, samples, input_hold, zener);
    }
    if (FirstCellInLoop(f[0]->pole_mix_))
      return ProcessMissionSixImpl<false, false, Count, false, true>(f, input, output, samples, input_hold, zener);
    return ProcessMissionSixImpl<true, false, Count, false, true>(f, input, output, samples, input_hold, zener);
  }
  const bool wobble = f[0]->flavour_ == FLAVOUR_WOBBLY || f[0]->flavour_ == FLAVOUR_WHACKY;
  if (wobble) {
    if (FirstCellInLoop(f[0]->pole_mix_)) return ProcessMissionSixImpl<false, true, Count>(f, input, output, samples, input_hold, zener);
    if (ambika::plugin::DspMissionDecayEnabled() && (_mm_getcsr() & 0x6000u) == 0) {
#if defined(AMBIKA_DECAY_COUNT_HOOK)
      ambika::plugin::DspMissionDecayCountBlock();
#endif
      return ProcessMissionSixImpl<true, true, Count, true>(f, input, output, samples, input_hold, zener);
    }
    return ProcessMissionSixImpl<true, true, Count>(f, input, output, samples, input_hold, zener);
  }
  if (FirstCellInLoop(f[0]->pole_mix_))
    return ProcessMissionSixImpl<false, false, Count>(f, input, output, samples, input_hold, zener);
  return ProcessMissionSixImpl<true, false, Count>(f, input, output, samples, input_hold, zener);
#else
  return false;
#endif
}

#if defined(_M_AVX2) || defined(__AVX2__)
namespace {
// CANDIDATE filter-4pm-exact3: VoiceFilter::PairLimit with the sign-selected
// exact tables (x >= 0: pos, else neg), lane-wise. Same float operations as
// the scalar form: a = |x| * 256, i = (int)a, t[i] + (a - i) * (t[i+1] - t[i]),
// last entry at or above the table end (0 for NaN), then copysign.
// negOffset: neg - pos in floats (both tables live in one static array).
inline __m256 ExactPairLimit8(__m256 x, const float* pos, __m256i negOffset,
                              __m256 posLast, __m256 negLast, int size) {
  const __m256 signBit = _mm256_set1_ps(-0.0f);
  const __m256 a = _mm256_mul_ps(_mm256_andnot_ps(signBit, x), _mm256_set1_ps(256.0f));
  const __m256 end = _mm256_set1_ps(static_cast<float>(size - 1));
  const __m256 inRange = _mm256_cmp_ps(a, end, _CMP_LT_OQ);
  const __m256 neg = _mm256_cmp_ps(x, _mm256_setzero_ps(), _CMP_NGE_UQ);
  __m256i i = _mm256_cvttps_epi32(_mm256_min_ps(a, end));
  i = _mm256_min_epi32(_mm256_max_epi32(i, _mm256_setzero_si256()), _mm256_set1_epi32(size - 2));
  const __m256 fi = _mm256_cvtepi32_ps(i);
  const __m256i g = _mm256_add_epi32(i, _mm256_and_si256(_mm256_castps_si256(neg), negOffset));
  const __m256 t0 = _mm256_i32gather_ps(pos, g, 4);
  const __m256 t1 = _mm256_i32gather_ps(pos + 1, g, 4);
  __m256 y = _mm256_add_ps(t0, _mm256_mul_ps(_mm256_sub_ps(a, fi), _mm256_sub_ps(t1, t0)));
  const __m256 last = _mm256_or_ps(_mm256_and_ps(neg, negLast), _mm256_andnot_ps(neg, posLast));
  y = _mm256_or_ps(_mm256_and_ps(inRange, y), _mm256_andnot_ps(inRange, last));
  y = _mm256_and_ps(y, _mm256_cmp_ps(a, a, _CMP_ORD_Q));
  return _mm256_or_ps(_mm256_andnot_ps(signBit, y), _mm256_and_ps(signBit, x));
}
}  // namespace
#endif

#if defined(_M_AVX2) || defined(__AVX2__)
template<bool fast_first, bool wobble, int Count, bool fast_decay, bool exact>
bool VoiceFilter::ProcessMissionSixImpl(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                                       float (*zener)(float, float, float)) {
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
    const __m256 x2 = mul(x, x);
    const __m256 n = mul(x, add(b(135135.f), mul(x2, add(b(17325.f), mul(x2, add(b(378.f), x2))))));
    const __m256 d = add(b(135135.f), mul(x2, add(b(62370.f), mul(x2, add(b(3150.f), mul(x2, b(28.f)))))));
    __m256 y = div(n, d);
    y = select(_mm256_cmp_ps(x, b(4.97f), _CMP_GT_OQ), b(1.f), y);
    return select(_mm256_cmp_ps(x, b(-4.97f), _CMP_LT_OQ), b(-1.f), y);
  };
  const float Sfb = kThermal2 / 0.0909091f;
  const float ffRatio = 0.00990099f / 0.0909091f;
  const __m256 baseW = pack([](auto& q) { return q.w_; });
  __m256 negW = _mm256_xor_ps(baseW, b(-0.0f));
  const __m256 wMax = b(0.7f / f[0]->step_);
#if defined(AMBIKA_LUT_TEST_HOOK)
  const bool use_periodic_lut = ambika::plugin::DspMissionLutTestEnabled();
#endif
  auto wobbleRate = [&](const __m256 state) {
    // Same table, clamping, truncation and interpolation as FastCutoffExp2.
    const __m256 x = _mm256_min_ps(b(3.0f), _mm256_max_ps(b(-3.0f),mul(b(1.07f),state)));
    const __m256 pos = mul(add(x,b(3.0f)),b(8.0f));
    const __m256i idx = _mm256_min_epi32(_mm256_set1_epi32(48),_mm256_max_epi32(_mm256_setzero_si256(),_mm256_cvttps_epi32(pos)));
    __m256 a, delta;
#if defined(AMBIKA_LUT_TEST_HOOK)
    if (!use_periodic_lut) {
      a = _mm256_i32gather_ps(kFastCutoffExp2Table,idx,4);
      delta = sub(_mm256_i32gather_ps(kFastCutoffExp2Table,_mm256_add_epi32(idx,_mm256_set1_epi32(1)),4),a);
    } else
#endif
      mission_periodic_lut::lookup(idx,a,delta);
    const __m256 frac = sub(pos,_mm256_cvtepi32_ps(idx));
    return _mm256_min_ps(wMax,mul(baseW,add(a,mul(frac,delta))));
  };
  const __m256 kSfb = mul(pack([](auto& q) { return q.LoopGain4P(); }), b(Sfb));
  const __m256 step = b(f[0]->step_), half = b(0.5f * f[0]->step_);
  __m256 decayHalf, decayFull, mix[4];
  if constexpr (fast_first && !wobble) {
    // The liquid flavour holds w constant throughout this span. Reuse the
    // original scalar exp results across the core substeps and output samples.
    float halfLane[8] = {}, fullLane[8] = {};
    for (int j = 0; j < Count; ++j) {
      const float rate = -FourPmFastRatio() * f[j]->w_;
      halfLane[j] = ambika_exp::DecayExp(rate * (0.5f * f[0]->step_));
      fullLane[j] = ambika_exp::DecayExp(rate * f[0]->step_);
    }
    halfLane[6] = halfLane[0];
    halfLane[7] = halfLane[1];
    fullLane[6] = fullLane[0];
    fullLane[7] = fullLane[1];
    decayHalf = _mm256_loadu_ps(halfLane);
    decayFull = _mm256_loadu_ps(fullLane);

  }
  __m256 sfmLow = pack([](auto& q) { return q.sfm_low_; });
  const __m256 sfmCoeff = pack([](auto& q) { return q.sfm_step_coeff_; });
  const float* m = MissionPoleMix(f[0]->pole_mix_);
  for (int i = 0; i < 4; ++i) mix[i] = b(m[i]);
  const bool soft = f[0]->flavour_ == FLAVOUR_MS || f[0]->flavour_ == FLAVOUR_WHACKY;
  const float knee = soft ? 0.65f : 3.1f, limit = soft ? 0.20f : 0.7f;
  const bool fit = f[0]->fit_4pm_;
  // CANDIDATE filter-4pm-exact3: the section 13 exact law in the batch.
  // exactIn: Shruthi input gain (every flavour); exactLim: pair-law limiter
  // on cell 1 (Liquid/Wobbly). All lanes share step_, hence the tables.
  const bool exactIn = exact && FourPmExactOsc();
  const bool exactLim = exact && !soft;
  const __m256 exactInGain = b(exact ? FourPmExactInputGain() : 1.0f);
  const float* exactPos = exactLim ? f[0]->exact_inv_pos_[0] : nullptr;
  const float* exactNeg = exactLim ? f[0]->exact_inv_neg_[0] : nullptr;
  const __m256i exactNegOffset = _mm256_set1_epi32(exactLim ? static_cast<int>(exactNeg - exactPos) : 0);
  const __m256 exactPosLast = b(exactLim ? exactPos[kPairInvSize - 1] : 0.0f);
  const __m256 exactNegLast = b(exactLim ? exactNeg[kPairInvSize - 1] : 0.0f);
  const __m256 ffCoeff = pack([](auto& q) { return q.ff_coeff_; });
  const __m256 inputHpCoeff = pack([](auto& q) { return q.in_hp_coeff_; });
  __m256 ffLow = pack([](auto& q) { return q.ff_low_; });
  __m256 mixLow = pack([](auto& q) { return q.mission_mix_low_; });
  const __m256 mixCoeff = pack([](auto& q) { return q.out_lp_coeff_; });
  const __m256 levelGain = pack([](auto& q) { return q.level_gain_; });
  __m256 vcaGain = pack([](auto& q) { return q.vca_gain_; });
  const __m256 vcaScale = b(f[0]->vca_scale_), vcaInv = b(f[0]->vca_inv_scale_);
  // Exact mode: output OTA input offset (scalar ProcessCore uses the same form).
  const bool vcaOfsOn = exact && FourPmExactVcaOfs() != 0.0f;
  const __m256 vcaOfs = b(exact ? FourPmExactVcaOfs() : 0.0f), vcaOfsDc = b(exact ? FastTanh(FourPmExactVcaOfs()) : 0.0f);
  __m256 outLp = pack([](auto& q) { return q.out_lp_; });
  __m256d hpLo = _mm256_set_pd(f[3]->out_hp_low_, f[2]->out_hp_low_, f[1]->out_hp_low_, f[0]->out_hp_low_);
  __m256d hpHi = _mm256_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_, f[5]->out_hp_low_, f[4]->out_hp_low_);
  const __m256d hpCoeff = _mm256_set1_pd(f[0]->out_hp_coeff_);
  // campaign2 step 1: per-call locals. MSVC has no type-based alias analysis,
  // so member reads through f[0] were repeated after every store. Same values.
  const int inner = f[0]->inner_, substeps = f[0]->substeps_;
  const float stepScalar = f[0]->step_;
  __m256 dec1[kDecimatorSections], dec2[kDecimatorSections];
  __m256 decB0[kDecimatorSections], decB1[kDecimatorSections], decA1[kDecimatorSections], decA2[kDecimatorSections];
  if (inner != 1) for (int k = 0; k < kDecimatorSections; ++k) {
    dec1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
    dec2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
    const auto& d = f[0]->dec_[k];
    decB0[k] = b(d.b0); decB1[k] = b(d.b1); decA1[k] = b(d.a1); decA2[k] = b(d.a2);
  }
  __m256 v[4];
  for (int i = 0; i < 4; ++i) v[i] = pack([&](auto& q) { return q.v_[i]; });
  // campaign2 step 1: the noise LCG, input coupling high-pass (double) and
  // input scaling run lane-wise in registers. Lane layout as pack(): voices
  // 0..5 then 0,1. Every lane performs the original scalar operations in the
  // original order (uint32 wrap multiply-add, int32->float convert, float
  // multiply/add, float->double, double sub/mul/add, double->float, float
  // sub/mul), so values are identical. Lanes >= Count are forced to +0.0f
  // exactly as the zero-initialized array did, and their state is never saved.
  alignas(32) uint32_t noiseInit[8];
  for (int j = 0; j < 8; ++j) noiseInit[j] = f[j < 6 ? j : j - 6]->noise_;
  __m256i noiseV = _mm256_load_si256(reinterpret_cast<const __m256i*>(noiseInit));
  __m256d inHpLo = _mm256_set_pd(f[3]->in_hp_low_, f[2]->in_hp_low_, f[1]->in_hp_low_, f[0]->in_hp_low_);
  __m256d inHpHi = _mm256_set_pd(f[1]->in_hp_low_, f[0]->in_hp_low_, f[5]->in_hp_low_, f[4]->in_hp_low_);
  const __m256d inHpCoeffLo = _mm256_set_pd(f[3]->in_hp_coeff_, f[2]->in_hp_coeff_, f[1]->in_hp_coeff_, f[0]->in_hp_coeff_);
  const __m256d inHpCoeffHi = _mm256_set_pd(f[1]->in_hp_coeff_, f[0]->in_hp_coeff_, f[5]->in_hp_coeff_, f[4]->in_hp_coeff_);
  alignas(32) int32_t activeInit[8];
  for (int j = 0; j < 8; ++j) activeInit[j] = (j < 6 ? j : j - 6) < Count ? -1 : 0;
  const __m256 activeMask = _mm256_castsi256_ps(_mm256_load_si256(reinterpret_cast<const __m256i*>(activeInit)));
  const __m256i lcgMul = _mm256_set1_epi32(1664525), lcgAdd = _mm256_set1_epi32(1013904223);
  for (int sample = 0, held = 0; sample < samples; ++sample) {
    // input holds 6 floats per frame; lanes 4..7 = inputs 4,5,0,1.
    const __m128 in0123 = _mm_loadu_ps(input);
    const __m128 in45 = _mm_castpd_ps(_mm_load_sd(reinterpret_cast<const double*>(input + 4)));
    const __m256 inV = _mm256_insertf128_ps(_mm256_castps128_ps256(in0123), _mm_movelh_ps(in45, in0123), 1);
    noiseV = _mm256_add_epi32(_mm256_mullo_epi32(noiseV, lcgMul), lcgAdd);
    const __m256 raw = add(inV, mul(_mm256_cvtepi32_ps(noiseV), b(1e-5f / 2147483648.0f)));
    inHpLo = _mm256_add_pd(inHpLo, _mm256_mul_pd(inHpCoeffLo, _mm256_sub_pd(_mm256_cvtps_pd(_mm256_castps256_ps128(raw)), inHpLo)));
    inHpHi = _mm256_add_pd(inHpHi, _mm256_mul_pd(inHpCoeffHi, _mm256_sub_pd(_mm256_cvtps_pd(_mm256_extractf128_ps(raw, 1)), inHpHi)));
    const __m256 inHpF = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm256_cvtpd_ps(inHpLo)), _mm256_cvtpd_ps(inHpHi), 1);
    const __m256 coupledIn = exactIn ? mul(sub(raw, inHpF), exactInGain) : sub(raw, inHpF);
    const __m256 rawIn = _mm256_and_ps(activeMask, mul(b(-0.33f), coupledIn));
    __m256 y = _mm256_setzero_ps();
    for (int c = 0; c < inner; ++c) {
      mixLow = add(mixLow, mul(mixCoeff, sub(rawIn, mixLow)));
      const __m256 in = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), mixLow));
      ffLow = add(ffLow, mul(ffCoeff, sub(in, ffLow)));
      const __m256 ff = sub(in, ffLow);
      const __m256 ffScaled = mul(b(ffRatio), ff);  // campaign2 step 1: loop-invariant across substeps
      for (int s = 0; s < substeps; ++s) {
        if constexpr (wobble) {
          const __m256 rate = wobbleRate(sfmLow);
          negW = _mm256_xor_ps(rate,b(-0.0f));
          if constexpr (fast_first) {
            if constexpr (fast_decay) {
              mission_decay_pair::calculate<Count>(rate, stepScalar, decayHalf, decayFull, true);
            } else {
            alignas(32) float lanes[8], halfLane[8]={}, fullLane[8]={};
            _mm256_store_ps(lanes,rate);
            // Keep each original scalar exponential and operation order.
            for (int j=0;j<Count;++j) {
              const float r = -FourPmFastRatio() * lanes[j];
              halfLane[j] = ambika_exp::DecayExp(r * (0.5f * stepScalar));
              fullLane[j] = ambika_exp::DecayExp(r * stepScalar);
            }
            decayHalf = _mm256_loadu_ps(halfLane);
            decayFull = _mm256_loadu_ps(fullLane);
            }
          }
        }
        __m256 d1[4], d2[4], mid[4];
        const __m256 x1 = sub(in, mul(kSfb, tanh(div(sub(v[3], ffScaled), b(Sfb)))));
        if constexpr (fast_first)
          mid[0] = add(_mm256_xor_ps(mul(b(FourPmFastGain()), x1), b(-0.0f)), mul(add(v[0], mul(b(FourPmFastGain()), x1)), decayHalf));
        else
          d1[0] = mul(negW, add(x1, v[0]));
        for (int i = 1; i < 4; ++i) d1[i] = mul(negW, add(v[i-1], v[i]));
        for (int i = fast_first ? 1 : 0; i < 4; ++i) mid[i] = add(v[i], mul(half, d1[i]));
        if constexpr (fast_first) {
          if (soft) {
            if (zener == ZenerClamp) {
              const __m256 a = _mm256_andnot_ps(b(-0.0f), mid[0]);
              const __m256 mask = _mm256_cmp_ps(a, b(knee), _CMP_GT_OQ);
#if defined(AMBIKA_BRANCHLESS_CLIP2)
              {
#else
              if (_mm256_movemask_ps(mask)) {
#endif
                const __m256 y = add(b(knee),mul(b(limit),tanh(div(sub(a,b(knee)),b(limit)))));
                const __m256 signedY = _mm256_xor_ps(y,_mm256_and_ps(mid[0],b(-0.0f)));
                mid[0] = select(mask,signedY,mid[0]);
              }
            } else {
              float lane[8]; _mm256_storeu_ps(lane, mid[0]);
              for (int j=0;j<Count;++j) lane[j]=zener(lane[j],knee,limit);
              mid[0]=_mm256_loadu_ps(lane);
            }
          }
        }
        const __m256 x2 = sub(in, mul(kSfb, tanh(div(sub(mid[3], ffScaled), b(Sfb)))));
        if constexpr (fast_first)
          v[0] = add(_mm256_xor_ps(mul(b(FourPmFastGain()), x2), b(-0.0f)), mul(add(v[0], mul(b(FourPmFastGain()), x2)), decayFull));
        else
          d2[0] = mul(negW, add(x2, mid[0]));
        for (int i = 1; i < 4; ++i) d2[i] = mul(negW, add(mid[i-1], mid[i]));
        for (int i = fast_first ? 1 : 0; i < 4; ++i) v[i] = add(v[i], mul(step, d2[i]));
        const __m256 absFirst = _mm256_andnot_ps(b(-0.0f), v[0]);
        const __m256 clipMask = _mm256_cmp_ps(absFirst, b(knee), _CMP_GT_OQ);
        if (exactLim) {
          v[0] = ExactPairLimit8(v[0], exactPos, exactNegOffset, exactPosLast, exactNegLast, kPairInvSize);
        } else if (fit && !soft) {
          // CANDIDATE filter-4pm-fit-20261205: same tables as the scalar path.
          float lane[8]; _mm256_storeu_ps(lane, v[0]);
          for (int j = 0; j < Count; ++j) lane[j] = f[j]->FitLimit(lane[j]);
          v[0] = _mm256_loadu_ps(lane);
        } else
#if defined(AMBIKA_BRANCHLESS_CLIP)
        if (zener == ZenerClamp) {
          const __m256 y = add(b(knee),mul(b(limit),tanh(div(sub(absFirst,b(knee)),b(limit)))));
          const __m256 signedY = _mm256_xor_ps(y,_mm256_and_ps(v[0],b(-0.0f)));
          v[0] = select(clipMask,signedY,v[0]);
        } else
#endif
        if (_mm256_movemask_ps(clipMask)) {
          if (zener == ZenerClamp) {
            const __m256 y = add(b(knee),mul(b(limit),tanh(div(sub(absFirst,b(knee)),b(limit)))));
            const __m256 signedY = _mm256_xor_ps(y,_mm256_and_ps(v[0],b(-0.0f)));
            v[0] = select(clipMask,signedY,v[0]);
          } else {
            float lane[8]; _mm256_storeu_ps(lane, v[0]);
            for (int j = 0; j < Count; ++j) lane[j] = zener(lane[j], knee, limit);
            v[0] = _mm256_loadu_ps(lane);
          }
        }
        for (int i = 1; i < 4; ++i) v[i] = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), v[i]));
        sfmLow = add(sfmLow, mul(sfmCoeff, sub(v[0], sfmLow)));
      }
      __m256 poles = add(mul(mix[0], v[0]), mul(mix[1], v[1]));
      poles = add(add(poles, mul(mix[2], v[2])), mul(mix[3], v[3]));
      const __m256 inverted = _mm256_xor_ps(poles, b(-0.0f));
      const __m256 filtered = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), inverted));
      const __m256d lo = _mm256_cvtps_pd(_mm256_castps256_ps128(filtered));
      hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff, _mm256_sub_pd(lo, hpLo)));
      hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff, _mm256_sub_pd(_mm256_cvtps_pd(_mm256_extractf128_ps(filtered, 1)), hpHi)));
      const __m256 hp = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
      const __m256 out = sub(filtered, hp);
      __m256 vca = vcaOfsOn
          ? mul(mul(vcaScale, sub(tanh(add(mul(out, vcaInv), vcaOfs)), vcaOfsDc)), vcaGain)
          : mul(mul(vcaScale, tanh(mul(out, vcaInv))), vcaGain);
      vca = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), vca));
      outLp = add(outLp, mul(mixCoeff, sub(vca, outLp)));
      y = outLp;
      if (inner != 1) for (int k = 0; k < kDecimatorSections; ++k) {
        const __m256 bx = mul(decB0[k], y), next = add(bx, dec1[k]);
        dec1[k] = add(sub(mul(decB1[k], y), mul(decA1[k], next)), dec2[k]);
        dec2[k] = sub(bx, mul(decA2[k], next)); y = next;
      }
    }
    const __m256 scaled = mul(y,levelGain);
    if constexpr (Count == 6) {
      _mm_storeu_ps(output, _mm256_castps256_ps128(scaled));
      _mm_store_sd(reinterpret_cast<double*>(output + 4), _mm_castps_pd(_mm256_extractf128_ps(scaled, 1)));
    } else {
      float lane[8]; _mm256_storeu_ps(lane, scaled);
      for (int j = 0; j < Count; ++j) output[j] = lane[j];
    }
    output += 6;
    if (++held == input_hold) { input += 6; held = 0; }
  }
  {
    alignas(32) uint32_t noiseOut[8]; _mm256_store_si256(reinterpret_cast<__m256i*>(noiseOut), noiseV);
    double inHp[8]; _mm256_storeu_pd(inHp, inHpLo); _mm256_storeu_pd(inHp + 4, inHpHi);
    for (int j = 0; j < Count; ++j) { f[j]->noise_ = noiseOut[j]; f[j]->in_hp_low_ = inHp[j]; }
  }
  for (int i = 0; i < 4; ++i) {
    float lane[8]; _mm256_storeu_ps(lane, v[i]);
    for (int j = 0; j < Count; ++j) f[j]->v_[i] = lane[j];
  }
  auto save = [&] (auto put, __m256 x) { float lane[8]; _mm256_storeu_ps(lane, x); for (int j=0;j < Count;++j) put(*f[j], lane[j]); };
  save([](auto& q, float x){ q.sfm_low_ = x; }, sfmLow);
  save([](auto& q, float x){ q.ff_low_ = x; }, ffLow);
  save([](auto& q, float x){ q.mission_mix_low_ = x; }, mixLow);
  save([](auto& q, float x){ q.out_lp_ = x; }, outLp);
  double hp[8] = {}; _mm256_storeu_pd(hp, hpLo); _mm256_storeu_pd(hp+4, hpHi);
  for (int j=0;j < Count;++j) f[j]->out_hp_low_ = hp[j];
  if (inner != 1) for (int k=0;k<kDecimatorSections;++k) {
    save([&](auto& q,float x){q.dec_[k].z1=x;},dec1[k]);
    save([&](auto& q,float x){q.dec_[k].z2=x;},dec2[k]);
  }
  return true;
}
#endif


#if defined(AMBIKA_MIXED_MISSION_BATCH) && (defined(_M_AVX2) || defined(__AVX2__))
// Mixed-setting Mission batch. The specialised ProcessMissionSixImpl forms
// differ only in (a) broadcast constants: pole-mix gains, clip knee/limit;
// (b) wobble: negW follows wobbleRate(sfmLow) or stays -w; (c) fast_first:
// first-cell update by the exponential form or by the ordinary RK2 form,
// with the soft clip on mid[0] only in the fast form. Here (a) become
// per-lane vectors holding each lane's own constant, and (b)/(c) are
// computed in both forms and chosen per lane with a bitwise select. Every
// lane therefore performs exactly the float operations, in the same order,
// as its own specialised form; the unchosen form is discarded bit-for-bit.
// ambika_exp::DecayExp is called only for lanes that use it (wobbly/whacky fast-first
// lanes each substep; liquid/MS fast-first lanes once per call), with the
// same argument expressions as the specialised forms.
template<int Count, bool exact>
bool VoiceFilter::ProcessMissionMixedImpl(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold) {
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
    const __m256 x2 = mul(x, x);
    const __m256 n = mul(x, add(b(135135.f), mul(x2, add(b(17325.f), mul(x2, add(b(378.f), x2))))));
    const __m256 d = add(b(135135.f), mul(x2, add(b(62370.f), mul(x2, add(b(3150.f), mul(x2, b(28.f)))))));
    __m256 y = div(n, d);
    y = select(_mm256_cmp_ps(x, b(4.97f), _CMP_GT_OQ), b(1.f), y);
    return select(_mm256_cmp_ps(x, b(-4.97f), _CMP_LT_OQ), b(-1.f), y);
  };
  auto laneMask = [&](auto pred) {
    return _mm256_castsi256_ps(_mm256_set_epi32(pred(*f[1]) ? -1 : 0, pred(*f[0]) ? -1 : 0, pred(*f[5]) ? -1 : 0, pred(*f[4]) ? -1 : 0,
                                                pred(*f[3]) ? -1 : 0, pred(*f[2]) ? -1 : 0, pred(*f[1]) ? -1 : 0, pred(*f[0]) ? -1 : 0));
  };
  auto isWob = [](const VoiceFilter& q) { return q.flavour_ == FLAVOUR_WOBBLY || q.flavour_ == FLAVOUR_WHACKY; };
  auto isSoft = [](const VoiceFilter& q) { return q.flavour_ == FLAVOUR_MS || q.flavour_ == FLAVOUR_WHACKY; };
  auto isFast = [](const VoiceFilter& q) { return !FirstCellInLoop(q.pole_mix_); };
  bool laneWob[6] = {}, laneFast[6] = {};
  bool anyWob = false, anyFast = false, anySlow = false, anyWobFast = false, anySoftFast = false;
  for (int j = 0; j < Count; ++j) {
    laneWob[j] = isWob(*f[j]); laneFast[j] = isFast(*f[j]);
    anyWob |= laneWob[j]; anyFast |= laneFast[j]; anySlow |= !laneFast[j];
    anyWobFast |= laneWob[j] && laneFast[j]; anySoftFast |= isSoft(*f[j]) && laneFast[j];
  }
  const __m256 wobMask = laneMask(isWob);
  const __m256 fastMask = laneMask(isFast);
  const __m256 softFastMask = laneMask([&](const VoiceFilter& q) { return isSoft(q) && isFast(q); });
  const float Sfb = kThermal2 / 0.0909091f;
  const float ffRatio = 0.00990099f / 0.0909091f;
  const __m256 baseW = pack([](auto& q) { return q.w_; });
  const __m256 negBaseW = _mm256_xor_ps(baseW, b(-0.0f));
  __m256 negW = negBaseW;
  const __m256 wMax = b(0.7f / f[0]->step_);
  auto wobbleRate = [&](const __m256 state) {
    // Same table, clamping, truncation and interpolation as FastCutoffExp2.
    const __m256 x = _mm256_min_ps(b(3.0f), _mm256_max_ps(b(-3.0f),mul(b(1.07f),state)));
    const __m256 pos = mul(add(x,b(3.0f)),b(8.0f));
    const __m256i idx = _mm256_min_epi32(_mm256_set1_epi32(48),_mm256_max_epi32(_mm256_setzero_si256(),_mm256_cvttps_epi32(pos)));
    __m256 a, delta;
    mission_periodic_lut::lookup(idx,a,delta);
    const __m256 frac = sub(pos,_mm256_cvtepi32_ps(idx));
    return _mm256_min_ps(wMax,mul(baseW,add(a,mul(frac,delta))));
  };
  // LoopGain4P() is k_ unless a 4PM candidate switch is on.
  const __m256 kSfb = mul(pack([](auto& q) { return q.LoopGain4P(); }), b(Sfb));
  const __m256 step = b(f[0]->step_), half = b(0.5f * f[0]->step_);
  // CANDIDATE filter-4pm-exact3: exact law per lane (see the uniform form).
  const bool exactIn = exact && FourPmExactOsc();
  bool anyExactLim = false;
  for (int j = 0; j < Count; ++j) anyExactLim |= exact && !isSoft(*f[j]);
  const __m256 exactLimMask = laneMask([&](const VoiceFilter& q) { return q.exact_4pm_ && !isSoft(q); });
  const __m256 exactInGain = b(exact ? FourPmExactInputGain() : 1.0f);
  const float* exactPos = anyExactLim ? f[0]->exact_inv_pos_[0] : nullptr;
  const float* exactNeg = anyExactLim ? f[0]->exact_inv_neg_[0] : nullptr;
  const __m256i exactNegOffset = _mm256_set1_epi32(anyExactLim ? static_cast<int>(exactNeg - exactPos) : 0);
  const __m256 exactPosLast = b(anyExactLim ? exactPos[kPairInvSize - 1] : 0.0f);
  const __m256 exactNegLast = b(anyExactLim ? exactNeg[kPairInvSize - 1] : 0.0f);
  // Liquid/MS fast-first lanes: w constant over the call, exponentials once
  // (same expressions as the fast_first && !wobble form). Wobbly/whacky
  // fast-first lanes overwrite their entries every substep.
  alignas(32) float halfLane[8] = {}, fullLane[8] = {};
  for (int j = 0; j < Count; ++j) {
    if (!laneFast[j] || laneWob[j]) continue;
    const float rate = -FourPmFastRatio() * f[j]->w_;
    halfLane[j] = ambika_exp::DecayExp(rate * (0.5f * f[0]->step_));
    fullLane[j] = ambika_exp::DecayExp(rate * f[0]->step_);
  }
  __m256 decayHalf = _mm256_load_ps(halfLane), decayFull = _mm256_load_ps(fullLane);
  __m256 sfmLow = pack([](auto& q) { return q.sfm_low_; });
  const __m256 sfmCoeff = pack([](auto& q) { return q.sfm_step_coeff_; });
  __m256 mix[4];
  for (int i = 0; i < 4; ++i) mix[i] = pack([&](auto& q) { return MissionPoleMix(q.pole_mix_)[i]; });
  const __m256 knee = pack([&](auto& q) { return isSoft(q) ? 0.65f : 3.1f; });
  const __m256 limit = pack([&](auto& q) { return isSoft(q) ? 0.20f : 0.7f; });
  const __m256 ffCoeff = pack([](auto& q) { return q.ff_coeff_; });
  __m256 ffLow = pack([](auto& q) { return q.ff_low_; });
  __m256 mixLow = pack([](auto& q) { return q.mission_mix_low_; });
  const __m256 mixCoeff = pack([](auto& q) { return q.out_lp_coeff_; });
  const __m256 levelGain = pack([](auto& q) { return q.level_gain_; });
  __m256 vcaGain = pack([](auto& q) { return q.vca_gain_; });
  const __m256 vcaScale = b(f[0]->vca_scale_), vcaInv = b(f[0]->vca_inv_scale_);
  // Exact mode: output OTA input offset (scalar ProcessCore uses the same form).
  const bool vcaOfsOn = exact && FourPmExactVcaOfs() != 0.0f;
  const __m256 vcaOfs = b(exact ? FourPmExactVcaOfs() : 0.0f);
  const __m256 vcaOfsDc = b(exact ? FastTanh(FourPmExactVcaOfs()) : 0.0f);
  __m256 outLp = pack([](auto& q) { return q.out_lp_; });
  __m256d hpLo = _mm256_set_pd(f[3]->out_hp_low_, f[2]->out_hp_low_, f[1]->out_hp_low_, f[0]->out_hp_low_);
  __m256d hpHi = _mm256_set_pd(f[1]->out_hp_low_, f[0]->out_hp_low_, f[5]->out_hp_low_, f[4]->out_hp_low_);
  const __m256d hpCoeff = _mm256_set1_pd(f[0]->out_hp_coeff_);
  const int inner = f[0]->inner_, substeps = f[0]->substeps_;
  const float stepScalar = f[0]->step_;
  __m256 dec1[kDecimatorSections], dec2[kDecimatorSections];
  __m256 decB0[kDecimatorSections], decB1[kDecimatorSections], decA1[kDecimatorSections], decA2[kDecimatorSections];
  if (inner != 1) for (int k = 0; k < kDecimatorSections; ++k) {
    dec1[k] = pack([&](auto& q) { return q.dec_[k].z1; });
    dec2[k] = pack([&](auto& q) { return q.dec_[k].z2; });
    const auto& d = f[0]->dec_[k];
    decB0[k] = b(d.b0); decB1[k] = b(d.b1); decA1[k] = b(d.a1); decA2[k] = b(d.a2);
  }
  __m256 v[4];
  for (int i = 0; i < 4; ++i) v[i] = pack([&](auto& q) { return q.v_[i]; });
  alignas(32) uint32_t noiseInit[8];
  for (int j = 0; j < 8; ++j) noiseInit[j] = f[j < 6 ? j : j - 6]->noise_;
  __m256i noiseV = _mm256_load_si256(reinterpret_cast<const __m256i*>(noiseInit));
  __m256d inHpLo = _mm256_set_pd(f[3]->in_hp_low_, f[2]->in_hp_low_, f[1]->in_hp_low_, f[0]->in_hp_low_);
  __m256d inHpHi = _mm256_set_pd(f[1]->in_hp_low_, f[0]->in_hp_low_, f[5]->in_hp_low_, f[4]->in_hp_low_);
  const __m256d inHpCoeffLo = _mm256_set_pd(f[3]->in_hp_coeff_, f[2]->in_hp_coeff_, f[1]->in_hp_coeff_, f[0]->in_hp_coeff_);
  const __m256d inHpCoeffHi = _mm256_set_pd(f[1]->in_hp_coeff_, f[0]->in_hp_coeff_, f[5]->in_hp_coeff_, f[4]->in_hp_coeff_);
  alignas(32) int32_t activeInit[8];
  for (int j = 0; j < 8; ++j) activeInit[j] = (j < 6 ? j : j - 6) < Count ? -1 : 0;
  const __m256 activeMask = _mm256_castsi256_ps(_mm256_load_si256(reinterpret_cast<const __m256i*>(activeInit)));
  const __m256i lcgMul = _mm256_set1_epi32(1664525), lcgAdd = _mm256_set1_epi32(1013904223);
  for (int sample = 0, held = 0; sample < samples; ++sample) {
    const __m128 in0123 = _mm_loadu_ps(input);
    const __m128 in45 = _mm_castpd_ps(_mm_load_sd(reinterpret_cast<const double*>(input + 4)));
    const __m256 inV = _mm256_insertf128_ps(_mm256_castps128_ps256(in0123), _mm_movelh_ps(in45, in0123), 1);
    noiseV = _mm256_add_epi32(_mm256_mullo_epi32(noiseV, lcgMul), lcgAdd);
    const __m256 raw = add(inV, mul(_mm256_cvtepi32_ps(noiseV), b(1e-5f / 2147483648.0f)));
    inHpLo = _mm256_add_pd(inHpLo, _mm256_mul_pd(inHpCoeffLo, _mm256_sub_pd(_mm256_cvtps_pd(_mm256_castps256_ps128(raw)), inHpLo)));
    inHpHi = _mm256_add_pd(inHpHi, _mm256_mul_pd(inHpCoeffHi, _mm256_sub_pd(_mm256_cvtps_pd(_mm256_extractf128_ps(raw, 1)), inHpHi)));
    const __m256 inHpF = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm256_cvtpd_ps(inHpLo)), _mm256_cvtpd_ps(inHpHi), 1);
    const __m256 coupledIn = exactIn ? mul(sub(raw, inHpF), exactInGain) : sub(raw, inHpF);
    const __m256 rawIn = _mm256_and_ps(activeMask, mul(b(-0.33f), coupledIn));
    __m256 y = _mm256_setzero_ps();
    for (int c = 0; c < inner; ++c) {
      mixLow = add(mixLow, mul(mixCoeff, sub(rawIn, mixLow)));
      const __m256 in = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), mixLow));
      ffLow = add(ffLow, mul(ffCoeff, sub(in, ffLow)));
      const __m256 ff = sub(in, ffLow);
      const __m256 ffScaled = mul(b(ffRatio), ff);
      for (int s = 0; s < substeps; ++s) {
        if (anyWob) {
          const __m256 rate = wobbleRate(sfmLow);
          negW = select(wobMask, _mm256_xor_ps(rate, b(-0.0f)), negBaseW);
          if (anyWobFast) {
            alignas(32) float lanes[8];
            _mm256_store_ps(lanes, rate);
            for (int j = 0; j < Count; ++j) {
              if (!(laneWob[j] && laneFast[j])) continue;
              const float r = -FourPmFastRatio() * lanes[j];
              halfLane[j] = ambika_exp::DecayExp(r * (0.5f * stepScalar));
              fullLane[j] = ambika_exp::DecayExp(r * stepScalar);
            }
            decayHalf = _mm256_load_ps(halfLane);
            decayFull = _mm256_load_ps(fullLane);
          }
        }
        __m256 d1[4], d2[4], mid[4];
        const __m256 x1 = sub(in, mul(kSfb, tanh(div(sub(v[3], ffScaled), b(Sfb)))));
        for (int i = 1; i < 4; ++i) d1[i] = mul(negW, add(v[i-1], v[i]));
        for (int i = 1; i < 4; ++i) mid[i] = add(v[i], mul(half, d1[i]));
        {
          __m256 midFast = _mm256_setzero_ps(), midSlow = _mm256_setzero_ps();
          if (anyFast) midFast = add(_mm256_xor_ps(mul(b(FourPmFastGain()), x1), b(-0.0f)), mul(add(v[0], mul(b(FourPmFastGain()), x1)), decayHalf));
          if (anySlow) { d1[0] = mul(negW, add(x1, v[0])); midSlow = add(v[0], mul(half, d1[0])); }
          mid[0] = select(fastMask, midFast, midSlow);
        }
        if (anySoftFast) {
          // Soft clip of the fast first cell (MS/whacky fast-first lanes only).
          const __m256 a = _mm256_andnot_ps(b(-0.0f), mid[0]);
          const __m256 mask = _mm256_and_ps(softFastMask, _mm256_cmp_ps(a, knee, _CMP_GT_OQ));
          if (_mm256_movemask_ps(mask)) {
            const __m256 yc = add(knee,mul(limit,tanh(div(sub(a,knee),limit))));
            const __m256 signedY = _mm256_xor_ps(yc,_mm256_and_ps(mid[0],b(-0.0f)));
            mid[0] = select(mask,signedY,mid[0]);
          }
        }
        const __m256 x2 = sub(in, mul(kSfb, tanh(div(sub(mid[3], ffScaled), b(Sfb)))));
        for (int i = 1; i < 4; ++i) d2[i] = mul(negW, add(mid[i-1], mid[i]));
        {
          __m256 vFast = _mm256_setzero_ps(), vSlow = _mm256_setzero_ps();
          if (anyFast) vFast = add(_mm256_xor_ps(mul(b(FourPmFastGain()), x2), b(-0.0f)), mul(add(v[0], mul(b(FourPmFastGain()), x2)), decayFull));
          if (anySlow) { d2[0] = mul(negW, add(x2, mid[0])); vSlow = add(v[0], mul(step, d2[0])); }
          v[0] = select(fastMask, vFast, vSlow);
        }
        for (int i = 1; i < 4; ++i) v[i] = add(v[i], mul(step, d2[i]));
        const __m256 vPreClip = v[0];
        const __m256 absFirst = _mm256_andnot_ps(b(-0.0f), v[0]);
        const __m256 clipMask = _mm256_cmp_ps(absFirst, knee, _CMP_GT_OQ);
#if !defined(AMBIKA_BRANCHLESS_CLIP)
        if (_mm256_movemask_ps(clipMask))
#endif
        {
          const __m256 yc = add(knee,mul(limit,tanh(div(sub(absFirst,knee),limit))));
          const __m256 signedY = _mm256_xor_ps(yc,_mm256_and_ps(v[0],b(-0.0f)));
          v[0] = select(clipMask,signedY,v[0]);
        }
        if (anyExactLim)
          v[0] = select(exactLimMask, ExactPairLimit8(vPreClip, exactPos, exactNegOffset, exactPosLast, exactNegLast, kPairInvSize), v[0]);
        for (int i = 1; i < 4; ++i) v[i] = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), v[i]));
        sfmLow = add(sfmLow, mul(sfmCoeff, sub(v[0], sfmLow)));
      }
      __m256 poles = add(mul(mix[0], v[0]), mul(mix[1], v[1]));
      poles = add(add(poles, mul(mix[2], v[2])), mul(mix[3], v[3]));
      const __m256 inverted = _mm256_xor_ps(poles, b(-0.0f));
      const __m256 filtered = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), inverted));
      const __m256d lo = _mm256_cvtps_pd(_mm256_castps256_ps128(filtered));
      hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff, _mm256_sub_pd(lo, hpLo)));
      hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff, _mm256_sub_pd(_mm256_cvtps_pd(_mm256_extractf128_ps(filtered, 1)), hpHi)));
      const __m256 hp = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
      const __m256 out = sub(filtered, hp);
      __m256 vca = vcaOfsOn
          ? mul(mul(vcaScale, sub(tanh(add(mul(out, vcaInv), vcaOfs)), vcaOfsDc)), vcaGain)
          : mul(mul(vcaScale, tanh(mul(out, vcaInv))), vcaGain);
      vca = _mm256_min_ps(b(3.5f), _mm256_max_ps(b(-3.5f), vca));
      outLp = add(outLp, mul(mixCoeff, sub(vca, outLp)));
      y = outLp;
      if (inner != 1) for (int k = 0; k < kDecimatorSections; ++k) {
        const __m256 bx = mul(decB0[k], y), next = add(bx, dec1[k]);
        dec1[k] = add(sub(mul(decB1[k], y), mul(decA1[k], next)), dec2[k]);
        dec2[k] = sub(bx, mul(decA2[k], next)); y = next;
      }
    }
    const __m256 scaled = mul(y,levelGain);
    if constexpr (Count == 6) {
      _mm_storeu_ps(output, _mm256_castps256_ps128(scaled));
      _mm_store_sd(reinterpret_cast<double*>(output + 4), _mm_castps_pd(_mm256_extractf128_ps(scaled, 1)));
    } else {
      float lane[8]; _mm256_storeu_ps(lane, scaled);
      for (int j = 0; j < Count; ++j) output[j] = lane[j];
    }
    output += 6;
    if (++held == input_hold) { input += 6; held = 0; }
  }
  {
    alignas(32) uint32_t noiseOut[8]; _mm256_store_si256(reinterpret_cast<__m256i*>(noiseOut), noiseV);
    double inHp[8]; _mm256_storeu_pd(inHp, inHpLo); _mm256_storeu_pd(inHp + 4, inHpHi);
    for (int j = 0; j < Count; ++j) { f[j]->noise_ = noiseOut[j]; f[j]->in_hp_low_ = inHp[j]; }
  }
  for (int i = 0; i < 4; ++i) {
    float lane[8]; _mm256_storeu_ps(lane, v[i]);
    for (int j = 0; j < Count; ++j) f[j]->v_[i] = lane[j];
  }
  auto save = [&] (auto put, __m256 x) { float lane[8]; _mm256_storeu_ps(lane, x); for (int j=0;j < Count;++j) put(*f[j], lane[j]); };
  save([](auto& q, float x){ q.sfm_low_ = x; }, sfmLow);
  save([](auto& q, float x){ q.ff_low_ = x; }, ffLow);
  save([](auto& q, float x){ q.mission_mix_low_ = x; }, mixLow);
  save([](auto& q, float x){ q.out_lp_ = x; }, outLp);
  double hp[8] = {}; _mm256_storeu_pd(hp, hpLo); _mm256_storeu_pd(hp+4, hpHi);
  for (int j=0;j < Count;++j) f[j]->out_hp_low_ = hp[j];
  if (inner != 1) for (int k=0;k<kDecimatorSections;++k) {
    save([&](auto& q,float x){q.dec_[k].z1=x;},dec1[k]);
    save([&](auto& q,float x){q.dec_[k].z2=x;},dec2[k]);
  }
  return true;
}
#endif

template<int Count>
bool VoiceFilter::ProcessSvfSix(VoiceFilter* const* f, const float* input, float* output, int samples, int input_hold,
                                float (*zener)(float, float, float)) {
#if defined(_M_AVX2) || defined(__AVX2__)
    for (int j = 0; j < Count; ++j) {
      if (f[j]->card_ != CARD_SVF || f[j]->inner_ != f[0]->inner_ ||
          f[j]->core_rate_ != f[0]->core_rate_ || f[j]->in_hp_coeff_ != f[0]->in_hp_coeff_) {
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
    const __m256 dg = _mm256_add_ps(pack([](auto& q) { return q.damping_; }), g);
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
        const __m256 hp = _mm256_mul_ps(
            _mm256_sub_ps(_mm256_sub_ps(in, _mm256_mul_ps(dg, s1)), s2), inv);
        const __m256 ghp = _mm256_mul_ps(g, hp);
        const __m256 bp = _mm256_add_ps(ghp, s1);
        s1 = _mm256_add_ps(ghp, bp);
        if (f[0]->pair_law_) {
          float lane[8]; _mm256_storeu_ps(lane, s1);
          for (int j = 0; j < Count; ++j) lane[j] = PairLimit(f[0]->pair_inv_svf_, lane[j]);
          lane[6] = lane[0]; lane[7] = lane[1];
          s1 = _mm256_loadu_ps(lane);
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
        const __m256 lp = _mm256_add_ps(gbp, s2);
        s2 = clip(_mm256_add_ps(gbp, lp), 6.5f);
        const __m256 filtered = select(hpMask, hp,
            select(bpMask, _mm256_xor_ps(bp, b(-0.0f)), lp));
        const __m128 filteredLo = _mm256_castps256_ps128(filtered);
        const __m128 filteredHi = _mm256_extractf128_ps(filtered, 1);
        hpLo = _mm256_add_pd(hpLo, _mm256_mul_pd(hpCoeff,
                     _mm256_sub_pd(_mm256_cvtps_pd(filteredLo), hpLo)));
        hpHi = _mm256_add_pd(hpHi, _mm256_mul_pd(hpCoeff,
                     _mm256_sub_pd(_mm256_cvtps_pd(filteredHi), hpHi)));
        const __m256 hpFloat = _mm256_insertf128_ps(
            _mm256_castps128_ps256(_mm256_cvtpd_ps(hpLo)), _mm256_cvtpd_ps(hpHi), 1);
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


template bool VoiceFilter::ProcessSix<2>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<3>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<4>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<5>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::ProcessSix<6>(VoiceFilter* const*, const float*, float*, int, int);
template bool VoiceFilter::Process4PSix<2>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::Process4PSix<3>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::Process4PSix<4>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::Process4PSix<5>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::Process4PSix<6>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessMissionSix<1>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessMissionSix<2>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessMissionSix<3>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessMissionSix<4>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessMissionSix<5>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessMissionSix<6>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<2>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<3>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<4>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<5>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));
template bool VoiceFilter::ProcessSvfSix<6>(VoiceFilter* const*, const float*, float*, int, int, float (*)(float, float, float));

}  // namespace ambika_filters
