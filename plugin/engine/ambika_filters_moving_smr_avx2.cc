// Isolated post-freeze six-SMR4 moving-control specialization.
// The original ambika_filters_avx2.cc remains byte-identical to ef9f6a0.
// Keep the qualified 1bbfeb7 moving implementation and FP order; no settled
// or mixed-ladder template is instantiated in this translation unit.
#include "ambika_filters.h"
#if defined(_M_AVX2) || defined(__AVX2__)
#include <immintrin.h>
#endif
namespace ambika_filters {
bool VoiceFilter::ProcessMovingSmr6(VoiceFilter* const* filters, const float* input,
                                    float* output, int samples, int input_hold) {
#if defined(_M_AVX2) || defined(__AVX2__)
  if (filters[0]->substeps_ == 1) {
    if (input_hold == 4 && filters[0]->inner_ == 2)
      return ProcessMovingSmrBatch<6, false, true, 2>(filters, input, output, samples, input_hold);
    if (input_hold == 2 && filters[0]->inner_ == 4)
      return ProcessMovingSmrBatch<6, false, true, 4>(filters, input, output, samples, input_hold);
  }
#endif
  return ProcessMovingSmrBatch<6, false, true>(filters, input, output, samples, input_hold);
}

template<int Count, bool ZeroFeedback, bool Moving, int FixedInner>
bool VoiceFilter::ProcessMovingSmrBatch(VoiceFilter* const* f, const float* input,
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



}  // namespace ambika_filters
